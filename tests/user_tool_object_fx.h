#pragma once
// The world the object tool's tests run in (cTSUserToolObject and the placement helpers it is built on): one scripted set
// of objects, records, scene nodes and services that both sides see.
//
// Reset(seed) fills everything from the seed, at the same addresses each time, so the original and ours start alike.
// Fakes of generated interfaces are classes over their stubs (a slot no test expects ends the run by name); the rest are
// Plain blocks with a Table of __fastcall slots (an unset slot ends the run with its number).
//
// Only what changes something is logged (setters, messages, scene changes, stand-ins that file reports). Getters answer
// from the state and from their arguments, so a wrong question gives a wrong answer; how often a side asks is its own
// business. References are not logged one by one: Finish() reports every fake whose count is not what it was.
#include "code_patch.h"
#include "difftest.h"
#include "game_allocator.h"

#include "cas/cTSModelMaterialEntry.h"
#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "ifaces/AttributeTableStub.h"
#include "ifaces/GscObjectDefTableStub.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/ObjectTrackerHostStub.h"
#include "ifaces/TokenObjectInfoStub.h"
#include "ifaces/cITSGameStateControllerStub.h"
#include "ifaces/cITSLotInfoStub.h"
#include "ifaces/cITSObjectDefinitionStub.h"
#include "ifaces/cITSObjectGroupStub.h"
#include "ifaces/cTSObjectStub.h"
#include "ifaces/cTSTreeSimStub.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SGUtilities.h"
#include "simantics/PrimSpatialHelpers.h"
#include "simantics/SnapReport.h"
#include "ts/cTSObjectFootprint.h"
#include "ts/cTSUserToolObject.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ui/cTSUIServiceManager.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementValidate.h"
#include "world/SnapState.h"
#include "world/WorldMessageData.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <new>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace toolfx {

using nTSWorld::WorldPoint;
using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;

// ---- words ----
inline uint32_t Bits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}
inline float FromBits(int32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

struct Rng {
    uint32_t state;
    uint32_t Next()
    {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    }
    uint32_t Below(uint32_t n) { return Next() % n; }
    bool Chance(uint32_t percent) { return Below(100) < percent; }
    float Quarter(int lo, uint32_t steps) { return float(lo) + float(Below(steps)) * 0.25f; }
    template <class T, size_t N> T Pick(const T (&from)[N]) { return from[Below(N)]; }
};

// ---- the log and the names of things ----
inline std::vector<std::string> gLog;
inline std::map<const void *, std::string> gNames;

inline void Log(const char *fmt, ...)
{
    char line[320];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    gLog.emplace_back(line);
}
inline std::string Name(const void *p)
{
    if (!p) return "null";
    const auto it = gNames.find(p);
    return it != gNames.end() ? it->second : "?";
}
inline std::string Words(const void *at, int count)
{
    std::string out;
    char word[12];
    for (int i = 0; i < count; ++i) {
        uint32_t value;
        std::memcpy(&value, static_cast<const uint8_t *>(at) + 4 * i, 4);
        std::snprintf(word, sizeof(word), i ? " %08x" : "%08x", value);
        out += word;
    }
    return out;
}

[[noreturn]] inline void Die(const char *what, const char *slot)
{
    std::fprintf(stderr, "toolfx: %s slot %s was not expected\n", what, slot);
    std::abort();
}

// ---- counts ----
struct Counted {
    int refs = 0;
    int initial = 0;
    uint32_t Add() { return uint32_t(++refs); }
    uint32_t Drop() { return uint32_t(--refs); }
};
inline std::map<const void *, Counted *> gCounted;
inline void Register(const void *p, Counted *count, const char *kind, int id = -1)
{
    char name[40];
    if (id < 0) std::snprintf(name, sizeof(name), "%s", kind);
    else std::snprintf(name, sizeof(name), "%s%d", kind, id);
    gNames[p] = name;
    if (count) {
        count->refs = count->initial = 10;
        gCounted[p] = count;
    }
}

// ---- vtables of __fastcall slots ----
template <int Slot> uint32_t __fastcall UnsetSlot(void *self)
{
    Die(Name(self).c_str(), std::to_string(Slot).c_str());
}

class Table {
public:
    static constexpr int kSlots = 160;

    Table() { FillUnset(std::make_integer_sequence<int, kSlots>()); }

    // `slot` answers with the lambda (self, edx, arguments...).
    template <class L> Table &On(int slot, L lambda)
    {
        mSlots[slot] = CodeOf(lambda, &L::operator());
        return *this;
    }
    void **Slots() { return mSlots; }

private:
    template <int... S> void FillUnset(std::integer_sequence<int, S...>)
    {
        ((mSlots[S] = reinterpret_cast<void *>(&UnsetSlot<S>)), ...);
    }
    template <class L, class R, class... A> static void *CodeOf(L lambda, R (L::*)(A...) const)
    {
        R(__fastcall *const code)(A...) = lambda;
        return reinterpret_cast<void *>(code);
    }
    void *mSlots[kSlots];
};

// A fake that is only a vtable and a few words.
struct Plain {
    void **vt = nullptr;
    Counted count;
    Plain *parent = nullptr; // a scene node's
    Plain *shape = nullptr;  // what ShapeRefOfNodeOrSubtree finds under it
    int index = 0;
    float position[3] = {}; // a wall vertex's
};
inline Table &Refs(Table &table)
{
    return table.On(1, [](Plain *self, void *) -> uint32_t { return self->count.Add(); })
        .On(2, [](Plain *self, void *) -> uint32_t { return self->count.Drop(); });
}
inline void Place(Plain &plain, Table &table, const char *kind, int id = -1)
{
    plain = Plain{};
    plain.vt = table.Slots();
    plain.index = id < 0 ? 0 : id;
    Register(&plain, &plain.count, kind, id);
}

// ---- fakes of the simulator's interfaces ----
constexpr int kObjects = 12;
constexpr uint32_t kFirstMasterGuid = 100;
constexpr uint32_t kUnknownGuid = 0x300;
constexpr uint32_t kTrackerIid = 0x5a6216f6;
constexpr uint32_t kPersonIid = 0x5a69d3d5;

#define TOOLFX_UNASKED \
    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Die(iface, slot); }

class FakeDefinition final : public ifaces::cITSObjectDefinitionStub<FakeDefinition> {
public:
    TOOLFX_UNASKED
    int32_t objectType, price, functionSort, field45, linkedGuid, linkedFromGuid, inSeries;
    bool has45;
    int32_t GetField(uint32_t field) override
    {
        switch (field) {
        case 9: return objectType;
        case 0x12: return price;
        case 0x28: return functionSort;
        case 0x45: return field45;
        case 0x4a: return 0x4a4a;
        case 0x60: return inSeries;
        case 0xce: return linkedGuid;
        case 0xcf: return linkedFromGuid;
        }
        Die("definition field", std::to_string(field).c_str());
    }
    bool TryGetField(uint32_t field, int32_t *out) override
    {
        if (field != 0x45) Die("definition field", std::to_string(field).c_str());
        *out = field45;
        return has45;
    }
};

class FakeInfo final : public ifaces::TokenObjectInfoStub<FakeInfo> {
public:
    TOOLFX_UNASKED
    uint32_t dataId;
    FakeInfo *linked;
    FakeDefinition *definition;
    Plain *behavior;
    ifaces::TokenObjectInfo *GetLinkedInfo() override { return linked; }
    ifaces::cITSObjectDefinition *GetDefinition() override { return definition; }
    uint32_t GetDataId() override { return dataId; }
    ifaces::TokenStringOwner *GetStringOwner() override { return reinterpret_cast<ifaces::TokenStringOwner *>(behavior); }
    void GetNameInto(void *text) override { static_cast<cIGZString *>(text)->Sprintf("name %u", dataId); }
};

class FakeObject;
class FakeTracker final : public ifaces::ObjectTrackerHostStub<FakeTracker> {
public:
    TOOLFX_UNASKED
    int id;
    Counted count;
    FakeTracker *lead, *next;
    FakeObject *object;
    int32_t tile[3];    // x, y, level
    int32_t altTile[3]; // the same
    uint32_t AddRef() override { return count.Add(); }
    uint32_t Release() override { return count.Drop(); }
    ifaces::ObjectTrackerHost *GetLeadHost() override { return lead; }
    ifaces::ObjectTrackerHost *GetNextHost() override { return next; }
    ifaces::cTSObject *GetMainObject() override;
    void GetTilePosition(int32_t *y, int32_t *x, int32_t *level) override { *x = tile[0], *y = tile[1], *level = tile[2]; }
    void GetAltTilePosition(int32_t *y, int32_t *x, int32_t *level) override
    {
        *x = altTile[0], *y = altTile[1], *level = altTile[2];
    }
    int32_t GetAltLevel() override { return altTile[2]; }
};

// The table of an object's attributes of its own.
class FakeAttributes final : public ifaces::AttributeTableStub<FakeAttributes> {
public:
    TOOLFX_UNASKED
    uint32_t margin3c, soldOnce;
    uint32_t GetMarginAttribute(uint32_t index) override
    {
        if (index != 0x3c) Die("margin attribute", std::to_string(index).c_str());
        return margin3c;
    }
    uint32_t GetFlags(uint32_t index) override
    {
        if (index != 0x2e) Die("attribute flags", std::to_string(index).c_str());
        return soldOnce;
    }
};

class FakeTreeSim final : public ifaces::cTSTreeSimStub<FakeTreeSim> {
public:
    TOOLFX_UNASKED
    bool answer;
    uint8_t CallTree(ifaces::TreeOwner *owner, uint32_t callee, uint32_t tree, uint32_t caller, uint32_t kind,
                     uint16_t *arguments, uint32_t count, uint32_t flags) override
    {
        // The two object ids and the tree id are 16-bit values.
        Log("call tree %s %u %#x %u %u %s %u %u", Name(owner).c_str(), callee & 0xffff, tree & 0xffff, caller & 0xffff,
            kind, arguments ? Words(arguments, 2).c_str() : "null", count, flags);
        return answer;
    }
};

