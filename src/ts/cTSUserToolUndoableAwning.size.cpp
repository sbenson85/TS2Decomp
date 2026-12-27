// Awnings changed with undo (src/ts/cTSUserToolUndoableAwning.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableAwning.h"

#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/DetailObject.h"
#include "sg/cAwningManager.h"
#include "sg/cDisplayListCensorRenderStrategy.h"
#include "sg/cIDisplayList.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ui/cTSMainToolbarInternal.h"
#include "world/WorldMessageData.h"
#include "world/WorldService.h"

#include <cmath>

using nTSSG::cITSDisplayListRenderStrategy;
using nTSWorld::WorldPair;
using nTSWorld::WorldTile;

namespace {

constexpr uint32_t kNoPiece = 0xffffffff;

constexpr uint32_t kAwningsUpdatedMessage = 0xf057c9ab; // with a cAwningUpdateData
constexpr uint32_t kAwningsChanged = 8;                 // PostWorldChangedMessage's kind

// The scene's awnings have changed: what the renderer kept of them is out of date.
void InvalidateRenderStrategy()
{
    auto *const displayList = static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject());
    if (!displayList) return;
    nGZSceneGraph::cIDisplayListRenderStrategy *const strategy = displayList->GetRenderStrategy();
    cRZAutoRefCount<cITSDisplayListRenderStrategy> gameStrategy;
    if (strategy && strategy->QueryInterface(cITSDisplayListRenderStrategy::kIid, gameStrategy.AsPPVoid())) {
        gameStrategy->Invalidate();
    }
}

} // namespace

// 0x6bccb9
cTSUserToolUndoableAwning::cTSUserToolUndoableAwning() = default;

// 0x6bcce3
cTSUserToolUndoableAwning::~cTSUserToolUndoableAwning() noexcept = default;

// 0x6bcde8
cIGZUnknown *__cdecl cTSUserToolUndoableAwning::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableAwning);
}

// 0x6bcdcd
uint32_t cTSUserToolUndoableAwning::Do()
{
    const uint32_t result = cTSUserToolUndoable::Do();
    if (result == 0) AnnounceChanges();
    return result;
}

// 0x6bce77
uint32_t cTSUserToolUndoableAwning::UndoSelf()
{
    ExchangeAwnings();
    AnnounceChanges();
    return 0;
}

// 0x6bce77
uint32_t cTSUserToolUndoableAwning::RedoSelf()
{
    ExchangeAwnings();
    AnnounceChanges();
    return 0;
}

// 0x6bce8f
uint32_t cTSUserToolUndoableAwning::CommitSelf()
{
    ExchangeAwnings();
    mChanges.clear();
    return 0;
}

// 0x6bce20
void cTSUserToolUndoableAwning::ListTiles(nTSWorld::WorldCellList *out) const
{
    if (!out) return;
    for (const Change &change : mChanges) out->push_back(change.mTile);
}

// 0x6bcea6
void cTSUserToolUndoableAwning::SetAwning(const WorldTile *tile, const uint32_t *awningId)
{
    const int32_t price = PriceOf(awningId, false);
    const WorldPair before = mWorldDB->GetAwningPair(tile);
    const nTSWorld::AwningTile after{*awningId, kNoPiece};
    mWorldDB->SetAwningPair(&after, tile);
    mChanges.push_back({{tile->x, tile->y, tile->level}, before});
    mValueToFloor = static_cast<float>(price) + mValueToFloor - static_cast<float>(PriceOf(&before.first, false));
}

// 0x6bcd29
int32_t cTSUserToolUndoableAwning::PriceOf(const uint32_t *awningId, bool resale)
{
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (!catalog) return 0;
    auto *const awning = static_cast<cITSProductAwning *>(catalog->FindAwningByKey(*awningId));
    if (!awning) return 0;
    float price = static_cast<float>(static_cast<int32_t>(awning->GetPrice()));
    if (resale) price *= catalog->GetValueScale();
    return static_cast<int32_t>(std::floor(price));
}

// 0x6bcf75
void cTSUserToolUndoableAwning::ExchangeAwnings()
{
    // ORIGINAL-BUG: a tile changed twice needs the last change turned round first to have its first awning back.
    for (Change &change : mChanges) ExchangeAwning(change);
}

// 0x6bcfa8
void cTSUserToolUndoableAwning::ExchangeAwning(Change &change)
{
    const WorldTile tile{change.mTile.x, change.mTile.y, change.mTile.level};
    const nTSWorld::AwningTile awning{change.mBefore.first, change.mBefore.second};
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    change.mBefore = world->GetAwningPair(&tile);
    world->SetAwningPair(&awning, &tile);
}

// 0x6bcff2
void cTSUserToolUndoableAwning::AnnounceChanges()
{
    if (mChanges.empty()) return;
    auto *const awnings = static_cast<nTSSG::cIAwningManager *>(toolbar::SceneSystem()->GetAwningManager());
    nTSWorld::WorldCellList tiles;
    ListTiles(&tiles);
    awnings->UpdateLevel(mChanges.front().mTile.level, &tiles);

    const auto message = toolbar::NewMessage(kAwningsUpdatedMessage);
    const cRZAutoRefCount<nTSWorld::cAwningUpdateData> data(new nTSWorld::cAwningUpdateData(&tiles));
    message->SetIGZUnknown(data.Get());
    toolbar::MessageServer()->MessageSend(message.Get());
    PostWorldChangedMessage(kAwningsChanged);
    InvalidateRenderStrategy();
}

int32_t __fastcall cTSUserToolUndoableAwningAdapters::PriceOf(cTSUserToolUndoableAwning *, void *, const uint32_t *awningId,
                                                              bool resale)
{
    return cTSUserToolUndoableAwning::PriceOf(awningId, resale);
}
