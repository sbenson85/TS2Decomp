// cTSWinProcCollectionsGrid (src/ui/cTSWinProcCollectionsGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcCollectionsGrid.h"

#include "cas/cTSBinInfo.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZWinProc.h"
#include "ui/GridThumbnails.h"
#include "ui/cTSWinProcCollectionThumbnail.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcCollectionsGrid_Constructor=??0cTSWinProcCollectionsGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsGrid_vftable=??_7cTSWinProcCollectionsGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsGrid_grid_vftable=??_7cTSWinProcCollectionsGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsGrid_msgtarget_vftable=??_7cTSWinProcCollectionsGrid@@6BcIGZMessageTarget@@@")

using nTSCASCore::cITSBinInfo;

namespace {

constexpr uint32_t kUnknownIid = 1; // cIGZUnknown

bool operator==(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

} // namespace

cTSWinProcCollectionsGrid::cTSWinProcCollectionsGrid() {}

cTSWinProcCollectionsGrid::~cTSWinProcCollectionsGrid() noexcept { DropCollections(); }

void cTSWinProcCollectionsGrid::DropCollections()
{
    if (mOwnsCollections) delete mCollections;
    mCollections = nullptr;
}

bool cTSWinProcCollectionsGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcCollectionsGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (mCollections) mCollections->clear();
    DropCollections();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

uint32_t cTSWinProcCollectionsGrid::GetItemCount()
{
    return mCollections ? static_cast<uint32_t>(mCollections->size()) : 0;
}

bool cTSWinProcCollectionsGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= GetItemCount()) return false;
    const auto thumbnail = ThumbnailIn<cTSWinProcCollectionThumbnail>(*cell, cTSWinProcCollectionThumbnail::kIID);
    if (!thumbnail) return false;
    thumbnail->SetCollection(static_cast<cITSBinInfo *>(mCollections->at(index).Get()), index);
    return true;
}

bool cTSWinProcCollectionsGrid::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    const cRZAutoRefCount<cTSWinProcCollectionThumbnail> thumbnail(new cTSWinProcCollectionThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(mThumbnailScriptId, As<cIGZUnknown>(parent), procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->mWindow; // the script's window, which the thumbnail was attached to
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcCollectionsGrid::ResetAndRefresh(bool rebuildLayout)
{
    if (mCollections) mCollections->clear();
    cTSWinProcGrid::ResetAndRefresh(rebuildLayout);
}

void cTSWinProcCollectionsGrid::SetCollections(nTSCASCore::BinList *collections)
{
    DropCollections();
    mCollections = collections;
    mOwnsCollections = false;
}

bool cTSWinProcCollectionsGrid::SelectCollection(const cGZPersistResourceKey &key)
{
    if (!mCollections) return false;
    const auto found = std::ranges::find_if(*mCollections, [&](const nTSCASCore::BinRef &collection) {
        return collection && static_cast<cITSBinInfo *>(collection.Get())->GetKey() == key;
    });
    if (found == mCollections->end()) return false;
    SetItemSelected(static_cast<uint32_t>(found - mCollections->begin()), true, false, true);
    return true;
}
