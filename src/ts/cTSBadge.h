#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZString;
class cITSInventoryToken;
class cITSNeighbor;
class cITSObjectSelector;

// cITSBadge (iid 0x507354de, 11 slots): how good a Sim is at one of the talents that badges are given for.
class cITSBadge : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x507354de;

    virtual uint32_t GetGuid() = 0;                    // slot 3: of the badge's object, 0 for none
    virtual int32_t GetLevel() = 0;                    // slot 4: 0 none yet, 1 bronze, 2 silver, 3 gold (4 at most)
    virtual bool GetName(cIGZString *out) = 0;         // slot 5: of the badge's object; false without it
    virtual bool GetDescription(cIGZString *out) = 0;  // slot 6: the same
    virtual bool HasDefinition() = 0;                  // slot 7: whether the badge's object is known
    virtual bool IsEqual(cITSBadge *other) = 0;        // slot 8: the same badge at the same level
    virtual bool IsNotEqual(cITSBadge *other) = 0;     // slot 9
    virtual cITSObjectSelector *GetDefinition() = 0;   // slot 10: not counted
};

// cTSBadge (0x18 bytes; RVAs 1.18.0.187): a badge as a Sim's inventory keeps it, an entry of the badge's object whose
// first property is the progress towards gold.
//   +0x0 cRZUnknown (the game's vtable 0xdd83b0, 6 slots)
//   +0x8 cITSBadge (0xdd83cc, 11 slots)
class cTSBadge : public cRZUnknown, public cITSBadge {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xdd83b0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdd83cc;
    static constexpr int kKinds = 11;
    // The progress from which on a badge is bronze, silver and gold.
    static constexpr uint16_t kBronze = 333;
    static constexpr uint16_t kSilver = 666;
    static constexpr uint16_t kGold = 999;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    // The badge of an entry, `extraLevels` better than its progress says unless that is gold already; nothing (guid and level 0) for
    // a null entry, one of another object, or an object the game does not have.
    cTSBadge(cITSInventoryToken *entry, int16_t extraLevels); // 0x5b0ca0
    ~cTSBadge() noexcept override;                            // deleting: 0x5b0e80

    static uint32_t GuidOfKind(int kind);        // 0 to kKinds - 1; written out where it is used in the game
    static bool __cdecl IsBadgeGuid(uint32_t guid); // 0x5b0ff0
    // 0x5b0ef0: a new badge for the entry of a badge's object; null for null or another entry.
    static cITSBadge *__cdecl Create(cITSInventoryToken *entry, int16_t extraLevels);

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x5b1090
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    uint32_t GetGuid() override { return mGuid; }                              // slot 3, folded 0x147a30
    int32_t GetLevel() override { return mLevel; }                             // slot 4, folded 0x46390
    bool GetName(cIGZString *out) override;                                    // slot 5, 0x5b0fc0
    bool GetDescription(cIGZString *out) override;                             // slot 6, 0x5b0f90
    bool HasDefinition() override { return static_cast<bool>(mDefinition); }   // slot 7, folded 0x57cc90
    bool IsEqual(cITSBadge *other) override;                                   // slot 8, 0x5b0e10
    bool IsNotEqual(cITSBadge *other) override;                                // slot 9, 0x5b0e60
    cITSObjectSelector *GetDefinition() override { return mDefinition.Get(); } // slot 10, folded 0x145770

    uint32_t mGuid = 0;                              // +0x0c
    int32_t mLevel = 0;                              // +0x10
    cRZAutoRefCount<cITSObjectSelector> mDefinition; // +0x14
};
static_assert(sizeof(cTSBadge) == cTSBadge::kSize, "size");
static_assert(offsetof(cTSBadge, mGuid) == 0x0c, "layout");
static_assert(offsetof(cTSBadge, mLevel) == 0x10, "layout");
static_assert(offsetof(cTSBadge, mDefinition) == 0x14, "layout");

extern "C" const OwnedVTable ts2_cTSBadge_vftable;
extern "C" const OwnedVTable ts2_cTSBadge_face_vftable;
inline const void *cTSBadge::OwnVTable() { return &ts2_cTSBadge_vftable; }
inline const void *cTSBadge::OwnFaceVTable() { return &ts2_cTSBadge_face_vftable; }

using BadgeList = std::vector<cRZAutoRefCount<cITSBadge>, GZServiceAllocator<cRZAutoRefCount<cITSBadge>>>;

// 0x54c610 (__cdecl): the badges in the inventory of the neighbour with this id, added to `out`; with `earnedOnly` not
// those at level 0. A Sim who has the talent token is a level better at all of them.
void __cdecl CollectBadges(uint32_t neighborId, BadgeList *out, bool earnedOnly);
// 0x54c7e0 (__cdecl): the same for a neighbour; nothing for null.
void __cdecl CollectBadgesOf(cITSNeighbor *neighbor, BadgeList *out, bool earnedOnly);

// The game's RVAs (src/hook/tables/cTSBadge.cpp): each runs the member qualified.
struct cTSBadgeAdapters {
    using Self = cTSBadge;
    static Self *__fastcall Construct(void *memory, void *, cITSInventoryToken *entry, int32_t extraLevels);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static bool __fastcall GetName(cITSBadge *face, void *, cIGZString *out);
    static bool __fastcall GetDescription(cITSBadge *face, void *, cIGZString *out);
    static bool __fastcall IsEqual(cITSBadge *face, void *, cITSBadge *other);
    static bool __fastcall IsNotEqual(cITSBadge *face, void *, cITSBadge *other);
};
