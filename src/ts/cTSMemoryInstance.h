#pragma once
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSMemoryDefinition.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"

#include <cstddef>
#include <cstdint>

// cITSMemoryInstance (interface id 0x8ce453ec): one memory of one Sim: the record the Sim keeps (MoodEntry, the entries of
// cITSPerson::CopyMoodEntries), with its texts written out for its subject.
class cITSMemoryInstance : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8ce453ec;

    // UNKNOWN: the record's third word, with anything but 1, 2, 4, 5 and 6 read as 0. Kinds 4 to 6 answer the second of
    // the two questions below (slot 11), the others the first (slot 10); no caller of them read yet.
    enum Kind : uint32_t { kUnidentifiedKind0, kUnidentifiedKind1, kUnidentifiedKind2, kUnidentifiedKind4 = 4,
                           kUnidentifiedKind5, kUnidentifiedKind6 };

    virtual uint32_t GetMemoryGUID() = 0;               // slot 3: the memory's object id
    virtual uint32_t GetSubjectGUID() = 0;              // slot 4: the object id of whom or what it is about
    virtual uint32_t GetKind() = 0;                     // slot 5
    virtual uint32_t GetAspiration() = 0;      // slot 6: the aspiration it matters to (MoodEntry::mMask); 0 for none
    virtual int32_t GetScore() = 0;                     // slot 7
    virtual int32_t GetBonus() = 0;                     // slot 8
    virtual uint32_t UnidentifiedRecord14() = 0;        // slot 9: UNKNOWN: the record's sixth word; no reader found
    virtual bool IsKindUpTo2() = 0;                     // slot 10
    virtual bool IsKindFrom4() = 0;                     // slot 11
    virtual bool MatchesPersonData() = 0;               // slot 12: slot 6 is set and is the person's data 0x2e
    virtual cITSPerson *GetPerson() = 0;                // slot 13: whose memory it is
    virtual cIGZString *GetName() = 0;                  // slot 14
    virtual cIGZString *GetDescription() = 0;           // slot 15
    virtual cITSMemoryDefinition *GetDefinition() = 0;  // slot 16
    virtual cITSObjectSelector *GetSubject() = 0;       // slot 17
};

// cTSMemoryInstance: 0x7c bytes, made only by cTSMemorySimulator::GetMemories.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits both vtables; every body is reached through the
// simulator's or its game vtable and is trapped ("in_effect": "callers").
class cTSMemoryInstance : public cRZUnknown, public cITSMemoryInstance {
public:
    static constexpr uint32_t kVTable = 0xdd44a4;         // the game's primary, 6 slots
    static constexpr uint32_t kInstanceVTable = 0xdd44c0; // the game's at +8, 18 slots
    static constexpr uint32_t kSize = 0x7c;

    cTSMemoryInstance();           // 0x557520
    ~cTSMemoryInstance() noexcept override; // 0x5575d0; deleting destructor 0x557700

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // 0x5578c0
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // 0x557730: takes in the person's record and looks up the memory's and the subject's objects. Always true.
    bool Init(const MoodEntry &record, cITSPerson *person);
    // 0x557e40: takes the definition's texts, those for a female subject when the subject is one, and expands them.
    void SetDefinition(cITSMemoryDefinition *definition);
    // 0x557910: replaces each "$Subject" by the subject's catalog name and each "$Constant:table:index" by the number in
    // the memory object's constants; a constant that does not exist stays as it is.
    void ExpandText(cRZString &text) const;

