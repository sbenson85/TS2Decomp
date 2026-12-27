// cTSWinProcGroupNameDialog (src/ui/cTSWinProcGroupNameDialog.h). Built /O1 as the game's (slot bodies hooked to it).
#include "ui/cTSWinProcGroupNameDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcManageGroups.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGroupNameDialog_vftable=??_7cTSWinProcGroupNameDialog@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcGroupNameDialog_Constructor=??0cTSWinProcGroupNameDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGroupNameDialog_Destructor=??1cTSWinProcGroupNameDialog@@UAE@XZ")

namespace {
constexpr uint32_t kScriptInstance = 0xcafe0053; // the dialog's UI script
constexpr uint32_t kButtonIid = 0x8810;
constexpr uint32_t kNameEditId = 1;

void LetGo(RZUnknownSlot &slot)
{
    if (slot.mObject != nullptr) static_cast<cIGZUnknown *>(slot.mObject)->Release();
}

// Finds a control of the window again (the old one is let go first).
void Refind(RZUnknownSlot &slot, ifaces::cIGZWin *window, uint32_t id, uint32_t iid)
{
    if (slot.mObject != nullptr) {
        cIGZUnknown *old = static_cast<cIGZUnknown *>(slot.mObject);
        slot.mObject = nullptr;
        old->Release();
    }
    window->GetChildInterfaceRecursive(id, iid, &slot.mObject);
}
} // namespace

cTSWinProcGroupNameDialog::cTSWinProcGroupNameDialog() = default;

cTSWinProcGroupNameDialog::~cTSWinProcGroupNameDialog()
{
    LetGo(mNameEdit);
    LetGo(mSecondButton);
    LetGo(mFirstButton);
    LetGo(mWindow);
}

bool cTSWinProcGroupNameDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == kEscape) return Cancel();
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcGroupNameDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow.Assign(window);
    if (mWindow.mObject != nullptr) {
        Refind(mFirstButton, static_cast<ifaces::cIGZWin *>(mWindow.mObject), kFirstButtonId, kButtonIid);
        Refind(mSecondButton, static_cast<ifaces::cIGZWin *>(mWindow.mObject), kSecondButtonId, kButtonIid);
        Refind(mNameEdit, static_cast<ifaces::cIGZWin *>(mWindow.mObject), kNameEditId, cIGZWinTextEdit::kIID);
    }
    return true;
}

bool cTSWinProcGroupNameDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow.Assign(nullptr);
    mFirstButton.Assign(nullptr);
    mSecondButton.Assign(nullptr);
    mNameEdit.Assign(nullptr);
    return true;
}

bool cTSWinProcGroupNameDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != kCommandControl) return false;
    return OnButton(window, message);
}

bool cTSWinProcGroupNameDialog::OnButton(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    if (message->param2 == kFirstButtonId) return Accept();
    if (message->param2 == kSecondButtonId) return Cancel();
    return false;
}

void cTSWinProcGroupNameDialog::Detach()
{
    mOwner = nullptr;
    if (mWindow.mObject != nullptr) ServiceCallWithHeld(mWindow.mObject, 0);
}

void cTSWinProcGroupNameDialog::Attach(cTSWinProcManageGroups *owner)
{
    mOwner = owner;
    LoadUIScript(kScriptInstance, As<cIGZUnknown>(owner->mWindow.Get()), this, nullptr, true);
}

bool cTSWinProcGroupNameDialog::Show(const cIGZString *name)
{
    if (mWindow.mObject == nullptr) return true;
    auto *edit = static_cast<cIGZWinTextEdit *>(mNameEdit.mObject);
    if (edit != nullptr) edit->SetText(name, false);
    auto *window = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    if (mOwner != nullptr && mOwner->mWindow) {
        // Centre the window in the panel's.
        ifaces::cIGZWin *const panel = mOwner->mWindow.Get();
        int32_t windowWidth = window->GetWidth();
        int32_t x = (panel->GetWidth() - windowWidth) / 2;
        int32_t windowHeight = window->GetHeight();
        int32_t y = (panel->GetHeight() - windowHeight) / 2;
        if (x != window->GetLeft() || y != window->GetTop()) window->MoveTo(x, y);
    }
    window->SetVisible(1);
    window->BringToFront();
    if (edit != nullptr) {
        edit->SetSelection(0, name->Strlen());
        static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->SetFocus(edit->GetWindow());
    }
    return true;
}

bool cTSWinProcGroupNameDialog::Accept()
{
    if (mWindow.mObject == nullptr) return false;
    cRZString name;
    if (mOwner != nullptr && mNameEdit.mObject != nullptr) {
        static_cast<cIGZWinTextEdit *>(mNameEdit.mObject)->GetText(name);
        mOwner->OnGroupNamed(&name);
    }
    static_cast<ifaces::cIGZWin *>(mWindow.mObject)->Hide();
    return true;
}

bool cTSWinProcGroupNameDialog::Cancel()
{
    if (mWindow.mObject == nullptr) return false;
    if (mOwner != nullptr) mOwner->OnNamingCancelled();
    static_cast<ifaces::cIGZWin *>(mWindow.mObject)->Hide();
    return true;
}

using Adapters = cTSWinProcGroupNameDialogAdapters;
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButton(window, message);
}
void __fastcall Adapters::Detach(Self *self) { self->Self::Detach(); }
void __fastcall Adapters::Attach(Self *self, void *, cTSWinProcManageGroups *owner) { self->Self::Attach(owner); }
bool __fastcall Adapters::Show(Self *self, void *, const cIGZString *name) { return self->Self::Show(name); }
bool __fastcall Adapters::Accept(Self *self) { return self->Self::Accept(); }
bool __fastcall Adapters::Cancel(Self *self) { return self->Self::Cancel(); }
