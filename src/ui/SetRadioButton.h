#pragma once
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// 0x5dc81a (__stdcall): the button with this id anywhere below `window` made a radio button and switched on or off.
// Nothing without a window or such a button.
void __stdcall SetRadioButton(ifaces::cIGZWin *window, uint32_t id, bool on);
