#pragma once
// What lot_route gives cTSRoute to plan with, where the game has a running simulation: the sim that walks, the pieces
// of furniture it walks to with their routing slots, the simulation's random numbers, the two classes the slots' module
// registers, and a stream in memory for a route's save. Each answers from a plain script the question fills in. A call
// the script has no answer for stops the program and names itself.
#include "game/vtable.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/cITSSlot.h"
#include "lot_route_person.h"
#include "lot_world_load.h"
#include "rz/cRZRandom.h"
#include "ts/cTSSimSystem.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <new>
#include <vector>

namespace lotroute {

// --- Routing slots ---------------------------------------------------------------------------------------------------

// How a sim faces at a slot; from 0, the octant it faces.
constexpr int32_t kFacingAny = -3, kFacingAway = -2, kFacingToward = -1;

// A routing slot as an object's SLOT resource describes it: where around the object a sim may stand, and how it faces.
struct SlotScript {
    bool isNamed = false;            // one of the object's own places rather than a ring around it
    bool allowsAnyApproach = false;  // the object's own position will do
    uint32_t approachDirections = 0; // a bit per octant around the object
    bool hasFallbackDirection = false;
    int32_t facing = kFacingToward;
    bool ignoresRoom = false, ignoresWall = false, ignoresFence = false;
    bool ignoresActorRadius = false, negatesActorRadius = false;
    bool randomizesScore = false, prefersCurrentPosition = false;
    bool reportsFailure = false, allowsUnevenGround = false, allowsLowerLevel = false;
    bool usesFixedPosition = false, usesWorldOrientation = false;
    bool isSeat = false, isContainer = false;
    float minDistance = 0.5f, desiredDistance = 1.5f, preferredDistance = 1.0f;
    float stepDistance = 0.5f, distanceWeight = 1.0f;
    int32_t standing = 1, sitting = 0, otherStanding = 0; // how much each posture is wanted
    // A named slot's places, read through the object it belongs to.
    uint32_t standingPlaces = 1, exitPlaces = 1;
    float offset[2] = {0.0f, 0.0f};
    int32_t placeFacing = 0;
};

// The part of a slot every kind of slot shares (cITSSlot).
class SlotData : public ifaces::cITSSlot {
public:
    explicit SlotData(const SlotScript &script) : mScript(script) {}
    uint32_t GetFlags() override { return mScript.isNamed ? kNamedFlag : 0; }
    uint32_t GetUnidentified1C() override { return Unasked("slot data", "GetUnidentified1C"); }
    const SlotScript &Script() const { return mScript; }

    // UNKNOWN: the interface's slots without a name. The routing reads only the flags of a slot's data.
    void vf0_cITSSlot() override { Unasked("slot data", "slot 0"); }
    void vf1_cITSSlot() override { Unasked("slot data", "slot 1"); }
    void vf2_cITSSlot() override { Unasked("slot data", "slot 2"); }
    void vf3_cITSSlot() override { Unasked("slot data", "slot 3"); }
    void vf4_cITSSlot() override { Unasked("slot data", "slot 4"); }
    void vf5_cITSSlot() override { Unasked("slot data", "slot 5"); }
    void vf6_cITSSlot() override { Unasked("slot data", "slot 6"); }
    void vf7_cITSSlot() override { Unasked("slot data", "slot 7"); }

private:
    static constexpr uint32_t kNamedFlag = 0x20000;
    const SlotScript &mScript;
};

// cITSRoutingSlot (0xfba4da4f). Its slots are declared here, in the interface's order: the generated interface leaves
// QueryInterface, AddRef and Release as untyped slots, and the routing counts a slot through them.
class PlannedSlot : public cIGZUnknown {
public:
    // UNKNOWN: Slot14 to Slot58 below, by their place in the vtable. No routing source calls them. Those next to a
    // reader (14, 22, 24, 26, 41) are likely its setter, which nothing has shown yet.
    static constexpr uint32_t kClassId = 0xfba4da54, kIid = 0xfba4da4f;

    explicit PlannedSlot(const SlotScript &script = {}) : mScript(script), mData(mScript) {}
    PlannedSlot(const PlannedSlot &) = delete; // its data refers to its own script
    PlannedSlot &operator=(const PlannedSlot &) = delete;

