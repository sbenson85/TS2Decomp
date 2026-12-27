// Differential tests for the elevator tool (src/ts/cTSUserToolElevator.h, vtable 0xdea6cc), in the object tool's world
// (tests/user_tool_object_fx.h) with the scene nodes its markers need besides. The object tool's own slots, which these go
// on to, are stood in on both sides (tests/ts_user_tool_object.cpp tests them), and so are the records and the rules.
//
// The three functions about objects with walls (0x6a010d, 0x6bb7ae, 0x7ddae0) are stood in on both sides (cornerwalls::*).
//
// Narrowings (docs/verification.md):
// 0x6a00b0 narrowed: the COM director makes the node, 0x6a00ee hands it on unchecked.
// 0x6a08cd narrowed: there is a record, 0x6a08fb links to it unchecked.
// 0x6a0ad4 narrowed: the object has a model and a multi-tile one its tracker, 0x6a0c66 and 0x6a0b4e call through them
//   unchecked.
// 0x6a0cba narrowed: the wall record is there, 0x6a0d5f hands it to BuildWall unchecked.
#include "user_tool_object_derived_fx.h"

#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cObjectModule.h"
#include "sg/cShapeRefNode.h"
#include "ts/CornerObjectWalls.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/cTSUserToolElevator.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/ObjectPlacementRules.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

using namespace derivedfx;

#pragma comment(linker, "/alternatename:_ElevatorToolTable=??_7cTSUserToolElevator@@6B@")
#pragma comment(linker, "/alternatename:_ElevatorBaseTable=??_7cTSUserToolObject@@6B@")
extern "C" void *const ElevatorToolTable[], *const ElevatorBaseTable[];

