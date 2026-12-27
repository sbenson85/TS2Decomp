#pragma once
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZWinProc;
namespace ifaces {
class cIGZWin;
}

// The game's progress meter (class 0x4bdf049e, iid 0x8cb60e2d), the slots its users set it up with. A caller's view: the
// class is not ours yet.
namespace progressmeter {
struct Orientation : cIGZUnknown {
    virtual cIGZWinProc *GetWinProc() = 0;                // slot 3
    virtual void SetOrientation(uint32_t orientation) = 0; // slot 4
};
struct Range : padslots::PurePadAfter<Orientation, 1> {
    virtual void SetMin(int32_t value) = 0;                                    // slot 6
    virtual void SetMax(int32_t value) = 0;                                    // slot 7
    // Slot 8. UNKNOWN: what the last two choose: 0 and 0 when the meter is made (0x6d2e9f), 1 and 0 on a change (0x6d2d04).
    virtual void SetProgress(int32_t value, uint32_t a2, uint32_t a3) = 0;
    virtual void SetPageSize(int32_t value) = 0;                               // slot 9
    virtual void SetValue(int32_t value) = 0;                                  // slot 10
    virtual void SetLineStep(int32_t value) = 0;                               // slot 11
    virtual void SetPageStep(int32_t value) = 0;                               // slot 12
};
struct Host : padslots::PurePadAfter<Range, 1> {
    virtual void SetHostWindow(ifaces::cIGZWin *window) = 0; // slot 14
};
} // namespace progressmeter

class cIProgressMeterView : public padslots::PurePadAfter<progressmeter::Host, 9> {
public:
    static constexpr uint32_t kIid = 0x8cb60e2d;
    static constexpr uint32_t kClassId = 0x4bdf049e;

    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 24
};
