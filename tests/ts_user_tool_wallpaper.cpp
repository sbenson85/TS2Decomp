// Differential tests for the wallpaper tool (src/ts/cTSUserToolWallpaper.h, vtable 0xde9dcc) and what it does to the lot.
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row. The walls
// stand in a ring, each with a pattern on either side; the undo record is the test's own on both sides, with stand-ins for its
// two members the tool calls (0x6bc024, 0x6bc236). Compared: the sides laid, the record's life, the sounds, what is shown
// beside the mouse, and the tool's fields.
//
// Narrowings (docs/verification.md):
// 0x693287, 0x693104, 0x69324e, 0x6932db, 0x692cb7 and 0x692e80 narrowed: the tool has a record; 0x693129 and 0x693303 call
//   through it unchecked, and 0x79c75c hands it to 0x6bc024. Init makes it before the tool gets the mouse.
// 0x692cac and 0x693049 narrowed: the tool has its window, 0x692cb1 and 0x693051 call through it unchecked.
#include "user_tool_object_derived_fx.h"

#include "ts/cITSProductPartition.h"
#include "ts/cTSUserToolUndoableWallpaper.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ts/cTSUserToolWallpaper.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/cWallGraph.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

using namespace derivedfx;

#pragma comment(linker, "/alternatename:_BuyBuildTable=??_7cTSUserToolBuyBuild@@6B@")
extern "C" void *const BuyBuildTable[];

