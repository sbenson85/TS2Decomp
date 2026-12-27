#pragma once
#include <cstddef>
#include <cstdint>

#include <map>
#include <set>
#include <unordered_set>
#include <utility>
#include <vector>

#include "gz/cIGZSerializable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "simantics/FindBestAction.h"
#include "simantics/PrimPerson.h"
#include "simantics/RefCountedDeque.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSMotiveEffects.h"
#include "ts/cTSMotives.h"
#include "ts/cTSObject.h"
#include "ts/cTSPersonObjectRecord.h"
#include "game/owned.h"

namespace ifaces {
class cITSInventory;
class cITSMotives;
class cITSPerson;
class TokenObjectInfo;
} // namespace ifaces
class cIGZOStream;
class cITSInteraction;
class cITSInventory;
class cTSLearnedBehaviors;
class cTSPerson;

// The interaction cITSPerson slot 122 (0x512120) is running on the spot, and the person it runs for (the cITSPerson face);
// both null outside such a run.
TS2_OWNED_STATIC(cITSInteraction *, 10daca8);
TS2_OWNED_STATIC(void *, 10dacac);

// The rank constants (BCON 0x1016 of object definition 0xd216ee01, standalone/owned_statics.cpp): loaded once by slot
// 165 (cTSPersonSlice3.cpp), read by GetRankScale (cTSPersonSlice5.cpp).
TS2_OWNED_STATIC(int16_t, 10dac50)[5];
inline int16_t (&RankConstants())[5] { return ts2_rva_10dac50; }

// One mood-modifier entry in cTSPersonITS::mUnidentified5BC (+0x5bc, primary +0x8ac; 28 bytes).
struct MoodEntry {
    uint32_t mUnidentified00; // +0x00
    uint32_t mUnidentified04; // +0x04
    uint32_t mUnidentified08; // +0x08
    int32_t mScore;           // +0x0c: primary score (top 3 positive and top 3 negative averaged by UpdateMoodFromEntries)
    int32_t mBonus;           // +0x10: secondary weight summed across all entries
    uint32_t mUnidentified14; // +0x14
    uint32_t mMask;           // +0x18: tested against sign-extended Person Data 0x2e (1.2x score / 2x bonus)
};
static_assert(sizeof(MoodEntry) == 0x1c, "MoodEntry layout");
using MoodEntryVector = std::vector<MoodEntry, GZServiceAllocator<MoodEntry>>;
static_assert(sizeof(MoodEntryVector) == 12, "MoodEntryVector layout");

// Set of signed 16-bit person object ids backed by the game's allocator service (mClosePeople +0x32c, mVisiblePeople +0x334).
using PersonIdSet = std::set<int16_t, std::less<int16_t>, GZServiceAllocator<int16_t>>;
static_assert(sizeof(PersonIdSet) == 8, "PersonIdSet layout");

// Hash set of room ids backed by the game's allocator service (output of cTSPerson::CollectReachableRooms 0x517030;
// matches 0x50ffe0 / 0x3b1d10 / 0x42d860).
using ReachableRoomSet =
    std::unordered_set<int32_t, std::hash<int32_t>, std::equal_to<int32_t>, GZServiceAllocator<int32_t>>;
static_assert(sizeof(ReachableRoomSet) == 0x20, "ReachableRoomSet layout");

// Spatial autonomy bias region held in cTSPersonITS::mAutonomyBiasRegions (+0x594, primary +0x884; 0x20 bytes).
struct AutonomyBiasRegion {
    float mX;           // +0x00
    float mY;           // +0x04
    int32_t mLevel;     // +0x08
    int16_t mRoomId;    // +0x0c
    float mWeight;      // +0x10
    float mInnerRadius; // +0x14
    float mOuterRadius; // +0x18
    uint32_t mFlags;    // +0x1c: bit 0 skipped when interaction is preferred by furious Sims
};
static_assert(sizeof(AutonomyBiasRegion) == 0x20, "AutonomyBiasRegion layout");
static_assert(offsetof(AutonomyBiasRegion, mWeight) == 0x10, "AutonomyBiasRegion layout");

// Slice 6 free helpers for MoodEntry partial sorting (src/ts/cTSPersonSlice6.cpp).
// 0x50e8f0 (__cdecl): std::_Make_heap_unchecked over MoodEntry ordered by mScore * sign.
void __cdecl MakeMoodEntryHeap(MoodEntry *first, MoodEntry *last, int32_t sign); // eax-ignored: void
// 0x50f340 (__cdecl): std::_Pop_heap_hole_by_index over MoodEntry ordered by mScore * sign.
void __cdecl PopMoodEntryHeapHole(MoodEntry *first, int32_t hole, int32_t bottom, const MoodEntry *value, int32_t sign); // eax-ignored: void
// 0x510530 (__cdecl): std::partial_sort_copy over MoodEntry ordered by mScore * sign; stores dest end in *outEnd and returns outEnd.
MoodEntry **__cdecl PartialSortCopyMoodEntries(MoodEntry **outEnd, const MoodEntry *first, const MoodEntry *last,
                                               MoodEntry *destFirst, MoodEntry *destLast, int32_t sign);

// Motive snapshot recorded at the start and end of an action (0x38 bytes; constructor 0x5266e0).
struct ActionMotiveSnapshot {
    ActionMotiveSnapshot() = default;
    // 0x5266e0 (ret 4): zeroes all written fields when person is null; otherwise reads the Sim GUID,
    // Person Data 0xa0 (sign-extended), and motives 3, 5..9, 13..15, 0, 1 (mUnidentified28 is untouched).
    explicit ActionMotiveSnapshot(ifaces::cITSPerson *person);

    uint32_t mSimGuid;     // +0x00
    float mMotives[9];     // +0x04..+0x24: motives 3, 5, 6, 7, 8, 9, 13, 14, 15
    // UNKNOWN: +0x28 float slot never written by 0x5266e0 or 0x5275c0 (neither zeroed nor updated individually).
    float mUnidentified28; // +0x28
    float mMotive0;        // +0x2c: motive 0
    float mMotive1;        // +0x30: motive 1
    int32_t mPersonDataA0; // +0x34: sign-extended Person Data 0xa0
};
static_assert(sizeof(ActionMotiveSnapshot) == 0x38, "ActionMotiveSnapshot layout");
static_assert(offsetof(ActionMotiveSnapshot, mMotives) == 0x04, "ActionMotiveSnapshot layout");
static_assert(offsetof(ActionMotiveSnapshot, mUnidentified28) == 0x28, "ActionMotiveSnapshot layout");
static_assert(offsetof(ActionMotiveSnapshot, mMotive0) == 0x2c, "ActionMotiveSnapshot layout");
static_assert(offsetof(ActionMotiveSnapshot, mMotive1) == 0x30, "ActionMotiveSnapshot layout");
static_assert(offsetof(ActionMotiveSnapshot, mPersonDataA0) == 0x34, "ActionMotiveSnapshot layout");

// One completed action sample appended to ActionStatsRecord::mSamples (0x50 bytes; 0x5275c0).
struct ActionStatsSample {
    ActionMotiveSnapshot mSnapshot; // +0x00..+0x37: start snapshot (or end / delta motives on completion)
    int32_t mTickCount;             // +0x38 (state +0x4c): ticks elapsed in this action
    int32_t mOpcode6ATicks;         // +0x3c (state +0x50): ticks without routing aggregate at opcode 0x6a
    int32_t mSimTimeMinutes;        // +0x40 (state +0x54): hour * 60 + minute at last tick
    int32_t mRoutingTicks;          // +0x44 (state +0x58): ticks while routing aggregate HasRoute() is true
    int32_t mStartTick;             // +0x48 (state +0x5c): simulator tick count when action started
    uint8_t mBranchFlag;            // +0x4c (state +0x60): 1 for idle (guid 0), else previous interaction GetBranchFlag()
    uint8_t mPad[3];                // +0x4d..+0x4f
};
static_assert(sizeof(ActionStatsSample) == 0x50, "ActionStatsSample layout");
static_assert(offsetof(ActionStatsSample, mTickCount) == 0x38, "ActionStatsSample layout");
static_assert(offsetof(ActionStatsSample, mOpcode6ATicks) == 0x3c, "ActionStatsSample layout");
static_assert(offsetof(ActionStatsSample, mSimTimeMinutes) == 0x40, "ActionStatsSample layout");
static_assert(offsetof(ActionStatsSample, mRoutingTicks) == 0x44, "ActionStatsSample layout");
static_assert(offsetof(ActionStatsSample, mStartTick) == 0x48, "ActionStatsSample layout");
static_assert(offsetof(ActionStatsSample, mBranchFlag) == 0x4c, "ActionStatsSample layout");

// Source record passed to ActionStatsRecord::ActionStatsRecord (0x526240; caller 0x5275c0).
struct ActionStatsSource {
    uint32_t mUnidentified00;   // +0x00 (matches PersonActionState::mSimGuid)
    uint32_t mUnidentified04;   // +0x04 (low word matches PersonActionState::mSimObjectId)
    uint32_t mObjectGuid;       // +0x08
    uint32_t mUnidentified0C;   // +0x0c (low word matches PersonActionState::mObjectId)
    uint32_t mInteractionIndex; // +0x10
};
static_assert(offsetof(ActionStatsSource, mObjectGuid) == 0x08, "ActionStatsSource layout");
static_assert(offsetof(ActionStatsSource, mInteractionIndex) == 0x10, "ActionStatsSource layout");

// Action-stats record (0x54 bytes; constructor 0x526240, destructor 0x526930).
// Allocator boundary: mSamples (80-byte elements) and cRZString buffers use std::allocator (CRT process heap,
// matching 0x525940 / 0x362d70 / 0x824624).
struct ActionStatsRecord {
    // 0x526240 (ret 4): stores guid and interaction index, looks up the object catalog name (or "Self") and tree-table
    // entry name (or "Idle"), and leaves mSamples empty.
    explicit ActionStatsRecord(const ActionStatsSource *source);
    ActionStatsRecord(ActionStatsRecord &&) = default;
    // 0x526930 (ret 0): destroys mSamples, mInteractionName, and mObjectName.
    ~ActionStatsRecord();

    uint32_t mObjectGuid;                    // +0x00
    uint32_t mInteractionIndex;              // +0x04
    cRZString mObjectName;                   // +0x08
    cRZString mInteractionName;              // +0x28
    std::vector<ActionStatsSample> mSamples; // +0x48 (12-byte vector of 80-byte sample records, empty after construction)
};
static_assert(sizeof(ActionStatsRecord) == 0x54, "ActionStatsRecord layout");
static_assert(offsetof(ActionStatsRecord, mObjectName) == 0x08, "ActionStatsRecord layout");
static_assert(offsetof(ActionStatsRecord, mInteractionName) == 0x28, "ActionStatsRecord layout");
static_assert(offsetof(ActionStatsRecord, mSamples) == 0x48, "ActionStatsRecord layout");

// Per-Sim running action state held by ActionStatsTracker::mPersonStates (0x234 bytes; 0x526c90 / 0x5275c0).
struct PersonActionState {
    uint32_t mSimGuid;          // +0x00
    uint16_t mSimObjectId;      // +0x04
    uint32_t mObjectGuid;       // +0x08 (matches ActionStatsSource::mObjectGuid)
    uint16_t mObjectId;         // +0x0c
    int32_t mInteractionIndex;  // +0x10 (matches ActionStatsSource::mInteractionIndex)
    ActionStatsSample mSample;  // +0x14..+0x63 (0x50 bytes)
    uint16_t mPersonData[0xe7]; // +0x64..+0x231 (462 bytes, snapshot of Person Data array)
};
static_assert(sizeof(PersonActionState) == 0x234, "PersonActionState layout");
static_assert(offsetof(PersonActionState, mSimObjectId) == 0x04, "PersonActionState layout");
static_assert(offsetof(PersonActionState, mObjectGuid) == 0x08, "PersonActionState layout");
static_assert(offsetof(PersonActionState, mObjectId) == 0x0c, "PersonActionState layout");
static_assert(offsetof(PersonActionState, mInteractionIndex) == 0x10, "PersonActionState layout");
static_assert(offsetof(PersonActionState, mSample) == 0x14, "PersonActionState layout");
static_assert(offsetof(PersonActionState, mPersonData) == 0x64, "PersonActionState layout");

