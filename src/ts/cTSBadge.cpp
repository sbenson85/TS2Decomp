// cTSBadge and the badges of a Sim (src/ts/cTSBadge.h).
#include "ts/cTSBadge.h"

#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObjectSelector.h"

#pragma comment(linker, "/alternatename:_ts2_cTSBadge_vftable=??_7cTSBadge@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSBadge_face_vftable=??_7cTSBadge@@6BcITSBadge@@@")

namespace {

constexpr int16_t kProgressProperty = 0;
constexpr int32_t kGoldLevel = 3;

// The token of a Sim who is a level better at every badge.
constexpr uint32_t kExtraLevelToken = 0xf087ac5c;
constexpr uint16_t kTokenFlagMask = 3; // the token has neither of these flags

int32_t LevelOf(uint16_t progress, int16_t extraLevels)
{
    if (progress >= cTSBadge::kGold) return kGoldLevel;
    if (progress >= cTSBadge::kSilver) return extraLevels + 2;
    if (progress >= cTSBadge::kBronze) return extraLevels + 1;
    return extraLevels;
}

} // namespace

cTSBadge::cTSBadge(cITSInventoryToken *entry, int16_t extraLevels)
{
    if (!entry || !IsBadgeGuid(entry->GetGuid())) return;
    mGuid = entry->GetGuid();
    mDefinition = static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(mGuid));
    if (mDefinition) mLevel = LevelOf(entry->GetProperty(kProgressProperty), extraLevels);
    else mGuid = 0;
}

cTSBadge::~cTSBadge() noexcept = default;

uint32_t cTSBadge::GuidOfKind(int kind)
{
    switch (kind) {
    case 0: return 0x505fdc28;
    case 1: return 0x705fdc8f;
    case 2: return 0x905fdbb5;
    case 3: return 0x505fdbc6;
    case 4: return 0xb05fdc1b;
    case 5: return 0x105fdc52;
    case 6: return 0xd05fdb91;
    case 7: return 0x1215a8c1;
    case 8: return 0x12297157;
    case 9: return 0xf3d9b8da;
    case 10: return 0xd3db2a27;
    default: return 0;
    }
}

bool __cdecl cTSBadge::IsBadgeGuid(uint32_t guid)
{
    for (int kind = 0; kind < kKinds; ++kind) {
        if (GuidOfKind(kind) == guid) return true;
    }
    return false;
}

cITSBadge *__cdecl cTSBadge::Create(cITSInventoryToken *entry, int16_t extraLevels)
{
    if (!entry || !IsBadgeGuid(entry->GetGuid())) return nullptr;
    return new cTSBadge(entry, extraLevels);
}

bool cTSBadge::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSBadge::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSBadge *>(this);
    AddRef();
    return true;
}

bool cTSBadge::GetName(cIGZString *out) { return mDefinition && mDefinition->CopyCatalogName(out); }

bool cTSBadge::GetDescription(cIGZString *out) { return mDefinition && mDefinition->CopyCatalogText(out); }

bool cTSBadge::IsEqual(cITSBadge *other) { return other->GetGuid() == GetGuid() && other->GetLevel() == GetLevel(); }

bool cTSBadge::IsNotEqual(cITSBadge *other) { return !IsEqual(other); }

void __cdecl CollectBadges(uint32_t neighborId, BadgeList *out, bool earnedOnly)
{
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals ? globals->GetNeighborhood() : nullptr;
    cITSInventory *const inventory =
        neighborhood ? As<cITSInventory>(neighborhood->GetSimInventory(neighborId)) : nullptr;
    if (!inventory) return;
    const cITSInventory::Iterator noToken = inventory->TokensEnd();
    const int16_t extraLevels = inventory->FindToken(kExtraLevelToken, 0, 0, kTokenFlagMask, false, 0) != noToken;
    const cITSInventory::Iterator noEntry = inventory->EntriesEnd();
    for (int kind = 0; kind < cTSBadge::kKinds; ++kind) {
        const cITSInventory::Iterator entry = inventory->FindEntry(cTSBadge::GuidOfKind(kind), 0);
        if (entry == noEntry) continue;
        const cRZAutoRefCount<cITSBadge> badge(cTSBadge::Create(entry->Get(), extraLevels));
        if (badge && (!earnedOnly || badge->GetLevel() != 0)) out->push_back(badge);
    }
}

void __cdecl CollectBadgesOf(cITSNeighbor *neighbor, BadgeList *out, bool earnedOnly)
{
    if (neighbor) CollectBadges(neighbor->GetId(), out, earnedOnly);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSBadgeAdapters;

cTSBadge *__fastcall Adapters::Construct(void *memory, void *, cITSInventoryToken *entry, int32_t extraLevels)
{
    return ::new (memory) cTSBadge(entry, static_cast<int16_t>(extraLevels));
}
cTSBadge *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSBadge::~cTSBadge();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->Self::QueryInterface(riid, out);
}
bool __fastcall Adapters::GetName(cITSBadge *face, void *, cIGZString *out)
{
    return static_cast<Self *>(face)->Self::GetName(out);
}
bool __fastcall Adapters::GetDescription(cITSBadge *face, void *, cIGZString *out)
{
    return static_cast<Self *>(face)->Self::GetDescription(out);
}
bool __fastcall Adapters::IsEqual(cITSBadge *face, void *, cITSBadge *other)
{
    return static_cast<Self *>(face)->Self::IsEqual(other);
}
bool __fastcall Adapters::IsNotEqual(cITSBadge *face, void *, cITSBadge *other)
{
    return static_cast<Self *>(face)->Self::IsNotEqual(other);
}