namespace {

using WallTool = cTSUserToolWallpaper;
using nTSWorld::LayerVertex;
using nTSWorld::WorldName;
using worldstructure::WallSegment;

constexpr uint32_t kTrials = 2500;
constexpr int kToolSlots = 55;
constexpr uint32_t kFenceWallId = 0x12d;

const void *OwnVTable()
{
    static const WallTool probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolWallpaper", WallTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

const char *Text(const WorldName &name) { return name.text ? name.text : "(null)"; }
WorldName *Named(WorldName *out, const char *text)
{
    out->text = text;
    return out;
}

// ---- the undo record ----

struct Seen {
    uint64_t covered, pushed, refused, appeared, plopped, reread, unlisted;
};
Seen gSeen;

struct Record final : cTSUserToolUndoable {
    struct Change {
        WorldName mBefore, mAfter;
        bool mIsFence;
    };
    std::map<WallSegment, Change, nTSWorld::WallSegmentLess> mChanges;
    int32_t price = 1;

    ~Record() noexcept override { gNames.erase(this); } // so that the names a run leaves don't hang on addresses

    void Shutdown() override { Log("%s is shut down", Name(this).c_str()); }
    uint32_t Commit() override
    {
        Log("%s takes %zu back", Name(this).c_str(), mChanges.size());
        mChanges.clear();
        return 0;
    }
    int32_t GetTotalCost() override { return price * int32_t(mChanges.size()); }
    uint32_t UndoSelf() override { Die("record", "21"); }
    uint32_t RedoSelf() override { Die("record", "22"); }
};
static_assert(offsetof(Record, mChanges) == 0x54);

// ---- the walls ----

constexpr int kWalls = 6;
constexpr const char *kPatterns[] = {"brick", "Brick", "blank", "paint", nullptr};
enum Way { kThere, kBack };

struct HalfWall { // a cITSProductHalfWall as far as the way to its cITSProductWall
    void **vt;
    const int32_t *bases;
    Plain wall;
};
struct Walls {
    int count; // in the ring
    LayerVertex corner[kWalls];
    const char *pattern[2][2][kWalls]; // of the wall or fence, the way, the wall
    uint32_t id[kWalls];
    Plain edge[2][kWalls], vertex[kWalls], section[kWalls], wallGraph, fenceGraph, catalog, wall;
    HalfWall halfWall;
    const char *defaultPattern[2]; // of the wall and the half wall
    bool noGraph, noSection, noEdge;
    int firstWay;          // of a section's edge 0
    uint32_t products;     // bit 0: the wall is in the catalogue; 1: the half wall
    uint32_t kinds, takes; // bit (id): it is a wall or half wall; its surface may be changed
    bool affords, listed;
    int32_t price;
    bool hit; // a wall is under the mouse
    WallSegment under;
    uint32_t underId;
    std::vector<Record *> pushed;
    int made;
    struct {
        Plain variant;
        const char *pattern;
    } argument;
};
Walls gWalls;
Walls &L() { return gWalls; }

int Next(int wall) { return (wall + 1) % L().count; }
int Previous(int wall) { return (wall + L().count - 1) % L().count; }
Way WayOf(const Plain *edge) { return edge < L().edge[kBack] ? kThere : kBack; }

int NearestCorner(const LayerVertex &at)
{
    int best = 0;
    const auto distance = [&](int i) { return std::fabs(L().corner[i].x - at.x) + std::fabs(L().corner[i].y - at.y); };
    for (int i = 1; i < L().count; ++i) {
        if (distance(i) < distance(best)) best = i;
    }
    return best;
}
struct Side {
    int wall;
    Way way;
};
// The wall between the segment's ends, and which way round it is.
Side Find(const WallSegment *segment)
{
    const int from = NearestCorner(segment->from), to = NearestCorner(segment->to);
    return Next(from) == to ? Side{from, kThere} : Side{to, kBack};
}
const char *PatternAt(const WallSegment *segment, bool fence)
{
    const Side side = Find(segment);
    return L().pattern[fence][side.way][side.wall];
}
// A side as a pick gives it: exactly, or some units in the last place off.
WallSegment AnySide(Rng &rng)
{
    const int wall = int(rng.Below(uint32_t(L().count)));
    const LayerVertex &one = L().corner[wall], &other = L().corner[Next(wall)];
    WallSegment side = rng.Chance(50) ? WallSegment{one, other} : WallSegment{other, one};
    if (rng.Chance(40)) {
        for (float *const at : {&side.from.x, &side.from.y, &side.to.x, &side.to.y}) {
            if (rng.Chance(50)) *at = FromBits(int32_t(Bits(*at)) + int32_t(rng.Below(72)) - 36);
        }
    }
    if (rng.Chance(8)) (rng.Chance(50) ? side.from : side.to).level += 1;
    return side;
}

// ---- the services ----

struct WallTables {
    Table partitions = T().partitions, globals = T().globals, window = T().window, undoManager = T().undoManager;
    Table edge, vertex, section, graph, catalog, wall, variant;
    WallTables();
};
WallTables::WallTables()
{
    partitions
        .On(40, [](Plain *, void *, int32_t kind) -> void * {
            if (kind != 7 && kind != 10) Die("graph", std::to_string(kind).c_str());
            return L().noGraph ? nullptr : kind == 7 ? &L().wallGraph : &L().fenceGraph;
        })
        .On(50, [](Plain *, void *, const WallSegment *segment) -> uint32_t { return L().id[Find(segment).wall]; })
        .On(51, [](Plain *, void *, WorldName *out, const WallSegment *segment) -> void * {
            return Named(out, PatternAt(segment, false));
        })
        .On(52, [](Plain *, void *, WorldName *out, const WallSegment *segment) -> void * {
            return Named(out, PatternAt(segment, true));
        });
    graph.On(12, [](Plain *self, void *, const WallSegment *segment) -> void * {
        Log("looks for %s in %s", Words(segment, 6).c_str(), Name(self).c_str());
        return L().noSection ? nullptr : &L().section[Find(segment).wall];
    });
    section.On(2, [](Plain *self, void *, uint32_t index) -> void * {
        if (index) Die("edge", std::to_string(index).c_str());
        return L().noEdge ? nullptr : &L().edge[L().firstWay][self->index];
    });
    // An edge's neighbours are the walls beside it, on the same side of the ring; the other side is walked the other way.
    edge.On(11, [](Plain *self, void *) -> void * { return &L().edge[WayOf(self) == kThere ? kBack : kThere][self->index]; })
        .On(25, [](Plain *self, void *) -> void * {
            const Way way = WayOf(self);
            return &L().edge[way][way == kThere ? Next(self->index) : Previous(self->index)];
        })
        .On(27, [](Plain *self, void *) -> void * {
            const Way way = WayOf(self);
            return &L().edge[way][way == kThere ? Previous(self->index) : Next(self->index)];
        })
        .On(35, [](Plain *self, void *) -> void * {
            return &L().vertex[WayOf(self) == kThere ? self->index : Next(self->index)];
        })
        .On(36, [](Plain *self, void *) -> void * {
            return &L().vertex[WayOf(self) == kThere ? Next(self->index) : self->index];
        });
    vertex.On(5, [](Plain *self, void *) -> void * { return &L().corner[self->index]; });

    globals.On(16, [](Plain *, void *) -> void * { return &L().catalog; });
    catalog
        .On(23, [](Plain *, void *, uint32_t id) -> void * {
            Log("wall %#x of the catalogue", id);
            return L().products & 1 ? &L().wall : nullptr;
        })
        .On(31, [](Plain *, void *, uint32_t id) -> void * {
            Log("half wall %#x of the catalogue", id);
            return L().products & 2 ? &L().halfWall : nullptr;
        });
    wall.On(2, [](Plain *self, void *) -> const char * { return L().defaultPattern[self == &L().halfWall.wall]; });

    window.On(19, [](Plain *, void *, uint32_t on) -> void { Log("walls are picked %u", on & 0xff); });
    variant.On(53, [](Plain *, void *, void **out) -> bool {
        *out = const_cast<char *>(L().argument.pattern);
        return true;
    });
    undoManager.On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
        auto *const record = new Record;
        gNames[record] = "record " + std::to_string(++L().made);
        Log("new %s of class %#x for %s", Name(record).c_str(), classId, Name(*out).c_str());
        record->price = L().price;
        record->mRefCount = 1;
        *out = static_cast<cITSUserToolUndoable *>(record);
    });
}

