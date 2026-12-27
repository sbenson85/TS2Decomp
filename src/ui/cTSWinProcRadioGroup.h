#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZWinBtn;

// cTSWinProcRadioGroup (0x18 bytes; the game's vtable 0xdf8688, 26 slots; RVAs 1.18.0.187): makes the buttons in a
// window one choice: switching one on switches the others off, and the window's parent is told.
class cTSWinProcRadioGroup : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xdf8688;
    static const void *OwnVTable();

    // Posted to the window's parent; param1: the id of the button chosen.
    static constexpr uint32_t kChoiceChanged = 0x319fa578;

    cTSWinProcRadioGroup();                    // in 0x75e2d2
    ~cTSWinProcRadioGroup() noexcept override; // 0x75e18a (deleting: slot 5, 0x75e236)

    // 0x7ced3e: this as the procedure of `window`, with its buttons from `firstId` to `lastId` (those it has), one of them
    // on: `selectedId`, or the first when that is 0 or not there. How many buttons, -1 when the window does not take the
    // procedure.
    int32_t Attach(cIGZUnknown *window, uint32_t firstId, uint32_t lastId, uint32_t selectedId);
    bool Select(uint32_t id);           // 0x7ceec6: no message; false without such a button
    uint32_t GetSelected() const;       // 0x7cecf1: the button's id, 0 without one
    int32_t IndexOf(uint32_t id) const; // 0x7cec68: -1 without such a button

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7cef19: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7cef5e: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7cef35

    virtual void OnButton(uint32_t id); // slot 25, 0x7cee30: clicked, and has turned itself on or off

    cRZAutoRefCount<cIGZWin> mWindow;                  // +0x08
    std::vector<cRZAutoRefCount<cIGZWinBtn>> mButtons; // +0x0c in the order of their ids
};
static_assert(sizeof(cTSWinProcRadioGroup) == cTSWinProcRadioGroup::kSize, "size");
static_assert(offsetof(cTSWinProcRadioGroup, mWindow) == 0x08, "layout");
static_assert(offsetof(cTSWinProcRadioGroup, mButtons) == 0x0c, "layout");
