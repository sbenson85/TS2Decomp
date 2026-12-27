// Wallpaper put on walls and fences with undo (src/ts/cTSUserToolUndoableWallpaper.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableWallpaper.h"

#include "game/vtable.h" // As
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "sg/SgSystemService.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cWallManager.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSCatalog.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"

#include <cstring>
#include <ranges>
#include <utility>

using nTSWorld::cIPartitionManager;
using nTSWorld::WorldName;

namespace {

constexpr uint32_t kFenceId = 0x12d;      // the catalogue's entry for every fence (worldcatalog::IsFenceId)
constexpr uint32_t kWallPattern = 0;      // FindPattern's type
constexpr uint32_t kWallsChanged = 1;     // PostWorldChangedMessage's kind

cITSCatalog *Catalog() { return TSGlobals()->GetCatalog(); }

nTSSG::cITSSGSystem *Scene() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }

bool SameName(WorldName a, WorldName b)
{
    if (!a.text || !b.text) return a.text == b.text;
    return _stricmp(a.text, b.text) == 0;
}

// 0x6bc3a4: the price of a side covered with the pattern, or with `resale` what the shop gives for one; an unknown
// non-null name gets the default pattern's price, and a null name gives 0.
int32_t PatternPrice(WorldName pattern, bool resale)
{
    cITSCatalog *const catalog = Catalog();
    auto *const product = static_cast<cIPatternProduct *>(catalog->FindPattern(kWallPattern, pattern.text, true));
    if (!product) return 0;
    const auto price =
        static_cast<int32_t>(As<cITSProduct>(static_cast<cIProductMaterial *>(product))->GetPrice());
    return resale ? static_cast<int32_t>(static_cast<float>(price) * catalog->GetValueScale()) : price;
}

// 0x6bbf4f: the pattern the wall is built with.
WorldName DefaultPatternOf(uint32_t wallId)
{
    auto *wall = static_cast<cITSProductWall *>(Catalog()->FindWallByKey(wallId));
    if (!wall) wall = static_cast<cITSProductHalfWall *>(Catalog()->FindHalfWallByKey(wallId));
    return {wall->GetDefaultPatternName()};
}

} // namespace

// 0x6bbebc
cTSUserToolUndoableWallpaper::cTSUserToolUndoableWallpaper() : mIsInWorld(false) {}

// 0x6bbf0f
cTSUserToolUndoableWallpaper::~cTSUserToolUndoableWallpaper() noexcept = default;

// 0x6bc1fe
cIGZUnknown *__cdecl cTSUserToolUndoableWallpaper::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableWallpaper);
}

// 0x6bc190
uint32_t cTSUserToolUndoableWallpaper::DoSelf()
{
    cIPartitionManager *const partitions = mWorldDB->GetPartitions();
    for (const auto &[side, change] : mChanges) {
        if (change.mIsFence) partitions->SetFencePattern(&change.mAfter, &side);
        else partitions->SetWallPattern(&change.mAfter, &side);
    }
    mIsInWorld = true;
    PostWorldChangedMessage(kWallsChanged);
    return 0;
}

// 0x6bc38f
uint32_t cTSUserToolUndoableWallpaper::UndoSelf()
{
    ExchangeAllBackwards();
    PostWorldChangedMessage(kWallsChanged);
    return 0;
}

// 0x6bc2f7
uint32_t cTSUserToolUndoableWallpaper::RedoSelf()
{
    ExchangeAll();
    PostWorldChangedMessage(kWallsChanged);
    return 0;
}

// 0x6bc30c
uint32_t cTSUserToolUndoableWallpaper::CommitSelf()
{
    ExchangeAllBackwards();
    mChanges.clear();
    return 0;
}

// 0x6bc024
void cTSUserToolUndoableWallpaper::SetPattern(const WallSegment *side, const WorldName *pattern, bool isFence)
{
    cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    WorldName before{nullptr};
    const auto found = mChanges.find(*side);
    if (found == mChanges.end()) {
        before = isFence ? partitions->GetFenceRecord(side) : partitions->GetWallRecord(side);
        mChanges[*side] = {before, *pattern, isFence};
    } else {
        if (SameName(found->second.mAfter, *pattern)) return;
        found->second.mAfter = *pattern;
    }
    ApplyPattern(pattern, side, isFence);

    // What was there is paid back only when the wall gets the pattern it was built with.
    // ORIGINAL-BUG: a side covered before by this same record has no `before` here, so nothing is paid back,
    // and what the first covering cost is not refunded.
    const int32_t price = PatternPrice(*pattern, false);
    const uint32_t wallId = isFence ? kFenceId : partitions->GetWallId(side);
    const int32_t refund = SameName(*pattern, DefaultPatternOf(wallId)) ? PatternPrice(before, true) : 0;
    SetCost(UnidentifiedFlooredValue() - refund + price);
}

// 0x6bc236
void cTSUserToolUndoableWallpaper::RereadPatternsBefore()
{
    cIPartitionManager *const partitions = mWorldDB->GetPartitions();
    for (auto &[side, change] : mChanges)
        change.mBefore = change.mIsFence ? partitions->GetFenceRecord(&side) : partitions->GetWallRecord(&side);
}

// 0x6bbfa3
void cTSUserToolUndoableWallpaper::ApplyPattern(const WorldName *pattern, const WallSegment *side, bool isFence)
{
    if (mIsInWorld) {
        cIPartitionManager *const partitions = mWorldDB->GetPartitions();
        if (isFence) partitions->SetFencePattern(pattern, side);
        else partitions->SetWallPattern(pattern, side);
        return;
    }
    static_cast<nTSSG::cIWallManager *>(Scene()->GetWallManager())->SetWallPattern(&pattern->text, side, isFence);
    if (isFence) return;
    // The pool manager keeps the name's address as a number.
    static_cast<nTSSG::cICurvedPoolManager *>(Scene()->GetCurvedPoolManager())
        ->SetWallPattern(reinterpret_cast<const uint32_t *>(&pattern->text), side);
}

// 0x6bc34f
void cTSUserToolUndoableWallpaper::ExchangeAllBackwards()
{
    for (ChangeMap::value_type &change : mChanges | std::views::reverse) ExchangePatterns(change);
}

// 0x6bc2c6
void cTSUserToolUndoableWallpaper::ExchangeAll()
{
    for (ChangeMap::value_type &change : mChanges) ExchangePatterns(change);
}

// 0x6bc320
void cTSUserToolUndoableWallpaper::ExchangePatterns(ChangeMap::value_type &change)
{
    auto &[side, patterns] = change;
    const WorldName pattern = patterns.mBefore;
    ApplyPattern(&pattern, &side, patterns.mIsFence);
    std::swap(patterns.mBefore, patterns.mAfter);
}

void __fastcall cTSUserToolUndoableWallpaperAdapters::SetPattern(cTSUserToolUndoableWallpaper *self, void *,
                                                                 const worldstructure::WallSegment *side,
                                                                 const WorldName *pattern, bool isFence)
{
    self->SetPattern(side, pattern, isFence);
}