void ResetWalls(Rng &rng)
{
    static WallTables tables;
    Walls &l = L();
    W().partitions.vt = tables.partitions.Slots();
    W().globals.vt = tables.globals.Slots();
    W().window.vt = tables.window.Slots();
    W().undoManager.vt = tables.undoManager.Slots();
    static constexpr float kCorners[kWalls][2] = {{0, 0}, {1, 0}, {2, 1}, {2, 2}, {1, 2}, {0, 1}};
    l.count = 3 + int(rng.Below(kWalls - 2));
    const int32_t level = int32_t(rng.Below(3)) - 1;
    static constexpr uint32_t kIds[] = {1, 2, 3, 300, kFenceWallId, 0};
    const uint32_t otherPatterns = rng.Below(60);
    for (int i = 0; i < kWalls; ++i) {
        l.corner[i] = {kCorners[i][0], kCorners[i][1], level};
        l.id[i] = rng.Pick(kIds);
        Place(l.vertex[i], tables.vertex, "corner", i);
        Place(l.section[i], tables.section, "section", i);
        Place(l.edge[kThere][i], tables.edge, "there", i);
        Place(l.edge[kBack][i], tables.edge, "back", i);
        for (auto &kind : l.pattern) {
            for (auto &way : kind) way[i] = rng.Chance(otherPatterns) ? rng.Pick(kPatterns) : kPatterns[0];
        }
    }
    Place(l.wallGraph, tables.graph, "walls");
    Place(l.fenceGraph, tables.graph, "fences");
    Place(l.catalog, tables.catalog, "catalogue");
    Place(l.wall, tables.wall, "wallproduct");
    // Where the class's table of virtual bases has the wall (0x79c643).
    static const int32_t bases[8] = {-4, 0, 0, 0, 0, int32_t(offsetof(HalfWall, wall)) - 4, 0, 0};
    l.halfWall.vt = nullptr;
    l.halfWall.bases = bases;
    Place(l.halfWall.wall, tables.wall, "halfwallproduct");
    Place(l.argument.variant, tables.variant, "variant");
    l.argument.pattern = rng.Pick(kPatterns);
    for (const char *&name : l.defaultPattern) name = rng.Pick(kPatterns);
    l.noGraph = rng.Chance(5);
    l.noSection = rng.Chance(5);
    l.noEdge = rng.Chance(5);
    l.firstWay = int(rng.Below(2));
    l.products = rng.Below(4);
    l.kinds = Mask(rng) | Mask(rng);
    l.takes = Mask(rng) | Mask(rng);
    l.affords = rng.Chance(65);
    l.listed = rng.Chance(60);
    l.price = int32_t(rng.Below(9));
    l.hit = false;
    l.made = 0;
    *GameAddress<void *>(0x10f51b4) = rng.Chance(8) ? nullptr : &W().sound; // the cached sound service
}

