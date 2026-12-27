// cTSKissingPointsCodesGrid and its cells, cTSKissingPointsCodeThumbnail (src/ui/cTSKissingPointsCodesGrid.h). Built /O1 as
// the game's.
#include "ui/cTSKissingPointsCodesGrid.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZIniFile.h" // rzini::TrimBoth
#include "ui/cTSKissingPointsParts.h"
#include "ui/cTSKissingPointsPersonalStringDialog.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource

#pragma comment(linker, "/alternatename:_cTSKissingPointsCodeThumbnail_Constructor=??0cTSKissingPointsCodeThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsCodeThumbnail_vftable=??_7cTSKissingPointsCodeThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSKissingPointsCodesGrid_Constructor=??0cTSKissingPointsCodesGrid@@QAE@PAVcIGZWinGen@ifaces@@@Z")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsCodesGrid_vftable=??_7cTSKissingPointsCodesGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsCodesGrid_grid_vftable=??_7cTSKissingPointsCodesGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsCodesGrid_msgtarget_vftable=??_7cTSKissingPointsCodesGrid@@6BcIGZMessageTarget@@@")

namespace {

constexpr uint32_t kImageGroup = 0x499db772;

} // namespace

// ---- cTSKissingPointsCodeThumbnail -----------------------------------------------------------------------------------

cTSKissingPointsCodeThumbnail::cTSKissingPointsCodeThumbnail() {}

cTSKissingPointsCodeThumbnail::~cTSKissingPointsCodeThumbnail() noexcept {}

bool cTSKissingPointsCodeThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv || riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSKissingPointsCodeThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    mNameText = kissing_points::FindChild(mWindow.Get(), kNameText);
    mCodeText = kissing_points::FindChild(mWindow.Get(), kCodeText);
    if (mCodeText) mCodeFormat = *mCodeText->GetCaption();
    mWindow->GetChildInterfaceRecursive(kIcon, cIGZWinBitmap::kIID, mIcon.AsPPVoid());
    return true;
}

bool cTSKissingPointsCodeThumbnail::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick && message->param2 == kChangeButton) return ChangeText();
    return cTSWinProcGridThumbnail::OnCommand(window, message);
}

bool cTSKissingPointsCodeThumbnail::ChangeText()
{
    const cRZAutoRefCount<cTSKissingPointsPersonalStringDialog> dialog(new cTSKissingPointsPersonalStringDialog);
    dialog->LoadWindow();
    dialog->SetReward(mReward.Get());
    dialog->Run();
    Update();
    return true;
}

void cTSKissingPointsCodeThumbnail::SetReward(uint32_t index, cITSTradeableRewardInfo *reward)
{
    mIndex = index;
    mReward = reward;
    Update();
}

void cTSKissingPointsCodeThumbnail::Update()
{
    if (!mReward) return;
    if (mIcon) ShowIcon();
    if (mNameText) ShowName();
    if (mCodeText) ShowCode();
}

void cTSKissingPointsCodeThumbnail::ShowIcon()
{
    cRZAutoRefCount<cIGZBuffer> image;
    if (ui_image::LoadUIImageResource(mReward->GetValue(), cIGZBuffer::kIid, image.AsPPVoid(), kImageGroup))
        mIcon->SetImage(As<cIGZLegacyImage>(image.Get()));
}

void cTSKissingPointsCodeThumbnail::ShowName()
{
    cRZString text;
    text.Sprintf("%s %s", mReward->GetCode()->ToChar(), mReward->GetName()->ToChar());
    rzini::TrimBoth(text);
    mNameText->SetCaption(&text);
}

void cTSKissingPointsCodeThumbnail::ShowCode()
{
    const auto rewards = kissing_points::Rewards();
    cRZString code;
    if (!rewards || !rewards->MakeCode(&code, mReward->GetId(), mReward->GetCode())) return;
    cRZString text;
    text.Sprintf(mCodeFormat.ToChar(), code.ToChar());
    mCodeText->SetCaption(&text);
}

// ---- cTSKissingPointsCodesGrid ---------------------------------------------------------------------------------------

cTSKissingPointsCodesGrid::cTSKissingPointsCodesGrid(ifaces::cIGZWinGen *window)
{
    if (window) AttachToWindow(window, 0);
}

cTSKissingPointsCodesGrid::~cTSKissingPointsCodesGrid() noexcept {}

bool cTSKissingPointsCodesGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGrid2::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSKissingPointsCodesGrid::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGrid2::OnGenMessage5(window, message)) return false;
    mService = kissing_points::Rewards();
    UpdateLayout();
    return true;
}

bool cTSKissingPointsCodesGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mRewards.clear();
    return cTSWinProcGrid2::OnGenMessage6(window, message);
}

void cTSKissingPointsCodesGrid::UpdateLayout()
{
    if (mService) {
        mRewards.clear();
        mService->GetRewards(&mRewards, TradeableRewardEntry::kUnlocked);
    }
    cTSWinProcGrid2::UpdateLayout();
    const cRZAutoRefCount<cIGZWin> noRewards(kissing_points::FindChild(mWindow.Get(), kNoRewardsText));
    if (noRewards) noRewards->SetVisible(GetItemCount() == 0);
}

bool cTSKissingPointsCodesGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSKissingPointsCodeThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSKissingPointsCodeThumbnail::kIID, thumbnail.AsPPVoid())) return false;
    thumbnail->SetReward(index, mRewards[index].Get());
    return true;
}

cTSWinProcGridThumbnail *cTSKissingPointsCodesGrid::CreateThumbnail() { return new cTSKissingPointsCodeThumbnail; }
