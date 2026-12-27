// What the pet dialogs share (src/ui/PetDialogShared.h). Built /O1 as the game's.
#include "ui/PetDialogShared.h"

#include "gz/cGZWin.h" // SetChildFlagNotify
#include "misc/UtilitiesD.h"

namespace pet_dialogs {

bool ShowChild(const cTSWinProcBaseDialog *dialog, uint32_t id, bool shown)
{
    auto *const window = static_cast<ifaces::cIGZWin *>(dialog->mWindow.mObject);
    return window != nullptr && SetChildFlagNotify(window, id, shown, false);
}

bool SetChildButtonOn(const cTSWinProcBaseDialog *dialog, uint32_t id, bool on)
{
    void *const window = dialog->mWindow.mObject;
    return window != nullptr && FindChildAndSetEnabled(window, id, on) != 0;
}

bool __fastcall BaseDialogAdapters::ShowChild(const cTSWinProcBaseDialog *dialog, void *, uint32_t id, bool shown)
{
    return pet_dialogs::ShowChild(dialog, id, shown);
}
bool __fastcall BaseDialogAdapters::SetChildButtonOn(const cTSWinProcBaseDialog *dialog, void *, uint32_t id, bool on)
{
    return pet_dialogs::SetChildButtonOn(dialog, id, on);
}

} // namespace pet_dialogs
