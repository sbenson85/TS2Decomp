// cTSWinProcBaseDialog (src/ui/cTSWinProcBaseDialog.h).
#include "ui/cTSWinProcBaseDialog.h"

#include "gz/cIGZUnknown.h"
#include "rz/MiscHelpersA.h"
#include "rz/TopCallersA.h"

#pragma comment(linker, "/alternatename:_cTSWinProcBaseDialog_Destructor=??1cTSWinProcBaseDialog@@UAE@XZ")

cTSWinProcBaseDialog::~cTSWinProcBaseDialog()
{
    if (mWindow.mObject != nullptr) static_cast<cIGZUnknown *>(mWindow.mObject)->Release();
}

bool cTSWinProcBaseDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow.Assign(window);
    return mWindow.mObject != nullptr;
}

bool cTSWinProcBaseDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow.Assign(nullptr);
    return true;
}

bool cTSWinProcBaseDialog::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != kCommandPickWindow) return false;
    return OnCommandId(static_cast<uint32_t>(message->param2));
}

bool cTSWinProcBaseDialog::OnCommandId(uint32_t id)
{
    if (id == kCommandShown) return OnCommandA();
    if (id == kCommandHidden) return OnCommandB();
    return false;
}

bool cTSWinProcBaseDialog::OnCommandA()
{
    ServiceCallWithHeld(mWindow.mObject, 1);
    return true;
}

bool cTSWinProcBaseDialog::OnCommandB()
{
    ServiceCallWithHeld(mWindow.mObject, 0);
    return true;
}

bool cTSWinProcBaseDialog::LoadWindows() { return false; }
void cTSWinProcBaseDialog::FillDialog() {}

bool cTSWinProcBaseDialog::SetChildEnabled(uint32_t id, bool enabled)
{
    auto *const window = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    return window != nullptr && SetWindowEnabled(window, id, enabled);
}

using Adapters = cTSWinProcBaseDialogAdapters;
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnCommandId(Self *self, void *, uint32_t id) { return self->Self::OnCommandId(id); }
bool __fastcall Adapters::OnCommandA(Self *self) { return self->Self::OnCommandA(); }
bool __fastcall Adapters::OnCommandB(Self *self) { return self->Self::OnCommandB(); }