// A scene object: its interface's table, its virtual base pointer and the aggregate that keeps its count.
struct FakeModel {
    struct Aggregate {
        void **vt;
        FakeModel *model;
    };
    void **vt;
    const int32_t *bases;
    Aggregate aggregate;
    Counted count;
    int id;
    FakeObject *owner;
    bool shown; // option 6
    int nodes;
    Plain *parent;     // null: it is in no scene
    float transform[7]; // in the world: the place, then the rotation
};

class FakeObject final : public ifaces::cTSObjectStub<FakeObject> {
public:
    TOOLFX_UNASKED
    static constexpr int kSlots = 3;
    static constexpr int kRects = 3;
    static constexpr uint32_t kRailingsEvent = 0x30; // the one an object may not answer

    int id;
    Counted count;
    bool multiTile, trackerMissing, person, inUse, wallAligned, moves, notifiesWorld, falseTree, agrees;
    uint16_t attribute[0x80];
    uint32_t stateFlags;
    int32_t arguments[3];
    int32_t fixed[2];
    int16_t level;
    int32_t facing, kind, group;
    FakeInfo *info;
    FakeModel *model;
    FakeTracker *tracker;
    FakeTreeSim *treeSim;
    int slotCount;
    FakeObject *held[kSlots];
    Plain *slot[kSlots];
    float slotOffset[kSlots][3];
    bool redirects;       // it sends objects to other slots
    uint32_t groupMates;  // bit id: the object is of the same group
    FakeObject *slotPart; // the part with the slots; may be null
    int rectCount;
    int cornerCount; // of the bits its attribute 0x67 has
    float rects[kRects][6];
    bool available, kind5; // it has a place on the lot
    FakeObject *standsIn;  // the container it stands in; may be null
    int16_t standsInSlot;
    float standing;
    uint32_t lowFlags;
    int32_t worth;
    FakeAttributes *attributes; // may be null
    // Walls (tests/wall_placement_fx.h fills them):
    uint32_t hangsOn; // bit (hash of the segment)
    bool beingPlaced;
    FootprintCache *(*footprint)(const FakeObject *object, const float *position, int32_t facing);
    bool dropsFloor, needsFloor, flattensGround, postTransform; // what it asks of the floor under it
    // What the tool's slots ask:
    float raised;
    int32_t ownFacing;     // that its definition has it face
    uint32_t quadFlags;    // a flag in the low byte
    uint16_t standsOnFlags;
    bool wide, sim, roadward, quarterTiles;
    Plain *materials[3];
    uint32_t materialCount;

    uint8_t QueryInterface(uint32_t iid, void **out) override
    {
        if (iid == kTrackerIid && multiTile && !trackerMissing) {
            tracker->AddRef();
            *out = tracker;
            return 1;
        }
        if (iid == kPersonIid && person) {
            AddRef();
            *out = this;
            return 1;
        }
        if (iid != kTrackerIid && iid != kPersonIid) Die("object interface", std::to_string(iid).c_str());
        return 0;
    }
    uint32_t AddRef() override { return count.Add(); }
    uint32_t Release() override { return count.Drop(); }
    uint8_t FindModelInterface(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId != 0xfa1c39f7 || iid != 0xfa1c39ed) Die("object model", std::to_string(iid).c_str());
        if (!model) return 0;
        model->count.Add();
        *out = model;
        return 1;
    }
    ifaces::cTSTreeSim *GetTreeSim() override { return treeSim; }
    uint16_t GetAttribute(uint32_t index) override { return attribute[index]; }
    int16_t GetArgument(uint32_t index) override { return int16_t(arguments[index]); }
    // Attributes and arguments are 16-bit words: the setters read no more of the value (0x53d6f0, 0x53dbe0).
    void SetAttribute(uint32_t index, uint32_t value) override
    {
        Log("object%d attribute %#x is %#x", id, index, value & 0xffff);
        if (index < std::size(attribute)) attribute[index] = uint16_t(value);
    }
    void SetArgument(uint32_t index, uint32_t value) override
    {
        Log("object%d argument %u is %#x", id, index, value & 0xffff);
    }
    uint32_t GetLowStateFlags() override { return lowFlags; }
    static uint32_t __fastcall SetLowStateFlags(FakeObject *self, void *, uint32_t flags)
    {
        Log("object%d low state flags %#x", self->id, flags);
        const uint32_t old = self->lowFlags;
        self->lowFlags = flags;
        return old;
    }
    void SetStateFlags(uint32_t flags) override
    {
        Log("object%d state flags %#x", id, flags);
        stateFlags = flags;
    }
    uint32_t GetStateFlags() override { return stateFlags; }
    void *GetFixedPosition() override { return fixed; }
    int16_t GetCategory() override { return level; }
    void *GetDefinitionKey(void *out) override
    {
        const float at[3] = {float(fixed[0]), float(fixed[1]), FromBits(level)};
        std::memcpy(out, at, sizeof(at));
        return out;
    }
    float *GetPlacedPosition(float *out) override
    {
        out[0] = float(id) + 0.5f, out[1] = float(id) * 0.25f, out[2] = float(level);
        return out;
    }
    int32_t GetFacingNotch() override { return facing; }
    float GetHeightOffset() override { return raised; }
    void SetHeightOffset(float height) override
    {
        Log("object%d is raised by %08x", id, Bits(height));
        raised = height;
    }
    int32_t GetMasterDefinitionField3D() override { return ownFacing; }
    bool UnidentifiedSlot107() override { return wide; }
    bool IsKind2Object() override { return sim; }
    uint32_t HasPlacementQuadFlags() override { return quadFlags; }
    bool IsAttribute28Bit6Set() override { return roadward; }
    uint16_t GetPlacementFlags() override { return standsOnFlags; }
    void SetBeingPlaced(bool placed) override { Log("object%d is being placed %d", id, placed); }
    uint32_t GetMaterialOverrideCount() override { return materialCount; }
    void *GetMaterialOverrideAt(uint32_t index) override { return materials[index]; }
    bool AllowsQuarterTilePlacement() override { return quarterTiles; }
    void *GetFootprintRects(void *position, void *notch) override
    {
        if (!footprint) Die("object", "GetFootprintRects");
        return footprint(this, static_cast<const float *>(position), *static_cast<const int32_t *>(notch));
    }
    bool OwnsWallSegment(void *segment) override;
    bool IsBeingPlaced() override { return beingPlaced; }
    uint8_t IsAvailable() override { return available; }
    bool IsKind5Object() override { return kind5; }
    float GetStandingHeight() override { return standing; }
    ifaces::cTSObject *GetLinkedObject() override { return standsIn; }
    int16_t GetContainerSlot() override { return standsInSlot; }
    int32_t GetScaledAttribute29Or69() override { return worth; }
    int32_t GetDefinitionField12() override { return worth + 7; }
    ifaces::AttributeTable *GetAttributeTable() override { return attributes; }
    void PlaceInContainerSlot(ifaces::cTSObject *container, int32_t index) override
    {
        Log("object%d goes into %s %d", id, Name(container).c_str(), int16_t(index));
        available = true, standsIn = static_cast<FakeObject *>(container), standsInSlot = int16_t(index);
    }
    void NoteWorldPosition(const float *position, float height) override
    {
        Log("object%d goes to %s height %08x", id, Words(position, 3).c_str(), Bits(height));
        fixed[0] = int32_t(position[0]), fixed[1] = int32_t(position[1]), level = int16_t(Bits(position[2]));
        available = true, standsIn = nullptr, standing = height;
    }
    void NotifyEvent12() override { Log("object%d event 12", id); }
    void NotifyEvent50() override { Log("object%d event 50", id); }
    uint8_t NotifyObjectEvent(uint32_t event, uint32_t subject, void *args, uint32_t a, uint32_t b) override
    {
        Log("object%d event %#x %u %s %u %u", id, event, subject, args ? Words(args, 2).c_str() : "null", a, b);
        return event != kRailingsEvent || agrees;
    }
    uint8_t RunTreeByName(ifaces::TreeOwner *owner, uint32_t subject, void *tree, uint16_t *args, uint32_t result,
                          uint32_t flag, uint8_t keep) override
    {
        Log("object%d runs %s of %s %u %s %u %u %u", id, static_cast<const char *>(tree), Name(owner).c_str(),
            subject, Words(args, 2).c_str(), result, flag, keep);
        return 1;
    }
    uint16_t GetObjectId() override { return uint16_t(id); }
    uint32_t GetSlotCount() override { return uint32_t(slotCount); }
    void *GetSlot(int32_t index) override { return slot[index]; }
    ifaces::cTSObject *GetSlotObject(int32_t index) override { return held[index]; }
    float *GetSlotOffset(float *out, uint32_t index) override
    {
        std::memcpy(out, slotOffset[index], sizeof(slotOffset[index]));
        return out;
    }
    void RemoveFromContainerSlot(uint32_t a, uint32_t b) override
    {
        Log("object%d leaves its slot %u %u", id, a & 0xff, b & 0xff);
        available = false, standsIn = nullptr;
    }
    ifaces::TreeOwner *GetTreeOwner() override;
    bool IsAttribute62Bit2Set() override { return redirects; }
    bool SharesGroupWith(ifaces::cTSObject *other) override
    {
        return ((groupMates >> static_cast<FakeObject *>(other)->id) & 1) != 0;
    }
    ifaces::cTSObject *GetSlotPart() override { return slotPart; }
    void SetFacingAndNotify(int32_t *to) override
    {
        Log("object%d faces %d", id, *to);
        facing = *to;
    }
    uint8_t ForwardsPrimitives() override { return multiTile; }
    bool IsAttribute8Bit5Set() override { return inUse; }
    bool IsAttribute28Bit8Set() override { return wallAligned; }
    bool IsAttribute28Bit9Set() override { return moves; }
    void NotifyTransformChanged() override { Log("object%d moved", id); }
    bool NotifiesWorldOnUnplace() override { return notifiesWorld; }
    ifaces::TokenObjectInfo *GetObjectInfo() override { return info; }
    int32_t ObjectKind() override { return kind; }
    bool HasFalseTree(uint32_t tree) override { return tree == 0x32 && falseTree; }
    uint8_t NotifyObjectFalseEvent(uint32_t event, uint32_t a, void *b, uint32_t c, uint32_t d) override
    {
        Log("object%d false event %#x %u %s %u %u", id, event, a, Name(b).c_str(), c, d);
        return agrees;
    }
    int32_t GetGroupIndex() override { return group; }
    void SetUnidentified284(uint32_t index) override
    {
        Log("object%d joins group %u", id, index);
        group = int32_t(index);
    }
    bool HasPostTransform() override { return postTransform; }
    bool IsAttribute8Bit12Set() override { return dropsFloor; }
    bool IsAttribute8Bit13Set() override { return needsFloor; }
    bool IsAttribute28Bit11Set() override { return flattensGround; }
    void UpdateRoutingObstacles() override { Log("routes go round object%d", id); }
    int32_t GetFootprintTileCount() override { return rectCount; }
    int32_t CountAttribute67LowBits() override { return cornerCount; }
    void GetFootprintTileRect(float *out, int32_t index) override { std::memcpy(out, rects[index], sizeof(rects[index])); }
    bool ApplyMaterialOverride(void *material) override
    {
        Log("object%d material %s", id, Name(material).c_str());
        return true;
    }
};
inline ifaces::cTSObject *FakeTracker::GetMainObject() { return object; }