    const SlotScript &Script() const { return mScript; }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != kIid) Unasked("routing slot", "QueryInterface of another interface");
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return 1; } // the question keeps its slots: nothing is counted
    uint32_t Release() override { return 1; }

    virtual void *GetSlotData() { return &mData; } // slot 3
    virtual uint32_t GetOccupantId() { return Unasked("routing slot", "GetOccupantId"); }
    virtual bool AllowsAnyApproach() { return mScript.allowsAnyApproach; }
    virtual void ClearApproachDirections()
    {
        mScript.approachDirections = 0;
        mScript.allowsAnyApproach = true;
    }
    virtual bool HasApproachDirection(int32_t octant) { return (mScript.approachDirections >> octant & 1) != 0; }
    virtual void AddApproachDirection(int32_t octant) // slot 8
    {
        mScript.approachDirections |= 1u << octant;
        mScript.allowsAnyApproach = false;
    }
    virtual bool IsFacingAny() { return mScript.facing == kFacingAny; }
    virtual void SetFacingAny() { mScript.facing = kFacingAny; }
    virtual bool IsFacingAway() { return mScript.facing == kFacingAway; }
    virtual void SetFacingAway() { mScript.facing = kFacingAway; }
    virtual bool IsFacingToward() { return mScript.facing == kFacingToward; }
    virtual void Slot14() { Unasked("routing slot", "slot 14"); }
    virtual int32_t GetFacing() { return mScript.facing; }
    virtual void SetFacing(int32_t octant) { mScript.facing = octant; } // slot 16
    virtual bool IgnoresRoom() { return mScript.ignoresRoom; }
    virtual void SetIgnoresRoom(bool ignores) { mScript.ignoresRoom = ignores; }
    virtual bool IgnoresWall() { return mScript.ignoresWall; }
    virtual void SetIgnoresWall(bool ignores) { mScript.ignoresWall = ignores; }
    virtual bool IgnoresFence() { return mScript.ignoresFence; }
    virtual void Slot22() { Unasked("routing slot", "slot 22"); }
    virtual bool NegatesActorRadius() { return mScript.negatesActorRadius; }
    virtual void Slot24() { Unasked("routing slot", "slot 24"); }
    virtual bool IgnoresActorRadius() { return mScript.ignoresActorRadius; }
    virtual void Slot26() { Unasked("routing slot", "slot 26"); }
    virtual bool HasFallbackApproachDirection() { return mScript.hasFallbackDirection; }
    virtual void SetFallbackApproachDirection(bool has) { mScript.hasFallbackDirection = has; }
    virtual void SetRandomizesScore(bool randomizes) { mScript.randomizesScore = randomizes; }
    virtual bool RandomizesScore() { return mScript.randomizesScore; } // slot 30
    virtual void SetPrefersCurrentPosition(bool prefers) { mScript.prefersCurrentPosition = prefers; }
    virtual bool PrefersCurrentPosition() { return mScript.prefersCurrentPosition; }
    virtual void SetReportsFailure(bool reports) { mScript.reportsFailure = reports; }
    virtual bool GetReportsFailure() { return mScript.reportsFailure; }
    virtual void SetAllowsUnevenGround(bool allows) { mScript.allowsUnevenGround = allows; }
    virtual bool GetAllowsUnevenGround() { return mScript.allowsUnevenGround; }
    virtual void SetAllowsLowerLevel(bool allows) { mScript.allowsLowerLevel = allows; }
    virtual bool AllowsLowerLevel() { return mScript.allowsLowerLevel; }
    virtual void Slot39() { Unasked("routing slot", "slot 39"); }
    virtual bool UsesFixedPosition() { return mScript.usesFixedPosition; } // slot 40
    virtual void Slot41() { Unasked("routing slot", "slot 41"); }
    virtual bool IsSeatSlot() { return mScript.isSeat; }
    virtual void Slot43() { Unasked("routing slot", "slot 43"); }
    virtual void Slot44() { Unasked("routing slot", "slot 44"); }
    virtual bool IsContainerSlot() { return mScript.isContainer; }
    virtual float GetMinDistance() { return mScript.minDistance; }
    virtual float GetDesiredDistance() { return mScript.desiredDistance; }
    virtual float GetPreferredDistance() { return mScript.preferredDistance; }
    virtual float GetStepDistance() { return mScript.stepDistance; }
    virtual float GetDistanceWeight() { return mScript.distanceWeight; } // slot 50
    virtual void SetDistanceWeight(float weight) { mScript.distanceWeight = weight; }
    virtual void SetDistances(float least, float desired, float preferred)
    {
        mScript.minDistance = least;
        mScript.desiredDistance = desired;
        mScript.preferredDistance = preferred;
    }
    virtual void SetStepDistance(float step) { mScript.stepDistance = step; }
    virtual int32_t GetSlotParam(int32_t posture) { return *Posture(posture); }
    virtual void SetSlotParam(int32_t posture, int32_t wanted) { *Posture(posture) = wanted; }
    virtual void Slot56() { Unasked("routing slot", "slot 56"); }
    virtual void Slot57() { Unasked("routing slot", "slot 57"); }
    virtual void Slot58() { Unasked("routing slot", "slot 58"); }
    virtual bool UsesWorldOrientation() { return mScript.usesWorldOrientation; } // slot 59

private:
    int32_t *Posture(int32_t posture)
    {
        switch (posture) {
        case 0: return &mScript.standing;
        case 1: return &mScript.sitting;
        case 2: return &mScript.otherStanding;
        default: return Unasked("routing slot", "a posture above 2");
        }
    }

    SlotScript mScript;
    SlotData mData;
};

// The slot a loading route makes for a save whose slot was not one of its object's: the route alone owns it.
class MadeSlot : public PlannedSlot {
public:
    static void *__cdecl Create() { return static_cast<cIGZUnknown *>(new (std::nothrow) MadeSlot); }
    uint32_t AddRef() override { return ++mReferences; }
    uint32_t Release() override
    {
        const uint32_t left = --mReferences;
        if (left == 0) delete this;
        return left;
    }

private:
    uint32_t mReferences = 0;
};

// cITSObjectSlot (0xfba4da4d): a place on an object that another object can be put in, and, made empty by its class,
// what the placing rules ask which kinds of placing a posture allows.
class ObjectSlot : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0xfba4da53, kIid = 0xfba4da4d;
    static constexpr uint32_t kOnTheFloor = 1; // the one kind of placing asked about, and its bit
    static void *__cdecl Create() { return static_cast<cIGZUnknown *>(new (std::nothrow) ObjectSlot); }

    explicit ObjectSlot(int16_t occupantId = 0) : mOccupantId(occupantId) {}

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != kIid) Unasked("object slot", "QueryInterface of another interface");
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mReferences; }
    uint32_t Release() override
    {
        const uint32_t left = --mReferences;
        if (left == 0) delete this;
        return left;
    }

    // UNKNOWN: Slot3 and Slot5 to Slot10, by their place in the vtable. Of this interface the routing asks only for the
    // occupant, and the placing rules only for the mask.
    virtual void Slot3() { Unasked("object slot", "slot 3"); }
    virtual int16_t GetOccupantId() { return mOccupantId; }
    virtual void Slot5() { Unasked("object slot", "slot 5"); }
    virtual void Slot6() { Unasked("object slot", "slot 6"); }
    virtual void Slot7() { Unasked("object slot", "slot 7"); }
    virtual void Slot8() { Unasked("object slot", "slot 8"); }
    virtual void Slot9() { Unasked("object slot", "slot 9"); }
    virtual void Slot10() { Unasked("object slot", "slot 10"); }
    virtual uint32_t GetMaskForKind(uint32_t kind) // slot 11
    {
        if (kind != kOnTheFloor) Unasked("object slot", "GetMaskForKind of another kind");
        return kOnTheFloor;
    }