namespace {

using Elevator = cTSUserToolElevator;
using Base = cTSUserToolObject;
using Helpers = UserToolBuyBuildHelpers;
using ObjectPlacement::TileEdgeSegmentSet;
using nGZSceneGraph::cIShapeRefNode;
using nTSWorld::WorldTile;
using worldstructure::WallSegment;

constexpr uint32_t kTrials = 2500;
constexpr uint32_t kElevatorsChanged = 0x90abebd5;
constexpr int32_t kElevatorType = 0x76;

const void *OwnTable() { return ElevatorToolTable; }
const vtpair::Entry kPairs[] = {{"cTSUserToolElevator", Elevator::kVTable, &OwnTable}};
REGISTER_VT_PAIRS(kPairs);

Elevator *Lift() { return reinterpret_cast<Elevator *>(W().tool); }

// ---- the scene and the lot, as an elevator sees them ----

struct Marker {
    Plain tree, shape, holder; // the model as it is loaded: its shape hangs under a node of its own
};
struct ElevatorWorld {
    Marker marker[kObjects + 1];
    int made;
    Plain root, oldRoot, module, com, stranger;
    std::vector<void *> children;         // of the markers' root
    bool noModule, noModel[2], notShapes; // the models without and with doors
    std::vector<FakeModel *> models;      // the module's
    uint16_t onTopOnly[kObjects];
    // Objects with walls: above and below the elevator, or by the tile.
    enum Occupied { kNowhere, kEverywhere, kSomewhere } above, below;
    bool byLevel;
    int32_t level;           // the elevator's
    uint32_t occupied, bare; // bit (hash of the tile, of the segment)
    int wallCount;
    bool baseAnswer, mayDelete, mayMove, noPartitions;
};
ElevatorWorld gElevator;
ElevatorWorld &E() { return gElevator; }

struct Seen {
    uint64_t markers, removed, built;
};
Seen gSeen;

uint32_t SegmentHash(const WallSegment *segment) { return PointHash(&segment->from.x) + 3 * PointHash(&segment->to.x); }

struct ElevatorTables {
    Table node = T().node, module, com, stranger, sceneSystem = T().sceneSystem, levels = T().sceneManager,
          partitions = T().partitions, worldDb = T().worldDb, tool = T().tool;
    ElevatorTables();
};
ElevatorTables::ElevatorTables()
{
    node.On(0, [](Plain *self, void *, uint32_t iid, void **out) -> uint32_t {
            Log("%s asked for %#x", Name(self).c_str(), iid);
            if (E().notShapes) return fuzz::DirtyBool(false);
            self->count.Add();
            *out = self;
            return fuzz::DirtyBool(true);
        })
        .On(42, [](Plain *self, void *, void **range) -> void * {
            if (self != &E().root && self != &E().oldRoot) Die(Name(self).c_str(), "children");
            range[0] = E().children.empty() ? nullptr : E().children.front();
            range[1] = range[2] = nullptr;
            return range;
        })
        .On(45, [](Plain *self, void *, Plain *child) -> void {
            Log("%s gets %s", Name(self).c_str(), Name(child).c_str());
            E().children.push_back(child);
            ++gSeen.markers;
        })
        .On(46, [](Plain *self, void *, Plain *child) -> void {
            Log("%s drops %s", Name(self).c_str(), Name(child).c_str());
            auto &children = E().children;
            children.erase(std::remove(children.begin(), children.end(), child), children.end());
        })
        .On(52, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(!E().children.empty()); })
        .On(63, [](Plain *self, void *, const float *transform) -> void {
            Log("%s placed %s", Name(self).c_str(), Words(transform, 7).c_str());
        });
    module.On(9, [](Plain *, void *, nTSSG::cObjectModule::NodeVector *out) -> void {
        for (FakeModel *const model : E().models) out->emplace_back(reinterpret_cast<nTSSG::cIPortalNode *>(model));
    });
    com.On(3, [](Plain *, void *, uint32_t classId, uint32_t iid, void **out) -> uint32_t {
        Log("makes a %#x as %#x", classId, iid);
        E().root.count.Add();
        *out = &E().root;
        return fuzz::DirtyBool(true);
    });
    stranger.On(0, [](Plain *, void *, uint32_t iid, void **) -> uint32_t {
        Log("asked for %#x", iid);
        return fuzz::DirtyBool(false);
    });
    sceneSystem.On(32, [](Plain *, void *) -> void * { return E().noModule ? nullptr : &E().module; })
        .On(23, [](Plain *, void *, const char *name, const uint32_t *group, const char *fallback, uint32_t iid, void **out,
                   const char *unused) -> void {
            Log("find model %s %s %s %#x %s", name, Name(group).c_str(), Name(fallback).c_str(), iid, Name(unused).c_str());
            const bool doors = std::strstr(name, "Doors") != nullptr;
            if (E().noModel[doors]) return;
            if (E().made > kObjects) Die("markers", "one too many");
            Marker &marker = E().marker[E().made++];
            marker.tree.count.Add();
            *out = &marker.tree;
        });
    levels.On(9, [](Plain *, void *, void *removed) -> void { Log("scene removes %s", Name(removed).c_str()); });
    partitions.On(45, [](Plain *, void *, const WallSegment *segment) -> uint32_t {
        return fuzz::DirtyBool(Bit(E().bare, SegmentHash(segment)));
    });
    worldDb.On(39, [](Plain *, void *) -> void * { return E().noPartitions ? nullptr : &W().partitions; });
    tool.On(49, [](void *, void *) -> void { Log("deactivate"); })
        .On(53, [](void *, void *, void *record) -> void { Log("push %s", Name(record).c_str()); });
}
ElevatorTables &Tables()
{
    static ElevatorTables tables;
    return tables;
}

// The definition's word that tells the elevators that only go on top of others.
uint32_t __fastcall OnTopWord(FakeObject *self, void *) { return 0xabcd0000u | E().onTopOnly[self->id]; }
void PatchObject(FakeObject &object)
{
    constexpr size_t kInterfaceSlots = 359;
    static void *slots[kInterfaceSlots];
    if (!slots[0]) {
        std::memcpy(slots, *static_cast<const void *const *>(static_cast<const void *>(&object)), sizeof(slots));
        slots[113] = reinterpret_cast<void *>(&OnTopWord);
    }
    void **const table = slots;
    std::memcpy(static_cast<void *>(&object), &table, sizeof(table));
}