// Global action-statistics tracker at 0x10dacc0 (0x1c bytes; XC slot 231 registers atexit 0xd930d0 to destroy
// mPersonStates then mRecords). Allocator boundary: mRecords (84-byte elements) and mPersonStates (564-byte elements)
// both use std::allocator (CRT process heap, matching 0x525ad0 / 0x525d20 / 0x526830 / 0x5268c0 and
// StaticInitContainers.cpp HFKind::Vectors84And564).
struct ActionStatsTracker {
    // 0x526c90 (ret 4): finds the state matching person's (Sim GUID, object id) or appends a fresh one with a copy of Person Data.
    PersonActionState *FindOrCreatePersonState(ifaces::cITSPerson *person);
    // 0x5275c0 (ret 4): records one simulation tick of `person`'s current interaction when mEnabled is nonzero.
    void RecordPersonAction(ifaces::cITSPerson *person); // eax-ignored: void

    uint8_t mEnabled;                             // +0x00
    uint8_t mRecordDeltas;                        // +0x01: nonzero stores (end - start) motive deltas instead of end values
    std::vector<ActionStatsRecord> mRecords;      // +0x04 (0x10dacc4)
    std::vector<PersonActionState> mPersonStates; // +0x10 (0x10dacd0)
};
static_assert(sizeof(ActionStatsTracker) == 0x1c, "ActionStatsTracker layout");
static_assert(offsetof(ActionStatsTracker, mRecords) == 0x04, "ActionStatsTracker layout");
static_assert(offsetof(ActionStatsTracker, mPersonStates) == 0x10, "ActionStatsTracker layout");

// Global ActionStatsTracker at 0x10dacc0 (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(ActionStatsTracker, 10dacc0);
inline ActionStatsTracker &ActionStats() { return ts2_rva_10dacc0; }

// The person's three interaction queues. The game writes the destructor out: the entries are released newest first.
struct PersonInteractionQueue : RefCountedDeque {
    ~PersonInteractionQueue() { Clear(); }
};
static_assert(sizeof(PersonInteractionQueue) == 0x14, "PersonInteractionQueue layout");

// The interactions a search gathers (mPending) and those it is to flush (mRefsA / mRefsB); the storage is the allocator
// service's.
struct PersonRefVector : ServiceRefVector {
    PersonRefVector() : ServiceRefVector{} {}
    PersonRefVector(const PersonRefVector &) = delete;
    PersonRefVector &operator=(const PersonRefVector &) = delete;
    ~PersonRefVector() { ReleaseAndFree(); }
};
static_assert(sizeof(PersonRefVector) == 12, "PersonRefVector layout");

// The person's motive increments. They are plain values: going away only frees the block (std::allocator, as
// MotiveIncVector.cpp grows it).
struct PersonMotiveIncs : MotiveIncVector {
    PersonMotiveIncs() : MotiveIncVector{} {}
    PersonMotiveIncs(const PersonMotiveIncs &) = delete;
    PersonMotiveIncs &operator=(const PersonMotiveIncs &) = delete;
    ~PersonMotiveIncs();
};
static_assert(sizeof(PersonMotiveIncs) == 12, "PersonMotiveIncs layout");

// cTSPerson: a Sim. Layout facts from the disassembly of 1.18.0.187 (RVAs). Offsets are from the primary
// object (its cTSObject base at +0; primary vtable 0xdced48, 368 slots) unless marked sub-relative.
//
// Subobjects, from the vtable pointers the code loads:
//   +0x000  cTSObject / cITSObject / cIGZSerializable (primary vtable 0xdced48)
//   +0x004  cEdithObject / cTSTreeSim (vtable 0xdcf30c, 50 slots)
//   +0x008  cRZUnknown (vtable 0xdcf3d8, 6 slots)
//   +0x074  cIEdithObject (vtable 0xdcf3f4, 14 slots)
//   +0x2f0  cITSPerson (vtable 0xdcf430, 172 slots). Its slots are bodies of cTSPerson (the thunk at
//           0x519486 for GetGZCLSID adds -0x2f0 and jumps to the primary body at 0x519480), so `this` is this
//           subobject and the fields below are sub-relative: primary offset = sub-relative + 0x2f0.
//           Evidence: primary slot 341 (0x51dd10) passes primary+0x2f0 as an argument; primary slot 362
//           (0x522300) loads the vtable pointer stored at +0x2f0 and calls that subobject's slot 137.
//   The primary also holds the cTSObject subobjects used by src/ts/cTSObject.h (+0x040 and +0x1c4).

// cITSPerson (interface id 0x5a69d3d5, 172 slots; its own vtable 0xdcea74, the person's 0xdcf430): a Sim as the rest of
// the game sees it. Slots 0..5 are cIGZSerializable's. The slot comments give the person's bodies; what each does is told
// at cTSPersonITS below.
class cITSPerson : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0x5a69d3d5;

    virtual cTSPerson *UnidentifiedSlot6() = 0; // 6 (0x512840, one body with slots 7 and 8). UNKNOWN: no caller found
    virtual cTSPerson *GetPersonObject() = 0; // 7: the person itself
    virtual cTSPerson *GetSimObject() = 0; // 8: the same
    virtual cITSTreeSim *GetTreeSim() = 0; // 9 (0x512847): the tree sim that runs the person's trees
    virtual uint32_t GetPersonData(uint32_t index, uint32_t unused) = 0; // 10 (0x51aa40)
    virtual void SetPersonData(uint32_t index, uint32_t value, uint32_t flag) = 0; // 11 (0x520a70)
    virtual uint16_t *GetPersonDataTable() = 0; // 12 (0x51aa50)
    virtual float GetMotive(uint32_t motive) = 0; // 13 (0x519d30)
    virtual void SetMotive(uint32_t motive, float value) = 0; // 14 (0x520a30)
    virtual void *GetAutonomyScoreTable(uint32_t motive) = 0; // 15 (0x519d60)
    virtual float *GetOldMotivePtr(int32_t motive) = 0; // 16 (0x51a960)
    virtual ifaces::cITSMotives *GetMotives() = 0; // 17 (0x519d70)
    virtual uint32_t GetMappedAgeStage() = 0; // 18 (0x517b40)
    virtual uint32_t GetAgeCategory() = 0; // 19 (0x51b480)
    virtual uint32_t GetLifeStage() = 0; // 20 (0x51aa60)
    virtual uint32_t BodyKind() = 0; // 21 (0x51b0f0)
    virtual uint32_t GetAgeFlag() = 0; // 22 (0x51b080)
    virtual uint32_t GetGenderFlag() = 0; // 23 (0x51b0e0)
    virtual void DumpScoredInteractions() = 0; // 24 (0x5144a0)
    virtual uint8_t GetNextClosePerson(uint16_t *id, float *distance, float *angle) = 0; // 25 (0x519d90)
    virtual bool GetNextVisibleObject(int16_t *id, int16_t radius) = 0; // 26 (0x51a020)
    virtual uint16_t FindLinkedSimRow(ifaces::cITSInventory *inventory) = 0; // 27 (0x5194a0)
    virtual int32_t GetScaledMotive3(uint32_t divisor) = 0; // 28 (0x519cd0)
    virtual uint8_t HasLinkedObjectInfo() = 0; // 29 (0x51c040)
    virtual uint8_t PicksBestOnly() = 0; // 30 (0x51c210)
    virtual uint8_t IsAutonomyEnabled() = 0; // 31 (0x51c0d0)
    virtual uint32_t GetUnidentified492Bit1() = 0; // 32 (0x51c160)
    virtual uint8_t GetUnidentified3EABit0() = 0; // 33 (0x51c0a0)
    virtual uint8_t GetUnidentified3EABit1() = 0; // 34 (0x51c080)
    virtual uint16_t GetPersonFlags4A() = 0; // 35 (0x51b7d0)
    virtual uint8_t IsMale() = 0; // 36 (0x51c0b0)
    virtual uint8_t IsFemale() = 0; // 37 (0x51c070)
    virtual uint8_t IsHuman() = 0; // 38 (0x51c090)
    virtual uint8_t IsBaby() = 0; // 39 (0x51bf60)
    virtual uint8_t IsToddler() = 0; // 40 (0x51c1c0)
    virtual uint8_t IsChild() = 0; // 41 (0x51bf80)
    virtual uint8_t IsTeen() = 0; // 42 (0x51c190)
    virtual uint8_t IsYoungAdult() = 0; // 43 (0x51c220)
    virtual uint8_t IsAdult() = 0; // 44 (0x51bef0)
    virtual uint8_t IsElder() = 0; // 45 (0x51c010)
    virtual uint8_t IsPet() = 0; // 46 (0x51bf20)
    virtual uint8_t IsYoungPet() = 0; // 47 (0x51bf30)
    virtual uint8_t IsPetCode19To50() = 0; // 48 (0x51bec0)
    virtual uint8_t IsPetCodeAbove50() = 0; // 49 (0x51bfe0)
    virtual uint16_t RequiresMinimumScore() = 0; // 50 (0x5196e0)
    virtual uint8_t IsMotive11Negative() = 0; // 51 (0x51c170)
    virtual uint32_t GetAgeMask() = 0; // 52 (0x517f70)
    virtual bool PassesMarker0xCBCheck() = 0; // 53 (0x51bfb0)
    virtual uint8_t IsSimObjectFlag2Set() = 0; // 54 (0x51c140)
    virtual uint8_t GetPersonFlags9EBit3() = 0; // 55 (0x51c130)
    virtual uint8_t IsAutonomyForced() = 0; // 56 (0x51c0c0)
    virtual uint16_t GetSimRow() = 0; // 57 (0x519d80)
    virtual void SetNeighborId(uint32_t id) = 0; // 58 (0x520a50)
    virtual void SetSearching(uint32_t searching) = 0; // 59 (0x522470)
    virtual void *GetActionStringInteractions() = 0; // 60 (0x51b760)
    virtual void *GetActionStringEntries() = 0; // 61 (0x51b770)
    virtual int16_t GetNextLinkedConstant(uint32_t id) = 0; // 62 (0x51a7d0)
    virtual int16_t GetAdjustedNextLinkedConstant1003() = 0; // 63 (0x518e60)
    virtual uint16_t GetAvailableInfluence() = 0; // 64 (0x5191d0)
    virtual int16_t GetLinkedConstant100D() = 0; // 65 (0x519c50)
    virtual uint16_t GetPersonLinkFlag() = 0; // 66 (0x518d90)
    virtual int16_t GetLinkedFemaleTextOffset() = 0; // 67 (0x5195a0)
    virtual ifaces::TokenObjectInfo *GetLinkedObjectInfo() = 0; // 68 (0x519a40)
    virtual const char *GetLinkedText1() = 0; // 69 (0x519aa0)
    virtual const char *GetLinkedText2() = 0; // 70 (0x5198e0)
    virtual void GetLinkedObjectName(void *text) = 0; // 71 (0x518040)
    virtual int16_t GetLinkedConstant1002() = 0; // 72 (0x5196c0)
    virtual int16_t GetLinkedConstant1001() = 0; // 73 (0x51b570)
    virtual uint16_t GetPersonData3F() = 0; // 74 (0x51aa30)
    virtual int32_t GetScaledLinkedConstant() = 0; // 75 (0x51b120)
    virtual uint16_t GetPersonData45() = 0; // 76 (0x51b780)
    virtual int16_t GetLinkedConstant101A() = 0; // 77 (0x518db0)
    // 78 (0x517b90)
    virtual float GetInteractionFactor(ifaces::cTSObject *stackObject, cITSInteraction *interaction) = 0;
    virtual float GetObjectBonus(cTSObject *stackObject) = 0; // 79 (0x51a980)
    virtual ifaces::TokenObjectInfo *GetObjectInfoA8() = 0; // 80 (0x51ae30)
    virtual const char *GetInfoA8Text() = 0; // 81 (0x51ae90)
    virtual int16_t GetSchoolConstant101A() = 0; // 82 (0x51b290)
    virtual uint16_t GetPersonData38() = 0; // 83 (0x51b340)
    virtual int16_t GetSchoolConstant1002() = 0; // 84 (0x51b350)
    virtual int16_t GetSchoolConstant1001() = 0; // 85 (0x51b590)
    virtual ifaces::TokenObjectInfo *GetSchoolObjectInfo() = 0; // 86 (0x51b390)
    virtual bool GetSchoolText1(cIGZString *out) = 0; // 87 (0x51b3f0)
    virtual bool GetSchoolText2(cIGZString *out) = 0; // 88 (0x51b2b0)
    virtual bool CopySchoolName(void *out) = 0; // 89 (0x51b370)
    virtual bool GetMajorSemesterText1(cIGZString *out) = 0; // 90 (0x518360)
    virtual bool GetMajorSemesterText2(cIGZString *out) = 0; // 91 (0x518290)
    virtual int16_t GetMajorConstant1002() = 0; // 92 (0x518400)
    virtual int16_t GetMajorConstant1003Total() = 0; // 93 (0x518330)
    virtual int32_t GetSemesterYear() = 0; // 94 (0x518d20)
    virtual int32_t GetSemester() = 0; // 95 (0x518cc0)
    virtual bool CopyMajorName(void *out) = 0; // 96 (0x518c40)
    virtual bool CopyMajorText(void *out) = 0; // 97 (0x518c20)
    virtual ifaces::TokenObjectInfo *GetMajorObjectInfo() = 0; // 98 (0x518c60)
    virtual bool InterpolatePersonData53(float low, float high, float middle, int16_t *out) = 0; // 99 (0x518520)
    virtual int16_t RankPersonData04() = 0; // 100 (0x518ab0)
    virtual uint16_t GetPersonData04() = 0; // 101 (0x5187c0)
    virtual int32_t FindMajorConstantAbove999() = 0; // 102 (0x518840)
    virtual int32_t GetReversedADNibble() = 0; // 103 (0x5187d0)
    virtual int16_t GetMajorConstantForAD() = 0; // 104 (0x518810)
    virtual int16_t GetMajorConstantForKey(uint32_t key) = 0; // 105 (0x518960)
    virtual uint16_t GetPersonDataAD() = 0; // 106 (0x518510)
    virtual uint16_t GetPersonDataAC() = 0; // 107 (0x518d10)
    virtual int16_t GetMajorConstant2002_0() = 0; // 108 (0x518cf0)
    virtual int16_t GetMajorConstant2002_4() = 0; // 109 (0x5187a0)
    virtual int16_t RankPersonData53() = 0; // 110 (0x518a40)
    virtual int16_t RankMajorConstant2002() = 0; // 111 (0x5180f0)
    virtual int16_t GetMajorConstant2002_1() = 0; // 112 (0x518270)
    virtual uint16_t GetPersonDataC8() = 0; // 113 (0x51b790)
    virtual uint32_t GetRunningTargetObjectGuid() = 0; // 114 (0x51aa80)
    virtual uint32_t GetRunningTargetContainerGuid() = 0; // 115 (0x51ac60)
    virtual uint16_t GetTargetObjectId() = 0; // 116 (0x51aa70)
    virtual uint16_t GetTargetContainerId() = 0; // 117 (0x51ac50)
    virtual uint16_t GetUnidentified5B6() = 0; // 118 (0x51a970)
    virtual void SetTargetObjectId(uint32_t objectId) = 0; // 119 (0x520bb0)
    virtual void SetTargetContainerId(uint32_t objectId) = 0; // 120 (0x520bc0)
    virtual void SetUnidentified5B6(uint32_t w) = 0; // 121 (0x520a60)
    virtual bool PushInteraction(cITSInteraction *interaction) = 0; // 122 (0x512120)
    virtual uint8_t CancelInteraction(uint32_t serial) = 0; // 123 (0x51fa30)
    virtual uint8_t TryCancelInteraction(uint32_t interactionId) = 0; // 124 (0x512c00)
    virtual uint8_t CanCancelInteraction(uint32_t interactionId) = 0; // 125 (0x512a30)
    virtual uint16_t GetPendingCount() = 0; // 126 (0x512e40)
    virtual uint16_t GetActionQueueCount() = 0; // 127 (0x512e70)
    virtual uint8_t HasPendingBelowPriority(int32_t priority) = 0; // 128 (0x5127d0)
    virtual cITSInteraction *GetPendingAt(uint32_t index) = 0; // 129 (0x5196f0)
    virtual cITSInteraction *GetActionAt(uint32_t index) = 0; // 130 (0x519740)
    virtual cITSInteraction *GetPreviousInteraction() = 0; // 131 (0x519bf0)
    virtual cITSInteraction *GetCurrentInteraction() = 0; // 132 (0x518d80)
    virtual cITSInteraction *GetSelectedInteraction() = 0; // 133 (0x518da0)
    virtual int32_t GetStackObjectCount() = 0; // 134 (0x512e50)
    virtual cTSObject *GetStackObjectAt(int32_t index) = 0; // 135 (0x51a8d0)
    virtual int16_t GetStackObjectWordAt(int32_t index) = 0; // 136 (0x51a910)
    virtual uint8_t IsInteractingWith(uint32_t objectId) = 0; // 137 (0x51b7f0)
    virtual bool HasPendingInterrupt() = 0; // 138 (0x5212f0)
    virtual uint8_t GetUnidentified2EC() = 0; // 139 (0x519790)
    virtual void SetUnidentified2EC(uint32_t value) = 0; // 140 (0x520a00)
    virtual void UpdateUnidentified2EC(bool followExtraObject) = 0; // 141 (0x51bd70)
    virtual void *GetAnimDefSource() = 0; // 142 (0x518d40)
    virtual void CopyMoodEntries(MoodEntryVector *out) = 0; // 143 (0x519c70)
    virtual bool IsPrimaryOwnerOf(ifaces::cTSObject *object) = 0; // 144 (0x51c530)
    virtual ifaces::cITSInventory *GetInventory() = 0; // 145 (0x5197a0)
    virtual ifaces::cITSInventory *GetSimInventory() = 0; // 146 (0x5197a0, one body with slot 145)
    virtual void GetActionParameters(uint32_t *a, uint32_t *b, int32_t *c) = 0; // 147 (0x519c00)
    virtual void *GetUnidentified5F4() = 0; // 148 (0x519c30)
    virtual void SetTemporaryObject(uint32_t objectId) = 0; // 149 (0x5126f0)
    virtual uint8_t CollectReachableRooms(ReachableRoomSet *outRooms, int32_t startRoom) = 0; // 150 (0x516fd0)
    virtual void SetMirroredDataB2(uint32_t value) = 0; // 151 (0x520880)
    virtual void SetMirroredDataB0(uint32_t value) = 0; // 152 (0x520860)
    virtual uint8_t CanPutInPersonalInventory(int32_t objectId) = 0; // 153 (0x512b50)
    virtual int32_t StoreObjectRecords(uint32_t objectId) = 0; // 154 (0x512df0)
    virtual int16_t LoadFromSimInventory(int32_t recordId) = 0; // 155 (0x512e80)
    virtual int16_t LoadFromLotInventory(int32_t recordId) = 0; // 156 (0x512fd0)
    virtual uint8_t ReadObjectRecordIds(int32_t recordId, void *outIds) = 0; // 157 (0x519430)
    virtual uint8_t DeleteObjectRecords(uint32_t objectId) = 0; // 158 (0x520080)
    virtual void DecrementCooldownCounter() = 0; // 159 (0x51e840)
    virtual void DecayPersonDataAC() = 0; // 160 (0x51e7f0)
    virtual bool HasLearnedBehaviorOfKind(uint32_t kinds) = 0; // 161 (0x51b7e0)
    // 162 (0x519c40)
    virtual void CollectLearnedBehaviors(ServiceRefVector *out, uint32_t kinds, int32_t minimumScore) = 0;
    virtual void CollectRequiredCommands(ServiceRefVector *out) = 0; // 163 (0x518d30)
    virtual bool IsTargetCoolingDown() = 0; // 164 (0x51c030)
    virtual int32_t RankPersonData14() = 0; // 165 (0x51b620)
    virtual void ApplyPetScale() = 0; // 166 (0x523f40)
    virtual void SetExtraBit(uint32_t bit) = 0; // 167 (0x522430)
    virtual bool TestExtraBit(uint32_t bit) = 0; // 168 (0x51c1e0)
    virtual void ClearExtraWords(uint32_t unused) = 0; // 169 (0x512d50)
    virtual uint32_t GetExtraWord(int32_t which) = 0; // 170 (0x51b7a0)
    virtual void SetExtraWord(int32_t which, uint32_t value) = 0; // 171 (0x5212c0)
};

