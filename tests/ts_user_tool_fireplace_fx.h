#pragma once
// The lot the fireplace tool's tests run on (tests/ts_user_tool_fireplace.cpp), over the object tool's world
// (tests/user_tool_object_fx.h): fireplaces and chimneys that tell their links, the records that take them away and make new
// ones, the catalogue's fireplaces, and the tool itself, which is larger than the world's own.
//
// Getters answer from the state and from their arguments; what changes something is logged. The object tool's own slots and
// helpers, the records' steps and the placement rules are stood in on both sides (each has tests of its own).
#include "user_tool_object_derived_fx.h"

#include "ifaces/GscObjectDefTableStub.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/ObjectTrackerHostStub.h"
#include "ifaces/TokenObjectInfoStub.h"
#include "ifaces/cITSObjectSelectorStub.h"
#include "ifaces/cTSObjectStub.h"
#include "rz/StaticGetters.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/cTSUserToolElevator.h"
#include "ts/cTSUserToolFireplace.h"
#include "world/WorldHeights.h"
#include "world/WorldStructureQueries.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <vector>

#pragma comment(linker, "/alternatename:_FireplaceToolTable=??_7cTSUserToolFireplace@@6B@")
#pragma comment(linker, "/alternatename:_FireplaceBaseTable=??_7cTSUserToolObject@@6B@")
extern "C" void *const FireplaceToolTable[], *const FireplaceBaseTable[];

namespace fireplacefx {

using namespace derivedfx;

using Fireplace = cTSUserToolFireplace;
using Base = cTSUserToolObject;
using Record = cTSUserToolUndoableObject;
using RecordRef = cRZAutoRefCount<Record>;
using Records = Fireplace::Records;
using nTSWorld::WorldTile;
using worldstructure::WallSegment;

constexpr int kFirstId = 200;     // of the lot's objects
constexpr int kLotObjects = 260;  // the scenario's, then the ones that are made
constexpr int kLotRecords = 200;
constexpr int kMostParts = 3;
constexpr int kProducts = 4;
constexpr int kNever = 1 << 20;

// The definitions' guids by their names.
constexpr const char *kNames[] = {"Mantle One", "Mantle Two", "Column",      "hearth 1", "hearth 2",
                                  "top 1",      "top 2",      "top fp 1",    "top fp 2", "foundation 1",
                                  "unknown"};
constexpr uint32_t kFirstNameGuid = 0x4000;

struct LotObject;
class LotTracker final : public ifaces::ObjectTrackerHostStub<LotTracker> {
public:
    TOOLFX_UNASKED
    Counted count;
    LotObject *object;
    LotTracker *lead, *next;
    int32_t altTile[3];
    uint32_t AddRef() override { return count.Add(); }
    uint32_t Release() override { return count.Drop(); }
    ifaces::ObjectTrackerHost *GetLeadHost() override { return lead; }
    ifaces::ObjectTrackerHost *GetNextHost() override { return next; }
    ifaces::cTSObject *GetMainObject() override;
    void GetAltTilePosition(int32_t *y, int32_t *x, int32_t *level) override
    {
        *x = altTile[0], *y = altTile[1], *level = altTile[2];
    }
};
class LotInfo final : public ifaces::TokenObjectInfoStub<LotInfo> {
public:
    TOOLFX_UNASKED
    uint32_t dataId;
    LotInfo *linked;
    char name[24];
    ifaces::TokenObjectInfo *GetLinkedInfo() override { return linked; }
    uint32_t GetDataId() override { return dataId; }
    char *GetCatalogName() override { return name; }
};

struct LotObject final : ifaces::cTSObjectStub<LotObject> {
    TOOLFX_UNASKED
    static constexpr int kSlots = 3;

    int id;
    Counted count;
    bool multiTile, linked, elevator, isNew;
    float x, y;
    int32_t level, facing;
    float standing;
    uint16_t price;
    int32_t kind, below, above; // its link data
    LotTracker tracker;
    LotInfo info, master;
    bool hasModel;
    FakeModel model;
    int slotCount;
    bool hasSlot[kSlots];
    Plain slot[kSlots]; // index: the id of what stands in it
    LotObject *held[kSlots], *container;
    int containerSlot;
    uint32_t materialCount;
    Plain *materials[2];
    std::vector<Plain *> applied;

    uint8_t QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != kTrackerIid) Die("lot object interface", std::to_string(iid).c_str());
        if (!multiTile) return 0;
        tracker.count.Add();
        *out = &tracker;
        return 1;
    }
    uint32_t AddRef() override { return count.Add(); }
    uint32_t Release() override { return count.Drop(); }
    uint8_t FindModelInterface(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId != 0xfa1c39f7 || iid != 0xfa1c39ed) Die("lot object model", std::to_string(iid).c_str());
        if (!hasModel) return 0;
        model.count.Add();
        *out = &model;
        return 1;
    }
    uint16_t GetAttribute(uint32_t index) override
    {
        if (index == 0x29) return price;
        if (index == 0x3b) return elevator ? 0x76 : 0x25;
        Die("lot object attribute", std::to_string(index).c_str());
    }
    void SetAttribute(uint32_t index, uint32_t value) override
    {
        Log("%s attribute %#x is %#x", Name(this).c_str(), index, value & 0xffff);
        if (index == 0x29) price = uint16_t(value);
    }
    void SetArgument(uint32_t index, uint32_t value) override
    {
        Log("%s argument %u is %#x", Name(this).c_str(), index, value & 0xffff);
    }
    uint8_t NotifyObjectEvent(uint32_t event, uint32_t subject, void *args, uint32_t a, uint32_t b) override
    {
        Log("%s event %#x %u %s %u %u", Name(this).c_str(), event, subject & 0xffff, Words(args, 2).c_str(), a, b);
        return 1;
    }
    int16_t GetCategory() override { return int16_t(level); }
    void *GetDefinitionKey(void *out) override
    {
        const WorldPoint at{x, y, level};
        std::memcpy(out, &at, sizeof(at));
        return out;
    }
    int32_t GetFacingNotch() override { return facing; }
    float GetStandingHeight() override { return standing; }
    float *GetPlacedPosition(float *out) override // for the reports of errors
    {
        out[0] = x, out[1] = y, out[2] = standing;
        return out;
    }
    uint16_t GetObjectId() override { return uint16_t(id); }
    ifaces::TokenObjectInfo *GetObjectInfo() override { return &info; }
    uint8_t ForwardsPrimitives() override { return fuzz::DirtyBool(multiTile) & 0xff; }
    uint32_t GetSlotCount() override { return uint32_t(slotCount); }
    void *GetSlot(int32_t index) override { return hasSlot[index] ? &slot[index] : nullptr; }
    ifaces::cTSObject *GetSlotObject(int32_t index) override { return held[index]; }
    uint32_t GetMaterialOverrideCount() override { return materialCount; }
    void *GetMaterialOverrideAt(uint32_t index) override { return materials[index]; }
    // The original puts the materials on twice in places: what is on in the end counts.
    bool ApplyMaterialOverride(void *material) override
    {
        for (Plain *const on : applied) {
            if (on == material) return true;
        }
        applied.push_back(static_cast<Plain *>(material));
        return true;
    }
};
inline ifaces::cTSObject *LotTracker::GetMainObject() { return object; }