// ---- stand-ins ----

struct Stand {
    static void __fastcall SetPattern(Record *self, void *, const WallSegment *side, const WorldName *pattern, uint32_t isFence)
    {
        Log("%s covers %s with %s, fence %u", Name(self).c_str(), Words(side, 6).c_str(), Text(*pattern), isFence & 0xff);
        self->mChanges[*side] = {{}, *pattern, (isFence & 0xff) != 0};
        ++gSeen.covered;
    }
    static void __fastcall Reread(Record *self, void *)
    {
        Log("%s reads the patterns again", Name(self).c_str());
        ++gSeen.reread;
    }
    static uint32_t __cdecl TakesPattern(const uint32_t *id) { return fuzz::DirtyBool(Bit(L().takes, *id)); }
    static uint32_t __cdecl IsWall(const uint32_t *id) { return fuzz::DirtyBool(Bit(L().kinds, *id)); }
    static uint32_t __cdecl RoomListed(const worldmath::TileQuadrant *tile, const std::vector<int32_t> *rooms)
    {
        Log("room of %s/%d in %zu", Words(tile, 3).c_str(), reinterpret_cast<const uint8_t *>(tile)[12], rooms->size());
        gSeen.unlisted += !L().listed;
        return fuzz::DirtyBool(L().listed);
    }
    static bool __fastcall Init(cTSUserToolBuyBuild *self, void *, uint32_t a1)
    {
        Log("base init %s", Name(reinterpret_cast<void *>(a1)).c_str());
        self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        return false;
    }
    static void __fastcall ButtonUp(void *, void *, const int32_t *at) { Log("base up at %d %d", at[0], at[1]); }
    static uint32_t __fastcall Affords(void *, void *, int32_t cost)
    {
        Log("money for %d", cost);
        return fuzz::DirtyBool(L().affords);
    }
    static void __fastcall HideCost(cTSUserToolBuyBuild *, void *) { Log("no cost"); }
    static void __fastcall HideSize(cTSUserToolBuyBuild *, void *) { Log("no size"); }
    static void __fastcall ShowCost(cTSUserToolBuyBuild *, void *, int32_t cost) { Log("cost %d", cost); }
    static void __fastcall ShowLength(cTSUserToolBuyBuild *, void *, float length) { Log("length %g", length); }
};