// The cITSPerson face of a person, with the fields of cTSPerson that its slots work on. It is a member of cTSPerson, not a
// second base as in the original: the object is the same (the vtable pointer at +0x2f0, then the fields), and the slots that
// belong to the whole object (0..9) pass the call on to the person.
class cTSPersonITS : public cITSPerson {
public:
    cTSPersonITS(); // the face's part of the constructor 0x510c50
    ~cTSPersonITS(); // the face's part of the destructor 0x511990: everything below goes, last member first
    cTSPersonITS(const cTSPersonITS &) = delete;
    cTSPersonITS &operator=(const cTSPersonITS &) = delete;

    // Slots 0..5: the game's thunks to the person's own primary slots.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
    bool Write(ifaces::cIGZOStream *stream) override;
    bool Read(ifaces::cIGZIStream *stream) override;
    uint32_t GetGZCLSID() override;
    // Slots 6..8, one body (0x512840): the cTSPerson this face belongs to.
    cTSPerson *UnidentifiedSlot6() override;
    cTSPerson *GetPersonObject() override;
    cTSPerson *GetSimObject() override;
    // Slot 9, 0x512847.
    cITSTreeSim *GetTreeSim() override;

    // Slot 10, 0x51aa40 (ret 8). Returns the Person Data word at sub+0x356 + index*2 (32-bit wrap) in ax;
    // eax keeps the index's high word (`mov ax, ...`). The second argument is popped and not read.
    uint32_t GetPersonData(uint32_t index, uint32_t unused) override;

    // Slot 30, 0x51c210 (ret). al = (mPicksBestOnly != 0).
    uint8_t PicksBestOnly() override;

    // Slot 32, 0x51c160 (ret). Sign-extends mSelectionFlags (+0x492) and shifts right by one (logical),
    // then masks al with 1.
    uint32_t GetUnidentified492Bit1() override;

    // Slot 33, 0x51c0a0 (ret). al = mRenderDisplayFlags (+0x3ea) & 1.
    uint8_t GetUnidentified3EABit0() override;

    // Slot 34, 0x51c080 (ret). al = (mRenderDisplayFlags (+0x3ea) >> 1) & 1.
    uint8_t GetUnidentified3EABit1() override;

    // Slot 50, 0x5196e0 (ret). ax = mPersonData[0] (+0x356).
    uint16_t RequiresMinimumScore() override;

    // Slot 126, 0x512e40 (ret). ax = the low word of the pending queue's size.
    uint16_t GetPendingCount() override;

    // Slot 139, 0x519790 (ret). al = mCutShort (+0x2ec).
    uint8_t GetUnidentified2EC() override;

    // Slot 148, 0x519c30 (ret). Returns &mActionArguments (+0x5f4).
    void *GetUnidentified5F4() override;

    // Slot 57, 0x519d80 (ret). Calls GetPersonData(0x1f, 1) (Person Data 0x1f: neighbor/Sim row ID).
    uint16_t GetSimRow() override;

    // Slot 58, 0x520a50 (ret 4). Calls SetPersonData(0x1f, id, 1).
    void SetNeighborId(uint32_t id) override;

    // Slot 121, 0x520a60 (ret 4). Stores low word of w at mAnimationTargetId (+0x5b6).
    void SetUnidentified5B6(uint32_t w) override;

    // Slot 124, 0x512c00 (ret 4). Calls CanCancelInteraction(interactionId); if nonzero, returns
    // CancelInteraction(interactionId), else 0.
    uint8_t TryCancelInteraction(uint32_t interactionId) override;

    // Slot 159, 0x51e840 (ret). Calls GetPersonData(0xbd, 1); if signed-positive, calls SetPersonData(0xbd, word - 1, 1).
    void DecrementCooldownCounter() override;

    // Slot 169, 0x512d50 (ret 4). Clears mExtraWord1 (+0x614) and mExtraWord2 (+0x618); argument unread.
    void ClearExtraWords(uint32_t unused) override;