class FakeDefinitionTable final : public ifaces::GscObjectDefTableStub<FakeDefinitionTable> {
public:
    TOOLFX_UNASKED
    void *FindRecord(uint32_t guid) override;
};
class FakeGroup final : public ifaces::cITSObjectGroupStub<FakeGroup> {
public:
    TOOLFX_UNASKED
    int32_t members;
    uint32_t ids[4];
    int32_t GetMemberCount() override { return members; }
    uint32_t GetMemberId(uint32_t index) override { return ids[index]; }
    void AddMember(int16_t objectId) override { Log("group gets object %d", objectId); }
};
class FakeObjectTable final : public ifaces::GscObjectTableStub<FakeObjectTable> {
public:
    TOOLFX_UNASKED
    void *FindObject(int32_t id) override;
    int32_t created; // the object CreateObject makes, or -1
    int16_t CreateObject(void *definition, uint32_t a, uint32_t b, uint32_t c) override
    {
        Log("create an object of %s %u %u %u", Name(definition).c_str(), a, b, c);
        return int16_t(created);
    }
    // Reads the id as a 16-bit word (0x428831).
    void DeleteObject(uint32_t id) override { Log("delete object %d", int16_t(id)); }
    ifaces::cITSObjectGroup *GetObjectGroup(uint32_t index) override;
    static int32_t __fastcall CreateObjectGroup(FakeObjectTable *self, void *); // slot 84: Reset puts it there
};
class FakeLotInfo final : public ifaces::cITSLotInfoStub<FakeLotInfo> {
public:
    TOOLFX_UNASKED
    uint32_t type;
    uint32_t GetLotType() override { return type; }
    int32_t GetLotNumber() override { return 37; }
};
class FakeController final : public ifaces::cITSGameStateControllerStub<FakeController> {
public:
    TOOLFX_UNASKED
    uint32_t mode;
    FakeLotInfo *lot;
    Plain *family; // null unless a test sets it
    ifaces::cITSFamily *GetActiveFamily() override { return reinterpret_cast<ifaces::cITSFamily *>(family); }
    ifaces::cITSLotInfo *GetCurrentLotInfo() override { return lot; }
    uint32_t GetModeId() override { return mode; }
    void *GetNeighborhoodSubInfo() override { return lot; }
};

// An undo record: the bytes of the real class (two table pointers, the fields the tool reads) and its count.
struct FakeUndoable {
    alignas(8) uint8_t bytes[sizeof(cTSUserToolUndoableObject)];
    Counted count;
    cTSUserToolUndoableObject *Object() { return reinterpret_cast<cTSUserToolUndoableObject *>(bytes); }
};

// ---- the world ----
constexpr int kNodes = 16;
constexpr int kLotNode = kNodes - 2;   // the parent of the nodes that are in the scene at first
constexpr int kSceneNode = kNodes - 1; // the parent the scene manager gives
constexpr int kRecords = 20;
constexpr int kVertices = 5;

struct World {
    FakeObject object[kObjects];
    FakeTracker tracker[kObjects];
    FakeInfo info[kObjects], master[kObjects];
    FakeDefinition definition[kObjects];
    FakeModel model[kObjects];
    FakeAttributes attributes[kObjects];
    FakeTreeSim treeSim;
    FakeDefinitionTable definitions;
    FakeObjectTable objects;
    FakeGroup group;
    FakeController controller;
    FakeLotInfo lot;

    Plain globals, simSystem, simulator, worldDb, partitions, graph, pools, sceneSystem, sceneManager, strategies, strategy,
        sound, messageServer, settings, behavior, window, undoManager, message, modelTree;
    Plain vertex[kVertices], edge[kVertices], node[kNodes], iterator[3], slotKind[5], material[4], child[4];
    FakeUndoable record[kRecords];
    int nextRecord;

    alignas(8) uint8_t tool[sizeof(cTSUserToolObject)];
    alignas(8) uint8_t state[sizeof(SnapState)];

    // answers
    bool cheat, noObjectTable, dormDisabled, deletes, inventoryMode, hasMessage, lookupAnswer, vertexFound, rayHits;
    uint32_t treeId;
    int32_t funds, minLevel, maxLevel, minGrade, maxX, maxY, ringLength, tileObjects, roof;
    uint32_t placeable;  // bit (object * 8 + facing) mod 32: Validate's answer
    uint32_t onByteTile; // the same for ObjectOnByteTile
    uint32_t snaps;      // bit slot: CanSnapIntoSlot's
    uint32_t fences;     // bit (hash of the segment): the wall is a fence
    uint32_t deckTiles;  // bit (hash of the tile): it has a deck foundation
    uint32_t inWorld;    // bit (hash of the point)
    uint32_t roads;      // bit x + 2 * y of the lot's corner tiles: it is a road
    int16_t occupant[5]; // of the slot kinds
    char messageText[24]; // what a snap error's message says, with the error's code; may be empty
    bool messageEmpty;
    int walked;          // the model iterator's place
    std::vector<cIGZMessage2Standard *> posted; // and sent; held for Finish
};
inline World gWorld;
inline World &W() { return gWorld; }
inline cTSUserToolObject *Tool() { return reinterpret_cast<cTSUserToolObject *>(gWorld.tool); }
inline SnapState *State() { return reinterpret_cast<SnapState *>(gWorld.state); }

inline void *FakeDefinitionTable::FindRecord(uint32_t guid)
{
    return guid >= kFirstMasterGuid && guid < kFirstMasterGuid + kObjects ? &gWorld.master[guid - kFirstMasterGuid] : nullptr;
}
inline ifaces::TreeOwner *FakeObject::GetTreeOwner() { return reinterpret_cast<ifaces::TreeOwner *>(&gWorld.behavior); }
inline void *FakeObjectTable::FindObject(int32_t id) { return id >= 0 && id < kObjects ? &gWorld.object[id] : nullptr; }
constexpr uint32_t kGroupIndex = 5;
inline ifaces::cITSObjectGroup *FakeObjectTable::GetObjectGroup(uint32_t index)
{
    return index == kGroupIndex ? &gWorld.group : nullptr;
}
inline int32_t __fastcall FakeObjectTable::CreateObjectGroup(FakeObjectTable *, void *)
{
    Log("new group");
    return kGroupIndex;
}

inline uint32_t TileHash(const nTSWorld::WorldTile *tile) { return uint32_t(tile->x * 3 + tile->y * 5 + tile->level * 7) & 31; }
inline uint32_t PointHash(const float *point)
{
    int32_t level;
    std::memcpy(&level, &point[2], 4);
    return uint32_t(int32_t(std::floor(point[0] * 4)) * 3 + int32_t(std::floor(point[1] * 4)) * 5 + level * 7) & 31;
}
inline bool Bit(uint32_t mask, uint32_t bit) { return ((mask >> (bit & 31)) & 1) != 0; }

inline bool FakeObject::OwnsWallSegment(void *segment)
{
    const auto *const ends = static_cast<const float *>(segment);
    return Bit(hangsOn, PointHash(ends) + 3 * PointHash(ends + 3));
}

// The parent of a node or of a model.
inline void SetParent(void *child, Plain *parent)
{
    for (FakeModel &model : W().model) {
        if (&model != child) continue;
        model.parent = parent;
        return;
    }
    static_cast<Plain *>(child)->parent = parent;
}