struct Services {
    using Base = cTSUserToolBuyBuild;
    shape::StandIn setPattern{0x6bc024, shape::MemberCode(&cTSUserToolUndoableWallpaper::SetPattern), &Stand::SetPattern};
    shape::StandIn reread{0x6bc236, shape::MemberCode(&cTSUserToolUndoableWallpaper::RereadPatternsBefore),
                          &Stand::Reread};
    shape::StandIn isWall{0x7ef810, &worldcatalog::IsKind0Or3, &Stand::IsWall};
    shape::StandIn takesPattern{0x7ef990, &worldcatalog::UnidentifiedQueryA, &Stand::TakesPattern};
    shape::StandIn roomListed{0x7dd770, &worldlot::TileRoomIsListed, &Stand::RoomListed};
    shape::StandIn init{0x78e15f, shape::VirtualMemberCode(&Base::Init, BuyBuildTable), &Stand::Init};
    shape::StandIn up{0x78e747, shape::VirtualMemberCode(&Base::OnEventUp, BuyBuildTable), &Stand::ButtonUp};
    HelperStandIn affords{0x78e121, &UserToolBuyBuildHelpers::CanAfford, &Stand::Affords,
                          &AsFree<&Stand::Affords>::WithoutSelf};
    HelperStandIn hideCost{0x78e149, &toolindicators::HideCost, &Stand::HideCost, &AsFree<&Stand::HideCost>::WithSelf};
    HelperStandIn hideSize{0x78e154, &toolindicators::HideDimensions, &Stand::HideSize, &AsFree<&Stand::HideSize>::WithSelf};
    HelperStandIn showCost{0x78e7c8, &toolindicators::ShowCost, &Stand::ShowCost, &AsFree<&Stand::ShowCost>::WithSelf};
    HelperStandIn showLength{0x78e7fd, &toolindicators::ShowLength, &Stand::ShowLength,
                             &AsFree<&Stand::ShowLength>::WithSelf};
    Cell appear{0x10de630, reinterpret_cast<void *>(uintptr_t(0x5a5a30))};
    Cell plop{0x10de634, reinterpret_cast<void *>(uintptr_t(0x5a5a34))};
    Services()
    {
        gSeen = {};
        L().pushed.reserve(64); // so that it does not grow during a run, whose blocks are counted
    }
};

// ---- the tool ----

Record *RecordOf(WallTool *tool) { return static_cast<Record *>(tool->mRecord.Get()); }
void LogChanges(const Record &record)
{
    for (const auto &[side, change] : record.mChanges) {
        Log("  %s: %s, fence %d", Words(&side, 6).c_str(), Text(change.mAfter), change.mIsFence);
    }
}

struct MadeTool : Made<WallTool> {
    MadeTool(difftest::Context &ctx, Rng &rng) : Made(ctx, 0x692bd1, 0x692c30)
    {
        ResetWalls(rng);
        W().window.count.Add();
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
        W().worldDb.count.Add();
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        Get()->mMode = int32_t(rng.Below(4)); // the constructor sets none
        for (uint32_t n = rng.Below(3); n; --n) Get()->mDisabledObjectIds.push_back(int32_t(n));
        Replace(34, kToolSlots, [](void *, void *, int32_t x, int32_t y, WallSegment *wall, uint32_t *id) -> uint32_t {
            Log("pick a wall at %d %d, %u", x, y, *id);
            if (L().hit) *wall = L().under, *id = L().underId;
            return fuzz::DirtyBool(L().hit);
        });
        Replace(53, kToolSlots, [](WallTool *self, void *, Record *record) -> void {
            Log("pushes %s, %d", Name(record).c_str(), self->mIsPushing);
            LogChanges(*record);
            // The manager holds it, and the tool is told of the walls that change.
            ++record->mRefCount;
            L().pushed.push_back(record);
            self->UnidentifiedSlot12();
            ++gSeen.pushed;
        });
        Replace(54, kToolSlots, [](void *, void *, uint32_t atCenter) -> void {
            Log("error tooltip %u", atCenter & 0xff);
            ++gSeen.refused;
        });
    }
    ~MadeTool()
    {
        for (Record *const record : L().pushed) {
            Log("%s has count %u", Name(record).c_str(), record->mRefCount);
            record->Release();
        }
        L().pushed.clear();
    }
    void LogState()
    {
        WallTool *const tool = Get();
        Log("tool: %s, pattern %s, mode %d, has wall %d, pushing %d, fence %d", Name(tool->mRecord.Get()).c_str(),
            Text(tool->mPattern), tool->mMode, tool->mHasWall, tool->mIsPushing, tool->mIsFence);
        Log("wall %s, last %s", Words(&tool->mWall, 6).c_str(), Words(&tool->mLastWall, 6).c_str());
        if (tool->mRecord) LogChanges(*RecordOf(tool));
    }
};

enum Step { kInit = 4, kShutdown = 5, kCommand = 11, kWorldChanged = 12, kClassId = 15, kActivate = 38, kButton = 42, kUp = 44,
            kMove = 45, kDeactivate = 49, kCancel = 50 };

