#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cIGZWinProcFilterW32 (iid 0xcad6cbf0): sees a window's messages before its procedure (the Win32 window service,
// interface 0xe46397db, slot 6 adds or removes one). The canvas keeps the same objects as its message hooks.
class cIGZWinProcFilterW32 : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcad6cbf0;
    // slot 3 (ret 0x14): *handled true means the message stops here, with the result returned. The window service
    // clears *handled first; the canvas's window procedure does not.
    virtual intptr_t FilterMessage(void *window, uint32_t message, uintptr_t wParam, intptr_t lParam, bool *handled) = 0;
};
