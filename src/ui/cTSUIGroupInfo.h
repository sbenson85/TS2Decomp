#pragma once
#include "game/owned.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <set>

// What the Manage Groups dialog (src/ui/cTSWinProcManageGroups.h) keeps about a phone group and about a neighbour who may
// be in one. RVAs are 1.18.0.187. The Sims are known by their person data ids.

// cTSUIGroupInfo (0x38 bytes, game vtable 0xdeed5c, 18 slots): a named set of Sims.
class cTSUIGroupInfo : public cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kOriginalVTable = 0xdeed5c;
    using Members = std::set<int32_t>;

    static const void *OwnVTable();

    cTSUIGroupInfo();           // 0x6e65b1
    ~cTSUIGroupInfo() override; // 0x6e6971 (deleting destructor 0x6e6c44)
    cTSUIGroupInfo(const cTSUIGroupInfo &) = delete;
    cTSUIGroupInfo &operator=(const cTSUIGroupInfo &) = delete;

    virtual const cIGZString *GetName() { return &mName; }                         // slot 6 (folded)
    virtual int32_t GetId() { return mId; }                                        // slot 7 (folded)
    virtual int32_t GetStringIndex() { return mStringIndex; }                      // slot 8 (folded)
    virtual const Members &GetMembers() { return mMembers; }                       // slot 9 (folded)
    virtual bool HasMember(int32_t personDataId);                                  // slot 10, 0x6e7e54
    virtual int8_t Compare(cTSUIGroupInfo *other);                                 // slot 11, 0x6e7166: by name
    virtual void ClearMembers();                                                   // slot 12, 0x6e7139
    virtual cIGZString &SetName(const cIGZString &name) { return mName = name; }   // slot 13 (folded 0x6e95e7)
    virtual void SetId(int32_t id) { mId = id; }                                   // slot 14 (folded)
    virtual void SetStringIndex(int32_t index) { mStringIndex = index; }           // slot 15 (folded)
    virtual void AddMember(int32_t personDataId);                                  // slot 16, 0x6e6e91
    virtual void RemoveMember(int32_t personDataId);                               // slot 17, 0x6e90d5

    cRZString mName;          // +0x08
    int32_t mId = 0;          // +0x28
    int32_t mStringIndex = 0; // +0x2c: of the name, in the neighbourhood's string table
    Members mMembers;         // +0x30
};
static_assert(sizeof(cTSUIGroupInfo) == cTSUIGroupInfo::kSize, "size");
static_assert(offsetof(cTSUIGroupInfo, mName) == 0x08 && offsetof(cTSUIGroupInfo, mId) == 0x28 &&
                  offsetof(cTSUIGroupInfo, mStringIndex) == 0x2c && offsetof(cTSUIGroupInfo, mMembers) == 0x30,
              "layout");