// Logs a message that was posted or sent, and holds it.
inline void LogMessage(const char *what, cIGZMessage2Standard *message)
{
    Log("%s %#x", what, message->GetType());
    if (message->HasData1()) Log("  about %#x", message->GetData1());
    if (message->HasData2()) Log("  and %#x", message->GetData2());
    void *out = nullptr;
    if (message->HasString() && message->GetString(0x089b7dc8, &out)) {
        auto *const text = static_cast<cIGZString *>(out);
        Log("  text %s", text->ToChar());
        text->Release();
    }
    if (message->HasIGZUnknown()) {
        cIGZUnknown *const object = message->GetIGZUnknown();
        if (!object || gNames.count(object)) {
            Log("  with %s", Name(object).c_str());
        } else if (message->GetType() == 0x6c7063af || message->GetType() == 0x2c706877) {
            const auto *const support = static_cast<const nTSWorld::cSupportChanged *>(object);
            Log("  support %d by %d at %d %d %d segments %#x object %d", support->mAdded, support->mSupporter, support->mX,
                support->mY, support->mLevel, support->mSegments, support->mObjectId);
        } else {
            Die("message object", what);
        }
    }
    message->AddRef(); // Finish() looks at the count
    W().posted.push_back(message);
}

// ---- the tables ----
struct Tables {
    Table plain, globals, simSystem, simulator, worldDb, partitions, graph, pools, vertex, edge, sceneSystem, sceneManager,
        strategies, sound, messageServer, settings, behavior, window, undoManager, node, iterator, slotKind, model, aggregate,
        record, tool, text;

    Tables();
};

inline Tables::Tables()
{
    for (Table *table : {&plain, &globals, &simSystem, &simulator, &worldDb, &partitions, &graph, &pools, &vertex, &edge,
                         &sceneSystem, &sceneManager, &strategies, &sound, &messageServer, &settings, &behavior, &window,
                         &undoManager, &node, &iterator, &slotKind, &text}) {
        Refs(*table);
    }

    globals.On(3, [](Plain *, void *) -> void * { return &W().simulator; })
        .On(24, [](Plain *, void *) -> void * { return &W().definitions; })
        .On(26, [](Plain *, void *) -> void * { return W().noObjectTable ? nullptr : &W().objects; });
    simSystem.On(41, [](Plain *, void *) -> uint8_t { return W().cheat; });
    simulator.On(29, [](Plain *, void *) -> int32_t { return W().funds; });

    worldDb.On(7, [](Plain *, void *, int32_t low, int32_t high) -> void { Log("levels %d %d", low, high); })
        .On(37, [](Plain *, void *) -> void * { return &W().pools; })
        .On(39, [](Plain *, void *) -> void * { return &W().partitions; })
        .On(58, [](Plain *, void *, const nTSWorld::WorldTile *tile) -> uint32_t { return Bit(W().deckTiles, TileHash(tile)); })
        .On(65, [](Plain *, void *, const nTSWorld::WorldTile *) -> int32_t { return W().tileObjects; })
        .On(69, [](Plain *, void *, const float *point) -> bool { return Bit(W().inWorld, PointHash(point)); })
        .On(83, [](Plain *, void *) -> int32_t { return W().maxX; })
        .On(84, [](Plain *, void *) -> int32_t { return W().maxY; })
        .On(88, [](Plain *, void *) -> int32_t { return W().minLevel; })
        .On(89, [](Plain *, void *) -> int32_t { return W().maxLevel; });
    pools.On(17, [](Plain *, void *, const float *point) -> float { return float(PointHash(point)) * 0.5f; });
    partitions.On(40, [](Plain *, void *, int32_t kind) -> void * {
        if (kind != 7) Die("wall graph", std::to_string(kind).c_str());
        return &W().graph;
    });
    partitions.On(50, [](Plain *, void *, const float *segment) -> uint32_t {
        const uint32_t hash = PointHash(segment) + 3 * PointHash(segment + 3);
        return Bit(W().fences, hash) ? 1u : 0u;
    });
    graph.On(10, [](Plain *, void *, const float *at) -> void * {
        return W().vertexFound && Bits(at[2]) < 2 ? &W().vertex[0] : nullptr;
    });
    vertex.On(5, [](Plain *self, void *) -> float * { return self->position; })
        .On(7, [](Plain *, void *) -> void * { return &W().edge[1]; });
    edge.On(13, [](Plain *self, void *) -> void * { return &W().edge[self->index % W().ringLength + 1]; })
        .On(36, [](Plain *self, void *) -> void * { return &W().vertex[self->index]; });

    sceneSystem
        .On(23, [](Plain *, void *, const char *name, const uint32_t *group, const char *fallback, uint32_t iid, void **out,
                   const char *unused) -> void {
            Log("find model %s %s %s %#x %s", name, Name(group).c_str(), Name(fallback).c_str(), iid, Name(unused).c_str());
            if (!W().modelTree.shape) return;
            W().modelTree.count.Add();
            *out = &W().modelTree;
        })
        .On(46, [](Plain *, void *) -> void * { return &W().strategies; });
    sceneManager.On(7, [](Plain *, void *, void *added) -> void {
        Log("scene adds %s", Name(added).c_str());
        SetParent(added, &W().node[kSceneNode]);
    });
    strategies.On(17, [](Plain *, void *) -> void * { return &W().strategy; });
    node.On(29, [](Plain *self, void *, uint32_t flag, bool on) -> void { Log("%s flag %u %d", Name(self).c_str(), flag, on); })
        .On(34, [](Plain *self, void *) -> void * { return self->parent; })
        .On(46, [](Plain *self, void *, void *child) -> void {
            Log("%s drops %s", Name(self).c_str(), Name(child).c_str());
            SetParent(child, nullptr);
        })
        .On(64, [](Plain *self, void *, const float *at) -> void { Log("%s at %s", Name(self).c_str(), Words(at, 3).c_str()); })
        .On(65, [](Plain *self, void *, const float *q) -> void { Log("%s turned %s", Name(self).c_str(), Words(q, 4).c_str()); })
        .On(77, [](Plain *self, void *, const char *layer) -> void { Log("%s layer %s", Name(self).c_str(), layer); })
        .On(80, [](Plain *self, void *, uint32_t bits) -> void { Log("%s loses layers %#x", Name(self).c_str(), bits); })
        .On(92, [](Plain *self, void *, float *t, void *strategy, const uint8_t *line) -> uint32_t {
            // The line is a cRay3: its table pointer, then the origin and the direction.
            Log("%s cast to %08x with %s along %s", Name(self).c_str(), Bits(*t), Name(strategy).c_str(),
                Words(line + 4, 6).c_str());
            *t = 2.5f;
            return W().rayHits;
        });

    iterator
        .On(4, [](Plain *, void *, Plain *other) -> bool { return other == &W().iterator[2] && W().walked == 3; })
        .On(5, [](Plain *, void *) -> void * { return &W().node[W().walked]; })
        .On(6, [](Plain *, void *) -> void { ++W().walked; });
    // A mask has more than the 16 bits an object's word can meet.
    slotKind.On(4, [](Plain *self, void *) -> int16_t { return W().occupant[self->index]; })
        .On(5, [](Plain *self, void *) -> uint32_t { return uint32_t(self->index) + 4; })
        .On(11, [](Plain *, void *, uint32_t kind) -> uint32_t { return 0xffff0000u | (3u << kind); });
    text.On(5, [](Plain *, void *) -> const char * { return W().messageText; })
        .On(7, [](Plain *, void *) -> uint32_t { return uint32_t(std::strlen(W().messageText)); });

    sound.On(11, [](Plain *, void *, uint32_t channel, uint32_t key, uint32_t a, uint32_t b, uint32_t c) -> void {
        Log("sound %u %#x %u %u %u", channel, key, a, b, c);
    });
    messageServer.On(4, [](Plain *, void *, cIGZMessage2Standard *message, bool urgent) -> bool {
        LogMessage(urgent ? "post urgently" : "post", message);
        return true;
    });
    messageServer.On(3, [](Plain *, void *, cIGZMessage2Standard *message) -> bool {
        LogMessage("send", message);
        return true;
    });
    settings.On(9, [](Plain *, void *, const GZServiceString *key, gz::AnyBoolean *out) -> bool {
        if (std::strcmp(key->c_str(), "dormSpecificToolsDisabled") != 0) Die("setting", key->c_str());
        out->mValue = W().dormDisabled;
        return true;
    });
    behavior.On(31, [](Plain *, void *, cIGZString *name, bool a, bool b) -> uint32_t {
        Log("find tree %s %d %d", name->ToChar(), a, b);
        return W().treeId;
    });
    window
        .On(21, [](Plain *, void *, float *out, int32_t x, int32_t y) -> void * {
            const float ray[6] = {float(x), float(y), 1.0f, 0.5f, 0.25f, -1.0f};
            std::memcpy(out, ray, sizeof(ray));
            return out;
        })
        .On(22, [](Plain *, void *, int32_t *out, const float *at) -> void * {
            out[0] = int32_t(at[0] * 10 + at[2] * 3);
            out[1] = int32_t(at[1] * 10 - at[2] * 7);
            return out;
        })
        .On(34, [](Plain *, void *, int32_t x, int32_t y, float *point, float *distance) -> int32_t {
            const float at[3] = {float(x) * 0.5f, float(y) * 0.25f, float(x - y)};
            std::memcpy(point, at, sizeof(at));
            *distance = 1.0f;
            return W().roof;
        })
        .On(35, [](Plain *, void *) -> void * { return &W().node[0]; })
        .On(38, [](Plain *, void *, int32_t cost, uint32_t tooMuch) -> void { Log("shows cost %d %u", cost, tooMuch); })
        .On(39, [](Plain *, void *) -> void { Log("hides cost"); })
        .On(46, [](Plain *, void *, uint32_t table) -> void { Log("shortcuts %#x", table); });
    undoManager.On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
        FakeUndoable *const made = &W().record[W().nextRecord++];
        Log("new record %#x: %s", classId, Name(made).c_str());
        made->count.Add();
        *out = made;
    });

    model.On(34, [](FakeModel *self, void *) -> void * { return self->parent; })
        .On(54, [](FakeModel *self, void *, float *out) -> void * {
            std::memcpy(out, self->transform, sizeof(self->transform));
            return out;
        })
        .On(64, [](FakeModel *self, void *, const float *at) -> void { Log("model%d at %s", self->id, Words(at, 3).c_str()); })
        .On(44, [](FakeModel *self, void *, Plain **range, uint32_t from, const uint32_t *filter) -> void * {
            // The filter is a cBranchNodesMaskBitAndIIDFilter: its table pointer, the mask bit, the interface.
            Log("model%d nodes from %u with %u %#x", self->id, from, filter[1], filter[2]);
            for (int i = 0; i < 3; ++i) {
                W().iterator[i].count.Add();
                range[i] = &W().iterator[i];
            }
            W().walked = 3 - self->nodes;
            return range;
        })
        .On(94, [](FakeModel *self, void *, int32_t mode) -> void { Log("model%d draw mode %d", self->id, mode); })
        .On(95, [](FakeModel *self, void *) -> int32_t {
            Log("model%d loads its mode", self->id);
            return 0;
        })
        .On(119, [](FakeModel *self, void *, uint32_t hidden, uint32_t pinned) -> void {
            Log("model%d hidden %u pinned %u", self->id, hidden & 0xff, pinned & 0xff);
        })
        .On(96, [](FakeModel *self, void *, uint32_t option, bool on) -> void {
            Log("model%d option %u %d", self->id, option, on);
        })
        .On(116, [](FakeModel *self, void *, bool on) -> void { Log("model%d all options %d", self->id, on); })
        .On(120, [](FakeModel *self, void *) -> void * { return self->owner; })
        .On(128, [](FakeModel *self, void *, uint32_t option) -> bool { return option == 6 && self->shown; });
    aggregate.On(0, [](FakeModel::Aggregate *self, void *, uint32_t iid, void **out) -> bool {
        Log("model%d interface %#x", self->model->id, iid);
        if (self->model->nodes == 3) return false;
        self->model->count.Add();
        *out = self;
        return true;
    });
    aggregate.On(1, [](FakeModel::Aggregate *self, void *) -> uint32_t { return self->model->count.Add(); })
        .On(2, [](FakeModel::Aggregate *self, void *) -> uint32_t { return self->model->count.Drop(); });

    record.On(1, [](FakeUndoable *self, void *) -> uint32_t { return self->count.Add(); })
        .On(2, [](FakeUndoable *self, void *) -> uint32_t { return self->count.Drop(); })
        .On(4, [](FakeUndoable *self, void *) -> void { Log("%s shut down", Name(self).c_str()); })
        .On(8, [](FakeUndoable *self, void *) -> uint32_t {
            Log("%s commit", Name(self).c_str());
            return 0;
        })
        .On(9, [](FakeUndoable *self, void *, int32_t cost) -> void { Log("%s costs %d", Name(self).c_str(), cost); })
        .On(13, [](FakeUndoable *self, void *) -> int32_t { return int32_t(self->Object()->mObjectGuid) - 50; })
        .On(19, [](FakeUndoable *self, void *, uint32_t what) -> void { Log("%s world changed %u", Name(self).c_str(), what); })
        .On(26, [](FakeUndoable *self, void *, uint32_t group) -> void { Log("%s takes group %u", Name(self).c_str(), group); });

    tool.On(19, [](void *, void *, const void *text, const float *at, uint32_t duration, int32_t style, const char *title,
                   uint32_t icon) -> void {
            Log("tooltip %s at %s: %#x %d %s %u", Name(text).c_str(), Words(at, 3).c_str(), duration, style,
                Name(title).c_str(), icon);
        })
        .On(23, [](void *, void *, uint32_t cursor) -> void { Log("cursor %#x", cursor); })
        .On(67, [](void *, void *) -> void { Log("cancel placement"); })
        .On(70, [](void *, void *) -> bool {
            Log("delete held object");
            return W().deletes;
        })
        .On(85, [](void *, void *) -> bool { return W().inventoryMode; })
        .On(86, [](void *, void *, bool valid) -> void { Log("placement valid %d", valid); })
        .On(87, [](void *, void *) -> void { Log("create icons"); })
        .On(91, [](void *, void *, GroundCursorPos *out, const GroundCursorPos *in) -> void * {
            const float at[3] = {in->x + 1.0f, in->y + 2.0f, FromBits(1)};
            std::memcpy(out, at, sizeof(at));
            return out;
        });
}
inline Tables &T()
{
    static Tables tables;
    return tables;
}