private:
    int16_t mOccupantId;
    uint32_t mReferences = 0;
};

// The classes the slots' module registers, for the component registry of either side.
inline const std::vector<lotworld::ClassEntry> &StandInClasses()
{
    static const std::vector<lotworld::ClassEntry> classes = {{PlannedSlot::kClassId, &MadeSlot::Create},
                                                              {ObjectSlot::kClassId, &ObjectSlot::Create}};
    return classes;
}

// --- Objects ---------------------------------------------------------------------------------------------------------

constexpr int32_t kPersonKind = 2, kFurnitureKind = 4, kWallSideKind = 8; // cTSObject::ObjectKind

// The attributes (cTSObject::GetAttribute) routing and placing read besides kFacingAttribute, by what they say.
enum ObjectAttribute : uint32_t {
    kHeldByAttribute = 2,      // the object a sitting sim is on
    kPlacingKindsAttribute = 4, // ObjectSlot::GetMaskForKind's bits
    kRoutingFlagsAttribute = 8, // set while the slot's places are read, put back afterwards
    kLeadTileAttribute = 0xd,
    kRoomRuleAttribute = 0x1e,
    kMovementFlagsAttribute = 0x28, // 0x4000: people may stand in it
    kSiteFlagsAttribute = 0x2a,     // what it may be put on: 1 a floor, 2 the ground
    kPlacementTypeAttribute = 0x3b,
    kStackingAttribute = 0x3f,     // 2: shares its tile with no other such object
    kSurfaceFlagsAttribute = 0x52, // 0x20: a ceiling does not matter
    kCollisionFlagsAttribute = 0x62,
};

// A person's data (cITSPerson::GetPersonData) routing and placing read.
enum PersonDatum : uint32_t { kPostureDatum = 0, kRoutingRulesDatum = 0x44, kFootprintTurnDatum = 0x49 };

struct ObjectScript {
    int32_t kind = kFurnitureKind;
    std::map<uint32_t, uint16_t> attributes; // an attribute not listed is not expected
    std::map<uint32_t, uint16_t> personData; // a person's, the same
    std::vector<PlannedSlot *> routingSlots;
    std::vector<int16_t> occupants;            // who is in each of its containing slots, 0 for none
    ifaces::cTSObject *heldObject = nullptr;   // in its first slot
    ifaces::cTSObject *linkedObject = nullptr; // what it sits on or is held by
    int16_t containerId = 0, containerSlot = 0;
    bool isAvailable = true, isBusy = false;
    bool isSeat = false, isSeatBlocked = false, isMultiSlotSeat = false, isRoutingContainer = false;
    bool isPassable = false; // out of everyone's way (state flags 0x14)
    // What none of the suite's objects is or has, though the rules ask.
    cIGZUnknown *tracker = nullptr;      // an object of several tiles has one
    uint32_t stateFlags = 0;             // 0x14 is asked through isPassable
    uint16_t ownerId = 0;                // who has it in use
    uint16_t tileMargins = 0;            // four nibbles, sixteenths of a tile off each side of its footprint
    bool searchesFootprintTiles = false; // slot 107 (PlannedObject)
    bool hasPlacementFlags50 = false;
    bool sharesGroups = false;        // in a group with every other object
    uint8_t mayOverlapAnswer = 0;     // what its tree says when asked whether another object may overlap it
    int32_t petCode = 0;              // a person's: 19 to 50 and above 50 are the two kinds of pet
};

inline ObjectScript FurnitureScript()
{
    ObjectScript furniture;
    furniture.attributes = {{kHeldByAttribute, 0},       {kPlacingKindsAttribute, ObjectSlot::kOnTheFloor},
                            {kRoutingFlagsAttribute, 0}, {kLeadTileAttribute, 0},
                            {kRoomRuleAttribute, 0},     {kMovementFlagsAttribute, 0},
                            {kSiteFlagsAttribute, 3},    {kPlacementTypeAttribute, 0},
                            {kStackingAttribute, 0},     {kSurfaceFlagsAttribute, 0x20},
                            {kCollisionFlagsAttribute, 0}};
    return furniture;
}

inline ObjectScript PersonScript()
{
    ObjectScript person = FurnitureScript();
    person.kind = kPersonKind;
    person.personData = {{kPostureDatum, 0}, {kRoutingRulesDatum, 0}, {kFootprintTurnDatum, 0}};
    return person;
}