class LotTable final : public ifaces::GscObjectTableStub<LotTable> {
public:
    TOOLFX_UNASKED
    void *FindObject(int32_t id) override;
};
class LotSelector final : public ifaces::cITSObjectSelectorStub<LotSelector> {
public:
    TOOLFX_UNASKED
    uint32_t guid;
    uint32_t GetGUID() override { return guid; }
};
class LotDefinitions final : public ifaces::GscObjectDefTableStub<LotDefinitions> {
public:
    TOOLFX_UNASKED
    LotSelector selector[std::size(kNames)];
    uint32_t missing; // bit: of kNames
    void *SelectByName(const char *name) override
    {
        for (size_t i = 0; i < std::size(kNames); ++i) {
            if (std::strcmp(name, kNames[i]) != 0) continue;
            selector[i].guid = kFirstNameGuid + uint32_t(i);
            return Bit(missing, uint32_t(i)) ? nullptr : &selector[i];
        }
        Die("definition", name);
    }
};

// A product of the catalogue: its interface's table, its virtual base pointer and the base that keeps its count.
struct Mantle {
    void **vt;
    const int32_t *bases;
    Plain base;
    int index;
};

struct TileEntry {
    int32_t x, y, level;
    LotObject *object;
};

struct Lot {
    LotObject object[kLotObjects];
    int used;
    FakeUndoable record[kLotRecords];
    int nextRecord;
    LotTable table;
    LotDefinitions definitions;
    Plain globals, catalog, roofs, partitions, worldDb, undoManager;
    Mantle product[kProducts];
    int productCount;
    uint8_t names[kProducts][5]; // the products' objects, of kNames

    std::vector<LotObject *> chain;  // the leads, from the bottom to the top
    LotObject *held, *other;         // the fireplace in hand, and the linked object
    LotObject *behind;               // of the chain, at the held one's back; may be null
    std::vector<TileEntry> onTile;   // what the tiles list
    LotObject *clutter;              // and these besides
    int clutterCount;

    uint32_t rooms, roofed, walls, sunken, deck; // bit (hash)
    int32_t builtTo;                             // the levels under it have a building
    float wallHeight, roofHeight;
    bool noPartitions;
    int refuseAt, emptyAt, asked, created; // the part that may not stand there; that is not made
    bool baseAnswer, mayDelete, mayMove, mayPickUp, affords, creates, createsNothing;
    FakeModel *pointed;
    int32_t pickedId;
};
inline Lot &L()
{
    static Lot lot;
    return lot;
}

struct Seen {
    uint64_t parts, refused, rebuilt, removed, contents;
};
inline Seen gSeen;

inline void *LotTable::FindObject(int32_t id)
{
    const int index = id - kFirstId;
    return index >= 0 && index < L().used ? &L().object[index] : nullptr;
}

// The tool of the test: the world's own, with the fireplace's members after it.
alignas(8) inline uint8_t gBlock[sizeof(Fireplace)];
inline Fireplace *Hearth() { return reinterpret_cast<Fireplace *>(gBlock); }

inline bool IsLotObject(const void *object)
{
    const auto *const at = static_cast<const uint8_t *>(object);
    return at >= reinterpret_cast<uint8_t *>(L().object) && at < reinterpret_cast<uint8_t *>(L().object + kLotObjects);
}
inline FakeUndoable *AsFake(Record *record) { return reinterpret_cast<FakeUndoable *>(record); }
inline void SetObject(FakeUndoable &record, LotObject *object)
{
    std::memcpy(static_cast<void *>(&record.Object()->mObject), &object, sizeof(object));
}
inline ifaces::cTSObject *AsObject(LotObject *object) { return object; }

struct LotTables {
    Table globals = T().globals, catalog, product, productBase, roofs, partitions = T().partitions, worldDb = T().worldDb,
          undoManager = T().undoManager, slot, tool = T().tool;
    LotTables();
};
inline LotTables &LotT()
{
    static LotTables tables;
    return tables;
}

// The next object of the pool, on its own.
inline LotObject *NewObject(const char *kind)
{
    Lot &lot = L();
    if (lot.used == kLotObjects) Die("lot objects", "one too many");
    static const int32_t bases[2] = {-4, int32_t(offsetof(FakeModel, aggregate)) - 4};
    const int index = lot.used++;
    LotObject &o = lot.object[index];
    o.id = kFirstId + index;
    o.count = {};
    o.multiTile = o.linked = o.elevator = o.isNew = false;
    o.x = o.y = o.standing = 0.0f;
    o.level = o.facing = 0;
    o.price = 0;
    o.kind = 0;
    o.below = o.above = Fireplace::kNoObject;
    o.hasModel = true;
    o.slotCount = 0;
    o.container = nullptr;
    o.materialCount = 0;
    o.applied.clear();
    o.info.dataId = 7;
    o.info.linked = &o.master;
    o.master.dataId = 0x5000u + uint32_t(index);
    std::strcpy(o.master.name, "no fireplace");
    o.tracker.object = &o;
    o.tracker.lead = &o.tracker;
    o.tracker.next = nullptr;
    o.tracker.count = {};
    for (int32_t &at : o.tracker.altTile) at = 0;
    for (int s = 0; s < LotObject::kSlots; ++s) {
        o.hasSlot[s] = false;
        o.held[s] = nullptr;
        o.slot[s] = Plain{};
        o.slot[s].vt = LotT().slot.Slots();
    }
    Register(&o, &o.count, kind, o.id);
    Register(&o.tracker, &o.tracker.count, "lot tracker", o.id);
    FakeModel &m = o.model;
    m = {};
    m.vt = T().model.Slots();
    m.bases = bases;
    m.aggregate = {T().aggregate.Slots(), &m};
    m.id = o.id;
    m.owner = reinterpret_cast<FakeObject *>(&o);
    Register(&m, &m.count, "lot model", o.id);
    return &o;
}
// Makes the object and the next ones of the pool one object of several tiles.
inline void Join(LotObject *lead, int parts)
{
    for (int i = 0; i < parts; ++i) {
        lead[i].multiTile = true;
        lead[i].tracker.lead = &lead->tracker;
        lead[i].tracker.next = i + 1 < parts ? &lead[i + 1].tracker : nullptr;
        lead[i].tracker.altTile[0] = lead->facing % 4 == 0 ? i : 0;
        lead[i].tracker.altTile[1] = lead->facing % 4 == 0 ? 0 : i;
        lead[i].tracker.altTile[2] = 0;
    }
}
template <class Do> void ForParts(LotObject *lead, Do act)
{
    LotTracker *part = &lead->tracker;
    for (int i = 0; part; ++i, part = part->next) act(part->object, i);
}

