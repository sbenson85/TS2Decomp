// The progress box (src/ui/cTSWinProcModalProgressDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcModalProgressDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZMessageServer.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"

#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcModalProgressDialog_vftable=??_7cTSWinProcModalProgressDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcModalProgressDialog_face_vftable=??_7cTSWinProcModalProgressDialog@@6BcITSWinProcModalProgressDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcModalProgressDialog_target_vftable=??_7cTSWinProcModalProgressDialog@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcModalProgressDialog_Constructor=??0cTSWinProcModalProgressDialog@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcModalProgressDialog_Destructor=??1cTSWinProcModalProgressDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cITSWinProcModalProgressDialog *CreateDialog(uint32_t scriptInstance)
{
    cITSWinProcModalProgressDialog *const dialog = new cTSWinProcModalProgressDialog(scriptInstance);
    dialog->UnidentifiedProgressDialog3();
    return dialog;
}

} // namespace

cITSWinProcModalProgressDialog *__fastcall cTSWinProcModalProgressDialog::CreateForRequest(void *, void *, uint32_t flags)
{
    if ((flags & kRequest8) != 0) return CreateDialog(kScriptForRequest8);
    return CreateDialog((flags & kRequest10) != 0 ? kScriptForRequest10 : kDefaultScript);
}

cITSWinProcModalProgressDialog *__fastcall cTSWinProcModalProgressDialog::CreateForReset(void *)
{
    return CreateDialog(kResetNeighborhoodScript);
}

cTSWinProcModalProgressDialog::cTSWinProcModalProgressDialog(uint32_t scriptInstance) : mScriptInstance(scriptInstance) {}

cTSWinProcModalProgressDialog::~cTSWinProcModalProgressDialog() noexcept {}

bool cTSWinProcModalProgressDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcModalProgressDialog::kIID) {
        *ppv = static_cast<cITSWinProcModalProgressDialog *>(this);
    } else if (riid == cIGZMessageTarget2::kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

bool cTSWinProcModalProgressDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    MessageServer()->AddNotification(this, kMessageRequestDone);
    return true;
}

bool cTSWinProcModalProgressDialog::OnGenMessage6(Window *, WindowMessage *)
{
    MessageServer()->RemoveNotification(this, kMessageRequestDone);
    mWindow = nullptr;
    return true;
}

bool cTSWinProcModalProgressDialog::OnTick(Window *)
{
    mStep = std::min(mStep, kSteps);
    if (auto *const bar = static_cast<Window *>(mWindow->GetChildWindowFromID(kBar))) {
        const uint32_t fullWidth = mBarArea[2] - mBarArea[0];
        int32_t area[4];
        std::copy(std::begin(mBarArea), std::end(mBarArea), area);
        area[2] = area[0] + static_cast<int32_t>(fullWidth * mStep / kSteps);
        bar->SetAreaRect(area);
    }
    ++mStep;
    return true;
}

bool cTSWinProcModalProgressDialog::ShowModal()
{
    if (mShowing) {
        mShowing = false;
        return false;
    }
    const nhood_preview::WindowManagerRef winMgr;
    if (!winMgr) return false;
    if (!LoadUIScript(mScriptInstance, nullptr, nullptr, mControls.AsOut(), true)) return false;
    if (!mControls) return false;
    auto *const window = As<Window>(mControls->GetWindowAt(0));
    if (window == nullptr) return false;
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    host->SetWinProc(static_cast<cRZWinProc4 *>(this)); // the window comes back through OnGenMessage5

    mShowing = true;
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, true);
    vacation_ui::CenterInMainWindow(winMgr.Get(), mWindow);
    if (auto *const barArea = static_cast<Window *>(mWindow->GetChildWindowFromID(kBarArea))) {
        barArea->GetArea(mBarArea);
    }
    OnTick(mWindow);
    static_cast<cIGZCursorManager *>(winMgr->GetCursorManager())->PushAutoCursor(cRZCursorManager::kWait);
    winMgr->DoModal(mWindow);
    static_cast<cIGZCursorManager *>(winMgr->GetCursorManager())->PopAutoCursor();
    mShowing = false;
    mControls = nullptr;
    return true;
}

bool cTSWinProcModalProgressDialog::DoMessage(void *message)
{
    if (static_cast<cIGZMessage2 *>(message)->GetType() != kMessageRequestDone) return false;
    if (mWindow != nullptr) ServiceCallWithHeld(mWindow, 0);
    return true;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcModalProgressDialogAdapters;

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
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnTick(Self *self, void *, Window *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::ShowModal(cITSWinProcModalProgressDialog *face)
{
    return static_cast<Self *>(face)->Self::ShowModal();
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
