// cTSWinProcBadgePopup (src/ui/cTSWinProcBadgePopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcBadgePopup.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcBusinessRewardPopup.h" // popup_picture

#pragma comment(linker, "/alternatename:_cTSWinProcBadgePopup_Constructor=??0cTSWinProcBadgePopup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBadgePopup_Destructor=??1cTSWinProcBadgePopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBadgePopup_vftable=??_7cTSWinProcBadgePopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBadgePopup_face_vftable=??_7cTSWinProcBadgePopup@@6BcITSWinProcPopup@@@")

cTSWinProcBadgePopup::cTSWinProcBadgePopup() {}

cTSWinProcBadgePopup::~cTSWinProcBadgePopup() noexcept {}

bool cTSWinProcBadgePopup::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mImage = nullptr;
    mMask = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

void cTSWinProcBadgePopup::SetContent(cIGZBuffer *image, const cIGZString *title, const cIGZString *description)
{
    mImage = image;
    mTitle = *title;
    mDescription = *description;
    auto *const window = As<ifaces::cIGZWin>(mWindow.mObject);
    if (!window) return;

    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (window->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) {
        if (!mMask) picture->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
        if (mImage) {
            popup_picture::FitToMask(mImage, mMask.Get());
            picture->SetImage(As<cIGZLegacyImage>(mImage.Get()));
        }
    }
    if (auto *const titleWindow = As<cIGZWin>(window->GetChildWindowFromIDRecursive(kTitle)))
        titleWindow->SetCaption(&mTitle);

    // The popup grows with the description, keeping the margin below it, and never gets smaller.
    int32_t bottom = window->GetHeight();
    int32_t margin = 0;
    cRZAutoRefCount<cIGZWinText> text;
    if (window->GetChildInterfaceRecursive(kDescription, cIGZWinText::kIID, text.AsPPVoid())) {
        margin = window->GetHeight() - text->GetWindow()->GetBottom();
        text->SetCaption(&mDescription);
        text->SizeToText(false, false);
        bottom = text->GetWindow()->GetBottom();
        if (bottom < window->GetHeight()) {
            bottom = window->GetHeight();
            margin = 0;
        }
    }
    window->SetHeight(bottom + margin);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcBadgePopupAdapters;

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