// ---- filling it ----
constexpr int32_t kPlacementTypes[] = {0x25, 0xa7, 0x3d, 0x13, 0x13, 0x25, 0x1a, 0x16, 0x51, 0x6b, 0x76, 9,
                                       0x68, 0x93, 0xca, 0xcb, 0x58, 0,    1,    2,    3,    4,    0x50, 0x77};
constexpr uint32_t kGuids[] = {0xb4c1cfc0, 0xd4fd644a, 0xb582692a, 0x9231472b, 0x6cb01bd4, 0x8c91bb94, 0xefbf0da5};
constexpr int32_t kField45[] = {0, 1, 2, 4, 8, 0xc, 0x80, 0x81, 9, 0xf3};
constexpr uint32_t kTrees[] = {0, 0x10000, 0x1002, 0x2001, 0x31003};

// Object `i` of the parts first..last.
inline void ResetObject(Rng &rng, int i, int first, int last)
{
    World &w = gWorld;
    FakeObject &o = w.object[i];
    o.id = i;
    Register(&o, &o.count, "object", i);
    o.multiTile = last > first || rng.Chance(20);
    o.trackerMissing = false;
    o.person = rng.Chance(15);
    o.inUse = rng.Chance(8);
    o.wallAligned = rng.Chance(40);
    o.moves = rng.Chance(70);
    o.notifiesWorld = rng.Chance(50);
    o.falseTree = rng.Chance(20);
    o.agrees = rng.Chance(50);
    for (uint16_t &word : o.attribute) word = uint16_t(rng.Next());
    o.attribute[1] = uint16_t(rng.Below(8));
    o.attribute[0x2b] = uint16_t((rng.Chance(80) ? 2 : 0) | (rng.Chance(70) ? 8 : 0) | (rng.Chance(50) ? 0x40 : 0) |
                                 (rng.Chance(50) ? 0x80 : 0) | 0x100);
    o.attribute[0x3b] = uint16_t(rng.Pick(kPlacementTypes));
    o.attribute[0x3e] = uint16_t(rng.Chance(80) ? 0 : int32_t(rng.Below(4)) - 2);
    o.attribute[0x6a] = uint16_t((rng.Chance(40) ? 2 : 0) | 0x11);
    o.stateFlags = rng.Next();
    for (int32_t &argument : o.arguments) argument = int32_t(rng.Below(12)) - 2;
    o.fixed[0] = int32_t(rng.Below(20 * 16));
    o.fixed[1] = int32_t(rng.Below(20 * 16));
    o.level = int16_t(int32_t(rng.Below(5)) - 1);
    o.facing = int32_t(rng.Below(8));
    o.kind = rng.Chance(40) ? 8 + int32_t(rng.Below(2)) : 4;
    o.group = rng.Chance(80) ? int32_t(kGroupIndex) : 1;
    o.info = &w.info[i];
    o.model = rng.Chance(80) ? &w.model[i] : nullptr;
    o.tracker = &w.tracker[i];
    o.treeSim = &w.treeSim;
    o.slotCount = int(rng.Below(FakeObject::kSlots + 1));
    for (int s = 0; s < FakeObject::kSlots; ++s) {
        // What stands in a slot comes after the object and all its parts, so nothing holds itself.
        const int next = last + 1;
        o.held[s] = next < kObjects && rng.Chance(20) ? &w.object[next + int(rng.Below(uint32_t(kObjects - next)))] : nullptr;
        o.slot[s] = rng.Chance(80) ? &w.slotKind[rng.Below(5)] : nullptr;
        for (float &offset : o.slotOffset[s]) offset = rng.Quarter(-2, 16);
    }
    o.rectCount = int(rng.Below(FakeObject::kRects + 1));
    for (auto &rect : o.rects) {
        for (int c = 0; c < 6; ++c) rect[c] = c % 3 == 2 ? 0.0f : rng.Quarter(-2, 16);
    }

    FakeTracker &t = w.tracker[i];
    t.id = i;
    Register(&t, &t.count, "tracker", i);
    t.lead = &w.tracker[first];
    t.next = i < last ? &w.tracker[i + 1] : nullptr;
    t.object = &o;

    FakeInfo &info = w.info[i], &master = w.master[i];
    Register(&info, nullptr, "info", i);
    Register(&master, nullptr, "master", i);
    Register(&w.definition[i], nullptr, "definition", i);
    info.dataId = rng.Chance(25) ? rng.Pick(kGuids) : 10u + rng.Below(6);
    info.linked = &master;
    info.definition = nullptr;
    info.behavior = &w.behavior;
    master.dataId = rng.Chance(90) ? kFirstMasterGuid + uint32_t(i) : kUnknownGuid;
    master.linked = nullptr;
    master.definition = rng.Chance(85) ? &w.definition[i] : nullptr;
    master.behavior = nullptr;
    FakeDefinition &d = w.definition[i];
    d.objectType = int32_t(rng.Below(5)) + 6;
    d.functionSort = int32_t(rng.Below(2) * 0x800 + rng.Below(4) * 0x1000 + 0x401);
    d.field45 = rng.Pick(kField45);
    d.has45 = rng.Chance(80);
    d.linkedGuid = rng.Chance(40) ? 0 : int32_t(rng.Chance(80) ? kFirstMasterGuid + rng.Below(kObjects) : kUnknownGuid);

    static const int32_t bases[2] = {-4, int32_t(offsetof(FakeModel, aggregate)) - 4};
    FakeModel &m = w.model[i];
    m = {};
    m.vt = T().model.Slots();
    m.bases = bases;
    m.aggregate = {T().aggregate.Slots(), &m};
    m.id = i;
    m.owner = &o;
    m.shown = rng.Chance(40);
    m.nodes = int(rng.Below(4));
    Register(&m, &m.count, "model", i);
    gNames[&m.aggregate] = "aggregate of " + Name(&m);

    // The generated interface does not know the arguments of SetLowStateFlags (slot 31): it has a function of its own.
    constexpr size_t kInterfaceSlots = 359;
    static void *slots[kInterfaceSlots];
    if (!slots[0]) {
        std::memcpy(slots, *static_cast<const void *const *>(static_cast<const void *>(&o)), sizeof(slots));
        slots[31] = reinterpret_cast<void *>(&FakeObject::SetLowStateFlags);
    }
    void **const table = slots;
    std::memcpy(static_cast<void *>(&o), &table, sizeof(table));
}