// Objects 0 to 3 are the parts of one object, as an elevator's are.
void MakeFourParts(bool allWithCorners)
{
    World &w = W();
    // The parts beyond the fourth that belonged to one of them are an object of their own.
    for (int i = 4; i < kObjects && w.tracker[i].lead->id < 4; ++i) w.tracker[i].lead = &w.tracker[4];
    for (int i = 0; i < 4; ++i) {
        w.object[i].multiTile = true;
        w.tracker[i].lead = &w.tracker[0];
        w.tracker[i].next = i < 3 ? &w.tracker[i + 1] : nullptr;
        if (allWithCorners) w.object[i].cornerCount = 1 + i;
    }
}

void Reset(Rng &rng)
{
    World &w = W();
    ElevatorWorld &e = E();
    ElevatorTables &t = Tables();
    Place(e.module, t.module, "module");
    Place(e.com, t.com, "com");
    Place(e.stranger, t.stranger, "stranger");
    Place(e.root, t.node, "root");
    Place(e.oldRoot, t.node, "old root");
    for (int i = 0; i <= kObjects; ++i) {
        Place(e.marker[i].tree, t.node, "marker tree", i);
        Place(e.marker[i].shape, t.node, "marker", i);
        Place(e.marker[i].holder, t.node, "marker holder", i);
        e.marker[i].shape.parent = &e.marker[i].holder;
        e.marker[i].tree.shape = rng.Chance(90) ? &e.marker[i].shape : nullptr;
    }
    e.made = 0;
    e.children.clear();
    e.noModule = rng.Chance(5);
    e.noModel[0] = rng.Chance(10);
    e.noModel[1] = rng.Chance(10);
    e.notShapes = rng.Chance(8);
    w.sceneSystem.vt = t.sceneSystem.Slots();
    w.sceneManager.vt = t.levels.Slots();
    w.partitions.vt = t.partitions.Slots();
    w.worldDb.vt = t.worldDb.Slots();

    e.models.clear();
    for (int i = 0; i < kObjects; ++i) {
        FakeObject &o = w.object[i];
        PatchObject(o);
        if (rng.Chance(65)) o.attribute[0x3b] = uint16_t(kElevatorType);
        e.onTopOnly[i] = uint16_t(rng.Chance(50) ? 2 : rng.Below(4));
        FakeModel &model = w.model[i];
        model.parent = rng.Chance(80) ? &w.node[kLotNode] : nullptr;
        if (rng.Chance(8)) model.owner = nullptr;
        for (float &value : model.transform) value = rng.Quarter(0, 40);
        if (rng.Chance(70)) e.models.push_back(&model);
        if (rng.Chance(10)) e.models.push_back(nullptr); // an entry with no model in it
    }
    if (rng.Chance(70)) MakeFourParts(rng.Chance(80));

    const auto occupied = [&rng] {
        return rng.Chance(40) ? ElevatorWorld::kNowhere : rng.Chance(60) ? ElevatorWorld::kEverywhere : ElevatorWorld::kSomewhere;
    };
    e.above = occupied();
    e.below = occupied();
    e.byLevel = false;
    e.level = 0;
    e.occupied = Mask(rng) | (rng.Chance(50) ? Mask(rng) : 0);
    e.bare = Mask(rng);
    e.wallCount = int(rng.Below(7));
    e.baseAnswer = rng.Chance(85);
    e.mayDelete = rng.Chance(75);
    e.mayMove = rng.Chance(75);
    e.noPartitions = rng.Chance(8);

    Tool()->mAptToolsDisabled = rng.Chance(30);
    // The markers' root, with some.
    void *const root = rng.Chance(80) ? &e.oldRoot : nullptr;
    Hold(Lift()->mMarkerRoot, root, root ? &e.oldRoot.count : nullptr);
    if (root) {
        for (uint32_t n = rng.Below(4); n; --n) e.children.push_back(&w.child[n]);
    }
    GiveRecords(rng, 80);
    if (!Tool()->mWallUndoable) HoldRecord(Tool()->mWallUndoable, 4);
    static Table tool;
    tool = t.tool;
    SetTable(w.tool, tool);
}
void LogRoot() { Log("root %s with %zu", Name(Lift()->mMarkerRoot.Get()).c_str(), E().children.size()); }

