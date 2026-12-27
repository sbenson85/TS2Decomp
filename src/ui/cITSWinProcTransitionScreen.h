#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cITSWinProcTransitionScreen (iid 0x2ca3dcdb, 5 slots): what the window procedures of the screens between two parts of
// the game have in common: cTSWinProcGameLoad (ui/cTSWinProcGameLoad.h), while the game starts, and cTSWinProcLotIntro,
// while a lot loads. The class id 0x2ca3dcdb makes the latter.
class cITSWinProcTransitionScreen : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2ca3dcdb;

    // Slot 3 tells the screen where the game is going (cTSWinProcLotIntro::Transition); the loading screen ignores it
    // (0x300a0, ret 4). Slot 4 stores a word (cTSWinProcGameLoad +0x14, 0x20daf0) that no screen reads; the main window
    // gives every screen 0x19 (0x61445d).
    virtual void SetTransition(uint32_t) = 0;     // slot 3
    virtual void UnidentifiedSlot4(uint32_t) = 0; // slot 4
};
