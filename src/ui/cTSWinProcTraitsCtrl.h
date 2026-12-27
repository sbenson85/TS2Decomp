#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcRadioGroup.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcTraitsCtrl (0x20 bytes; the game's vtable 0xdf86f4, 25 slots; RVAs 1.18.0.187): the window with a pet's five
// traits. Each is a choice of three: one end, neither, the other end.
class cTSWinProcTraitsCtrl : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xdf86f4;
    static const void *OwnVTable();

    // Posted to the window's parent; param1: GetBits.
    static constexpr uint32_t kTraitsChanged = 0x519fd77a;
    static constexpr uint32_t kTraits = 5;
    // The buttons in a trait's window.
    enum Button : uint32_t { kFirstEnd = 10, kNeither = 11, kSecondEnd = 12 };

    cTSWinProcTraitsCtrl();                    // 0x75e140
    ~cTSWinProcTraitsCtrl() noexcept override; // 0x75e1d6 (deleting: slot 5, 0x75e255)

    // 0x75e2d2: this as the procedure of `window`, whose children from `firstId` on are the traits' windows; all start at
    // neither end. How many of them there are, -1 when the window does not take the procedure.
    int32_t Attach(cIGZUnknown *window, uint32_t firstId);
    // Two bits for each trait: its first end's and its second end's.
    uint32_t GetBits() const;    // 0x75e296
    void SetBits(uint32_t bits); // 0x75e41d

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x75e274
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x75e467: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x75e483: detached

    cRZAutoRefCount<cTSWinProcRadioGroup> mTraits[kTraits]; // +0x08
    cRZAutoRefCount<cIGZWin> mWindow;                       // +0x1c

private:
    void TellParent(); // 0x75e3e0
};
static_assert(sizeof(cTSWinProcTraitsCtrl) == cTSWinProcTraitsCtrl::kSize, "size");
static_assert(offsetof(cTSWinProcTraitsCtrl, mTraits) == 0x08, "layout");
static_assert(offsetof(cTSWinProcTraitsCtrl, mWindow) == 0x1c, "layout");
