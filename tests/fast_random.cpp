// Checks tests/fast_random.h against the slow code it stands in for: fixtures rely on drawing the very same numbers.
#include "difftest.h"
#include "fast_random.h"

#include <algorithm>
#include <random>
#include <vector>

DIFF_TEST(HarnessFastRandom_SameNumbers, 0x0)
{
    for (const uint32_t seed : {0u, 1u, 5489u, 0x9e3779b1u + 11, 0xffffffffu}) {
        std::mt19937 standard(seed);
        fastrandom::FastMt19937 fast(seed);
        std::mt19937 pick(seed + 1);
        for (int round = 0; round < 200; ++round) {
            // Single draws and fills in turn, over several refills of the 624 words and from every offset in them.
            for (uint32_t n = pick() % 40; n; --n) {
                ++ctx.cases;
                const uint32_t want = standard(), got = fast();
                if (want != got) return ctx.Fail("seed 0x%x round %d: draw 0x%x, std::mt19937 0x%x", seed, round, got, want);
            }
            std::vector<uint8_t> want(pick() % 2000), got(want.size() + 1, 0xee);
            for (uint8_t &b : want) b = static_cast<uint8_t>(standard());
            fast.FillBytes(got.data(), want.size());
            ++ctx.cases;
            if (got.back() != 0xee || !std::equal(want.begin(), want.end(), got.begin()))
                return ctx.Fail("seed 0x%x round %d: a fill of %zu bytes differs", seed, round, want.size());
        }
    }
    for (const uint32_t seed : {1u, 0x80000000u, 0x12345678u, 0xffffffffu}) {
        uint32_t state = seed;
        for (size_t steps = 0; steps <= 0x100000; ++steps, state = fastrandom::XorshiftStep(state)) {
            if (steps > 70 && steps % 997 != 0 && steps != 0xA000 && steps != 0xFFFFF && steps != 0x100000) continue;
            ++ctx.cases;
            const uint32_t got = fastrandom::XorshiftSkip(seed, steps);
            if (got != state) return ctx.Fail("state 0x%x: %zu steps give 0x%x, one by one 0x%x", seed, steps, got, state);
        }
    }
    for (const size_t size : {0u, 1u, 31u, 32u, 33u, 1000u}) {
        std::vector<uint8_t> bytes(size + 1, 0xee);
        fastrandom::FillNoise(bytes.data(), size, 7);
        ++ctx.cases;
        if (bytes.back() != 0xee) return ctx.Fail("FillNoise of %zu bytes writes past them", size);
    }
}