// An object's attribute table, of which its tile margins are read.
class MarginTable : public ifaces::AttributeTable {
public:
    explicit MarginTable(const ObjectScript &script) : mScript(script) {}
    uint32_t GetMarginAttribute(uint32_t index) override
    {
        constexpr uint32_t kMarginAttribute = 0x4d;
        if (index != kMarginAttribute) Unasked("attribute table", "GetMarginAttribute of another attribute");
        return mScript.tileMargins;
    }
    uint32_t GetFlags(uint32_t) override { return Unasked("attribute table", "GetFlags"); }
    // UNKNOWN: slots 0, 1, 2 and 4. The sources call only slots 3 and 5 of this table; no question reaches these.
    void vf0_AttributeTable() override { Unasked("attribute table", "slot 0"); }
    void vf1_AttributeTable() override { Unasked("attribute table", "slot 1"); }
    void vf2_AttributeTable() override { Unasked("attribute table", "slot 2"); }
    void vf4_AttributeTable() override { Unasked("attribute table", "slot 4"); }

private:
    const ObjectScript &mScript;
};

#define LOT_UNASKED(slot)                                                                                              \
    void vf##slot##_ObjectModule() override { Unasked("object module", "slot " #slot); }

// The simulation's object module, as an object hands it out: a save looks in it for the routing slots all objects
// share.
class SharedSlotsModule : public ifaces::ObjectModule {
public:
    std::vector<cIGZUnknown *> slots;

    void *GetRoutingSlots() override { return &slots; }

    void *GetPersons() override { return Unasked("object module", "GetPersons"); }
    void GetInteractionGroups(uint32_t, uint32_t, void *) override { Unasked("object module", "GetInteractionGroups"); }
    void GetFunctionTable(void *, uint32_t) override { Unasked("object module", "GetFunctionTable"); }
    ifaces::cTSObject *FindObject(int32_t) override { return Unasked("object module", "FindObject"); }
    // UNKNOWN: the module's slots without a name in the generated interface, here and in the list below. A route's save
    // and load call only GetRoutingSlots.
    void *vf30_ObjectModule(uint32_t) override { return Unasked("object module", "slot 30"); }
    void *vf31_ObjectModule() override { return Unasked("object module", "slot 31"); }
    void *vf32_ObjectModule(uint32_t) override { return Unasked("object module", "slot 32"); }
    uint32_t vf39_ObjectModule() override { return Unasked("object module", "slot 39"); }
    void *vf42_ObjectModule(uint32_t) override { return Unasked("object module", "slot 42"); }
    void *vf43_ObjectModule(uint32_t) override { return Unasked("object module", "slot 43"); }
    uint32_t vf73_ObjectModule(uint32_t) override { return Unasked("object module", "slot 73"); }
    void *vf76_ObjectModule(uint32_t) override { return Unasked("object module", "slot 76"); }
    uint32_t vf83_ObjectModule(uint32_t) override { return Unasked("object module", "slot 83"); }
    LOT_UNASKED(0) LOT_UNASKED(1) LOT_UNASKED(2) LOT_UNASKED(3) LOT_UNASKED(4) LOT_UNASKED(5) LOT_UNASKED(6)
    LOT_UNASKED(7) LOT_UNASKED(8) LOT_UNASKED(9) LOT_UNASKED(10) LOT_UNASKED(11) LOT_UNASKED(12) LOT_UNASKED(13)
    LOT_UNASKED(14) LOT_UNASKED(15) LOT_UNASKED(16) LOT_UNASKED(17) LOT_UNASKED(18) LOT_UNASKED(19) LOT_UNASKED(20)
    LOT_UNASKED(21) LOT_UNASKED(22) LOT_UNASKED(23) LOT_UNASKED(24) LOT_UNASKED(25) LOT_UNASKED(26) LOT_UNASKED(27)
    LOT_UNASKED(28) LOT_UNASKED(33) LOT_UNASKED(34) LOT_UNASKED(35) LOT_UNASKED(36) LOT_UNASKED(37) LOT_UNASKED(38)
    LOT_UNASKED(40) LOT_UNASKED(41) LOT_UNASKED(44) LOT_UNASKED(46) LOT_UNASKED(47) LOT_UNASKED(50) LOT_UNASKED(51)
    LOT_UNASKED(53) LOT_UNASKED(54) LOT_UNASKED(55) LOT_UNASKED(56) LOT_UNASKED(57) LOT_UNASKED(58) LOT_UNASKED(59)
    LOT_UNASKED(60) LOT_UNASKED(61) LOT_UNASKED(62) LOT_UNASKED(63) LOT_UNASKED(64) LOT_UNASKED(65) LOT_UNASKED(66)
    LOT_UNASKED(67) LOT_UNASKED(68) LOT_UNASKED(69) LOT_UNASKED(70) LOT_UNASKED(71) LOT_UNASKED(72) LOT_UNASKED(74)
    LOT_UNASKED(75) LOT_UNASKED(77) LOT_UNASKED(78) LOT_UNASKED(79) LOT_UNASKED(80) LOT_UNASKED(81) LOT_UNASKED(82)
};

#undef LOT_UNASKED

class PlannedObject : public WalkerObject {
public:
    PlannedObject(const WalkerState &state, const ObjectScript &script, cIGZUnknown &owner)
        : WalkerObject(state, owner), mScript(script), mMargins(script)
    {
    }

    void Join(ifaces::ObjectModule &module) { mModule = &module; }
    ifaces::ObjectModule *GetObjectModule() override { return mModule; }

