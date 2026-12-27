// cTSWinProcGameTipsGrid and its cells, cTSWinProcGameTipThumbnail (src/ui/cTSWinProcGameTipsGrid.h). Built /O1 as the
// game's.
#include "ui/cTSWinProcGameTipsGrid.h"

#include "ifaces/cIGZWinGen.h"
#include "rz/cRZString.h"
#include "ui/ElideText.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGameTipThumbnail_vftable=??_7cTSWinProcGameTipThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcGameTipsGrid_Constructor=??0cTSWinProcGameTipsGrid@@QAE@PAVcIGZWinGen@ifaces@@@Z")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGameTipsGrid_vftable=??_7cTSWinProcGameTipsGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGameTipsGrid_grid_vftable=??_7cTSWinProcGameTipsGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGameTipsGrid_msgtarget_vftable=??_7cTSWinProcGameTipsGrid@@6BcIGZMessageTarget@@@")

namespace {

constexpr uint32_t kNoItem = 0xffffffff;
constexpr int32_t kCaptionMargin = 0x14; // of the button's width

} // namespace

// ---- a cell ----------------------------------------------------------------------------------------------------------

cTSWinProcGameTipThumbnail::cTSWinProcGameTipThumbnail() {}

cTSWinProcGameTipThumbnail::~cTSWinProcGameTipThumbnail() noexcept {}

bool cTSWinProcGameTipThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv || riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

void cTSWinProcGameTipThumbnail::SetTip(cITSGameTip *tip, bool refresh)
{
    mTip = tip;
    if (refresh) Refresh();
}

void cTSWinProcGameTipThumbnail::Refresh()
{
    if (!mButton) return;
    cRZString name;
    if (mTip && !mTip->GetString0(&name)) mTip->GetString1(&name); // the short name, or else the title
    ui_text::SetElidedCaption(mButton->GetWindow(), &name, kCaptionMargin);
    SetTooltip(&name);
}

// ---- the grid --------------------------------------------------------------------------------------------------------

cTSWinProcGameTipsGrid::cTSWinProcGameTipsGrid(ifaces::cIGZWinGen *window)
{
    SetFlags(kFlagVerticalScrollbar, true);
    if (window) AttachToWindow(window, 0);
}

cTSWinProcGameTipsGrid::~cTSWinProcGameTipsGrid() noexcept {}

bool cTSWinProcGameTipsGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGrid2::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcGameTipsGrid::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    return cTSWinProcGrid2::OnGenMessage5(window, message);
}

bool cTSWinProcGameTipsGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mTips = nullptr;
    return cTSWinProcGrid2::OnGenMessage6(window, message);
}

uint32_t cTSWinProcGameTipsGrid::GetItemCount() { return mTips ? static_cast<uint32_t>(mTips->size()) : 0; }

cTSWinProcGridThumbnail *cTSWinProcGameTipsGrid::CreateThumbnail() { return new cTSWinProcGameTipThumbnail; }

bool cTSWinProcGameTipsGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcGameTipThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcGameTipThumbnail::kIID, thumbnail.AsPPVoid())) return false;
    thumbnail->SetTip(mTips->at(index).Get(), true);
    return true;
}

uint32_t cTSWinProcGameTipsGrid::GetItemIndex(uint32_t itemId)
{
    const uint32_t count = GetItemCount();
    for (uint32_t i = 0; i < count; ++i) {
        cITSGameTip *const tip = mTips->at(i).Get();
        if (tip && tip->GetId() == itemId) return i;
    }
    return kNoItem;
}

bool cTSWinProcGameTipsGrid::IsValidItemId(uint32_t itemId) { return GetItemIndex(itemId) != kNoItem; }

void cTSWinProcGameTipsGrid::UpdateLayout()
{
    cTSWinProcGrid2::UpdateLayout();
    if (mSelectedIds.empty() && GetItemCount() != 0) SetItemSelected(mTips->at(0)->GetId(), true, false, true);
}

void cTSWinProcGameTipsGrid::SetTips(GameTipList *tips, bool update)
{
    mTips = tips;
    if (update) UpdateLayout();
}

cITSGameTip *cTSWinProcGameTipsGrid::GetSelectedTip()
{
    const uint32_t index = GetFirstSelectedIndex();
    return index == kNoItem ? nullptr : mTips->at(index).Get();
}
