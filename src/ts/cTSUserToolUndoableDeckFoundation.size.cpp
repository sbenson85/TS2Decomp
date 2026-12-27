// Building and removing decks with undo (src/ts/cTSUserToolUndoableDeckFoundation.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableDeckFoundation.h"

#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"

#include <cmath>
#include <tuple>

using nTSWorld::WorldTile;

namespace {

constexpr int32_t kQuarters = 4;
constexpr float kQuarter = 0.25f;

} // namespace

// 0x6bc765
bool cTSUserToolUndoableDeckFoundation::TileLess::operator()(const WorldTile &a, const WorldTile &b) const
{
    return std::tie(a.level, a.x, a.y, a.segments) < std::tie(b.level, b.x, b.y, b.segments);
}

// 0x6bc6dc
cTSUserToolUndoableDeckFoundation::cTSUserToolUndoableDeckFoundation() = default;

// 0x6bc745
cTSUserToolUndoableDeckFoundation::~cTSUserToolUndoableDeckFoundation() = default;

// 0x6bc864
cIGZUnknown *__cdecl cTSUserToolUndoableDeckFoundation::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableDeckFoundation);
}

// 0x6bc7b0
uint32_t cTSUserToolUndoableDeckFoundation::Do()
{
    MakeChildrenFree();
    return cTSUserToolUndoable::Do();
}

// 0x1ad030 (folded)
int32_t cTSUserToolUndoableDeckFoundation::GetTotalCost() { return UnidentifiedFlooredValue(); }

// 0x6bc8e3
uint32_t cTSUserToolUndoableDeckFoundation::UndoSelf()
{
    ReverseAll();
    return 0;
}

uint32_t cTSUserToolUndoableDeckFoundation::RedoSelf()
{
    ReverseAll();
    return 0;
}

// 0x6bc8eb
uint32_t cTSUserToolUndoableDeckFoundation::CommitSelf()
{
    ReverseAll();
    mChanges.clear();
    return 0;
}

// 0x6bc902
void cTSUserToolUndoableDeckFoundation::SetDeckFoundation(const WorldTile *tile, const uint32_t *deckId)
{
    const int32_t price = PriceOf(deckId, false);
    for (int32_t i = 0; i < kQuarters; ++i) {
        const auto segment = static_cast<int8_t>(1 << i);
        if (!(tile->segments & segment)) continue;
        const WorldTile quarter{tile->x, tile->y, tile->level, segment};
        const uint32_t before = mWorldDB->GetDeckFoundation(&quarter);
        if (before == *deckId) continue;
        mWorldDB->SetDeckFoundation(deckId, &quarter);
        mChanges.push_back({quarter, before});
        mValueToFloor += static_cast<float>(price - PriceOf(&before, true)) * kQuarter;
    }
}

// 0x6bc89c
void cTSUserToolUndoableDeckFoundation::AddTilesTo(TileSet *out) const
{
    if (!out) return;
    for (const Change &change : mChanges) out->insert(change.mQuarter);
}

// 0x6bc7c0
int32_t __stdcall cTSUserToolUndoableDeckFoundation::PriceOf(const uint32_t *deckId, bool resale)
{
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (!catalog) return 0;
    auto *const product = static_cast<cITSProductDeckFoundation *>(catalog->FindDeckFoundationByKey(*deckId));
    if (!product) return 0;
    auto price = static_cast<float>(static_cast<int32_t>(product->GetPrice()));
    if (resale) price *= catalog->GetValueScale();
    return static_cast<int32_t>(std::floor(price));
}

// 0x6bca1a
void cTSUserToolUndoableDeckFoundation::ReverseAll()
{
    for (Change &change : mChanges) Reverse(&change);
}

// 0x6bca4d
void cTSUserToolUndoableDeckFoundation::Reverse(Change *change)
{
    const uint32_t deckId = change->mDeckId;
    change->mDeckId = mWorldDB->GetDeckFoundation(&change->mQuarter);
    mWorldDB->SetDeckFoundation(&deckId, &change->mQuarter);
}
