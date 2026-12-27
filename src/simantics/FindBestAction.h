#pragma once
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSInteraction.h"
#include "rz/GameAllocator.h"
#include "rz/RZMemory.h"
#include "rz/cRZString.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSTreeTableEntry.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

// The data model of the person's FindBestAction primitive (SimAntics opcode 0x03; lane AF). RVAs are 1.18.0.187.
//
// A search gathers the interactions the Sim could start (the person's pending list, +0x840), checks each one's check tree
// (CheckInteraction), scores the ones that pass (ScoreInteraction) into ActionRecords (+0x2f8 / +0x43c / +0x84c) with a
// ScoreRecord of how the score came about (+0x314 / +0x458), ranks the best into RankedActions (+0x580), and finally picks one
// (ChooseAction) and makes it the person's next action (StartChosenAction).

struct ActionRecord;
struct ScoreRecord;

// The recent-action vector and the owner-id set use GameAllocator (rz/GameAllocator.h), as the original's do: their blocks
// are freed by original code too (the person's destructor), so they must not come from operator new.

// A set of 32-bit ids with the game's allocator for its nodes and buckets (0x20 bytes: max load factor, list head and size, bucket
// vector, mask, bucket count), as the gather step's local set of owner ids is (0x3b1d10 makes its head node, 0x42d5f0 its buckets,
// 0x1fcdb0 frees them, 0x15ac20 looks an id up).
using OwnerIdSet = std::unordered_set<uint32_t, std::hash<uint32_t>, std::equal_to<uint32_t>, GameAllocator<uint32_t>>;
static_assert(sizeof(OwnerIdSet) == 0x20, "OwnerIdSet layout");

// 0x512d70 and 0x512db0 (__cdecl, the qsort comparators): order ActionRecords / ScoreRecords by score, best first; scores
// within 1e-7 of each other compare equal.
int __cdecl CompareActionRecords(const void *a, const void *b);
int __cdecl CompareScoreRecords(const void *a, const void *b);

// A cRZString embedded in a record (0x20 bytes): real compiler-emitted cRZString vtable, refcount starts at zero on
// default/copy construction, and copy-assignment replaces only the text (preserving vtable and refcount, as the game's
// records do).
struct EmbeddedString {
    cRZString mString; // +0x00

    EmbeddedString() = default;
    EmbeddedString(const EmbeddedString &other) : mString(other.mString) {}
    EmbeddedString &operator=(const EmbeddedString &other)
    {
        if (this != &other) mString.mString.assign(other.mString.mString.data(), other.mString.mString.size());
        return *this;
    }
    void Swap(EmbeddedString &other) noexcept { mString.mString.swap(other.mString.mString); }

    cIGZString *AsInterface() { return mString.AsInterface(); }
    const cIGZString *AsInterface() const { return mString.AsInterface(); }
    std::string &Text() { return mString.mString; }
    const std::string &Text() const { return mString.mString; }
};
static_assert(sizeof(EmbeddedString) == 0x20, "EmbeddedString layout");

// A reference-counted game object held by a record (AddRef slot 1, Release slot 2; null allowed).
class HeldReference {
public:
    HeldReference() = default;
    explicit HeldReference(void *target) : mObject(target)
    {
        if (mObject) As<::cIGZUnknown>(mObject)->AddRef();
    }
    HeldReference(const HeldReference &other) : mObject(other.mObject)
    {
        if (mObject) As<::cIGZUnknown>(mObject)->AddRef();
    }
    HeldReference &operator=(const HeldReference &) = delete;
    ~HeldReference()
    {
        if (mObject) As<::cIGZUnknown>(mObject)->Release();
    }
    void Swap(HeldReference &other) noexcept { std::swap(mObject, other.mObject); }
    void *Get() const { return mObject; }
    // Takes a new object: AddRef it, store it, Release the old one.
    void Hold(void *target)
    {
        if (target) As<::cIGZUnknown>(target)->AddRef();
        void *const old = mObject;
        mObject = target;
        if (old) As<::cIGZUnknown>(old)->Release();
    }

private:
    void *mObject = nullptr;
};
static_assert(sizeof(HeldReference) == 4, "HeldReference layout");

