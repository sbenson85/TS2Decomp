#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cITSNeighbor;

// cITSUIBridgeRelationshipInfo (iid 0x37f2931f, slots 3 to 34): what one Sim thinks of another, as the UI shows it. The
// UI bridge (ui/cTSUIBridge.h) makes one for each Sim somebody knows; the relationship panel, the phone books and the
// vacation dialog read it. Every slot is a getter.
class cITSUIBridgeRelationshipInfo : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x37f2931f;

    virtual bool IsGender1() = 0;                     // slot 3
    virtual int32_t GetSpecies() = 0;                 // slot 4: neighbour attribute 0xba; -1 when nothing is loaded
    virtual uint32_t GetPersonDataId() = 0;           // slot 5
    virtual const cIGZString *GetFirstName() = 0;     // slot 6: the person data's catalog name
    virtual const cIGZString *GetDescription() = 0;   // slot 7: its catalog description
    virtual const cIGZString *GetDisplayName() = 0;   // slot 8
    virtual int32_t GetDailyScore() = 0;              // slot 9: relationship value 0
    virtual int32_t GetLifetimeScore() = 0;           // slot 10: relationship value 2
    virtual bool IsFriend() = 0;                      // slot 11: bit 4 of the flags
    virtual bool IsPetFriend() = 0;                   // slot 12: bit 12
    virtual bool IsEnemy() = 0;                       // slot 13: bit 7
    virtual bool IsBestFriend() = 0;                  // slot 14: bit 5
    virtual bool IsPetBestFriend() = 0;               // slot 15: bit 13
    virtual bool IsInLove() = 0;                      // slot 16: bit 1
    virtual bool IsFamily() = 0;                      // slot 17: relationship value 3 is not 0
    virtual bool IsInHousehold() = 0;                 // slot 18: the neighbour manager's query 1 answers 1
    virtual bool IsEngaged() = 0;                     // slot 19: bit 2
    virtual bool IsMarried() = 0;                     // slot 20: bit 3
    virtual bool HasCrush() = 0;                      // slot 21: bit 0
    virtual bool IsGoingSteady() = 0;                 // slot 22: bit 6
    virtual bool IsLifetimeScoreMarked() = 0;         // slot 23: the lifetime score is above 4 or below -4
    virtual bool IsAcquaintance() = 0;                // slot 24: always true once built
    virtual bool IsGhost() = 0;                       // slot 25: neighbour attribute 0x44
    virtual bool IsUnknown() = 0;                     // slot 26: bit 15 is clear
    virtual bool IsMine() = 0;                        // slot 27: bit 11
    virtual bool IsMaster() = 0;                      // slot 28: bit 10
    virtual bool IsPackMate() = 0;                    // slot 29: bit 9
    virtual int32_t GetLevel1() = 0;                  // slot 30: cITSNeighbor::GetRelationshipLevel of kind 1
    virtual int32_t GetLevel0() = 0;                  // slot 31: of kind 0; 0 when the other is
    virtual float GetValueRatioA() = 0;               // slot 32: cITSNeighbor::GetValueRatioA
    virtual float GetValueRatioB() = 0;               // slot 33: cITSNeighbor::GetValueRatioB
    virtual bool IsBestFriendForever() = 0;           // slot 34: relationship value 9
};

// cTSUIBridgeRelationshipInfo (0x98 bytes, the game's vtable 0xde19d8; RVAs 1.18.0.187): a copy of the values, taken
// once by Load. The getters without an RVA of their own are bodies the image shares with other classes.
class cTSUIBridgeRelationshipInfo : public cITSUIBridgeRelationshipInfo {
public:
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kOriginalVTable = 0xde19d8;
    static constexpr int32_t kNoSpecies = -1;

