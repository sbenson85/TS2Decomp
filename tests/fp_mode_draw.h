// The floating-point modes drawn for one scope, the x87's and SSE's apart (lane 261121c; docs/lane/test.md, "x87
// rounding modes" and "x87 against SSE scan"): the x87 precision (24, 53 or 64 bits), the x87 rounding control and
// MXCSR's rounding, each drawn on its own, so a step computed on the other unit than the original's shows (the same
// rounding on both units hides most of them). Both restored on leaving. Note() records both control words after the
// call: a function that changes a mode and leaves it changed differs there.
#pragma once

#include "difftest.h"
#include "drawfx_core.h"

#include <float.h>
#include <random>
#include <xmmintrin.h>

namespace fpmode {

struct Draw {
    unsigned savedX87 = 0, savedSse = 0;
    explicit Draw(std::mt19937 &rng)
    {
        static constexpr unsigned kRc[] = {_RC_NEAR, _RC_DOWN, _RC_UP, _RC_CHOP};
        static constexpr difftest::X87Pc kPc[] = {difftest::X87Pc::Bits24, difftest::X87Pc::Bits53,
                                                  difftest::X87Pc::Bits64};
        const unsigned pc = static_cast<unsigned>(kPc[rng() % 3]), x87Rc = kRc[rng() % 4], sseRc = kRc[rng() % 4];
        unsigned a = 0, b = 0;
        __control87_2(0, 0, &savedX87, &savedSse);
        __control87_2(pc | x87Rc, _MCW_PC | _MCW_RC, &a, nullptr);
        __control87_2(sseRc, _MCW_RC, nullptr, &b);
    }
    ~Draw()
    {
        unsigned a = 0, b = 0;
        __control87_2(savedX87, _MCW_PC | _MCW_RC, &a, nullptr);
        __control87_2(savedSse, _MCW_RC, nullptr, &b);
    }
    Draw(const Draw &) = delete;
    Draw &operator=(const Draw &) = delete;
    static void Note()
    {
        unsigned x87 = 0;
        __control87_2(0, 0, &x87, nullptr);
        drawfx::Note("x87 control and MXCSR after", {uint32_t(x87), uint32_t(_mm_getcsr() & ~0x3fu)});
    }
};

// MXCSR's denormal flushes drawn for one scope (none, DAZ, FTZ or both; MXCSR restored whole on leaving). The x87 has
// neither: a step the original does on the x87 that ours does on SSE without clearing them differs on denormal operands
// (DAZ reads them as zeros) or a denormal result (FTZ stores a zero). Nest it inside a Draw (Draw saves only the
// rounding).
struct Flush {
    unsigned saved = _mm_getcsr();
    explicit Flush(std::mt19937 &rng)
    {
        static constexpr unsigned kFlush[] = {0u, 0x0040u, 0x8000u, 0x8040u}; // none, DAZ, FTZ, both
        _mm_setcsr((saved & ~0x8040u) | kFlush[rng() % 4]);
    }
    ~Flush() { _mm_setcsr(saved); }
    Flush(const Flush &) = delete;
    Flush &operator=(const Flush &) = delete;
};

} // namespace fpmode