// One scored interaction that may become the Sim's next action (0x58 bytes). The vectors at +0x2f8, +0x43c and +0x84c hold
// them. Fields the search leaves unset (e.g. rejected check-tree records leave parameters, arguments and motive score unset)
// hold stack leftovers in the original; ours are zero-initialised.
struct ActionRecord {
    uint16_t mStackObjectId;  // +0x00 the object the interaction is on
    uint16_t mEntryIndex;     // +0x02 the interaction's index in that object's table
    float mScore;             // +0x04 -1 until scored
    uint32_t mParameterA;     // +0x08 two dwords of the interaction's parameters (interaction slot 73)
    uint32_t mParameterB;     // +0x0c
    int16_t mParameterC;      // +0x10 (the interaction's group id; sign-extended into the person at +0x8e0)
    uint8_t mForcesChoice;    // +0x12 the interaction's slot 31 answer
    uint8_t mPadAfterForcesChoice;
    uint16_t mArguments[8];   // +0x14 the eight tree argument words (-1 in the fourth marks "none")
    float mMotiveScore;       // +0x24 the +0x60c object's slot 7 of the table entry
    float mDistanceScale;     // +0x28 the person's slot 128 of the stack object and 10.0 (tuning 0x1014404)
    float mDistance;          // +0x2c the interaction's slot 12
    EmbeddedString mName;     // +0x30 the interaction's name
    uint8_t mChecked;         // +0x50 set when the interaction came from the person's own list (needs no check)
    uint8_t mPadAfterChecked[3];
    HeldReference mInteraction; // +0x54 the interaction (a cTSInteraction), counted

    ActionRecord() : mStackObjectId(0), mEntryIndex(0), mScore(0), mParameterA(0), mParameterB(0), mParameterC(0), mForcesChoice(0),
                     mPadAfterForcesChoice(0), mArguments{}, mMotiveScore(0), mDistanceScale(0), mDistance(0), mName(), mChecked(0),
                     mPadAfterChecked{}, mInteraction()
    {
    }
    ActionRecord(const ActionRecord &other) = default;
    ActionRecord &operator=(const ActionRecord &) = delete;
    void Swap(ActionRecord &other) noexcept
    {
        std::swap(mStackObjectId, other.mStackObjectId);
        std::swap(mEntryIndex, other.mEntryIndex);
        std::swap(mScore, other.mScore);
        std::swap(mParameterA, other.mParameterA);
        std::swap(mParameterB, other.mParameterB);
        std::swap(mParameterC, other.mParameterC);
        std::swap(mForcesChoice, other.mForcesChoice);
        std::swap(mPadAfterForcesChoice, other.mPadAfterForcesChoice);
        for (int i = 0; i < 8; ++i) std::swap(mArguments[i], other.mArguments[i]);
        std::swap(mMotiveScore, other.mMotiveScore);
        std::swap(mDistanceScale, other.mDistanceScale);
        std::swap(mDistance, other.mDistance);
        mName.Swap(other.mName);
        std::swap(mChecked, other.mChecked);
        for (int i = 0; i < 3; ++i) std::swap(mPadAfterChecked[i], other.mPadAfterChecked[i]);
        mInteraction.Swap(other.mInteraction);
    }
};
static_assert(sizeof(ActionRecord) == 0x58, "ActionRecord layout");
static_assert(offsetof(ActionRecord, mName) == 0x30, "ActionRecord layout");
static_assert(offsetof(ActionRecord, mInteraction) == 0x54, "ActionRecord layout");

// cTSTreeTableAd (0xdc4430) and cTSTraitAdValue (0xdc4438): real standalone-shape cTSTriple<int16_t> subclasses
// declared in simantics/cTSTreeTableEntry.h (compiler-emitted vtables, 12 bytes each).
using TreeTableAd = cTSTreeTableAd;
using TraitAdValue = cTSTraitAdValue;
static_assert(sizeof(TreeTableAd) == 12 && sizeof(TraitAdValue) == 12, "advertisement layout");

