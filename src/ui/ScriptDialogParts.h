#pragma once
#include <cstdint>

class cIGZWinProc;
namespace ifaces {
class cIGZWin;
class cIGZWinMgr;
} // namespace ifaces

// What the dialogs that a UI script builds and an object's tree opens do alike. The game has both inlined in each class, so
// neither has an RVA of its own.
namespace script_dialog {

// Builds the window of the script `scriptId`, takes it from its parent and makes `procedure` its window procedure, which is
// told so with kGenMessage5. False when any of that fails.
bool LoadWindow(uint32_t scriptId, cIGZWinProc *procedure);

// Shows `window` in the middle of the main window until it is closed, with the game paused, and destroys it.
void RunModally(ifaces::cIGZWinMgr *manager, ifaces::cIGZWin *window);

} // namespace script_dialog
