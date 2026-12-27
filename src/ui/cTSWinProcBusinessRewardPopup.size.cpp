// cTSWinProcBusinessRewardPopup (src/ui/cTSWinProcBusinessRewardPopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcBusinessRewardPopup.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcBusinessRewardPopup_Constructor=??0cTSWinProcBusinessRewardPopup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBusinessRewardPopup_Destructor=??1cTSWinProcBusinessRewardPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBusinessRewardPopup_vftable=??_7cTSWinProcBusinessRewardPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBusinessRewardPopup_face_vftable=??_7cTSWinProcBusinessRewardPopup@@6BcITSWinProcPopup@@@")

namespace popup_picture {

void ResizeImage(cRZAutoRefCount<cIGZBuffer> &image, uint32_t width, uint32_t height, Resize how)
{
    cRZAutoRefCount<cIGZBuffer> resized;
    if (how == Resize::kStretch) {
        ui_image::ScaleBuffer(image.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), cIGZBuffer::kIid,
                              resized.AsPPVoid(), 0);
    } else {
        ui_image::FitBuffer(image.Get(), width, height, cIGZBuffer::kIid, resized.AsPPVoid());
    }
    image = resized;
}

void FitToMask(cRZAutoRefCount<cIGZBuffer> &image, cIGZBuffer *mask)
{
    const uint32_t width = mask->GetWidth();
    const uint32_t height = mask->GetHeight();
    if (image->GetWidth() > width || image->GetHeight() > height) {
        ResizeImage(image, width, height, Resize::kStretch);
    } else if (image->GetWidth() < width || image->GetHeight() < height) {
        ResizeImage(image, width, height, Resize::kCrop);
    }
    ui_image::ApplyAlphaMask(mask, image.Get());
}

} // namespace popup_picture

cTSWinProcBusinessRewardPopup::cTSWinProcBusinessRewardPopup() {}

cTSWinProcBusinessRewardPopup::~cTSWinProcBusinessRewardPopup() noexcept {}

bool cTSWinProcBusinessRewardPopup::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mImage = nullptr;
    mMask = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

void cTSWinProcBusinessRewardPopup::SetContent(cIGZBuffer *image, const cIGZString *title, const cIGZString *description)
{
    mImage = image;
    mTitle = *title;
    mDescription = *description;
    auto *const window = As<ifaces::cIGZWin>(mWindow.mObject);
    if (!window) return;

    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (window->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) {
        if (!mMask) picture->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
        // DEVIATION(ub-fix): 0x77dafa measures the picture without a check, so a reward that has none (0x77d5ff ignores
        // the failure) crashes the game; the popup keeps the last one here.
        if (mImage) {
            popup_picture::FitToMask(mImage, mMask.Get());
            picture->SetImage(As<cIGZLegacyImage>(mImage.Get()));
        }
    }
    if (auto *const titleWindow = As<cIGZWin>(window->GetChildWindowFromIDRecursive(kTitle)))
        titleWindow->SetCaption(&mTitle);

    // The popup grows with the description and keeps the margin below it.
    int32_t bottom = window->GetHeight();
    int32_t margin = 0;
    cRZAutoRefCount<cIGZWinText> text;
    if (window->GetChildInterfaceRecursive(kDescription, cIGZWinText::kIID, text.AsPPVoid())) {
        margin = window->GetHeight() - text->GetWindow()->GetBottom();
        text->SetCaption(&mDescription);
        text->SizeToText(false, false);
        bottom = text->GetWindow()->GetBottom();
    }
    window->SetHeight(bottom + margin);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcBusinessRewardPopupAdapters;

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
void __fastcall Adapters::SetContent(Self *self, void *, cIGZBuffer *image, const cIGZString *title,
                                     const cIGZString *description)
{
    self->Self::SetContent(image, title, description);
}