inline LotTables::LotTables()
{
    for (Table *const table : {&catalog, &productBase, &roofs, &slot}) Refs(*table);
    globals.On(16, [](Plain *, void *) -> void * { return &L().catalog; })
        .On(24, [](Plain *, void *) -> void * { return &L().definitions; })
        .On(26, [](Plain *, void *) -> void * { return &L().table; });
    catalog.On(55, [](Plain *, void *) -> uint32_t { return uint32_t(L().productCount); })
        .On(56, [](Plain *, void *, uint32_t index) -> void * { return &L().product[index]; })
        .On(57, [](Plain *, void *, uint32_t key) -> void * { return &L().product[key % kProducts]; });
    product.On(7, [](Mantle *self, void *) -> const char * { return kNames[L().names[self->index][0]]; })
        .On(8, [](Mantle *self, void *) -> const char * { return kNames[L().names[self->index][1]]; })
        .On(9, [](Mantle *self, void *) -> const char * { return kNames[L().names[self->index][2]]; })
        .On(10, [](Mantle *self, void *) -> const char * { return kNames[L().names[self->index][3]]; })
        .On(11, [](Mantle *self, void *) -> const char * { return kNames[L().names[self->index][4]]; });
    roofs
        .On(24, [](Plain *, void *, float x, float y, int32_t *level, bool eaves) -> float {
            if (level || !eaves) Die("roof height", "arguments");
            return L().roofHeight + 0.25f * float(int32_t(std::floor(x) * 3.0f + std::floor(y)) & 7);
        })
        .On(31, [](Plain *, void *, const float *point, bool eaves) -> uint32_t {
            if (!eaves) Die("roof at", "eaves");
            return fuzz::DirtyBool(Bit(L().roofed, PointHash(point)));
        });
    partitions
        .On(44, [](Plain *, void *, const WallSegment *segment) -> uint32_t {
            return fuzz::DirtyBool(Bit(L().walls, PointHash(&segment->from.x) + 3 * PointHash(&segment->to.x)));
        })
        .On(80, [](Plain *, void *, const float *point, int32_t kind, bool exact) -> uint32_t {
            if (kind != 1 || !exact) Die("room at", "arguments");
            return 0xabc00000u | (Bit(L().rooms, PointHash(point)) ? 6u : 0u);
        });
    worldDb
        .On(7, [](Plain *, void *, int32_t low, int32_t high) -> void {
            Log("levels %d %d", low, high);
            W().minLevel = low, W().maxLevel = high;
        })
        .On(36, [](Plain *, void *) -> void * { return &L().roofs; })
        .On(39, [](Plain *, void *) -> void * { return L().noPartitions ? nullptr : &L().partitions; })
        .On(65, [](Plain *, void *, const WorldTile *tile) -> int32_t {
            int32_t count = L().clutterCount;
            for (const TileEntry &e : L().onTile) count += e.x == tile->x && e.y == tile->y && e.level == tile->level;
            return count;
        })
        .On(67, [](Plain *, void *, int32_t index, const WorldTile *tile, bool footprints) -> int32_t {
            if (!footprints) Die("object at", "footprints");
            for (const TileEntry &e : L().onTile) {
                if (e.x == tile->x && e.y == tile->y && e.level == tile->level && index-- == 0) return e.object->id;
            }
            return L().clutter->id;
        })
        .On(95, [](Plain *, void *) -> float { return L().wallHeight; });
    undoManager.On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
        Lot &lot = L();
        if (lot.nextRecord == kLotRecords) Die("lot records", "one too many");
        FakeUndoable &made = lot.record[lot.nextRecord];
        std::memset(made.bytes, 0, sizeof(made.bytes));
        SetTable(made.bytes, T().record);
        made.count = {};
        Register(&made, &made.count, "lot record", lot.nextRecord++);
        Log("new record %#x: %s", classId, Name(&made).c_str());
        made.count.Add();
        *out = &made;
    });
    slot.On(4, [](Plain *self, void *) -> uint32_t { return 0x7fff0000u | uint16_t(self->index); });

    tool.On(49, [](void *, void *) -> void { Log("deactivate"); })
        .On(52, [](void *, void *, int32_t x, int32_t y, float *point, float *distance) -> void * {
            Log("pick near %d %d %d", x, y, distance == nullptr);
            point[0] = point[1] = point[2] = 1.0f;
            return L().pointed;
        })
        .On(53, [](void *, void *, void *record) -> void { Log("push %s", Name(record).c_str()); })
        .On(54, [](void *, void *, bool atCenter) -> void { Log("error tooltip %d", atCenter); })
        .On(63, [](void *, void *, int32_t cost) -> uint32_t {
            Log("affords %d", cost);
            return fuzz::DirtyBool(L().affords);
        })
        .On(65, [](void *, void *) -> uint32_t {
            Log("start listening");
            return fuzz::DirtyBool(L().baseAnswer);
        })
        .On(66, [](void *, void *) -> uint32_t {
            Log("create records");
            return fuzz::DirtyBool(L().baseAnswer);
        })
        .On(69, [](void *, void *) -> uint32_t {
            Log("create the object of %#x", Hearth()->mObjectGuid);
            if (Record *const record = Hearth()->mUndoable.Get()) {
                SetObject(*AsFake(record), L().createsNothing ? nullptr : NewObject("placed"));
            }
            return fuzz::DirtyBool(L().creates);
        })
        .On(80, [](void *, void *, void *model) -> uint32_t {
            Log("may pick up %s", Name(model).c_str());
            Hearth()->mPickedObjectId = L().pickedId;
            return fuzz::DirtyBool(L().mayPickUp);
        })
        .On(89, [](void *, void *) -> int32_t { return 1234; })
        .On(91, [](void *, void *, GroundCursorPos *out, const GroundCursorPos *in) -> void * {
            *out = {in->x + 1.0f, in->y + 2.0f, in->level};
            return out;
        });
}