    // cITSMemoryInstance
    uint32_t GetMemoryGUID() override { return mMemoryGUID; }                // slot 3, folded 0x147a30
    uint32_t GetSubjectGUID() override { return mSubjectGUID; }              // slot 4, folded 0x46390
    uint32_t GetKind() override { return mKind; }                            // slot 5, folded 0x145770
    uint32_t GetAspiration() override { return mAspiration; }   // slot 6, folded 0x149cf0
    int32_t GetScore() override { return mScore; }                           // slot 7, folded 0x149d00
    int32_t GetBonus() override { return mBonus; }                           // slot 8, folded 0x148ba0
    uint32_t UnidentifiedRecord14() override { return mUnidentified24; }     // slot 9, folded 0x147d00
    bool IsKindUpTo2() override { return mKindUpTo2; }                       // slot 10, folded 0x46a260
    bool IsKindFrom4() override { return mKindFrom4; }                       // slot 11, 0x557720
    bool MatchesPersonData() override { return mMatchesPersonData; }         // slot 12, folded 0x41bfa0
    cITSPerson *GetPerson() override { return mPerson.Get(); }               // slot 13, folded 0x22fca0
    cIGZString *GetName() override { return &mName; }                        // slot 14, folded 0x2441e0
    cIGZString *GetDescription() override { return &mDescription; }          // slot 15, folded 0x474200
    cITSMemoryDefinition *GetDefinition() override { return mDefinition.Get(); } // slot 16, folded 0x1d3db0
    cITSObjectSelector *GetSubject() override { return mSubject.Get(); }     // slot 17, folded 0x255730

private:
    friend struct cTSMemoryInstanceLayout;

    // DEVIATION(init): 0x557520 leaves the values up to mMatchesPersonData unset until Init.
    uint32_t mMemoryGUID = 0;        // +0x0c
    uint32_t mSubjectGUID = 0;       // +0x10
    uint32_t mKind = kUnidentifiedKind0; // +0x14
    uint32_t mAspiration = 0;    // +0x18 MoodEntry::mMask, an aspiration (slot 6)
    int32_t mScore = 0;              // +0x1c
    int32_t mBonus = 0;              // +0x20
    uint32_t mUnidentified24 = 0;    // +0x24 UNKNOWN: MoodEntry's word at 0x14 (slot 9)
    bool mKindUpTo2 = false;         // +0x28
    bool mKindFrom4 = false;         // +0x29
    bool mMatchesPersonData = false; // +0x2a
    cRZString mName;                 // +0x2c
    cRZString mDescription;          // +0x4c
    cRZAutoRefCount<cITSPerson> mPerson;               // +0x6c
    cRZAutoRefCount<cITSObjectSelector> mMemoryObject; // +0x70
    cRZAutoRefCount<cITSObjectSelector> mSubject;      // +0x74
    cRZAutoRefCount<cITSMemoryDefinition> mDefinition; // +0x78
};

struct cTSMemoryInstanceLayout {
    static_assert(sizeof(cTSMemoryInstance) == cTSMemoryInstance::kSize);
    static_assert(offsetof(cTSMemoryInstance, mMemoryGUID) == 0x0c);
    static_assert(offsetof(cTSMemoryInstance, mSubjectGUID) == 0x10);
    static_assert(offsetof(cTSMemoryInstance, mKind) == 0x14);
    static_assert(offsetof(cTSMemoryInstance, mAspiration) == 0x18);
    static_assert(offsetof(cTSMemoryInstance, mScore) == 0x1c);
    static_assert(offsetof(cTSMemoryInstance, mBonus) == 0x20);
    static_assert(offsetof(cTSMemoryInstance, mUnidentified24) == 0x24);
    static_assert(offsetof(cTSMemoryInstance, mKindUpTo2) == 0x28);
    static_assert(offsetof(cTSMemoryInstance, mKindFrom4) == 0x29);
    static_assert(offsetof(cTSMemoryInstance, mMatchesPersonData) == 0x2a);
    static_assert(offsetof(cTSMemoryInstance, mName) == 0x2c);
    static_assert(offsetof(cTSMemoryInstance, mDescription) == 0x4c);
    static_assert(offsetof(cTSMemoryInstance, mPerson) == 0x6c);
    static_assert(offsetof(cTSMemoryInstance, mMemoryObject) == 0x70);
    static_assert(offsetof(cTSMemoryInstance, mSubject) == 0x74);
    static_assert(offsetof(cTSMemoryInstance, mDefinition) == 0x78);
};
