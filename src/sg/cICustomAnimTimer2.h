#pragma once
#include "sg/cIAnimTimer.h"

#include <cstdint>

namespace nTSSG {

// cICustomAnimTimer2 (iid 0xea67505d): cIAnimTimer with limits (the RTTI's bases: virtual cIAnimTimer, cIGZUnknown; its
// vbptr after its vtable). Implemented by cCustomAnimTimer2 (sg/cCustomAnimTimer2.h). The slots were found by lane
// 261123c from the bodies cCustomAnimTimer2's table holds (each a vtordisp thunk the image folds with other classes):
// each stores or loads one member word (the clamp, one byte).
class cICustomAnimTimer2 : public virtual nGZSceneDBAnim::cIAnimTimer {
public:
    static constexpr uint32_t kIid = 0xea67505d;

    virtual void SetMaxStep(int32_t step) = 0;        // 0: the most milliseconds one Update counts (the rest carried)
    virtual void SetMaxDelta(int32_t delta) = 0;      // 1: the most time since the last Update that counts
    virtual void SetClamp(uint8_t clamp) = 0;         // 2: nonzero, the limits apply
    virtual void SetOverrideTime(uint32_t time) = 0;  // 3: nonzero, the time GetTime gives and the ticks Update sets
    virtual int32_t GetTotal() = 0;                   // 4: the unscaled steps added up
    virtual int32_t GetCarry() = 0;                   // 5: the time carried into the next Update
    virtual int32_t GetMaxStep() = 0;                 // 6
    virtual int32_t GetMaxDelta() = 0;                // 7
};

} // namespace nTSSG
