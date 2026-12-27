#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <queue>
#include <vector>

#include "game/owned.h"
#include "cas/cTSModelMaterialEntry.h" // the material overrides hold counted entries
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "sg/cObject.h"
#include "simantics/cEdithObject.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/ServiceRefVector.h" // RefPtrVector, ServiceRefVector
#include "ts/cTSObjectFootprint.h"

// The default node position (12 bytes, split in two statics): QueryNodePosition's answer for a slot without a node
// (src/ts/cTSObjectSlots.cpp) and GetSlotWorldOffset's for a named slot without a name (src/ts/cTSObjectGeometry.cpp).
TS2_OWNED_STATIC(uint8_t, 10daf34)[8];
TS2_OWNED_STATIC(uint8_t, 10daf3c)[4];
// Reentrancy depth counter for cTSObject::ShowErrorReport (slot 342, 0x52a670).
TS2_OWNED_STATIC(int32_t, 10dacf8);
inline const uint8_t *DefaultNodePositionLow() { return ts2_rva_10daf34; }  // x, y
inline const uint8_t *DefaultNodePositionHigh() { return ts2_rva_10daf3c; } // z

class cIGZIStream;
class cIGZOStream;
class cIGZString;
class cITSObjectSelector;
class cITSSlot;
class cITSRoutingSlot;
class cITSBehavior;
class cITSDataTables;
class cITSInteraction;
class cITSInventory;
class cITSObjectFileRef;
class cITSModelMaterialEntry;
class cITSVisualEffect;
class cITSStringSet;
class cITSInventoryToken;
class cITSRelationshipTable;
class cITSRouteManager;
class cTSObject;
class DataTableValue;
namespace nGZSceneGraph {
class cITSEffectsExtension;
}
namespace nTSWorld {
struct WorldPoint;
}
namespace ifaces {
class cIGZIStream;
class cIGZOStream;
class cTSBehaviorNode;
class cTSTreeStackElem;
class cIEdithObjectFunctionTable;
class cITSObjectDefinition;
class cITSTreeTable;
class SimServiceC;
class cTSObject;
class cTSSimulator;
class TreeOwner;
}

// One of the visual effects an object has queued (cTSObject::mEffects, slots 281-283). The queue plays one effect at a
// time: the one with the highest priority, which is raised to kPlaying once it has started.
struct TSObjectEffect {
    static constexpr int32_t kPlaying = 100000;

    int32_t mKind;                                   // +0x00: 2 starts the effect one way, anything else the other
    cITSVisualEffect *mEffect;                       // +0x04
    int32_t mPriority;                               // +0x08
    int32_t mEndTime;                                // +0x0c: in simulator ticks; the effect is dropped once past it
    uint32_t mUnused;                                // +0x10: never read; the queue slots store 0 (see there)
    nGZSceneGraph::cITSEffectsExtension *mManager;   // +0x14: removes the effect when it is dropped
};
static_assert(sizeof(TSObjectEffect) == 0x18, "TSObjectEffect layout");
struct TSObjectEffectLess {
    bool operator()(const TSObjectEffect &a, const TSObjectEffect &b) const { return a.mPriority < b.mPriority; }
};
using TSObjectEffectQueue = std::priority_queue<TSObjectEffect, std::vector<TSObjectEffect>, TSObjectEffectLess>;
static_assert(sizeof(TSObjectEffectQueue) == 0x10, "TSObjectEffectQueue layout");

// The named entries (cTSObject+0x2a8) and the pairs of them (+0x2b4) that make an object a routing container (a door
// or stair whose two ends are named entries). RebuildNamedLinks refills both through CollectNamedLinks (slot 347);
// ResolveNamedPairs turns pair names into entry indexes; FindNamedPairRooms takes the rooms the two ends stand in.
struct TSObjectNamedEntry {
    // 0x5aaae0: zeroes id, flags, slot index and containment slot and builds an empty name; offset and facing are set
    // by the caller.
    TSObjectNamedEntry();

    int16_t mObjectId;                               // +0x00: the object the entry is on (the object table's id)
    uint16_t mFlags;                                 // +0x02: bit 0/1: !bit22 / !bit23 (or 3 for non-seat), 0x100 negates, 0x200 ignores radius
    int32_t mSlotIndex;                              // +0x04: routing slot index on mObjectId
    cRZString mName;                                 // +0x08
    float mOffset[3];                                // +0x28: from the object's cell position, turned by its facing
    int32_t mFacing;                                 // +0x34: slot facing notch (flipped by +4 mod 8 when negating radius)
    int16_t mContainmentSlot;                        // +0x38: 1-based matching containment slot index, or 0
    uint8_t mPadAfterContainmentSlot[2];             // +0x3a
};
static_assert(sizeof(TSObjectNamedEntry) == 0x3c, "TSObjectNamedEntry layout");
static_assert(offsetof(TSObjectNamedEntry, mFlags) == 0x02, "TSObjectNamedEntry layout");
static_assert(offsetof(TSObjectNamedEntry, mSlotIndex) == 0x04, "TSObjectNamedEntry layout");
static_assert(offsetof(TSObjectNamedEntry, mName) == 0x08, "TSObjectNamedEntry layout");
static_assert(offsetof(TSObjectNamedEntry, mOffset) == 0x28, "TSObjectNamedEntry layout");
static_assert(offsetof(TSObjectNamedEntry, mFacing) == 0x34, "TSObjectNamedEntry layout");
static_assert(offsetof(TSObjectNamedEntry, mContainmentSlot) == 0x38, "TSObjectNamedEntry layout");

struct TSObjectNamedPair {
    TSObjectNamedPair() : mFirstEntry(-1), mSecondEntry(-1), mIsLinkedObject(0) {}
    TSObjectNamedPair(const TSObjectNamedPair &) = default;

    // As the original's vector code: indexes, both names' text and the flag byte; each name keeps its own
    // vtable word and reference count (only the text is assigned).
    TSObjectNamedPair &operator=(const TSObjectNamedPair &other)
    {
        mFirstEntry = other.mFirstEntry;
        mSecondEntry = other.mSecondEntry;
        mFirst.mString = other.mFirst.mString;
        mSecond.mString = other.mSecond.mString;
        mIsLinkedObject = other.mIsLinkedObject;
        return *this;
    }

    int32_t mFirstEntry;                             // +0x00: index into the named entries; negative until resolved
    int32_t mSecondEntry;                            // +0x04
    cRZString mFirst;                                // +0x08: the first end's entry name
    cRZString mSecond;                               // +0x28
    uint8_t mIsLinkedObject;                         // +0x48: 1 for #IOPL1/#IOPL2 inter-object links, 0 for routing-slot pairs
    uint8_t mPadAfterIsLinkedObject[3];              // +0x49
};
static_assert(sizeof(TSObjectNamedPair) == 0x4c, "TSObjectNamedPair layout");
static_assert(offsetof(TSObjectNamedPair, mIsLinkedObject) == 0x48, "TSObjectNamedPair layout");

// One directed room-to-room portal edge appended by AppendRoomPortalLinks (slot 349, 0x5ae550).
struct TSRoomPortalLink {
    int32_t mFromRoom;             // +0x00: sign-extended from int16_t
    int32_t mToRoom;               // +0x04: sign-extended from int16_t
    int32_t mObjectId;             // +0x08: sign-extended from int16_t (this->GetObjectId())
    uint16_t mOwnerObjectId;       // +0x0c: caller-passed owner/portal id
    uint16_t mFromEntryObjectId;   // +0x0e
    uint16_t mToEntryObjectId;     // +0x10
    uint16_t mFromLevel;           // +0x12: from entry's world level + 1
    uint16_t mToLevel;             // +0x14: to entry's world level + 1
    uint16_t mFromSlotIndex;       // +0x16
    uint16_t mToSlotIndex;         // +0x18
    uint16_t mFromEntryObjectId2;  // +0x1a: duplicate of mFromEntryObjectId
    uint16_t mToEntryObjectId2;    // +0x1c: duplicate of mToEntryObjectId
    uint16_t mPad;                 // +0x1e: trailing struct padding (uninitialized in original)
};
static_assert(sizeof(TSRoomPortalLink) == 0x20, "TSRoomPortalLink layout");
static_assert(offsetof(TSRoomPortalLink, mObjectId) == 0x08, "TSRoomPortalLink layout");
static_assert(offsetof(TSRoomPortalLink, mOwnerObjectId) == 0x0c, "TSRoomPortalLink layout");
static_assert(offsetof(TSRoomPortalLink, mFromLevel) == 0x12, "TSRoomPortalLink layout");
static_assert(offsetof(TSRoomPortalLink, mFromSlotIndex) == 0x16, "TSRoomPortalLink layout");
static_assert(offsetof(TSRoomPortalLink, mToEntryObjectId2) == 0x1c, "TSRoomPortalLink layout");

// One of an object's alarms (cTSObject::mAlarms, slots 301-306): a countdown that runs a tree of the object's when it
// reaches zero, then starts again from the interval or goes away. Saved field by field (WriteAlarms / ReadAlarms).
struct TSObjectAlarm {
    static constexpr uint32_t kRepeats = 1;        // kept, and restarted, after a tick whose tree returned true
    static constexpr uint32_t kRestartOnUpdate = 2; // UpdateAlarm also restarts the countdown from the new interval
    static constexpr int32_t kMaxArgs = 8;

    int32_t mCountdown;       // +0x00: ticks left; the tree runs on the tick that brings it to zero or below
    uint32_t mTreeId;         // +0x04: the tree to run (its low word)
    int32_t mInterval;        // +0x08: the countdown it starts again from
    uint32_t mFlags;          // +0x0c: kRepeats, kRestartOnUpdate
    uint32_t mId;             // +0x10: the simulator's link id when added (a word)
    uint16_t mSubjectId;      // +0x14: the subject object the tree runs for
    int16_t mArgs[kMaxArgs];  // +0x16: the tree's arguments
};
static_assert(sizeof(TSObjectAlarm) == 0x28, "TSObjectAlarm layout");
static_assert(offsetof(TSObjectAlarm, mTreeId) == 0x04, "TSObjectAlarm layout");
static_assert(offsetof(TSObjectAlarm, mInterval) == 0x08, "TSObjectAlarm layout");
static_assert(offsetof(TSObjectAlarm, mFlags) == 0x0c, "TSObjectAlarm layout");
static_assert(offsetof(TSObjectAlarm, mId) == 0x10, "TSObjectAlarm layout");
static_assert(offsetof(TSObjectAlarm, mSubjectId) == 0x14, "TSObjectAlarm layout");
static_assert(offsetof(TSObjectAlarm, mArgs) == 0x16, "TSObjectAlarm layout");

// The material overrides' order: by the subset name's text (std::operator< on the strings, 0x4861d0).
struct MaterialSubsetLess {
    bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
};
// One of an object's word arrays (mObjectArrays elements): allocated and freed through the allocator service
// (0x197100 FreeThroughAllocatorService in cTSObject::Detach 0x53dc20 -> 0x52ba40), never CRT operator delete.
using TSObjectWordArray = std::vector<int16_t, GZServiceAllocator<int16_t>>;
static_assert(sizeof(TSObjectWordArray) == 12, "TSObjectWordArray layout");

// cTSObject::mMaterialOverrides: a subset name to the material entry that overrides it (slots 290-295). Each entry is
// counted: the map's node destructor (0x1d9ab0, from the tree erase 0x471430) releases it.
using MaterialOverrideMap = std::map<cRZString, cRZAutoRefCount<cITSModelMaterialEntry>, MaterialSubsetLess>;
static_assert(sizeof(MaterialOverrideMap) == 8, "MaterialOverrideMap layout");

// Placement / route search request taken by PlanRoute (slot 186, 0x541890; 0x24 bytes).
struct TSObjectRouteRequest {
    uint8_t mHasOrigin;                   // +0x00: nonzero uses (mX, mY, mLevel); 0 uses (0, 0, 1)
    uint8_t mPadAfterHasOrigin[3];        // +0x01
    int32_t mX;                           // +0x04: 16.16 fixed-point X
    int32_t mY;                           // +0x08: 16.16 fixed-point Y
    int32_t mLevel;                       // +0x0c: 1-based level
    int32_t mDirection;                   // +0x10: -1 = spiral search; else alternating line along dir / dir+4
    uint8_t mSameRoom;                    // +0x14: require candidate tile in start tile's room (kind 2)
    uint8_t mAvoidOccupied;               // +0x15: skip tiles containing another object with !UnidentifiedSlot144()
    uint8_t mAvoidWalls;                  // +0x16: skip tiles separated from origin by a kind-5 wall
    uint8_t mRespectByteTiles;            // +0x17: respect byte-flagged tiles (unless toolbar AreTilesUnlocked)
    uint8_t mClearAttr2aBit8;             // +0x18: clear bit 8 (0x100) of attribute 0x2a during search
    uint8_t mUseMargin;                   // +0x19: nonzero passes margin 1.0f to ObjectPlacement::Validate*, else 0.0f
    int16_t mApproachRotation;            // +0x1a: >= 0 selects spiral arm (mod 8) and initial octant nudge
    uint16_t mDestObjectId;               // +0x1c: unused by PlanRoute
    int16_t mDestFacingNotch;             // +0x1e: base facing notch added to candidate relative direction
    uint8_t mAllowedDirectionsMask;       // +0x20: bitmask of allowed FacingPtrToNotch(relDir) bits
    uint8_t mPadAfterAllowedDirectionsMask[3]; // +0x21
};
static_assert(sizeof(TSObjectRouteRequest) == 0x24, "TSObjectRouteRequest layout");