    // Where it is.
    void *GetDefinitionKey(void *out) override { return GetWorldPosition(static_cast<float *>(out)); }
    float *GetWorldPosition(float *out) override
    {
        out[0] = mState.position[0];
        out[1] = mState.position[1];
        std::memcpy(&out[2], &mState.level, sizeof mState.level); // the third word is the level itself
        return out;
    }
    float *GetPlacedPosition(float *out) override // a point in space: each level is as high as this suite says
    {
        constexpr float kLevelHeight = 3.0f;
        out[0] = mState.position[0];
        out[1] = mState.position[1];
        out[2] = float(mState.level) * kLevelHeight;
        return out;
    }
    void CopyFixedPosition(void *out) override
    {
        worldmath::FloatsToFixed16(static_cast<int32_t *>(out), mState.position);
    }
    void *GetFixedPositionCopy(void *out) override
    {
        CopyFixedPosition(out);
        return out;
    }
    void *GetFixedPosition() override { return GetFixedPositionCopy(mFixedPosition); }
    uint8_t *GetTileBytes(uint8_t *out) override
    {
        // Three bytes, no more: ObjectPlacement's callers hand over arrays of three.
        float position[3];
        int32_t tile[3];
        worldmath::TileToBytes(reinterpret_cast<int8_t *>(out),
            worldmath::PositionToTile(tile, GetWorldPosition(position)));
        return out;
    }

    // Its outline, which the rules for two objects of one tile compare: the four edges of its tile.
    int32_t CountPlacementCorners() override { return 4; }
    float *GetPlacementCornerRect(float *out, int32_t index) override // (x, y, level) of both ends
    {
        constexpr float kCorners[4][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}};
        constexpr float kSameLevel = 0.0f; // relative to the object's
        if (index < 0 || index >= 4) Missing("placement corner", uint32_t(index));
        const float *from = kCorners[index], *to = kCorners[(index + 1) % 4];
        const float edge[6] = {from[0], from[1], kSameLevel, to[0], to[1], kSameLevel};
        std::copy(std::begin(edge), std::end(edge), out);
        return out;
    }

    // What it is.
    int32_t ObjectKind() override { return mScript.kind; }
    bool IsKind8Or9() override { return mScript.kind == 8 || mScript.kind == 9; }
    bool IsKind8Or9B() override { return IsKind8Or9(); }
    bool IsKind5Object() override { return mScript.kind == 5; }
    uint16_t GetAttribute(uint32_t index) override
    {
        if (index == kFacingAttribute) return uint16_t(mState.facingNotch / 2);
        if (index == kRoutingFlagsAttribute && mHasRoutingFlags) return mRoutingFlags;
        const auto found = mScript.attributes.find(index);
        if (found == mScript.attributes.end()) Missing("attribute", index);
        return found->second;
    }
    void SetAttribute(uint32_t index, uint32_t value) override
    {
        if (index != kRoutingFlagsAttribute) Missing("a place to set attribute", index);
        mRoutingFlags = uint16_t(value);
        mHasRoutingFlags = true;
    }
    ifaces::AttributeTable *GetAttributeTable() override { return &mMargins; }
    uint32_t GetStateFlags() override { return mScript.stateFlags; }
    uint16_t GetOwnerId() override { return mScript.ownerId; }
    // UNKNOWN: slot 107 (0x531160) is true for an object that keeps its primitives (slot 104 false) and either is of
    // kind 8 with placement flags 0x50 or has a nonzero definition field 0x4e. The placing rules then search the tiles
    // of its footprint. Slot 144 (0x541680) is true when attribute 8 has bit 1 or 2.
    bool UnidentifiedSlot107() override { return mScript.searchesFootprintTiles; }
    bool UnidentifiedSlot144() override { return (GetAttribute(kRoutingFlagsAttribute) & 6) != 0; }
    bool HasSiteFlag12() override { return (GetAttribute(kSiteFlagsAttribute) & 0x1000) != 0; }
    bool LacksSiteFlag12() override { return !HasSiteFlag12(); }
    bool IsKind8WithPlacementFlags50() override { return mScript.kind == 8 && mScript.hasPlacementFlags50; }
    bool SharesGroupWith(ifaces::cTSObject *) override { return mScript.sharesGroups; }
    uint8_t NotifyObjectEvent(uint32_t event, uint32_t, void *, uint32_t, uint32_t) override
    {
        constexpr uint32_t kMayOverlapEvent = 5;
        if (event != kMayOverlapEvent) Missing("event", event);
        return mScript.mayOverlapAnswer;
    }

    // Its routing slots, and who uses it.
    uint8_t IsAvailable() override { return mScript.isAvailable; }
    uint8_t IsBusy(uint32_t) override { return mScript.isBusy; }
    uint8_t HasStateFlags14() override { return mScript.isPassable; }
    bool HasSlotFlag1A() override { return mScript.isSeat; }
    bool IsSlotBlocked1B() override { return mScript.isSeatBlocked; }
    bool IsMultiSlotSeat() override { return mScript.isMultiSlotSeat; }
    bool IsRoutingContainer() override { return mScript.isRoutingContainer; }
    uint8_t HasLinkedObject() override { return mScript.linkedObject != nullptr; }
    ifaces::cTSObject *GetLinkedObject() override { return mScript.linkedObject; }
    int16_t GetContainerId() override { return mScript.containerId; }
    int16_t GetContainerSlot() override { return mScript.containerSlot; }
    ifaces::cTSObject *GetSlotObject(int32_t index) override
    {
        if (index != 0) Missing("slot", uint32_t(index));
        return mScript.heldObject;
    }
    void *GetSlot(int32_t index) override
    {
        if (index < 0 || size_t(index) >= mScript.occupants.size()) return nullptr;
        while (mSlots.size() <= size_t(index)) {
            mSlots.push_back(std::make_unique<ObjectSlot>(mScript.occupants[mSlots.size()]));
            mSlots.back()->AddRef(); // this object's own, so the routing's references never reach zero
        }
        return mSlots[size_t(index)].get();
    }
    uint32_t GetRoutingSlotCount() override { return uint32_t(mScript.routingSlots.size()); }
    void *GetRoutingSlot(uint32_t index) override
    {
        if (index >= mScript.routingSlots.size()) Missing("routing slot", index);
        return static_cast<cIGZUnknown *>(mScript.routingSlots[index]);
    }
    int16_t FindRoutingSlotIndex(void *slot) override // counted from 1; 0 for a slot of another object
    {
        for (size_t i = 0; i < mScript.routingSlots.size(); ++i)
            if (static_cast<cIGZUnknown *>(mScript.routingSlots[i]) == slot) return int16_t(i + 1);
        return 0;
    }
    uint32_t GetRoutingSlotSubCount(void *slotData, uint8_t forExit) override
    {
        const SlotScript &slot = SlotWith(slotData);
        return forExit ? slot.exitPlaces : slot.standingPlaces;
    }
    float *GetSlotWorldOffset(float *out, void *slotData, int32_t place, float radius) override
    {
        constexpr float kPlaceSpacing = 0.25f; // between a slot's places
        const SlotScript &slot = SlotWith(slotData);
        out[0] = slot.offset[0] + float(place) * kPlaceSpacing + radius;
        out[1] = slot.offset[1];
        return out;
    }
    int32_t GetSlotFacing(void *slotData, uint32_t place) override
    {
        return SlotWith(slotData).placeFacing + int32_t(place);
    }

