// cTSWinProcBaseUIDialog (src/ui/cTSWinProcBaseUIDialog.h).
#include "ui/cTSWinProcBaseUIDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBaseUIDialog_vftable=??_7cTSWinProcBaseUIDialog@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcBaseUIDialog_Constructor=??0cTSWinProcBaseUIDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBaseUIDialog_Destructor=??1cTSWinProcBaseUIDialog@@UAE@XZ")

cTSWinProcBaseUIDialog::cTSWinProcBaseUIDialog() {}

cTSWinProcBaseUIDialog::~cTSWinProcBaseUIDialog() noexcept {}

bool cTSWinProcBaseUIDialog::LoadWindow()
{
    if (!LoadUIScript(GetScriptInstance(), nullptr, nullptr, mControls.AsOut(), true)) return false;
    auto *const window = As<ifaces::cIGZWin>(mControls->GetWindowAt(0));
    if (!window) return false;
    if (auto *const parent = As<ifaces::cIGZWin>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinProcHost> host;
    return window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid()) && host->SetWinProc(this);
}

uint32_t cTSWinProcBaseUIDialog::RunModal(uint32_t placement)
{
    uint32_t result = 0;
    auto *const window = As<ifaces::cIGZWin>(mWindow.mObject);
    if (window && !mIsRunning) {
        if (auto *const manager = As<ifaces::cIGZWinMgr>(GetCachedServiceObjectD())) {
            mIsRunning = true;
            if (placement != 0) window->PlaceRelativeTo(manager->GetMainWindow(), placement, 0, 0);
            LoadWindows();
            FillDialog();
            result = manager->DoModal(mWindow.mObject);
        }
    }
    mIsRunning = false;
    return result;
}

using Adapters = cTSWinProcBaseUIDialogAdapters;
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::LoadWindow(Self *self) { return self->LoadWindow(); }
uint32_t __fastcall Adapters::RunModal(Self *self, void *, uint32_t placement) { return self->RunModal(placement); }