// ---- the scenario ----

inline void StepBack(int32_t facing, float *x, float *y)
{
    if (facing == 0) *y -= 1.0f;
    if (facing == 2) *x += 1.0f;
    if (facing == 4) *y += 1.0f;
    if (facing == 6) *x -= 1.0f;
}

// An object of `parts` tiles in a row across its facing.
inline LotObject *Build(Rng &rng, const char *name, int parts, int32_t kind, float x, float y, int32_t level, int32_t facing)
{
    LotObject *const lead = NewObject(name);
    for (int i = 1; i < parts; ++i) NewObject(name);
    const uint16_t price = uint16_t(rng.Chance(80) ? rng.Below(3000) : 0xff00 + rng.Below(200));
    for (int i = 0; i < parts; ++i) {
        LotObject &o = lead[i];
        o.kind = kind;
        o.linked = kind != 0;
        o.x = x + (facing % 4 == 0 ? float(i) : 0.0f);
        o.y = y + (facing % 4 == 0 ? 0.0f : float(i));
        o.level = level;
        o.facing = facing;
        o.price = price;
        o.hasModel = rng.Chance(80);
        o.materialCount = rng.Below(3);
        for (Plain *&material : o.materials) material = &W().material[rng.Below(4)];
    }
    if (parts > 1 || rng.Chance(80)) Join(lead, parts);
    return lead;
}
// Things that stand in the slots of an object.
inline void Fill(Rng &rng, LotObject *object)
{
    object->slotCount = int(rng.Below(LotObject::kSlots + 1));
    for (int s = 0; s < object->slotCount; ++s) {
        object->hasSlot[s] = rng.Chance(85);
        if (rng.Chance(25)) continue;
        LotObject *const occupant = NewObject("occupant");
        object->slot[s].index = occupant->id;
        if (rng.Chance(15)) object->slot[s].index = 77; // an id no object has
        if (rng.Chance(10)) continue;
        object->held[s] = occupant;
        occupant->container = object;
        occupant->containerSlot = s;
    }
}
inline void LinkParts(const std::vector<LotObject *> &chain)
{
    for (size_t i = 0; i < chain.size(); ++i) {
        const int32_t below = i > 0 ? chain[i - 1]->id : Fireplace::kNoObject;
        const int32_t above = i + 1 < chain.size() ? chain[i + 1]->id : Fireplace::kNoObject;
        ForParts(chain[i], [&](LotObject *part, int) { part->below = below, part->above = above; });
    }
}

// The record in the tool's reference is about the object (null: there is no record).
inline void SetInHand(cRZAutoRefCount<Record> &ref, int index, LotObject *object)
{
    FakeUndoable &record = W().record[index];
    if (!ref) HoldRecord(ref, index);
    SetObject(record, object);
}