// ---- stand-ins ----

struct Stand {
    // The object tool's slots.
    static uint32_t __fastcall DoMessage(void *, void *, uint32_t message)
    {
        Log("base message %d", message != 0);
        return fuzz::DirtyBool(!E().baseAnswer);
    }
    static uint32_t __fastcall Shutdown(void *, void *)
    {
        Log("base shutdown, root %s", Name(Lift()->mMarkerRoot.Get()).c_str());
        return fuzz::DirtyBool(E().baseAnswer);
    }
    static void __fastcall Activate(void *, void *) { Log("base activate"); }
    static void __fastcall Deactivate(void *, void *) { Log("base deactivate"); }
    static uint32_t __fastcall PickUp(void *, void *, int32_t x, int32_t y)
    {
        Log("base pick up at %d %d", x, y);
        return fuzz::DirtyBool(E().baseAnswer);
    }
    static void __fastcall Revert(void *, void *) { Log("revert surroundings"); }
    static void __fastcall ShowInside(void *, void *, void *world, const WorldPoint *at, void *object)
    {
        Log("show %s of %s at %s", Name(object).c_str(), Name(world).c_str(), At(at).c_str());
    }
    static uint32_t __fastcall EnsureLevel(void *, void *, int32_t level)
    {
        Log("level %d", level);
        return fuzz::DirtyBool(true);
    }
    static void __fastcall PreChild(void *self, void *, void *child)
    {
        Log("%s before %s", Name(child).c_str(), Name(self).c_str());
    }

    // The rules.
    static uint32_t __cdecl MayDelete(void *object, SnapState *state)
    {
        Log("may delete %s %s, %zu reports", Name(object).c_str(), Stands::StateName(state), state->Reports().size());
        return fuzz::DirtyBool(E().mayDelete);
    }
    static uint32_t __cdecl MayMove(void *object, const float *position, float size, SnapState *state)
    {
        Log("may move %s to %s %08x %s, %zu reports", Name(object).c_str(), At(position).c_str(), Bits(size),
            Stands::StateName(state), state->Reports().size());
        return fuzz::DirtyBool(E().mayMove);
    }
    static float *__cdecl PositionOf(float *out, void *object, const float *point, const int32_t *facing)
    {
        Log("%s would be at %s facing %d", Name(object).c_str(), At(point).c_str(), *facing);
        out[0] = point[0] + 0.5f, out[1] = point[1] - 0.5f, out[2] = float(*facing);
        return out;
    }

    // The records.
    static uint32_t __fastcall PlaceRecord(FakeUndoable *record, void *, const GroundCursorPos *at, float height)
    {
        Log("%s at %s height %08x", Name(record).c_str(), At(at).c_str(), Bits(height));
        return fuzz::DirtyBool(false);
    }
    static uint32_t __fastcall BuildWall(FakeUndoable *record, void *, const WallSegment *segment, const uint32_t *wallId)
    {
        Log("%s builds %u at %s", Name(record).c_str(), *wallId, Words(segment, 6).c_str());
        ++gSeen.built;
        return fuzz::DirtyBool(true);
    }
    static uint32_t __fastcall RemoveBareWall(FakeUndoable *record, void *, const WallSegment *segment)
    {
        Log("%s removes %s", Name(record).c_str(), Words(segment, 6).c_str());
        ++gSeen.removed;
        return fuzz::DirtyBool(true);
    }

