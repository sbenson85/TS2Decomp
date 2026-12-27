#pragma once
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // ServiceQueryHolder
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"

#include <cstdint>

// What the object dialogs that are a window procedure of their own (not a cTSWinProcBaseObjectDialog) do alike. The game
// has each of these compiled into every class, so none has an RVA of its own.
namespace standalone_dialog {

constexpr uint32_t kCommandButtonClick = 0x287259f6; // WindowMessage::kCommand, param1; param2 is the button
constexpr int32_t kKeyEscape = 0x1b;

// Flags of a window, for SetFlag.
constexpr uint32_t kFlagVisible = 1;
constexpr uint32_t kFlagEnabled = 2;

// Ends the modal run of `window` with `answer`; false without the window.
bool EndModal(ifaces::cIGZWin *window, uint32_t answer);

// Puts `window` in the middle of the main window and calls `run` with the window manager while the game is paused. False
// without a window manager.
template <class Run> bool RunPaused(ifaces::cIGZWin *window, Run run)
{
    ServiceQueryHolder windows{};
    windows.QueryWithIdsA();
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(windows.mObject);
    if (!manager) return false;
    vacation_ui::CenterInMainWindow(manager, window);
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    run(manager);
    if (toolbar) toolbar->PopPause();
    windows.ReleaseObject();
    return true;
}

} // namespace standalone_dialog