// cITSObject (interface id 0x9b25d761, primary vtable 0xdd2f0c, 359 slots): the SimAntics game object interface.
// Derives from cIGZSerializable (slots 0..5: QueryInterface, AddRef, Release, Write, Read, GetGZCLSID) and declares
// slots 6..358 in exact vtable order.
class cITSObject : public cIGZSerializable {
public:
    virtual cITSTreeSim *GetTreeSim() = 0; // slot 6 (0x1c04e0)
    virtual cIEdithObject *GetEdithObject() = 0; // slot 7 (0x52df40)
    virtual bool AddComponent(uint32_t id, cIEdithObjectAggregate *object) = 0; // slot 8 (0x52ddc0->0x578d50)
    virtual bool QueryComponent(uint32_t id, uint32_t iid, void **out) = 0; // slot 9 (0x52ddd0->0x578e50)
    virtual bool RemoveComponent(cIEdithObjectAggregate *object) = 0; // slot 10 (0x52de20->0x579290)
    virtual bool RemoveComponentById(uint32_t id) = 0; // slot 11 (0x52de10->0x579250)
    virtual uint8_t QueryModelInterface(uint32_t classId, uint32_t iid, void **out) = 0; // slot 12 (0x52de00)
    virtual uint16_t GetAttribute(uint32_t index) = 0; // slot 13 (0x52f900)
    virtual void SetAttribute(uint32_t index, uint32_t value) = 0; // slot 14 (0x53d6f0)
    virtual int16_t GetOwnerWord(uint32_t index) = 0; // slot 15 (0x52f0b0)
    virtual void SetOwnerWord(uint32_t index, uint32_t value) = 0; // slot 16 (0x53d6b0)
    virtual int16_t GetOwner2Word(uint32_t index) = 0; // slot 17 (0x530a20)
    virtual void SetOwner2Word(uint32_t index, uint32_t value) = 0; // slot 18 (0x53db10)
    virtual int16_t GetArgument(uint32_t index) = 0; // slot 19 (0x530c10)
    virtual void SetArgument(uint32_t index, uint32_t value) = 0; // slot 20 (0x53dbe0)
    virtual int16_t GetOwnerWordCount() = 0; // slot 21 (0x530480)
    virtual void SetOwnerWordCount(uint32_t count) = 0; // slot 22 (0x53d810)
    virtual int16_t GetOwner2WordCount() = 0; // slot 23 (0x4d9eb0)
    virtual void SetOwner2WordCount(uint32_t count) = 0; // slot 24 (0x53d820)
    virtual uint8_t TestFlags(uint32_t mask) = 0; // slot 25 (0x530440)
    virtual void SetFlags(uint32_t mask, uint8_t on) = 0; // slot 26 (0x53d7d0)
    virtual void SetStateFlags(uint32_t flags) = 0; // slot 27 (0x53d800)
    virtual uint32_t GetStateFlags() = 0; // slot 28 (0x530450)
    virtual uint8_t TestSecondaryFlags(uint32_t mask) = 0; // slot 29 (0x530780)
    virtual void SetSecondaryFlags(uint32_t mask, uint8_t on) = 0; // slot 30 (0x53d990)
    virtual uint32_t SetLowStateFlags(uint32_t flags) = 0; // slot 31 (0x53d780)
    virtual uint32_t GetLowStateFlags() = 0; // slot 32 (0x52fbd0)
    virtual int32_t *GetFixedPosition() = 0; // slot 33 (0x542b60)
    virtual void CopyFixedPosition(int32_t *out) = 0; // slot 34 (0x542b70)
    virtual int32_t *GetFixedPositionCopy(int32_t *out) = 0; // slot 35 (0x542630)
    virtual int16_t GetCategory() = 0; // slot 36 (0x542b50)
    virtual uint32_t SetLevel(uint32_t level) = 0; // slot 37 (0x5456b0)
    virtual void SetOwner(uint32_t ownerId, uint32_t ownerData, uint8_t propagate) = 0; // slot 38 (0x545b00)
    virtual void SetCastsShadow(uint8_t casts) = 0; // slot 39 (0x5455e0)
    virtual float *GetPlacedPosition(float *out) = 0; // slot 40 (0x542dd0)
    virtual float *GetWorldPosition(float *out) = 0; // slot 41 (0x542cb0)
    virtual float *GetDefinitionKey(float *out) = 0; // slot 42 (0x546a80)
    virtual int32_t GetFacingNotch() = 0; // slot 43 (0x546ad0)
    virtual float GetStandingHeight() = 0; // slot 44 (0x541840)
    virtual float GetHeightOffset() = 0; // slot 45 (0x541850)
    virtual float GetPortalPointOffset() = 0; // slot 46 (0x545ce0)
    virtual uint16_t GetObjectId() = 0; // slot 47 (0x52fbe0)
    virtual void SetObjectId(uint32_t id) = 0; // slot 48 (0x53d7b0)
    virtual void SetLightingOverride(uint8_t enabled, uint32_t value) = 0; // slot 49 (0x53d750)
    virtual uint8_t GetLightingOverride(uint32_t *out) = 0; // slot 50 (0x52f990)
    virtual int32_t GetDefinitionField12() = 0; // slot 51 (0x5307a0)
    virtual int32_t GetTableEntry1OrField12() = 0; // slot 52 (0x52f9d0)
    virtual int32_t GetTableEntry2OrField12() = 0; // slot 53 (0x52faa0)
    virtual uint16_t SnapshotDataWord7() = 0; // slot 54 (0x52f8c0)
    virtual uint16_t SnapshotDataWord56() = 0; // slot 55 (0x52f8b0)
    virtual void NotifyStateChanged() = 0; // slot 56 (0x534080)
    virtual uint32_t GetUnidentified284() = 0; // slot 57 (0x534030)
    virtual void SetUnidentified284(uint32_t value) = 0; // slot 58 (0x53d930)
    virtual cIGZUnknown *GetUnidentified23C() = 0; // slot 59 (0x530730)
    virtual void SetUnidentified23C(cIGZUnknown *object) = 0; // slot 60 (0x53d940)
    virtual cITSObjectSelector *GetObjectInfo() = 0; // slot 61 (0x530a10)
    virtual void SetObjectInfo(cITSObjectSelector *selector) = 0; // slot 62 (0x53dad0)
    virtual ObjectRegistry *GetObjectModule() = 0; // slot 63 (0x530460)
    virtual ifaces::cITSObjectDefinition *GetAttributeTable() = 0; // slot 64 (0x52f970)
    virtual void *GetFootprintRects(const float *position, const uint32_t *facingNotch) = 0; // slot 65 (0x5426a0)
    virtual uint32_t GetSlotCount() = 0; // slot 66 (0x533fc0)
    virtual uint32_t GetContainerSlotCount() = 0; // slot 67 (0x533fd0)
    virtual void *GetSlot(int32_t index) = 0; // slot 68 (0x530740)
    virtual ifaces::cTSObject *GetSlotObject(int32_t index) = 0; // slot 69 (0x52f7d0)
    virtual float GetSlotStackHeight(int32_t slot) = 0; // slot 70 (0x542c20)
    virtual ifaces::cTSObject *GetLinkedObject() = 0; // slot 71 (0x52f840)
    virtual uint8_t HasLinkedObject() = 0; // slot 72 (0x533b20)
    virtual int16_t GetContainerId() = 0; // slot 73 (0x52f8a0)
    virtual int16_t GetContainerSlot() = 0; // slot 74 (0x52f830)
    virtual float *GetSlotOffset(float *out, uint32_t index) = 0; // slot 75 (0x546130)
    virtual float *GetRoutingSlotOffset(float *out, uint32_t index, float radius) = 0; // slot 76 (0x5461b0)
    virtual float *GetTargetSlotOffset(float *out, uint32_t index) = 0; // slot 77 (0x546280)
    virtual float *GetSlotPosition(float *out, uint32_t index) = 0; // slot 78 (0x5434d0)
    virtual float *GetBonePosition(float *out, uint32_t index, float radius) = 0; // slot 79 (0x545280)
    virtual float *GetModelSlotPosition(float *out, uint32_t index) = 0; // slot 80 (0x546060)
    virtual uint32_t GetRoutingSlotSubCount(cITSSlot *slot, uint8_t throwOnFail) = 0; // slot 81 (0x5432f0)
    virtual uint8_t GetSlotName(cITSSlot *slot, uint32_t index, cIGZString *name, uint8_t throwOnFail) = 0; // slot 82 (0x543090)
    virtual float *GetSlotWorldOffset(float *out, cITSSlot *slot, int32_t index, float radius) = 0; // slot 83 (0x545cf0)
    virtual int32_t GetSlotFacing(cITSSlot *slot, uint32_t index) = 0; // slot 84 (0x545ba0)
    virtual float *GetLeadTileOffset(float *out) = 0; // slot 85 (0x1478d0)
    virtual float *GetGroundPosition(float *out) = 0; // slot 86 (0x546300)
    virtual ifaces::cITSTreeTable *GetInteractionTable(bool notify) = 0; // slot 87 (0x530c70)
    virtual bool LoadInteractionTable(uint8_t instance, uint8_t groupSource, uint32_t messageData) = 0; // slot 88 (0x534b60)
    virtual cITSBehavior *GetTreeOwner() = 0; // slot 89 (0x52f0e0)
    virtual cITSObjectFileRef *GetSourceFileRef() = 0; // slot 90 (0x530a00)
    virtual ifaces::cIEdithObjectFunctionTable *GetFunctionTable() = 0; // slot 91 (0x52f9c0)
    virtual const char *GetName() = 0; // slot 92 (0x530470)
    virtual uint32_t GetEntryTreeId(uint32_t entry) = 0; // slot 93 (0x530c60)
    virtual uint32_t GetEntryFalseTreeId(uint32_t entry) = 0; // slot 94 (0x52f7c0)
    virtual const cITSObject *GetObjectKeyConst() const = 0; // slot 95 (0x1413e0)
    virtual cITSObject *GetObjectKey() = 0; // slot 96 (0x1413e0)
    virtual int32_t GetMasterDefinitionField3D() = 0; // slot 97 (0x542b10)
    virtual int32_t ObjectKind() = 0; // slot 98 (0x530c90)
    virtual bool IsKind8Or9() = 0; // slot 99 (0x533cc0)
    virtual bool HasFlag0OrAttribute28Bit12() = 0; // slot 100 (0x533c50)
    virtual uint8_t *GetTileBytes(uint8_t *out) = 0; // slot 101 (0x542660)
    virtual void SaveAnimationTempState() = 0; // slot 102 (0x53d660)
    virtual void RestoreAnimationTempState() = 0; // slot 103 (0x53d220)
    virtual uint8_t ForwardsPrimitives() = 0; // slot 104 (0x533c30)
    virtual uint32_t UnidentifiedSlot105() = 0; // slot 105 (0x6c6b0)
    virtual uint8_t GetCastsShadow() = 0; // slot 106 (0x531240)
    virtual bool UnidentifiedSlot107() = 0; // slot 107 (0x531160)
    virtual const cITSRelationshipTable *GetRelationshipTable() const = 0; // slot 108 (0x1d3da0)
    virtual cITSRelationshipTable *GetUseCounters() = 0; // slot 109 (0x1d3da0)
    virtual int32_t GetScaledAttribute29Or69() = 0; // slot 110 (0x52f8d0)
    virtual int32_t GetAttribute29Or69() = 0; // slot 111 (0x5309a0)
    virtual bool GetClaimLabel(cRZString *label) = 0; // slot 112 (0x530a50)
    virtual uint16_t GetRugMaterialKind() = 0; // slot 113 (0x530bc0)
    virtual bool HasAutonomousInteractions() = 0; // slot 114 (0x52e050)
    virtual int32_t GetDefinitionField45() = 0; // slot 115 (0x52f0f0)
    virtual bool IsKind5Object() = 0; // slot 116 (0x533ca0)
    virtual bool ShouldDeleteOnLotReset() = 0; // slot 117 (0x533b30)
    virtual bool HasDefinitionFields27Or28Or45() = 0; // slot 118 (0x533be0)
    virtual uint32_t HasStateFlags14() = 0; // slot 119 (0x541690)
    virtual bool IsKind9OrAttributeFlag400() = 0; // slot 120 (0x531270)
    virtual uint32_t HasActiveAnimationState() = 0; // slot 121 (0x533c20)
    virtual bool IsKind2Object() = 0; // slot 122 (0x533c80)
    virtual bool HasSlotFlag1A() = 0; // slot 123 (0x533ae0)
    virtual uint32_t IsSlotBlocked1B() = 0; // slot 124 (0x533bd0)
    virtual uint32_t IsMultiSlotSeat() = 0; // slot 125 (0x531250)
    virtual bool HasPostTransform() = 0; // slot 126 (0x52ec00)
    virtual uint32_t HasPlacementQuadFlags() = 0; // slot 127 (0x53dc00)
    virtual float GetDistanceScale(ifaces::cTSObject *other, float levelHeight) = 0; // slot 128 (0x5415a0)
    virtual bool IsAttribute8Bit5Set() = 0; // slot 129 (0x533c70)
    virtual bool HasAttribute3C() = 0; // slot 130 (0x53de10)
    virtual uint16_t GetOwnerId() = 0; // slot 131 (0x542c10)
    virtual uint32_t GetOwnerData() = 0; // slot 132 (0x542690)
    virtual bool HasAttributeF() = 0; // slot 133 (0x533ac0)
    virtual bool HasPositiveAttribute27() = 0; // slot 134 (0x533bb0)
    virtual bool IsAttribute8Bit9Set() = 0; // slot 135 (0x533ad0)
    virtual bool IsAttribute28Bit5Set() = 0; // slot 136 (0x52e040)
    virtual bool IsAttribute8Bit11Set() = 0; // slot 137 (0x533bc0)
    virtual bool NotifiesWorldOnUnplace() = 0; // slot 138 (0x5312a0)
    virtual bool IsAttribute8Bit12Set() = 0; // slot 139 (0x53cca0)
    virtual bool IsAttribute8Bit13Set() = 0; // slot 140 (0x52ddb0)
    virtual bool IsAttribute28Bit11Set() = 0; // slot 141 (0x52f0a0)
    virtual bool IsAttribute28Bit10Set() = 0; // slot 142 (0x52de70)
    virtual bool IsAttribute28Bit9Set() = 0; // slot 143 (0x53d330)
    virtual bool UnidentifiedSlot144() = 0; // slot 144 (0x541680)
    virtual bool HasSiteFlag12() = 0; // slot 145 (0x542610)
    virtual bool LacksSiteFlag12() = 0; // slot 146 (0x542620)
    virtual bool IsAttribute28Bit6Set() = 0; // slot 147 (0x534b50)
    virtual bool IsAttribute28Bit8Set() = 0; // slot 148 (0x52e0e0)
    virtual bool IsAttribute62Bit2Set() = 0; // slot 149 (0x53dc10)
    virtual bool IsAttribute62Bit4Set() = 0; // slot 150 (0x533d50)
    virtual bool IsAttribute62Bit5Set() = 0; // slot 151 (0x533d60)
    virtual uint16_t GetFlagsWord() = 0; // slot 152 (0x52f9b0)
    virtual uint16_t GetPlacementFlags() = 0; // slot 153 (0x542ca0)
    virtual uint16_t GetAttribute67() = 0; // slot 154 (0x542b40)
    virtual bool IsSnowExemptFlag() = 0; // slot 155 (0x533cb0)
    virtual bool HasPlacementFlag12() = 0; // slot 156 (0x546a70)
    virtual uint8_t MatchesPlacementSegmentA(const uint32_t *segment) = 0; // slot 157 (0x544f60)
    virtual uint8_t MatchesPlacementSegmentB(const uint32_t *segment) = 0; // slot 158 (0x544060)
    virtual int32_t CountPlacementCorners() = 0; // slot 159 (0x543490)
    virtual int32_t CountPlacementSegmentsB() = 0; // slot 160 (0x543440)
    virtual int32_t GetFootprintTileCount() = 0; // slot 161 (0x5433f0)
    virtual int32_t CountAttribute67LowBits() = 0; // slot 162 (0x5432c0)
    virtual float *GetPlacementSegmentA(float *out, int32_t index) = 0; // slot 163 (0x5469b0)
    virtual float *GetPlacementCornerRect(float *out, int32_t index) = 0; // slot 164 (0x544960)
    virtual float *GetPlacementSegmentB(float *out, int32_t index) = 0; // slot 165 (0x5468d0)
    virtual float *GetAttribute67SegmentA(float *out, int32_t index) = 0; // slot 166 (0x542ed0)
    virtual float *GetAttribute67CornerRect(float *out, int32_t index) = 0; // slot 167 (0x5443c0)
    virtual float *GetPlacementCornerRectB(float *out, int32_t index) = 0; // slot 168 (0x5448c0)
    virtual float *GetFootprintTileRect(float *out, int32_t index) = 0; // slot 169 (0x544450)
    virtual void SetFacing(int32_t *facing, uint32_t flag) = 0; // slot 170 (0x543600)
    virtual void SetPosition(nTSWorld::WorldPoint *position, float height, uint32_t flags) = 0; // slot 171 (0x5457f0)
    virtual void SetHeightOffset(float height) = 0; // slot 172 (0x5454d0)
    virtual void SetVerticalExtent(float bottom, float top) = 0; // slot 173 (0x5457d0)
    virtual void PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t flag) = 0; // slot 174 (0x5438e0)
    virtual void RemoveFromContainerSlot(bool unplace, bool partOnly) = 0; // slot 175 (0x544a00)
    virtual bool SharesGroupWith(cITSObject *other) = 0; // slot 176 (0x24b2c0)
    virtual void SetFacingAndNotify(uint32_t facing) = 0; // slot 177 (0x546810)
    virtual void NoteWorldPosition(uint32_t position, float value) = 0; // slot 178 (0x546890)
    virtual void PlaceInContainerSlot(ifaces::cTSObject *container, int32_t slot) = 0; // slot 179 (0x546840)
    virtual void NotifyEvent12() = 0; // slot 180 (0x5435d0)
    virtual void NotifyEvent50() = 0; // slot 181 (0x5435a0)
    virtual uint8_t GetSpatialFootprint(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6) = 0; // slot 182 (0x540560)
    virtual uint32_t GetTileFootprintRects(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5) = 0; // slot 183 (0x5406f0)
    virtual float GetModelLuminance(uint32_t key) = 0; // slot 184 (0x540720)
    virtual float GetModelSampleLuminance(int16_t index) = 0; // slot 185 (0x5400e0)
    virtual bool PlanRoute(const TSObjectRouteRequest *request, nTSWorld::WorldPoint *outPosition, int32_t *outFacing) = 0; // slot 186 (0x541890)
    virtual void GetCellPosition(int32_t *cellXY, int32_t *level, ifaces::cTSObject **container, int16_t *containerSlot, uint8_t *available) = 0; // slot 187 (0x542b90)
    virtual uint8_t IsAvailable() = 0; // slot 188 (0x542fc0)
    virtual bool UnidentifiedSlot189() = 0; // slot 189 (0x5432b0)
    virtual uint8_t IsBusy(bool includeQueued) = 0; // slot 190 (0x52df00)
    virtual bool IsKind8Or9B() = 0; // slot 191 (0x541860)
    virtual bool HasTree6() = 0; // slot 192 (0x544f40)
    virtual void SetAvailablePlacement(bool force) = 0; // slot 193 (0x5466a0)
    virtual bool LookupSnapMessageByCode(uint32_t code, cRZAutoRefCount<cIGZString> *out) = 0; // slot 194 (0x543e20)
    virtual uint8_t CollectSelectedTargets(void **target) = 0; // slot 195 (0x543ae0)
    virtual bool IsIdle() = 0; // slot 196 (0x52de30)
    virtual void SetFixedPosition(int32_t *fixed, uint32_t level, uint32_t flag) = 0; // slot 197 (0x5456d0)
    virtual void InitializeObject(uint32_t argument) = 0; // slot 198 (0x5342d0)
    virtual void LoadOrQueueModel() = 0; // slot 199 (0x534510)
    virtual void Detach() = 0; // slot 200 (0x53dc20)
    virtual void ResetObjectData(uint32_t a, uint32_t b, uint32_t c, uint32_t d) = 0; // slot 201 (0x53ccb0)
    virtual void AdvancePhase(int32_t phase, const void *eventArgs) = 0; // slot 202 (0x53aa80)
    virtual void UnidentifiedSlot203() = 0; // slot 203 (0x53af30)
    virtual void TryStartQueuedAction(ifaces::cTSObject *removedObject, uint32_t resetFlag) = 0; // slot 204 (0x52e0f0)
    virtual void RestartMainTree() = 0; // slot 205 (0x53d1a0)
    virtual void NotifyEvent49AndRemoveCompanion() = 0; // slot 206 (0x5343a0)
    virtual void NotifyEvent9AndRoutingOwner() = 0; // slot 207 (0x5344d0)
    virtual void NotifyTransformChanged() = 0; // slot 208 (0x534b30)
    virtual void ApplyOwnerIdChange() = 0; // slot 209 (0x534540)
    virtual void ApplyOwnerDataChange() = 0; // slot 210 (0x534180)
    virtual uint32_t NotifyObjectEventA() = 0; // slot 211 (0x5343d0)
    virtual uint32_t NotifyObjectEventB() = 0; // slot 212 (0x534160)
    virtual void SetUnidentified2E8(uint32_t a) = 0; // slot 213 (0x53d6e0)
    virtual uint32_t GetUnidentified2E8() = 0; // slot 214 (0x52df50)
    virtual void BeginPlacementChange() = 0; // slot 215 (0x541530)
    virtual void EndPlacementChange() = 0; // slot 216 (0x5425a0)
    virtual void UnplaceFootprintIfPlaced() = 0; // slot 217 (0x534040)
    virtual void ApplyPlacementChange() = 0; // slot 218 (0x534260)
    virtual uint32_t HasPendingRouteWait() = 0; // slot 219 (0x542fa0)
    virtual uint8_t NeedsRouteUpdate() = 0; // slot 220 (0x542fb0)
    virtual void MarkPlacementDirty() = 0; // slot 221 (0x543050)
    virtual void SetBaseFootprintBuilt(uint32_t built) = 0; // slot 222 (0x5456c0)
    virtual void UpdateRoutingObstacles() = 0; // slot 223 (0x546620)
    virtual void SetGraphicState(uint32_t state) = 0; // slot 224 (0x5455d0)
    virtual bool IsRoutingContainer() = 0; // slot 225 (0x5aacf0)
    virtual bool IsClosestTileForRoutingSlot(int32_t /*slotIndex*/) = 0; // slot 226 (0x148260)
    virtual int32_t GetKindRank() = 0; // slot 227 (0x5aebd0)
    virtual int32_t GetPortalIndex(uint32_t objectId, uint32_t portal) = 0; // slot 228 (0x5ae8d0)
    virtual bool RefreshRoutingOwnerPair(uint16_t *first, uint16_t *second) = 0; // slot 229 (0x5aea00)
    virtual bool FindNamedPairForRooms(uint16_t roomA, uint16_t roomB, uint16_t *outObjA, uint16_t *outSlotA, uint16_t *outObjB, uint16_t *outSlotB) = 0; // slot 230 (0x5adfd0)
    virtual int16_t FindRoutingSlotIndex(cITSRoutingSlot *routingSlot) = 0; // slot 231 (0x5adca0)
    virtual uint32_t UnidentifiedSlot232(uint32_t arg) = 0; // slot 232 (0x5ae520)
    virtual void FinishReset() = 0; // slot 233 (0x53e990)
    virtual void SetWalkPending(uint8_t pending) = 0; // slot 234 (0x53da20)
    virtual uint8_t IsWalkPending() = 0; // slot 235 (0x533c90)
    virtual uint8_t RunObjectToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart) = 0; // slot 236 (0x53de20)
    virtual uint8_t CancelAction(uint32_t flag) = 0; // slot 237 (0x530f50)
    virtual uint8_t NotifyObjectEvent(uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag, bool keepTemps) = 0; // slot 238 (0x53d340)
    virtual void ReportAnimError(const char *message, bool flag) = 0; // slot 239 (0x53d560)
    virtual uint8_t RunTree(ifaces::TreeOwner *owner, uint32_t subjectId, uint32_t treeId, uint16_t *args, uint32_t result, uint32_t flag, uint8_t keepTemps) = 0; // slot 240 (0x53d3a0)
    virtual uint8_t RunTreeByName(ifaces::TreeOwner *owner, uint32_t subjectId, const char *treeName, uint16_t *args, uint32_t result, uint32_t flag, uint8_t keepTemps) = 0; // slot 241 (0x53d460)
    virtual bool HasFalseTree(uint32_t index) = 0; // slot 242 (0x533b00)
    virtual uint8_t NotifyObjectFalseEvent(uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag, bool keepTemps) = 0; // slot 243 (0x53d270)
    virtual void SendObjectEvent(uint32_t event, bool runOwnTree, bool propagate, uint32_t argument) = 0; // slot 244 (0x52df60)
    virtual uint32_t HandleError(uint32_t code) = 0; // slot 245 (0x52f060)
    virtual int32_t RunNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) = 0; // slot 246 (0x53e560)
    virtual bool QueueTreeCallWithOwner(cTSObject *stackObject, uint16_t *args, ifaces::TreeOwner *treeOwner, uint32_t treeId, uint32_t arg4, uint32_t flags) = 0; // slot 247 (0x530da0)
    virtual bool QueueTreeCall(cTSObject *stackObject, uint16_t *args, uint32_t treeId, uint32_t arg4, uint32_t flags) = 0; // slot 248 (0x530cb0)
    virtual uint32_t ResumeFrame(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) = 0; // slot 249 (0x530e80)
    virtual uint32_t GetRoutingSlotCount() = 0; // slot 250 (0x533fe0)
    virtual void *GetRoutingSlot(int32_t index) = 0; // slot 251 (0x5309d0)
    virtual void AddRoutingSlot(int32_t index, cIGZUnknown *slot) = 0; // slot 252 (0x53da30)
    virtual uint32_t GetModelSlotCount() = 0; // slot 253 (0x533fd0)
    virtual void *GetModelSlot(int32_t index) = 0; // slot 254 (0x530be0)
    virtual void SetModelSlot(int32_t index, cIGZUnknown *slot) = 0; // slot 255 (0x53db40)
    virtual void AppendRoutingSlot(cIGZUnknown *slot) = 0; // slot 256 (0x52dc60)
    virtual void StampCreationDate() = 0; // slot 257 (0x533ce0)
    virtual void PrepareNeedStep() = 0; // slot 258 (0x53e6f0)
    virtual void DecayNeedStep() = 0; // slot 259 (0x52ec10)
    virtual void DumpTreeStack(cIGZOStream *sink) = 0; // slot 260 (0x57cfb0)
    virtual void FormatTreeError(cIGZString *out) = 0; // slot 261 (0x5290e0)
    virtual void ExpandStringTokens(cIGZString *text, int16_t stackObjectId, ifaces::cTSTreeStackElem *frame, int16_t *outPair, void **outPerson) = 0; // slot 262 (0x535130)
    virtual bool ReadFromFileRef(cITSObjectFileRef *fileRef, int32_t version) = 0; // slot 263 (0x533d70)
    virtual bool SaveToFileRef(cITSObjectFileRef *fileRef) = 0; // slot 264 (0x53d590)
    virtual TSObjectWordArray *GetCinematicTarget(int16_t array) = 0; // slot 265 (0x5304b0)
    virtual int32_t GetCinematicTargetCount() = 0; // slot 266 (0x530490)
    virtual int16_t *GetObjectArrayElementPtr(int16_t array, int16_t element) = 0; // slot 267 (0x530500)
    virtual int16_t GetObjectArrayElement(int16_t array, int16_t element) = 0; // slot 268 (0x530560)
    virtual int16_t *GetObjectArrayCursorPtr(int16_t array) = 0; // slot 269 (0x530680)
    virtual void SetObjectArrayCursor(int16_t array, int16_t cursor) = 0; // slot 270 (0x53d900)
    virtual int16_t *GetObjectArrayCursorElementPtr(int16_t array) = 0; // slot 271 (0x530610)
    virtual void SetObjectArrayCursorElement(int16_t array, int16_t value) = 0; // slot 272 (0x53d890)
    virtual int16_t GetObjectArraySize(int16_t array) = 0; // slot 273 (0x5305c0)
    virtual int16_t GetObjectArrayCursor(int16_t array) = 0; // slot 274 (0x5306b0)
    virtual void SetObjectArrayElement(int16_t array, int16_t element, int16_t value) = 0; // slot 275 (0x53d830)
    virtual void SetUnidentified194(uint32_t a) = 0; // slot 276 (0x53d980)
    virtual uint32_t GetUnidentified194() = 0; // slot 277 (0x530770)
    virtual cITSStringSet *GetStringSet() = 0; // slot 278 (0x52fd40)
    virtual const cITSObject *GetResolvedObjectConst() const = 0; // slot 279 (0x1413e0)
    virtual cITSObject *GetResolvedObject() = 0; // slot 280 (0x1413e0)
    virtual void QueueTimedEffect(int32_t kind, cITSVisualEffect *effect, int32_t priority, int32_t duration, nGZSceneGraph::cITSEffectsExtension *manager) = 0; // slot 281 (0x52d400)
    virtual void ClearEffectQueue() = 0; // slot 282 (0x52ea70)
    virtual void UpdateEffectQueue() = 0; // slot 283 (0x52ee30)
    virtual uint8_t CollectSubtreeObjectIds(std::vector<uint16_t> *ids, uint32_t skipOwnTree, const char *name, uint32_t d, uint32_t e, uint32_t skipChildren) = 0; // slot 284 (0x53a290)
    virtual void AddModelSkinTextureKeys(void *sink) = 0; // slot 285 (0x53a210)
    virtual bool WriteWithModel(cIGZOStream *stream, bool includeModel) = 0; // slot 286 (0x53a990)
    virtual bool ReadWithModel(cIGZIStream *stream, std::map<int16_t, int16_t> *idMap, bool includeModel, int32_t version) = 0; // slot 287 (0x53a430)
    virtual bool RemapObjectIds(std::map<int16_t, int16_t> *idMap, int16_t offset, bool runTree) = 0; // slot 288 (0x53a560)
    virtual uint8_t *GetInventoryEntry() = 0; // slot 289 (0x530c30)
    virtual bool ApplyMaterialOverride(cITSModelMaterialEntry *entry) = 0; // slot 290 (0x52d490)
    virtual uint32_t GetMaterialOverrideCount() = 0; // slot 291 (0x52fd30)
    virtual cITSModelMaterialEntry *GetMaterialOverride(cIGZString *name) = 0; // slot 292 (0x52fbf0)
    virtual cITSModelMaterialEntry *GetMaterialOverrideAt(uint32_t index) = 0; // slot 293 (0x52fce0)
    virtual bool CopyMaterialOverridesFrom(ifaces::cTSObject *other) = 0; // slot 294 (0x52de80)
    virtual bool HasMaterialOverrideFor(cITSModelMaterialEntry *entry) = 0; // slot 295 (0x5311a0)
    virtual void SetPhaseState(uint32_t state) = 0; // slot 296 (0x53e7a0)
    virtual bool IsPersonOrHasField2B() = 0; // slot 297 (0x533ff0)
    virtual void WriteNameInto(void *text) = 0; // slot 298 (0x530c40)
    virtual void GetNameInto(cIGZString *text, bool skipOwner) = 0; // slot 299 (0x52f4c0)
    virtual void GetDescriptionInto(cIGZString *text, bool withExtra) = 0; // slot 300 (0x52f110)
    virtual uint32_t AddAlarm(int32_t interval, uint32_t treeId, uint32_t flags, uint32_t subjectId, int32_t argCount, const int16_t *args) = 0; // slot 301 (0x52dcf0)
    virtual bool UpdateAlarm(int32_t interval, uint32_t treeId, uint32_t flags, uint32_t id) = 0; // slot 302 (0x533ed0)
    virtual bool RemoveAlarm(uint32_t id) = 0; // slot 303 (0x52edb0)
    virtual void TickAlarms() = 0; // slot 304 (0x531090)
    virtual bool WriteAlarms(cIGZOStream *stream) = 0; // slot 305 (0x53f6b0)
    virtual bool ReadAlarms(cIGZIStream *stream) = 0; // slot 306 (0x53caf0)
    virtual cITSDataTables *GetDataTables() = 0; // slot 307 (0x52f920)
    virtual void SetDataTables(cITSDataTables *tables) = 0; // slot 308 (0x53d710)
    virtual bool IsKind8WithPlacementFlags50() = 0; // slot 309 (0x533b80)
    virtual bool AllowsQuarterTilePlacement() = 0; // slot 310 (0x53af50)
    virtual bool QueryEdithInterface(uint32_t iid, void **out) = 0; // slot 311 (0x52ddf0)
    virtual uint32_t GetInventoryGuid() = 0; // slot 312 (0x52fbc0)
    virtual void SetInventoryGuid(uint32_t guid) = 0; // slot 313 (0x53d770)
    virtual void SetPortalPointOffset(float offset) = 0; // slot 314 (0x545b80)
    virtual uint32_t QueryNodePositionInto(uint32_t out, uint32_t a2, float a3) = 0; // slot 315 (0x545f60)
    virtual uint32_t QueryNodeFacingNotch(uint32_t a) = 0; // slot 316 (0x545cd0)
    virtual void RunEntryTreeOf(ifaces::cTSObject *other, uint16_t *args) = 0; // slot 317 (0x57ecf0)
    virtual void SetModelFacing(const int32_t *facing, uint32_t unused) = 0; // slot 318 (0x5408a0)
    virtual void MoveModelTo(const float *point, float height, uint32_t unused) = 0; // slot 319 (0x540e40)
    virtual void PutModelInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t unused) = 0; // slot 320 (0x540a10)
    virtual void UnplaceModel() = 0; // slot 321 (0x540b80)
    virtual void NotifyPlaceablesOwnerChanged() = 0; // slot 322 (0x540ce0)
    virtual bool GetModelFacing(int32_t *out) = 0; // slot 323 (0x5403e0)
    virtual nTSSG::cISpatialDataSource::cPosition QueryNodePosition(uint32_t a2, float a3) = 0; // slot 324 (0x541140)
    virtual uint32_t QuerySpatialFacingNotch(uint32_t a) = 0; // slot 325 (0x540fc0)
    virtual bool ModelHasPostTransform() = 0; // slot 326 (0x540260)
    virtual bool QuerySpatialPosition(float *out) = 0; // slot 327 (0x5413b0)
    virtual uint32_t HasPlacementWallFlags() = 0; // slot 328 (0x5ac9e0)
    virtual void NegateSecondRoutingSlotRadius() = 0; // slot 329 (0x5312b0)
    virtual void PlaceFootprintRects() = 0; // slot 330 (0x53fbb0)
    virtual uint8_t UnplaceFootprintRects() = 0; // slot 331 (0x544ed0)
    virtual uint8_t RunPrimitive(void *frame, void *node, int32_t *result) = 0; // slot 332 (0x534650)
    virtual void AfterPrimitive() = 0; // slot 333 (0x534520)
    virtual bool HandleObjectReset(ifaces::cTSObject * /*removedObject*/) = 0; // slot 334 (0x18a7a0)
    virtual void UnidentifiedSlot335() = 0; // slot 335 (0x140fe0)
    virtual void OnDetach() = 0; // slot 336 (0x140fe0)
    virtual bool ShouldSkipReset(uint32_t /*flag*/) = 0; // slot 337 (0x18a7a0)
    virtual void UnidentifiedSlot338() = 0; // slot 338 (0x140fe0)
    virtual void UnidentifiedSlot339() = 0; // slot 339 (0x140fe0)
    virtual void OnPhaseAdvance(uint32_t phase) = 0; // slot 340 (0x534500)
    virtual void UnidentifiedSlot341() = 0; // slot 341 (0x140fe0)
    virtual uint8_t ShowErrorReport(uint32_t mode) = 0; // slot 342 (0x52a670)
    virtual void OnRunFinished(uint32_t actor, uint32_t succeeded) = 0; // slot 343 (0x534600)
    virtual void NotifyDataWord7Changed() = 0; // slot 344 (0x5343f0)
    virtual void UnidentifiedSlot345(cTSObject * /*stackObject*/, uint32_t /*arg*/) = 0; // slot 345 (0x1b9a50)
    virtual uint32_t HasCleanupTree() = 0; // slot 346 (0x5aacd0)
    virtual void CollectNamedLinks(cTSObject *target) = 0; // slot 347 (0x5ac9f0)
    virtual void CollectRoutingSlotLinks(ifaces::cTSObject *source) = 0; // slot 348 (0x5acfb0)
    virtual void AppendRoomPortalLinks(std::vector<TSRoomPortalLink> *outLinks, uint32_t portalOwnerId) = 0; // slot 349 (0x5ae550)
    virtual void SetDefaultDataWords() = 0; // slot 350 (0x533f60)
    virtual int32_t FindMaterialAnimIndex(cRZString *model, cRZString *subset, cRZString *material) = 0; // slot 351 (0x52fd50)
    virtual uint32_t GetDefaultRoomWeight() = 0; // slot 352 (0x52f980)
    virtual void CreateCompanionObject() = 0; // slot 353 (0x5aab80)
    virtual void RemoveCompanionObject() = 0; // slot 354 (0x5aecf0)
    virtual void UpdateCompanionObject() = 0; // slot 355 (0x5afa70)
    virtual void AddRouteObstacles() = 0; // slot 356 (0x5aad40)
    virtual bool UnidentifiedSlot357() = 0; // slot 357 (0x144910)
    virtual void *FindGroupSibling() = 0; // slot 358 (0x5ae3a0)
};

