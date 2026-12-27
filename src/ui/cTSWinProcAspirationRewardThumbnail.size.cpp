// cTSWinProcAspirationRewardThumbnail (src/ui/cTSWinProcAspirationRewardThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcAspirationRewardThumbnail.h"

#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ts/cITSProduct.h"
#include "ui/RewardsCatalogParts.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized

#pragma comment(linker, "/alternatename:_cTSWinProcAspirationRewardThumbnail_Constructor=??0cTSWinProcAspirationRewardThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcAspirationRewardThumbnail_Destructor=??1cTSWinProcAspirationRewardThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationRewardThumbnail_vftable=??_7cTSWinProcAspirationRewardThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationRewardThumbnail_face_vftable=??_7cTSWinProcAspirationRewardThumbnail@@6BcITSWinProcAspirationRewardThumbnail@@@")

using namespace rewards_catalog;

cTSWinProcAspirationRewardThumbnail::cTSWinProcAspirationRewardThumbnail() {}

cTSWinProcAspirationRewardThumbnail::~cTSWinProcAspirationRewardThumbnail() noexcept {}

bool cTSWinProcAspirationRewardThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcAspirationRewardThumbnail::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcAspirationRewardThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcAspirationRewardThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    LoadMask(mWindow.Get(), kAvailableMask, mAvailableMask);
    LoadMask(mWindow.Get(), kUnavailableMask, mUnavailableMask);
    return true;
}

bool cTSWinProcAspirationRewardThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mButton = nullptr;
    mPicture = nullptr;
    mAvailableMask = nullptr;
    mUnavailableMask = nullptr;
    return true;
}

bool cTSWinProcAspirationRewardThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != kButtonClicked) return false;
    if (message->param2 == kButton) {
        SetSelected(true);
        PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand,
                               kCommandRewardClicked, mProductIndex, mCellIndex);
    }
    return true;
}

void cTSWinProcAspirationRewardThumbnail::SetProduct(cITSProduct *product, bool available)
{
    if (!mWindow || !product) return;
    SetWindowEnabled(As<ifaces::cIGZWin>(mWindow.Get()), kFrame, available);
    if (mButton) mButton->SetTooltip(FormatIntegerLocalized(product->GetPrice()));
    if (mPicture) ShowProductPicture(mPicture.Get(), product, available, mAvailableMask.Get(), mUnavailableMask.Get());
}

void cTSWinProcAspirationRewardThumbnail::SetSelected(bool selected)
{
    if (mButton) mButton->SetOnState(selected);
}