private:
    [[noreturn]] void Missing(const char *what, uint32_t index) const
    {
        char text[96];
        std::snprintf(text, sizeof text, "%s 0x%x of object %u", what, unsigned(index), unsigned(mState.objectId));
        Unasked("sim object", text);
    }
    // The routing also asks where a slot of another object would be, so the slot need not be one of this object's.
    static const SlotScript &SlotWith(void *slotData) { return static_cast<const SlotData *>(slotData)->Script(); }

    const ObjectScript &mScript;
    ifaces::ObjectModule *mModule = nullptr; // of the simulation it is in
    std::vector<std::unique_ptr<ObjectSlot>> mSlots;
    MarginTable mMargins;
    int32_t mFixedPosition[2] = {};
    uint16_t mRoutingFlags = 0;
    bool mHasRoutingFlags = false; // the routing has set them
};

class PlannedPerson : public WalkerPerson {
public:
    PlannedPerson(const WalkerState &state, const ObjectScript &script, ifaces::cTSObject &object)
        : WalkerPerson(state, object), mScript(script)
    {
    }
    uint16_t GetPersonData(uint32_t index, uint32_t) override
    {
        const auto found = mScript.personData.find(index);
        if (found == mScript.personData.end()) Unasked("person", "GetPersonData of a datum without a value");
        return found->second;
    }
    bool IsPetCode19To50() override { return mScript.petCode >= 19 && mScript.petCode <= 50; }
    bool IsPetCodeAbove50() override { return mScript.petCode > 50; }

private:
    const ObjectScript &mScript;
};

// One object of the simulation, or one sim: its state, its script and the faces that answer from them.
class Planned : public cIGZUnknown {
public:
    Planned(uint16_t objectId, const ObjectScript &objectScript)
        : script(objectScript), mObject(mState, script, *this), mPerson(mState, script, mObject)
    {
        constexpr float kPersonRadius = 0.25f; // how far from a place's point a sim stands
        mState.objectId = objectId;
        if (script.kind == kPersonKind) mState.body.portalPointOffset = kPersonRadius;
    }
    Planned(const Planned &) = delete; // its faces refer to its own state
    Planned &operator=(const Planned &) = delete;

    void Place(float x, float y, int32_t level, int32_t facingOctant)
    {
        mState.position[0] = x;
        mState.position[1] = y;
        mState.level = level;
        mState.facingNotch = facingOctant * 2;
    }
    void Join(ifaces::ObjectModule &module) { mObject.Join(module); }
    uint16_t Id() const { return mState.objectId; }
    ifaces::cTSObject *Object() { return &mObject; }
    cIGZUnknown *Face() { return As<cIGZUnknown>(&mObject); } // the object face, as a route keeps it
    cIGZUnknown *Person() { return As<cIGZUnknown>(&mPerson); }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        constexpr uint32_t kObjectTrackerIid = 0x5a6216f6;
        *out = nullptr;
        if (iid == kObjectIid)
            *out = &mObject;
        else if (iid == kPersonIid && script.kind == kPersonKind)
            *out = &mPerson;
        else if (iid == kObjectTrackerIid)
            *out = script.tracker;
        else if (iid != kPersonIid)
            Unasked("sim object", "QueryInterface of another interface");
        return *out != nullptr;
    }
    uint32_t AddRef() override { return 1; } // the question keeps its objects: nothing is counted
    uint32_t Release() override { return 1; }

    ObjectScript script;

private:
    WalkerState mState;
    PlannedObject mObject;
    PlannedPerson mPerson;
};

// The simulation's objects: lot_route's one walker, and the things a question plans with.
class PlannedObjects : public RoutedObjects {
public:
    void Add(Planned *planned)
    {
        planned->Join(mModule);
        mPlanned.push_back(planned);
    }
    void Clear() { mPlanned.clear(); }
    void SetOpenSides(uint32_t sides) { mOpenSides = sides; }
    std::vector<cIGZUnknown *> &SharedSlots() { return mModule.slots; } // the slots no object of the lot owns

    void *FindObject(int32_t id) override
    {
        for (Planned *planned : mPlanned)
            if (planned->Id() == id) return planned->Object();
        return RoutedObjects::FindObject(id);
    }
    // The sides of an object's tile a sim can come from. The game works them out from what stands around the tile.
    uint32_t GetTileDirectionMask(uint8_t *, int32_t) override { return mOpenSides; }
    void *GetRoutingSlots() override { return mModule.GetRoutingSlots(); }

private:
    std::vector<Planned *> mPlanned;
    SharedSlotsModule mModule;
    uint32_t mOpenSides = 0xff; // a bit per octant
};