// How an ActionRecord's score came about (0x44 bytes; the vectors at +0x314, +0x458 hold them, one per ActionRecord).
struct ScoreRecord {
    float mScore;                                 // +0x00 the final score (-1 until scored)
    uint32_t mFlags;                              // +0x04 1: from the person's own list, 8: rejected as too low, 2: boosted, 4/0x10: origin
    float mObjectBonus;                            // +0x08 cITSPerson slot 79 of the stack object (the score multiplies by 1 + this)
    float mInteractionFactor;                      // +0x0c cITSPerson slot 78 of the stack object and the interaction
    uint32_t mInput;                              // +0x10 the person's input value at the time (+0x830)
    int32_t mObjectCategory;                       // +0x14 the stack object's slot 36, sign-extended
    float mProximityFactor;                        // +0x18 -1 until set; 1 / (distance * scale + 1) when scored
    uint32_t mSkillValues[4];                     // +0x1c four attribute values of the stack object's table (-1: none)
    std::vector<TreeTableAd> mTableAds;           // +0x2c
    std::vector<std::vector<TraitAdValue>> mTraitAds; // +0x38

    ScoreRecord() = default;
    ScoreRecord(const ScoreRecord &) = default;
    ScoreRecord(ScoreRecord &&) noexcept = default;
    ScoreRecord &operator=(const ScoreRecord &) = delete;
    void Swap(ScoreRecord &other) noexcept
    {
        std::swap(mScore, other.mScore);
        std::swap(mFlags, other.mFlags);
        std::swap(mObjectBonus, other.mObjectBonus);
        std::swap(mInteractionFactor, other.mInteractionFactor);
        std::swap(mInput, other.mInput);
        std::swap(mObjectCategory, other.mObjectCategory);
        std::swap(mProximityFactor, other.mProximityFactor);
        for (int i = 0; i < 4; ++i) std::swap(mSkillValues[i], other.mSkillValues[i]);
        mTableAds.swap(other.mTableAds);
        mTraitAds.swap(other.mTraitAds);
    }
};
static_assert(sizeof(ScoreRecord) == 0x44, "ScoreRecord layout");

// An action the Sim took lately, remembered so the search can discount repeating it (0x28 bytes; the vector at +0x580, kept
// sorted by expiry, newest first).
struct RecentAction {
    uint16_t mStackObjectId; // +0x00
    uint16_t mEntryIndex;    // +0x02
    int32_t mExpiryTick;     // +0x04 the tick the memory ends (-1: already expired)
    EmbeddedString mName;    // +0x08

    RecentAction() : mStackObjectId(0), mEntryIndex(0), mExpiryTick(0), mName() {}
    RecentAction(const RecentAction &other) = default;
    // Assignment copies the ids, the tick and the text, not the string object's vtable and count.
    RecentAction &operator=(const RecentAction &other) = default;
};
static_assert(sizeof(RecentAction) == 0x28, "RecentAction layout");

using RecentActionVector = std::vector<RecentAction, GameAllocator<RecentAction>>;
static_assert(sizeof(RecentActionVector) == 12, "RecentActionVector layout");

// The person's autonomy parameters as one search saw them (embedded cTSMotives, 0x8c bytes at +0x320): 0x80 bytes of
// data at +8 and a counted reference at +0x88. 0x4365d0 copies them from the object the person points to at +0x814.
struct SearchSnapshot {
    uint32_t mMotivesHead;   // +0x00 cTSMotives vptr (0xdc4a8c, not copied by Assign)
    uint32_t mRefCount;      // +0x04 cTSMotives reference count (slot 1 shared_vf_148fb0; not copied by Assign)
    uint32_t mData[32];      // +0x08..+0x87
    void *mReference;        // +0x88 a reference-counted object (AddRef slot 1, Release slot 2)

    // 0x4365d0 (ret 4): copies the data words and takes the other's reference (AddRef the new one, store, Release the old one;
    // nothing happens to the reference when both are the same object). Returns this.
    SearchSnapshot *Assign(const SearchSnapshot *other);
};
static_assert(sizeof(SearchSnapshot) == 0x8c, "SearchSnapshot layout");