class cTSObject : public cITSObject, public cEdithObject {
public:
    static constexpr uint32_t kIidTSObject = 0x99c7f5a;
    static constexpr uint32_t kIidITSObject = 0x9b25d761;
    static constexpr uint32_t kIidSerializable = 0xe4fda3d4;

    // Original vtable RVAs for the four faces (+0, +4, +8, +0x74); compiler emits our vtables.
    static constexpr uint32_t kVTablePrimary = 0xdd2f0c;
    static constexpr uint32_t kVTableTreeSim = 0xdd34ac;
    static constexpr uint32_t kVTableUnknown = 0xdd3578;
    static constexpr uint32_t kVTableEdith = 0xdd3594;

    // ---- src/ts/cTSObjectCtor.cpp ----

    cTSObject() = default;
    // 0x52c4b0 (ret 8): constructs a cTSObject bound to `selector` and `registry` and allocates its relationship table,
    // owner attribute tables, object arrays/cursors, string set, and inventory token.
    cTSObject(cITSObjectSelector *selector, ObjectRegistry *registry);

    // Hook adapters for 0x52c4b0 (cTSObject ctor) and 0x578b50 (embedded cEdithObject subobject ctor).
    static cTSObject *__fastcall Construct(cTSObject *self, void *edx, cITSObjectSelector *selector,
                                           ObjectRegistry *registry);
    static cEdithObject *__fastcall ConstructTreeSim(cEdithObject *self, void *edx);

    // ---- src/ts/cTSObjectAccessors.cpp ----

    // Slot 0, 0x53b060 (ret 8): the three ids above answer this object; other ids go to cEdithObject.
    bool QueryInterface(uint32_t iid, void **out) override;

    // Slot 13, 0x52f900 (ret 4): object data word `index` (the low word of the argument), or 0 past the last.
    uint16_t GetAttribute(uint32_t index) override;

    // Slot 33, 0x542b60 (ret): the 16.16 (x, y) position.
    int32_t *GetFixedPosition();

    // Slot 36, 0x542b50 (ret): the level the object is on (SetLevel, slot 37, sets it).
    int16_t GetCategory() override;

    // Slot 42, 0x546a80 (ret 4): the position (GetFixedPosition) and level (GetCategory) as three floats in `out`
    // (PositionToFloats); returns `out`.
    float *GetDefinitionKey(float *out);

    // Slot 47, 0x52fbe0 (ret).
    uint16_t GetObjectId() override;

    // Slot 61, 0x530a10 (ret): the object's selector.
    cITSObjectSelector *GetObjectInfo();

    // Slot 66, 0x533fc0 (ret): the number of containment slots.
    uint32_t GetSlotCount() override;

    // Slot 69, 0x52f7d0 (ret 4): the object held in slot `index`, through its slot 280 GetResolvedObject; null when none.
    ifaces::cTSObject *GetSlotObject(int32_t index);

    // Slot 71, 0x52f840 (ret): the linked container object when HasLinkedObject() is true, through GetResolvedObject; null when none.
    ifaces::cTSObject *GetLinkedObject();

    // Slot 92, 0x530470 (ret): the selector's name text.
    const char *GetName();

    // Slot 98, 0x530c90 (ret): the definition's word 9 (the object's type), sign-extended; 0 without a definition.
    int32_t ObjectKind() override;

    // Slot 31, 0x53d780 (ret 4). Sets the low five bits of mStateFlags (+0x230) to the low five bits of the
    // argument, keeping the other bits. The original leaves eax = old flags ^ argument on both paths.
    uint32_t SetLowStateFlags(uint32_t flags) override;

    // Slot 37, 0x5456b0 (ret 4). Stores the argument's low word, sign-extended, at mLevel (+0x1d8), the level the object is on. Returns that value.
    uint32_t SetLevel(uint32_t level) override;

    // Slot 119, 0x541690 (ret). Calls its own slot 152 (GetFlagsWord) with no arguments; al = (al & 0x14) != 0.
    uint32_t HasStateFlags14() override;

    // Slot 124, 0x533bd0 (ret). Calls its own slot 13 (GetAttribute) with argument 0x6a; al = (ax != 0).
    uint32_t IsSlotBlocked1B() override;

    // Slot 125, 0x531250 (ret). Calls its own slot 91 (GetFunctionTable), then that object's slot 8 (GetTreeId) with
    // argument 0x1b; al = (ax != 0) of the slot 8 result.
    uint32_t IsMultiSlotSeat() override;

    // Slot 127, 0x53dc00 (ret). Calls its own slot 153 (GetPlacementFlags) with no arguments; al = (al & 0x5f) != 0.
    uint32_t HasPlacementQuadFlags() override;

    // Slot 177, 0x546810 (ret 4). Calls its own slot 170 (SetFacing) with (facing, 1), then NotifyIfNotForwarding.
    void SetFacingAndNotify(uint32_t facing) override;

    // Slot 178, 0x546890 (ret 8). Calls its own slot 171 (SetPosition) with (position, value, 1), then NotifyIfNotForwarding.
    void NoteWorldPosition(uint32_t position, float value) override;

    // Slot 221, 0x543050 (ret). Clears mBaseFootprintBuilt (+0x293) and sets mPlacementDirty (+0x291) to 1.
    // Asks mContext for the route manager (slot 18) and notifies it (slot 20) with GetObjectId().
    void MarkPlacementDirty() override;

    // Slot 245, 0x52f060 (ret 4). Clears mRecording (+0x70), sets bit 8 of mStateFlags (+0x230), then calls
    // mObjectRegistry->NotifyObjectError (slot 74) with (sign-extended mObjectId, 4, 1). Returns the callee's eax.
    uint32_t HandleError(uint32_t code) override;

    // Slot 314, 0x545b80 (ret 4). Stores the float argument at mPortalPointOffset (+0x220).
    void SetPortalPointOffset(float offset) override;

    // Slot 198, 0x5342d0 (ret 4; cTSPerson's 0x51da50 extends it). Runs ReloadReferences(false), stores the argument at
    // mInitFlags (+0x190), sets object data words 3 (-1), 0x43 (GetSlotCount), 0x37 (GetContainerSlotCount), 0x17 (2)
    // and 7 (GetDefaultRoomWeight), prepares the tree sim's stack with mSelector->GetDefinition()->GetField(2) and
    // mTemps, calls SetFixedPosition with two (0, -1) word pairs, 1 and 0, then cEdithObject's OnTreeSimInitialized,
    // and sets mInitialized (+0x86).
    void InitializeObject(uint32_t argument) override;

    // Slot 244, 0x52df60 (ret 0x10). With `runOwnTree` the tree owner (GetTreeOwner) names the event's tree
    // (GetEventTreeId: event, 0, 0), which cTSTreeSim calls (CallTree). With `propagate`, each contained object
    // (GetSlotCount / GetSlot) with a nonzero occupant id is looked up in the object table and gets SendObjectEvent
    // with both flags set.
    void SendObjectEvent(uint32_t event, bool runOwnTree, bool propagate, uint32_t argument) override;

    // Slot 249, 0x530e80 (ret 8). Without a helper from mServiceC (GetFrameResumeHelper) calls
    // cTSTreeSim::ResumeFrame. Otherwise, when bit 7 of mStateFlags is set and bit 6 clear, delegates to the helper's
    // ResumeFrame; else unpauses a paused frame or clears a node's flag around DoNodeAction(frame, 0).
    uint32_t ResumeFrame(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) override;

    // 0x531320 (629 bytes, ret 4). Rebuilds the three reference vectors (+0x248, +0x254, +0x260).
    void ReloadReferences(bool keepStates);

    // 0x53ea00 (487 bytes). Resyncs reference source when definition field 0x2c differs.
    void ResyncReferenceSource();

    // Slot 346, 0x5aacd0 (ret). Calls its own slot 93 (GetEntryTreeId) with argument 0xf; al = (ax != 0).
    uint32_t HasCleanupTree() override;

    // Slot 121, 0x533c20 (ret). al = (signed word mData[0x3e] at +0x122 > 0). Only al is defined.
    uint32_t HasActiveAnimationState() override;

    // Slot 183, 0x5406f0 (ret 0x14). Calls GetAttribute(9), sign-extends low word, and forwards to GetSpatialFootprint.
    uint32_t GetTileFootprintRects(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5) override;

    // Slot 211, 0x5343d0 (ret). Calls NotifyObjectEvent(0x22, 0, 0, 0, 0). Returns low byte in al.
    uint32_t NotifyObjectEventA() override;

    // Slot 212, 0x534160 (ret). Calls NotifyObjectEvent(0x21, 0, 0, 0, 0). Returns low byte in al.
    uint32_t NotifyObjectEventB() override;

    // Slot 213, 0x53d6e0 (ret 4). Stores the low byte of the argument at mUnidentified2E8 (+0x2e8). Void.
    void SetUnidentified2E8(uint32_t a) override;

    // Slot 214, 0x52df50 (ret). Returns mUnidentified2E8 (+0x2e8) in al. Only al is defined.
    uint32_t GetUnidentified2E8() override;

    // Slot 219, 0x542fa0 (ret). al = (mPlacementNesting at +0x84 > 0). Only al is defined.
    uint32_t HasPendingRouteWait() override;

    // Slot 222, 0x5456c0 (ret 4). Stores the low byte of the argument at mBaseFootprintBuilt (+0x293). Void.
    void SetBaseFootprintBuilt(uint32_t built) override;

    // Slot 224, 0x5455d0 (ret 4). Calls SetAttribute(9, state).
    void SetGraphicState(uint32_t state) override;

    // Slot 315, 0x545f60 (ret 0xc). Calls QueryNodePosition (slot 324) with (out, a2, a3) and returns out.
    uint32_t QueryNodePositionInto(uint32_t out, uint32_t a2, float a3) override;

    // Slot 316, 0x545cd0 (ret 4). Tail-jumps to QuerySpatialFacingNotch (slot 325) with a.
    uint32_t QueryNodeFacingNotch(uint32_t a) override;

    // Slot 328, 0x5ac9e0 (ret). Calls GetPlacementFlags (slot 153); al = (al & 0x50) != 0.
    uint32_t HasPlacementWallFlags() override;

    // ---- src/ts/cTSObjectSlots.cpp ----

    // Slot 276, 0x53d980 (ret 4). Stores the argument at +0x194 (mUnidentified194). Void.
    void SetUnidentified194(uint32_t a) override;

    // Slot 205, 0x53d1a0 (ret): restart the object's main tree. Clears object data word 0x3e (+0x122),
    // sets word 0x1d (+0xe0) to -1, clears bits 5 and 8 of word 8 (+0xb6), calls slot 197 with two (0, -1) word pairs, 1 and 0,
    // then starts a tree on the tree sim (+4, 0x577e10): the tree owner (slot 89) as owner, the low word of slot 93's answer
    // for 1 as the tree id, the word at +0x1cc (read after slot 197, before slots 93 and 89) as the value.
    void RestartMainTree() override;

    // Slot 223, 0x546620 (ret): refresh routing obstacles once, guarded by mRefreshingPlacement (+0x292).
    void UpdateRoutingObstacles() override;