// --- The simulation's random numbers ---------------------------------------------------------------------------------

#define LOT_UNASKED(type, call)                                                                                        \
    type call override { return Unasked("simulation system", #call); }
#define LOT_UNASKED_VOID(call)                                                                                         \
    void call override { Unasked("simulation system", #call); }

// The simulation system, of which routing wants only the generator. It starts from one seed on either side.
class SimulationRandom : public cITSSimSystem, public rz::cRZSystemService {
public:
    SimulationRandom() : rz::cRZSystemService(cTSSimSystem::kServiceId, 0) { mRandom.Seed(kSeed); }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cTSSimSystem::kIid) return rz::cRZSystemService::QueryInterface(iid, out);
        *out = static_cast<cITSSimSystem *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return rz::cRZSystemService::AddRef(); }
    uint32_t Release() override { return rz::cRZSystemService::Release(); }

    cRZRandom *GetRandom() override { return &mRandom; }

    LOT_UNASKED(cIGZUnknown *, GetObjectSource())
    LOT_UNASKED(bool, GetTuning(uint32_t, float *))
    LOT_UNASKED(bool, SetTuning(uint32_t, float))
    LOT_UNASKED(cIGZUnknown *, GetController())
    LOT_UNASKED_VOID(SetController(cIGZUnknown *))
    LOT_UNASKED(uint8_t, GetFreeWill())
    LOT_UNASKED_VOID(SetFreeWill(uint8_t))
    LOT_UNASKED(uint8_t, GetFlagA9())
    LOT_UNASKED_VOID(SetFlagA9(uint8_t))
    LOT_UNASKED(uint8_t, GetFlagAA())
    LOT_UNASKED_VOID(SetFlagAA(uint8_t))
    LOT_UNASKED(uint8_t, GetInterrupt())
    LOT_UNASKED_VOID(SetInterrupt(uint8_t))
    LOT_UNASKED(uint8_t, GetFlagAC())
    LOT_UNASKED_VOID(SetFlagAC(uint8_t))
    LOT_UNASKED(bool, IsFlagADActive())
    LOT_UNASKED_VOID(SetFlagAD(uint8_t))
    LOT_UNASKED_VOID(PushB0())
    LOT_UNASKED_VOID(PopB0())
    LOT_UNASKED(uint8_t, GetFlag44())
    LOT_UNASKED_VOID(SetFlag44(uint8_t))
    LOT_UNASKED(cRZString *, GetStringB4())
    LOT_UNASKED(bool, CopyStringB4(cIGZString *))
    LOT_UNASKED(void *, SetStringB4(const cIGZString *))
    LOT_UNASKED(cRZString *, GetStringD4())
    LOT_UNASKED_VOID(SetStringD4Text(const char *))
    LOT_UNASKED(void *, SetStringD4(const cIGZString *))
    LOT_UNASKED(int32_t, GetTableA(uint32_t))
    LOT_UNASKED(int32_t, GetTableB(uint32_t))
    LOT_UNASKED(bool, GetSkillName(uint32_t, cIGZString **))
    LOT_UNASKED(bool, GetString89_5B(cIGZString **))
    LOT_UNASKED(bool, GetString89_5C(cIGZString **))
    LOT_UNASKED(bool, GetStringAD_A(uint32_t, cIGZString **))
    LOT_UNASKED(bool, GetStringAE_A(uint32_t, cIGZString **))
    LOT_UNASKED(bool, GetStringAD_B(uint32_t, cIGZString **))
    LOT_UNASKED(bool, GetStringAE_B(uint32_t, cIGZString **))
    LOT_UNASKED(uint8_t, GetFlag43())
    LOT_UNASKED_VOID(SetFlag43(uint8_t))
    LOT_UNASKED(uint8_t, GetFlag41())
    LOT_UNASKED_VOID(SetFlag41(uint8_t))
    LOT_UNASKED(uint8_t, GetFlag42())
    LOT_UNASKED_VOID(SetFlag42(uint8_t))
    LOT_UNASKED(uint32_t, GetWordF8())
    LOT_UNASKED_VOID(SetWordF8(uint32_t))
    LOT_UNASKED(float, GetFloatFC())
    LOT_UNASKED_VOID(SetFloatFC(float))
    LOT_UNASKED(uint32_t, GetWord100())
    LOT_UNASKED_VOID(SetWord100(uint32_t))
    LOT_UNASKED(uint32_t, GetWord104())
    LOT_UNASKED_VOID(SetWord104(uint32_t))
    LOT_UNASKED(uint8_t, GetFlag45())
    LOT_UNASKED_VOID(SetFlag45(uint8_t))
    LOT_UNASKED(uint32_t, GetBaseIdForKind(uint32_t))
    LOT_UNASKED(uint32_t, GetMaxIdForKind(uint32_t))
    LOT_UNASKED_VOID(LoadBreakpoints(void *))
    LOT_UNASKED_VOID(BehaviorNothing())
    LOT_UNASKED_VOID(GetKindName(uint32_t, cIGZString *))
    LOT_UNASKED(uint32_t, GetKindForId(uint32_t))
    LOT_UNASKED_VOID(PlaceOnLot(cIGZUnknown *))
    LOT_UNASKED(cIGZUnknown *, GetRef120())
    LOT_UNASKED(void *, GetNeighborhoodConstants())
    LOT_UNASKED(void *, GetAutonomyConstants())
    LOT_UNASKED(cIGZUnknown *, GetRef124())
    LOT_UNASKED(cIGZUnknown *, GetSubsystem())
    LOT_UNASKED(uint8_t, GetFlag164())
    LOT_UNASKED_VOID(SetFlag164(uint8_t))
    LOT_UNASKED(bool, Nothing70(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))
    LOT_UNASKED(bool, GetObjectResource(cIGZUnknown *, uint32_t, uint32_t, uint32_t, void **))
    LOT_UNASKED(bool, GetCachedResource(const cGZPersistResourceKey *, uint32_t, void **))
    LOT_UNASKED_VOID(QueueResourcesOfType(uint32_t, uint32_t))
    LOT_UNASKED(uint32_t, AgeGroup(int32_t))
    LOT_UNASKED(void *, GetStaticTable())
    LOT_UNASKED(uint8_t, GetFlagF4())
    LOT_UNASKED_VOID(SetFlagF4(uint8_t))

private:
    static constexpr uint32_t kSeed = 0x2468ace1;
    cRZRandom mRandom;
};
#undef LOT_UNASKED
#undef LOT_UNASKED_VOID

// --- A route's save, in memory ---------------------------------------------------------------------------------------

using SavedBytes = std::vector<uint8_t>;

class MemoryWriter : public cIGZOStream {
public:
    const SavedBytes &Bytes() const { return mBytes; }

    bool QueryInterface(uint32_t, void **) override { return Unasked("save stream", "QueryInterface"); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Flush() override { return Unasked("save stream", "Flush"); }
    uint32_t SetSint8(int8_t value) override { return Put(value); }
    uint32_t SetUint8(uint8_t value) override { return Put(value); }
    uint32_t SetSint16(int16_t value) override { return Put(value); }
    uint32_t SetUint16(uint16_t value) override { return Put(value); }
    uint32_t SetSint32(int32_t value) override { return Put(value); }
    uint32_t SetUint32(uint32_t value) override { return Put(value); }
    uint32_t SetSint64(int64_t) override { return Unasked("save stream", "SetSint64"); }
    uint32_t SetUint64(uint64_t) override { return Unasked("save stream", "SetUint64"); }
    uint32_t SetFloat32(float value) override { return Put(value); }
    uint32_t SetFloat64(double) override { return Unasked("save stream", "SetFloat64"); }
    uint8_t SetRZCharStr(const char *) override { return Unasked("save stream", "SetRZCharStr"); }
    uint32_t SetGZStr(const cIGZString *) override { return Unasked("save stream", "SetGZStr"); }
    uint32_t SetGZSerializable(cIGZSerializable *) override { return Unasked("save stream", "SetGZSerializable"); }
    uint32_t SetVoid(const void *, uint32_t) override { return Unasked("save stream", "SetVoid"); }
    uint32_t GetError() override { return 0; }
    void *SetOwner(cIGZVariant *) override { return Unasked("save stream", "SetOwner"); }
    cIGZVariant *GetOwner() override { return Unasked("save stream", "GetOwner"); }
    bool SetByteOrder(uint32_t) override { return Unasked("save stream", "SetByteOrder"); }
    bool Reset() override { return Unasked("save stream", "Reset"); }

private:
    template <class Value> uint32_t Put(Value value)
    {
        const size_t at = mBytes.size();
        mBytes.resize(at + sizeof value);
        std::memcpy(&mBytes[at], &value, sizeof value);
        return 1;
    }
    SavedBytes mBytes;
};

class MemoryReader : public cIGZIStream {
public:
    explicit MemoryReader(const SavedBytes &bytes) : mBytes(bytes) {}
    size_t Left() const { return mBytes.size() - mAt; }

    bool QueryInterface(uint32_t, void **) override { return Unasked("load stream", "QueryInterface"); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Skip(uint32_t) override { return Unasked("load stream", "Skip"); }
    bool GetSint8(int8_t *value) override { return Take(value); }
    bool GetUint8(uint8_t *value) override { return Take(value); }
    bool GetSint16(int16_t *value) override { return Take(value); }
    bool GetUint16(uint16_t *value) override { return Take(value); }
    bool GetSint32(int32_t *value) override { return Take(value); }
    bool GetUint32(uint32_t *value) override { return Take(value); }
    bool GetSint64(int64_t *) override { return Unasked("load stream", "GetSint64"); }
    bool GetUint64(uint64_t *) override { return Unasked("load stream", "GetUint64"); }
    bool GetFloat32(float *value) override { return Take(value); }
    bool GetFloat64(double *) override { return Unasked("load stream", "GetFloat64"); }
    uint8_t GetRZCharStr(char *, uint32_t) override { return Unasked("load stream", "GetRZCharStr"); }
    uint8_t GetGZStr(cIGZString *) override { return Unasked("load stream", "GetGZStr"); }
    uint32_t GetGZSerializable(cIGZSerializable *) override { return Unasked("load stream", "GetGZSerializable"); }
    uint32_t GetVoid(void *, uint32_t) override { return Unasked("load stream", "GetVoid"); }
    uint32_t GetError() override { return 0; }
    void *SetOwner(cIGZVariant *) override { return Unasked("load stream", "SetOwner"); }
    cIGZVariant *GetOwner() override { return Unasked("load stream", "GetOwner"); }
    bool SetByteOrder(uint32_t) override { return Unasked("load stream", "SetByteOrder"); }
    bool Reset() override { return Unasked("load stream", "Reset"); }

private:
    template <class Value> bool Take(Value *value)
    {
        if (Left() < sizeof *value) return false;
        std::memcpy(value, &mBytes[mAt], sizeof *value);
        mAt += sizeof *value;
        return true;
    }
    const SavedBytes &mBytes;
    size_t mAt = 0;
};

} // namespace lotroute
