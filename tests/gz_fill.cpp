// Differential test for the framework's dword fill GZFillDwords (0x1b2d0a, src/gz/GZFill.*; lane 261206k).
// Each side fills a guarded buffer of 0xa5 bytes at a random dword offset with a random value and count (0 included)
// and the whole buffer is compared, so writes short of, past or around the range all show. The original leaves `value`
// in eax; its callers (the device state, the buffers, the animation outlets) ignore it and ours returns nothing.
#include "difftest.h"
#include "gz/GZFill.h"

#include <cstdint>
#include <cstring>
#include <random>

DIFF_TEST(GZFill_Dwords, 0x1b2d0a)
{
    using Fn = void(__cdecl *)(void *, uint32_t, uint32_t);
    const auto original = ctx.Original<Fn>(0x1b2d0a);
    constexpr uint32_t kWords = 96;
    static const uint32_t kValues[] = {0, 1, 0xffffffffu, 0x80000000u, 0x3f800000u, 0xa5a5a5a5u};
    std::mt19937 rng(0x1b2d);
    for (int i = 0; i < 4000; ++i) {
        ++ctx.cases;
        const uint32_t start = rng() % 32;
        const uint32_t count = i < 64 ? uint32_t(i) : rng() % (kWords - start - 4);
        const uint32_t value = i % 3 ? uint32_t(rng()) : kValues[rng() % 6];
        uint32_t a[kWords], b[kWords];
        std::memset(a, 0xa5, sizeof a);
        std::memset(b, 0xa5, sizeof b);
        original(a + start, value, count);
        GZFillDwords(b + start, value, count);
        if (std::memcmp(a, b, sizeof a) != 0)
            ctx.Fail("fill of %u words of %08x at %u differs", count, value, start);
    }
}