    // ---- Person Data, motives and life stage (src/ts/cTSPersonSlice1.cpp) ----
    // Person Data indices these slots read (word index into mPersonData; sub-relative byte offset 0x356 + index * 2).
    enum PersonDataIndex : uint32_t {
        kPersonLinkFlag = 0x39,      // +0x3c8: tested by slot 29, returned by slot 66
        kPersonAge = 0x3a,           // +0x3ca: age code (signed word) behind every life-stage test
        kPersonGender = 0x41,        // +0x3d8: 0 male, 1 female
        kPersonFlags4A = 0x4a,       // +0x3ea: flag word (bit 0 slot 33, bit 1 slot 34), returned whole by slot 35
        kPersonFlags54 = 0x54,       // +0x3fe: flag word, bit 11 is slot 56 (IsAutonomyForced)
        kPersonLinkGuidLow = 0x59,   // +0x408: low word of the object GUID slot 68 looks up
        kPersonLinkGuidHigh = 0x5a,  // +0x40a: high word of that GUID
        kPersonFlags9E = 0x9e,       // +0x492: flag word (bit 0 slot 31, bit 1 slot 32, bit 3 slot 55)
        kPersonYoungAdult = 0xaf,    // +0x4b4: nonzero for a young adult (adult age codes)
        kPersonSpecies = 0xba,       // +0x4ca: 0 human, 1 large dog, 2 small dog, 3 cat
        // Slice 2 (src/ts/cTSPersonSlice2.cpp). UNKNOWN meanings are named by index.
        kPersonData04 = 0x04,             // +0x35e: returned by slot 101, ranked by slot 100
        kPersonData38 = 0x38,             // +0x3c6: returned by slot 83
        kPersonData3F = 0x3f,             // +0x3d4: returned by slot 74
        kPersonData45 = 0x45,             // +0x3e0: returned by slot 76
        kPersonData53 = 0x53,             // +0x3fc: ranked by slot 110
        kPersonSchoolGuidLow = 0x6b,      // +0x42c: low word of the object GUID slot 86 and GetSchoolConstant look up
        kPersonSchoolGuidHigh = 0x6c,     // +0x42e: high word of that GUID
        kPersonInfoA8GuidLow = 0xa7,      // +0x4a4: low word of the object GUID slot 80 looks up
        kPersonInfoA8GuidHigh = 0xa8,     // +0x4a6: high word of that GUID
        kPersonMajorGuidLow = 0xaa,       // +0x4aa: low word of the object GUID slot 98 looks up
        kPersonMajorGuidHigh = 0xab,      // +0x4ac: high word of that GUID
        kPersonDataAC = 0xac,             // +0x4ae: returned by slot 107
        kPersonDataAD = 0xad,             // +0x4b0: returned by slot 106; slot 103 reverses its high byte's low nibble
        kPersonSemester = 0xae,           // +0x4b2: slot 95 clamps it to 1..8
        kPersonLinkScaled = 0xc3,         // +0x4dc: nonzero makes slot 75 scale slot 72 by Person Data 0xc4
        kPersonLinkScale = 0xc4,          // +0x4de: slot 75's factor
        kPersonDataC8 = 0xc8,             // +0x4e6: returned by slot 113
        // Slice 5 (src/ts/cTSPersonSlice5.cpp).
        kPersonNeighborRow = 0x1f,        // +0x394: the Sim's neighbour id (slot 64)
        kPersonInfoA8Entry = 0xa9,        // +0x4a8: slot 81's text entry (doubled) in that object's table
        kPersonInfluenceLevel = 0xb0,     // +0x4b6: slot 64's level, 0..3
        // Slice 6 (src/ts/cTSPersonSlice6.cpp).
        kPersonMoodMask = 0x2e,           // +0x3b2: sign-extended mask tested against MoodEntry::mMask (0x5200d0)
        kPersonMoodScore = 0x36,          // +0x3c2: mood score written by UpdateMoodFromEntries (0x5200d0)
        // Slice 7 (src/ts/cTSPersonSlice7.cpp).
        kPersonData01 = 0x01,             // +0x358: cleared to 0 if nonzero on each simulated tick (0x51e320)
        kPersonData1B = 0x1b,             // +0x38c: incremented on each simulated tick (0x51e320)
        kPersonData1D = 0x1d,             // +0x390: motive/mood update gate (== 0 updates motives/mood; < 2 applies motive incs)
        kPersonDataA0 = 0xa0,             // +0x496: snapshotted into ActionMotiveSnapshot::mPersonDataA0 (0x5266e0)
        kPersonInfluence = 0xb2,             // +0x4ba: mirrored into mKnownInfluence; changes trigger NotifyWantFearService
        kPersonDataCount = 0xe7,          // the array ends at the motives pointer (+0x524)
    };

    // Slot 11, 0x520a70 (ret 0xc). Stores the low word of value at mPersonData[index]; flag is not read.
    void SetPersonData(uint32_t index, uint32_t value, uint32_t flag) override; // eax-ignored: eax only holds index at ret; known callers (0x520a50, 0x51e840) discard it
    // Slot 12, 0x51aa50. The Person Data array itself.
    uint16_t *GetPersonDataTable() override;
    // Slot 13, 0x519d30 (ret 4). Motive `motive` of the motives object, 0 when the person has none.
    float GetMotive(uint32_t motive) override;
    // Slot 14, 0x520a30 (ret 8). Sets motive `motive` on the motives object (not checked for null).
    void SetMotive(uint32_t motive, float value) override;
    // Slot 15, 0x519d60. The motives object's GetMotivePtr(motive) (not checked for null).
    void *GetAutonomyScoreTable(uint32_t motive) override;
    // Slot 16, 0x51a960. The motives object's GetOldMotivePtr(motive) (not checked for null).
    float *GetOldMotivePtr(int32_t motive) override;
    // Slot 17, 0x519d70. The motives object (+0x524).
    ifaces::cITSMotives *GetMotives() override;
    // Slot 18, 0x517b40. The simulation service's MapAgeStage of the age code.
    uint32_t GetMappedAgeStage() override;
    // Slot 19, 0x51b480. The age category by species and age code: human 13 baby, 2 toddler, 1 child, 3 teen,
    // 0 adult (14 young adult), 4 elder; large dog 11/5/6, small dog 11/7/8, cat 12/9/10 (young/adult/elder);
    // other species 0.
    uint32_t GetAgeCategory() override;
    // Slot 20, 0x51aa60. GetAgeCategory(), with young adult (14) folded into adult (0).
    uint32_t GetLifeStage() override;
    // Slot 21, 0x51b0f0. 1 human, 2 large dog, 4 small dog, 8 cat (others 1).
    uint32_t BodyKind() override;
    // Slot 22, 0x51b080. One bit for the human age band of the age code (species not read): 0x20 baby,
    // 1 toddler, 2 child, 4 teen, 8 adult (0x40 young adult), 0x10 elder.
    uint32_t GetAgeFlag() override;
    // Slot 23, 0x51b0e0. 2 male, 1 any other gender code.
    uint32_t GetGenderFlag() override;
    // Slot 29, 0x51c040. Person Data 0x39 set and GetLinkedObjectInfo() (slot 68) found.
    uint8_t HasLinkedObjectInfo() override;
    // Slot 31, 0x51c0d0. Free will: with the simulation service present and PicksBestOnly() set, the service's
    // autonomy override, slot 55 or flag bit 0; otherwise flag bit 0 alone.
    uint8_t IsAutonomyEnabled() override;
    // Slot 35, 0x51b7d0. Person Data 0x4a, the flag word.
    uint16_t GetPersonFlags4A() override;
    // Slots 36-49 (0x51c0b0 ... 0x51bfe0): gender, species and age-band tests.
    uint8_t IsMale() override;
    uint8_t IsFemale() override;
    uint8_t IsHuman() override;
    uint8_t IsBaby() override;
    uint8_t IsToddler() override;
    uint8_t IsChild() override;
    uint8_t IsTeen() override;
    uint8_t IsYoungAdult() override;
    uint8_t IsAdult() override;
    uint8_t IsElder() override;
    uint8_t IsPet() override;
    uint8_t IsYoungPet() override;
    uint8_t IsPetCode19To50() override;
    uint8_t IsPetCodeAbove50() override;
    // Slot 51, 0x51c170. Motive 11 (through slot 13) below zero.
    uint8_t IsMotive11Negative() override;
    // Slot 52, 0x517f70. One bit per life stage (slot 20).
    uint32_t GetAgeMask() override;
    // Slot 54, 0x51c140. The person's object's TestFlags(2) (primary cTSObject slot 25).
    uint8_t IsSimObjectFlag2Set() override;
    // Slot 55, 0x51c130. Bit 3 of Person Data 0x9e.
    uint8_t GetPersonFlags9EBit3() override;
    // Slot 56, 0x51c0c0. Bit 11 of Person Data 0x54.
    uint8_t IsAutonomyForced() override;
    // Slots 60 / 61, 0x51b760 / 0x51b770. The action-string vectors of a running search (null outside one).
    void *GetActionStringInteractions() override;
    void *GetActionStringEntries() override;
    // Slot 66, 0x518d90. GetPersonData(0x39, 1).
    uint16_t GetPersonLinkFlag() override;
    // Slot 71, 0x518040 (ret 4). GetLinkedObjectInfo()'s name into `text`, when it is found.
    void GetLinkedObjectName(void *text) override;

    // ---- Linked, school and major constants; more Person Data (src/ts/cTSPersonSlice2.cpp) ----
    // Three objects are found by a GUID held in two Person Data words: the linked object (0x5a:0x59), the "school"
    // object (0x6c:0x6b) and the "major" object (0xab:0xaa; its index is the semester). "School", "major" and "semester"
    // are guesses from the shape (a teen/adult index, a 1..8 term count); the code only reads behaviour constants.
    // Slots 65 / 72 / 73 / 77 (0x519c50 / 0x5196c0 / 0x51b570 / 0x518db0). cTSPerson::GetLinkedConstant(0x100d /
    // 0x1002 / 0x1001 / 0x101a).
    int16_t GetLinkedConstant100D() override;
    int16_t GetLinkedConstant1002() override;
    int16_t GetLinkedConstant1001() override;
    int16_t GetLinkedConstant101A() override;
    // Slot 75, 0x51b120. With Person Data 0xc3 set, GetLinkedConstant1002() times Person Data 0xc4 (a full 32-bit
    // product); otherwise GetLinkedConstant(0x1005) for a cat and GetLinkedConstant(0x1000) for any other species
    // (those two in ax only: eax's high word is whatever the helper left).
    int32_t GetScaledLinkedConstant() override;
    // Slots 74 / 76 / 83 / 101 / 106 / 107 / 113 (0x51aa30 / 0x51b780 / 0x51b340 / 0x5187c0 / 0x518510 / 0x518d10 /
    // 0x51b790). GetPersonData(n, 1) for n = 0x3f / 0x45 / 0x38 / 4 / 0xad / 0xac / 0xc8.
    uint16_t GetPersonData3F() override;
    uint16_t GetPersonData45() override;
    uint16_t GetPersonData38() override;
    uint16_t GetPersonData04() override;
    uint16_t GetPersonDataAD() override;
    uint16_t GetPersonDataAC() override;
    uint16_t GetPersonDataC8() override;
    // Slots 80 / 86 / 98 (0x51ae30 / 0x51b390 / 0x518c60). The object info of the object whose GUID is Person Data
    // 0xa8:0xa7 / 0x6c:0x6b / 0xab:0xaa; null for GUID 0, no object table or no such object.
    ifaces::TokenObjectInfo *GetObjectInfoA8() override;
    ifaces::TokenObjectInfo *GetSchoolObjectInfo() override;
    ifaces::TokenObjectInfo *GetMajorObjectInfo() override;
    // Slots 82 / 84 / 85 (0x51b290 / 0x51b350 / 0x51b590). cTSPerson::GetSchoolConstant(0x101a / 0x1002 / 0x1001).
    int16_t GetSchoolConstant101A() override;
    int16_t GetSchoolConstant1002() override;
    int16_t GetSchoolConstant1001() override;
    // Slot 89, 0x51b370 (ret 4). GetSchoolObjectInfo()'s catalog name into `out`; false when there is none.
    bool CopySchoolName(void *out) override;
    // Slots 96 / 97, 0x518c40 / 0x518c20 (ret 4). GetMajorObjectInfo()'s catalog name / text into `out`; false when
    // there is none.
    bool CopyMajorName(void *out) override;
    bool CopyMajorText(void *out) override;
    // Slot 92, 0x518400. Major constant 0x1002 at the current semester.
    int16_t GetMajorConstant1002() override;
    // Slot 93, 0x518330. Major constant 0x1003 at the current semester plus GetMajorConstant1002() (16-bit sum).
    int16_t GetMajorConstant1003Total() override;
    // Slot 94, 0x518d20. (GetSemester() + 1) / 2.
    int32_t GetSemesterYear() override;
    // Slot 95, 0x518cc0. Person Data 0xae clamped to 1..8.
    int32_t GetSemester() override;
    // Slot 100, 0x518ab0. 13 - i for the first i in 0..11 whose major constant (0x2008, i) is at most
    // GetPersonData04(); 0 when none is.
    int16_t RankPersonData04() override;
    // Slot 102, 0x518840. u + 1 for the first u in 0..8 whose major constant 0x1021 + u is above 999; else 0.
    int32_t FindMajorConstantAbove999() override;
    // Slot 103, 0x5187d0. The low nibble of Person Data 0xad's high byte, bit-reversed, plus one (1..16).
    int32_t GetReversedADNibble() override;
    // Slot 104, 0x518810. Major constant 0x1020 + GetReversedADNibble() at the current semester.
    int16_t GetMajorConstantForAD() override;
    // Slot 105, 0x518960 (ret 4). The major constant (current semester) a key 0x1004 ... 0x100b maps to; 0 for 0x100a
    // and any other key.
    int16_t GetMajorConstantForKey(uint32_t key) override;
    // Slots 108 / 109 / 112 (0x518cf0 / 0x5187a0 / 0x518270). Major constant 0x2002 at index 0 / 4 / 1.
    int16_t GetMajorConstant2002_0() override;
    int16_t GetMajorConstant2002_4() override;
    int16_t GetMajorConstant2002_1() override;
    // Slot 110, 0x518a40. 3, 2 or 1 as Person Data 0x53 reaches major constant (0x2004, 2), (0x2004, 1) or
    // (0x2004, 0); 0 below them all.
    int16_t RankPersonData53() override;
    // Slot 111, 0x5180f0. As RankPersonData04 with GetMajorConstant2002_1() for the value.
    int16_t RankMajorConstant2002() override;
    // Slots 116 / 117 / 118 (0x51aa70 / 0x51ac50 / 0x51a970). The words slots 119 / 120 / 121 store.
    uint16_t GetTargetObjectId() override;
    uint16_t GetTargetContainerId() override;
    uint16_t GetUnidentified5B6() override;
    // Slots 119 / 120, 0x520bb0 / 0x520bc0 (ret 4). Store the argument's low word in mTargetObjectId /
    // mTargetContainerId (the reach code in src/sg/AnimatableReach.cpp sets them).
    void SetTargetObjectId(uint32_t objectId) override;
    void SetTargetContainerId(uint32_t objectId) override;