    // The indexes of a relationship's values (cITSRelationshipTable::GetValue).
    enum RelationshipValue : uint32_t {
        kDailyValue = 0,
        kFlagsValue = 1,
        kLifetimeValue = 2,
        kFamilyValue = 3,
        kFlags2Value = 9,
    };
    // The bits of kFlagsValue.
    enum RelationshipFlag : uint32_t {
        kCrush = 0x1,
        kLove = 0x2,
        kEngaged = 0x4,
        kMarried = 0x8,
        kFriend = 0x10,
        kBestFriend = 0x20,
        kSteady = 0x40,
        kEnemy = 0x80,
        // The pets' ties, named by the marks and texts the panels show for them (scripts 0x49065005, 0x4906501b).
        kPack = 0x200,
        kMaster = 0x400,
        kMine = 0x800,
        kPetFriend = 0x1000,
        kPetBestFriend = 0x2000,
        kKnown = 0x8000,
    };

    static const void *OwnVTable();

    cTSUIBridgeRelationshipInfo();                    // 0x61675b
    virtual ~cTSUIBridgeRelationshipInfo() noexcept;  // slot 35, 0x6167ed (deleting: 0x61683e)
    cTSUIBridgeRelationshipInfo(const cTSUIBridgeRelationshipInfo &) = delete;
    cTSUIBridgeRelationshipInfo &operator=(const cTSUIBridgeRelationshipInfo &) = delete;

    // 0x617996: what `neighbor` thinks of `other`. False without either or without a relationship table; true, with
    // nothing but the empty values, when the table has nothing about `other`.
    bool Load(cITSNeighbor *neighbor, cITSNeighbor *other);
    // 0x61817e: the values of a new object; the texts stay. True.
    bool Reset();

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x61811d
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;                             // 0x618166

    bool IsGender1() override { return mIsGender1; }
    int32_t GetSpecies() override { return mSpecies; }
    uint32_t GetPersonDataId() override { return mPersonDataId; }
    const cIGZString *GetFirstName() override { return &mFirstName; }
    const cIGZString *GetDescription() override { return &mDescription; }
    const cIGZString *GetDisplayName() override { return &mDisplayName; }
    int32_t GetDailyScore() override { return mDailyScore; }
    int32_t GetLifetimeScore() override { return mLifetimeScore; }
    bool IsFriend() override { return HasFlag(kFriend); }                 // 0x6175eb
    bool IsPetFriend() override { return HasFlag(kPetFriend); }                      // 0x617639
    bool IsEnemy() override { return HasFlag(kEnemy); }                   // 0x6175d9
    bool IsBestFriend() override { return HasFlag(kBestFriend); }         // 0x6175ca
    bool IsPetBestFriend() override { return HasFlag(kPetBestFriend); }              // 0x617630
    bool IsInLove() override { return HasFlag(kLove); }                   // 0x617642
    bool IsFamily() override { return mIsFamily; }
    bool IsInHousehold() override { return mIsInHousehold; }
    bool IsEngaged() override { return HasFlag(kEngaged); }               // 0x6175e2
    bool IsMarried() override { return HasFlag(kMarried); }               // 0x61760c
    bool HasCrush() override { return HasFlag(kCrush); }                  // 0x6175d3
    bool IsGoingSteady() override { return HasFlag(kSteady); }            // 0x6175f4
    bool IsLifetimeScoreMarked() override { return mIsLifetimeScoreMarked; }
    bool IsAcquaintance() override { return mIsAcquaintance; }
    bool IsGhost() override { return mIsGhost; }
    bool IsUnknown() override { return !HasFlag(kKnown); }                // 0x6175fd
    bool IsMine() override { return HasFlag(kMine); }                                // 0x61761e
    bool IsMaster() override { return HasFlag(kMaster); }                            // 0x617615
    bool IsPackMate() override { return HasFlag(kPack); }                            // 0x617627
    int32_t GetLevel1() override { return mLevel1; }
    int32_t GetLevel0() override { return mLevel0; }
    float GetValueRatioA() override { return mValueRatioA; }
    float GetValueRatioB() override { return mValueRatioB; }
    bool IsBestFriendForever() override { return (mFlags2 & 1) != 0; }    // 0x6175c4