inline void ResetLot(Rng &rng)
{
    World &w = W();
    Lot &lot = L();
    LotTables &t = LotT();
    lot.used = lot.nextRecord = 0;
    Place(lot.globals, t.globals, "globals");
    Place(lot.catalog, t.catalog, "catalog");
    Place(lot.roofs, t.roofs, "roofs");
    Place(lot.partitions, t.partitions, "lot partitions");
    Place(lot.worldDb, t.worldDb, "lot world");
    Place(lot.undoManager, t.undoManager, "lot undomanager");
    for (int i = 0; i < kProducts; ++i) {
        static const int32_t bases[2] = {-4, int32_t(offsetof(Mantle, base)) - 4};
        lot.product[i] = {t.product.Slots(), bases, {}, i};
        Place(lot.product[i].base, t.productBase, "product", i);
        lot.names[i][0] = uint8_t(rng.Below(3));
        lot.names[i][1] = uint8_t(rng.Chance(90) ? 3 + rng.Below(2) : 10);
        lot.names[i][2] = uint8_t(rng.Chance(90) ? 5 + rng.Below(2) : 10);
        lot.names[i][3] = uint8_t(rng.Chance(90) ? 7 + rng.Below(2) : 10);
        lot.names[i][4] = uint8_t(rng.Chance(90) ? 9 : 10);
    }
    lot.productCount = int(rng.Below(kProducts + 1));
    lot.definitions.missing = (1u << 10) | (Mask(rng) & Mask(rng) & Mask(rng) & 0x3ff);

    const auto some = [&rng](uint32_t percent) { return rng.Chance(percent) ? Mask(rng) & Mask(rng) : 0u; };
    lot.rooms = some(50);
    lot.roofed = some(50);
    lot.walls = some(30);
    lot.sunken = some(20);
    lot.deck = some(70);
    lot.noPartitions = rng.Chance(5);
    w.minLevel = -int32_t(rng.Below(2));
    w.maxLevel = int32_t(rng.Below(5));
    lot.builtTo = int32_t(rng.Below(6));
    lot.wallHeight = rng.Chance(75) ? -8.0f : rng.Chance(50) ? 2.4f : 0.3f * float(rng.Below(8));
    lot.roofHeight = rng.Chance(80) ? rng.Quarter(0, 24) : -4.0f;
    lot.refuseAt = rng.Chance(60) ? kNever : int(rng.Below(10));
    lot.emptyAt = kNever;
    lot.asked = lot.created = 0;
    lot.baseAnswer = rng.Chance(85);
    lot.mayDelete = rng.Chance(75);
    lot.mayMove = rng.Chance(75);
    lot.mayPickUp = rng.Chance(90);
    lot.affords = rng.Chance(80);
    lot.creates = rng.Chance(92);
    lot.createsNothing = rng.Chance(8);

    // A chain: fireplaces on some levels, each under the chimney's segment of the level, and the top parts; or a column.
    const int parts = 1 + int(rng.Below(kMostParts));
    int32_t facing = rng.Chance(95) ? int32_t(rng.Below(4)) * 2 : int32_t(rng.Below(8));
    const float x = 12.0f + rng.Quarter(0, 32), y = 12.0f + rng.Quarter(0, 32);
    int32_t level = int32_t(rng.Below(3));
    lot.chain.clear();
    if (rng.Chance(20)) {
        lot.chain.push_back(Build(rng, "column", parts, Fireplace::kColumn, x, y, level, facing));
        ++level;
    }
    for (uint32_t levels = rng.Below(4); levels; --levels, ++level) {
        if (rng.Chance(45)) {
            const int32_t turned = rng.Chance(80) ? facing : (facing + 2) & 7;
            float back[2] = {0.0f, 0.0f};
            StepBack(turned, &back[0], &back[1]);
            lot.chain.push_back(Build(rng, "fireplace", parts, Fireplace::kFireplace, x - back[0], y - back[1], level, turned));
            Fill(rng, lot.chain.back());
        }
        lot.chain.push_back(Build(rng, "segment", parts, Fireplace::kChimney, x, y, level,
                                  rng.Chance(85) ? facing : (facing + 4) & 7));
        if (rng.Chance(15)) Fill(rng, lot.chain.back());
    }
    for (int i = 0, tops = 1 + int(rng.Below(3)); i < tops; ++i) {
        LotObject *const top = Build(rng, "top", parts, Fireplace::kChimneyTop, x, y, level, facing);
        ForParts(top, [&](LotObject *part, int) { part->standing = float(i) + (rng.Chance(5) ? 0.5f : 0.0f); });
        lot.chain.push_back(top);
    }
    LinkParts(lot.chain);

    // The fireplace in hand, with its back to one of them or to nothing.
    lot.behind = rng.Chance(70) ? lot.chain[rng.Below(uint32_t(lot.chain.size()))] : nullptr;
    if (rng.Chance(75)) facing = (facing + (rng.Chance(80) ? 0 : 4)) & 7;
    else facing = int32_t(rng.Below(8));
    const int heldParts = rng.Chance(85) ? parts : 1 + int(rng.Below(kMostParts));
    const int32_t heldLevel = lot.behind ? lot.behind->level : int32_t(rng.Below(4));
    const int32_t kind = rng.Chance(75) ? Fireplace::kFireplace : rng.Chance(80) ? Fireplace::kColumn : 0;
    lot.held = Build(rng, "held", heldParts, kind, x, y, heldLevel, facing);
    lot.other = Build(rng, "other", 1 + int(rng.Below(2)), rng.Chance(50) ? 4 : 1, 3.0f, 4.0f, 0, int32_t(rng.Below(8)));
    lot.clutter = NewObject("clutter");
    lot.clutter->linked = rng.Chance(50);
    lot.clutter->kind = rng.Chance(20) ? int32_t(rng.Below(8)) : 0;
    lot.clutterCount = rng.Chance(75) ? 0 : 1 + int(rng.Below(2));
    lot.onTile.clear();
    ForParts(lot.held, [&](LotObject *part, int i) {
        float back[2] = {part->x, part->y};
        StepBack(part->facing, &back[0], &back[1]);
        if (!lot.behind || rng.Chance(5)) return;
        LotObject *there = lot.behind;
        ForParts(lot.behind, [&](LotObject *other, int k) {
            if (k == i) there = other;
        });
        lot.onTile.push_back({int32_t(std::floor(back[0])), int32_t(std::floor(back[1])), part->level, there});
        if (rng.Chance(5)) lot.onTile.push_back(lot.onTile.back());
    });
    lot.pointed = rng.Chance(92) ? &lot.held->model : nullptr;
    lot.pickedId = Fireplace::kNoObject;
    // A chimney may go through most of what stands on the tiles.
    for (FakeObject &object : w.object) object.attribute[0x2a] = uint16_t(object.attribute[0x2a] & ~1) | (rng.Chance(97) ? 1 : 0);
}

inline void Construct(Records &records) { ::new (static_cast<void *>(&records)) Records; }

// A record of the pool that is about a new object.
inline RecordRef NewRecord(LotObject *object)
{
    RecordRef made;
    LotT();
    void *out = nullptr;
    reinterpret_cast<void(__thiscall *)(void *, uint32_t, void **)>(L().undoManager.vt[3])(&L().undoManager, 0, &out);
    std::memcpy(static_cast<void *>(&made), &out, sizeof(out));
    SetObject(*static_cast<FakeUndoable *>(out), object);
    static_cast<FakeUndoable *>(out)->Object()->mObjectGuid = 100u + uint32_t(L().nextRecord) * 3u;
    return made;
}

// The tool's block: the world's tool, which Reset filled, and the fireplace's members with some records in them.
inline void ResetFireplace(Rng &rng)
{
    ResetLot(rng);
    std::memset(gBlock, 0xcd, sizeof(gBlock));
    std::memcpy(gBlock, W().tool, sizeof(W().tool));
    SetTable(gBlock, LotT().tool);
    gNames[gBlock] = "tool";
    Fireplace *const tool = Hearth();
    tool->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&L().undoManager);
    tool->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&L().worldDb);
    tool->mAptToolsDisabled = rng.Chance(12);
    tool->mReleasePlaces = rng.Chance(50);
    tool->mPlacesMore = rng.Chance(50);
    tool->mLinkedObjectActive = tool->mHasDefinition && tool->mHasLinkedDefinition && rng.Chance(15);
    SetInHand(tool->mUndoable, 0, rng.Chance(96) ? L().held : nullptr);
    SetInHand(tool->mLinkedUndoable, 1, L().other);

    // The odd ones make objects of two tiles.
    tool->mGuids = {0x610 + rng.Below(2), 0x620 + rng.Below(2), 0x630 + rng.Below(2), 0x640 + rng.Below(2)};
    tool->mPickedObjectId = 0x33;
    tool->mRefusal = 0x44;
    for (Records *const records :
         {&tool->mPlacedParts, &tool->mRebuiltParts, &tool->mRemovedParts, &tool->mReplacedParts}) {
        Construct(*records);
        if (rng.Chance(40)) continue;
        for (uint32_t n = rng.Below(6); n; --n) records->push_back(NewRecord(NewObject("old")));
    }
    ::new (static_cast<void *>(&tool->mBelow)) Fireplace::ObjectIds;
    ::new (static_cast<void *>(&tool->mAbove)) Fireplace::ObjectIds;
    for (uint32_t n = rng.Below(6); n; --n) {
        tool->mBelow[kFirstId + int32_t(rng.Below(20))] = kFirstId + int32_t(rng.Below(20));
        tool->mAbove[kFirstId + int32_t(rng.Below(20))] = kFirstId + int32_t(rng.Below(20));
    }
    ::new (static_cast<void *>(&tool->mErrors)) SnapState;
    if (rng.Chance(50)) tool->mErrors.Add(ObjectPlacement::SnapErrorReport(0x55, AsObject(L().clutter), 0));
}

