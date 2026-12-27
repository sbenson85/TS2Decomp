// Differential tests for the x87 precision functions (src/gz/FpuPrecision.cpp, 0x9cfec4 and 0x9cfeee): the real ones on the
// real control word, which the interpreter's tests stand in for (gz_lua5_fixture.h).
//
// Narrowings: both for control words nothing sets (the processor reserves them; the game's only writers are these functions, the
// CRT and Direct3D):
// - 0x9cfec4 (GetFpuPrecision): the reserved bits (6, 7 and 13 to 15) are not set. The original reads the whole word (0x9cfecc) and
//   uses the precision bits only;
// - 0x9cfeee (SetFpuPrecision): the same bits are not set on entry. The original's fnstcw / fldcw pair (0x9cfef6, 0x9cff2a) carries
//   them over; ours goes through the CRT, which knows the defined fields only;
// - SetFpuPrecision does not start from the reserved precision value 0x100. The original clears it first (0x9cfefc); the CRT reads it as
//   extended precision, so ours leaves it when asked for that. (GetFpuPrecision is tested on it: extended on both sides.)
//
// Functions under test:
//   0x9cfec4 GetFpuPrecision, 0x9cfeee SetFpuPrecision.
#include "difftest.h"

#include "gz/FpuPrecision.h"

#include <intrin.h>

#include <cstdint>

namespace {

uint16_t ControlWord()
{
    uint16_t control;
    __asm fnstcw control
    return control;
}
void SetControlWord(uint16_t control)
{
    __asm fnclex // no exception pending from earlier arithmetic: one unmasked here would be raised
    __asm fldcw control
}

struct KeptControlWord {
    const uint16_t word = ControlWord();
    ~KeptControlWord() { SetControlWord(word); }
};

DIFF_TEST(FpuPrecision_Get, 0x9cfec4)
{
    const auto original = ctx.Original<int32_t(__cdecl *)()>(0x9cfec4);
    const KeptControlWord kept;
    // Precision (all four values, the reserved 0x100 included), rounding, masked exceptions, the infinity bit.
    for (unsigned word = 0; word < 0x2000; ++word) {
        if (word & 0xc0) continue;
        SetControlWord(uint16_t(word));
        const int32_t a = original();
        const uint16_t after = ControlWord();
        const auto b = static_cast<int32_t>(GetFpuPrecision());
        const uint16_t ours = ControlWord();
        SetControlWord(kept.word);
        ++ctx.cases;
        if (a != b || after != ours) ctx.Fail("control word %x: original %d (then %x), ours %d (then %x)", word, a, after, b, ours);
    }
}

DIFF_TEST(FpuPrecision_Set, 0x9cfeee)
{
    const auto original = ctx.Original<void(__cdecl *)(int32_t)>(0x9cfeee);
    const KeptControlWord kept;
    const unsigned mxcsr = _mm_getcsr();
    for (unsigned word = 0; word < 0x2000; ++word) {
        if ((word & 0xc0) || (word & 0x300) == 0x100) continue;
        for (const int32_t precision : {0, 1, 2, 3, -1, 0x200}) {
            uint16_t after[2];
            unsigned sse[2];
            for (int side = 0; side < 2; ++side) {
                SetControlWord(uint16_t(word));
                if (side == 0)
                    original(precision);
                else
                    SetFpuPrecision(static_cast<FpuPrecision>(precision));
                after[side] = ControlWord();
                sse[side] = _mm_getcsr();
                SetControlWord(kept.word);
            }
            ++ctx.cases;
            if (after[0] != after[1]) ctx.Fail("control word %x, precision %d: original %x, ours %x", word, precision, after[0], after[1]);
            if ((sse[0] ^ sse[1]) != 0) ctx.Fail("precision %d: MXCSR original %x, ours %x (before %x)", precision, sse[0], sse[1], mxcsr);
        }
    }
}

} // namespace
