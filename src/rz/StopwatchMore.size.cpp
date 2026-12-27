#include "rz/cRZStopwatch.h"

#include "rz/cRZStopwatchCalibration.h"

namespace {

// 64-bit integer to double, to float (the CRT's _ltod3, then cvtsd2ss).
float ToFloat(uint64_t total)
{
    return static_cast<float>(static_cast<double>(static_cast<int64_t>(total)));
}

float Scale(int32_t mode)
{
    return ts2_rva_10cb648.scale[mode - 2];
}

} // namespace

void cRZStopwatch::ElapsedAsFloat(float *out) const
{
    uint64_t total = Total();
    float result;
    if (mMode == 0 || mMode == 1) result = ToFloat(total);
    else if (mMode >= 2 && mMode <= 6) result = ToFloat(total) * Scale(mMode);
    else result = 0.0f;
    *out = result;
}

void cRZStopwatch::ElapsedAs64(uint64_t *out) const
{
    uint64_t total = Total();
    uint64_t result;
    if (mMode == 0 || mMode == 1) {
        result = total;
    } else if (mMode >= 2 && mMode <= 6) {
        float scaled = ToFloat(total) * Scale(mMode);
        // _ftol3 gives a 64-bit integer; only the low half is kept.
        result = static_cast<uint32_t>(static_cast<int64_t>(scaled));
    } else {
        result = 0;
    }
    *out = result;
}

void cRZStopwatch::Stop()
{
    if (mStart == 0) return;
    // ORIGINAL-BUG: reads the performance counter whatever the mode (see cRZStopwatch.h).
    uint64_t now = 0;
    ReadPerformanceCounter(&now);
    uint64_t span = now - mStart;
    uint64_t overhead = ts2_rva_10cb648.overhead;
    mAccumulated += span > overhead ? span - overhead : 1;
    mStart = 0;
}