    // The objects with walls: sides of tiles from the position on, some of them diagonals.
    static uint32_t __cdecl ListWalls(void *object, const int32_t *facing, const float *position, TileEdgeSegmentSet *out)
    {
        Log("walls of %s facing %d at %s", Name(object).c_str(), *facing, At(position).c_str());
        int32_t level;
        std::memcpy(&level, position + 2, sizeof(level));
        const float x = std::floor(position[0]), y = std::floor(position[1]);
        for (int i = 0; i < E().wallCount; ++i) {
            const float at = float(i / 3);
            const WallSegment sides[] = {{{x + at, y, level}, {x + at + 1.0f, y, level}},
                                         {{x, y + at, level}, {x, y + at + 1.0f, level}},
                                         {{x + at, y + at, level}, {x + at + 1.0f, y + at + 1.0f, level}}};
            out->insert(sides[i % 3]);
        }
        return fuzz::DirtyBool(E().wallCount > 0);
    }
    // It looks at no quadrant (0x7ddae0 hands the tile to 0x7e3690 and the world's slots).
    static uint32_t __cdecl HasObjectWithWalls(const WorldTile *tile, void *world)
    {
        if (world != &W().worldDb) Die("tile", Name(world).c_str());
        if (!E().byLevel) return fuzz::DirtyBool(Bit(E().occupied, TileHash(tile)));
        Log("tile %d %d %d", tile->x, tile->y, tile->level);
        const auto occupied = tile->level > E().level ? E().above : E().below;
        if (occupied != ElevatorWorld::kSomewhere) return fuzz::DirtyBool(occupied == ElevatorWorld::kEverywhere);
        return fuzz::DirtyBool(Bit(E().occupied, TileHash(tile)));
    }
    // The parts of an elevator are all on its level, so that "above" and "below" are one level each.
    static float *__cdecl PartOffset(float *out, ifaces::ObjectTrackerHost *part, const int32_t *facing)
    {
        Stands::PartOffset(out, part, facing);
        out[2] = 0.0f;
        return out;
    }

    // The scene.
    static cIGZCOM *__cdecl Com() { return reinterpret_cast<cIGZCOM *>(&E().com); }
    static void __cdecl Tag(void *node, const char *tag) { Log("%s is %s", Name(node).c_str(), tag); }
};

template <class M> void *BaseBody(M member) { return shape::VirtualMemberCode(member, ElevatorBaseTable); }

struct ElevatorServices {
    shape::StandIn message{0x67b3bf, BaseBody(&Base::UnidentifiedSlot3), &Stand::DoMessage};
    shape::StandIn shutdown{0x67f38a, BaseBody(&Base::Shutdown), &Stand::Shutdown};
    shape::StandIn activate{0x679e41, BaseBody(&Base::OnActivateTool), &Stand::Activate};
    shape::StandIn deactivate{0x67b193, BaseBody(&Base::OnDeactivateTool), &Stand::Deactivate};
    shape::StandIn pickUp{0x680ec5, BaseBody(&Base::PickUpObjectAt), &Stand::PickUp};
    shape::StandIn revert{0x67a984, &Base::RevertSurroundings, &Stand::Revert};
    shape::StandIn showInside{0x682919, &Base::ShowModelInsideWorld, &Stand::ShowInside};
    HelperStandIn ensureLevel{0x78ea2b, &Helpers::EnsureLevel, &Stand::EnsureLevel, &AsFree<&Stand::EnsureLevel>::WithSelf};
    HelperStandIn preChild{0x78ee25, &Helpers::AddPreChild, &Stand::PreChild, &AsFree<&Stand::PreChild>::WithSelf};
    shape::StandIn mayDelete{0x79825f, &placementrules::CanDeleteObject, &Stand::MayDelete};
    shape::StandIn mayMove{0x798558, &placementrules::CanMoveObjectTo, &Stand::MayMove};
    shape::StandIn positionOf{0x7e55c0, &worldheights::ObjectPositionAt, &Stand::PositionOf};
    shape::StandIn placeRecord{0x6b6981, &cTSUserToolUndoableObject::PlaceAt, &Stand::PlaceRecord};
    shape::StandIn buildWall{0x6bb57b, &cTSUserToolUndoableWall::BuildWall, &Stand::BuildWall};
    HelperStandIn removeBareWall{0x6bb7ae, &cornerwalls::RemoveBareWall, &Stand::RemoveBareWall,
                                 &AsFree<&Stand::RemoveBareWall>::WithSelf};
    shape::StandIn listWalls{0x6a010d, &cornerwalls::ListWallsOf, &Stand::ListWalls};
    shape::StandIn hasObjectWithWalls{0x7ddae0, &cornerwalls::HasObjectWithWalls, &Stand::HasObjectWithWalls};
    shape::StandIn com{0x1ae18d, &GZCOM, &Stand::Com};
    shape::StandIn tag{0xae78f0, &nGZSceneGraph::SetNodeTag, &Stand::Tag};
    Cell levels{0x10cc2b4, &gWorld.sceneManager};
    ElevatorServices() { gSeen = {}; }
};
struct PartsOnOneLevel { // over the stand-in of StandIns, once that is up
    shape::StandIn offset{0x7e72b0, &ObjectPlacement::PartOffsetFromLead, &Stand::PartOffset};
};

