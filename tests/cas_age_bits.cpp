// Differential test of AgeIndexBit (0x267350, lane 261126f; src/cas/AgeBits.h): the four table indices, the values next
// to the bound (4, 5), the top-bit values the unsigned compare sends to the default, and random words.
#include "difftest.h"
#include "cas/AgeBits.h"

#include <random>
#include <vector>

DIFF_TEST(CAS_AgeIndexBit, 0x267350)
{
    using Fn = uint32_t(__cdecl *)(uint32_t);
    Fn original = ctx.Original<Fn>(0x267350);
    Fn ours = &AgeIndexBit;
    std::mt19937 rng(0x267350);
    std::vector<uint32_t> values = {0, 1, 2, 3, 4, 5, 0x10, 0x100, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xfffffffdu, 0xffffffffu};
    for (int i = 0; i < 200; ++i) values.push_back(i % 2 ? rng() : rng() % 8);
    for (uint32_t v : values) {
        const uint32_t a = original(v);
        const uint32_t b = ours(v);
        ++ctx.cases;
        if (a != b) ctx.Fail("index %08x: original %08x, ours %08x", v, a, b);
    }
}

DIFF_TEST(CAS_AgeFlagsToCode, 0xb5b660)
{
    using Fn = uint32_t(__cdecl *)(uint32_t);
    Fn original = ctx.Original<Fn>(0xb5b660);
    Fn ours = &AgeFlagsToCode;
    std::mt19937 rng(0xb5b660);
    // Exhaust all 256 low-byte flag combinations (tests priority order & fallback) plus upper-byte junk.
    for (uint32_t low = 0; low < 256; ++low) {
        const uint32_t junk = (rng() & 0xffffff00u);
        for (uint32_t v : {low, low | junk}) {
            const uint32_t a = original(v);
            const uint32_t b = ours(v);
            ++ctx.cases;
            if (a != b) ctx.Fail("ageFlags %08x: original %08x, ours %08x", v, a, b);
        }
    }
}

DIFF_TEST(CAS_GenderFlagsToCode, 0x701be0)
{
    using Fn = uint32_t(__cdecl *)(uint32_t);
    Fn original = ctx.Original<Fn>(0x701be0);
    Fn ours = &GenderFlagsToCode;
    std::mt19937 rng(0x701be0);
    std::vector<uint32_t> values = {0, 1, 2, 3, 0xfe, 0xff, 0x100, 0x101, 0x7fffffffu, 0x80000000u, 0xffffffffu};
    for (int i = 0; i < 100; ++i) values.push_back(rng());
    for (uint32_t v : values) {
        const uint32_t a = original(v);
        const uint32_t b = ours(v);
        ++ctx.cases;
        if (a != b) ctx.Fail("genderFlags %08x: original %08x, ours %08x", v, a, b);
    }
}

DIFF_TEST(CAS_SpeciesFlagsToCode, 0xb5b700)
{
    using Fn = uint32_t(__cdecl *)(uint32_t);
    Fn original = ctx.Original<Fn>(0xb5b700);
    Fn ours = &SpeciesFlagsToCode;
    std::mt19937 rng(0xb5b700);
    for (uint32_t low = 0; low < 256; ++low) {
        const uint32_t junk = (rng() & 0xffffff00u);
        for (uint32_t v : {low, low | junk}) {
            const uint32_t a = original(v);
            const uint32_t b = ours(v);
            ++ctx.cases;
            if (a != b) ctx.Fail("speciesFlags %08x: original %08x, ours %08x", v, a, b);
        }
    }
}
