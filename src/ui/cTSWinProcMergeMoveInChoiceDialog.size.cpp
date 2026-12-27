// The rent-or-merge dialog (src/ui/cTSWinProcMergeMoveInChoiceDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcMergeMoveInChoiceDialog.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersA.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMergeMoveInChoiceDialog_vftable=??_7cTSWinProcMergeMoveInChoiceDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMergeMoveInChoiceDialog_face_vftable=??_7cTSWinProcMergeMoveInChoiceDialog@@6BcITSWinProcMergeMoveInChoiceDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMergeMoveInChoiceDialog_filter_vftable=??_7cTSWinProcMergeMoveInChoiceDialog@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcMergeMoveInChoiceDialog_Constructor=??0cTSWinProcMergeMoveInChoiceDialog@@QAE@_N@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcMergeMoveInChoiceDialog_Destructor=??1cTSWinProcMergeMoveInChoiceDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

Window *WindowOf(cIGZWinBtn *button) { return As<Window>(button->GetWindow()); }

} // namespace

cTSWinProcMergeMoveInChoiceDialog::cTSWinProcMergeMoveInChoiceDialog(bool load)
{
    if (load) LoadDialog();
}

cTSWinProcMergeMoveInChoiceDialog::~cTSWinProcMergeMoveInChoiceDialog() noexcept {}

bool cTSWinProcMergeMoveInChoiceDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcMergeMoveInChoiceDialog::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcMergeMoveInChoiceDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcMergeMoveInChoiceDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    mWindow->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    mWindow->GetChildInterfaceRecursive(kButtonAccept, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButtonMoveIn, cIGZWinBtn::kIID, mMoveInButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButtonMerge, cIGZWinBtn::kIID, mMergeButton.AsPPVoid());
    return true;
}

bool cTSWinProcMergeMoveInChoiceDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow->RemoveMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    mWindow = nullptr;
    mMoveInButton = nullptr;
    mAcceptButton = nullptr;
    mMergeButton = nullptr;
    return true;
}

bool cTSWinProcMergeMoveInChoiceDialog::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(kCommandButtonClick) && OnButtonClick(window, message);
}

bool cTSWinProcMergeMoveInChoiceDialog::CanAccept() const
{
    return mAcceptButton && WindowOf(mAcceptButton.Get())->IsFlagSet(cGZWin::kFlagEnabled);
}

bool cTSWinProcMergeMoveInChoiceDialog::OnKeyDown(Window *window, WindowMessage *message)
{
    if (message->param3 != nhood_preview::kKeyEnter || !CanAccept()) return false;
    WindowMessage press = nhood_preview::ButtonClick(kButtonAccept);
    return OnButtonClick(window, &press);
}

bool cTSWinProcMergeMoveInChoiceDialog::FilterMessage(Window *window, WindowMessage *message)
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

bool cTSWinProcMergeMoveInChoiceDialog::IsChoiceMade() const
{
    return mMoveInButton->IsChecked() || mMergeButton->IsChecked();
}

bool cTSWinProcMergeMoveInChoiceDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kButtonMoveIn:
    case kButtonMerge: {
        cIGZWinBtn *const other = message->param2 == kButtonMoveIn ? mMergeButton.Get() : mMoveInButton.Get();
        if (other != nullptr) other->SetOnState(false);
        const bool choiceMade = IsChoiceMade();
        if (mAcceptButton) WindowOf(mAcceptButton.Get())->SetFlag(cGZWin::kFlagEnabled, choiceMade);
        return true;
    }
    case kButtonAccept:
        if (mMoveInButton && mMergeButton && mAcceptButton && mMoveInButton->IsChecked() != mMergeButton->IsChecked()) {
            if (mMergeButton->IsChecked()) ServiceCallWithHeld(window, kMerge);
            else if (mMoveInButton->IsChecked()) ServiceCallWithHeld(window, kMoveIn);
        }
        return true;
    case kButtonCancel:
        ServiceCallWithHeld(window, kCancelled);
        return true;
    default:
        return false;
    }
}

bool cTSWinProcMergeMoveInChoiceDialog::LoadDialog()
{
    return mControls || nhood_preview::LoadDialogWindow(kScriptInstance, this, mControls.AsOut());
}

uint32_t cTSWinProcMergeMoveInChoiceDialog::ShowModal()
{
    if (mWindow == nullptr || mShowing) {
        mShowing = false;
        return kCancelled;
    }
    const nhood_preview::WindowManagerRef winMgr;
    if (!winMgr) return kCancelled;
    mShowing = true;
    if (mMoveInButton && mMergeButton) {
        mMoveInButton->SetOnState(false);
        mMergeButton->SetOnState(false);
    }
    if (mAcceptButton) WindowOf(mAcceptButton.Get())->SetFlag(cGZWin::kFlagEnabled, false);
    vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow);
    const uint32_t choice = winMgr->DoModal(mWindow);
    mShowing = false;
    return choice;
}

void cTSWinProcMergeMoveInChoiceDialog::Cancel()
{
    if (mWindow != nullptr) ServiceCallWithHeld(mWindow, kCancelled);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcMergeMoveInChoiceDialogAdapters;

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