template <class R, class... A> ToolCode<Elevator, R, A...> Slot(difftest::Context &ctx, int slot, uint32_t rva)
{
    return SlotCode<Elevator, R, A...>(ctx, slot, rva, ElevatorToolTable);
}
template <class Code, class Body> void CompareLift(difftest::Context &ctx, const Code &code, size_t outcomes, Body body)
{
    const ElevatorServices services;
    CompareTool<Elevator>(ctx, code, outcomes, kTrials, &Reset, body);
}

GroundCursorPos AnyPosition(Rng &rng) { return {rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(4)) - 1}; }

} // namespace

// ==== making it ====

namespace {

void LogMade(Elevator *tool)
{
    Log("table %d, root %s, count %u", HasTable(tool, 0, Elevator::kVTable), Name(tool->mMarkerRoot.Get()).c_str(),
        tool->mRefCount);
    for (const uint32_t id : tool->mMessageIds) Log("hears %#x", id);
}
void HoldRoot(Rng &rng, Elevator *tool)
{
    if (rng.Chance(75)) Hold(tool->mMarkerRoot, &W().node[3], &W().node[3].count);
    HoldRecord(tool->mUndoable, rng.Chance(75) ? 0 : -1);
}

} // namespace

DIFF_TEST(ElevatorTool_Constructor, 0x69ffc9)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x69ffc9);
    const auto destruct = ctx.Original<void(__thiscall *)(void *)>(0x6a004f);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        alignas(8) static uint8_t block[sizeof(Elevator) + 4];
        std::memset(block, 0xcd, sizeof(block));
        auto *const tool = reinterpret_cast<Elevator *>(block);
        const void *const made = gSide ? ::new (block) Elevator : construct(block);
        Log("returns the block %d, past the end %s", made == block, Words(tool + 1, 1).c_str());
        LogMade(tool);
        if (gSide) tool->Elevator::~Elevator();
        else destruct(block);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(ElevatorTool_Create, 0x6a06ef)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6a06ef);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? static_cast<void *>(Elevator::Create()) : create();
        LogMade(static_cast<Elevator *>(made));
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        DestructorOf(made)(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(ElevatorTool_Destructor, 0x6a004f)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x69ffc9);
    const auto destruct = ctx.Original<void(__thiscall *)(void *)>(0x6a004f);
    CompareSeeded(ctx, 4, 200, [&](Rng &rng) {
        alignas(8) static uint8_t block[sizeof(Elevator)];
        std::memset(block, 0xcd, sizeof(block));
        auto *const tool = reinterpret_cast<Elevator *>(block);
        if (gSide) ::new (block) Elevator;
        else construct(block);
        HoldRoot(rng, tool);
        if (gSide) tool->Elevator::~Elevator();
        else destruct(block);
        Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
    });
}
DIFF_TEST(ElevatorTool_DeletingDestructor, 0x6a008e)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6a06ef);
    if (shape::GameVTable(Elevator::kVTable)[16] != GameAddress<void>(0x6a008e)) ctx.Fail("slot 16 is another function");
    CompareSeeded(ctx, 8, 200, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(Elevator::Create()) : create();
        HoldRoot(rng, static_cast<Elevator *>(block));
        // Bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        const void *const result = DestructorOf(block)(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(Elevator));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(ElevatorTool_ClassId, 0x6a0724)
{
    CompareLift(ctx, Slot<uint32_t>(ctx, 15, 0x6a0724), 1, [](Rng &, auto call) { Log("%#x", call()); });
}

// ==== the markers ====

DIFF_TEST(ElevatorTool_OnMessage, 0x6a0488)
{
    CompareLift(ctx, Slot<bool, void *>(ctx, 3, 0x6a0488), 200, [](Rng &rng, auto call) {
        cRZMessage2Standard message;
        message.AddRef();
        message.SetType(rng.Chance(75) ? kElevatorsChanged : kElevatorsChanged + 1);
        void *const heard = rng.Chance(80)   ? static_cast<cIGZMessage2Standard *>(&message)
                            : rng.Chance(50) ? static_cast<void *>(&E().stranger)
                                             : nullptr;
        Log("done %d", call(heard));
        LogRoot();
        message.AddRef();
        Log("message count %u", message.Release());
    });
    fuzz::RequireOccurred(ctx, "a marker was added", gSeen.markers, 100);
}
DIFF_TEST(ElevatorTool_Shutdown, 0x6a08b5)
{
    CompareLift(ctx, Slot<bool>(ctx, 5, 0x6a08b5), 4, [](Rng &, auto call) {
        Log("done %d", call());
        LogRoot();
    });
}
DIFF_TEST(ElevatorTool_OnActivateTool, 0x6a00b0)
{
    CompareLift(ctx, Slot<void>(ctx, 38, 0x6a00b0), 200, [](Rng &, auto call) {
        E().children.clear();
        call();
        LogRoot();
    });
    fuzz::RequireOccurred(ctx, "a marker was added", gSeen.markers, 100);
}
DIFF_TEST(ElevatorTool_OnDeactivateTool, 0x6a044f)
{
    CompareLift(ctx, Slot<void>(ctx, 49, 0x6a044f), 5, [](Rng &, auto call) {
        call();
        LogRoot();
    });
}
DIFF_TEST(ElevatorTool_AddMarkers, 0x6a02a5)
{
    CompareLift(ctx, MemberCode(0x6a02a5, &Elevator::AddMarkers), 200, [](Rng &, auto call) {
        call();
        LogRoot();
    });
    fuzz::RequireOccurred(ctx, "a marker was added", gSeen.markers, 100);
}
DIFF_TEST(ElevatorTool_ClearMarkers, 0x6a085f)
{
    CompareLift(ctx, MemberCode(0x6a085f, &Elevator::ClearMarkers), 5, [](Rng &, auto call) {
        call();
        LogRoot();
    });
}
DIFF_TEST(ElevatorTool_CreateMarker, 0x6a072a)
{
    const ElevatorServices services;
    Compare(ctx, 0x6a072a, &Elevator::CreateMarker, 5, 500, [](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        Reset(rng);
        cIShapeRefNode *marker = nullptr;
        Log("made %d", call(rng.Chance(50) ? "aMarker" : "aMarkerDoors", &marker));
        Log("%s", Name(marker).c_str());
    });
}

// ==== taking and placing ====

DIFF_TEST(ElevatorTool_CanPickUp, 0x6a07fe)
{
    CompareLift(ctx, Slot<bool, FakeModel *>(ctx, 80, 0x6a07fe), 20, [](Rng &rng, auto call) {
        if (rng.Chance(50)) Tool()->mSnapState.Add(ObjectPlacement::SnapErrorReport(0x55, &W().object[1], 0));
        Log("%d", call(&W().model[rng.Below(kObjects)]));
    });
}
DIFF_TEST(ElevatorTool_PickUpObjectAt, 0x6a0960)
{
    CompareLift(ctx, Slot<bool, int32_t, int32_t>(ctx, 68, 0x6a0960), 500, [](Rng &rng, auto call) {
        const auto x = int32_t(rng.Below(640)), y = int32_t(rng.Below(480));
        Log("%d", call(x, y));
    });
    fuzz::RequireOccurred(ctx, "a wall was removed", gSeen.removed, 100);
}
DIFF_TEST(ElevatorTool_PlaceAt, 0x6a0ad4)
{
    uint64_t placed = 0, refused = 0;
    CompareLift(ctx, Slot<bool, const GroundCursorPos *>(ctx, 71, 0x6a0ad4), 500, [&](Rng &rng, auto call) {
        const PartsOnOneLevel parts;
        if (!Tool()->mModel) Hold(Tool()->mModel, &W().model[0], &W().model[0].count);
        if (rng.Chance(60)) SetRecordObject(Tool()->mLinkedObjectActive ? 1 : 0, &W().object[rng.Below(4)]);
        if (rng.Chance(50)) Tool()->mSnapState.Add(ObjectPlacement::SnapErrorReport(0x55, &W().object[1], 0));
        E().byLevel = true;
        E().level = 1; // slot 91 of the fixture's snaps to it
        const GroundCursorPos position = AnyPosition(rng);
        const bool done = call(&position);
        ++(done ? placed : refused);
        Log("%d", done);
    });
    fuzz::RequireOccurred(ctx, "an elevator was placed", placed, 200);
    fuzz::RequireOccurred(ctx, "an elevator was refused", refused, 200);
    fuzz::RequireOccurred(ctx, "a wall was built", gSeen.built, 200);
}
DIFF_TEST(ElevatorTool_LinesUpWithOthers, 0x6a0524)
{
    const ElevatorServices services;
    uint64_t fitting = 0, others = 0;
    Compare(ctx, 0x6a0524, &Elevator::LinesUpWithOthers, 300, fuzz::SeedCount(kTrials), [&](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        Reset(rng);
        // Parts on several levels ask for tiles above and below their own.
        std::optional<PartsOnOneLevel> parts;
        if (rng.Chance(70)) parts.emplace();
        FakeObject *const object = &W().object[rng.Below(rng.Chance(70) ? 4 : kObjects)];
        const GroundCursorPos position = AnyPosition(rng);
        E().level = position.level;
        E().byLevel = true;
        const bool fits = call(object, &position, reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb));
        ++(fits ? fitting : others);
        Log("%d", fits);
    });
    fuzz::RequireOccurred(ctx, "an elevator lined up", fitting, 200);
    fuzz::RequireOccurred(ctx, "an elevator did not", others, 200);
}
DIFF_TEST(ElevatorTool_NeedsElevatorBelow, 0x6a084b)
{
    Compare(ctx, 0x6a084b, &Elevator::NeedsElevatorBelow, 2, 200, [](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        Reset(rng);
        Log("%d", call(AnyObject(rng)));
    });
}
DIFF_TEST(ElevatorTool_BuildWalls, 0x6a0cba)
{
    CompareLift(ctx, MemberCode(0x6a0cba, &Elevator::BuildWalls), 300, [](Rng &rng, auto call) {
        const GroundCursorPos position = AnyPosition(rng);
        call(&position);
    });
    fuzz::RequireOccurred(ctx, "a wall was built", gSeen.built, 200);
}