inline void LogRecords(const char *what, const Records &records)
{
    std::string line;
    for (const RecordRef &record : records) {
        line += Name(record.Get()) + " of " + Name(record->mObject.Get()) + ", ";
    }
    Log("%s: %zu", what, records.size());
    for (size_t from = 0; from < line.size(); from += 280) Log("  %s", line.substr(from, 280).c_str());
}
// An id that is not in the map is the same as kNoObject in it.
inline void LogIds(const char *what, const Fireplace::ObjectIds &ids)
{
    for (const auto &[id, other] : std::map<int32_t, int32_t>(ids.begin(), ids.end())) {
        if (other != Fireplace::kNoObject) Log("%s %d: %d", what, id, other);
    }
}
// Logs what the call left in the members and in the objects, and puts the world's tool back for Finish().
inline void FinishFireplace()
{
    Fireplace *const tool = Hearth();
    Log("picked %d, refusal %d, guids %#x %#x %#x %#x", tool->mPickedObjectId, tool->mRefusal, tool->mGuids.segment,
        tool->mGuids.top, tool->mGuids.foundation, tool->mGuids.topFP);
    LogRecords("placed", tool->mPlacedParts);
    LogRecords("rebuilt", tool->mRebuiltParts);
    LogRecords("removed", tool->mRemovedParts);
    LogRecords("replaced", tool->mReplacedParts);
    LogIds("below", tool->mBelow);
    LogIds("above", tool->mAbove);
    LogReports("errors", tool->mErrors);
    for (int i = 0; i < L().used; ++i) {
        const LotObject &o = L().object[i];
        if (!o.isNew && o.applied.empty()) continue;
        std::string on;
        for (Plain *const material : o.applied) on += " " + Name(material);
        Log("%s at %s height %08x facing %d price %d with%s", Name(&o).c_str(), Words(&o.x, 3).c_str(), Bits(o.standing),
            o.facing, o.price, on.c_str());
    }
    tool->mPlacedParts.~Records();
    tool->mRebuiltParts.~Records();
    tool->mRemovedParts.~Records();
    tool->mReplacedParts.~Records();
    using ObjectIds = Fireplace::ObjectIds;
    tool->mBelow.~ObjectIds();
    tool->mAbove.~ObjectIds();
    tool->mErrors.~SnapState();
    std::memcpy(W().tool, gBlock, sizeof(W().tool));
}

// ---- stand-ins ----

struct LotStands {
    // The object tool's slots and helpers.
    static uint32_t Answer(const char *what)
    {
        Log("base %s", what);
        return fuzz::DirtyBool(L().baseAnswer);
    }
    static uint32_t __fastcall Shutdown(void *, void *) { return Answer("shutdown"); }
    static void __fastcall Leave(void *, void *) { Log("base leaves"); }
    static void __fastcall Release(void *, void *, void *at) { Log("base button up at %s", Name(at).c_str()); }
    static void __fastcall Drag(void *, void *, void *at) { Log("base drag to %s", At(at).c_str()); }
    static void __fastcall Cancel(void *, void *) { Log("base cancel"); }
    static uint32_t __fastcall Delete(void *, void *) { return Answer("delete"); }
    static uint32_t __fastcall PlaceAt(void *, void *, const GroundCursorPos *at)
    {
        Log("base place at %s", At(at).c_str());
        return Answer("place");
    }
    static uint32_t __fastcall RotateTo(void *, void *, const int32_t *facing)
    {
        Log("base rotate to %d", *facing);
        return Answer("rotate");
    }
    static uint32_t __fastcall RotateBy(void *, void *, int32_t notches)
    {
        Log("base rotate by %d", notches);
        return Answer("rotate");
    }
    static void __fastcall RecordPlacement(void *, void *) { Log("base record"); }
    static void __fastcall CreateIcons(void *, void *) { Log("base create icons"); }
    static void __fastcall UpdateIcons(void *, void *, const GroundCursorPos *at) { Log("base icons at %s", At(at).c_str()); }
    static void *__fastcall Snap(void *, void *, GroundCursorPos *out, const GroundCursorPos *in)
    {
        *out = {in->x * 2.0f, in->y + 0.25f, in->level + 1};
        return out;
    }
    static void __fastcall SetGuid(Base *tool, void *, uint32_t guid)
    {
        Log("guid %#x", guid);
        tool->mObjectGuid = guid;
    }
    static void __fastcall AddIcons(void *, void *) { Log("adds icons"); }
    static void __fastcall ForgetIcons(void *, void *) { Log("forgets icons"); }
    static void __fastcall MoveIcons(void *, void *, uint32_t index, const float *position, const float *rotation)
    {
        Log("icons %u at %s turned %s", index, Words(position, 3).c_str(), Words(rotation, 4).c_str());
    }
    static float __cdecl HighestCorner(float x, float y, int32_t level) { return x * 0.5f - y * 0.25f + float(level) * 3.0f; }
    static void __cdecl ObjectToolChosen() { Log("object tool chosen"); }
    static void __fastcall Shortcuts(void *self, void *, bool on) { Log("%s shortcuts %d", Name(self).c_str(), on); }
    static void __fastcall ShowErrors(void *self, void *, const SnapState *state, uint32_t flag)
    {
        Log("%s shows errors %d %u", Name(self).c_str(), state == &Hearth()->mErrors, flag);
    }
    static void __fastcall PreChild(void *self, void *, void *child)
    {
        Log("%s before %s", Name(child).c_str(), Name(self).c_str());
    }
    static void __fastcall PostChild(void *self, void *, void *child)
    {
        Log("%s after %s", Name(child).c_str(), Name(self).c_str());
    }