void CountSounds(size_t from)
{
    for (size_t i = from; i < gLog.size(); ++i) {
        gSeen.appeared += gLog[i].rfind("sound 1 0x5a5a30", 0) == 0;
        gSeen.plopped += gLog[i].rfind("sound 1 0x5a5a34", 0) == 0;
    }
}

void Run(MadeTool &tool, Rng &rng, Step step)
{
    if (!tool->mRecord && (step == kCommand || step == kButton || step == kMove)) step = kInit; // see the narrowings
    Log("step %d", step);
    if (rng.Chance(70)) {
        L().hit = rng.Chance(85);
        L().under = AnySide(rng);
        L().underId = rng.Chance(40) ? kFenceWallId : 1 + rng.Below(5);
    }
    const int32_t at[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
    tool->mButtonDown = rng.Chance(60);
    tool->mUnidentified4C = uint8_t(rng.Chance(15));
    tool->mAptSubLotToolsDisabled = rng.Chance(25);
    const size_t from = gLog.size();
    switch (step) {
    case kInit: Log("answers %d", tool.Slot<bool>(step, &L().argument.variant)); break;
    case kShutdown: {
        // The undo manager may hold the record too: it is shut down all the same.
        Record *const held = rng.Chance(50) ? RecordOf(tool.Get()) : nullptr;
        if (held) held->AddRef();
        Log("answers %d", tool.Slot<bool>(step));
        if (held) Log("the record's count was %u", held->Release() + 1);
        break;
    }
    case kCommand: tool.Slot<void>(step, (rng.Next() << 16) | rng.Below(6)); break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(step)); break;
    case kButton: tool.Slot<void>(step, rng.Below(8), static_cast<const int32_t *>(at)); break;
    case kUp:
    case kMove: tool.Slot<void>(step, static_cast<const int32_t *>(at)); break;
    case kWorldChanged:
        tool->mIsPushing = rng.Chance(30);
        tool.Slot<void>(step);
        tool->mIsPushing = false;
        break;
    case kActivate:
    case kDeactivate:
    case kCancel: tool.Slot<void>(step); break;
    }
    CountSounds(from);
    tool.LogState();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kInit, kInit, kShutdown, kCommand, kCommand, kWorldChanged, kButton, kButton, kButton,
                                      kUp,   kUp,   kMove,     kMove,    kMove,    kMove,         kMove,   kDeactivate, kCancel};
    return rng.Pick(kSteps);
}
void RequireLaying(difftest::Context &ctx)
{
    fuzz::RequireOccurred(ctx, "a wall was covered", gSeen.covered, 200);
    fuzz::RequireOccurred(ctx, "a covering was heard", gSeen.appeared, 100);
}

void CompareStep(difftest::Context &ctx, Step step, uint32_t rva)
{
    if (shape::GameVTable(WallTool::kVTable)[step] != GameAddress<void>(rva)) ctx.Fail("slot %d is another function", step);
    const Services services;
    CompareSeeded(ctx, 1500, kTrials, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            if (rng.Chance(85)) Run(tool, rng, kInit);
            for (uint32_t n = rng.Below(8); n; --n) Run(tool, rng, AnyStep(rng));
            if (rng.Chance(50)) {
                for (const Step click : {kButton, kMove, kUp}) Run(tool, rng, click);
            }
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    RequireLaying(ctx);
    fuzz::RequireOccurred(ctx, "a release was heard", gSeen.plopped, 100);
    fuzz::RequireOccurred(ctx, "a record was pushed", gSeen.pushed, 100);
    fuzz::RequireOccurred(ctx, "the family could not pay", gSeen.refused, 50);
    fuzz::RequireOccurred(ctx, "the record read the patterns again", gSeen.reread, 50);
    fuzz::RequireOccurred(ctx, "the wall was in another room", gSeen.unlisted, 50);
}

// A step of the tool's that is not in its table: `body(rng, call, tool)` on a tool with a record.
template <class Ours, class Body> void CompareMember(difftest::Context &ctx, uint32_t rva, Ours ours, Body body)
{
    const Services services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, 1000, kTrials, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        Run(tool, rng, kInit);
        tool->mIsFence = rng.Chance(40);
        const size_t from = gLog.size();
        for (uint32_t n = 1 + rng.Below(4); n; --n) {
            tool->mMode = int32_t(rng.Below(4));
            if (gSide) body(rng, [&](auto... args) { return std::invoke(ours, args...); }, tool);
            else body(rng, [&](auto... args) { return original(args...); }, tool);
            tool.LogState();
        }
        CountSounds(from);
    });
    RequireLaying(ctx);
}

