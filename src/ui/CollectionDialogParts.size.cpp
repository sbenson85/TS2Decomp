// What the dialogs about the player's collections share (src/ui/CollectionDialogParts.h). The game has both functions
// inline in cTSWinProcCollectionDialog and cTSWinProcSelectCollectionDialog.
#include "ui/CollectionDialogParts.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"

namespace collection_dialogs {

namespace {

constexpr uint32_t kPartInCAS = 0xa4;
constexpr uint32_t kPartElsewhere = 0xa5;

} // namespace

bool LoadDialogWindow(uint32_t script, cIGZWinProc *dialog, cIGZScriptableControlSet **controls)
{
    if (!controls || !LoadUIScript(script, nullptr, nullptr, controls, true) || !*controls) return false;
    auto *const window = As<ifaces::cIGZWin>((*controls)->GetWindowAt(0));
    if (!window) return false;
    if (auto *const parent = As<ifaces::cIGZWin>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinGen> host;
    return window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid()) && host->SetWinProc(dialog);
}

void ShowPartForPanelMode(ifaces::cIGZWin *window)
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (!toolbar) return;
    const bool inCAS = toolbar->PanelMode() == cITSMainToolbar::kCASMode;
    SetChildFlagNotify(window, kPartInCAS, inCAS, false);
    SetChildFlagNotify(window, kPartElsewhere, !inCAS, false);
}

} // namespace collection_dialogs