// Gives the object table a function for slot 84, which its generated interface has no name for.
inline void ResetObjectTable()
{
    constexpr size_t kInterfaceSlots = 91;
    static void *slots[kInterfaceSlots];
    if (!slots[0]) {
        std::memcpy(slots, *static_cast<const void *const *>(static_cast<const void *>(&gWorld.objects)), sizeof(slots));
        slots[84] = reinterpret_cast<void *>(&FakeObjectTable::CreateObjectGroup);
    }
    void **const table = slots;
    std::memcpy(static_cast<void *>(&gWorld.objects), &table, sizeof(table));
}

// Gives a block of bytes standing for an object its table.
inline void SetTable(uint8_t *bytes, Table &table)
{
    void **const slots = table.Slots();
    std::memcpy(bytes, &slots, sizeof(slots));
}

// Puts a counted fake (or null) into a reference of the tool's without running its assignment.
template <class Ref> void Hold(Ref &ref, void *fake, Counted *count)
{
    static_assert(sizeof(Ref) == 4);
    std::memcpy(static_cast<void *>(&ref), &fake, 4);
    if (count) count->Add();
}
template <class Ref> void HoldRecord(Ref &ref, int index)
{
    FakeUndoable *const record = index < 0 ? nullptr : &gWorld.record[index];
    Hold(ref, record, record ? &record->count : nullptr);
}
// The object a record is about.
inline void SetRecordObject(int index, FakeObject *object)
{
    std::memcpy(static_cast<void *>(&gWorld.record[index].Object()->mObject), &object, 4);
}

inline void ResetTool(Rng &rng)
{
    World &w = gWorld;
    std::memset(w.tool, 0xcd, sizeof(w.tool));
    SetTable(w.tool, T().tool);
    gNames[w.tool] = "tool";
    cTSUserToolObject *const tool = Tool();

    tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&w.window);
    tool->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&w.worldDb);
    tool->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&w.undoManager);
    tool->mHasDefinition = rng.Chance(70);
    tool->mHasLinkedDefinition = rng.Chance(70);
    tool->mLinkedObjectActive = rng.Chance(50);
    // Both records exist whenever the tool may change between them.
    const bool both = tool->mHasDefinition && tool->mHasLinkedDefinition;
    HoldRecord(tool->mUndoable, both || rng.Chance(80) ? 0 : -1);
    HoldRecord(tool->mLinkedUndoable, both || rng.Chance(60) ? 1 : -1);
    HoldRecord(tool->mFloorUndoable, rng.Chance(60) ? 2 : -1);
    HoldRecord(tool->mHeightUndoable, rng.Chance(60) ? 3 : -1);
    HoldRecord(tool->mWallUndoable, rng.Chance(60) ? 4 : -1);
    HoldRecord(tool->mFoundationUndoable, rng.Chance(60) ? 5 : -1);
    HoldRecord(tool->mStairsUndoable, rng.Chance(60) ? 6 : -1);
    FakeModel *const model = rng.Chance(40) ? &w.model[rng.Below(kObjects)] : nullptr;
    Hold(tool->mModel, model, model ? &model->count : nullptr);

    tool->mPosition = {rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(3))};
    tool->mSnappedPosition = tool->mPosition;
    for (float &offset : tool->mGrabOffset) offset = rng.Quarter(-2, 16);
    tool->mGrabScreenX = tool->mGrabScreenY = 0;
    tool->mObjectGuid = tool->mLinkedObjectGuid = 0;
    tool->mCursorFacing = int32_t(rng.Below(5)) - 1;
    tool->mDefaultCursor = 0x77;
    tool->mTurnedByDrag = rng.Chance(50);
    tool->mPlacingNew = rng.Chance(50);
    new (&tool->mMaterials) std::vector<cRZAutoRefCount<cITSModelMaterialEntry>>;
    new (&tool->mPlacementIcons) std::vector<PlacementIcons>;
    new (&tool->mSnapState) SnapState;
    for (uint32_t n = rng.Below(3); n; --n) {
        tool->mMaterials.push_back(
            cRZAutoRefCount<cITSModelMaterialEntry>(reinterpret_cast<cITSModelMaterialEntry *>(&w.material[2 + n % 2])));
    }
    const uint32_t pairs = rng.Below(4);
    for (uint32_t i = 0; i < pairs; ++i) {
        PlacementIcons icons;
        for (uint32_t k = 0; k < 2; ++k) {
            icons.mNodes[k] = reinterpret_cast<nGZSceneGraph::cIRenderableNode *>(&w.node[4 + 2 * i + k]);
        }
        tool->mPlacementIcons.push_back(icons);
    }
}

inline void Reset(uint32_t seed)
{
    Rng rng{seed * 2654435761u + 77u};
    World &w = gWorld;
    Tables &t = T();
    gNames.clear();
    gCounted.clear();

    Place(w.globals, t.globals, "globals");
    Place(w.simSystem, t.simSystem, "simsystem");
    Place(w.simulator, t.simulator, "simulator");
    Place(w.worldDb, t.worldDb, "world");
    Place(w.partitions, t.partitions, "partitions");
    Place(w.graph, t.graph, "graph");
    Place(w.pools, t.pools, "pools");
    Place(w.sceneSystem, t.sceneSystem, "scenesystem");
    Place(w.sceneManager, t.sceneManager, "scenemanager");
    Place(w.strategies, t.strategies, "strategies");
    Place(w.strategy, t.plain, "strategy");
    Place(w.sound, t.sound, "sound");
    Place(w.messageServer, t.messageServer, "messageserver");
    Place(w.settings, t.settings, "settings");
    Place(w.behavior, t.behavior, "behavior");
    Place(w.window, t.window, "window");
    Place(w.undoManager, t.undoManager, "undomanager");
    Place(w.message, t.text, "message");
    Place(w.modelTree, t.node, "modeltree");
    for (int i = 0; i < kVertices; ++i) {
        Place(w.vertex[i], t.vertex, "vertex", i);
        Place(w.edge[i], t.edge, "edge", i);
        for (int c = 0; c < 2; ++c) w.vertex[i].position[c] = float(rng.Below(12));
        w.vertex[i].position[2] = FromBits(int32_t(rng.Below(2)));
    }
    for (int i = 0; i < kNodes; ++i) Place(w.node[i], t.node, "node", i);
    for (int i = 0; i < kLotNode; ++i) w.node[i].parent = rng.Chance(50) ? &w.node[kLotNode] : nullptr;
    if (rng.Chance(80)) {
        w.modelTree.shape = &w.node[1];
        w.node[1].parent = &w.node[kLotNode];
    }
    for (int i = 0; i < 3; ++i) Place(w.iterator[i], t.iterator, "iterator", i);
    for (int i = 0; i < 5; ++i) Place(w.slotKind[i], t.slotKind, "slotkind", i);
    for (int i = 0; i < 4; ++i) {
        Place(w.material[i], t.plain, "material", i);
        Place(w.child[i], t.plain, "child", i);
    }

    Register(&w.definitions, nullptr, "definitions");
    Register(&w.objects, nullptr, "objects");
    ResetObjectTable();
    Register(&w.treeSim, nullptr, "treesim");
    for (int first = 0; first < kObjects;) {
        const int last = (std::min)(first + (rng.Chance(50) ? int(rng.Below(3)) + 1 : 0), kObjects - 1);
        for (int i = first; i <= last; ++i) ResetObject(rng, i, first, last);
        first = last + 1;
    }

    w.nextRecord = 7;
    for (int i = 0; i < kRecords; ++i) {
        FakeUndoable &r = w.record[i];
        std::memset(r.bytes, 0, sizeof(r.bytes));
        SetTable(r.bytes, t.record);
        Register(&r, &r.count, "record", i);
        r.Object()->mMode = rng.Below(4);
        SetRecordObject(i, rng.Chance(85) ? &w.object[rng.Below(kObjects)] : nullptr);
    }

    w.group.members = int32_t(rng.Below(4));
    for (uint32_t &id : w.group.ids) id = rng.Chance(85) ? rng.Below(kObjects) : 40u;
    w.lot.type = rng.Chance(70) ? (rng.Chance(50) ? 2u : 5u) : rng.Below(7);
    w.controller.mode = rng.Chance(85) ? 0x0bea28c2u : 0x0bea28c3u;
    w.controller.lot = rng.Chance(85) ? &w.lot : nullptr;
    w.treeSim.answer = rng.Chance(70);

    w.cheat = rng.Chance(8);
    w.noObjectTable = rng.Chance(8);
    w.dormDisabled = rng.Chance(60);
    w.deletes = rng.Chance(50);
    w.inventoryMode = rng.Chance(40);
    w.hasMessage = rng.Chance(85);
    w.lookupAnswer = rng.Chance(85);
    w.vertexFound = rng.Chance(80);
    w.rayHits = rng.Chance(75);
    w.treeId = rng.Pick(kTrees);
    w.funds = int32_t(rng.Below(2000)) - 200;
    w.minLevel = -int32_t(rng.Below(3));
    w.maxLevel = int32_t(rng.Below(5));
    w.minGrade = int32_t(rng.Below(6));
    w.maxX = int32_t(rng.Below(40)) + 10;
    w.maxY = int32_t(rng.Below(40)) + 10;
    w.ringLength = int32_t(rng.Below(4)) + 1;
    w.tileObjects = int32_t(rng.Below(5));
    w.roof = rng.Chance(30) ? -1 : int32_t(rng.Below(5));
    // Next() has 24 bits, so two of them make a mask of 32.
    const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
    w.placeable = mask() & mask();
    if (rng.Chance(30)) w.placeable = ~w.placeable;
    if (rng.Chance(20)) w.placeable = 0;
    w.onByteTile = mask() & mask() & mask();
    w.snaps = mask() | mask();
    w.fences = mask() | mask() | mask();
    w.deckTiles = mask();
    w.inWorld = mask() | mask();
    w.walked = 0;
    w.posted.clear();
    w.controller.family = nullptr;

    new (w.state) SnapState;
    ResetTool(rng);

    for (int i = 0; i < kObjects; ++i) {
        FakeObject &o = w.object[i];
        o.redirects = rng.Chance(40);
        o.groupMates = mask() & mask();
        o.slotPart = rng.Chance(75) ? &o : rng.Chance(75) ? &w.object[rng.Below(kObjects)] : nullptr;
        w.definition[i].linkedFromGuid = int32_t(kFirstMasterGuid + rng.Below(kObjects));
        w.definition[i].price = int32_t(rng.Below(3000));
        o.available = rng.Chance(75);
        o.cornerCount = int(rng.Below(5));
        o.kind5 = rng.Chance(60);
        o.standsIn = rng.Chance(30) ? &w.object[rng.Below(kObjects)] : nullptr;
        o.standsInSlot = int16_t(rng.Below(4));
        o.standing = rng.Quarter(0, 40);
        o.lowFlags = rng.Below(16);
        o.worth = int32_t(rng.Below(3000));
        o.attributes = rng.Chance(80) ? &w.attributes[i] : nullptr;
        w.attributes[i].margin3c = rng.Below(4);
        o.dropsFloor = rng.Chance(50);
        o.needsFloor = rng.Chance(50);
        o.flattensGround = rng.Chance(50);
        o.postTransform = rng.Chance(30);
        for (int32_t &at : w.tracker[i].tile) at = int32_t(rng.Below(3));
    }
    w.objects.created = rng.Chance(85) ? int32_t(rng.Below(kObjects)) : -1;
    for (int16_t &id : w.occupant) id = int16_t(rng.Chance(40) ? 0 : rng.Below(kObjects));
    w.roads = rng.Below(16);
    w.messageEmpty = rng.Chance(20);
}

