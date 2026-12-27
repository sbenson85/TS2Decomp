#pragma once
#include "ui/cGZWinBtn.h"

#include <cstdint>

// cTSWinTextLabel: a button that shows only its caption (vtables 0xde40a4 for the cIGZWinBtn face at +0 and 0xde417c
// for the cGZWin face at +4; 0x1ec bytes).
class cTSWinTextLabel : public cGZWinBtn {
public:
    static constexpr uint32_t kVTable = 0xde40a4;
    static constexpr uint32_t kWinVTable = 0xde417c;

    cTSWinTextLabel(); // 0x62a640; the destructor is cGZWinBtn's (deleting: cGZWin slot 170, 0x62a667)

    static cIGZUnknown *__cdecl Create(); // 0x62a689: the COM director's factory: new, uncounted

    // cGZWin slot 77, 0x62a6c4: hit only on the caption: inside the window (the base test, 0x931a81) and inside the
    // caption's extent at its place in the window, in screen coordinates.
    bool ContainsScreenPoint(int32_t x, int32_t y) override;
};
static_assert(sizeof(cTSWinTextLabel) == 0x1ec, "cTSWinTextLabel size");