    // ---- Interaction queues, reactions, inventories and extra bits (src/ts/cTSPersonSlice3.cpp) ----
    // Slot 125, 0x512a30 (ret 4). 1 for a human with neither Person Data 0x9e bit 3 nor forced autonomy; otherwise the
    // "petActionCancel" setting (false without the settings service). The argument is not read.
    uint8_t CanCancelInteraction(uint32_t interactionId) override;
    // Slot 127, 0x512e70. The low word of the action queue's size.
    uint16_t GetActionQueueCount() override;
    // Slot 128, 0x5127d0 (ret 4). Whether a pending interaction's priority is below `priority` (signed).
    uint8_t HasPendingBelowPriority(int32_t priority) override;
    // Slots 129 / 130, 0x5196f0 / 0x519740 (ret 4). Pending / action queue entry `index`; null past the end.
    cITSInteraction *GetPendingAt(uint32_t index) override;
    cITSInteraction *GetActionAt(uint32_t index) override;
    // Slots 131 / 132 / 133, 0x519bf0 / 0x518d80 / 0x518da0.
    cITSInteraction *GetPreviousInteraction() override;
    cITSInteraction *GetCurrentInteraction() override;
    cITSInteraction *GetSelectedInteraction() override;
    // Slot 134, 0x512e50. The number of reactions.
    int32_t GetStackObjectCount() override;
    // Slots 135 / 136, 0x51a8d0 / 0x51a910 (ret 4). Reaction `index`'s object (null) / word (-1) when out of range.
    cTSObject *GetStackObjectAt(int32_t index) override;
    int16_t GetStackObjectWordAt(int32_t index) override;
    // Slot 137, 0x51b7f0 (ret 4). Whether a reaction's object has id `objectId` (low word).
    uint8_t IsInteractingWith(uint32_t objectId) override;
    // Slot 138, 0x5212f0. With Person Data 0x47 clear: the selected or current interaction has flag 8, or the front
    // pending interaction's priority beats Person Data 0x21.
    bool HasPendingInterrupt() override;
    // Slot 140, 0x520a00 (ret 4). Stores the low byte in mCutShort.
    void SetUnidentified2EC(uint32_t value) override;
    // Slot 141, 0x51bd70 (ret 4). Recomputes mCutShort from the current interaction: its extra person's flag
    // (when `followExtraObject`), else flag 8 with nothing pending, else a pending priority above 50 over a current one
    // of at most 50.
    void UpdateUnidentified2EC(bool followExtraObject) override;
    // Slot 142, 0x518d40. The newest reaction's object; the person itself when there is none.
    void *GetAnimDefSource() override;
    // Slots 145 / 146, 0x5197a0 (one body). The neighbourhood's inventory for the person's Sim row.
    ifaces::cITSInventory *GetInventory() override;
    ifaces::cITSInventory *GetSimInventory() override;
    // Slot 147, 0x519c00 (ret 0xc). Copies the three action parameters out.
    void GetActionParameters(uint32_t *a, uint32_t *b, int32_t *c) override;
    // Slot 149, 0x5126f0 (ret 4). Hands a temporary object the person made to its routing aggregate, when it has one.
    void SetTemporaryObject(uint32_t objectId) override;
    // Slots 151 / 152, 0x520880 / 0x520860 (ret 4). Store the low word in mKnownInfluence / mKnownInfluenceLevel and in
    // Person Data 0xb2 / 0xb0.
    void SetMirroredDataB2(uint32_t value) override;
    void SetMirroredDataB0(uint32_t value) override;
    // Slot 153, 0x512b50 (ret 4). Runs the object's "CT - Can Be Put In Personal Inventory" tree, then (when it
    // passes) the global check tree, each with the Sim row as parameter 0.
    uint8_t CanPutInPersonalInventory(int32_t objectId) override;
    // Slots 154 / 157 / 158 (0x512df0 / 0x519430 / 0x520080). The object table's record calls with the person's group.
    int32_t StoreObjectRecords(uint32_t objectId) override;
    uint8_t ReadObjectRecordIds(int32_t recordId, void *outIds) override;
    uint8_t DeleteObjectRecords(uint32_t objectId) override;
    // Slots 155 / 156, 0x512e80 / 0x512fd0 (ret 4). Loads the object of record `recordId` from the Sim's / the current
    // lot's inventory, placed at the 1-based position of its token (0 when absent).
    int16_t LoadFromSimInventory(int32_t recordId) override;
    int16_t LoadFromLotInventory(int32_t recordId) override;
    // Slot 160, 0x51e7f0. In a neighbourhood of kind 2, decrements Person Data 0xac while it is above -10.
    void DecayPersonDataAC() override;
    // Slot 162, 0x519c40 (ret 0xc). The learned behaviours' Collect.
    void CollectLearnedBehaviors(ServiceRefVector *out, uint32_t kinds, int32_t minimumScore) override;
    // Slot 161, 0x51b7e0 (ret 4). The learned behaviours' HasKind.
    bool HasLearnedBehaviorOfKind(uint32_t kinds) override;
    // Slot 163, 0x518d30 (ret 4). The learned behaviours' CollectRequiredCommands.
    void CollectRequiredCommands(ServiceRefVector *out) override;
    // Slot 164, 0x51c030. The learned behaviours' IsTargetCoolingDown.
    bool IsTargetCoolingDown() override;
    // Slot 165, 0x51b620. The first of four thresholds (global BCON 0x17f) Person Data 0x14 reaches, 4 if none.
    int32_t RankPersonData14() override;
    // Slot 166, 0x523f40. Sets the portal point offset of a young or adult pet by species.
    void ApplyPetScale() override;
    // Slots 167 / 168, 0x522430 / 0x51c1e0 (ret 4). Set / test bit `bit` of the 64-bit pair mExtraWord1:mExtraWord2.
    void SetExtraBit(uint32_t bit) override;
    bool TestExtraBit(uint32_t bit) override;
    // Slots 170 / 171, 0x51b7a0 / 0x5212c0. mExtraWord1 for 1, mExtraWord2 for 2 (others: 0 / nothing).
    uint32_t GetExtraWord(int32_t which) override;
    void SetExtraWord(int32_t which, uint32_t value) override;

    // ---- Nearby people and objects, school texts and influence (src/ts/cTSPersonSlice5.cpp) ----
    // Slot 25, 0x519d90 (ret 0xc). Steps `id` to the next close person after it that is in the object table and not
    // hidden (flag 0x10000), and gives its distance and the angle to it relative to the person's facing. False at
    // the end of the list, for a missing id or object.
    uint8_t GetNextClosePerson(uint16_t *id, float *distance, float *angle) override;
    // Slot 26, 0x51a020 (ret 8). Steps `id` (0 starts) to the next visible object; rebuilds the visible list first
    // when it is dirty and a walk starts, scanning the tiles in front of the Sim within `radius` (at most 16).
    bool GetNextVisibleObject(int16_t *id, int16_t radius) override;
    // Slot 27, 0x5194a0 (ret 4). The Sim row a token of the given inventory (the Sim's own when null) links to, other
    // than the person's own; 0 when none (or the feature bit is off).
    uint16_t FindLinkedSimRow(ifaces::cITSInventory *inventory) override;
    // Slot 28, 0x519cd0 (ret 4). Motive 3 mapped from -100..100 onto 0..divisor.
    int32_t GetScaledMotive3(uint32_t divisor) override;
    // Slot 64, 0x5191d0. The influence still available at the person's career level (BCON 0x143), less what the
    // relationships use (plus the "Simply Influential" bonus, BCON 0x156); never negative.
    uint16_t GetAvailableInfluence() override;
    // Slot 81, 0x51ae90. The text (string table 0x93) of the object whose GUID is Person Data 0xa8:0xa7, at the entry
    // Person Data 0xa9 picks (female variants offset by BCON 0x1019); null when there is no such object.
    const char *GetInfoA8Text() override;
    // Slots 87 / 88, 0x51b3f0 / 0x51b2b0 (ret 4). Texts 1 / 2 of the school object's string table 0x93.
    bool GetSchoolText1(cIGZString *out) override;
    bool GetSchoolText2(cIGZString *out) override;
    // Slots 90 / 91, 0x518360 / 0x518290 (ret 4). The current semester's two texts of the major object's table 0x93.
    bool GetMajorSemesterText1(cIGZString *out) override;
    bool GetMajorSemesterText2(cIGZString *out) override;
    // Slot 99, 0x518520 (ret 0x10). Person Data 0x53 (0..1000) interpolated between `low` and `high` through `middle`
    // at the major's constant, in tenths, into `out`.
    bool InterpolatePersonData53(float low, float high, float middle, int16_t *out) override;
    // Slots 114 / 115, 0x51aa80 / 0x51ac60. The GUID of the running primitive's target object / container when it is
    // opcode 0x74, else the running tree's owner.
    uint32_t GetRunningTargetObjectGuid() override;
    uint32_t GetRunningTargetContainerGuid() override;

    // ---- Slice 8 pure-leaf cITSPerson methods (src/ts/cTSPersonSlice8.cpp) ----
    // Slot 53, 0x51bfb0: false when HasMarker0xCB(GetPersonObject()) is true and GscCheckStackObject returns 0; else true.
    bool PassesMarker0xCBCheck() override;
    // Slot 62, 0x51a7d0 (ret 4): linked object (Person Data 0x5a:0x59) BCON `id` at Person Data 0x39 + 1; 0 when absent.
    int16_t GetNextLinkedConstant(uint32_t id) override;
    // Slot 63, 0x518e60: linked object BCON 0x1003 at Person Data 0x39 + 1 minus inventory token adjustments (0x74bf3b69
    // / 0x53fea775), floored at 0.
    int16_t GetAdjustedNextLinkedConstant1003() override;
    // Slot 67, 0x5195a0: linked object (Person Data 0x5a:0x59) BCON 0x1019[0] female text offset; 0 when absent.
    int16_t GetLinkedFemaleTextOffset() override;
    // Slot 68, 0x519a40: object info of the linked object (Person Data 0x5a:0x59); null when absent.
    ifaces::TokenObjectInfo *GetLinkedObjectInfo() override;
    // Slots 69 / 70, 0x519aa0 / 0x5198e0: linked object STR# 0x93 entry Person Data 0x39 * 2 (+ 1 for slot 70; offset by
    // GetLinkedFemaleTextOffset() * 2 when female), stored in a per-slot function-local static cRZString; null when absent.
    const char *GetLinkedText1() override;
    const char *GetLinkedText2() override;
    // Slot 79, 0x51a980 (ret 4): autonomy ownership bias for `stackObject` from its key's use counters for this Sim row.
    float GetObjectBonus(cTSObject *stackObject) override;
    // Slot 143, 0x519c70 (ret 4): updates mood from inventory (false, false) and copies mUnidentified5BC into `out`.
    void CopyMoodEntries(MoodEntryVector *out) override;