inline void LogReports(const char *what, const SnapState &state)
{
    for (const SnapErrorReport &report : state.Reports()) {
        Log("%s: %#x at %s %s kind %u", what, report.Code(), Words(&report.Position(), 3).c_str(),
            Name(report.Object()).c_str(), report.GetKind());
    }
    Log("%s: %zu by code, %zu by position, %zu by object", what, state.ReportsByCode().size(),
        state.ReportsByPosition().size(), state.ReportsByObject().size());
}

// Logs what the call left behind, and takes the containers down again.
inline void Finish()
{
    World &w = gWorld;
    for (cIGZMessage2Standard *const message : w.posted) Log("message count %u", message->Release());
    w.posted.clear();
    LogReports("state", *State());
    State()->~SnapState();

    cTSUserToolObject *const tool = Tool();
    LogReports("tool state", tool->mSnapState);
    for (const auto &material : tool->mMaterials) Log("tool material %s", Name(material.Get()).c_str());
    for (const PlacementIcons &icons : tool->mPlacementIcons)
        Log("tool icons %s %s", Name(icons.mNodes[0].Get()).c_str(), Name(icons.mNodes[1].Get()).c_str());
    // The rest of the tool, word by word: the containers' own words are left out, pointers go by name.
    std::string words;
    for (uint32_t at = 0; at < sizeof(w.tool); at += 4) {
        if (at >= offsetof(cTSUserToolObject, mMaterials) && at < offsetof(cTSUserToolObject, mDoorOrWindowType)) continue;
        void *word;
        std::memcpy(&word, w.tool + at, 4);
        words += gNames.count(word) ? Name(word) : Words(&word, 1);
        words += ' ';
    }
    for (size_t from = 0; from < words.size(); from += 300) Log("tool %s", words.substr(from, 300).c_str());

    for (const auto &[what, count] : gCounted) {
        if (count->refs != count->initial) Log("%s count %+d", Name(what).c_str(), count->refs - count->initial);
    }
    // Taken down after the counts were read: these release what they still hold.
    tool->mSnapState.~SnapState();
    tool->mMaterials.~vector();
    tool->mPlacementIcons.~vector();
}

// ---- stand-ins ----
// World lookups with worlds of their own are stood in on both sides. Those that answer a question compute it from their
// arguments; those that would file reports are logged with them.
struct Stands {
    static WorldPoint *__cdecl LevelOfGround(WorldPoint *out, const float *in)
    {
        *out = {in[0], in[1], int32_t(std::floor(in[2]))};
        return out;
    }
    static WorldPoint *__cdecl LevelAboveGround(WorldPoint *out, const float *in)
    {
        *out = {in[0], in[1], int32_t(std::floor(in[2])) + 20};
        return out;
    }
    static int32_t *__cdecl WithTileValue(int32_t *out, const int32_t *in)
    {
        float z;
        std::memcpy(&z, in + 2, sizeof(z));
        out[0] = in[0];
        out[1] = in[1];
        out[2] = int32_t(std::floor(z)) + 20;
        return out;
    }
    static float *__cdecl GroundHeight(float *out, const float *in)
    {
        int32_t level;
        std::memcpy(&level, &in[2], 4);
        const float at[3] = {in[0], in[1], in[0] * 0.5f - in[1] * 0.25f + float(level % 8) * 4.0f};
        std::memcpy(out, at, sizeof(at));
        return out;
    }
    static double __cdecl GroundHeightAt(const WorldPoint *point)
    {
        const int32_t mix = int32_t(std::floor(point->x * 2)) * 7 + int32_t(std::floor(point->y * 2)) * 13 + point->level * 5;
        return double(mix % 17) * 0.3;
    }
    static bool __cdecl DeckFoundation(const uint32_t *id) { return *id != 0; }
    static bool __cdecl Fence(const uint32_t *id) { return *id != 0; }
    static bool __cdecl RoomListed(const float *position, const std::vector<int32_t> *rooms)
    {
        return PointHash(position) % 3 == uint32_t(rooms->size());
    }
    static bool __cdecl Road(const int32_t *tile)
    {
        const auto corner = [](int32_t at, int32_t edge) -> uint32_t {
            if (at != 0 && at != edge) Die("road tile", std::to_string(at).c_str());
            return at != 0;
        };
        if (tile[2] != 0) Die("road tile", "level");
        return Bit(gWorld.roads, corner(tile[0], gWorld.maxX) + 2 * corner(tile[1], gWorld.maxY));
    }
    static int32_t __cdecl MinGrade() { return gWorld.minGrade; }
    static void *__cdecl TileObject(int32_t index, const nTSWorld::WorldTile *tile, int32_t footprints)
    {
        const uint32_t pick = (TileHash(tile) + uint32_t(index) * 5) % (kObjects + 2);
        if (footprints != 1) Die("tile object", "footprints");
        return pick < uint32_t(kObjects) ? &gWorld.object[pick] : nullptr;
    }

    static uint32_t FacingBit(ifaces::cTSObject *object, int32_t facing)
    {
        return uint32_t(static_cast<FakeObject *>(object)->id * 8 + facing);
    }
    static const char *StateName(const SnapState *state)
    {
        return !state ? "no state" : state == State() ? "state" : state == &Tool()->mSnapState ? "tool state" : "own state";
    }
    static bool __cdecl OnByteTile(ifaces::cTSObject *object, const float *position, const int32_t *facing, SnapState *state)
    {
        Log("byte tile %s %s facing %d %s", Name(object).c_str(), Words(position, 3).c_str(), *facing, StateName(state));
        return Bit(gWorld.onByteTile, FacingBit(object, *facing));
    }
    static bool __cdecl Validate(ifaces::cTSObject *object, const float *position, const int32_t *facing, float size,
                                 float size2, uint32_t word, SnapState *state)
    {
        Log("validate %s %s facing %d %g %g %u %s", Name(object).c_str(), Words(position, 3).c_str(), *facing, size, size2,
            word, StateName(state));
        return Bit(gWorld.placeable, FacingBit(object, *facing));
    }
    static bool __cdecl ValidatePosition(ifaces::cTSObject *object, const float *position, float size, float size2,
                                         uint32_t word, SnapState *state)
    {
        Log("validate position %s %s %g %g %u %s", Name(object).c_str(), Words(position, 3).c_str(), size, size2, word,
            StateName(state));
        return Bit(gWorld.placeable, FacingBit(object, 0));
    }
    static bool __cdecl ValidateInPlace(ifaces::cTSObject *object, SnapState *state)
    {
        Log("validate in place %s %s", Name(object).c_str(), StateName(state));
        return Bit(gWorld.placeable, FacingBit(object, 1));
    }
    static bool __cdecl CanSnap(ifaces::cTSObject *object, ifaces::cTSObject *container, uint32_t slot, SnapState *state)
    {
        Log("snap %s into %s %u %s", Name(object).c_str(), Name(container).c_str(), slot, StateName(state));
        return Bit(gWorld.snaps, slot);
    }
    static float *__cdecl PartOffset(float *out, ifaces::ObjectTrackerHost *part, const int32_t *facing)
    {
        const int id = static_cast<FakeTracker *>(part)->id;
        const float at[3] = {float(id % 5) * 0.5f + float(*facing), float(id % 3) * 2.0f - float(*facing) * 0.25f,
                             FromBits(id % 3)};
        std::memcpy(out, at, sizeof(at));
        return out;
    }
    static cIGZUnknown *__cdecl ShapeUnder(nGZSceneGraph::cICompositionTreeNode *node)
    {
        auto *const plain = reinterpret_cast<Plain *>(node);
        return reinterpret_cast<cIGZUnknown *>(plain ? plain->shape : nullptr);
    }
    static bool __fastcall LookupMessage(SnapErrorReport *report, void *, void **out)
    {
        Log("message of %#x", report->Code());
        std::snprintf(gWorld.messageText, sizeof(gWorld.messageText), gWorld.messageEmpty ? "" : "because %#x",
                      report->Code());
        if (gWorld.hasMessage) {
            gWorld.message.count.Add();
            *out = &gWorld.message;
        }
        return gWorld.lookupAnswer;
    }
    static ScopedRef *__fastcall AcquireSettings(ScopedRef *ref)
    {
        gWorld.settings.count.Add();
        ref->mObject = &gWorld.settings;
        return ref;
    }
};