// cTSUIGroupNeighborInfo (0x94 bytes, game vtable 0xdeecfc, 23 slots): a neighbour as the dialog's lists show them.
class cTSUIGroupNeighborInfo : public cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x94;
    static constexpr uint32_t kOriginalVTable = 0xdeecfc;

    static const void *OwnVTable();

    cTSUIGroupNeighborInfo();           // 0x6e660c
    ~cTSUIGroupNeighborInfo() override; // 0x6e699a (deleting destructor 0x6e6c63)
    cTSUIGroupNeighborInfo(const cTSUIGroupNeighborInfo &) = delete;
    cTSUIGroupNeighborInfo &operator=(const cTSUIGroupNeighborInfo &) = delete;

    virtual uint32_t GetPersonDataId() { return mPersonDataId; }             // slot 6 (folded)
    virtual int32_t GetNeighborId() { return mNeighborId; }                  // slot 7 (folded)
    virtual bool IsUnplayable() { return mUnplayable; }                      // slot 8 (folded)
    virtual bool IsCandidate() { return mCandidate; }                        // slot 9 (folded)
    virtual const cRZString *GetFirstName() { return &mFirstName; }          // slot 10 (folded)
    virtual const cRZString *GetLastName() { return &mLastName; }            // slot 11 (folded)
    virtual const cRZString *GetFullName() { return &mFullName; }            // slot 12 (folded)
    virtual const cRZString *GetLotName() { return &mLotName; }              // slot 13 (folded)
    virtual void SetPersonDataId(uint32_t id) { mPersonDataId = id; }        // slot 14 (folded)
    virtual void SetNeighborId(int32_t id) { mNeighborId = id; }             // slot 15 (folded)
    virtual void SetUnplayable(bool unplayable) { mUnplayable = unplayable; } // slot 16 (folded)
    virtual void SetCandidate(bool candidate) { mCandidate = candidate; }    // slot 17 (folded)
    virtual cIGZString &SetFirstName(const cIGZString &name) { return mFirstName = name; } // slot 18 (folded 0x6e95e7)
    virtual cIGZString &SetLastName(const cIGZString &name);                 // slot 19, 0x6e95f7
    virtual cIGZString &SetFullName(const cIGZString &name);                 // slot 20, 0x6e95ef
    virtual cIGZString &SetLotName(const cIGZString &name);                  // slot 21, 0x6e95ff
    virtual int8_t Compare(cTSUIGroupNeighborInfo *other);                   // slot 22, 0x6e7197: last name, then first

    cRZString mFirstName;       // +0x08
    cRZString mLastName;        // +0x28
    cRZString mFullName;        // +0x48
    cRZString mLotName;         // +0x68: of the family's home
    bool mUnplayable = false;   // +0x88: of no family the player has
    bool mCandidate = false;    // +0x89: may be put in a group; else known only as a group's member
    uint32_t mPersonDataId = 0; // +0x8c
    int32_t mNeighborId = 0;    // +0x90
};
static_assert(sizeof(cTSUIGroupNeighborInfo) == cTSUIGroupNeighborInfo::kSize, "size");
static_assert(offsetof(cTSUIGroupNeighborInfo, mFirstName) == 0x08 && offsetof(cTSUIGroupNeighborInfo, mLastName) == 0x28 &&
                  offsetof(cTSUIGroupNeighborInfo, mFullName) == 0x48 && offsetof(cTSUIGroupNeighborInfo, mLotName) == 0x68 &&
                  offsetof(cTSUIGroupNeighborInfo, mUnplayable) == 0x88 &&
                  offsetof(cTSUIGroupNeighborInfo, mCandidate) == 0x89 &&
                  offsetof(cTSUIGroupNeighborInfo, mPersonDataId) == 0x8c &&
                  offsetof(cTSUIGroupNeighborInfo, mNeighborId) == 0x90,
              "layout");

extern "C" const uint8_t cTSUIGroupInfo_Constructor;         // 0x6e65b1
extern "C" const uint8_t cTSUIGroupInfo_Destructor;          // 0x6e6971
extern "C" const uint8_t cTSUIGroupNeighborInfo_Constructor; // 0x6e660c
extern "C" const uint8_t cTSUIGroupNeighborInfo_Destructor;  // 0x6e699a

extern "C" const OwnedVTable ts2_cTSUIGroupInfo_vftable;
extern "C" const OwnedVTable ts2_cTSUIGroupNeighborInfo_vftable;
inline const void *cTSUIGroupInfo::OwnVTable() { return &ts2_cTSUIGroupInfo_vftable; }
inline const void *cTSUIGroupNeighborInfo::OwnVTable() { return &ts2_cTSUIGroupNeighborInfo_vftable; }

struct cTSUIGroupInfoAdapters {
    using Self = cTSUIGroupInfo;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall HasMember(Self *self, void *, int32_t personDataId);
    static int8_t __fastcall Compare(Self *self, void *, Self *other);
    static void __fastcall ClearMembers(Self *self);
    static void __fastcall AddMember(Self *self, void *, int32_t personDataId);
    static void __fastcall RemoveMember(Self *self, void *, int32_t personDataId);
};

struct cTSUIGroupNeighborInfoAdapters {
    using Self = cTSUIGroupNeighborInfo;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static cIGZString *__fastcall SetLastName(Self *self, void *, const cIGZString &name);
    static cIGZString *__fastcall SetFullName(Self *self, void *, const cIGZString &name);
    static cIGZString *__fastcall SetLotName(Self *self, void *, const cIGZString &name);
    static int8_t __fastcall Compare(Self *self, void *, Self *other);
};