    // ---- Slice 11a autonomy bias and ownership queries (src/ts/cTSPersonSlice11.cpp) ----
    // Slot 78, 0x517b90 (ret 8): autonomy bias multiplier for `interaction` on `stackObject` combining furious-Sim
    // preference, group-outing joinable multipliers, and spatial bias falloff regions.
    float GetInteractionFactor(ifaces::cTSObject *stackObject, cITSInteraction *interaction) override;
    // Slot 144, 0x51c530 (ret 4): true when this Sim has strictly more column-1 uses on `object` (summed across all
    // tiles for a multi-tile object) than every other Sim, provided attribute 0x19 bit 0 (single-tile) or the
    // linked-info definition field 0x19 bit 0 (multi-tile) is set.
    bool IsPrimaryOwnerOf(ifaces::cTSObject *object) override;

    // ---- Slice 10b queueing and cancelling interactions, autonomy bias inputs (src/ts/cTSPersonSlice10.cpp) ----
    // Slot 59, 0x522470 (ret 4): reads the furious Sims, the group and the bias regions again from the Sim's inventory.
    // The group's members are gathered only when `searching` (the low byte): a search for the next action starts with
    // true and ends with false.
    void SetSearching(uint32_t searching) override; // eax-ignored: void
    // Slot 122, 0x512120 (ret 4): gives the person an interaction. One that runs immediately (index -2, or its table
    // entry says so) is checked and its action tree is called on the spot. Any other goes into the action queue (a sub
    // queue interaction) or the pending queue: in front when it has flag 1, else at the end, cancelling the entries
    // from the first one of lower priority on. False when it is not taken.
    bool PushInteraction(cITSInteraction *interaction) override;
    // Slot 123, 0x51fa30 (ret 4): cancels the interaction with serial `serial`: the current one (asked to end, with
    // everything it queued), the selected one, or the queued ones. 1 when the person had it.
    uint8_t CancelInteraction(uint32_t serial) override;
    // Slot 150, 0x516fd0 (ret 8): the rooms the person can get to from `startRoom` replace what `outRooms` holds; none
    // without an object module or its room graph. Always 1.
    uint8_t CollectReachableRooms(ReachableRoomSet *outRooms, int32_t startRoom) override;

    // ---- Slice 11b the autonomy search's debug dump (src/ts/cTSPersonSlice11b.cpp) ----
    // Slot 24, 0x5144a0 (ret 0): while testing cheats are on, writes the last search (motives, scored and failed
    // interactions, the person's object, the lot's objects) to a tab-separated "<name><id>_ScoredInteractions_<ticks>.xls"
    // in the current folder and opens it with the shell, unless the debugger service holds reports back.
    void DumpScoredInteractions() override; // eax-ignored: void

private:
    // The part of slot 24 before the interactions: who searched, when, how it went and the motives.
    void DumpSearchSummary(cIGZOStream &out);
    // Slot 122 for an interaction that runs immediately.
    bool RunImmediately(cITSInteraction *interaction);
    // Slot 122 for the others: puts the interaction where it belongs in `queue`.
    void Enqueue(RefCountedDeque &queue, cITSInteraction *interaction);
    // The parts of slot 123.
    void CancelCurrent();
    bool CancelQueued(RefCountedDeque &queue, uint32_t serial);
    // Ends the linked chain of a queued interaction and tells the object it was stacked on (event 4).
    void CancelAndNotify(cITSInteraction *queued);

    // The cTSPerson this face belongs to (this - 0x2f0).
    cTSPerson *Person();

public:

    // Sub-relative layout (primary offset = sub-relative + 0x2f0). The mUnidentified* gaps are read by no
    // ported slot yet. The names of the search state follow simantics/PrimPerson.h's PrimPersonObject view.
    // Allocator boundary: every std::vector below uses std::allocator on both sides, the CRT process heap (the
    // game's own growth, e.g. 0x50db00 for mReactions, allocates through std::_Allocate_at_least_helper and frees
    // through the image's operator delete 0x824624; PersonVectors.h). The slots read them, clear them (which keeps the storage) and grow
    // mReactions (primary slot 345), so either side may free what the other grew; tested by
    // TSPerson_UnidentifiedSlot345Grows.
    // The fields without an initialiser are left as they are by the original's constructor too.
    int32_t mLastMotiveUpdateTick = 0;         // +0x004 (primary +0x2f4): last tick OnRunFinished updated motives/inventory mood
    std::vector<ActionRecord> mCandidates;     // +0x008 the checked interactions of the last search
    int32_t mSearchTick = 0;                   // +0x014
    float mSearchTime = 0.0f;                  // +0x018
    uint8_t mHasChoice = 0;                    // +0x01c
    uint8_t mPadAfterHasChoice[3];
    int32_t mChosenInput = 0;                  // +0x020
    std::vector<ScoreRecord> mCandidateScores; // +0x024 one per candidate
    cTSMotives mSnapshotA;                     // +0x030
    cTSMotives mSnapshotB;                     // +0x0bc
    int32_t mLifeStageAtSearch = 0;            // +0x148
    std::vector<ActionRecord> mRejected;       // +0x14c rejected candidates, kept while score recording is on
    // UNKNOWN: only the constructor is known to write these four; they repeat mSearchTick .. mChosenInput.
    int32_t mUnidentified158 = 0;              // +0x158
    float mUnidentified15C = 0.0f;             // +0x15c
    uint8_t mUnidentified160 = 0;              // +0x160
    uint8_t mPadAfterUnidentified160[3];
    int32_t mUnidentified164 = 0;              // +0x164
    std::vector<ScoreRecord> mRejectedScores;  // +0x168 one per rejected candidate
    // Two more motive snapshots, for the rejected candidates as mSnapshotA and mSnapshotB are for the others; slot 336
    // detaches all four. UNKNOWN: whether anything fills these two; no writer is known.
    cTSMotives mSnapshotC;                     // +0x174
    cTSMotives mSnapshotD;                     // +0x200
    // UNKNOWN: only the constructor is known to write it; it stands where mLifeStageAtSearch does for the first pair.
    int32_t mUnidentified28C = 0;              // +0x28c
    RecentActionVector mRecentActions;         // +0x290 recently started actions (newest expiry first)
    // The action-string vectors a search fills (lane 261217p: 0x4526a0 appends to both), null outside a search.
    void *mActionStringInteractions; // +0x29c (slot 60)
    void *mActionStringEntries;      // +0x2a0 (slot 61)
    // The interaction queues and slots (PrimPerson.h mQueueA ... mHistory), each holding a reference.
    PersonInteractionQueue mPendingQueue;     // +0x2a4 (slots 126, 128, 129)
    PersonInteractionQueue mActionQueue;      // +0x2b8 (slots 127, 130)
    cRZAutoRefCount<cITSInteraction> mCurrentInteraction; // +0x2cc (slot 132)
    cRZAutoRefCount<cITSInteraction> mPreviousInteraction; // +0x2d0 (slot 131)
    cRZAutoRefCount<cITSInteraction> mSelectedInteraction; // +0x2d4 (slot 133)
    PersonInteractionQueue mHistory;          // +0x2d8 finished interactions
    // The current interaction is to be cut short: one of a higher priority waits, or it is being cancelled (slot 141,
    // 0x51bd70). The animation primitives read it (slot 139) and fade their tracks out.
    uint8_t mCutShort;   // +0x2ec
    uint8_t mUnidentifiedAfter2EC[3];
    // The objects the person is reacting to, newest last (slots 134-137 and 142 read it; primary slot 345 pushes and
    // slot 9 of the cTSTreeSim face pops).
    std::vector<cTSPersonObjectRecord> mReactions; // +0x2f0
    PersonMotiveIncs mMotiveIncs;                  // +0x2fc the motive increments (PrimPerson.h's mMotives)
    cTSMotiveEffects mMotiveEffects;               // +0x308 the motive-scoring curves (cITSMotiveEffects face at +0x31c)
    // The reaction count when an interaction was selected / started (PrimPerson.h); slot 9 of the cTSTreeSim face drops
    // the interaction when the reactions fall back to it.
    uint16_t mReactionCountSelected; // +0x328
    uint16_t mReactionCountCurrent;  // +0x32a
    // The object ids of the people close / visible to this one, ascending signed int16_t (slot 25 walks mClosePeople;
    // primary slots 359 / 360 maintain both through GZServiceAllocator).
    PersonIdSet mClosePeople;   // +0x32c
    PersonIdSet mVisiblePeople; // +0x334
    // Notification gates set together (0x101) by slots 337 / 340: gate OnClosePeopleChanged / OnVisiblePeopleChanged.
    uint8_t mUnidentified33C = 0; // +0x33c
    uint8_t mUnidentified33D = 0; // +0x33d
    uint8_t mUnidentified33E[2];
    // The objects visible from this person, ascending by id, and each id's index in that list. Slot 26 rebuilds both
    // (clear, then push_back / insert, so the game's constructor and destructor and our growth share std::allocator
    // and the process heap) when mVisibleDirty is set and a walk starts, and clears the flag.
    std::vector<int16_t> mVisibleObjects;     // +0x340
    std::map<int16_t, int16_t> mVisibleIndex; // +0x34c
    uint8_t mVisibleDirty = 1;                // +0x354
    uint8_t mUnidentified355;
    union {
        uint16_t mPersonData[kPersonDataCount]; // +0x356 Person Data array (slot 10 indexes by word, slot 50 reads [0])
        struct {
            uint8_t mPersonDataPrefix[0x40];
            uint16_t mPicksBestOnly; // +0x396 (Person Data 0x20, tested nonzero by slot 30 / 0x51c210)
            uint8_t mPersonDataMidA[0x52];
            // Person Data 0x4a, the render display flags: slots 33 (0x51c0a0) and 34 (0x51c080) test bits 0 and 1.
            uint8_t mRenderDisplayFlags; // +0x3ea
            uint8_t mPersonDataMidB[0xa7];
            // Person Data 0x9e, the selection flags: with bit 1 the player cannot select the Sim (slot 32, 0x51c160).
            int16_t mSelectionFlags; // +0x492
        };
    };
    cRZAutoRefCount<ifaces::cITSMotives> mMotives; // +0x524 (slots 13-17)
    uint8_t mUnidentifiedAfterMotives[0x28];
    PersonRefVector mPending;           // +0x550 the interactions gathered for a search (counted)
    std::vector<ActionRecord> mChoices; // +0x55c the scored actions in the order they are tried
    // UNKNOWN: only the constructor is known to write these four; the same shape again as after mCandidates.
    int32_t mUnidentified568 = 0;       // +0x568
    float mUnidentified56C = 0.0f;      // +0x56c
    uint8_t mUnidentified570 = 0;       // +0x570
    uint8_t mPadAfterUnidentified570[3];
    int32_t mUnidentified574 = 0;       // +0x574
    ActionRecord *mChosen;              // +0x578 the record chosen (an element of mChoices), null if none
    PersonRefVector mRefsA;             // +0x57c (PrimPerson.h)
    PersonRefVector mRefsB;             // +0x588
    // Autonomy bias state read by GetInteractionFactor (slot 78, 0x517b90); CRT std::allocator layout matching
    // 0x511ef0 (mGroupJoinMembers operator[]) and 0x517b90 read-only scans of mAutonomyBiasRegions / mFuriousSimRows.
    std::vector<AutonomyBiasRegion> mAutonomyBiasRegions;                       // +0x594
    std::map<std::pair<int16_t, int16_t>, std::set<int16_t>> mGroupJoinMembers; // +0x5a0
    std::set<int16_t> mFuriousSimRows;                                          // +0x5a8
    int16_t mGroupLeaderSimRow = 0;                                             // +0x5b0
    uint16_t mTargetObjectId = 0xffff;    // +0x5b2 (slots 116 / 119): the object a reach is aimed at, 0xffff when cleared
    uint16_t mTargetContainerId = 0xffff; // +0x5b4 (slots 117 / 120): that object's container
    // The id of the object the last animation was aimed at: AnimatableStartAnimation sets it (slot 121, 0x520a60),
    // the audio's event modifiers read it (slot 118).
    uint16_t mAnimationTargetId = 0; // +0x5b6
    // Person Data 0x49 when the footprint was last built (slot 65 rebuilds the base footprint when it changed).
    uint16_t mFootprintPersonData49 = 0; // +0x5b8
    uint8_t mPadAfterFootprintWord[2];
    // Mood-modifier entries read by UpdateMoodFromEntries (0x5200d0) and cleared by OnDetach (slot 336).
    MoodEntryVector mUnidentified5BC; // +0x5bc
    EmbeddedString mActionName;             // +0x5c8 the chosen action's name (PrimPerson.h)
    // The parameters of the chosen action (FindBestAction.cpp): its interaction is given B and A (SetParameters), and
    // the object whose id is C as its group object.
    uint32_t mActionParameterA; // +0x5e8
    uint32_t mActionParameterB; // +0x5ec
    int32_t mActionParameterC;  // +0x5f0
    // The eight arguments the chosen action's tree is run with (slot 148, 0x519c30; PrimPerson.h's mActionArguments);
    // saved from version 0xa9 on.
    int16_t mActionArguments[8]; // +0x5f4
    uint8_t mInventoryMoodUpdated = 0;         // +0x604 (primary +0x8f4): set by UpdateMoodFromInventory (0x523970)
    uint8_t mPadAfterInventoryMood;            // +0x605
    // The influence level and influence (Person Data 0xb0 / 0xb2) the wants were last told about; slots 152 / 151
    // store them with the data.
    uint16_t mKnownInfluenceLevel = 0; // +0x606
    uint16_t mKnownInfluence = 0; // +0x608
    uint8_t mPadAfterMirrored[2];
    // UNKNOWN: a saved int32_t (Write 0x524440 / Read 0x51e9d0, from save version 0xb4 on); no other reader decompiled yet
    int32_t mUnidentified60C = 1;           // +0x60c
    cRZAutoRefCount<cTSLearnedBehaviors> mLearnedBehaviors; // +0x610 (slots 161-164)
    uint32_t mExtraWord1 = 0; // +0x614 (cleared by slot 169 / 0x512d50; GetExtraWord(1) / SetExtraWord(1))
    uint32_t mExtraWord2 = 0; // +0x618 (cleared by slot 169 / 0x512d50; GetExtraWord(2) / SetExtraWord(2))
};

