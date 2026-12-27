// The live mode panels' shared functions (src/ui/LivePanelHelpers.h).
#include "ui/LivePanelHelpers.h"

#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"

#include <new>

bool __cdecl SetChildUserData(cIGZWin *window, uint32_t id, uint32_t value)
{
    ifaces::cIGZWin *const child = window->GetChildWindowFromIDRecursive(id);
    if (!child) return false;
    child->SetUserData(value);
    return true;
}

void SetStopwatchMode(cRZStopwatch *watch, int32_t mode) { watch->Construct(mode); }

nRZSTD::cNotificationHelp1 *ConstructNotificationHelp(void *memory) { return new (memory) nRZSTD::cNotificationHelp1; }

void __fastcall LivePanelHelperAdapters::SetStopwatchMode(cRZStopwatch *watch, void *, int32_t mode)
{
    ::SetStopwatchMode(watch, mode);
}
nRZSTD::cNotificationHelp1 *__fastcall LivePanelHelperAdapters::ConstructNotificationHelp(void *memory)
{
    return ::ConstructNotificationHelp(memory);
}
