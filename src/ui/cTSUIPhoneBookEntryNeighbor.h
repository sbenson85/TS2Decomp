#pragma once
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// cITSUIPhoneBookEntryNeighbor (iid 0x8d20b734, vtable 0xe00d50 at +8, 30 slots): neighbor row data and comparators
// displayed by the phone book dialog.
class cITSUIPhoneBookEntryNeighbor : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8d20b734;

    virtual uint32_t GetNeighborId() = 0;                                         // slot 3 (0x231570, +0x88)
    virtual uint32_t GetFamilyId() = 0;                                           // slot 4 (0x22fa70, +0x8c)
    virtual const cIGZString *GetFirstName() = 0;                                 // slot 5 (0x18ea60, +0x04)
    virtual const cIGZString *GetLastName() = 0;                                  // slot 6 (0x2441e0, +0x24)
    virtual const cIGZString *GetHouseholdName() = 0;                             // slot 7 (0x474200, +0x44)
    virtual const cIGZString *GetExtraText() = 0;                                 // slot 8 (0x475c90, +0x64)
    virtual bool GetUnidentified8C() = 0;                                         // slot 9 (0x6208de, +0x84)
    virtual bool GetUnidentified8D() = 0;                                         // slot 10 (0x7c16f3, +0x85)
    virtual bool GetUnidentified8E() = 0;                                         // slot 11 (0x7c16fa, +0x86)
    virtual bool GetUnidentified8F() = 0;                                         // slot 12 (0x7c16ec, +0x87)
    virtual int32_t GetRelationshipScore() = 0;                                   // slot 13 (0x24bda0, +0x90)
    virtual int32_t GetSortValue() = 0;                                           // slot 14 (0x24bde0, +0x94)
    virtual void SetNeighborId(uint32_t value) = 0;                               // slot 15 (0x230ed0, +0x88)
    virtual void SetFamilyId(uint32_t value) = 0;                                 // slot 16 (0x230b00, +0x8c)
    virtual cIGZString &SetFirstName(const cIGZString &text) = 0;                 // slot 17 (0x6f741a, +0x04)
    virtual cIGZString &SetLastName(const cIGZString &text) = 0;                  // slot 18 (0x7bedde, +0x24)
    virtual cIGZString &SetHouseholdName(const cIGZString &text) = 0;             // slot 19 (0x7bedd6, +0x44)
    virtual cIGZString &SetExtraText(const cIGZString &text) = 0;                 // slot 20 (0x7c181c, +0x64)
    virtual void SetUnidentified8C(bool value) = 0;                               // slot 21 (0x7c1bd0, +0x84)
    virtual void SetUnidentified8D(bool value) = 0;                               // slot 22 (0x7c1bc3, +0x85)
    virtual void SetUnidentified8E(bool value) = 0;                               // slot 23 (0x7c1bdd, +0x86)
    virtual void SetUnidentified8F(bool value) = 0;                               // slot 24 (0x7c1bb6, +0x87)
    virtual void SetRelationshipScore(int32_t value) = 0;                         // slot 25 (0x479930, +0x90)
    virtual void SetSortValue(int32_t value) = 0;                                 // slot 26 (0x7c180f, +0x94)
    virtual int8_t CompareByName(cITSUIPhoneBookEntryNeighbor *other) = 0;        // slot 27 (0x7be33f)
    virtual int8_t CompareByRelationship(cITSUIPhoneBookEntryNeighbor *other) = 0; // slot 28 (0x7c10f0)
    virtual int8_t CompareBySortValue(cITSUIPhoneBookEntryNeighbor *other) = 0;   // slot 29 (0x7c10ad)
};

// cTSUIPhoneBookEntryNeighbor (0xa0 bytes; RVAs 1.18.0.187): cRZUnknown (+0, vtable 0xe00d34, 6 slots) and
// cITSUIPhoneBookEntryNeighbor (+8, vtable 0xe00d50, 30 slots). Stores a phone book neighbor entry and comparison ops.
class cTSUIPhoneBookEntryNeighbor : public cRZUnknown, public cITSUIPhoneBookEntryNeighbor {
public:
    static constexpr uint32_t kSize = 0xa0;
    static constexpr uint32_t kOriginalVTable = 0xe00d34;
    static constexpr uint32_t kOriginalFaceVTable = 0xe00d50;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSUIPhoneBookEntryNeighbor();           // 0x7c0c6a
    ~cTSUIPhoneBookEntryNeighbor() override; // 0x7c0e82 (deleting: slot 3, 0x7c1052)

    cTSUIPhoneBookEntryNeighbor(const cTSUIPhoneBookEntryNeighbor &) = delete;
    cTSUIPhoneBookEntryNeighbor &operator=(const cTSUIPhoneBookEntryNeighbor &) = delete;