static_assert(offsetof(cTSPersonITS, mPendingQueue) == 0x2a4, "mPendingQueue");
static_assert(offsetof(cTSPersonITS, mActionQueue) == 0x2b8, "mActionQueue");
static_assert(offsetof(cTSPersonITS, mCurrentInteraction) == 0x2cc, "mCurrentInteraction");
static_assert(offsetof(cTSPersonITS, mPreviousInteraction) == 0x2d0, "mPreviousInteraction");
static_assert(offsetof(cTSPersonITS, mSelectedInteraction) == 0x2d4, "mSelectedInteraction");
static_assert(offsetof(cTSPersonITS, mHistory) == 0x2d8, "mHistory");
static_assert(offsetof(cTSPersonITS, mReactions) == 0x2f0, "mReactions");
static_assert(sizeof(std::vector<cTSPersonObjectRecord>) == 12, "mReactions layout (first, last, end)");
static_assert(offsetof(cTSPersonITS, mCandidates) == 0x8, "mCandidates");
static_assert(offsetof(cTSPersonITS, mCandidateScores) == 0x24, "mCandidateScores");
static_assert(offsetof(cTSPersonITS, mSnapshotA) == 0x30, "mSnapshotA");
static_assert(offsetof(cTSPersonITS, mSnapshotB) == 0xbc, "mSnapshotB");
static_assert(offsetof(cTSPersonITS, mRejected) == 0x14c, "mRejected");
static_assert(offsetof(cTSPersonITS, mRejectedScores) == 0x168, "mRejectedScores");
static_assert(offsetof(cTSPersonITS, mSnapshotC) == 0x174, "mSnapshotC");
static_assert(offsetof(cTSPersonITS, mSnapshotD) == 0x200, "mSnapshotD");
static_assert(offsetof(cTSPersonITS, mRecentActions) == 0x290, "mRecentActions");
static_assert(offsetof(cTSPersonITS, mMotiveIncs) == 0x2fc, "mMotiveIncs");
static_assert(offsetof(cTSPersonITS, mMotiveEffects) == 0x308, "mMotiveEffects");
static_assert(offsetof(cTSPersonITS, mReactionCountSelected) == 0x328, "mReactionCountSelected");
static_assert(offsetof(cTSPersonITS, mReactionCountCurrent) == 0x32a, "mReactionCountCurrent");
static_assert(offsetof(cTSPersonITS, mClosePeople) == 0x32c, "mClosePeople");
static_assert(offsetof(cTSPersonITS, mVisiblePeople) == 0x334, "mVisiblePeople");
static_assert(offsetof(cTSPersonITS, mUnidentified33C) == 0x33c, "mUnidentified33C");
static_assert(offsetof(cTSPersonITS, mVisibleObjects) == 0x340, "mVisibleObjects");
static_assert(offsetof(cTSPersonITS, mVisibleIndex) == 0x34c, "mVisibleIndex");
static_assert(offsetof(cTSPersonITS, mVisibleDirty) == 0x354, "mVisibleDirty");
static_assert(offsetof(cTSPersonITS, mPending) == 0x550, "mPending");
static_assert(offsetof(cTSPersonITS, mChoices) == 0x55c, "mChoices");
static_assert(offsetof(cTSPersonITS, mChosen) == 0x578, "mChosen");
static_assert(offsetof(cTSPersonITS, mFootprintPersonData49) == 0x5b8, "mFootprintPersonData49");
static_assert(offsetof(cTSPersonITS, mUnidentified5BC) == 0x5bc, "mUnidentified5BC");
static_assert(offsetof(cTSPersonITS, mActionName) == 0x5c8, "mActionName");
static_assert(offsetof(cTSPersonITS, mActionParameterA) == 0x5e8, "mActionParameterA");
static_assert(offsetof(cTSPersonITS, mActionParameterC) == 0x5f0, "mActionParameterC");
static_assert(offsetof(cTSPersonITS, mLastMotiveUpdateTick) == 0x4, "mLastMotiveUpdateTick");
static_assert(offsetof(cTSPersonITS, mInventoryMoodUpdated) == 0x604, "mInventoryMoodUpdated");
static_assert(offsetof(cTSPersonITS, mKnownInfluenceLevel) == 0x606, "mKnownInfluenceLevel");
static_assert(offsetof(cTSPersonITS, mKnownInfluence) == 0x608, "mKnownInfluence");
static_assert(offsetof(cTSPersonITS, mLearnedBehaviors) == 0x610, "mLearnedBehaviors");
static_assert(offsetof(cTSPersonITS, mCutShort) == 0x2ec, "mCutShort");
static_assert(offsetof(cTSPersonITS, mPersonData) == 0x356, "mPersonData");
static_assert(offsetof(cTSPersonITS, mActionStringInteractions) == 0x29c, "mActionStringInteractions");
static_assert(offsetof(cTSPersonITS, mActionStringEntries) == 0x2a0, "mActionStringEntries");
static_assert(offsetof(cTSPersonITS, mMotives) == 0x524, "mMotives");
static_assert(offsetof(cTSPersonITS, mPicksBestOnly) == 0x396, "mPicksBestOnly");
static_assert(offsetof(cTSPersonITS, mRenderDisplayFlags) == 0x3ea, "mRenderDisplayFlags");
static_assert(offsetof(cTSPersonITS, mSelectionFlags) == 0x492, "mSelectionFlags");
static_assert(offsetof(cTSPersonITS, mAutonomyBiasRegions) == 0x594, "mAutonomyBiasRegions");
static_assert(sizeof(decltype(cTSPersonITS::mAutonomyBiasRegions)) == 12, "mAutonomyBiasRegions size");
static_assert(offsetof(cTSPersonITS, mGroupJoinMembers) == 0x5a0, "mGroupJoinMembers");
static_assert(sizeof(decltype(cTSPersonITS::mGroupJoinMembers)) == 8, "mGroupJoinMembers size");
static_assert(offsetof(cTSPersonITS, mFuriousSimRows) == 0x5a8, "mFuriousSimRows");
static_assert(sizeof(decltype(cTSPersonITS::mFuriousSimRows)) == 8, "mFuriousSimRows size");
static_assert(offsetof(cTSPersonITS, mGroupLeaderSimRow) == 0x5b0, "mGroupLeaderSimRow");
static_assert(offsetof(cTSPersonITS, mTargetObjectId) == 0x5b2, "mTargetObjectId");
static_assert(offsetof(cTSPersonITS, mTargetContainerId) == 0x5b4, "mTargetContainerId");
static_assert(offsetof(cTSPersonITS, mAnimationTargetId) == 0x5b6, "mAnimationTargetId");
static_assert(offsetof(cTSPersonITS, mActionArguments) == 0x5f4, "mActionArguments");
static_assert(sizeof(cTSPersonITS::mActionArguments) == 0x10, "mActionArguments size");
static_assert(offsetof(cTSPersonITS, mUnidentified60C) == 0x60c, "mUnidentified60C");
static_assert(offsetof(cTSPersonITS, mExtraWord1) == 0x614, "mExtraWord1");
static_assert(offsetof(cTSPersonITS, mExtraWord2) == 0x618, "mExtraWord2");
static_assert(offsetof(cTSPersonITS, mUnidentified158) == 0x158, "mUnidentified158");
static_assert(offsetof(cTSPersonITS, mUnidentified28C) == 0x28c, "mUnidentified28C");
static_assert(offsetof(cTSPersonITS, mUnidentified568) == 0x568, "mUnidentified568");
static_assert(sizeof(cTSPersonITS) == 0x61c, "cTSPersonITS layout");

// The primary object: a cTSObject followed by the cITSPerson face. The compiler's vtables take the place of the game's 0xdced48
// (+0), 0xdcf30c (+4), 0xdcf3d8 (+8), 0xdcf3f4 (+0x74) and 0xdcf430 (+0x2f0).
class cTSPerson : public cTSObject {
public:
    static constexpr uint32_t kIidTSPerson = 0x99c7f5b;
    static constexpr uint32_t kIidITSPerson = cITSPerson::kIid;

    // 0x510c50 (ret 8): the object, the face's fields, then what a new person holds: two fresh interactions, its motives, the
    // routing aggregate (tied to this object and kept as a component) and the learned behaviours.
    cTSPerson(cITSObjectSelector *selector, ObjectRegistry *registry);
    // 0x511990; the deleting destructor 0x512090 is slot 3 of the +8 face.
    ~cTSPerson() noexcept override;

    // Slot 0, 0x51e870 (ret 8): kIidTSPerson answers this object, kIidITSPerson the cITSPerson face; other ids are
    // cTSObject's.
    bool QueryInterface(uint32_t iid, void **out) override;
    // Slots 1 / 2, 0x512780 / 0x51fa00: jumps to cTSObject's.
    uint32_t AddRef() override;
    uint32_t Release() override;

    // The slots whose bodies are in src/simantics: 198 (0x51da50, PersonInit.cpp), 332 (0x51e4c0) and the tree sim face's 7
    // (0x51b870; both PrimDispatch.cpp).
    void InitializeObject(uint32_t argument) override;
    uint8_t RunPrimitive(void *frame, void *node, int32_t *result) override;
    uint16_t ReadOperand(uint32_t kind, uint32_t id, void *dest, void *floatDest, void *zeroed, uint32_t clearFlag,
                         uint32_t unused) override;

    // A person walks freely and keeps no obstacle of its own in the routing map, so three of cTSObject's slots do nothing:
    // 234 (0x300a0), 330 (0x140fe0) and 331 (0x147480), bodies folded with other empty functions.
    void SetWalkPending(uint8_t pending) override;
    void PlaceFootprintRects() override;
    uint8_t UnplaceFootprintRects() override;

