// cTSWinProcGiveGiftThumbnail (src/ui/cTSWinProcGiveGiftThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcGiveGiftThumbnail.h"

#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/TopCallersA.h"  // SetWindowEnabled
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h"
#include "ui/RewardsCatalogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // ui_image::ApplyAlphaMask

#pragma comment(linker, "/alternatename:_cTSWinProcGiveGiftThumbnail_Constructor=??0cTSWinProcGiveGiftThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGiveGiftThumbnail_Destructor=??1cTSWinProcGiveGiftThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGiftThumbnail_vftable=??_7cTSWinProcGiveGiftThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGiftThumbnail_face_vftable=??_7cTSWinProcGiveGiftThumbnail@@6BcITSWinProcGiveGiftThumbnail@@@")

using namespace rewards_catalog; // the windows of a thumbnail's script are the same

namespace {

constexpr uint32_t kObjectPicture = 1; // the instance of an object's own picture in its package

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &control) { return static_cast<cIGZWin *>(control->GetWindow()); }

} // namespace

cTSWinProcGiveGiftThumbnail::cTSWinProcGiveGiftThumbnail() {}

cTSWinProcGiveGiftThumbnail::~cTSWinProcGiveGiftThumbnail() noexcept {}

bool cTSWinProcGiveGiftThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcGiveGiftThumbnail::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcGiveGiftThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcGiveGiftThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    ForgetObject();
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    LoadMask(mWindow.Get(), kAvailableMask, mEnabledMask);
    LoadMask(mWindow.Get(), kUnavailableMask, mDisabledMask);
    return true;
}

bool cTSWinProcGiveGiftThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    ForgetObject();
    mButton = nullptr;
    mPicture = nullptr;
    mEnabledMask = nullptr;
    mDisabledMask = nullptr;
    return true;
}

bool cTSWinProcGiveGiftThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != kButtonClicked) return false;
    if (message->param2 == kButton) {
        SetSelected(true);
        PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kCommandItemClicked,
                               mItemIndex, mCellIndex);
    }
    return true;
}

bool cTSWinProcGiveGiftThumbnail::IsSelected() { return mWindow && FindChildIsOn(mWindow.Get(), kButton); }

void cTSWinProcGiveGiftThumbnail::SetSelected(bool selected)
{
    if (mWindow) FindChildAndSetEnabled(mWindow.Get(), kButton, selected);
}

void cTSWinProcGiveGiftThumbnail::ForgetObject()
{
    mShownObjectId = 0;
    mShownGuid = 0;
}

bool cTSWinProcGiveGiftThumbnail::IsShown(cITSObject *object) const
{
    return object->GetObjectId() == mShownObjectId && object->GetObjectInfo()->GetGUID() == mShownGuid;
}

void cTSWinProcGiveGiftThumbnail::SetItem(cITSObject *object, cITSInventoryToken *, bool refresh,
                                          const cIGZString *tooltip)
{
    if (!refresh && object && IsShown(object)) return;
    if (object) {
        mShownObjectId = object->GetObjectId();
        mShownGuid = object->GetObjectInfo()->GetGUID();
    } else {
        ForgetObject();
    }

    if (!mWindow || !object) {
        if (mPicture) WindowOf(mPicture)->Hide();
        return;
    }
    SetWindowEnabled(As<ifaces::cIGZWin>(mWindow.Get()), kFrame, 1);
    if (mButton) mButton->SetTooltip(tooltip);
    if (!mPicture) return;
    if (const cRZAutoRefCount<cIGZBuffer> picture = MakePicture(object)) {
        WindowOf(mPicture)->SetVisible(1);
        mPicture->SetImage(As<cIGZLegacyImage>(picture.Get()));
    } else {
        WindowOf(mPicture)->Hide();
    }
}

cRZAutoRefCount<cIGZBuffer> cTSWinProcGiveGiftThumbnail::MakePicture(cITSObject *object)
{
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return {};
    cRZAutoRefCount<cIGZBuffer> picture = MakeObjectPicture(thumbnails, mPicture.Get(), object, kObjectPicture);
    if (picture) ui_image::ApplyAlphaMask(mEnabledMask.Get(), picture.Get());
    return picture;
}
