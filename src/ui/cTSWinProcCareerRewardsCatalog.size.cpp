// cTSWinProcCareerRewardsCatalog (src/ui/cTSWinProcCareerRewardsCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcCareerRewardsCatalog.h"

#include "gz/cGZWin.h" // kFlagVisible
#include "ui/RewardProducts.h"
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy
#include "ui/cTSWinProcCareerRewardThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcCareerRewardsCatalog_Constructor=??0cTSWinProcCareerRewardsCatalog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCareerRewardsCatalog_Destructor=??1cTSWinProcCareerRewardsCatalog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCareerRewardsCatalog_vftable=??_7cTSWinProcCareerRewardsCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCareerRewardsCatalog_grid_vftable=??_7cTSWinProcCareerRewardsCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCareerRewardsCatalog_msgtarget_vftable=??_7cTSWinProcCareerRewardsCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCareerRewardsCatalog_catalog_vftable=??_7cTSWinProcCareerRewardsCatalog@@6B@")

using Thumbnail = cITSWinProcCareerRewardThumbnail;

cTSWinProcCareerRewardsCatalog::cTSWinProcCareerRewardsCatalog()
{
    mNotifications.mIds.insert(kMsgCareerRewardsChanged);
}

cTSWinProcCareerRewardsCatalog::~cTSWinProcCareerRewardsCatalog() noexcept {}

bool cTSWinProcCareerRewardsCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcRewardsCatalog::kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcRewardsCatalog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcCareerRewardsCatalog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(As<cIGZWin>(window)) || message->id != kMsgCareerRewardsChanged)
        return cTSWinProcGrid::DoWinProcMessage(window, message);
    UpdateLayout();
    return true;
}

bool cTSWinProcCareerRewardsCatalog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mNotifications.AddNotifications(nullptr, As<cIGZUnknown>(window));
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, false);
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcCareerRewardsCatalog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mNotifications.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mProducts.clear();
    if (mDescription) {
        mDescription->GetPopup()->DestroyWindow();
        mDescription = nullptr;
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcCareerRewardsCatalog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != cTSWinProcCareerRewardThumbnail::kCommandRewardClicked)
        return cTSWinProcGrid::OnCommand(window, message);
    ShowItem(message->param2, message->param3);
    return true;
}

// ---- the grid --------------------------------------------------------------------------------------------------------

bool cTSWinProcCareerRewardsCatalog::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    return rewards_catalog::CreateThumbnail<cTSWinProcCareerRewardThumbnail>(parent, kThumbnailScript, cell);
}

bool cTSWinProcCareerRewardsCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mProducts.size()) return false;
    const auto thumbnail = rewards_catalog::ThumbnailOf<Thumbnail>(*cell);
    if (!thumbnail) return false;
    cITSProduct *const product = mProducts[index].Get();
    thumbnail->SetProduct(product, IsAvailable(product));
    thumbnail->SetProductIndex(index);
    thumbnail->SetSelected(mSelected == static_cast<int32_t>(index));
    return true;
}

void cTSWinProcCareerRewardsCatalog::SetCellIndex(GridCell *cell, uint32_t index)
{
    rewards_catalog::SetCellIndex<Thumbnail>(*cell, index);
}

void cTSWinProcCareerRewardsCatalog::UpdateLayout()
{
    if (!mWindow) return;
    mSelected = -1;
    rewards_catalog::HideDescription(mDescription);
    if (mVisibleCellCount == 0) {
        LoadProducts();
        cTSWinProcGrid::UpdateLayout();
    } else {
        SetPage(mCurrentPage);
    }
}

// ---- the rewards -----------------------------------------------------------------------------------------------------

void cTSWinProcCareerRewardsCatalog::LoadProducts() { rewards_catalog::LoadProducts(mProducts, &IsCareerReward); }

bool cTSWinProcCareerRewardsCatalog::IsAvailable(cITSProduct *product) const { return IsCareerRewardUnlocked(product); }

bool cTSWinProcCareerRewardsCatalog::HasAvailableItem()
{
    LoadProducts();
    for (const auto &product : mProducts) {
        if (IsAvailable(product.Get())) return true;
    }
    return false;
}

void cTSWinProcCareerRewardsCatalog::SetVisible(bool visible)
{
    if (mWindow) mWindow->SetFlag(cGZWin::kFlagVisible, visible);
    if (visible) UpdateLayout();
    else rewards_catalog::HideDescription(mDescription);
}

void cTSWinProcCareerRewardsCatalog::SelectItem(int32_t index)
{
    mSelected = index;
    rewards_catalog::ShowSelection<Thumbnail>(*this, mSelected);
}

void cTSWinProcCareerRewardsCatalog::ShowItem(uint32_t index, uint32_t cell)
{
    if (!mWindow || index >= mProducts.size()) return;
    SelectItem(static_cast<int32_t>(index));
    cITSProduct *const product = mProducts[index].Get();
    const bool available = IsAvailable(product);
    rewards_catalog::ShowDescription(*this, mDescription, product, available, cell);
    rewards_catalog::ReportSelection(*this, product, available);
}