    // Slot 182, 0x540560 (ret 0x18): query the object's spatial data source helper (0xaae90adb, slot 6 GetFootprint).
    uint8_t GetSpatialFootprint(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6) override;
    // The scene-graph helpers' answers (cTSObjectSlice5.cpp): the first helper with the face answers; none answers
    // 0. Slots 184 / 185, 0x540720 / 0x5400e0 (ret 4): illumination face slots 3 / 4.
    float GetModelLuminance(uint32_t key) override;
    float GetModelSampleLuminance(int16_t index) override;
    // Slots 323 / 326, 0x5403e0 / 0x540260 (ret 4 / ret): spatial face slots 3 / 7.
    bool GetModelFacing(int32_t *out) override;
    bool ModelHasPostTransform() override;
    // Slot 327, 0x5413b0 (ret 4): whether some helper's spatial face answers slot 8 for `out` (a 3-float position).
    bool QuerySpatialPosition(float *out) override;
    // The orders every helper with a placeable face gets. Slots 318..321, 0x5408a0 / 0x540e40 / 0x540a10 / 0x540b80
    // (ret 8 / 0xc / 0xc / ret): placeable slots 3..6.
    void SetModelFacing(const int32_t *facing, uint32_t unused) override;
    void MoveModelTo(const float *point, float height, uint32_t unused) override;
    void PutModelInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t unused) override;
    void UnplaceModel() override;
    // Slot 322, 0x540ce0 (ret): every helper with a placeable face gets placeable slot 7. Its only caller is
    // ApplyOwnerIdChange (slot 209), after the owner id changes. Every known body of nTSSG::cIPlaceable slot 7 is the
    // shared empty 0x140fe0, so nothing comes of it.
    void NotifyPlaceablesOwnerChanged() override;
    // Slot 310, 0x53af50: the quarterTilePlacementEnabled setting is on, the attribute table's flag 0x22 is not 1 and
    // the object's kind is not 8, 9 or 0x13.
    bool AllowsQuarterTilePlacement() override;

    // Slot 259, 0x52ec10 (ret): one step of a need that decays.
    void DecayNeedStep() override;

    // Slot 284, 0x53a290 (ret 0x18): collect the object ids of the object and of what it contains.
    uint8_t CollectSubtreeObjectIds(std::vector<uint16_t> *ids, uint32_t skipOwnTree, const char *name, uint32_t d, uint32_t e, uint32_t skipChildren) override;

    // Slot 358, 0x5ae3a0 (ret): the other object of kind 0xb or 0xc in the same group.
    void *FindGroupSibling();

    // Slot 201, 0x53ccb0 (ret 0x10): reset the object data and restart the main tree.
    void ResetObjectData(uint32_t a, uint32_t b, uint32_t c, uint32_t d) override;

    // Slot 202, 0x53aa80 (ret 8): advance the object to a phase of its life.
    void AdvancePhase(int32_t phase, const void *eventArgs) override;

    // Slot 157, 0x544f60 (ret 4): whether `segment` matches any primary placement segment (slots 159 / 163).
    uint8_t MatchesPlacementSegmentA(const uint32_t *segment) override;

    // Slot 158, 0x544060 (ret 4): whether `segment` matches any secondary placement segment (slots 160 / 165).
    uint8_t MatchesPlacementSegmentB(const uint32_t *segment) override;

    // Slot 324, 0x541140 (ret 0xc): query the spatial data source helper (0xaae90adb, slot 4 GetNodePosition).
    nTSSG::cISpatialDataSource::cPosition QueryNodePosition(uint32_t a2, float a3) override;

    // ---- src/ts/cTSObjectSlots2.cpp ----

    // Slot 325, 0x540fc0 (ret 4): query the spatial data source helper (0xaae90adb, slot 5) for facing notch.
    uint32_t QuerySpatialFacingNotch(uint32_t a) override;

    // Slot 195, 0x543ae0 (ret 4): fill a target with the entries attributes 4 and 0x2a select.
    uint8_t CollectSelectedTargets(void **target) override;

    // Slot 261, 0x5290e0 (ret 4): describe the tree sim's current error into a string.
    void FormatTreeError(cIGZString *out) override;

    // Slot 330, 0x53fbb0 (ret): put the object's footprint rectangles into the placer.
    void PlaceFootprintRects() override;

    // ---- src/ts/cTSObjectFields.cpp: the object's own fields, read and written through its interface ----

    static constexpr uint32_t kClsidObject = 0x584f424a;          // 'XOBJ'
    static constexpr uint32_t kClsidMaterialObject = 0x584d544f;  // 'XMTO'
    static constexpr uint32_t kCastsShadowChanged = 0xcdbd0900;   // message posted by SetCastsShadow

    // Slot 5, 0x52fb70: the save record class: XMTO for an object whose selector is the object definition table's
    // XMTO selector and whose mInitFlags bit 0 is set, else XOBJ.
    uint32_t GetGZCLSID() override;
    // Slot 7, 0x52df40: the cIEdithObject face of the tree sim (object + 0x74).
    cIEdithObject *GetEdithObject();
    // Slot 12, 0x52de00 (ret 0xc): forwards to FindModelInterface (slot 9); only al is defined.
    uint8_t QueryModelInterface(uint32_t classId, uint32_t iid, void **out) override;

    // Slot 14, 0x53d6f0 (ret 8): data word `index` (low word, 0..0x71) = `value`; other indexes are ignored.
    void SetAttribute(uint32_t index, uint32_t value) override;
    // Slots 15 / 16, 0x52f0b0 / 0x53d6b0 (ret 4 / 8): word `index` of the first owner table when 0 <= index < its
    // count (signed words), else 0 / nothing.
    int16_t GetOwnerWord(uint32_t index) override;
    void SetOwnerWord(uint32_t index, uint32_t value) override;
    // Slots 17 / 18, 0x530a20 / 0x53db10: the same for the second owner table.
    int16_t GetOwner2Word(uint32_t index) override;
    void SetOwner2Word(uint32_t index, uint32_t value) override;
    // Slots 19 / 20, 0x530c10 / 0x53dbe0: temp word `index` (low word, 0..7); out of range reads 0 and writes nothing.
    int16_t GetArgument(uint32_t index) override;
    void SetArgument(uint32_t index, uint32_t value) override;
    // Slots 21 / 22 / 24, 0x530480 / 0x53d810 / 0x53d820: the owner tables' word counts. (Slot 23, the second
    // count's getter, is a body shared with other classes.)
    int16_t GetOwnerWordCount() override;
    void SetOwnerWordCount(uint32_t count) override;
    void SetOwner2WordCount(uint32_t count) override;

    // Slots 25 to 28 and 32, 0x530440 / 0x53d7d0 / 0x53d800 / 0x530450 / 0x52fbd0: mStateFlags.
    uint8_t TestFlags(uint32_t mask) override;
    void SetFlags(uint32_t mask, uint8_t on) override;
    void SetStateFlags(uint32_t flags) override;
    uint32_t GetStateFlags() override;
    uint32_t GetLowStateFlags() override;
    // Slots 29 / 30, 0x530780 / 0x53d990: mSecondaryFlags (16 bits; the mask's low word).
    uint8_t TestSecondaryFlags(uint32_t mask) override;
    void SetSecondaryFlags(uint32_t mask, uint8_t on) override;

    // Slot 34, 0x542b70 (ret 4): copies the 16.16 position to `out`. eax-ignored: eax holds `out`, loaded to address the
    // stores; GetFixedPositionCopy (0x542630), its caller here, returns its own copy of `out`.
    void CopyFixedPosition(int32_t *out) override;
    // Slot 35, 0x542630 (ret 4): zeroes `out`, fills it through CopyFixedPosition (slot 34); returns `out`.
    int32_t *GetFixedPositionCopy(int32_t *out);

    // Slot 38, 0x545b00 (ret 0xc): sets the owner id (data word 0x1d) and mOwnerData. Nothing happens when both are
    // already those; otherwise, with `propagate`, each other object held in a slot gets the same call. The original
    // passes `propagate` on as the full argument dword (0x545b65); every override tests only its low byte.
    void SetOwner(uint32_t ownerId, uint32_t ownerData, uint8_t propagate) override;
    // Slot 39, 0x5455e0 (ret 4): stores mCastsShadow; a change sends kCastsShadowChanged with the object id.
    void SetCastsShadow(uint8_t casts) override;
    // Slot 43, 0x546ad0: the facing (data word 1) as a notch offset (FacingToNotchOffset).
    int32_t GetFacingNotch() override;
    // Slots 44 / 45 / 46, 0x541840 / 0x541850 / 0x545ce0.
    float GetStandingHeight() override;
    float GetHeightOffset() override;
    float GetPortalPointOffset() override;
    // Slot 48, 0x53d7b0 (ret 4): the object id, in mObjectId and data word 0xb.
    void SetObjectId(uint32_t id) override;
    // Slots 49 / 50, 0x53d750 / 0x52f990: the lighting override flag and value (`out` may be null).
    void SetLightingOverride(uint8_t enabled, uint32_t value) override;
    uint8_t GetLightingOverride(uint32_t *out) override;
    // Slot 51, 0x5307a0: the definition's field 0x12 (the definition is not checked).
    int32_t GetDefinitionField12() override;
    // Slots 54 / 55, 0x52f8c0 / 0x52f8b0: copy data word 7 / 0x56 to its snapshot word and return it.
    uint16_t SnapshotDataWord7() override;
    uint16_t SnapshotDataWord56() override;
    // Slot 58, 0x53d930 (ret 4): the object group's id (cTSUserToolUndoableModularStairs groups the steps of stairs with
    // it; the Lua function GetObjectGroupID reads it).
    void SetUnidentified284(uint32_t value) override;
    // Slots 59 / 60, 0x530730 / 0x53d940: the counted object at +0x23c (the setter takes a reference to the new one
    // and drops the old one's). UNKNOWN: what it is; no caller of either slot in src.
    cIGZUnknown *GetUnidentified23C();
    void SetUnidentified23C(cIGZUnknown *object) override;
    // Slot 62, 0x53dad0 (ret 4): the counted selector (GetObjectInfo, slot 61).
    void SetObjectInfo(cITSObjectSelector *selector) override;
    // Slot 64, 0x52f970.
    ifaces::cITSObjectDefinition *GetAttributeTable();
    // Slot 68, 0x530740 (ret 4): slot `index`'s entry when 0 <= index < GetSlotCount() (slot 66), else null.
    void *GetSlot(int32_t index);
    // Slots 72 / 73 / 74, 0x533b20 / 0x52f8a0 / 0x52f830: the container id (data word 2) and slot (data word 3).
    uint8_t HasLinkedObject() override;
    int16_t GetContainerId() override;
    int16_t GetContainerSlot() override;
    // Slot 101, 0x542660 (ret 4): the tile (y, x) and the level as three bytes in `out`; returns `out`.
    uint8_t *GetTileBytes(uint8_t *out);
    // Slot 104, 0x533c30: whether the definition (when there is one) has a nonzero field 0xa.
    uint8_t ForwardsPrimitives() override;
    // Slot 106, 0x531240.
    uint8_t GetCastsShadow() override;
    // Slots 131 / 132, 0x542c10 / 0x542690: what SetOwner (slot 38) stores.
    uint16_t GetOwnerId() override;
    uint32_t GetOwnerData() override;
    // Slots 152 / 153, 0x52f9b0 / 0x542ca0: data words 8 and 0xd.
    uint16_t GetFlagsWord() override;
    uint16_t GetPlacementFlags() override;

    // ---- src/ts/cTSObjectQuery.cpp: what the object's data words, definition and selector say about it ----

    // Slots 67 / 253 (one body, 0x533fd0): the number of model slots. Slot 254, 0x530be0 (ret 4): model slot `index`
    // when 0 <= index < that count, else null.
    uint32_t GetModelSlotCount() override;
    void *GetModelSlot(int32_t index);
    // Slot 87, 0x530c70 (ret 4): the object's own interaction table, else the selector's tree table.
    ifaces::cITSTreeTable *GetInteractionTable(bool notify);
    // Slots 89 / 90 / 91, 0x52f0e0 / 0x530a00 / 0x52f9c0: the selector's behaviour, source file and function table.
    cITSBehavior *GetTreeOwner();
    cITSObjectFileRef *GetSourceFileRef();
    ifaces::cIEdithObjectFunctionTable *GetFunctionTable();
    // Slots 93 / 94, 0x530c60 / 0x52f7c0 (ret 4): the function table's true and false tree ids for `entry`.
    uint32_t GetEntryTreeId(uint32_t entry) override;
    uint32_t GetEntryFalseTreeId(uint32_t entry) override;
    // Slot 97, 0x542b10: field 0x3d of the definition of the selector's master in the object definition table; 0 when
    // the table has no master for it.
    int32_t GetMasterDefinitionField3D() override;
    // ObjectKind (slot 98) tests: 99 (0x533cc0) kind 8 or 9, 116 (0x533ca0) kind 5, 122 (0x533c80) kind 2, 120
    // (0x531270) kind 9 or data word 8 bit 0x400.
    bool IsKind8Or9() override;
    bool IsKind5Object() override;
    bool IsKind2Object() override;
    bool IsKind9OrAttributeFlag400() override;
    // Slot 100, 0x533c50: data word 8 bit 0 or data word 0x28 bit 0x1000.
    bool HasFlag0OrAttribute28Bit12() override;
    // Slots 102 / 103, 0x53d660 / 0x53d220: keep the temp words and the tree sim's next node while an animation runs,
    // and put them back after; each does nothing when already in that state.
    void SaveAnimationTempState() override;
    void RestoreAnimationTempState() override;
    // Slot 107, 0x531160: whether the footprint takes in every tile the object touches: false for an object forwarding
    // primitives; else true for a door on a diagonal wall (slot 309) or a definition that asks for the extended
    // footprint (field 0x4e). GetTileFootprintRects (slot 183) gets it as allCells (cTSObjectFootprint.cpp).
    bool UnidentifiedSlot107() override;
    // Slot 111, 0x5309a0: data word 0x6a bit 2: 0; bit 1: data word 0x69; else data word 0x29 (signed words).
    int32_t GetAttribute29Or69() override;
    // Slot 110, 0x52f8d0: slot 111, halved (toward zero) when data word 0xf is set (slot 133).
    int32_t GetScaledAttribute29Or69() override;
    // Slot 113, 0x530bc0: definition word field 0x4c; 0 without a definition.
    uint16_t GetRugMaterialKind() override;
    // Slot 114, 0x52e050: for an object other than kind 7 that is its own object key, whether its interaction table
    // (slot 87, notify) has an entry that is neither autonomy-disabled nor debug-only.
    bool HasAutonomousInteractions() override;
    // Slot 115, 0x52f0f0: field 0x45 of the selector's master's definition (none of them checked).
    int32_t GetDefinitionField45() override;
    // Slot 117, 0x533b30: true for kind 2; else false when slot 115 is nonzero; else data word 0x2b bit 0x10 clear.
    bool ShouldDeleteOnLotReset() override;
    // Slot 118, 0x533be0: definition field 0x27, 0x28 or 0x45 nonzero (the definition is not checked).
    bool HasDefinitionFields27Or28Or45() override;
    // Slot 123, 0x533ae0: the function table's tree id 0x1a is set (low word).
    bool HasSlotFlag1A() override;
    // Slot 126, 0x52ec00: ModelHasPostTransform (slot 326).
    bool HasPostTransform() override;
    // Data word bits and values: 129 (0x533c70) word 8 bit 5, 135 (0x533ad0) bit 9, 137 (0x533bc0) bit 11, 139
    // (0x53cca0) bit 12; 136 (0x52e040) word 0x28 bit 5; 130 (0x53de10) word 0x3c nonzero; 133 (0x533ac0) word 0xf
    // nonzero; 134 (0x533bb0) word 0x27 positive.
    bool IsAttribute8Bit5Set() override;
    bool IsAttribute8Bit9Set() override;
    bool IsAttribute8Bit11Set() override;
    bool IsAttribute8Bit12Set() override;
    bool IsAttribute28Bit5Set() override;
    bool HasAttribute3C() override;
    bool HasAttributeF() override;
    bool HasPositiveAttribute27() override;

    // ---- src/ts/cTSObjectGeometry.cpp: where the object and its slots are ----

    // Slot 40, 0x542dd0 (ret 4): the object's position at ground height, plus, up the chain of containers, the
    // offset of each slot it sits in turned by that container's facing.
    float *GetPlacedPosition(float *out);
    // Slot 41, 0x542cb0 (ret 4): the same in (x, y) only, put on its level's ground; an uncontained object's position
    // is copied as it is.
    float *GetWorldPosition(float *out);
    // Slot 70, 0x542c20 (ret 4): the heights (z) of the slots the object and its containers sit in, from slot `slot`
    // down; 0 for a slot out of range.
    float GetSlotStackHeight(int32_t slot) override;
    // Slots 75 / 76 / 77, 0x546130 / 0x5461b0 / 0x546280: the offset of containment, routing or model slot `index`
    // (GetSlotWorldOffset, slot 83); zero when out of range. A routing slot moves by `radius` unless it ignores the
    // actor's radius, the other way when it negates it.
    float *GetSlotOffset(float *out, uint32_t index);
    float *GetRoutingSlotOffset(float *out, uint32_t index, float radius);
    float *GetTargetSlotOffset(float *out, uint32_t index);
    // Slots 78 / 80, 0x5434d0 / 0x546060 (ret 8): containment or model slot `index`'s vector plus the lead tile offset
    // (slot 85); zero when out of range or for a named (0x20000) slot.
    float *GetSlotPosition(float *out, uint32_t index);
    float *GetModelSlotPosition(float *out, uint32_t index);
    // Slot 79, 0x545280 (ret 0xc): routing slot `index`'s position as slot 78, stepped `radius` along the slot's
    // facing (back from it when the slot negates the actor's radius) unless the slot ignores the actor's radius.
    float *GetBonePosition(float *out, uint32_t index, float radius);
    // Slot 83, 0x545cf0 (ret 0x10): a named slot's node position (slot 315; the default node position when the slot
    // has no name); else the slot's vector stepped `radius` back from its facing.
    float *GetSlotWorldOffset(float *out, cITSSlot *slot, int32_t index, float radius);
    // Slot 84, 0x545ba0 (ret 8): a named slot's node facing notch (slot 316); else the routing slot's facing as a
    // notch; notch 0's value when neither answers.
    int32_t GetSlotFacing(cITSSlot *slot, uint32_t index) override;
    // Slot 86, 0x546300 (ret 4): the spatial helper's position (slot 327), else the object's position at ground height.
    float *GetGroundPosition(float *out);
    // Slot 128, 0x5415a0 (ret 8): the distance to `other`, the level difference counted as `levelHeight` each.
    float GetDistanceScale(ifaces::cTSObject *other, float levelHeight) override;

    // ---- src/ts/cTSObjectState.cpp: flag, count and state queries ----

    // Data word bits: 138 (0x5312a0) word 8 bit 14, 140 (0x52ddb0) bit 13; word 0x28 bits 11 / 10 / 9 / 6 / 8 (141
    // 0x52f0a0, 142 0x52de70, 143 0x53d330, 147 0x534b50, 148 0x52e0e0); word 0x62 bits 2 / 4 / 5 / 3 (149 0x53dc10,
    // 150 0x533d50, 151 0x533d60, 155 0x533cb0).
    bool NotifiesWorldOnUnplace() override;
    bool IsAttribute8Bit13Set() override;
    bool IsAttribute28Bit11Set() override;
    bool IsAttribute28Bit10Set() override;
    bool IsAttribute28Bit9Set() override;
    bool IsAttribute28Bit6Set() override;
    bool IsAttribute28Bit8Set() override;
    bool IsAttribute62Bit2Set() override;
    bool IsAttribute62Bit4Set() override;
    bool IsAttribute62Bit5Set() override;
    bool IsSnowExemptFlag() override;
    // Slot 144, 0x541680: another object may stand on the object's tiles: GetFlagsWord (slot 152) has bit 1 (objects may
    // intersect) or bit 2 (objects and people may).
    bool UnidentifiedSlot144() override;
    // Slots 145 / 146, 0x542610 / 0x542620: data word 0x2a (through GetAttribute) bit 12 set / clear.
    bool HasSiteFlag12() override;
    bool LacksSiteFlag12() override;
    // Slot 154, 0x542b40: data word 0x67.
    uint16_t GetAttribute67() override;
    // Slot 156, 0x546a70: GetPlacementFlags (slot 153) bit 12.
    bool HasPlacementFlag12() override;
    // Slots 159 / 160, 0x543490 / 0x543440: how many placement corners (flags 1, 2, 4, 8, 0x10, 0x40) and secondary
    // segments (flags 0x100..0x800 set, 0x20 and 0x80 clear) GetPlacementFlags names.
    int32_t CountPlacementCorners() override;
    int32_t CountPlacementSegmentsB() override;
    // Slot 161, 0x5433f0: the set bits among the low eight of data word 0x45.
    int32_t GetFootprintTileCount() override;
    // Slot 162, 0x5432c0: the set bits among the low four of GetAttribute67 (slot 154).
    int32_t CountAttribute67LowBits() override;
    // Slot 189, 0x5432b0: data word 0xd, the wall placement flags (through GetAttribute), has any of its low six bits:
    // the object has a rule about the walls beside it.
    bool UnidentifiedSlot189() override;
    // Slot 190, 0x52df00 (ret 4): data word 0x19 positive (only when `includeQueued`), data word 0x57 positive, or
    // data word 0x52 bit 2.
    uint8_t IsBusy(bool includeQueued) override;
    // Slot 191, 0x541860: ObjectKind (slot 98) is 9 or 8, asked once per test.
    bool IsKind8Or9B() override;
    // Slot 192, 0x544f40: the function table has tree 6 (low word).
    bool HasTree6() override;
    // Slot 196, 0x52de30: not while a frame resume helper runs the object (mStateFlags bit 10), never for kind 2, and
    // otherwise when data word 0x19 is zero.
    bool IsIdle() override;
    // Slot 220, 0x542fb0: mPlacementDirty.
    uint8_t NeedsRouteUpdate() override;
    // Slot 227, 0x5aebd0: kind 8 ranks 0, 10 and 12 rank 1, 9 ranks 2, every other kind 3.
    int32_t GetKindRank() override;
    // Slots 234 / 235, 0x53da20 / 0x533c90: mWalkPending.
    void SetWalkPending(uint8_t pending) override;
    uint8_t IsWalkPending() override;
    // Slot 242, 0x533b00 (ret 4): the function table has a false tree for `index` (low word).
    bool HasFalseTree(uint32_t index) override;
    // Slots 250 / 251, 0x533fe0 / 0x5309d0 (ret 4): the number of routing slots; routing slot `index` when in range,
    // else null.
    uint32_t GetRoutingSlotCount() override;
    void *GetRoutingSlot(int32_t index);

    // ---- src/ts/cTSObjectEvents.cpp: tree events, placement changes and slot updates ----

    // Slot 173, 0x5457d0 (ret 8).
    void SetVerticalExtent(float bottom, float top) override;
    // Slot 179, 0x546840 (ret 8): PutInContainerSlot inside a placement change, then NotifyTransformChanged unless
    // the object forwards primitives.
    void PlaceInContainerSlot(ifaces::cTSObject *container, int32_t slot) override;
    // Slots 180 / 181 / 206, 0x5435d0 / 0x5435a0 / 0x5343a0: object event 0xc / 0x32 / 0x31 unless the object forwards
    // primitives (206 then removes the companion object, slot 354).
    void NotifyEvent12() override;
    void NotifyEvent50() override;
    void NotifyEvent49AndRemoveCompanion() override;
    // Slot 187, 0x542b90 (ret 0x14): the cell (16.16 position, or (-1, -1) in the high words when not available),
    // level, container, container slot and availability.
    void GetCellPosition(int32_t *cellXY, int32_t *level, ifaces::cTSObject **container, int16_t *containerSlot,
                         uint8_t *available) override;
    // Slot 199, 0x534510: the tree sim's LoadOrQueueModel.
    void LoadOrQueueModel() override;
    // Slot 203, 0x53af30: slot 341 (a person copies itself to its neighbour, 0x51dd10; an object does nothing), then the
    // tree sim's slot 47 (slot 13 of each of its components).
    void UnidentifiedSlot203() override;
    // Slot 208, 0x534b30: object event 0xb.
    void NotifyTransformChanged() override;
    // Slots 215 / 216, 0x541530 / 0x5425a0: nest a placement change over the object and what its slots hold; the
    // outermost begin takes the footprint out, the outermost end applies the change (slot 218).
    void BeginPlacementChange() override;
    void EndPlacementChange() override;
    // Slot 217, 0x534040: an initialized, uncontained, available object takes its footprint rectangles out.
    void UnplaceFootprintIfPlaced() override;
    // Slot 218, 0x534260: slots 209 / 210 for a changed owner, the footprint rectangles back in (PlaceFootprintRects,
    // slot 330, under slot 217's test), then UpdateCompanionObject (slot 355).
    void ApplyPlacementChange() override;
    // Slot 232, 0x5ae520 (ret 4): AppendRoomPortalLinks (slot 349) with the object's own id: `arg` is the list of links.
    // The original is void in Ghidra but leaves slot 349's eax in place, so the value is passed through.
    uint32_t UnidentifiedSlot232(uint32_t arg) override;
    // Slot 233, 0x53e990: reports error kinds 2 (HasAttribute3C) and 8 (HasAutonomousInteractions) to the registry.
    void FinishReset() override;
    // Slot 236, 0x53de20 (ret 0xc): the tree sim's RunToCompletion (cTSTreeSim slot 36), passing on its completion
    // bool; the simulator's object pass ends the tick when it is false.
    uint8_t RunObjectToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart) override;
    // Slots 238 / 243, 0x53d340 / 0x53d270 (ret 0x14): run the function table's true / false tree for `eventKind`
    // (RunTree, slot 240); 0 when there is none.
    uint8_t NotifyObjectEvent(uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag, bool keepTemps) override;
    uint8_t NotifyObjectFalseEvent(uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag,
                                   bool keepTemps) override;
    // Slot 239, 0x53d560 (ret 8): RunTreeByName (slot 241) of the tree owner's tree named `message`, `flag` in its result
    // place (UNKNOWN: whether its trees report anim errors; the name predates slot 241's reading; callers 0xc32942 and
    // 0xc3350c in 0xc31a9e).
    void ReportAnimError(const char *message, bool flag) override;
    // Slot 240, 0x53d3a0 (ret 0x1c): the tree sim's CallTree for the object; with `keepTemps` the temp words are put
    // back afterwards.
    uint8_t RunTree(ifaces::TreeOwner *owner, uint32_t subjectId, uint32_t treeId, uint16_t *args, uint32_t result,
                    uint32_t flag, uint8_t keepTemps) override;
    // Slots 252 / 255, 0x53da30 / 0x53db40 (ret 8): replace routing / model slot `index` with the counted `slot`.
    void AddRoutingSlot(int32_t index, cIGZUnknown *slot) override;
    void SetModelSlot(int32_t index, cIGZUnknown *slot) override;
    // Slot 257, 0x533ce0: data words 0x2d, 0x2e, 0x2f, 0x18 and 0x15 from simulator globals 8, 7, 1, 0 and 5.
    void StampCreationDate() override;
    // Slot 258, 0x53e6f0: the object's age from its creation date (slot 257) into data words 0x12 (years) and 0x30
    // (months).
    void PrepareNeedStep() override;

    // ---- src/ts/cTSObjectArrays.cpp ----

    // Slot 265, 0x5304b0 (ret 4): object array `array`, or null. (Historically named GetCinematicTarget in db/methods
    // while sg and simantics callers reference it under that name.)
    TSObjectWordArray *GetCinematicTarget(int16_t array);
    // Slot 266, 0x530490 (ret): how many object arrays the object has.
    int32_t GetCinematicTargetCount() override;
    // Slots 267 / 268, 0x530500 / 0x530560 (ret 8): word `element` of object array `array`: its address (or null) /
    // its value (or 0).
    int16_t *GetObjectArrayElementPtr(int16_t array, int16_t element);
    int16_t GetObjectArrayElement(int16_t array, int16_t element) override;
    // Slots 269 / 274, 0x530680 / 0x5306b0 (ret 4): object array `array`'s cursor: its address (or null) / its value
    // (or 0). Slot 270, 0x53d900 (ret 8), sets it.
    int16_t *GetObjectArrayCursorPtr(int16_t array);
    int16_t GetObjectArrayCursor(int16_t array) override;
    void SetObjectArrayCursor(int16_t array, int16_t cursor) override;
    // Slot 271, 0x530610 (ret 4): the address of the word object array `array`'s cursor is on, or null. Slot 272,
    // 0x53d890 (ret 8), writes that word. Narrowed: an array with no cursor finds nothing (the original reads past
    // the cursor list; see src/ts/cTSObjectArrays.cpp).
    int16_t *GetObjectArrayCursorElementPtr(int16_t array);
    void SetObjectArrayCursorElement(int16_t array, int16_t value) override;
    // Slot 273, 0x5305c0 (ret 4): the length of object array `array`, or 0.
    int16_t GetObjectArraySize(int16_t array) override;
    // Slot 275, 0x53d830 (ret 0xc): writes word `element` of object array `array`.
    void SetObjectArrayElement(int16_t array, int16_t element, int16_t value) override;

    // ---- src/ts/cTSObjectMisc.cpp ----

    // Slot 285, 0x53a210 (ret 4): the model's skin texture keys (cIObject::AddSkinTextureKeys) into `sink`.
    void AddModelSkinTextureKeys(void *sink) override;
    // Slot 289, 0x530c30 (ret): the remembered inventory entry.
    uint8_t *GetInventoryEntry();
    // Slot 291, 0x52fd30 (ret): how many material overrides the object holds.
    uint32_t GetMaterialOverrideCount() override;
    // Slot 292, 0x52fbf0 (ret 4): the override for subset `name`, or null.
    cITSModelMaterialEntry *GetMaterialOverride(cIGZString *name);
    // Slot 293, 0x52fce0 (ret 4): the override `index` places along in subset-name order, or null past the end.
    cITSModelMaterialEntry *GetMaterialOverrideAt(uint32_t index);
    // Slot 294, 0x52de80 (ret 4): applies each of `other`'s material overrides (slot 290); when all of them took,
    // SetPhaseState(1). False for no object.
    bool CopyMaterialOverridesFrom(ifaces::cTSObject *other) override;
    // Slot 295, 0x5311a0 (ret 4): whether some override's resource has the same key as `entry`'s. False for no entry.
    bool HasMaterialOverrideFor(cITSModelMaterialEntry *entry) override;
    // Slot 297, 0x533ff0 (ret): a person, or an object whose definition has field 0x2b set.
    bool IsPersonOrHasField2B() override;
    // Slot 298, 0x530c40 (ret 4): the object's name into `text` (GetNameInto, slot 299, with flag 0).
    void WriteNameInto(void *text) override;
    // Slots 307 / 308, 0x52f920 / 0x53d710 (ret / ret 4): the object's data tables, made on first use (and marked
    // clean) / replaced (counted).
    cITSDataTables *GetDataTables();
    void SetDataTables(cITSDataTables *tables) override;
    // Slot 309, 0x533b80 (ret): a door on a diagonal wall (kind 8 with the wall placement flags 0x50).
    bool IsKind8WithPlacementFlags50() override;
    // Slot 311, 0x52ddf0 (ret 8): the first component of the tree sim answering `iid` (cIEdithObject slot 6).
    bool QueryEdithInterface(uint32_t iid, void **out) override;
    // Slot 317, 0x57ecf0 (ret 8): runs `other`'s entry tree 0x24 (if any) on the tree sim, with this object as the
    // stack object.
    void RunEntryTreeOf(ifaces::cTSObject *other, uint16_t *args) override;
    // Slot 329, 0x5312b0 (ret): for object kinds 10, 8, 11 and 12 with routing slots, routing slot 1 (not 0; none
    // when there is only one) negates the actor radius. The kinds (ObjectKind) are stairs, doors, modular stairs and
    // their portals.
    void NegateSecondRoutingSlotRadius() override;
    // Slot 333, 0x534520 (ret): after a primitive, a pending placement change rebuilds the routing obstacles
    // (slot 223).
    void AfterPrimitive() override;
    // Slot 343, 0x534600 (ret 8): once initialized, reports a changed data word 7 (slot 344) and data word 0x56
    // (slot 56) since their snapshots. Both arguments are unused.
    void OnRunFinished(uint32_t actor, uint32_t succeeded) override;
    // Slot 340, 0x534500 (ret 4): on a phase advance, NegateSecondRoutingSlotRadius (slot 329); the phase is unused.
    void OnPhaseAdvance(uint32_t phase) override;
    // Slot 344, 0x5343f0 (ret): takes a new snapshot of data word 7 and posts message 0x91 with the object id, the old
    // and the new value.
    void NotifyDataWord7Changed() override;
    // Slot 350, 0x533f60 (ret): sets fixed flag bits and values in eight data words, for the objects whose trees ask for
    // it (generic sim call 65, simantics/PrimGenericSimCallA.cpp).
    void SetDefaultDataWords() override;
    // Slot 352, 0x52f980 (ret): definition word field 0x2d.
    uint32_t GetDefaultRoomWeight() override;
    // Slot 354, 0x5aecf0 (ret): removes the companion object, if any, and clears data words 0x50 / 0x51.
    void RemoveCompanionObject() override;

    // ---- src/ts/cTSObjectAlarms.cpp ----

    // Slot 301, 0x52dcf0 (ret 0x18): adds an alarm that runs tree `treeId` for `subjectId` (its low word) after
    // `interval` ticks, with the first `argCount` (at most 8) of `args`; returns its id, a fresh simulator link id.
    uint32_t AddAlarm(int32_t interval, uint32_t treeId, uint32_t flags, uint32_t subjectId, int32_t argCount,
                      const int16_t *args) override;
    // Slot 302, 0x533ed0 (ret 0x10): gives alarm `id` a new interval, tree and flags (kRestartOnUpdate also restarts
    // its countdown); false when there is no such alarm.
    bool UpdateAlarm(int32_t interval, uint32_t treeId, uint32_t flags, uint32_t id) override;
    // Slot 303, 0x52edb0 (ret 4): removes alarm `id`, if any. Always answers false.
    bool RemoveAlarm(uint32_t id) override;
    // Slot 304, 0x531090 (ret): one tick of every alarm there was at the start: each that runs out runs its tree, then
    // starts again if it repeats and the tree returned true, or is removed (RemoveAlarm, slot 303).
    void TickAlarms() override;
    // Slot 305, 0x53f6b0 (ret 4): writes the alarms to `stream`. Always answers true.
    bool WriteAlarms(cIGZOStream *stream) override;
    // Slot 306, 0x53caf0 (ret 4): reads the alarms WriteAlarms wrote, in place of the current ones. Always answers
    // true.
    bool ReadAlarms(cIGZIStream *stream) override;

    // ---- src/ts/cTSObjectSlice6.cpp ----

    // Slot 200, 0x53dc20 (ret; the override of cEdithObject::Detach, +4 slot 37): drops everything the object holds,
    // then detaches the tree sim.
    void Detach() override;
    // Slot 264, 0x53d590 (ret 4): saves the object, its data tables (or deletes their saved copy when empty) and the
    // tree sim to `fileRef`. Always answers true.
    bool SaveToFileRef(cITSObjectFileRef *fileRef) override;
    // Slot 281, 0x52d400 (ret 0x14): queues `effect` (none: nothing) until `duration` ticks from now; the first one in an
    // empty queue starts at once.
    void QueueTimedEffect(int32_t kind, cITSVisualEffect *effect, int32_t priority, int32_t duration,
                          nGZSceneGraph::cITSEffectsExtension *manager) override;
    // Slot 282, 0x52ea70 (ret): forgets every queued effect (without stopping or removing it).
    void ClearEffectQueue() override;
    // Slot 283, 0x52ee30 (ret): once the playing effect has finished, removes it and starts the next one still in
    // time, dropping those past their end.
    void UpdateEffectQueue() override;
    // Slot 296, 0x53e7a0 (ret 4): for a kind-0x13 object, hides its model on state 0 and sends a shown / hidden message;
    // for a part whose main object has attribute 0x3b = 0x9c, posts a phase message with its id. Unplaced objects only
    // get their model unhidden on state 0.
    void SetPhaseState(uint32_t state) override;
    // Slot 331, 0x544ed0 (ret): takes the object's obstacle out of routing (the mirror of PlaceFootprintRects, slot
    // 330); answers the route manager's result, or 0 while a route wait is pending or site flag 12 is set.
    uint8_t UnplaceFootprintRects() override;
    // 0x5aead0 (ret): drops the object's route links and, for an available kind-8 object, its portals.
    void RemoveRouteObstacles();
    // Slot 353, 0x5aab80 (ret): for an object without one (and not kind 0xb / 0xc), makes the companion object
    // (definition 0xec987278) and links the two through data words 0x50 / 0x51.
    void CreateCompanionObject() override;
    // Slot 355, 0x5afa70 (ret): keeps the companion object at the object's place and facing, making it on demand or
    // removing it when the object no longer wants one.
    void UpdateCompanionObject() override;

    // ---- src/ts/cTSObjectSlice7.cpp ----

    // Slot 56, 0x534080 (ret): takes a fresh snapshot of data word 0x56 (SnapshotDataWord56, slot 55) and sends
    // message 0x92 with the object id, the old snapshot and the new one.
    void NotifyStateChanged() override;
    // Slot 81, 0x5432f0 (ret 8): for a routing slot with flag 0x20000, how many names its catalog text lists (the
    // commas plus one); 0 otherwise. Throws 0x5c, when `throwOnFail`'s low byte is set, for an object without a
    // catalog.
    uint32_t GetRoutingSlotSubCount(cITSSlot *slot, uint8_t throwOnFail) override;
    // Slot 82, 0x543090 (ret 0x10): the `index`th name in the routing slot's catalog text (trimmed) into `name`; 1
    // when found. Otherwise 0, or throws 0x1b (no slot / not a routing slot), 0x5c (no catalog) or 0x5d (no such
    // name) when `throwOnFail`'s low byte is set.
    uint8_t GetSlotName(cITSSlot *slot, uint32_t index, cIGZString *name, uint8_t throwOnFail) override;
    // Slot 88, 0x534b60 (ret 0xc): loads the object's own interaction table `instance` (none for 0) from the private
    // (groupSource 0) or semi-global (1) behaviour file's group, notes it in data word 0x6b and, when it changed,
    // sends message 0xa3. True when it changed.
    bool LoadInteractionTable(uint8_t instance, uint8_t groupSource, uint32_t messageData) override;
    // Slot 112, 0x530a50 (ret 4): the object's claim label into `label`: the catalog's string 0x94 entry 1 when data
    // word 0x62 bit 0 is set; for a kind-0x13 object a fixed token chosen by attribute 0x3b. True when not empty.
    bool GetClaimLabel(cRZString *label) override;
    // Slot 210, 0x534180 (ret): when the owner data changed since it was last applied, applies it and sends message
    // 0x90 with the object id, the old value and the new.
    void ApplyOwnerDataChange() override;
    // Slot 237, 0x530f50 (ret 4): ends the current action after a tree error. With neither debug service nor testing
    // cheats the error text is cleared and the answer is 1; otherwise the answer is ShowErrorReport's (slot 342).
    // For `flag` 0 the tree sim is told (cEdithObject slot 40) and a pending error flag is cleared; when it had an
    // error code (and debugging is off), queued actions are tried again.
    uint8_t CancelAction(uint32_t flag) override;
    // Slot 241, 0x53d460 (ret 0x1c): RunTree (slot 240) of the owner's tree named `treeName`; 0 when it has none.
    uint8_t RunTreeByName(ifaces::TreeOwner *owner, uint32_t subjectId, const char *treeName, uint16_t *args,
                          uint32_t result, uint32_t flag, uint8_t keepTemps) override;
    // Slot 247, 0x530da0 (ret 0x18): pushes `treeOwner`'s tree `treeId` with `stackObject` as its stack object, after
    // the object table resets this object; then tells slot 345 (with `arg4`). False when the push failed.
    bool QueueTreeCallWithOwner(cTSObject *stackObject, uint16_t *args, ifaces::TreeOwner *treeOwner, uint32_t treeId,
                                uint32_t arg4, uint32_t flags) override;
    // Slot 248, 0x530cb0 (ret 0x14): as slot 247 with `stackObject`'s own tree owner; slot 345 is told even when the
    // push failed.
    bool QueueTreeCall(cTSObject *stackObject, uint16_t *args, uint32_t treeId, uint32_t arg4, uint32_t flags) override;
    // Slots 312 / 313, 0x52fbc0 / 0x53d770 (ret / ret 4): the inventory guid.
    uint32_t GetInventoryGuid() override;
    void SetInventoryGuid(uint32_t guid) override;
    // Slot 351, 0x52fd50 (ret 0xc): the index in the object's anim table 0x88 of `material` itself, else of the last
    // name holding model_ (less a _cres ending), _subset_ and material's _dirty / _clean / _lit / _unlit suffix; -1
    // when none.
    int32_t FindMaterialAnimIndex(cRZString *model, cRZString *subset, cRZString *material) override;

    // ---- src/ts/cTSObjectSlice8.cpp ----

    // 0x52cef0: the selector gives back its load reference (when the context has an object definition table) and the
    // object lets go of everything it holds, then the tree sim base (cEdithObject, 0x578cb0) goes.
    ~cTSObject() noexcept override;
    // 0x52d370 (ret 4): the deleting destructor; the storage (0x2f0 bytes) is freed when `flags` bit 0 is set.
    cTSObject *DeletingDestructor(uint32_t flags);
    // Slots 52 / 53, 0x52f9d0 / 0x52faa0 (ret): with data word 0x6a bit 0 and data tables, the int value of data table
    // 1's entry 1 / 2 when it has one; otherwise GetDefinitionField12 (slot 51).
    int32_t GetTableEntry1OrField12() override;
    int32_t GetTableEntry2OrField12() override;
    // Their shared body: data table 1's int value at `entry`, or GetDefinitionField12.
    int32_t OwnValueOrField12(int32_t entry);
    // Slot 163, 0x5469b0 (ret 8): the `index`th of the six corner bits set in the placement flags (slot 153), as the
    // tile edge it names (QuadrantEdgeCorners) at the object's tile and facing; (-1, -1, 0, -1, -1, 0) when none.
    float *GetPlacementSegmentA(float *out, int32_t index);
    // Slot 164, 0x544960 (ret 8): as slot 163, the corner's half-tile rectangle (QuadrantCornerRect).
    float *GetPlacementCornerRect(float *out, int32_t index);
    // Slot 165, 0x5468d0 (ret 8): as slot 163 over the placement corners (flags 0x100-0x800 set, 0x20 / 0x80 clear).
    float *GetPlacementSegmentB(float *out, int32_t index);
    // Slot 166, 0x542ed0 (ret 8): as slot 163 over the first CountAttribute67LowBits (slot 162) corner bits of
    // attribute 67 (slot 154).
    float *GetAttribute67SegmentA(float *out, int32_t index);
    // Slot 167, 0x5443c0 (ret 8): the `index`th of attribute 67's first four corner bits, as its half-tile rectangle.
    float *GetAttribute67CornerRect(float *out, int32_t index);
    // Slot 168, 0x5448c0 (ret 8): as slot 165, the placement corner's half-tile rectangle.
    float *GetPlacementCornerRectB(float *out, int32_t index);
    // Slot 169, 0x544450 (ret 8): the `index`th set bit of data word 0x45's low byte, as that footprint tile's
    // rectangle; (-1, -1, 0, -1, -1, 0) when none.
    float *GetFootprintTileRect(float *out, int32_t index);
    // Slot 188, 0x542fc0 (ret): initialized and standing on a tile inside the lot (world DB IsInside).
    uint8_t IsAvailable() override;
    // Slot 207, 0x5344d0 (ret): event 9 (NotifyObjectEvent, slot 238), then for a routing container the routing owner
    // event (NotifyRoutingOwnerEvent).
    void NotifyEvent9AndRoutingOwner() override;
    // Slot 209, 0x534540 (ret): when the owner id (data word 0x1d) changed since it was last applied, or for a kind-8
    // object with wall placement flags, applies it: the routing owner event for a routing container, else event 7
    // (when the object has entry tree 7) with the new id; then the placeable helpers are told (slot 322).
    void ApplyOwnerIdChange() override;
    // Slot 256, 0x52dc60 (ret 4): appends `slot` (counted) to the routing slots.
    void AppendRoutingSlot(cIGZUnknown *slot) override;
    // Slot 260, 0x57cfb0 (ret 4): the object's id, name, error, step count and every tree stack frame (top first: its
    // stack object, node text, node, tree, source file, prim state, params and locals) as text, each line written to
    // `sink` when there is one.
    void DumpTreeStack(cIGZOStream *sink) override;
    // Slot 290, 0x52d490 (ret 4): puts `entry`'s material on its subset of the model, keeps it as the subset's
    // override, records the matching material anim indexes in the string set, runs function-table entry 0x36 and
    // refreshes the render strategy. False for no entry or no model.
    bool ApplyMaterialOverride(cITSModelMaterialEntry *entry) override;

    // 0x544700 (ret 8): the half-tile rectangle (x0, y0, level, x1, y1, level) of a corner bit or placement corner
    // bit; all -1 (levels 0) for any other value.
    float *QuadrantCornerRect(float *out, uint32_t bit);
    // 0x5aea60 (ret): for an object with entry tree 7 whose routing owner pair changed (slot 229), event 7 with the
    // pair.
    void NotifyRoutingOwnerEvent();

    // ---- src/ts/cTSObjectSlice9.cpp ----

    // Slot 225, 0x5aacf0 (ret): an object with a cleanup tree (slot 346) that is initialized, its named links rebuilt
    // first when placement changed, is a routing container when it has a named pair.
    bool IsRoutingContainer() override;
    // Slot 229, 0x5aea00 (ret 8): the rooms of the two ends (FindNamedPairRooms) into `first` / `second`; true when
    // found and different from mRoutingOwnerPair, which then takes them.
    bool RefreshRoutingOwnerPair(uint16_t *first, uint16_t *second) override;
    // 0x5aec30 (ret): once placement was updated and the object is initialized, empties the named entries and pairs,
    // refills them (CollectNamedLinks, slot 347, on itself), resolves the pairs when there is more than one entry and
    // clears mPlacementUpdated.
    void RebuildNamedLinks();
    // 0x5ac760 (ret): each unresolved pair index takes the first entry whose name is the pair's name (the second end
    // never the first end's entry); then the pairs without two different indexes are erased.
    void ResolveNamedPairs();
    // 0x5ac4d0 (ret 8): after RebuildNamedLinks, the rooms (kind 2) both entries of each valid pair stand in. True with
    // the first two different rooms met, else when two rooms were met at all (then possibly the same one twice).
    bool FindNamedPairRooms(uint16_t *first, uint16_t *second);
    // 0x5ae240 (ret 8): whether the entry's object is in the object table and available (slot 188); then, when `out` is
    // given, the entry's position: its offset turned by the object's facing notch (attribute 1) added to the object's
    // cell position, on the object's level - 1.
    bool GetNamedEntryWorldPosition(const TSObjectNamedEntry *entry, nTSWorld::WorldPoint *out);

    // ---- src/ts/cTSObjectSlice10.cpp ----

    // 0x546360 (cdecl): sets or clears the faced flag (0x100 in attribute 8) of every object on tile (y, x, level),
    // set when the topmost object on one of the four side neighbours has slot flag 1A and faces back at the tile.
    // Objects whose flag changed and that have entry tree 0x19 get NotifyEvent9AndRoutingOwner when available.
    static void __cdecl UpdateNeighbourFacingFlags(ifaces::SimServiceC *service, int32_t y, int32_t x, int32_t level);
    // Slot 170, 0x543600 (ret 8): inside a placement change, sends the facing-changed message, turns the model and
    // stores the facing notch; what the object holds turns by the same notches, and an object with slot flag 1A
    // refreshes the tiles in front of its old and new facing. Then SetAvailablePlacement(0) and the notify.
    void SetFacing(int32_t *facing, uint32_t flag) override;
    // Slot 171, 0x5457f0 (ret 0xc): leaves any container, sends the moved message, moves the model and the fixed
    // position, stores the standing height; an available object is added to the world DB (rects, point or vertex).
    void SetPosition(nTSWorld::WorldPoint *position, float height, uint32_t flags) override;
    // Slot 172, 0x5454d0 (ret 4): the height offset; a shadow caster's is kept between the floor and the wall top.
    void SetHeightOffset(float height) override;
    // Slot 174, 0x5438e0 (ret 0xc): moves the object into `container`'s slot `slot`.
    void PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t flag) override;
    // Slot 175, 0x544a00 (ret 8): takes the object out of the world DB and its container (`partOnly`: only the world
    // part, without the placement change); `unplace` also unplaces the model.
    void RemoveFromContainerSlot(bool unplace, bool partOnly) override;
    // Slot 193, 0x5466a0 (ret 4): the partition flags (data word 5's low byte) of the tile the object stands on,
    // turned by its facing; event 6 when they changed. Only with `force` or tree 6.
    void SetAvailablePlacement(bool force) override;
    // Slot 194, 0x543e20 (ret 8): the snap message `code` from the object's strings, else its semi-global's.
    bool LookupSnapMessageByCode(uint32_t code, cRZAutoRefCount<cIGZString> *out) override;
    // Slot 197, 0x5456d0 (ret 0xc): the fixed position and level, the room (and room id) as owner; held objects follow.
    void SetFixedPosition(int32_t *fixed, uint32_t level, uint32_t flag) override;
    // Slot 263, 0x533d70 (ret 8): reads the object from its file (old portal saves through cTSOldPortalReader), its
    // data tables and its tree sim. True.
    bool ReadFromFileRef(cITSObjectFileRef *fileRef, int32_t version) override;
    // Slot 288, 0x53a560 (ret 0xc): rewrites the object's ids through `idMap` (inserting missing keys) and, with
    // `runTree`, tells "CT - Handle Object ID Change" about each change. True. The caller owns the map; a missing key's
    // node comes from operator new on both sides (the game's 0x824632 and our std::allocator share the CRT heap, as
    // cTSWantSimulator's map does), and the caller's map frees it.
    bool RemapObjectIds(std::map<int16_t, int16_t> *idMap, int16_t offset, bool runTree) override;
    // Slot 299, 0x52f4c0 (ret 8): the object's name: an owned object's after its owner (unless `skipOwner`), else the
    // data tables' name, else the catalog's.
    void GetNameInto(cIGZString *text, bool skipOwner) override;
    // Slot 300, 0x52f110 (ret 8): the description, as GetNameInto (the owner's first name); `withExtra` appends the
    // tables' extra line.
    void GetDescriptionInto(cIGZString *text, bool withExtra) override;

    // ---- src/ts/cTSObjectSlice11.cpp ----

    // Slot 3, 0x53ebf0 (ret 4): writes the object's state, tables, object arrays, string set, tree stack, use
    // counters, containment slots, model effects, material overrides and alarms to `stream`; true without stream error.
    bool Write(ifaces::cIGZOStream *stream) override;
    // Slot 4, 0x53b0b0 (ret 4): reads the object's versioned state from `stream`; true without stream error.
    bool Read(ifaces::cIGZIStream *stream) override;
    // Slot 286, 0x53a990 (ret 8): writes the object (Write), its data tables and (when `includeModel` is set) its
    // scene model state to `stream`; false if Write or the model write fails.
    bool WriteWithModel(cIGZOStream *stream, bool includeModel) override;
    // Slot 287, 0x53a430 (ret 0x10): reads the object (Read), records `(*idMap)[mData[0xb]] = old mObjectId`, reads
    // its data tables when `version >= 4` (marking them dirty) and (when `includeModel` is set) its scene model state;
    // false if Read or the model read fails.
    bool ReadWithModel(cIGZIStream *stream, std::map<int16_t, int16_t> *idMap, bool includeModel, int32_t version) override;

    // Private serialization helpers of Write / Read:
    // 0x53f220 (ret 4): writes mMaterialOverrides count and each entry's (model, subset, material) string triple.
    void WriteMaterialOverrides(cIGZOStream *stream);
    // 0x53c0a0 (ret 4): reads versioned position, level, id/flags, standing height, mObjectGroupId, companion id and
    // height offset.
    void ReadPositionData(cIGZIStream *stream);
    // 0x53c850 (ret 4): reads mSlots occupant ids (version >= 5), allocating missing cITSObjectSlot entries via GZCOM.
    void ReadSlots(cIGZIStream *stream);
    // 0x53c2f0 (ret 4): reads (model, subset, material) triples and resolves entries into mMaterialOverrides through
    // the material catalog.
    void ReadMaterialOverrides(cIGZIStream *stream);

    // ---- src/ts/cTSObjectSlice12.cpp ----

    // Slot 228, 0x5ae8d0 (ret 8): rebuilds named links and returns the partition room id of the entry matching
    // (objectId, slotIndex), or -1 when none is found or available.
    int32_t GetPortalIndex(uint32_t objectId, uint32_t portal) override;
    // Slot 230, 0x5adfd0 (ret 0x18): finds a valid named pair whose two entries stand in roomA and roomB (in either
    // order), writes their (objectId, slotIndex) pairs into the four out words, and returns true.
    bool FindNamedPairForRooms(uint16_t roomA, uint16_t roomB, uint16_t *outObjA, uint16_t *outSlotA,
                               uint16_t *outObjB, uint16_t *outSlotB) override;
    // Slot 231, 0x5adca0 (ret 4): for a seat+container routing slot whose slot 0 name matches a containment slot,
    // returns that containment slot's 1-based index; 0 otherwise.
    int16_t FindRoutingSlotIndex(cITSRoutingSlot *routingSlot) override;
    // Slot 347, 0x5ac9f0 (ret 4): collects routing-slot links (including the group sibling for kind 0xc) and
    // #IOPL1/#IOPL2 inter-object portal links into `target`.
    void CollectNamedLinks(cTSObject *target) override;
    // Slot 348, 0x5acfb0 (ret 4): collects seat and directional routing-slot named entries and pairs from `source`.
    void CollectRoutingSlotLinks(ifaces::cTSObject *source) override;
    // Slot 349, 0x5ae550 (ret 8): rebuilds named links and appends 1 or 2 directed TSRoomPortalLink edges per valid
    // cross-room named pair into `outLinks`.
    void AppendRoomPortalLinks(std::vector<TSRoomPortalLink> *outLinks, uint32_t portalOwnerId) override;

    // Private routing / named-link helpers of Slice 12:
    // 0x5aed30 (cdecl): maps a directional/vertical suffix (_n/_s/_e/_w/_nw/_ne/_sw/_se/_top/_bottom) to its opposite
    // in `out` and returns true; false when `name` has no such suffix.
    static bool __cdecl OppositeDirectionName(const cRZString *name, cRZString *out);
    // 0x5acab0 (ret 8): collects one #IOPL1 (isFirstLink=true) or #IOPL2 (false) inter-object portal link from `source`.
    void CollectLinkedObjectPortal(ifaces::cTSObject *source, bool isFirstLink);
    // 0x5adda0 (ret 8): returns the 1-based containment slot index on `object` whose slot 0 name equals `name`, or 0.
    int32_t FindContainmentSlotIndexByName(ifaces::cTSObject *object, const char *name);
    // 0x5aeb50 (ret 4): searches mNamedEntries backwards for an entry named `name`; returns its index or -1.
    int16_t FindNamedEntryIndex(const char *name);

    // ---- src/ts/cTSObjectSlice13a.cpp ----

    using RouteRequest = TSObjectRouteRequest;

    // Slot 186, 0x541890 (ret 0xc): searches tiles starting near `request`'s origin (spiral or alternating line) for a
    // valid placement position (and optional facing), writing `*outPosition` (and `*outFacing` when non-null). On
    // failure, restores attribute 0x2a and returns false.
    bool PlanRoute(const RouteRequest *request, nTSWorld::WorldPoint *outPosition, int32_t *outFacing) override;

    // Slot 204, 0x52e0f0 (ret 8): handles object removal notification or full object reset. Defers via mResetPending
    // when mCallDepth > 0; resizes owner tables and object arrays, validates slot/container/companion refs,
    // invokes HandleObjectReset (slot 334), and resets/re-places the object or runs entry tree 3 / main tree.
    void TryStartQueuedAction(ifaces::cTSObject *removedObject, uint32_t resetFlag) override;

    // Private helpers of Slice 13a:
    // 0x52c3d0 (cdecl): fills `[first, last)` with `static_cast<int16_t>(*value)`.
    static void __cdecl FillWordRange(int16_t *first, int16_t *last, const int32_t *value);
    // 0x47b8f0 (thiscall, ret 4): reallocates a TSObjectWordArray to exact capacity `*newCapacity` through
    // GZServiceAllocatorBase::AllocateShorts / FreeThroughAllocatorService.
    static void __fastcall ReallocateWordArrayExact(TSObjectWordArray *array, void *edx, const uint32_t *newCapacity);

    // ---- src/ts/cTSObjectSlice13b.cpp ----

    // Slot 342, 0x52a670 (ret 4): writes the object error log (ObjectError_<nbhd>_t<ticks>.txt), sends message
    // 0xe0bb1c7, shows the Object Error dialog (or reads -objecterror), and executes the chosen action (Trace/Cancel,
    // Reset, or Delete). Returns 0 when already inside ShowErrorReport (reentrancy guard ts2_rva_10dacf8), else 1.
    uint8_t ShowErrorReport(uint32_t mode) override;

    // Error-log writers and tagged-variant formatter of Slice 13b:
    // 0x527a30 (cdecl): dumps every object in GscObjectTable::GetObjectList() to `stream` (and full object details
    // plus inventories when `verbose` is true).
    static void __cdecl DumpLotObjects(cIGZOStream *stream, bool verbose);
    // 0x527bf0 (cdecl): dumps all properties in the settings property set (0x0ac1887e / 0x4bb0d269) to `stream`.
    static void __cdecl DumpCurrentCheats(cIGZOStream *stream);
    // 0x527e70 (cdecl): dumps all tables and formatted key/value entries of `tables` (no-op if null) to `stream`.
    static void __cdecl DumpDataTables(cITSDataTables *tables, cIGZOStream *stream);
    // 0x528170 (cdecl): dumps one interaction's name, index, tree id, object ids, and icon parameters to `stream`.
    static void __cdecl DumpInteraction(cITSInteraction *interaction, cIGZOStream *stream);
    // 0x528370 (cdecl): dumps global, lot, and (for kind-2 persons) family and personal inventories to `stream`.
    static void __cdecl DumpInventories(ifaces::cTSObject *object, cIGZOStream *stream);
    // 0x528510 (cdecl): dumps counted entries and singular tokens of `inventory` (no-op if null) to `stream`.
    static void __cdecl DumpInventory(cITSInventory *inventory, cIGZOStream *stream);
    // 0x528740 (cdecl): dumps person interactions/data/motives, contained slots, data words, attributes, semi-global
    // attributes, object arrays, temps, and object/neighbor data tables to `stream`.
    static void __cdecl DumpObjectDetails(ifaces::cTSObject *object, cIGZOStream *stream);
    // 0xb62d80 (__fastcall adapter for __thiscall ret 4): formats a DataTableValue (float/int/uint/bool/string) into `out` via Sprintf;
    // returns true for kinds 0..4, false for table or unknown kinds (leaving `out` unchanged).
    static bool __fastcall FormatDataTableValue(const DataTableValue *value, void *edx, cIGZString *out);

    // ---- src/ts/cTSObjectSlice13c.cpp ----

    // Slot 356, 0x5aad40 (ret): when available and without a pending route wait, registers this object's route links,
    // door portals/obstacles, and stair side obstacles through AddRouteObstaclesImpl.
    void AddRouteObstacles() override;
    // 0x5aad70 (ret): rebuilds named links and registers route links, portals, door portal side edges, and stair
    // side-rail obstacles with the cached route manager. Also tail-called by cEdithMTObject::vf356 (0x548500).
    void AddRouteObstaclesImpl();
    // 0x5adf10 (ret 8): whether `entry`'s object is in the object table and available; when `outFacing` is non-null,
    // writes `FacingPtrToNotch(&entry->mFacing) + object->GetAttribute(1)` (low 16 bits).
    bool GetNamedEntryWorldFacing(const TSObjectNamedEntry *entry, uint16_t *outFacing);
    // 0x5af7c0 (cdecl): portal/link blocked callback passed to cTSRouteManager::AddPortal / AddLink. Runs entry 0xf's
    // false tree on the searcher, writes `*outBlocked` (and `*outCost` from attribute 0x35 when non-null).
    static bool __cdecl PortalBlockedCallback(bool *outBlocked, float *outCost, uint32_t nearFirst, uint32_t nearSecond,
                                              uint32_t farFirst, uint32_t farSecond, const int16_t *searcherId);
    // 0x5af6b0 (cdecl): portal closed-sides callback passed to cTSRouteManager::AddPortal. Combines attribute 0x16
    // bits 0..1 of the two portal-side objects into `*outClosedSides`.
    static bool __cdecl PortalClosedCallback(uint32_t *outClosedSides, uint32_t side0First, uint32_t side0Second,
                                             uint32_t side1First, uint32_t side1Second, const int16_t *searcherId);

    // ---- Face-forwarding and folded shared_vf_* virtual overrides (unhooked; defined in cTSObjectAdapters.cpp) ----
    uint32_t AddRef() override;                                                        // slot 1 (0x52dc40->0x148fb0)
    uint32_t Release() override;                                                       // slot 2 (0x53cc60->0x1b94e9)
    cITSTreeSim *GetTreeSim() override;                                                // slot 6 (0x1c04e0)
    bool AddComponent(uint32_t id, cIEdithObjectAggregate *object) override;           // slot 8 (0x52ddc0->0x578d50)
    bool QueryComponent(uint32_t id, uint32_t iid, void **out) override;               // slot 9 (0x52ddd0->0x578e50)
    bool RemoveComponent(cIEdithObjectAggregate *object) override;                     // slot 10 (0x52de20->0x579290)
    bool RemoveComponentById(uint32_t id) override;                                    // slot 11 (0x52de10->0x579250)
    int16_t GetOwner2WordCount() override;                                             // slot 23 (0x4d9eb0)
    uint32_t GetUnidentified284() override;                                            // slot 57 (0x534030)
    ObjectRegistry *GetObjectModule() override;                                        // slot 63 (0x530460)
    uint32_t GetContainerSlotCount() override;                                         // slot 67 (0x533fd0)
    float *GetLeadTileOffset(float *out) override;                                     // slot 85 (0x1478d0)
    const cITSObject *GetObjectKeyConst() const override;                              // slot 95 (0x1413e0)
    cITSObject *GetObjectKey() override;                                               // slot 96 (0x1413e0)
    uint32_t UnidentifiedSlot105() override;                                           // slot 105 (0x6c6b0)
    const cITSRelationshipTable *GetRelationshipTable() const override;                // slot 108 (0x1d3da0)
    cITSRelationshipTable *GetUseCounters() override;                                  // slot 109 (0x1d3da0)
    bool SharesGroupWith(cITSObject *other) override;                                  // slot 176 (0x24b2c0)
    bool IsClosestTileForRoutingSlot(int32_t slotIndex) override;                      // slot 226 (0x148260)
    uint32_t GetUnidentified194() override;                                            // slot 277 (0x530770)
    cITSStringSet *GetStringSet() override;                                            // slot 278 (0x52fd40)
    const cITSObject *GetResolvedObjectConst() const override;                         // slot 279 (0x1413e0)
    cITSObject *GetResolvedObject() override;                                          // slot 280 (0x1413e0)
    bool HandleObjectReset(ifaces::cTSObject *removedObject) override;                 // slot 334 (0x18a7a0)
    void UnidentifiedSlot335() override;                                               // slot 335 (0x140fe0)
    void OnDetach() override;                                                          // slot 336 (0x140fe0)
    bool ShouldSkipReset(uint32_t flag) override;                                      // slot 337 (0x18a7a0)
    void UnidentifiedSlot338() override;                                               // slot 338 (0x140fe0)
    void UnidentifiedSlot339() override;                                               // slot 339 (0x140fe0)
    void UnidentifiedSlot341() override;                                               // slot 341 (0x140fe0)
    void UnidentifiedSlot345(cTSObject *stackObject, uint32_t arg) override;           // slot 345 (0x1b9a50)
    bool UnidentifiedSlot357() override;                                               // slot 357 (0x144910)

    // ---- External +0 virtual overrides and +4 cTSTreeSim / cEdithObject overrides ----
    void *GetFootprintRects(const float *position, const uint32_t *facingNotch) override; // slot 65 (0x5426a0)
    int32_t RunNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) override;    // +0 slot 246 / +4 slot 6 (0x53e560)
    void ExpandStringTokens(cIGZString *text, int16_t stackObjectId, ifaces::cTSTreeStackElem *frame,
                            int16_t *outPair, void **outPerson) override;                // slot 262 (0x535130)
    uint8_t RunPrimitive(void *frame, void *node, int32_t *result) override;             // slot 332 (0x534650)

    // +4 cITSTreeSim overrides (this = cTSObject + 4; compiler adjusts to cTSObject).
    uint16_t ReadOperand(uint32_t kind, uint32_t id, void *dest, void *floatDest, void *zeroed, uint32_t clearFlag,
                         uint32_t unused) override;                                      // +4 slot 7 (0x531700)
    uint8_t CallTree(ifaces::TreeOwner *owner, uint32_t stackObjectId, uint32_t treeId, uint32_t runObjectId,
                     uint32_t unidentified1c, uint16_t *args, uint32_t result,
                     uint32_t unidentifiedFlag) override;                                // +4 slot 15 (0x53d2d0)
    uint8_t RunToCompletion(uint32_t actor, uint32_t reportSuccess,
                            uint32_t announceStart) override;                            // +4 slot 36 (0x5315a0)