    uint32_t mRefCount = 0;                 // +0x04
    uint32_t mPersonDataId = 0;             // +0x08
    int32_t mDailyScore = 0;                // +0x0c
    int32_t mLifetimeScore = 0;             // +0x10
    int32_t mLevel1 = 0;                    // +0x14. DEVIATION(init): 0x61675b leaves this and the next three unset
    int32_t mLevel0 = 0;                    // +0x18
    float mValueRatioA = 0.0f;              // +0x1c
    float mValueRatioB = 0.0f;              // +0x20
    uint32_t mFlags = 0;                    // +0x24
    int32_t mSpecies = kNoSpecies;          // +0x28
    uint32_t mFlags2 = 0;                   // +0x2c
    bool mIsFamily = false;                 // +0x30
    bool mIsInHousehold = false;            // +0x31
    bool mIsLifetimeScoreMarked = false;    // +0x32
    bool mIsAcquaintance = true;            // +0x33
    bool mIsGhost = false;                  // +0x34
    bool mIsGender1 = false;                // +0x35
    cRZString mFirstName;                   // +0x38
    cRZString mDescription;                 // +0x58
    cRZString mDisplayName;                 // +0x78

private:
    bool HasFlag(RelationshipFlag flag) const { return (mFlags & flag) != 0; }
};
static_assert(sizeof(cTSUIBridgeRelationshipInfo) == cTSUIBridgeRelationshipInfo::kSize, "size");
static_assert(offsetof(cTSUIBridgeRelationshipInfo, mFlags) == 0x24, "layout");
static_assert(offsetof(cTSUIBridgeRelationshipInfo, mIsGender1) == 0x35, "layout");
static_assert(offsetof(cTSUIBridgeRelationshipInfo, mFirstName) == 0x38, "layout");
static_assert(offsetof(cTSUIBridgeRelationshipInfo, mDisplayName) == 0x78, "layout");

extern "C" const uint8_t cTSUIBridgeRelationshipInfo_Constructor; // 0x61675b
extern "C" const uint8_t cTSUIBridgeRelationshipInfo_Destructor;  // 0x6167ed

extern "C" const OwnedVTable ts2_cTSUIBridgeRelationshipInfo_vftable;
inline const void *cTSUIBridgeRelationshipInfo::OwnVTable() { return &ts2_cTSUIBridgeRelationshipInfo_vftable; }

// The game's slot RVAs (src/hook/tables/cTSUIBridgeLivePanelBase.cpp).
struct cTSUIBridgeRelationshipInfoAdapters {
    using Self = cTSUIBridgeRelationshipInfo;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall Release(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall IsFriend(Self *self) { return self->Self::IsFriend(); }
    static bool __fastcall IsPetFriend(Self *self) { return self->Self::IsPetFriend(); }
    static bool __fastcall IsEnemy(Self *self) { return self->Self::IsEnemy(); }
    static bool __fastcall IsBestFriend(Self *self) { return self->Self::IsBestFriend(); }
    static bool __fastcall IsPetBestFriend(Self *self) { return self->Self::IsPetBestFriend(); }
    static bool __fastcall IsInLove(Self *self) { return self->Self::IsInLove(); }
    static bool __fastcall IsEngaged(Self *self) { return self->Self::IsEngaged(); }
    static bool __fastcall IsMarried(Self *self) { return self->Self::IsMarried(); }
    static bool __fastcall HasCrush(Self *self) { return self->Self::HasCrush(); }
    static bool __fastcall IsGoingSteady(Self *self) { return self->Self::IsGoingSteady(); }
    static bool __fastcall IsUnknown(Self *self) { return self->Self::IsUnknown(); }
    static bool __fastcall IsMine(Self *self) { return self->Self::IsMine(); }
    static bool __fastcall IsMaster(Self *self) { return self->Self::IsMaster(); }
    static bool __fastcall IsPackMate(Self *self) { return self->Self::IsPackMate(); }
    static bool __fastcall IsBestFriendForever(Self *self) { return self->Self::IsBestFriendForever(); }
};
