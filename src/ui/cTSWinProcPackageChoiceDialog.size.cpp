// The packaged lot's dialog (src/ui/cTSWinProcPackageChoiceDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcPackageChoiceDialog.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersA.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPackageChoiceDialog_vftable=??_7cTSWinProcPackageChoiceDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPackageChoiceDialog_face_vftable=??_7cTSWinProcPackageChoiceDialog@@6BcITSWinProcPackageChoiceDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPackageChoiceDialog_filter_vftable=??_7cTSWinProcPackageChoiceDialog@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcPackageChoiceDialog_Constructor=??0cTSWinProcPackageChoiceDialog@@QAE@_N@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcPackageChoiceDialog_Destructor=??1cTSWinProcPackageChoiceDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

Window *WindowOf(cIGZWinBtn *button) { return As<Window>(button->GetWindow()); }

} // namespace

cTSWinProcPackageChoiceDialog::cTSWinProcPackageChoiceDialog(bool load)
{
    if (load) LoadDialog();
}

cTSWinProcPackageChoiceDialog::~cTSWinProcPackageChoiceDialog() noexcept {}

bool cTSWinProcPackageChoiceDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcPackageChoiceDialog::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPackageChoiceDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcPackageChoiceDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    mWindow->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    mWindow->GetChildInterfaceRecursive(kButtonAccept, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButtonUpload, cIGZWinBtn::kIID, mDisabledButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButtonSaveToFile, cIGZWinBtn::kIID, mSaveToFileButton.AsPPVoid());
    return true;
}

bool cTSWinProcPackageChoiceDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow->RemoveMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    mWindow = nullptr;
    mDisabledButton = nullptr;
    mAcceptButton = nullptr;
    mSaveToFileButton = nullptr;
    return true;
}

bool cTSWinProcPackageChoiceDialog::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(kCommandButtonClick) && OnButtonClick(window, message);
}

bool cTSWinProcPackageChoiceDialog::CanAccept() const
{
    return mAcceptButton && WindowOf(mAcceptButton.Get())->IsFlagSet(cGZWin::kFlagEnabled);
}

bool cTSWinProcPackageChoiceDialog::OnKeyDown(Window *window, WindowMessage *message)
{
    if (message->param3 != nhood_preview::kKeyEnter || !CanAccept()) return false;
    WindowMessage press = nhood_preview::ButtonClick(kButtonAccept);
    return OnButtonClick(window, &press);
}

bool cTSWinProcPackageChoiceDialog::FilterMessage(Window *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kKeyDown) return false;
    if (message->param1 == nhood_preview::kKeyEnter && CanAccept()) {
        WindowMessage press = nhood_preview::ButtonClick(kButtonAccept);
        return OnButtonClick(window, &press);
    }
    if (message->param1 != nhood_preview::kKeyEscape) return false;
    ServiceCallWithHeld(window, kCancelled);
    return true;
}

bool cTSWinProcPackageChoiceDialog::IsChoiceMade() const
{
    return mDisabledButton->IsChecked() || mSaveToFileButton->IsChecked();
}

bool cTSWinProcPackageChoiceDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kButtonUpload:
    case kButtonSaveToFile: {
        cIGZWinBtn *const other = message->param2 == kButtonUpload ? mSaveToFileButton.Get() : mDisabledButton.Get();
        if (other != nullptr) other->SetOnState(false);
        const bool choiceMade = IsChoiceMade();
        if (mAcceptButton) WindowOf(mAcceptButton.Get())->SetFlag(cGZWin::kFlagEnabled, choiceMade);
        return true;
    }
    case kButtonAccept:
        if (mDisabledButton && mSaveToFileButton && mAcceptButton &&
            mDisabledButton->IsChecked() != mSaveToFileButton->IsChecked()) {
            if (mSaveToFileButton->IsChecked()) ServiceCallWithHeld(window, kSaveToFile);
            else if (mDisabledButton->IsChecked()) ServiceCallWithHeld(window, kUploadChoice);
        }
        return true;
    case kButtonCancel:
        ServiceCallWithHeld(window, kCancelled);
        return true;
    default:
        return false;
    }
}

bool cTSWinProcPackageChoiceDialog::LoadDialog()
{
    return mControls || nhood_preview::LoadDialogWindow(kScriptInstance, this, mControls.AsOut());
}

uint32_t cTSWinProcPackageChoiceDialog::ShowModal()
{
    if (mWindow == nullptr || mShowing) {
        mShowing = false;
        return kCancelled;
    }
    const nhood_preview::WindowManagerRef winMgr;
    if (!winMgr) return kCancelled;
    mShowing = true;
    WindowOf(mDisabledButton.Get())->SetFlag(cGZWin::kFlagEnabled, false);
    if (mSaveToFileButton) mSaveToFileButton->SetOnState(false);
    if (mAcceptButton) WindowOf(mAcceptButton.Get())->SetFlag(cGZWin::kFlagEnabled, false);
    vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow);
    const uint32_t choice = winMgr->DoModal(mWindow);
    mShowing = false;
    return choice;
}

void cTSWinProcPackageChoiceDialog::Cancel()
{
    if (mWindow != nullptr) ServiceCallWithHeld(mWindow, kCancelled);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPackageChoiceDialogAdapters;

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
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadDialog(Face *face) { return static_cast<Self *>(face)->Self::LoadDialog(); }
uint32_t __fastcall Adapters::ShowModal(Face *face) { return static_cast<Self *>(face)->Self::ShowModal(); }
