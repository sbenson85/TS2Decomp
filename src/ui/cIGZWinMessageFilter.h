#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"

struct WindowMessage;

namespace ifaces {
class cIGZWin;
} // namespace ifaces

// cIGZWinMessageFilter (iid 0xc6ae7085, 4 slots): window message hook installed via cIGZWin::AddMessageHook.
// Returns true to consume the message before the window handles it, false to let dispatch continue.
class cIGZWinMessageFilter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xc6ae7085u;

    virtual bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) = 0; // slot 3
};
