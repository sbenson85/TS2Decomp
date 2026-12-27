#pragma once
// Shared pieces of cChannelFunctionHair's difftests (tests/anim_channels_hair_spring.cpp,
// tests/anim_channels_function_hair_update.cpp): the floating-point environment of a case and the logging of a pointer
// argument with what it points at.
#include "anim_channels_fixture.h"

#include <xmmintrin.h>

#include <cstdint>
#include <random>

namespace hairfx {

using anfx::Blob;

inline uint16_t GetCw()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}
inline void SetCw(uint16_t cw) { __asm fldcw cw }

// The floating-point environment of a case: x87 precision (24, 53, 64 bits) and rounding, SSE rounding.
struct Env {
    uint16_t cw;
    unsigned sseRc;
    unsigned pc; // 0: 24 bits, 1: 53, 2: 64
};
inline Env DrawEnv(std::mt19937 &rng)
{
    Env e;
    e.pc = rng() % 3;
    const unsigned pcBits = e.pc == 0 ? 0u : e.pc == 1 ? 2u : 3u;
    e.cw = uint16_t(0x3f | pcBits << 8 | (rng() % 4) << 10);
    e.sseRc = rng() % 4;
    return e;
}
// Runs `call` in the environment, then appends the control word and the MXCSR (no sticky flags) it left.
template <class Call> void InEnv(const Env &e, Blob &o, Call &&call)
{
    const unsigned csr = _mm_getcsr();
    const uint16_t cw = GetCw();
    SetCw(e.cw);
    _mm_setcsr((csr & ~0x6000u) | e.sseRc << 13);
    call();
    const unsigned csrAfter = _mm_getcsr();
    const uint16_t cwAfter = GetCw();
    _mm_setcsr(csr);
    SetCw(cw);
    o.push_back(cwAfter);
    o.push_back(csrAfter & ~0x3fu);
}

// A pointer argument logged as its record and, for a stack local or the stack, the `bytes` it points at.
inline void LogVec(const void *p, size_t bytes = 12)
{
    const uint32_t record = svcfx::Norm(anfx::P(p));
    svcfx::Ev(record);
    if (record == 0x5ac00000u || (record & 0xff000000u) == 0x5a000000u) anfx::Words(svcfx::gEv, p, bytes);
}

} // namespace hairfx
