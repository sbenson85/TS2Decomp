// cTSWinProcCareerRewardThumbnail (src/ui/cTSWinProcCareerRewardThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcCareerRewardThumbnail.h"

#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSCustomContentSupportProducts.h" // cIObjectProduct
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h" // GetThumbnailService
#include "ui/RewardProducts.h"
#include "ui/RewardsCatalogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcCareerRewardThumbnail_Constructor=??0cTSWinProcCareerRewardThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCareerRewardThumbnail_Destructor=??1cTSWinProcCareerRewardThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCareerRewardThumbnail_vftable=??_7cTSWinProcCareerRewardThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCareerRewardThumbnail_face_vftable=??_7cTSWinProcCareerRewardThumbnail@@6BcITSWinProcCareerRewardThumbnail@@@")

using namespace rewards_catalog;

namespace {

constexpr uint32_t kCareerObjectField = 0xd1; // of an object definition: the object that stands for the reward's career
constexpr int32_t kIconState = 5;             // which of that object's own pictures

// The object that stands for the career the reward belongs to; null for a product without one.
cITSObjectSelector *FindCareerObject(cITSProduct *product)
{
    const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
    cITSObjectSelector *const selector = object ? object->GetSelector() : nullptr;
    ifaces::cITSObjectDefinition *const definition = selector ? selector->GetDefinition() : nullptr;
    const uint32_t career = definition ? definition->GetField(kCareerObjectField) : 0;
    if (!career || !TSGlobals() || !TSGlobals()->GetObjectDefTable()) return nullptr;
    return static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(career));
}

} // namespace

cTSWinProcCareerRewardThumbnail::cTSWinProcCareerRewardThumbnail() {}

cTSWinProcCareerRewardThumbnail::~cTSWinProcCareerRewardThumbnail() noexcept {}

bool cTSWinProcCareerRewardThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcCareerRewardThumbnail::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcCareerRewardThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcCareerRewardThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    mWindow->GetChildInterface(kCareerIcon, cIGZWinBitmap::kIID, mCareerIcon.AsPPVoid());
    LoadMask(mWindow.Get(), kAvailableMask, mAvailableMask);
    LoadMask(mWindow.Get(), kUnavailableMask, mUnavailableMask);
    return true;
}

bool cTSWinProcCareerRewardThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mButton = nullptr;
    mCareerIcon = nullptr;
    mPicture = nullptr;
    mAvailableMask = nullptr;
    mUnavailableMask = nullptr;
    return true;
}

bool cTSWinProcCareerRewardThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != kButtonClicked) return false;
    if (message->param2 == kButton) {
        SetSelected(true);
        PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand,
                               kCommandRewardClicked, mProductIndex, mCellIndex);
    }
    return true;
}

void cTSWinProcCareerRewardThumbnail::SetProduct(cITSProduct *product, bool available)
{
    if (!mWindow || !product) return;
    SetWindowEnabled(As<ifaces::cIGZWin>(mWindow.Get()), kFrame, available);
    if (mButton) {
        const cRZString name(product->GetNameText());
        mButton->SetTooltip(&name);
    }
    if (mCareerIcon) ShowCareerIcon(product);
    if (mPicture) ShowProductPicture(mPicture.Get(), product, available, mAvailableMask.Get(), mUnavailableMask.Get());
}

void cTSWinProcCareerRewardThumbnail::ShowCareerIcon(cITSProduct *product)
{
    auto *const window = static_cast<cIGZWin *>(mCareerIcon->GetWindow());
    cRZAutoRefCount<cIGZBuffer> icon;
    cITSObjectSelector *const career = FindCareerObject(product);
    cITSUIThumbnailService *const thumbnails = career ? GetThumbnailService() : nullptr;
    if (thumbnails) {
        thumbnails->GetScaledPrebuiltThumbnail(career, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid,
                                               icon.AsPPVoid(), kIconState, true);
    }
    if (icon) {
        mCareerIcon->SetImage(As<cIGZLegacyImage>(icon.Get()));
        window->SetVisible(1);
    } else {
        window->Hide();
    }
}

void cTSWinProcCareerRewardThumbnail::SetSelected(bool selected)
{
    if (mWindow) FindChildAndSetEnabled(mWindow.Get(), kButton, selected);
}