// One of the laying functions, for a side or two: `body(rng, call, side, isFence, record)`.
template <class Ours, class Body>
void CompareLaying(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    const Services services;
    Compare(ctx, rva, ours, outcomes, fuzz::SeedCount(kTrials), [&](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        ResetWalls(rng);
        Record record;
        gNames[&record] = "record";
        for (uint32_t n = 1 + rng.Below(2); n; --n) {
            const WallSegment side = AnySide(rng);
            body(rng, call, side, rng.Chance(35), &record);
        }
        LogChanges(record);
    });
}

} // namespace

// ==== making it ====

DIFF_TEST(WallpaperTool_Constructor, 0x692bd1)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        tool->mMode = 0;
        Log("mask %u, count %u, down %d", tool->mButtonMask, tool->mRefCount, tool->mButtonDown);
        tool.LogState();
    });
}
DIFF_TEST(WallpaperTool_Create, 0x693071)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x693071);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? static_cast<void *>(WallTool::Create()) : create();
        auto *const tool = static_cast<WallTool *>(made);
        Log("table %d count %u mask %u, %s, wall %d", HasTable(made, 0, WallTool::kVTable), tool->mRefCount, tool->mButtonMask,
            Name(tool->mRecord.Get()).c_str(), tool->mHasWall);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        DestructorOf(made)(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// With a record held here and by the undo manager.
DIFF_TEST(WallpaperTool_Destructor, 0x692c30)
{
    const Services services;
    CompareSeeded(ctx, 2, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            if (rng.Chance(70)) Run(tool, rng, kInit);
            if (tool->mRecord && rng.Chance(50)) {
                ++RecordOf(tool.Get())->mRefCount;
                L().pushed.push_back(RecordOf(tool.Get()));
            }
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(WallpaperTool_DeletingDestructor, 0x692c6c)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x693071);
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(WallTool::Create()) : create();
        if (rng.Chance(60)) static_cast<WallTool *>(block)->mRecord = new Record;
        const uint32_t flags = rng.Below(4); // bit 0 alone says whether the block goes
        void *const result = DestructorOf(block)(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(WallTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== its slots ====

DIFF_TEST(WallpaperTool_Init, 0x6930ac) { CompareStep(ctx, kInit, 0x6930ac); }
DIFF_TEST(WallpaperTool_Shutdown, 0x69326b) { CompareStep(ctx, kShutdown, 0x69326b); }
DIFF_TEST(WallpaperTool_Command, 0x693287) { CompareStep(ctx, kCommand, 0x693287); }
DIFF_TEST(WallpaperTool_WorldChanged, 0x69332c) { CompareStep(ctx, kWorldChanged, 0x69332c); }
DIFF_TEST(WallpaperTool_ClassId, 0x6930a6) { CompareStep(ctx, kClassId, 0x6930a6); }
DIFF_TEST(WallpaperTool_OnActivateTool, 0x692cac) { CompareStep(ctx, kActivate, 0x692cac); }
DIFF_TEST(WallpaperTool_OnButtonEvent, 0x693104) { CompareStep(ctx, kButton, 0x693104); }
DIFF_TEST(WallpaperTool_OnEventUp, 0x693191) { CompareStep(ctx, kUp, 0x693191); }
DIFF_TEST(WallpaperTool_OnEventMove, 0x69324e) { CompareStep(ctx, kMove, 0x69324e); }
DIFF_TEST(WallpaperTool_OnDeactivateTool, 0x693049) { CompareStep(ctx, kDeactivate, 0x693049); }
DIFF_TEST(WallpaperTool_Slot50, 0x692c8e) { CompareStep(ctx, kCancel, 0x692c8e); }

// ==== its steps ====

DIFF_TEST(WallpaperTool_Lay, 0x6932db)
{
    CompareMember(ctx, 0x6932db, &WallTool::Lay, [](Rng &rng, auto call, MadeTool &tool) {
        tool->mWall = AnySide(rng);
        call(tool.Get());
    });
}
DIFF_TEST(WallpaperTool_LayWall, 0x692cb7)
{
    CompareMember(ctx, 0x692cb7, &WallTool::LayWall, [](Rng &rng, auto call, MadeTool &tool) {
        const WallSegment side = AnySide(rng);
        call(tool.Get(), &side);
    });
}
DIFF_TEST(WallpaperTool_LayRun, 0x692e80)
{
    CompareMember(ctx, 0x692e80, &WallTool::LayRun, [](Rng &rng, auto call, MadeTool &tool) {
        const WallSegment side = AnySide(rng);
        call(tool.Get(), &side);
    });
}

// ==== the walls ====

DIFF_TEST(WallpaperLaying_DefaultPattern, 0x79c5de)
{
    CompareLaying(ctx, 0x79c5de, &wallpaperlaying::DefaultPattern, 40,
                  [](Rng &, auto call, const WallSegment &side, bool isFence, Record *) {
                      WorldName name{"none"};
                      Log("answers its argument %d", call(&name, &side, isFence) == &name);
                      Log("%s", Text(name));
                  });
}
DIFF_TEST(WallpaperLaying_CoverWall, 0x79c6ba)
{
    CompareLaying(ctx, 0x79c6ba, &wallpaperlaying::CoverWall, 500,
                  [](Rng &rng, auto call, const WallSegment &side, bool isFence, Record *record) {
                      const WorldName pattern{rng.Pick(kPatterns)};
                      Log("%d", call(&pattern, &side, record, isFence, rng.Next()));
                  });
    fuzz::RequireOccurred(ctx, "a wall was covered", gSeen.covered, 200);
}
DIFF_TEST(WallpaperLaying_CoverRun, 0x79c76b)
{
    uint64_t whole = 0, some = 0;
    CompareLaying(ctx, 0x79c76b, &wallpaperlaying::CoverRun, 1000,
                  [&](Rng &rng, auto call, const WallSegment &side, bool isFence, Record *record) {
                      const WorldName pattern{rng.Pick(kPatterns)};
                      const size_t before = record->mChanges.size();
                      Log("%d", call(&pattern, &side, record, isFence, rng.Next()));
                      const size_t laid = record->mChanges.size() - before;
                      whole += laid == size_t(L().count);
                      some += laid && laid < size_t(L().count);
                  });
    fuzz::RequireOccurred(ctx, "a whole ring was covered", whole, 100);
    fuzz::RequireOccurred(ctx, "a part of a ring was covered", some, 100);
}
DIFF_TEST(WallpaperLaying_StripWall, 0x79c660)
{
    CompareLaying(ctx, 0x79c660, &wallpaperlaying::StripWall, 500,
                  [](Rng &rng, auto call, const WallSegment &side, bool isFence, Record *record) {
                      Log("%d", call(&side, record, isFence, rng.Next()));
                  });
    fuzz::RequireOccurred(ctx, "a wall was covered", gSeen.covered, 200);
}
DIFF_TEST(WallpaperLaying_StripRun, 0x79c68d)
{
    CompareLaying(ctx, 0x79c68d, &wallpaperlaying::StripRun, 500,
                  [](Rng &rng, auto call, const WallSegment &side, bool isFence, Record *record) {
                      Log("%d", call(&side, record, isFence, rng.Next()));
                  });
    fuzz::RequireOccurred(ctx, "a wall was covered", gSeen.covered, 200);
}
