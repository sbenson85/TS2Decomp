// SetRadioButton (src/ui/SetRadioButton.h). Built /O1 as the game's.
#include "ui/SetRadioButton.h"

#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"

namespace {

constexpr uint32_t kRadioButton = 3; // cIGZWinBtn::GetType

} // namespace

void __stdcall SetRadioButton(ifaces::cIGZWin *window, uint32_t id, bool on)
{
    if (window == nullptr) return;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    if (button->GetType() != kRadioButton) button->SetType(kRadioButton);
    if (on) {
        button->SetOn();
    } else {
        button->SetOff();
    }
    button->GetWindow()->Invalidate();
}