private:
    // Slots 299 / 300: definition field 0x2b is 1.
    bool IsOwnedByNeighbour();
    // Slots 299 / 300: `format` filled with the owner's name, else the catalog's unowned string.
    void FormatOwnedText(cIGZString *text, const cRZString &format, bool firstNameOnly);
    uint8_t AnySegmentMatches(const uint32_t *wanted, bool useSecondary);
    // The scene-graph helpers (cTSObjectSlice5.cpp): asks each for its `iid` face until `visit` says it is answered.
    template <typename Face, typename Visit> bool AskHelpers(uint32_t iid, Visit visit);
    template <typename Order> void TellPlaceableHelpers(Order order);
    void NotifyIfNotForwarding();
    // Private route-obstacle helpers (src/ts/cTSObjectSlice13c.cpp).
    struct PortalEndpoint;
    static uint32_t FindClosestPortal(const std::vector<PortalEndpoint> &endpoints, double refFirst, double refSecond);
    void RemoveDoorFootprintPortalEdges(cITSRouteManager *routeMgr, const RectBuffer &rects,
                                        const std::vector<PortalEndpoint> &endpoints, bool swapCenterAxes);
    void AddStairLandingObstacles(ifaces::cTSObject *landing, cITSRouteManager *routeMgr, uint16_t railMode,
                                  bool isTopLanding);

