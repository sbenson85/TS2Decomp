// What the dialogs of a UI script do alike (src/ui/ScriptDialogParts.h). Built /O1 as the game's.
#include "ui/ScriptDialogParts.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/StaticGetters2.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"

namespace script_dialog {

bool LoadWindow(uint32_t scriptId, cIGZWinProc *procedure)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    const bool loaded = LoadUIScript(scriptId, nullptr, nullptr, controls.AsOut(), true); // `controls` is set at the `;`
    if (!loaded || !controls) return false;
    controls->SetOwnsWindows(false);
    auto *const window = As<ifaces::cIGZWin>(controls->GetWindowAt(0));
    if (!window) return false;
    if (auto *const parent = As<ifaces::cIGZWin>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinGen> host;
    return window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid()) && host->SetWinProc(procedure);
}

void RunModally(ifaces::cIGZWinMgr *manager, ifaces::cIGZWin *window)
{
    vacation_ui::CenterInMainWindow(manager, window);
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    manager->DoModal(window);
    window->Teardown();
    if (toolbar) toolbar->PopPause();
}

} // namespace script_dialog
