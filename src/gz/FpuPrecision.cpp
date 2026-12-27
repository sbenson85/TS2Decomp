#include "gz/FpuPrecision.h"

#include <cfloat>

FpuPrecision __cdecl GetFpuPrecision()
{
    unsigned int control = 0;
    __control87_2(0, 0, &control, nullptr);
    switch (control & _MCW_PC) {
    case _PC_24: return FpuPrecision::Single;
    case _PC_53: return FpuPrecision::Double;
    default: return FpuPrecision::Extended;
    }
}

void __cdecl SetFpuPrecision(FpuPrecision precision)
{
    unsigned int bits = _PC_24;
    if (precision == FpuPrecision::Double) bits = _PC_53;
    if (precision == FpuPrecision::Extended) bits = _PC_64;
    unsigned int control = 0;
    __control87_2(bits, _MCW_PC, &control, nullptr);
}
