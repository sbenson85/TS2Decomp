// cTSWinProcLTARewardPopup (src/ui/cTSWinProcLTARewardPopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcLTARewardPopup.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcBusinessRewardPopup.h" // popup_picture

#pragma comment(linker, "/alternatename:_cTSWinProcLTARewardPopup_Constructor=??0cTSWinProcLTARewardPopup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLTARewardPopup_Destructor=??1cTSWinProcLTARewardPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLTARewardPopup_vftable=??_7cTSWinProcLTARewardPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLTARewardPopup_face_vftable=??_7cTSWinProcLTARewardPopup@@6BcITSWinProcPopup@@@")

cTSWinProcLTARewardPopup::cTSWinProcLTARewardPopup() {}

cTSWinProcLTARewardPopup::~cTSWinProcLTARewardPopup() noexcept {}

bool cTSWinProcLTARewardPopup::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mImage = nullptr;
    mMask = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

void cTSWinProcLTARewardPopup::SetContent(cIGZBuffer *image, const cIGZString *title, const cIGZString *description)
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

using Adapters = cTSWinProcLTARewardPopupAdapters;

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