    // The rules.
    static uint32_t __cdecl LinkData(LotObject *object, int32_t *first, int32_t *second, int32_t *kind)
    {
        if (!IsLotObject(object)) Die("link data", Name(object).c_str());
        if (!object->linked) return fuzz::DirtyBool(false);
        *first = object->below, *second = object->above, *kind = object->kind;
        return fuzz::DirtyBool(true);
    }
    static const char *StateName(const SnapState *state) { return state == &Hearth()->mErrors ? "the errors" : "another state"; }
    // Without a state the answer goes nowhere (0x69c66d asks so).
    static uint32_t __cdecl MayPlace(LotObject *object, const float *at, const int32_t *facing, float height, SnapState *state)
    {
        if (!state) return fuzz::DirtyBool(false);
        Log("may place %s at %s facing %d height %08x %s %zu", Name(object).c_str(), At(at).c_str(), *facing, Bits(height),
            StateName(state), state->Reports().size());
        const bool may = L().asked++ != L().refuseAt;
        if (!may) {
            state->Add(ObjectPlacement::SnapErrorReport(0x21, AsObject(object), 0));
            ++gSeen.refused;
        }
        return fuzz::DirtyBool(may);
    }
    static uint32_t __cdecl MayMove(LotObject *object, const float *at, float height, SnapState *state)
    {
        Log("may move %s to %s %08x %s %zu", Name(object).c_str(), At(at).c_str(), Bits(height), StateName(state),
            state->Reports().size());
        state->Add(ObjectPlacement::SnapErrorReport(0x22, AsObject(L().clutter), 0));
        return fuzz::DirtyBool(L().mayMove);
    }
    static uint32_t __cdecl MayDelete(LotObject *object, SnapState *state)
    {
        Log("may delete %s %s %zu", Name(object).c_str(), StateName(state), state->Reports().size());
        return fuzz::DirtyBool(L().mayDelete);
    }
    static uint32_t __cdecl Structure(const WorldTile *tile, void *subject)
    {
        Log("built on %d %d %d %#x %s", tile->x, tile->y, tile->level, tile->segments & 0xff, Name(subject).c_str());
        return fuzz::DirtyBool(tile->level < L().builtTo);
    }
    static uint32_t __cdecl Sunken(const WorldTile *tile) { return fuzz::DirtyBool(Bit(L().sunken, TileHash(tile))); }
    static uint32_t __cdecl DeckKind2(const WorldTile *tile)
    {
        if (tile->segments != 0xf) Die("deck", "segments");
        return fuzz::DirtyBool(Bit(L().deck, TileHash(tile)));
    }

    // The records.
    static LotObject *ObjectIn(FakeUndoable *record)
    {
        LotObject *object;
        std::memcpy(&object, static_cast<void *>(&record->Object()->mObject), sizeof(object));
        return object;
    }
    static uint32_t __fastcall CreateObject(FakeUndoable *record, void *, uint32_t guid)
    {
        Log("%s makes %#x", Name(record).c_str(), guid);
        record->Object()->mObjectGuid = guid;
        LotObject *made = nullptr;
        if (L().created++ != L().emptyAt) {
            made = NewObject("made");
            made->isNew = true;
            if (guid & 1) {
                NewObject("made part")->isNew = true;
                Join(made, 2);
                ++made[1].x;
            }
        }
        SetObject(*record, made);
        ++gSeen.parts;
        return fuzz::DirtyBool(made != nullptr);
    }
    static uint32_t __fastcall PickUp(FakeUndoable *record, void *, LotObject *object)
    {
        Log("%s picks up %s", Name(record).c_str(), Name(object).c_str());
        SetObject(*record, object);
        if (object && object->container) {
            object->container->held[object->containerSlot] = nullptr;
            object->container->slot[object->containerSlot].index = 0;
            object->container = nullptr;
        }
        return fuzz::DirtyBool(object != nullptr);
    }
    static uint32_t __fastcall DeleteObject(FakeUndoable *record, void *)
    {
        Log("%s deletes %s", Name(record).c_str(), Name(ObjectIn(record)).c_str());
        ++gSeen.removed;
        return fuzz::DirtyBool(ObjectIn(record) != nullptr);
    }
    static uint32_t __fastcall PlaceRecord(FakeUndoable *record, void *, const GroundCursorPos *at, float height)
    {
        LotObject *const object = ObjectIn(record);
        Log("%s places %s at %s height %08x", Name(record).c_str(), Name(object).c_str(), At(at).c_str(), Bits(height));
        if (object) {
            ForParts(object, [&](LotObject *part, int i) {
                part->x = at->x + float(i), part->y = at->y, part->level = at->level, part->standing = height;
            });
        }
        return fuzz::DirtyBool(object != nullptr);
    }
    static uint32_t __fastcall Turn(FakeUndoable *record, void *, int32_t *facing)
    {
        LotObject *const object = ObjectIn(record);
        Log("%s turns %s to %d", Name(record).c_str(), Name(object).c_str(), *facing);
        if (object) object->facing = *facing;
        return fuzz::DirtyBool(object != nullptr);
    }
    static uint32_t __fastcall PlaceInSlot(FakeUndoable *record, void *, LotObject *container, int32_t slot)
    {
        Log("%s goes into %s %d", Name(record).c_str(), Name(container).c_str(), int16_t(slot));
        ++gSeen.contents;
        return fuzz::DirtyBool(true);
    }
};

template <class M> void *BaseBody(M member) { return shape::VirtualMemberCode(member, FireplaceBaseTable); }

struct LotServices {
    using S = LotStands;
    using Helpers = UserToolBuyBuildHelpers;

