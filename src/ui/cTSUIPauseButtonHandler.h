#pragma once
#include <cstdint>

#include "gz/cGZWin.h"

// cTSUIPauseButtonHandler: the invisible window the pause indicator's button reports to (set as the button window's user
// data). It adds nothing to cGZWin (0xf8 bytes, vtable 0xdfb844, 173 slots) and answers one command: the one the
// "unpause" button script sends (0x287259f6) takes the game out of pause through the main toolbar. RVAs are 1.18.0.187.
class cTSUIPauseButtonHandler : public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xdfb844;
    static constexpr uint32_t kSize = 0xf8;
    static constexpr uint32_t kUnpauseCommand = 0x287259f6;

    cTSUIPauseButtonHandler() = default;      // 0x774b28 (the cGZWin constructor, then the vtable)
    ~cTSUIPauseButtonHandler() override = default; // 0x774b8e (deleting: slot 170, 0x774c8c)

    bool OnCommand(uint32_t command, uint32_t arg) override; // slot 165, 0x774ebf
};

static_assert(sizeof(cTSUIPauseButtonHandler) == cTSUIPauseButtonHandler::kSize, "the size the game frees");