    // The tree sim face's slots 9 and 36 (src/ts/cTSPersonSlice4.cpp).
    // 0x5213b0: after a frame pops, drops the reactions the frame stack has left, drops the selected interaction when the
    // reactions fall back to it, and once they reach the current interaction's count starts the next interaction (an idle
    // one, or the newest from the history).
    void OnFramePopped() override;
    // 0x51b840 (ret 0xc): recomputes the face's flag byte (cITSPerson slot 141), then the base run.
    uint8_t RunToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart) override;

    // Behaviour constant `id` (BCON id) of three objects the face slots read (src/ts/cTSPersonSlice2.cpp). Each
    // answers 0 when the object or its constants resource is missing. GetMajorConstant does not check the behaviour of
    // the major object for null, as the original does not; no known valid state reaches a null one.
    // 0x5197d0 (ret 4). The linked object (GUID Person Data 0x5a:0x59, found in the object table): constant `id` of its
    // tree owner at index Person Data 0x39. The table is not checked for null.
    int16_t GetLinkedConstant(uint32_t id);
    // 0x51b170 (ret 4). As GetLinkedConstant for the school object (GUID 0x6c:0x6b) at index IsTeen().
    int16_t GetSchoolConstant(uint32_t id);
    // 0x518420 (ret 8). Constant `id` of GetMajorObjectInfo()'s behaviour at `index`; -1 means GetSemester().
    int16_t GetMajorConstant(uint32_t id, int32_t index);

    // ---- The slots cTSPerson adds after cTSObject's 359, in vtable order ----
    // Slot 359, 0x522e40 (cTSPersonSlice6.cpp): updates mITS.mClosePeople (+0x61c) against all persons and notifies
    // OnClosePeopleChanged.
    virtual void UpdateClosePeople(); // eax-ignored: void
    // Slot 360, 0x523fe0 (cTSPersonSlice6.cpp): updates mITS.mVisiblePeople (+0x624) against all persons and notifies
    // OnVisiblePeopleChanged.
    virtual void UpdateVisiblePeople(); // eax-ignored: void
    // Slots 361 / 362, 0x522110 / 0x522300 (ret 8; simantics/PrimPerson.cpp): the person's primitives 0x1d and 0x25.
    virtual uint32_t SetMotiveDelta(void *frame, const PrimParamView *param);
    virtual uint32_t TestInteractingWith(void *frame, const PrimParamView *param);
    // Slots 363 / 364, 0x51d6f0 / 0x51e670 (ret 0xc; cTSPersonSlice5.cpp): run the tree owner's "CT - Close People List
    // Changed" / "CT - Visible People List Changed" tree, when it has one, with the three values as parameters.
    virtual void OnClosePeopleChanged(uint32_t a, uint32_t b, uint32_t c);
    virtual void OnVisiblePeopleChanged(uint32_t a, uint32_t b, uint32_t c);
    // Slot 365, 0x51da20 (cTSPersonSlice5.cpp): tells the want/fear service about this person.
    virtual void NotifyWantFearService();
    // Slot 366, 0x51b5b0 (ret 4; cTSPersonSlice5.cpp): with option bit 0x80 and an object whose owner id is 0, the constant
    // of the person's rank (RankPersonData14) in percent; else 1.
    virtual float GetRankScale(cTSObject *object);
    // Slot 367, 0x517030 (ret 8; cTSPersonSlice11.cpp): BFS of rooms reachable from `startRoom` via partition adjacency and
    // passable portals (cEdithObjectModule group 0xf), inserting each reachable room id into `outRooms`. Always true.
    virtual bool CollectReachableRooms(ReachableRoomSet *outRooms, int32_t startRoom);

    // The primary slots cTSPerson overrides on cTSObject (src/ts/cTSPersonSlice4.cpp). Each override is marked
    // `override` and hooked via cTSPersonAdapters; base calls name cTSObject's member directly.
    // Slot 5, 0x519480: the save record class, 'PERS'.
    uint32_t GetGZCLSID() override;
    // Slot 37, 0x520a10 (ret 4): changes the level only when the word differs from the current one (GetCategory).
    uint32_t SetLevel(uint32_t level) override;
    // Slot 65, 0x518e00 (ret 8): the footprint rectangles; a change in Person Data 0x49 since the last call marks the
    // base footprint for rebuilding first.
    void *GetFootprintRects(const float *position, const uint32_t *facingNotch) override;
    // Slot 119, 0x512b30: true while bit 3 of Person Data 0x44 is set, else cTSObject's test.
    uint32_t HasStateFlags14() override;
    // Slots 211 / 212, 0x51db40 / 0x51d860: tell the routing aggregate (its slot 3 / 4), then cTSObject's event.
    uint32_t NotifyObjectEventA() override;
    uint32_t NotifyObjectEventB() override;
    // Slot 299, 0x518060 (ret 8): the display name into `text`: the neighbour's name for the Sim row, unless
    // `skipOwner` asks for the object's own name or the neighbour is missing.
    void GetNameInto(cIGZString *text, bool skipOwner) override;
    // Slot 335, 0x522340: cancels the linked chains of the current interaction and of every pending one.
    void UnidentifiedSlot335() override;
    // Slot 336, 0x51df90: on detach, drops every interaction, search result and reaction the person holds.
    void OnDetach() override;
    // Slot 337, 0x51dd40 (ret 4): resets the Person Data (keeping four words), seeds the default personality when it
    // is all zero, copies the neighbour back and reloads the motive curves. Never skips the reset.
    bool ShouldSkipReset(uint32_t flag) override;
    // Slot 340, 0x51dbd0 (ret 4): copies the neighbour in, deletes a transient person, drops use-counter entries of
    // persons (object kind 2) before phase 50 and reloads the motive curves.
    void OnPhaseAdvance(uint32_t phase) override;
    // Slot 341, 0x51dd10: copies the person back to its neighbour.
    void UnidentifiedSlot341() override;
    // Slot 345, 0x51d8f0 (ret 8): pushes a reaction to `object` at the current frame and counts it on the object
    // (attribute 0x3e); `setsGroupObject` also makes it the group object of the selected (else current) interaction.
    void UnidentifiedSlot345(cTSObject *object, uint32_t setsGroupObject) override;

    // Helpers of the slots above (hooked at their RVAs).
    // 0x51c250: loads the motive-scoring curves (global table, the private tree source or the age category) and, with
    // testing cheats and the dumpCurves switch, writes them to "<age>EffectWeights.txt".
    void LoadMotiveCurves();
    // 0x514d80 / 0x514e90: pops the front of the pending / action queue, cancels its linked chain, tells its stack
    // object (event 4) and clears its object ids.
    void CancelFrontPending();
    void CancelFrontAction();

    // Slot 334, 0x51c800 (ret 4; Slice 10b, src/ts/cTSPersonSlice10.cpp): the person's part of a reset. Without
    // `removedObject` the person itself is reset: its reactions are unwound, it is put back on a tile where it may
    // stand, its main tree starts again with a fresh interaction and both queues are emptied. With one, the same only
    // when the person is reacting to or using that object; the interactions that name it are cancelled either way.
    // Always true: cTSObject's own reset is not wanted.
    bool HandleObjectReset(ifaces::cTSObject *removedObject) override;

    // What slots 363 and 364 share: runs the tree owner's tree of that name with this person as the stack object
    // and the Sim's object as the one that runs it.
    void RunPeopleChangedTree(const char *tree, uint32_t a, uint32_t b, uint32_t c);

    // Slice 6 (src/ts/cTSPersonSlice6.cpp).
    // 0x5200d0: computes Person Data 0x36 from the mood entries at mITS.mUnidentified5BC (+0x8ac).
    void UpdateMoodFromEntries(); // eax-ignored: void (tail call to SetPersonData)

    // Slice 7 (src/ts/cTSPersonSlice7.cpp).
    // Slot 343, 0x51e320 (ret 8): post-run tick handler — marks visible objects dirty, updates motives/inventory mood
    // every 60 ticks, ticks motive increments/learned behaviors/action stats, refreshes close & visible people, and
    // notifies the want/fear service when mirrored Person Data 0xb0 or 0xb2 changed.
    void OnRunFinished(uint32_t tick, uint32_t succeeded) override; // eax-ignored: void
    // 0x523970 (ret 8): optionally prunes (>1000 tokens) and steps mood-modifier inventory tokens, rebuilds
    // mITS.mUnidentified5BC (+0x8ac), updates Person Data 0x36, and optionally posts message 0xea990d2.
    void UpdateMoodFromInventory(bool tickTokens, bool sendMessage); // eax-ignored: void

    // Slice 8 (src/ts/cTSPersonSlice8.cpp).
    // Slot 170, 0x51e7e0 (ret 8): forwards to cTSObject::SetFacing.
    void SetFacing(int32_t *facing, uint32_t flag) override;
    // Slot 171, 0x520a90 (ret 0xc): forwards to cTSObject::SetPosition.
    void SetPosition(nTSWorld::WorldPoint *position, float height, uint32_t flags) override;
    // Slot 259, 0x513170: in kind 5/6/7 neighbourhoods decrements Person Data 0xc8 while > -10, then calls
    // cTSObject::DecayNeedStep and UpdateMoodFromInventory(true, true).
    void DecayNeedStep() override;
    // 0x54b020 (__cdecl): whether `target`'s attribute table answers 0xd07b9ce9 to flag 0xcb (called by slot 53).
    static bool __cdecl HasMarker0xCB(ifaces::cTSObject *target);

    // Slice 9 (src/ts/cTSPersonSlice9.cpp): the person's part of a saved lot.
    // Slot 3, 0x524440 (ret 4): the object, then the motives, Person Data, interactions, reactions, motive increments
    // and the chosen action. True when the stream reports no error.
    bool Write(ifaces::cIGZOStream *stream) override;
    // Slot 4, 0x51e9d0 (ret 4): reads what Write or an older version of the game wrote (the save version is the
    // stream's metadata); values the version does not have get their defaults. True when the stream reports no error.
    bool Read(ifaces::cIGZIStream *stream) override;

    // 0x51f7a0 (ret 4): reads past the block that precedes the motives in a save. Since format 2 it is only a tag and
    // the format number; older saves hold values and strings the person no longer has.
    void SkipLegacyBlock(cIGZIStream *stream);

    // Slice 10a (src/ts/cTSPersonSlice10Prereqs.cpp).
    // 0x5224d0 (ret 4): mITS.mAutonomyBiasRegions from the furious, group and attraction tokens of `inventory`, one
    // region around each Sim they name who is available on the lot. None when the bias is turned off, this person is not
    // available or there is no inventory (`inventory` may be null).
    void RebuildAutonomyBiasRegions(cITSInventory *inventory); // eax-ignored: void

    // Slice 10b (src/ts/cTSPersonSlice10.cpp): the other two parts of cITSPerson slot 59. Both leave nothing behind when
    // the autonomy bias is turned off, the person is not available or there is no inventory (`inventory` may be null).
    // 0x522ab0 (ret 4): mITS.mFuriousSimRows from the furious tokens, without the person's own Sim row.
    void RebuildFuriousSimRows(cITSInventory *inventory); // eax-ignored: void
    // 0x522c80 (ret 8): mITS.mGroupLeaderSimRow, the Sim whose group the person goes out with, and, when `gatherMembers`
    // (the low byte), mITS.mGroupJoinMembers: who else of that group does what on the lot.
    void RebuildGroup(cITSInventory *inventory, uint32_t gatherMembers); // eax-ignored: void

    // Slice 11b (src/ts/cTSPersonSlice11b.cpp): the parts of cITSPerson slot 24's dump.
    // 0x5131e0 (ret 0xc): the header, the row and the advertisement table of one interaction of the last search: number
    // `index` of the scored ones (mITS.mCandidates), or of the failed ones (mITS.mRejected) when `scored` is false.
    void DumpScoredInteraction(uint32_t index, cIGZOStream *stream, bool scored); // eax-ignored: void
    // 0x54a890 (__cdecl): the debug name of motive `motive` (0..15), "Invalid motive ID" for any other.
    static const char *__cdecl GetMotiveDebugName(uint32_t motive);

private:
    // Whether the bias of autonomous choices by furious Sims, groups and attraction applies to this person now.
    bool HasAutonomyBias();

    // The steps of slot 334.
    bool IsInvolvedWith(ifaces::cTSObject *object);
    void ResetActivity(bool notifyObjects);
    void UnwindReactions(bool notifyObjects);
    void PutBackOnLot(bool notifyObjects);
    void DropInteractionsWith(ifaces::cTSObject *object);

public:
    cTSPersonITS mITS; // +0x2f0
};
static_assert(sizeof(cTSPerson) == 0x90c, "cTSPerson layout");
static_assert(offsetof(cTSPerson, mITS) == 0x2f0, "cTSPerson layout");

// Hook entry points for the person's own constructor and destructors (src/ts/cTSPersonCtor.cpp), and for ActionStatsRecord's
// and ActionMotiveSnapshot's (src/hook/tables/cTSPerson.cpp, linked into both ts2host and difftest).
struct cTSPersonHookAdapters {
    // 0x510c50 / 0x511990 / 0x512090.
    static cTSPerson *__fastcall Construct(void *memory, void *, cITSObjectSelector *selector, ObjectRegistry *registry);
    static void __fastcall Destruct(cTSPerson *self, void *);
    static cTSPerson *__fastcall DeletingDestructor(cTSPerson *self, void *, uint32_t flags);
    static ActionStatsRecord *__fastcall ConstructActionStatsRecord(void *memory, void *,
                                                                    const ActionStatsSource *source);
    static ActionMotiveSnapshot *__fastcall ConstructActionMotiveSnapshot(void *memory, void *,
                                                                          ifaces::cITSPerson *person);
    static void __fastcall DestructActionStatsRecord(ActionStatsRecord *self, void *);
};