// ==== other tools, and the records ====

DIFF_TEST(ElevatorTool_IsFireplaceOrElevator, 0x6a0511)
{
    CompareLift(ctx, Slot<bool, FakeObject *>(ctx, 92, 0x6a0511), 2,
                [](Rng &rng, auto call) { Log("%d", call(AnyObject(rng))); });
}
// And slot 93 (0x69bca2, folded with the fireplace tool's), which calls it.
DIFF_TEST(ElevatorTool_PostObjectToolChosen, 0x69ec5e)
{
    {
        const ElevatorServices services;
        Compare(ctx, 0x69ec5e, &Elevator::PostObjectToolChosen, 1, 4, [](Rng &rng, auto call) {
            Reset(rng);
            call();
        });
    }
    CompareLift(ctx, Slot<void, FakeObject *>(ctx, 93, 0x69bca2), 1, [](Rng &rng, auto call) { call(AnyObject(rng)); });
}
// And slot 94 (0x140fe0, folded: nothing), before it.
DIFF_TEST(ElevatorTool_PushObjectUndoable, 0x6a08cd)
{
    const auto commit = Slot<void>(ctx, 94, 0x140fe0);
    CompareLift(ctx, Slot<void, void *>(ctx, 95, 0x6a08cd), 10, [&](Rng &rng, auto call) {
        commit();
        call(&W().record[rng.Below(7)]);
        Log("foundation %s", Name(Tool()->mFoundationUndoable.Get()).c_str());
    });
}