struct StandIns {
    shape::StandIn levelOfGround{0x7ddd90, &worldheights::WithLevelOfGround, &Stands::LevelOfGround};
    shape::StandIn withTileValue{0x7ddd30, &worldmath::WithTileValue, &Stands::WithTileValue};
    shape::StandIn levelAboveGround{0x7ddd60, &worldheights::WithLevelAboveGround, &Stands::LevelAboveGround};
    shape::StandIn groundHeight{0x7dddc0, &worldmath::WithGroundHeight, &Stands::GroundHeight};
    shape::StandIn groundHeightAt{0x7e4680, &worldheights::GroundHeightAt, &Stands::GroundHeightAt};
    shape::StandIn deckFoundation{0x7e24f0, &worldcatalog::IsDeckFoundation, &Stands::DeckFoundation};
    shape::StandIn fence{0x7ef760, &worldcatalog::IsKind1Or3, &Stands::Fence};
    shape::StandIn road{0x7e04a0, &worldheights::TerrainTypeIsRoad, &Stands::Road};
    shape::StandIn roomListed{0x7ddcf0, &worldlot::PositionRoomIsListed, &Stands::RoomListed};
    shape::StandIn minGrade{0x7e0f70, &worldlot::MinGradeOrDefault, &Stands::MinGrade};
    shape::StandIn tileObject{0x7e3690, &worldobjects::TileObject, &Stands::TileObject};
    shape::StandIn onByteTile{0x7e9af0, &ObjectPlacement::ObjectOnByteTile, &Stands::OnByteTile};
    shape::StandIn validate{0x7e8c60, &ObjectPlacement::Validate, &Stands::Validate};
    shape::StandIn validatePosition{0x7e8c10, &ObjectPlacement::ValidatePosition, &Stands::ValidatePosition};
    shape::StandIn validateInPlace{0x7e87a0, &ObjectPlacement::ValidateInPlace, &Stands::ValidateInPlace};
    shape::StandIn canSnap{0x7e8aa0, &primspatial::SpatialChecks::CanSnapIntoSlot, &Stands::CanSnap};
    shape::StandIn partOffset{0x7e72b0, &ObjectPlacement::PartOffsetFromLead, &Stands::PartOffset};
    shape::StandIn shapeUnder{0xaeba70, &nGZSceneGraph::ShapeRefOfNodeOrSubtree, &Stands::ShapeUnder};
    shape::StandIn lookupMessage{0x7f0c00, &::SnapErrorReport::LookupMessage, &Stands::LookupMessage};
    shape::StandIn acquireSettings{0x1cbaf3, &AcquireSettingsService, &Stands::AcquireSettings};
};

// The allocator service (slot 3 allocates, slot 4 frees), over the heap.
struct AllocatorService {
    void **vt;
    AllocatorService()
    {
        static Table table;
        table.On(3, [](void *, void *, uint32_t size) -> void * { return std::malloc(size); })
            .On(4, [](void *, void *, void *block) -> void { std::free(block); });
        vt = table.Slots();
    }
};
inline AllocatorService gAllocator;

// The cells of the game's cached services, and of the two words and three names the helpers read, for a scope.
class Cells {
public:
    Cells()
    {
        World &w = gWorld;
        Set(0x10c95d4, &gAllocator);
        Set(0x10c95d8, reinterpret_cast<void *>(uintptr_t(0x80000000))); // its guard: initialised
        Set(0x10c9378, nullptr); // no framework: null cached-service tests never fall back to a stale RZFramework()
        Set(0x10cc288, &w.globals);
        Set(0x10cc290, &w.simSystem);
        Set(0x10cc2a8, &w.controller);
        Set(0x10cc45c, &w.worldDb);
        Set(0x10cc458, &w.sceneSystem);
        Set(0x10cc460, &w.sceneManager);
        Set(0x10f51b4, &w.sound);
        Set(0x10f519c, &w.messageServer);
        Set(0x10dc94c, "tree of links");
        Set(0x10dc950, "tree of slots");
        Set(0x1023ba0, "good icon");
        Set(0x1023ba4, "bad icon");
        Set(0x10de540, reinterpret_cast<void *>(uintptr_t(0x5a5a01)));
        Set(0x10dec68, reinterpret_cast<void *>(uintptr_t(0x5a5a02)));
        Set(0x10de5dc, reinterpret_cast<void *>(uintptr_t(0x5a5a03)));
        Set(0x10de5e0, reinterpret_cast<void *>(uintptr_t(0x5a5a04)));
        Set(0x10de5e4, reinterpret_cast<void *>(uintptr_t(0x5a5a05)));
        Set(0x10de5f8, reinterpret_cast<void *>(uintptr_t(0x5a5a06)));
        Set(0x10de5fc, reinterpret_cast<void *>(uintptr_t(0x5a5a07)));
        Set(0x10de604, reinterpret_cast<void *>(uintptr_t(0x5a5a08)));
    }
    ~Cells()
    {
        for (const auto &[cell, old] : mSaved) *cell = old;
    }
    Cells(const Cells &) = delete;
    Cells &operator=(const Cells &) = delete;

private:
    void Set(uint32_t rva, const void *value)
    {
        const void **const cell = GameAddress<const void *>(rva);
        mSaved.push_back({cell, *cell});
        *cell = value;
    }
    std::vector<std::pair<const void **, const void *>> mSaved;
};

// ---- the comparison ----
// The original at `rva` with the type of ours: free functions and adapters as they are, members through thiscall.
template <class R, class... A> auto Original(difftest::Context &ctx, uint32_t rva, R(__cdecl *)(A...))
{
    return ctx.Original<R(__cdecl *)(A...)>(rva);
}
template <class R, class... A> auto Original(difftest::Context &ctx, uint32_t rva, R(__stdcall *)(A...))
{
    return ctx.Original<R(__stdcall *)(A...)>(rva);
}
template <class R, class... A> auto Original(difftest::Context &ctx, uint32_t rva, R(__fastcall *)(A...))
{
    return ctx.Original<R(__fastcall *)(A...)>(rva);
}
template <class R, class C, class... A> auto Original(difftest::Context &ctx, uint32_t rva, R (C::*)(A...))
{
    return ctx.Original<R(__thiscall *)(C *, A...)>(rva);
}
template <class R, class C, class... A> auto Original(difftest::Context &ctx, uint32_t rva, R (C::*)(A...) const)
{
    return ctx.Original<R(__thiscall *)(const C *, A...)>(rva);
}

inline int gSide; // of the run going on: 0 the original's, 1 ours

// Runs `body(rng)` once a side for each seed and compares the logs: what the body logs (results, out arguments), what the
// fakes log, and what Finish() finds. A test whose cases all come out alike shows nothing, so at least `outcomes` different
// logs are asked for.
template <class Body> void CompareSides(difftest::Context &ctx, size_t outcomes, uint32_t trials, Body body)
{
    difftest_alloc::GameAllocatorFixture blocks; // messages live in it
    Cells cells;
    StandIns standIns;
    std::set<std::vector<std::string>> seen;
    // So that neither grows during a run: a test that counts heap blocks would count that for the side that came first.
    gLog.reserve(4096);
    gWorld.posted.reserve(256);
    for (uint32_t seed = 0; seed < trials; ++seed) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gSide = side;
            Reset(seed);
            gLog.clear();
            Rng rng{seed * 40503u + 11u};
            body(rng);
            Finish();
            if (!side && seen.size() < outcomes) seen.insert(gLog);
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] == logs[1]) continue;
        size_t at = 0;
        while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
        ctx.Fail("seed %u line %zu: %s / %s", seed, at, at < logs[0].size() ? logs[0][at].c_str() : "(end)",
                 at < logs[1].size() ? logs[1][at].c_str() : "(end)");
    }
    if (seen.size() < outcomes) ctx.Fail("only %zu different outcomes", seen.size());
}

// The same for one function: `body(rng, call)`, `call` being the original or ours.
template <class Ours, class Body>
void Compare(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, uint32_t trials, Body body)
{
    const auto original = Original(ctx, rva, ours);
    CompareSides(ctx, outcomes, trials, [&](Rng &rng) {
        if (gSide) {
            body(rng, [&](auto... args) { return std::invoke(ours, args...); });
        } else {
            body(rng, [&](auto... args) { return original(args...); });
        }
    });
}

} // namespace toolfx
