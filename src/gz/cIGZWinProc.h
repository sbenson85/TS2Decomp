#pragma once
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h" // WindowMessage

#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// cIGZWinProc (iid 0x22e85d8e): a window procedure, the object a window hands its messages to. Slot 3 takes each
// message and says whether it was handled; slot 4 takes five words, the first the window (ifaces::cIGZWin *); the other four are not
// known (cGZDummyWinProc, gz/cGZLegacyHandlers.h, answers it for two message ids). The bases: cRZWinProc4 (rz/cRZWinProc4.h).
class cIGZWinProc : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x22e85d8e;
    virtual bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) = 0;   // slot 3
    virtual bool HandlesMessage(ifaces::cIGZWin *, uint32_t id, uint32_t, uint32_t, uint32_t) = 0; // slot 4
};
