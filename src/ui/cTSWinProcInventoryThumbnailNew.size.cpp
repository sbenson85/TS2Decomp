// cTSWinProcInventoryThumbnailNew (src/ui/cTSWinProcInventoryThumbnailNew.h).
#include "ui/cTSWinProcInventoryThumbnailNew.h"

#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ts/cTSObject.h"
#include "ui/UIImageGray.h"
#include "ui/cTSUIPaintingService.h" // ui_image::ApplyAlphaMask

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryThumbnailNew_vftable=??_7cTSWinProcInventoryThumbnailNew@@6B@")

namespace {

// The image that the control in `window` shows, null when there is no such control.
cRZAutoRefCount<cIGZBuffer> ImageOf(ifaces::cIGZWin *window, uint32_t control)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    cRZAutoRefCount<cIGZBuffer> image;
    if (window->GetChildInterface(control, cIGZWinBitmap::kIID, bitmap.AsPPVoid()))
        bitmap->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
    return image;
}

} // namespace

cTSWinProcInventoryThumbnailNew::cTSWinProcInventoryThumbnailNew() {}

cTSWinProcInventoryThumbnailNew::~cTSWinProcInventoryThumbnailNew() noexcept {}

bool cTSWinProcInventoryThumbnailNew::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcObjectThumbnail2::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcInventoryThumbnailNew::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcObjectThumbnail2::OnGenMessage5(window, message)) return false;
    mEnabledMask = ImageOf(mWindow.Get(), kEnabledMask);
    mDisabledMask = ImageOf(mWindow.Get(), kDisabledMask);
    return true;
}

bool cTSWinProcInventoryThumbnailNew::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mEnabledMask = nullptr;
    mDisabledMask = nullptr;
    return cTSWinProcObjectThumbnail2::OnGenMessage6(window, message);
}

void cTSWinProcInventoryThumbnailNew::SetItem(cITSObject *object, uint32_t index, const cIGZString *tooltip, bool enabled)
{
    if (!object) return;
    SetObject(static_cast<int16_t>(object->GetObjectId()), index, true);
    SetTooltip(tooltip);
    cRZAutoRefCount<cIGZBuffer> picture;
    mPicture->GetImage(cIGZBuffer::kIid, picture.AsPPVoid());
    SetWindowEnabled(mWindow.Get(), kFrame, enabled);
    if (enabled) {
        ui_image::ApplyAlphaMask(mEnabledMask.Get(), picture.Get());
    } else {
        ui_image::ConvertToGray(picture.Get(), 0.3f, 0.6f, 0.1f);
        ui_image::ApplyAlphaMask(mDisabledMask.Get(), picture.Get());
    }
}
