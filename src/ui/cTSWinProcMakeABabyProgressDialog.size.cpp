// cTSWinProcMakeABabyProgressDialog (src/ui/cTSWinProcMakeABabyProgressDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcMakeABabyProgressDialog.h"

#include "cas/cTSCASSystem.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinAnimatedBMP.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMakeABabyProgressDialog_vftable=??_7cTSWinProcMakeABabyProgressDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMakeABabyProgressDialog_face_vftable=??_7cTSWinProcMakeABabyProgressDialog@@6BcITSWinProcMakeABabyProgressDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMakeABabyProgressDialog_target_vftable=??_7cTSWinProcMakeABabyProgressDialog@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcMakeABabyProgressDialog_Constructor=??0cTSWinProcMakeABabyProgressDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcMakeABabyProgressDialog_Destructor=??1cTSWinProcMakeABabyProgressDialog@@UAE@XZ")

namespace {

constexpr uint32_t kTimerWindowFlag = 0x2000;        // cGZWin::kFlagTimerWindow

nTSCASCore::cITSCASSystem *CASSystem()
{
    return CachedService<nTSCASCore::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

void SetChildVisible(ifaces::cIGZWin *window, uint32_t id, bool visible)
{
    if (auto *const child = As<ifaces::cIGZWin>(window->GetChildWindowFromID(id)))
        child->SetFlag(nhood_preview::kFlagShown, visible);
}

} // namespace

cITSWinProcMakeABabyProgressDialog *__cdecl cTSWinProcMakeABabyProgressDialog::Create()
{
    return new cTSWinProcMakeABabyProgressDialog;
}

cTSWinProcMakeABabyProgressDialog::cTSWinProcMakeABabyProgressDialog() {}

cTSWinProcMakeABabyProgressDialog::~cTSWinProcMakeABabyProgressDialog() noexcept {}

bool cTSWinProcMakeABabyProgressDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cIGZMessageTarget2::kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else if (riid == cITSWinProcMakeABabyProgressDialog::kIid) {
        *ppv = static_cast<cITSWinProcMakeABabyProgressDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

bool cTSWinProcMakeABabyProgressDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    MessageServer()->AddNotification(this, kMsgFinished);
    return true;
}

bool cTSWinProcMakeABabyProgressDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    MessageServer()->RemoveNotification(this, kMsgFinished);
    mWindow = nullptr;
    return true;
}

bool cTSWinProcMakeABabyProgressDialog::OnTick(ifaces::cIGZWin *)
{
    if (mFinished || !CASSystem()->IsIdle()) return true;
    mFinished = true;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMsgFinished);
    MessageServer()->MessagePost(message.Get(), false);
    return true;
}

bool cTSWinProcMakeABabyProgressDialog::DoMessage(void *message)
{
    if (static_cast<cIGZMessage2 *>(message)->GetType() != kMsgFinished) return false;
    if (mWindow) ServiceCallWithHeld(mWindow, 0);
    return true;
}

bool cTSWinProcMakeABabyProgressDialog::LoadWindow(uint32_t scriptId, uint32_t value)
{
    mScriptId = scriptId;
    mValue = value;
    return true;
}

bool cTSWinProcMakeABabyProgressDialog::ShowModal()
{
    if (mShowing) {
        mShowing = false;
        return false;
    }
    const nhood_preview::WindowManagerRef manager;
    if (!manager) return false;
    const bool loaded = LoadUIScript(mScriptId, nullptr, nullptr, mControls.AsOut(), true); // `mControls` is set at the `;`
    if (!loaded || !mControls) return false;
    auto *const window = As<ifaces::cIGZWin>(mControls->GetWindowAt(0));
    cRZAutoRefCount<cIGZWinGen> host;
    if (!window || !window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid())) return false;
    host->SetWinProc(this);

    mShowing = true;
    mWindow->SetFlag(kTimerWindowFlag, 1);
    vacation_ui::CenterInMainWindow(manager.Get(), mWindow);
    OnTick(mWindow);
    cRZAutoRefCount<cITSWinAnimatedBMP> animation;
    if (mWindow->GetChildInterfaceRecursive(kAnimation, cITSWinAnimatedBMP::kIid, animation.AsPPVoid()))
        animation->Start();
    SetChildVisible(mWindow, kFirstPicture, mValue == 1);
    SetChildVisible(mWindow, kSecondPicture, mValue != 1);

    auto *const cursors = static_cast<cIGZCursorManager *>(manager->GetCursorManager());
    cursors->PushAutoCursor(cRZCursorManager::kWait);
    manager->DoModal(mWindow);
    cursors->PopAutoCursor();
    mShowing = false;
    mControls = nullptr;
    return true;
}
