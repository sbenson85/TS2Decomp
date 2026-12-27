#pragma once
#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"

#include <cstdint>

class cIGZScriptableControlSet;
class cIGZString;
class cIGZWinProc;
class cITSAudioSoundManager;
class cITSWinListBox;

// What the dialog of the custom playlists and the one that edits a playlist do alike.
namespace playlist_ui {

constexpr int32_t kNoRow = -1;
constexpr uint32_t kProperties = 0xcccc;          // the script's property child
constexpr uint32_t kMessageClose = 0x8ca297e2;    // a cIGZMessage2Standard: the dialogs close
constexpr uint32_t kCommandButtonClick = 0x287259f6; // param2 the control
constexpr uint32_t kCommandRowSelected = 0x1949781a; // param2 the list box
constexpr uint32_t kCancelButton = 0xa6003;
constexpr uint32_t kDeleteButton = 0xec80057a;

// Lets the player use a control, or not.
template <class Control>
void SetEnabled(Control *control, bool enabled)
{
    constexpr uint32_t kFlagEnabled = 2;
    As<ifaces::cIGZWin>(control->GetWindow())->SetFlag(kFlagEnabled, enabled ? 1 : 0);
}

// Builds the windows of a UI script, takes the first from its parent and makes `procedure` its window procedure. The
// control set goes to *controls: it owns the windows, so the dialog lasts as long as the caller keeps it.
bool LoadDialogWindow(uint32_t scriptInstance, cIGZWinProc *procedure, cIGZScriptableControlSet **controls);

// The columns of a list of names: one narrow and empty, the names, and two more for the scroll bar's side.
void AddNameColumns(cITSWinListBox *list);

// A row with `name` in the second column.
void AddNameRow(cITSWinListBox *list, const cIGZString *name, uint32_t rowKey);

// Whether a message to a dialog is kMessageClose.
bool IsCloseMessage(void *message);

} // namespace playlist_ui
