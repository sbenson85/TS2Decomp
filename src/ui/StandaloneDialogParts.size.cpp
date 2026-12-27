// What the standalone object dialogs do alike (src/ui/StandaloneDialogParts.h). Built /O1 as the dialogs are.
#include "ui/StandaloneDialogParts.h"

#include "rz/MiscHelpersA.h" // ServiceCallWithHeld

bool standalone_dialog::EndModal(ifaces::cIGZWin *window, uint32_t answer)
{
    if (!window) return false;
    ServiceCallWithHeld(window, answer);
    return true;
}
