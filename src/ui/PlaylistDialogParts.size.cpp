// What the two custom playlist dialogs do alike (src/ui/PlaylistDialogParts.h).
#include "ui/PlaylistDialogParts.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinListBox.h"

namespace playlist_ui {

// The two dialogs' LoadWindow: 0x77b8f6 and 0x7189c0.
bool LoadDialogWindow(uint32_t scriptInstance, cIGZWinProc *procedure, cIGZScriptableControlSet **controls)
{
    if (!controls) return false;
    if (!LoadUIScript(scriptInstance, nullptr, nullptr, controls, true) || !*controls) return false;
    auto *const window = As<ifaces::cIGZWin>((*controls)->GetWindowAt(0));
    if (!window) return false;
    if (auto *const parent = As<ifaces::cIGZWin>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinGen> host;
    return window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid()) && host->SetWinProc(procedure);
}

void AddNameColumns(cITSWinListBox *list)
{
    constexpr uint32_t kMarginWidth = 3;
    constexpr uint32_t kSideWidth = 15;
    list->AddColumn(kMarginWidth);
    list->AddColumn(list->AsIGZWin()->GetWidth() - kMarginWidth - 2 * kSideWidth);
    list->AddColumn(kSideWidth);
    list->AddColumn(kSideWidth);
}

void AddNameRow(cITSWinListBox *list, const cIGZString *name, uint32_t rowKey)
{
    const cRZString none;
    list->AddTextRow(&none, nullptr, 0, rowKey);
    list->AddTextCell(list->GetRowCount() - 1, name, nullptr, 0);
}

bool IsCloseMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    return As<cIGZUnknown>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid()) &&
           standard->GetType() == kMessageClose;
}

} // namespace playlist_ui