public:
    // Layout overlay for cTSObject (fields accessed by cTSObject*.cpp; verified by static_asserts below).
    // +0x000: cITSObject vtable pointer (0xdd2f0c)
    // +0x004: cEdithObject / cTSTreeSim base subobject (+0x004 vtable 0xdd34ac, +0x008 cRZUnknown 0xdd3578, +0x074 cIEdithObject 0xdd3594)
    int16_t mPlacementNesting;                       // +0x084: BeginPlacementChange/EndPlacementChange nesting count
    uint8_t mInitialized;                            // +0x086: set by InitializeObject (slot 198), tested by OnRunFinished
    uint8_t mPadAfterInitialized;                    // +0x087
    uint16_t *mOwnerTable1;                          // +0x088
    int16_t mOwnerTable1Count;                       // +0x08c
    uint8_t mPadAfterTable1[2];                      // +0x08e
    uint16_t *mOwnerTable2;                          // +0x090
    int16_t mOwnerTable2Count;                       // +0x094
    uint16_t mTemps[8];                              // +0x096: the eight temp words
    uint16_t mData[0x72];                            // +0x0a6: the 114 object data words (+0x0ae=[4], +0x0b6=[8], +0x0e0=[0x1d], +0x0f8=[0x29], +0x0fa=[0x2a], +0x0fc=[0x2b], +0x122=[0x3e], +0x14c=[0x53])
    uint8_t mPadAfterData[2];                        // +0x18a
    cITSStringSet *mStringSet;                       // +0x18c: counted; released by Detach (slot 200)
    uint32_t mInitFlags;                             // +0x190: argument of InitializeObject (bit 2 triggers reset/model load)
    // Only saved, by lots of version 0x8f on. UNKNOWN: what it was for; its one writer besides loading, slot 276
    // (0x53d980), has no caller found.
    uint32_t mUnidentified194;                       // +0x194
    // The object arrays (slots 265-275): word arrays, and per array the cursor word tree primitives step them with.
    std::vector<TSObjectWordArray> mObjectArrays;    // +0x198
    std::vector<int16_t> mObjectArrayCursors;        // +0x1a4
    uint8_t mInventoryEntry[16];                     // +0x1b0: remembered inventory entry
    cITSInventoryToken *mInventoryCursor;            // +0x1c0: counted; released by Detach (slot 200)
    ObjectRegistry *mObjectRegistry;                 // +0x1c4
    cITSRelationshipTable *mAttachment;              // +0x1c8: counted (cTSRelationshipTable)
    uint16_t mObjectId;                              // +0x1cc
    uint8_t mPadAfterId[2];                          // +0x1ce
    int32_t mPosition[2];                            // +0x1d0: 16.16 (x, y)
    uint32_t mLevel;                                 // +0x1d8: the level, sign-extended from a word
    // The owner id (data word 0x1d) the object was last updated for: ApplyOwnerIdChange (slot 209) copies it.
    int16_t mAppliedOwnerId;                         // +0x1dc
    uint16_t mDataWord7Snapshot;                     // +0x1de: SnapshotDataWord7 (slot 54)
    uint16_t mDataWord56Snapshot;                    // +0x1e0: SnapshotDataWord56 (slot 55)
    uint8_t mCastsShadow;                            // +0x1e2: SetCastsShadow / GetCastsShadow (slots 39 / 106)
    uint8_t mPadBeforeBaseFootprint;                 // +0x1e3
    FootprintCache mBaseFootprint;                   // +0x1e4: base footprint cache at (0, 0) / notch 0
    FootprintCache mFootprint;                       // +0x200: last requested snapped footprint cache
    float mStandingHeight;                           // +0x21c: GetStandingHeight (slot 44)
    float mPortalPointOffset;                        // +0x220: written by SetPortalPointOffset (slot 314), read by GetPortalPointOffset (slot 46)
    float mHeightOffset;                             // +0x224: GetHeightOffset (slot 45)
    float mExtentBottom;                             // +0x228: SetVerticalExtent (slot 173)
    float mExtentTop;                                // +0x22c: SetVerticalExtent (slot 173)
    uint32_t mStateFlags;                            // +0x230: read by GetStateFlags (slot 28), updated by SetLowStateFlags/HandleTreeError/ResumeTreeFrame
    uint16_t mSecondaryFlags;                        // +0x234: TestSecondaryFlags / SetSecondaryFlags (slots 29 / 30)
    uint8_t mPadBeforeDef[2];                        // +0x236
    ifaces::cITSObjectDefinition *mDefinition;       // +0x238
    // UNKNOWN: a counted object that only slots 60 / 59 touch; neither has a caller in src.
    cIGZUnknown *mUnidentified23C;                   // +0x23c
    cITSObjectSelector *mSelector;                   // +0x240
    // An interaction table of the object's own; GetInteractionTable (slot 87) prefers it to the selector's (0x530c70).
    // LoadInteractionTable (0x534b60) loads it.
    ifaces::cITSTreeTable *mInteractionTable;        // +0x244
    ServiceRefVector mSlots;                         // +0x248: containment slots (GetSlotCount)
    // The routing slots (GetRoutingSlotCount / GetRoutingSlot / AddRoutingSlot, slots 250-252), rebuilt with mSlots by
    // ReloadReferences (0x531320).
    ServiceRefVector mRoutingSlots;                  // +0x254
    ServiceRefVector mModelSlots;                    // +0x260: GetModelSlotCount / GetModelSlot (slots 253 / 254)
    // SaveAnimationTempState (slot 102) copies the temp words and the tree sim's next node here once;
    // RestoreAnimationTempState (slot 103) puts them back.
    uint16_t mSavedTemps[8];                         // +0x26c
    uint32_t mSavedNextNode;                         // +0x27c
    uint8_t mTempsSaved;                             // +0x280
    uint8_t mPadAfterTempsSaved[3];                  // +0x281
    // The id of the group the object belongs to (slot 58, 0x53d930; saved from version 0x74 on): -1 for none.
    uint32_t mObjectGroupId;                       // +0x284
    MaterialOverrideMap mMaterialOverrides;          // +0x288: slots 290-295
    uint8_t mWalkPending;                            // +0x290: SetWalkPending / IsWalkPending (slots 234 / 235)
    uint8_t mPlacementDirty;                         // +0x291
    uint8_t mRefreshingPlacement;                    // +0x292
    uint8_t mBaseFootprintBuilt;                     // +0x293: whether mBaseFootprint has been built
    uint32_t mOwnerData;                             // +0x294: SetOwner / GetOwnerData (slots 38 / 132)
    // The owner data the object was last updated for: ApplyOwnerDataChange (slot 210) copies mOwnerData here.
    uint32_t mAppliedOwnerData;                      // +0x298
    uint8_t mResetPending;                           // +0x29c: deferred TryStartQueuedAction when mCallDepth > 0
    uint8_t mLightingOverride;                       // +0x29d: SetLightingOverride / GetLightingOverride (slots 49 / 50)
    uint8_t mPadBeforeLightingValue[2];              // +0x29e
    uint32_t mLightingOverrideValue;                 // +0x2a0
    // The companion object (CreateCompanionObject, slot 353), by number; AdvancePhase forgets it once it is no longer a
    // valid target.
    uint16_t mCompanionObjectId;                     // +0x2a4
    uint8_t mPlacementUpdated;                       // +0x2a6: set by UpdateRoutingObstacles
    uint8_t mPadAfterPlacementUpdated;               // +0x2a7
    std::vector<TSObjectNamedEntry> mNamedEntries;   // +0x2a8
    std::vector<TSObjectNamedPair> mNamedPairs;      // +0x2b4
    // The rooms of the routing container's two ends as last reported (RefreshRoutingOwnerPair, slot 229).
    uint16_t mRoutingOwnerPair[2];                   // +0x2c0
    cITSDataTables *mDataTables;                     // +0x2c4: counted; GetDataTables / SetDataTables (slots 307 / 308)
    ifaces::cTSSimulator *mSimulator;                // +0x2c8: hands out alarm ids (NextLinkId)
    std::vector<TSObjectAlarm> mAlarms;              // +0x2cc: slots 301-306 (src/ts/cTSObjectAlarms.cpp)
    TSObjectEffectQueue mEffects;                    // +0x2d8: slots 281-283
    // UNKNOWN: a flag slots 213 / 214 (0x53d6e0, 0x52df50) set and read; their only callers are cEdithMTObject's own,
    // which pass them on to the lead tile.
    uint8_t mUnidentified2E8;                        // +0x2e8
    uint32_t mInventoryGuid;                         // +0x2ec: slots 312 / 313
};
static_assert(offsetof(cTSObject, mPlacementNesting) == 0x084, "cTSObject layout");
static_assert(offsetof(cTSObject, mInitialized) == 0x086, "cTSObject layout");
static_assert(offsetof(cTSObject, mOwnerTable1) == 0x088, "cTSObject layout");
static_assert(offsetof(cTSObject, mOwnerTable1Count) == 0x08c, "cTSObject layout");
static_assert(offsetof(cTSObject, mOwnerTable2) == 0x090, "cTSObject layout");
static_assert(offsetof(cTSObject, mOwnerTable2Count) == 0x094, "cTSObject layout");
static_assert(offsetof(cTSObject, mTemps) == 0x096, "cTSObject layout");
static_assert(offsetof(cTSObject, mData) == 0x0a6, "cTSObject layout");
static_assert(offsetof(cTSObject, mInitFlags) == 0x190, "cTSObject layout");
static_assert(offsetof(cTSObject, mUnidentified194) == 0x194, "cTSObject layout");
static_assert(offsetof(cTSObject, mObjectArrays) == 0x198, "cTSObject layout");
static_assert(offsetof(cTSObject, mObjectArrayCursors) == 0x1a4, "cTSObject layout");
static_assert(offsetof(cTSObject, mInventoryEntry) == 0x1b0, "cTSObject layout");
static_assert(offsetof(cTSObject, mObjectRegistry) == 0x1c4, "cTSObject layout");
static_assert(offsetof(cTSObject, mObjectId) == 0x1cc, "cTSObject layout");
static_assert(offsetof(cTSObject, mPosition) == 0x1d0, "cTSObject layout");
static_assert(offsetof(cTSObject, mLevel) == 0x1d8, "cTSObject layout");
static_assert(offsetof(cTSObject, mSlots) == 0x248, "cTSObject layout");
static_assert(offsetof(cTSObject, mRoutingSlots) == 0x254, "cTSObject layout");
static_assert(offsetof(cTSObject, mAppliedOwnerId) == 0x1dc, "cTSObject layout");
static_assert(offsetof(cTSObject, mExtentBottom) == 0x228, "cTSObject layout");
static_assert(offsetof(cTSObject, mExtentTop) == 0x22c, "cTSObject layout");
static_assert(offsetof(cTSObject, mMaterialOverrides) == 0x288, "cTSObject layout");
static_assert(offsetof(cTSObject, mWalkPending) == 0x290, "cTSObject layout");
static_assert(offsetof(cTSObject, mAppliedOwnerData) == 0x298, "cTSObject layout");
static_assert(offsetof(cTSObject, mInteractionTable) == 0x244, "cTSObject layout");
static_assert(offsetof(cTSObject, mModelSlots) == 0x260, "cTSObject layout");
static_assert(offsetof(cTSObject, mSavedTemps) == 0x26c, "cTSObject layout");
static_assert(offsetof(cTSObject, mSavedNextNode) == 0x27c, "cTSObject layout");
static_assert(offsetof(cTSObject, mTempsSaved) == 0x280, "cTSObject layout");
static_assert(offsetof(cTSObject, mDataWord7Snapshot) == 0x1de, "cTSObject layout");
static_assert(offsetof(cTSObject, mDataWord56Snapshot) == 0x1e0, "cTSObject layout");
static_assert(offsetof(cTSObject, mCastsShadow) == 0x1e2, "cTSObject layout");
static_assert(offsetof(cTSObject, mBaseFootprint) == 0x1e4, "cTSObject layout");
static_assert(offsetof(cTSObject, mFootprint) == 0x200, "cTSObject layout");
static_assert(offsetof(cTSObject, mStandingHeight) == 0x21c, "cTSObject layout");
static_assert(offsetof(cTSObject, mPortalPointOffset) == 0x220, "cTSObject layout");
static_assert(offsetof(cTSObject, mHeightOffset) == 0x224, "cTSObject layout");
static_assert(offsetof(cTSObject, mStateFlags) == 0x230, "cTSObject layout");
static_assert(offsetof(cTSObject, mSecondaryFlags) == 0x234, "cTSObject layout");
static_assert(offsetof(cTSObject, mDefinition) == 0x238, "cTSObject layout");
static_assert(offsetof(cTSObject, mUnidentified23C) == 0x23c, "cTSObject layout");
static_assert(offsetof(cTSObject, mSelector) == 0x240, "cTSObject layout");
static_assert(offsetof(cTSObject, mObjectGroupId) == 0x284, "cTSObject layout");
static_assert(offsetof(cTSObject, mPlacementDirty) == 0x291, "cTSObject layout");
static_assert(offsetof(cTSObject, mRefreshingPlacement) == 0x292, "cTSObject layout");
static_assert(offsetof(cTSObject, mBaseFootprintBuilt) == 0x293, "cTSObject layout");
static_assert(offsetof(cTSObject, mOwnerData) == 0x294, "cTSObject layout");
static_assert(offsetof(cTSObject, mResetPending) == 0x29c, "cTSObject layout");
static_assert(offsetof(cTSObject, mLightingOverride) == 0x29d, "cTSObject layout");
static_assert(offsetof(cTSObject, mLightingOverrideValue) == 0x2a0, "cTSObject layout");
static_assert(offsetof(cTSObject, mCompanionObjectId) == 0x2a4, "cTSObject layout");
static_assert(offsetof(cTSObject, mStringSet) == 0x18c, "cTSObject layout");
static_assert(offsetof(cTSObject, mInventoryCursor) == 0x1c0, "cTSObject layout");
static_assert(offsetof(cTSObject, mAttachment) == 0x1c8, "cTSObject layout");
static_assert(offsetof(cTSObject, mNamedEntries) == 0x2a8, "cTSObject layout");
static_assert(offsetof(cTSObject, mNamedPairs) == 0x2b4, "cTSObject layout");
static_assert(offsetof(cTSObject, mRoutingOwnerPair) == 0x2c0, "cTSObject layout");
static_assert(offsetof(cTSObject, mEffects) == 0x2d8, "cTSObject layout");
static_assert(offsetof(cTSObject, mPlacementUpdated) == 0x2a6, "cTSObject layout");
static_assert(offsetof(cTSObject, mDataTables) == 0x2c4, "cTSObject layout");
static_assert(offsetof(cTSObject, mSimulator) == 0x2c8, "cTSObject layout");
static_assert(offsetof(cTSObject, mAlarms) == 0x2cc, "cTSObject layout");
static_assert(offsetof(cTSObject, mUnidentified2E8) == 0x2e8, "cTSObject layout");
static_assert(offsetof(cTSObject, mInventoryGuid) == 0x2ec, "cTSObject layout");
static_assert(sizeof(cTSObject) == 0x2f0, "cTSObject layout");

