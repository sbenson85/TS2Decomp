// cTSWinProcInventoryThumbnail (src/ui/cTSWinProcInventoryThumbnail.h).
#include "ui/cTSWinProcInventoryThumbnail.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZWin.h"
#include "rz/TopCallersA.h"    // SetWindowEnabled
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h"
#include "ui/UIImageGray.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // ui_image::ApplyAlphaMask

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryThumbnail_vftable=??_7cTSWinProcInventoryThumbnail@@6B@")

namespace {

constexpr uint32_t kObjectPicture = 1; // the instance of an object's own picture in its package

// The image that the control in `window` shows, null when there is no such control.
cRZAutoRefCount<cIGZBuffer> ImageOf(ifaces::cIGZWin *window, uint32_t control)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    cRZAutoRefCount<cIGZBuffer> image;
    if (window->GetChildInterface(control, cIGZWinBitmap::kIID, bitmap.AsPPVoid()))
        bitmap->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
    return image;
}

ifaces::cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &control)
{
    return static_cast<ifaces::cIGZWin *>(control->GetWindow());
}

} // namespace

cTSWinProcInventoryThumbnail::cTSWinProcInventoryThumbnail() {}

cTSWinProcInventoryThumbnail::~cTSWinProcInventoryThumbnail() noexcept {}

bool cTSWinProcInventoryThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcInventoryThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    ForgetObject();
    mEnabledMask = ImageOf(mWindow.Get(), kEnabledMask);
    mDisabledMask = ImageOf(mWindow.Get(), kDisabledMask);
    return true;
}

bool cTSWinProcInventoryThumbnail::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    ForgetObject();
    mEnabledMask = nullptr;
    mDisabledMask = nullptr;
    return cTSWinProcGridThumbnail::OnGenMessage6(window, message);
}

bool cTSWinProcInventoryThumbnail::IsShown(cITSObject *object) const
{
    return object->GetObjectId() == mShownObjectId && object->GetObjectInfo()->GetGUID() == mShownGuid;
}

void cTSWinProcInventoryThumbnail::SetObject(cITSObject *object, bool enabled, bool refresh, const cIGZString *tooltip)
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
    SetWindowEnabled(mWindow.Get(), kFrame, enabled);
    SetTooltip(tooltip);
    if (!mPicture) return;
    const cRZAutoRefCount<cIGZBuffer> picture = MakePicture(object, enabled);
    if (picture) {
        WindowOf(mPicture)->SetVisible(1);
        mPicture->SetImage(As<cIGZLegacyImage>(picture.Get()));
    } else {
        WindowOf(mPicture)->Hide();
    }
}

cRZAutoRefCount<cIGZBuffer> cTSWinProcInventoryThumbnail::MakePicture(cITSObject *object, bool enabled)
{
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return {};
    cRZAutoRefCount<cIGZBuffer> picture = MakeObjectPicture(thumbnails, mPicture.Get(), object, kObjectPicture);
    if (!picture) return picture;

    if (enabled) {
        ui_image::ApplyAlphaMask(mEnabledMask.Get(), picture.Get());
    } else {
        ui_image::ConvertToGray(picture.Get(), 0.3f, 0.6f, 0.1f);
        ui_image::ApplyAlphaMask(mDisabledMask.Get(), picture.Get());
    }
    return picture;
}
