// cTSWinProcFamilyDescription (src/ui/cTSWinProcFamilyDescription.h). Built /O1 as the game's.
#include "ui/cTSWinProcFamilyDescription.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "gz/cGZWinMgrW32.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZString.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinSceneGraph.h"

#pragma comment(linker, "/alternatename:_cTSWinProcFamilyDescription_Constructor=??0cTSWinProcFamilyDescription@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFamilyDescription_Destructor=??1cTSWinProcFamilyDescription@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyDescription_vftable=??_7cTSWinProcFamilyDescription@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyDescription_popup_vftable=??_7cTSWinProcFamilyDescription@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyDescription_face_vftable=??_7cTSWinProcFamilyDescription@@6B@")

namespace {

cIGZWinMgr *WindowManager() { return static_cast<cIGZWinMgr *>(GetCachedServiceObjectD()); }

} // namespace

cTSWinProcFamilyDescription::cTSWinProcFamilyDescription() {}

cTSWinProcFamilyDescription::~cTSWinProcFamilyDescription() noexcept {}

bool cTSWinProcFamilyDescription::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcFamilyDescription::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcFamilyDescription *>(this);
    AddRef();
    return true;
}

bool cTSWinProcFamilyDescription::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kKeyDown: // any key the story does not take: it gives the focus back
        if (WindowManager()->GetFocus() == mStory->GetWindow()) WindowManager()->SetFocus(PopupWindow());
        return true;
    case cGZWinTextEdit::kNotifyTextChanged:
        if (mStory) {
            cRZString text;
            mStory->GetText(text);
            if (mFamily) mFamily->SetDescription(&text);
        }
        return true;
    case cGZWinTextEdit::kNotifyFocusLost:
        SetAvoidRect(&mSavedAvoidRect.left);
        return true;
    case cGZWinTextEdit::kNotifyFocusGained: {
        // The mouse can go anywhere on the screen now without hiding the popup.
        mSavedAvoidRect = mAvoidRect;
        const Rect screen = *As<Rect>(As<cIGZWin>(WindowManager()->GetMainWindow())->GetScreenAreaPtr());
        SetAvoidRect(&screen.left);
        return true;
    }
    default:
        // Not cTSWinProcPopup's (0x5d765c), which would hide the popup for a message of its own.
        return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

bool cTSWinProcFamilyDescription::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    return cTSWinProcPopup::OnGenMessage5(window, message);
}

bool cTSWinProcFamilyDescription::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<uint32_t>(message->param1) == kButtonClicked && OnButtonClick(window, message);
}

void cTSWinProcFamilyDescription::OnBeforeShow()
{
    if (!mFamily || !PopupWindow()) return;
    WindowManager()->SetFocus(PopupWindow());
    ShowText(kName, mFamily->GetName());
    ShowText(kFunds, UIMakeMoneyString(mFamily->GetFunds()));
    ShowText(kRelatedCount, FormatIntegerLocalized(static_cast<int32_t>(mFamily->FlushChanges())));
    ShowPicture();
    ShowStory();
}

void cTSWinProcFamilyDescription::ShowText(uint32_t control, const cIGZString *text)
{
    cRZAutoRefCount<cIGZWinText> label;
    if (PopupWindow()->GetChildInterface(control, cIGZWinText::kIID, label.AsPPVoid())) label->SetCaption(text);
}

void cTSWinProcFamilyDescription::ShowPicture()
{
    cRZAutoRefCount<cIGZWinBitmap> frame;
    if (!PopupWindow()->GetChildInterface(kPicture, cIGZWinBitmap::kIID, frame.AsPPVoid())) return;
    const nhood_ui::UIServicesRef services;
    if (!services.Get()) return;
    auto *const thumbnails = As<cITSUIThumbnailService>(services.Get()->GetService3());
    if (!thumbnails) return;
    cIGZWin *const window = static_cast<cIGZWin *>(frame->GetWindow());
    cRZAutoRefCount<cIGZBuffer> picture;
    if (thumbnails->GetFittedFamilyThumbnail(mFamily->GetFamilyId(), window->GetWidth(), window->GetHeight(),
                                             cIGZBuffer::kIid, picture.AsPPVoid())) {
        frame->SetImage(As<cIGZLegacyImage>(picture.Get()));
    }
}

void cTSWinProcFamilyDescription::ShowStory()
{
    if (!PopupWindow()->GetChildInterface(kStory, cIGZWinTextEdit::kIID, mStory.AsPPVoid())) return;
    mStory->SetFlagBits(cGZWinTextEdit::kStyleNotifyFocusGained);
    mStory->SetFlagBits(cGZWinTextEdit::kStyleNotifyFocusLost);
    mStory->SetText(mFamily->GetDescription(), false);
    mStory->ScrollToTop();
    UnionAvoidRect(static_cast<cIGZWin *>(mStory->GetWindow())->GetScreenAreaPtr());
}

void cTSWinProcFamilyDescription::OnBeforeHide()
{
    mFamily = nullptr;
    WindowManager()->SetFocus(PopupWindow());
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcFamilyDescriptionAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
void __fastcall Adapters::OnBeforeShow(Self *self) { self->Self::OnBeforeShow(); }
void __fastcall Adapters::OnBeforeHide(Self *self) { self->Self::OnBeforeHide(); }