// Qualified non-virtual __fastcall entry points for the hook tables (src/hook/tables/cTSObject.cpp and
// src/hook/tables/SimAnticsTreeSim.cpp). Never register a virtual member pointer with MemberAddress (vcall thunk).
struct cTSObjectAdapters {
    using Self = cTSObject;
    using SimFace = cEdithObject;
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    // +4 cTSTreeSim / cEdithObject overrides (this = cTSObject + 4).
    static uint8_t __fastcall CallTree(SimFace *face, void *, ifaces::TreeOwner *owner, uint32_t stackObjectId,
                                       uint32_t treeId, uint32_t runObjectId, uint32_t unidentified1c, uint16_t *args,
                                       uint32_t result, uint32_t unidentifiedFlag);
    static uint8_t __fastcall RunToCompletion(SimFace *face, void *, uint32_t actor, uint32_t reportSuccess,
                                              uint32_t announceStart);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream);
    static uint32_t __fastcall GetGZCLSID(Self *self, void *);
    static cIEdithObject *__fastcall GetEdithObject(Self *self, void *);
    static uint8_t __fastcall QueryModelInterface(Self *self, void *, uint32_t classId, uint32_t iid, void **out);
    static uint16_t __fastcall GetAttribute(Self *self, void *, uint32_t index);
    static void __fastcall SetAttribute(Self *self, void *, uint32_t index, uint32_t value);
    static int16_t __fastcall GetOwnerWord(Self *self, void *, uint32_t index);
    static void __fastcall SetOwnerWord(Self *self, void *, uint32_t index, uint32_t value);
    static int16_t __fastcall GetOwner2Word(Self *self, void *, uint32_t index);
    static void __fastcall SetOwner2Word(Self *self, void *, uint32_t index, uint32_t value);
    static int16_t __fastcall GetArgument(Self *self, void *, uint32_t index);
    static void __fastcall SetArgument(Self *self, void *, uint32_t index, uint32_t value);
    static int16_t __fastcall GetOwnerWordCount(Self *self, void *);
    static void __fastcall SetOwnerWordCount(Self *self, void *, uint32_t count);
    static void __fastcall SetOwner2WordCount(Self *self, void *, uint32_t count);
    static uint8_t __fastcall TestFlags(Self *self, void *, uint32_t mask);
    static void __fastcall SetFlags(Self *self, void *, uint32_t mask, uint8_t on);
    static void __fastcall SetStateFlags(Self *self, void *, uint32_t flags);
    static uint32_t __fastcall GetStateFlags(Self *self, void *);
    static uint8_t __fastcall TestSecondaryFlags(Self *self, void *, uint32_t mask);
    static void __fastcall SetSecondaryFlags(Self *self, void *, uint32_t mask, uint8_t on);
    static uint32_t __fastcall SetLowStateFlags(Self *self, void *, uint32_t flags);
    static uint32_t __fastcall GetLowStateFlags(Self *self, void *);
    static int32_t *__fastcall GetFixedPosition(Self *self, void *);
    static void __fastcall CopyFixedPosition(Self *self, void *, int32_t *out);
    static int32_t *__fastcall GetFixedPositionCopy(Self *self, void *, int32_t *out);
    static int16_t __fastcall GetCategory(Self *self, void *);
    static uint32_t __fastcall SetLevel(Self *self, void *, uint32_t level);
    static void __fastcall SetOwner(Self *self, void *, uint32_t ownerId, uint32_t ownerData, uint8_t propagate);
    static void __fastcall SetCastsShadow(Self *self, void *, uint8_t casts);
    static float *__fastcall GetPlacedPosition(Self *self, void *, float *out);
    static float *__fastcall GetWorldPosition(Self *self, void *, float *out);
    static float *__fastcall GetDefinitionKey(Self *self, void *, float *out);
    static int32_t __fastcall GetFacingNotch(Self *self, void *);
    static float __fastcall GetStandingHeight(Self *self, void *);
    static float __fastcall GetHeightOffset(Self *self, void *);
    static float __fastcall GetPortalPointOffset(Self *self, void *);
    static uint16_t __fastcall GetObjectId(Self *self, void *);
    static void __fastcall SetObjectId(Self *self, void *, uint32_t id);
    static void __fastcall SetLightingOverride(Self *self, void *, uint8_t enabled, uint32_t value);
    static uint8_t __fastcall GetLightingOverride(Self *self, void *, uint32_t *out);
    static int32_t __fastcall GetDefinitionField12(Self *self, void *);
    static int32_t __fastcall GetTableEntry1OrField12(Self *self, void *);
    static int32_t __fastcall GetTableEntry2OrField12(Self *self, void *);
    static uint16_t __fastcall SnapshotDataWord7(Self *self, void *);
    static uint16_t __fastcall SnapshotDataWord56(Self *self, void *);
    static void __fastcall NotifyStateChanged(Self *self, void *);
    static void __fastcall SetUnidentified284(Self *self, void *, uint32_t value);
    static cIGZUnknown *__fastcall GetUnidentified23C(Self *self, void *);
    static void __fastcall SetUnidentified23C(Self *self, void *, cIGZUnknown *object);
    static cITSObjectSelector *__fastcall GetObjectInfo(Self *self, void *);
    static void __fastcall SetObjectInfo(Self *self, void *, cITSObjectSelector *selector);
    static ifaces::cITSObjectDefinition *__fastcall GetAttributeTable(Self *self, void *);
    static uint32_t __fastcall GetSlotCount(Self *self, void *);
    static void *__fastcall GetSlot(Self *self, void *, int32_t index);
    static ifaces::cTSObject *__fastcall GetSlotObject(Self *self, void *, int32_t index);
    static float __fastcall GetSlotStackHeight(Self *self, void *, int32_t slot);
    static ifaces::cTSObject *__fastcall GetLinkedObject(Self *self, void *);
    static uint8_t __fastcall HasLinkedObject(Self *self, void *);
    static int16_t __fastcall GetContainerId(Self *self, void *);
    static int16_t __fastcall GetContainerSlot(Self *self, void *);
    static float *__fastcall GetSlotOffset(Self *self, void *, float *out, uint32_t index);
    static float *__fastcall GetRoutingSlotOffset(Self *self, void *, float *out, uint32_t index, float radius);
    static float *__fastcall GetTargetSlotOffset(Self *self, void *, float *out, uint32_t index);
    static float *__fastcall GetSlotPosition(Self *self, void *, float *out, uint32_t index);
    static float *__fastcall GetBonePosition(Self *self, void *, float *out, uint32_t index, float radius);
    static float *__fastcall GetModelSlotPosition(Self *self, void *, float *out, uint32_t index);
    static uint32_t __fastcall GetRoutingSlotSubCount(Self *self, void *, cITSSlot *slot, uint8_t throwOnFail);
    static uint8_t __fastcall GetSlotName(Self *self, void *, cITSSlot *slot, uint32_t index, cIGZString *name, uint8_t throwOnFail);
    static float *__fastcall GetSlotWorldOffset(Self *self, void *, float *out, cITSSlot *slot, int32_t index, float radius);
    static int32_t __fastcall GetSlotFacing(Self *self, void *, cITSSlot *slot, uint32_t index);
    static float *__fastcall GetGroundPosition(Self *self, void *, float *out);
    static ifaces::cITSTreeTable *__fastcall GetInteractionTable(Self *self, void *, bool notify);
    static bool __fastcall LoadInteractionTable(Self *self, void *, uint8_t instance, uint8_t groupSource, uint32_t messageData);
    static cITSBehavior *__fastcall GetTreeOwner(Self *self, void *);
    static cITSObjectFileRef *__fastcall GetSourceFileRef(Self *self, void *);
    static ifaces::cIEdithObjectFunctionTable *__fastcall GetFunctionTable(Self *self, void *);
    static const char *__fastcall GetName(Self *self, void *);
    static uint32_t __fastcall GetEntryTreeId(Self *self, void *, uint32_t entry);
    static uint32_t __fastcall GetEntryFalseTreeId(Self *self, void *, uint32_t entry);
    static int32_t __fastcall GetMasterDefinitionField3D(Self *self, void *);
    static int32_t __fastcall ObjectKind(Self *self, void *);
    static bool __fastcall IsKind8Or9(Self *self, void *);
    static bool __fastcall HasFlag0OrAttribute28Bit12(Self *self, void *);
    static uint8_t *__fastcall GetTileBytes(Self *self, void *, uint8_t *out);
    static void __fastcall SaveAnimationTempState(Self *self, void *);
    static void __fastcall RestoreAnimationTempState(Self *self, void *);
    static uint8_t __fastcall ForwardsPrimitives(Self *self, void *);
    static uint8_t __fastcall GetCastsShadow(Self *self, void *);
    static bool __fastcall UnidentifiedSlot107(Self *self, void *);
    static int32_t __fastcall GetScaledAttribute29Or69(Self *self, void *);
    static int32_t __fastcall GetAttribute29Or69(Self *self, void *);
    static bool __fastcall GetClaimLabel(Self *self, void *, cRZString *label);
    static uint16_t __fastcall GetRugMaterialKind(Self *self, void *);
    static bool __fastcall HasAutonomousInteractions(Self *self, void *);
    static int32_t __fastcall GetDefinitionField45(Self *self, void *);
    static bool __fastcall IsKind5Object(Self *self, void *);
    static bool __fastcall ShouldDeleteOnLotReset(Self *self, void *);
    static bool __fastcall HasDefinitionFields27Or28Or45(Self *self, void *);
    static uint32_t __fastcall HasStateFlags14(Self *self, void *);
    static bool __fastcall IsKind9OrAttributeFlag400(Self *self, void *);
    static uint32_t __fastcall HasActiveAnimationState(Self *self, void *);
    static bool __fastcall IsKind2Object(Self *self, void *);
    static bool __fastcall HasSlotFlag1A(Self *self, void *);
    static uint32_t __fastcall IsSlotBlocked1B(Self *self, void *);
    static uint32_t __fastcall IsMultiSlotSeat(Self *self, void *);
    static bool __fastcall HasPostTransform(Self *self, void *);
    static uint32_t __fastcall HasPlacementQuadFlags(Self *self, void *);
    static float __fastcall GetDistanceScale(Self *self, void *, ifaces::cTSObject *other, float levelHeight);
    static bool __fastcall IsAttribute8Bit5Set(Self *self, void *);
    static bool __fastcall HasAttribute3C(Self *self, void *);
    static uint16_t __fastcall GetOwnerId(Self *self, void *);
    static uint32_t __fastcall GetOwnerData(Self *self, void *);
    static bool __fastcall HasAttributeF(Self *self, void *);
    static bool __fastcall HasPositiveAttribute27(Self *self, void *);
    static bool __fastcall IsAttribute8Bit9Set(Self *self, void *);
    static bool __fastcall IsAttribute28Bit5Set(Self *self, void *);
    static bool __fastcall IsAttribute8Bit11Set(Self *self, void *);
    static bool __fastcall NotifiesWorldOnUnplace(Self *self, void *);
    static bool __fastcall IsAttribute8Bit12Set(Self *self, void *);
    static bool __fastcall IsAttribute8Bit13Set(Self *self, void *);
    static bool __fastcall IsAttribute28Bit11Set(Self *self, void *);
    static bool __fastcall IsAttribute28Bit10Set(Self *self, void *);
    static bool __fastcall IsAttribute28Bit9Set(Self *self, void *);
    static bool __fastcall UnidentifiedSlot144(Self *self, void *);
    static bool __fastcall HasSiteFlag12(Self *self, void *);
    static bool __fastcall LacksSiteFlag12(Self *self, void *);
    static bool __fastcall IsAttribute28Bit6Set(Self *self, void *);
    static bool __fastcall IsAttribute28Bit8Set(Self *self, void *);
    static bool __fastcall IsAttribute62Bit2Set(Self *self, void *);
    static bool __fastcall IsAttribute62Bit4Set(Self *self, void *);
    static bool __fastcall IsAttribute62Bit5Set(Self *self, void *);
    static uint16_t __fastcall GetFlagsWord(Self *self, void *);
    static uint16_t __fastcall GetPlacementFlags(Self *self, void *);
    static uint16_t __fastcall GetAttribute67(Self *self, void *);
    static bool __fastcall IsSnowExemptFlag(Self *self, void *);
    static bool __fastcall HasPlacementFlag12(Self *self, void *);
    static uint8_t __fastcall MatchesPlacementSegmentA(Self *self, void *, const uint32_t *segment);
    static uint8_t __fastcall MatchesPlacementSegmentB(Self *self, void *, const uint32_t *segment);
    static int32_t __fastcall CountPlacementCorners(Self *self, void *);
    static int32_t __fastcall CountPlacementSegmentsB(Self *self, void *);
    static int32_t __fastcall GetFootprintTileCount(Self *self, void *);
    static int32_t __fastcall CountAttribute67LowBits(Self *self, void *);
    static float *__fastcall GetPlacementSegmentA(Self *self, void *, float *out, int32_t index);
    static float *__fastcall GetPlacementCornerRect(Self *self, void *, float *out, int32_t index);
    static float *__fastcall GetPlacementSegmentB(Self *self, void *, float *out, int32_t index);
    static float *__fastcall GetAttribute67SegmentA(Self *self, void *, float *out, int32_t index);
    static float *__fastcall GetAttribute67CornerRect(Self *self, void *, float *out, int32_t index);
    static float *__fastcall GetPlacementCornerRectB(Self *self, void *, float *out, int32_t index);
    static float *__fastcall GetFootprintTileRect(Self *self, void *, float *out, int32_t index);
    static void __fastcall SetFacing(Self *self, void *, int32_t *facing, uint32_t flag);
    static void __fastcall SetPosition(Self *self, void *, nTSWorld::WorldPoint *position, float height, uint32_t flags);
    static void __fastcall SetHeightOffset(Self *self, void *, float height);
    static void __fastcall SetVerticalExtent(Self *self, void *, float bottom, float top);
    static void __fastcall PutInContainerSlot(Self *self, void *, ifaces::cTSObject *container, int32_t slot, uint32_t flag);
    static void __fastcall RemoveFromContainerSlot(Self *self, void *, bool unplace, bool partOnly);
    static void __fastcall SetFacingAndNotify(Self *self, void *, uint32_t facing);
    static void __fastcall NoteWorldPosition(Self *self, void *, uint32_t position, float value);
    static void __fastcall PlaceInContainerSlot(Self *self, void *, ifaces::cTSObject *container, int32_t slot);
    static void __fastcall NotifyEvent12(Self *self, void *);
    static void __fastcall NotifyEvent50(Self *self, void *);
    static uint8_t __fastcall GetSpatialFootprint(Self *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6);
    static uint32_t __fastcall GetTileFootprintRects(Self *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5);
    static float __fastcall GetModelLuminance(Self *self, void *, uint32_t key);
    static float __fastcall GetModelSampleLuminance(Self *self, void *, int16_t index);
    static bool __fastcall PlanRoute(Self *self, void *, const TSObjectRouteRequest *request, nTSWorld::WorldPoint *outPosition, int32_t *outFacing);
    static void __fastcall GetCellPosition(Self *self, void *, int32_t *cellXY, int32_t *level, ifaces::cTSObject **container, int16_t *containerSlot, uint8_t *available);
    static uint8_t __fastcall IsAvailable(Self *self, void *);
    static bool __fastcall UnidentifiedSlot189(Self *self, void *);
    static uint8_t __fastcall IsBusy(Self *self, void *, bool includeQueued);
    static bool __fastcall IsKind8Or9B(Self *self, void *);
    static bool __fastcall HasTree6(Self *self, void *);
    static void __fastcall SetAvailablePlacement(Self *self, void *, bool force);
    static bool __fastcall LookupSnapMessageByCode(Self *self, void *, uint32_t code, cRZAutoRefCount<cIGZString> *out);
    static uint8_t __fastcall CollectSelectedTargets(Self *self, void *, void **target);
    static bool __fastcall IsIdle(Self *self, void *);
    static void __fastcall SetFixedPosition(Self *self, void *, int32_t *fixed, uint32_t level, uint32_t flag);
    static void __fastcall InitializeObject(Self *self, void *, uint32_t argument);
    static void __fastcall LoadOrQueueModel(Self *self, void *);
    static void __fastcall Detach(Self *self, void *);
    static void __fastcall ResetObjectData(Self *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d);
    static void __fastcall AdvancePhase(Self *self, void *, int32_t phase, const void *eventArgs);
    static void __fastcall UnidentifiedSlot203(Self *self, void *);
    static void __fastcall TryStartQueuedAction(Self *self, void *, ifaces::cTSObject *removedObject, uint32_t resetFlag);
    static void __fastcall RestartMainTree(Self *self, void *);
    static void __fastcall NotifyEvent49AndRemoveCompanion(Self *self, void *);
    static void __fastcall NotifyEvent9AndRoutingOwner(Self *self, void *);
    static void __fastcall NotifyTransformChanged(Self *self, void *);
    static void __fastcall ApplyOwnerIdChange(Self *self, void *);
    static void __fastcall ApplyOwnerDataChange(Self *self, void *);
    static uint32_t __fastcall NotifyObjectEventA(Self *self, void *);
    static uint32_t __fastcall NotifyObjectEventB(Self *self, void *);
    static void __fastcall SetUnidentified2E8(Self *self, void *, uint32_t a);
    static uint32_t __fastcall GetUnidentified2E8(Self *self, void *);
    static void __fastcall BeginPlacementChange(Self *self, void *);
    static void __fastcall EndPlacementChange(Self *self, void *);
    static void __fastcall UnplaceFootprintIfPlaced(Self *self, void *);
    static void __fastcall ApplyPlacementChange(Self *self, void *);
    static uint32_t __fastcall HasPendingRouteWait(Self *self, void *);
    static uint8_t __fastcall NeedsRouteUpdate(Self *self, void *);
    static void __fastcall MarkPlacementDirty(Self *self, void *);
    static void __fastcall SetBaseFootprintBuilt(Self *self, void *, uint32_t built);
    static void __fastcall UpdateRoutingObstacles(Self *self, void *);
    static void __fastcall SetGraphicState(Self *self, void *, uint32_t state);
    static bool __fastcall IsRoutingContainer(Self *self, void *);
    static int32_t __fastcall GetKindRank(Self *self, void *);
    static int32_t __fastcall GetPortalIndex(Self *self, void *, uint32_t objectId, uint32_t portal);
    static bool __fastcall RefreshRoutingOwnerPair(Self *self, void *, uint16_t *first, uint16_t *second);
    static bool __fastcall FindNamedPairForRooms(Self *self, void *, uint16_t roomA, uint16_t roomB, uint16_t *outObjA, uint16_t *outSlotA, uint16_t *outObjB, uint16_t *outSlotB);
    static int16_t __fastcall FindRoutingSlotIndex(Self *self, void *, cITSRoutingSlot *routingSlot);
    static uint32_t __fastcall UnidentifiedSlot232(Self *self, void *, uint32_t arg);
    static void __fastcall FinishReset(Self *self, void *);
    static void __fastcall SetWalkPending(Self *self, void *, uint8_t pending);
    static uint8_t __fastcall IsWalkPending(Self *self, void *);
    static uint8_t __fastcall RunObjectToCompletion(Self *self, void *, uint32_t actor, uint32_t reportSuccess, uint32_t announceStart);
    static uint8_t __fastcall CancelAction(Self *self, void *, uint32_t flag);
    static uint8_t __fastcall NotifyObjectEvent(Self *self, void *, uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag, bool keepTemps);
    static void __fastcall ReportAnimError(Self *self, void *, const char *message, bool flag);
    static uint8_t __fastcall RunTree(Self *self, void *, ifaces::TreeOwner *owner, uint32_t subjectId, uint32_t treeId, uint16_t *args, uint32_t result, uint32_t flag, uint8_t keepTemps);
    static uint8_t __fastcall RunTreeByName(Self *self, void *, ifaces::TreeOwner *owner, uint32_t subjectId, const char *treeName, uint16_t *args, uint32_t result, uint32_t flag, uint8_t keepTemps);
    static bool __fastcall HasFalseTree(Self *self, void *, uint32_t index);
    static uint8_t __fastcall NotifyObjectFalseEvent(Self *self, void *, uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag, bool keepTemps);
    static void __fastcall SendObjectEvent(Self *self, void *, uint32_t event, bool runOwnTree, bool propagate, uint32_t argument);
    static uint32_t __fastcall HandleError(Self *self, void *, uint32_t code);
    static int32_t __fastcall RunNode(Self *self, void *, cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node);
    static bool __fastcall QueueTreeCallWithOwner(Self *self, void *, cTSObject *stackObject, uint16_t *args, ifaces::TreeOwner *treeOwner, uint32_t treeId, uint32_t arg4, uint32_t flags);
    static bool __fastcall QueueTreeCall(Self *self, void *, cTSObject *stackObject, uint16_t *args, uint32_t treeId, uint32_t arg4, uint32_t flags);
    static uint32_t __fastcall ResumeFrame(Self *self, void *, cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node);
    static uint32_t __fastcall GetRoutingSlotCount(Self *self, void *);
    static void *__fastcall GetRoutingSlot(Self *self, void *, int32_t index);
    static void __fastcall AddRoutingSlot(Self *self, void *, int32_t index, cIGZUnknown *slot);
    static uint32_t __fastcall GetModelSlotCount(Self *self, void *);
    static void *__fastcall GetModelSlot(Self *self, void *, int32_t index);
    static void __fastcall SetModelSlot(Self *self, void *, int32_t index, cIGZUnknown *slot);
    static void __fastcall AppendRoutingSlot(Self *self, void *, cIGZUnknown *slot);
    static void __fastcall StampCreationDate(Self *self, void *);
    static void __fastcall PrepareNeedStep(Self *self, void *);
    static void __fastcall DecayNeedStep(Self *self, void *);
    static void __fastcall DumpTreeStack(Self *self, void *, cIGZOStream *sink);
    static void __fastcall FormatTreeError(Self *self, void *, cIGZString *out);
    static bool __fastcall ReadFromFileRef(Self *self, void *, cITSObjectFileRef *fileRef, int32_t version);
    static bool __fastcall SaveToFileRef(Self *self, void *, cITSObjectFileRef *fileRef);
    static TSObjectWordArray *__fastcall GetCinematicTarget(Self *self, void *, int16_t array);
    static int32_t __fastcall GetCinematicTargetCount(Self *self, void *);
    static int16_t *__fastcall GetObjectArrayElementPtr(Self *self, void *, int16_t array, int16_t element);
    static int16_t __fastcall GetObjectArrayElement(Self *self, void *, int16_t array, int16_t element);
    static int16_t *__fastcall GetObjectArrayCursorPtr(Self *self, void *, int16_t array);
    static void __fastcall SetObjectArrayCursor(Self *self, void *, int16_t array, int16_t cursor);
    static int16_t *__fastcall GetObjectArrayCursorElementPtr(Self *self, void *, int16_t array);
    static void __fastcall SetObjectArrayCursorElement(Self *self, void *, int16_t array, int16_t value);
    static int16_t __fastcall GetObjectArraySize(Self *self, void *, int16_t array);
    static int16_t __fastcall GetObjectArrayCursor(Self *self, void *, int16_t array);
    static void __fastcall SetObjectArrayElement(Self *self, void *, int16_t array, int16_t element, int16_t value);
    static void __fastcall SetUnidentified194(Self *self, void *, uint32_t a);
    static void __fastcall QueueTimedEffect(Self *self, void *, int32_t kind, cITSVisualEffect *effect, int32_t priority, int32_t duration, nGZSceneGraph::cITSEffectsExtension *manager);
    static void __fastcall ClearEffectQueue(Self *self, void *);
    static void __fastcall UpdateEffectQueue(Self *self, void *);
    static uint8_t __fastcall CollectSubtreeObjectIds(Self *self, void *, std::vector<uint16_t> *ids, uint32_t skipOwnTree, const char *name, uint32_t d, uint32_t e, uint32_t skipChildren);
    static void __fastcall AddModelSkinTextureKeys(Self *self, void *, void *sink);
    static bool __fastcall WriteWithModel(Self *self, void *, cIGZOStream *stream, bool includeModel);
    static bool __fastcall ReadWithModel(Self *self, void *, cIGZIStream *stream, std::map<int16_t, int16_t> *idMap, bool includeModel, int32_t version);
    static bool __fastcall RemapObjectIds(Self *self, void *, std::map<int16_t, int16_t> *idMap, int16_t offset, bool runTree);
    static uint8_t *__fastcall GetInventoryEntry(Self *self, void *);
    static bool __fastcall ApplyMaterialOverride(Self *self, void *, cITSModelMaterialEntry *entry);
    static uint32_t __fastcall GetMaterialOverrideCount(Self *self, void *);
    static cITSModelMaterialEntry *__fastcall GetMaterialOverride(Self *self, void *, cIGZString *name);
    static cITSModelMaterialEntry *__fastcall GetMaterialOverrideAt(Self *self, void *, uint32_t index);
    static bool __fastcall CopyMaterialOverridesFrom(Self *self, void *, ifaces::cTSObject *other);
    static bool __fastcall HasMaterialOverrideFor(Self *self, void *, cITSModelMaterialEntry *entry);
    static void __fastcall SetPhaseState(Self *self, void *, uint32_t state);
    static bool __fastcall IsPersonOrHasField2B(Self *self, void *);
    static void __fastcall WriteNameInto(Self *self, void *, void *text);
    static void __fastcall GetNameInto(Self *self, void *, cIGZString *text, bool skipOwner);
    static void __fastcall GetDescriptionInto(Self *self, void *, cIGZString *text, bool withExtra);
    static uint32_t __fastcall AddAlarm(Self *self, void *, int32_t interval, uint32_t treeId, uint32_t flags, uint32_t subjectId, int32_t argCount, const int16_t *args);
    static bool __fastcall UpdateAlarm(Self *self, void *, int32_t interval, uint32_t treeId, uint32_t flags, uint32_t id);
    static bool __fastcall RemoveAlarm(Self *self, void *, uint32_t id);
    static void __fastcall TickAlarms(Self *self, void *);
    static bool __fastcall WriteAlarms(Self *self, void *, cIGZOStream *stream);
    static bool __fastcall ReadAlarms(Self *self, void *, cIGZIStream *stream);
    static cITSDataTables *__fastcall GetDataTables(Self *self, void *);
    static void __fastcall SetDataTables(Self *self, void *, cITSDataTables *tables);
    static bool __fastcall IsKind8WithPlacementFlags50(Self *self, void *);
    static bool __fastcall AllowsQuarterTilePlacement(Self *self, void *);
    static bool __fastcall QueryEdithInterface(Self *self, void *, uint32_t iid, void **out);
    static uint32_t __fastcall GetInventoryGuid(Self *self, void *);
    static void __fastcall SetInventoryGuid(Self *self, void *, uint32_t guid);
    static void __fastcall SetPortalPointOffset(Self *self, void *, float offset);
    static uint32_t __fastcall QueryNodePositionInto(Self *self, void *, uint32_t out, uint32_t a2, float a3);
    static uint32_t __fastcall QueryNodeFacingNotch(Self *self, void *, uint32_t a);
    static void __fastcall RunEntryTreeOf(Self *self, void *, ifaces::cTSObject *other, uint16_t *args);
    static void __fastcall SetModelFacing(Self *self, void *, const int32_t *facing, uint32_t unused);
    static void __fastcall MoveModelTo(Self *self, void *, const float *point, float height, uint32_t unused);
    static void __fastcall PutModelInContainerSlot(Self *self, void *, ifaces::cTSObject *container, int32_t slot, uint32_t unused);
    static void __fastcall UnplaceModel(Self *self, void *);
    static void __fastcall NotifyPlaceablesOwnerChanged(Self *self, void *);
    static bool __fastcall GetModelFacing(Self *self, void *, int32_t *out);
    static nTSSG::cISpatialDataSource::cPosition *__fastcall QueryNodePosition(Self *self, void *, nTSSG::cISpatialDataSource::cPosition *out, uint32_t a2, float a3);
    static uint32_t __fastcall QuerySpatialFacingNotch(Self *self, void *, uint32_t a);
    static bool __fastcall ModelHasPostTransform(Self *self, void *);
    static bool __fastcall QuerySpatialPosition(Self *self, void *, float *out);
    static uint32_t __fastcall HasPlacementWallFlags(Self *self, void *);
    static void __fastcall NegateSecondRoutingSlotRadius(Self *self, void *);
    static void __fastcall PlaceFootprintRects(Self *self, void *);
    static uint8_t __fastcall UnplaceFootprintRects(Self *self, void *);
    static void __fastcall AfterPrimitive(Self *self, void *);
    static void __fastcall OnPhaseAdvance(Self *self, void *, uint32_t phase);
    static uint8_t __fastcall ShowErrorReport(Self *self, void *, uint32_t mode);
    static void __fastcall OnRunFinished(Self *self, void *, uint32_t actor, uint32_t succeeded);
    static void __fastcall NotifyDataWord7Changed(Self *self, void *);
    static uint32_t __fastcall HasCleanupTree(Self *self, void *);
    static void __fastcall CollectNamedLinks(Self *self, void *, cTSObject *target);
    static void __fastcall CollectRoutingSlotLinks(Self *self, void *, ifaces::cTSObject *source);
    static void __fastcall AppendRoomPortalLinks(Self *self, void *, std::vector<TSRoomPortalLink> *outLinks, uint32_t portalOwnerId);
    static void __fastcall SetDefaultDataWords(Self *self, void *);
    static int32_t __fastcall FindMaterialAnimIndex(Self *self, void *, cRZString *model, cRZString *subset, cRZString *material);
    static uint32_t __fastcall GetDefaultRoomWeight(Self *self, void *);
    static void __fastcall CreateCompanionObject(Self *self, void *);
    static void __fastcall RemoveCompanionObject(Self *self, void *);
    static void __fastcall UpdateCompanionObject(Self *self, void *);
    static void __fastcall AddRouteObstacles(Self *self, void *);
    static void *__fastcall FindGroupSibling(Self *self, void *);
};


// 0x545f90 (cdecl, ret; tentative: the event check callback vf330 gives the placer for objects in a group). Answers al = 1 (and
// sets *outFlag = 0, *outWeight = 1 + attribute 10 / 100) when the interface 0x9b25d761 of `owner` accepts event 5 for the id.
uint8_t __cdecl PlacementEventCheck(int32_t *outFlag, float *outWeight, void *owner, const uint16_t *objectId);
