#pragma once
#include "rz/cRZString.h"
#include "ui/cTSWinProcBaseDialog.h"

#include <cstdint>

// What the pet dialogs share. The game has these three as methods of the base dialog. RVAs are 1.18.0.187.
namespace pet_dialogs {

// 0x7b2535 and 0x7b25f1 (__thiscall on the dialog): the child with the id, at any depth in the dialog's window, shown or
// hidden; a child button switched on or off. False without a window or such a child.
bool ShowChild(const cTSWinProcBaseDialog *dialog, uint32_t id, bool shown);
bool SetChildButtonOn(const cTSWinProcBaseDialog *dialog, uint32_t id, bool on);

// The message about a name with characters that can't be in a file name.
constexpr uint32_t kDialogTextGroup = 0x7f549c7f;
constexpr uint32_t kNameTextTable = 0x8c;
constexpr uint32_t kBadNameText = 0x24;

// 0x7b255d: a message box. It doesn't read `this`: the text's table, entry and group, and the title's, or 0 for none.
using ShowMessageFn = bool(__thiscall *)(const void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

struct BaseDialogAdapters {
    static bool __fastcall ShowChild(const cTSWinProcBaseDialog *dialog, void *, uint32_t id, bool shown);
    static bool __fastcall SetChildButtonOn(const cTSWinProcBaseDialog *dialog, void *, uint32_t id, bool on);
};

} // namespace pet_dialogs
