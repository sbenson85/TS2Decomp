#pragma once
#include "rz/StaticGetters2.h" // GetUIServiceManager
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSUIServiceManager.h"

#include <cstdint>

class cIGZScriptableControlSet;
class cIGZWinProc;
namespace ifaces {
class cIGZWin;
}

// What the dialogs about the player's collections share.
namespace collection_dialogs {

// The buttons of the dialogs' scripts that are not under a grid.
enum Button : uint32_t { kCancelButton = 0xa1, kAcceptButton = 0xa2 };

// The service that keeps the collections; null while the UI is not up. Not counted.
inline cITSUICollectionsSupport *CollectionsSupport()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUICollectionsSupport *>(services->GetService7()) : nullptr;
}

// Builds the windows of the UI script, takes the first out of its parent and makes `dialog` its window procedure. The
// controls are the caller's to keep. False without the controls' place, the script, the window, or when the window will
// not have the procedure.
bool LoadDialogWindow(uint32_t script, cIGZWinProc *dialog, cIGZScriptableControlSet **controls);

// Shows the child of the dialog's window that goes with the panel mode: one for Create-a-Sim, one for all others.
void ShowPartForPanelMode(ifaces::cIGZWin *window);

} // namespace collection_dialogs