    // cRZUnknown overrides.
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x7c174f (face thunk 0x7c178c)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSUIPhoneBookEntryNeighbor overrides.
    uint32_t GetNeighborId() override { return mNeighborId; }                          // 3
    uint32_t GetFamilyId() override { return mFamilyId; }                              // 4
    const cIGZString *GetFirstName() override { return &mFirstName; }                  // 5
    const cIGZString *GetLastName() override { return &mLastName; }                    // 6
    const cIGZString *GetHouseholdName() override { return &mHouseholdName; }          // 7
    const cIGZString *GetExtraText() override { return &mExtraText; }                  // 8
    bool GetUnidentified8C() override { return mUnidentified8C; }                      // 9
    bool GetUnidentified8D() override { return mUnidentified8D; }                      // 10
    bool GetUnidentified8E() override { return mUnidentified8E; }                      // 11
    bool GetUnidentified8F() override { return mUnidentified8F; }                      // 12
    int32_t GetRelationshipScore() override { return mRelationshipScore; }             // 13
    int32_t GetSortValue() override { return mSortValue; }                             // 14
    void SetNeighborId(uint32_t value) override { mNeighborId = value; }               // 15
    void SetFamilyId(uint32_t value) override { mFamilyId = value; }                   // 16
    cIGZString &SetFirstName(const cIGZString &text) override { return mFirstName = text; }         // 17
    cIGZString &SetLastName(const cIGZString &text) override { return mLastName = text; }           // 18
    cIGZString &SetHouseholdName(const cIGZString &text) override { return mHouseholdName = text; } // 19
    cIGZString &SetExtraText(const cIGZString &text) override { return mExtraText = text; }         // 20
    void SetUnidentified8C(bool value) override { mUnidentified8C = value; }           // 21
    void SetUnidentified8D(bool value) override { mUnidentified8D = value; }           // 22
    void SetUnidentified8E(bool value) override { mUnidentified8E = value; }           // 23
    void SetUnidentified8F(bool value) override { mUnidentified8F = value; }           // 24
    void SetRelationshipScore(int32_t value) override { mRelationshipScore = value; }  // 25
    void SetSortValue(int32_t value) override { mSortValue = value; }                  // 26
    int8_t CompareByName(cITSUIPhoneBookEntryNeighbor *other) override;                // 27
    int8_t CompareByRelationship(cITSUIPhoneBookEntryNeighbor *other) override;        // 28
    int8_t CompareBySortValue(cITSUIPhoneBookEntryNeighbor *other) override;           // 29

    cRZString mFirstName;              // +0x0c (face +0x04)
    cRZString mLastName;               // +0x2c (face +0x24)
    cRZString mHouseholdName;          // +0x4c (face +0x44)
    cRZString mExtraText;              // +0x6c (face +0x64)
    // What the neighbour is to the caller, set by cTSWinProcPhoneBookDialog and cTSWinProcGoOnVacationDialog from
    // cIKnownSim. CompareByRelationship (0x7c10f0) puts loves and crushes first.
    bool mUnidentified8C = false;      // +0x8c (face +0x84): a friend (IsFriend or IsOtherFriend)
    bool mUnidentified8D = false;      // +0x8d (face +0x85): an enemy (IsEnemy)
    bool mUnidentified8E = false;      // +0x8e (face +0x86): a love (IsLove)
    bool mUnidentified8F = false;      // +0x8f (face +0x87): a crush (IsCrush)
    uint32_t mNeighborId = 0;          // +0x90 (face +0x88)
    uint32_t mFamilyId = 0;            // +0x94 (face +0x8c)
    int32_t mRelationshipScore = 0;    // +0x98 (face +0x90)
    int32_t mSortValue = 0;            // +0x9c (face +0x94)
};

static_assert(sizeof(cTSUIPhoneBookEntryNeighbor) == cTSUIPhoneBookEntryNeighbor::kSize, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mFirstName) == 0x0c, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mLastName) == 0x2c, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mHouseholdName) == 0x4c, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mExtraText) == 0x6c, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mUnidentified8C) == 0x8c, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mUnidentified8D) == 0x8d, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mUnidentified8E) == 0x8e, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mUnidentified8F) == 0x8f, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mNeighborId) == 0x90, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mFamilyId) == 0x94, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mRelationshipScore) == 0x98, "layout");
static_assert(offsetof(cTSUIPhoneBookEntryNeighbor, mSortValue) == 0x9c, "layout");

extern "C" const OwnedVTable ts2_cTSUIPhoneBookEntryNeighbor_vftable;
extern "C" const OwnedVTable ts2_cTSUIPhoneBookEntryNeighbor_face_vftable;
inline const void *cTSUIPhoneBookEntryNeighbor::OwnVTable() { return &ts2_cTSUIPhoneBookEntryNeighbor_vftable; }
inline const void *cTSUIPhoneBookEntryNeighbor::OwnFaceVTable()
{
    return &ts2_cTSUIPhoneBookEntryNeighbor_face_vftable;
}

struct cTSUIPhoneBookEntryNeighborAdapters {
    using Self = cTSUIPhoneBookEntryNeighbor;
    using Face = cITSUIPhoneBookEntryNeighbor;

    static Self *__fastcall Construct(void *memory, void *);                              // 0x7c0c6a
    static void __fastcall Destruct(Self *self, void *);                                  // 0x7c0e82
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);         // 0x7c1052
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out); // 0x7c174f
    // Adapter names match src/hook/tables/cTSUIPhoneBookEntryNeighbor.cpp (outside lane scope).
    static bool __fastcall GetFlag8D(Face *face, void *);                                 // 0x7c16f3
    static bool __fastcall GetFlag8E(Face *face, void *);                                 // 0x7c16fa
    static bool __fastcall GetFlag8F(Face *face, void *);                                 // 0x7c16ec
    static cIGZString &__fastcall SetExtraText(Face *face, void *,
                                               const cIGZString &text);                   // 0x7c181c
    static void __fastcall SetFlag8C(Face *face, void *, bool value);                     // 0x7c1bd0
    static void __fastcall SetFlag8D(Face *face, void *, bool value);                     // 0x7c1bc3
    static void __fastcall SetFlag8E(Face *face, void *, bool value);                     // 0x7c1bdd
    static void __fastcall SetFlag8F(Face *face, void *, bool value);                     // 0x7c1bb6
    static void __fastcall SetSortValue(Face *face, void *, int32_t value);               // 0x7c180f
    static int8_t __fastcall CompareByRelationship(Face *face, void *, Face *other);      // 0x7c10f0
    static int8_t __fastcall CompareBySortValue(Face *face, void *, Face *other);         // 0x7c10ad
};