    shape::StandIn shutdown{0x67f38a, BaseBody(&Base::Shutdown), &S::Shutdown};
    shape::StandIn leave{0x679d98, BaseBody(&Base::UnidentifiedSlot50), &S::Leave};
    shape::StandIn release{0x67d5c4, BaseBody(&Base::UnidentifiedSlot57), &S::Release};
    shape::StandIn drag{0x67d1bd, BaseBody(&Base::UnidentifiedSlot58), &S::Drag};
    shape::StandIn cancel{0x67e946, BaseBody(&Base::CancelPlacement), &S::Cancel};
    shape::StandIn deleteHeld{0x67fe65, BaseBody(&Base::DeleteHeldObject), &S::Delete};
    shape::StandIn placeAt{0x6815d7, BaseBody(&Base::PlaceAt), &S::PlaceAt};
    shape::StandIn rotateTo{0x681513, BaseBody(&Base::RotateTo), &S::RotateTo};
    shape::StandIn rotateBy{0x682893, BaseBody(&Base::RotateBy), &S::RotateBy};
    shape::StandIn record{0x67f661, BaseBody(&Base::RecordPlacement), &S::RecordPlacement};
    shape::StandIn createIcons{0x67aece, BaseBody(&Base::CreatePlacementIcons), &S::CreateIcons};
    shape::StandIn updateIcons{0x67d8a4, BaseBody(&Base::UpdatePlacementIcons), &S::UpdateIcons};
    shape::StandIn snap{0x67f496, BaseBody(&Base::SnapPosition), &S::Snap};
    shape::StandIn setGuid{0x67eafd, &Base::SetObjectGuid, &S::SetGuid};
    shape::StandIn addIcons{0x67ad53, &Base::AddPlacementIcons, &S::AddIcons};
    shape::StandIn forgetIcons{0x67ad20, &Base::ForgetPlacementIcons, &S::ForgetIcons};
    shape::StandIn moveIcons{0x67d792, &Base::MovePlacementIcons, &S::MoveIcons};
    shape::StandIn highestCorner{0x67c89c, &objecttool::HighestCornerAround, &S::HighestCorner};
    shape::StandIn toolChosen{0x69ec5e, &cTSUserToolElevator::PostObjectToolChosen, &S::ObjectToolChosen};
    HelperStandIn shortcuts{0x78d690, &Helpers::EnableToolShortcuts, &S::Shortcuts, &AsFree<&S::Shortcuts>::WithSelf};
    HelperStandIn showErrors{0x78e94f, &Helpers::ShowSnapErrors, &S::ShowErrors, &AsFree<&S::ShowErrors>::WithSelf};
    HelperStandIn preChild{0x78ee25, &Helpers::AddPreChild, &S::PreChild, &AsFree<&S::PreChild>::WithSelf};
    HelperStandIn postChild{0x78edc0, &Helpers::AddPostChild, &S::PostChild, &AsFree<&S::PostChild>::WithSelf};
    shape::StandIn linkData{0x67b9bd, &objecttool::GetLinkData, &S::LinkData};
    shape::StandIn mayPlace{0x7985d3, &placementrules::CanPlaceObject, &S::MayPlace};
    shape::StandIn mayMove{0x798558, &placementrules::CanMoveObjectTo, &S::MayMove};
    shape::StandIn mayDelete{0x79825f, &placementrules::CanDeleteObject, &S::MayDelete};
    shape::StandIn structure{0x7e0980, &worldstructure::StructureOrRoofAt, &S::Structure};
    shape::StandIn sunken{0x7e0470, &worldheights::IsSunkenTile, &S::Sunken};
    shape::StandIn deck{0x7dfc00, &worldheights::TileHasDeckKind2, &S::DeckKind2};
    shape::StandIn createObject{0x6b66e3, &Record::CreateObject, &S::CreateObject};
    shape::StandIn pickUp{0x6b6878, &Record::PickUpObject, &S::PickUp};
    shape::StandIn deleteObject{0x6b6909, &Record::DeleteObject, &S::DeleteObject};
    shape::StandIn placeRecord{0x6b6981, &Record::PlaceAt, &S::PlaceRecord};
    shape::StandIn turn{0x6b6860, &Record::TurnObject, &S::Turn};
    shape::StandIn placeInSlot{0x6b68ed, &Record::PlaceInSlot, &S::PlaceInSlot};
    LotServices() { gSeen = {}; }
};
// The cells of the game's cached services, put over the ones CompareSides sets for each run.
struct LotCells {
    Cell globals{0x10cc288, &L().globals}, worldDb{0x10cc45c, &L().worldDb}, worldDbToo{0x10cc298, &L().worldDb};
};

// ---- the comparison ----

template <class R, class... A> struct LotCode {
    void *original, *ours;
    R operator()(A... arguments) const
    {
        return reinterpret_cast<R(__thiscall *)(void *, A...)>(gSide ? ours : original)(gBlock, arguments...);
    }
};
template <class R, class... A> LotCode<R, A...> Slot(difftest::Context &ctx, int slot, uint32_t rva)
{
    void *const original = shape::GameVTable(Fireplace::kVTable)[slot];
    if (original != GameAddress<void>(rva)) ctx.Fail("slot %d is another function", slot);
    return {original, FireplaceToolTable[slot]};
}
template <class R, class... A> LotCode<R, A...> Member(uint32_t rva, R (Fireplace::*ours)(A...))
{
    return {GameAddress<void>(rva), shape::CodeOf(ours)};
}
template <class R, class... A> struct FreeCode {
    void *original, *ours;
    R operator()(A... arguments) const
    {
        return reinterpret_cast<R(__cdecl *)(A...)>(gSide ? ours : original)(arguments...);
    }
};
template <class R, class... A> FreeCode<R, A...> Free(uint32_t rva, R(__cdecl *ours)(A...))
{
    return {GameAddress<void>(rva), shape::CodeOf(ours)};
}

// `body(rng, code)` on a new lot, on each side.
template <class Code, class Body>
void CompareLot(difftest::Context &ctx, const Code &code, size_t outcomes, uint32_t trials, Body body)
{
    const LotServices services;
    CompareSeeded(ctx, outcomes, trials, [&](Rng &rng) {
        const LotCells cells;
        ResetFireplace(rng);
        body(rng, code);
        FinishFireplace();
    });
}

inline GroundCursorPos AnyPosition(Rng &rng)
{
    return {8.0f + rng.Quarter(0, 48), 8.0f + rng.Quarter(0, 48), int32_t(rng.Below(4))};
}
// Any object of the scenario, or null.
inline LotObject *AnyLotObject(Rng &rng)
{
    return rng.Chance(8) ? nullptr : &L().object[rng.Below(uint32_t(L().used))];
}

} // namespace fireplacefx
