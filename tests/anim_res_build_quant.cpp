// Differential tests for cAnimResourceConst's key quantisers and range classes (lane 261120f, row AN-5g;
// src/sg/cAnimResourceConstBuildKeys.cpp).
//   - each body is called directly (they are plain thiscall / cdecl functions the build calls, no vtable);
//   - the argument is passed as its bit pattern (NaN payloads kept);
//   - values: draws around the range's ends, around the rounding boundaries (k + 0.5) / scale, inside the range,
//     and edge values (NaN, infinities, denormals, signed zeros, extremes);
//   - every x87 precision and rounding mode of blfx::kModes, the SSE unit sometimes in a different rounding mode;
//   - compared: the stored field and the bits around it (the dword quantisers keep bits 0-14; the word ones must not
//     touch the next word), the range classes' result, and MXCSR's exception flags after the call.
#include "anim_blend_fixture.h"
#include "difftest.h"
#include "sg/cAnimResourceConstBuild.h"

#include <xmmintrin.h>

#include <cmath>
#include <random>

namespace anbq {
namespace {

using nGZSceneDBAnim::KeyDword17;
using nGZSceneDBAnim::KeyWord16;

using SetFn = void(__fastcall *)(void *, void *, uint32_t);
using ClassFn = int(__cdecl *)(uint32_t);

struct Range {
    float top, bottom, scale;
};

constexpr unsigned kRc[] = {_RC_NEAR, _RC_UP, _RC_DOWN, _RC_CHOP};

uint32_t Step(float f, int ulps)
{
    // ulps steps along the float line (through zero: the sign is handled by stepping the magnitude)
    for (; ulps > 0; --ulps) f = std::nextafter(f, INFINITY);
    for (; ulps < 0; ++ulps) f = std::nextafter(f, -INFINITY);
    return blfx::Bits(f);
}

uint32_t Draw(std::mt19937 &rng, const Range &r)
{
    const int ulps = int(rng() % 9) - 4;
    switch (rng() % 7) {
    case 0: return Step(r.top, ulps);
    case 1: return Step(r.bottom, ulps);
    case 2: {
        // a rounding boundary inside the range: (k + 0.5) / scale, either sign
        // (half the time k in -2..1, where the add of 0.5 to a value below 0.5 rounds in single precision)
        const int32_t lo = int32_t(r.bottom * r.scale), hi = int32_t(r.top * r.scale);
        const int32_t k = rng() % 2 ? int32_t(rng() % 4) - 2 : lo + int32_t(rng() % uint32_t(hi - lo));
        return Step((float(k) + 0.5f) / r.scale, ulps);
    }
    case 3: return blfx::Bits(r.bottom - 1.0f + float(rng() % 100001) / 100000.0f * (r.top - r.bottom + 2.0f));
    case 4: return blfx::EdgeBits(rng);
    case 5: return Step(rng() % 2 ? 0.0f : -0.0f, ulps);
    default: return blfx::DrawBits(rng, 3);
    }
}

struct Call {
    uint32_t field = 0, next = 0, flags = 0;
    int result = 0;
};

// Runs fn under the given modes with clean MXCSR flags; the whole MXCSR is restored after.
template <class F> uint32_t WithModes(const blfx::FpMode &mode, unsigned sseRc, F &&f)
{
    difftest::X87Precision pc(mode.pc);
    blfx::Rounding rounding(mode.rc, sseRc);
    const unsigned csr = _mm_getcsr();
    _mm_setcsr(csr & ~0x3fu);
    f();
    const uint32_t flags = _mm_getcsr() & 0x3fu;
    _mm_setcsr(csr);
    return flags;
}

// ---- the quantisers ----
// paths: above the top, below the bottom, rounded up from >= 0, rounded down from < 0, NaN
const char *const kSetPaths[] = {"top", "bottom", "positive", "negative", "nan"};

template <bool kDword>
void TestSet(difftest::Context &ctx, uint32_t rva, void *ours, const Range &range, const char *name)
{
    const SetFn fns[2] = {ctx.Original<SetFn>(rva), reinterpret_cast<SetFn>(ours)};
    anfx::Paths<std::size(kSetPaths)> paths{kSetPaths};
    std::mt19937 rng(0x5e7 ^ rva);
    for (unsigned i = 0; i < 6000; ++i) {
        const blfx::FpMode &mode = blfx::kModes[i % std::size(blfx::kModes)];
        const unsigned sseRc = rng() % 3 ? mode.rc : kRc[rng() % 4];
        const uint32_t x = Draw(rng, range);
        const uint32_t before[2] = {rng(), rng()};
        Call out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            alignas(8) uint32_t cell[2] = {before[0], before[1]};
            out[side].flags = WithModes(mode, sseRc, [&] { fns[side](cell, nullptr, x); });
            out[side].field = cell[0];
            out[side].next = cell[1];
        }
        ++ctx.cases;
        const float f = blfx::Float(x);
        if (blfx::IsNaN(x)) paths.Hit(4);
        else if (f > range.top) paths.Hit(0);
        else if (range.bottom > f) paths.Hit(1);
        else paths.Hit(f >= 0.0f ? 2 : 3);
        if (out[0].field != out[1].field || out[0].next != out[1].next || out[0].flags != out[1].flags)
            ctx.Fail("%s(%08x) mode %u/%u, sse rc %x, before %08x: original %08x %08x flags %02x, ours %08x %08x flags "
                     "%02x",
                     name, x, unsigned(mode.pc), mode.rc, sseRc, before[0], out[0].field, out[0].next, out[0].flags,
                     out[1].field, out[1].next, out[1].flags);
        if (!kDword && (out[1].field & 0xffff0000u) != (before[0] & 0xffff0000u))
            ctx.Fail("%s(%08x): the word's neighbour changed", name, x);
    }
    paths.Check(ctx, name);
}

// ---- the range classes ----
const char *const kClassPaths[] = {"below", "negative", "zero", "positive", "above", "nan"};

void TestClass(difftest::Context &ctx, uint32_t rva, void *ours, const Range &range, const char *name)
{
    const ClassFn fns[2] = {ctx.Original<ClassFn>(rva), reinterpret_cast<ClassFn>(ours)};
    anfx::Paths<std::size(kClassPaths)> paths{kClassPaths};
    std::mt19937 rng(0xc1a55 ^ rva);
    for (unsigned i = 0; i < 6000; ++i) {
        const blfx::FpMode &mode = blfx::kModes[i % std::size(blfx::kModes)];
        const unsigned sseRc = rng() % 3 ? mode.rc : kRc[rng() % 4];
        const uint32_t x = Draw(rng, range);
        Call out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].flags = WithModes(mode, sseRc, [&] { out[side].result = fns[side](x); });
        }
        ++ctx.cases;
        if (blfx::IsNaN(x)) paths.Hit(5);
        else paths.Hit(size_t(out[0].result));
        if (out[0].result != out[1].result || out[0].flags != out[1].flags)
            ctx.Fail("%s(%08x) mode %u/%u, sse rc %x: original %d flags %02x, ours %d flags %02x", name, x,
                     unsigned(mode.pc), mode.rc, sseRc, out[0].result, out[0].flags, out[1].result, out[1].flags);
    }
    paths.Check(ctx, name);
}

constexpr Range kS3_12{7.0f, -6.0f, 4096.0f}, kS3_13{7.0f, -6.0f, 8192.0f}, kS5_10{31.0f, -30.0f, 1024.0f},
    kS5_11{31.0f, -30.0f, 2048.0f}, kS8_7{255.0f, -254.0f, 128.0f}, kS9_7{511.0f, -510.0f, 128.0f};

} // namespace
} // namespace anbq

using namespace anbq;

DIFF_TEST(anim_res_build_quant_w3_12, 0xa17120)
{
    TestSet<false>(ctx, 0xa17120, anfx::Addr(&KeyWord16::SetS3_12), kS3_12, "KeyWord16::SetS3_12");
}
DIFF_TEST(anim_res_build_quant_w3_13, 0xa17190)
{
    TestSet<false>(ctx, 0xa17190, anfx::Addr(&KeyWord16::SetS3_13), kS3_13, "KeyWord16::SetS3_13");
}
DIFF_TEST(anim_res_build_quant_w5_10, 0xa17200)
{
    TestSet<false>(ctx, 0xa17200, anfx::Addr(&KeyWord16::SetS5_10), kS5_10, "KeyWord16::SetS5_10");
}
DIFF_TEST(anim_res_build_quant_w5_11, 0xa17270)
{
    TestSet<false>(ctx, 0xa17270, anfx::Addr(&KeyWord16::SetS5_11), kS5_11, "KeyWord16::SetS5_11");
}
DIFF_TEST(anim_res_build_quant_w8_7, 0xa172e0)
{
    TestSet<false>(ctx, 0xa172e0, anfx::Addr(&KeyWord16::SetS8_7), kS8_7, "KeyWord16::SetS8_7");
}
DIFF_TEST(anim_res_build_quant_w9_7, 0xa17350)
{
    TestSet<false>(ctx, 0xa17350, anfx::Addr(&KeyWord16::SetS9_7), kS9_7, "KeyWord16::SetS9_7");
}
DIFF_TEST(anim_res_build_quant_d3_13, 0xa173c0)
{
    TestSet<true>(ctx, 0xa173c0, anfx::Addr(&KeyDword17::SetS3_13), kS3_13, "KeyDword17::SetS3_13");
}
DIFF_TEST(anim_res_build_quant_d5_11, 0xa17460)
{
    TestSet<true>(ctx, 0xa17460, anfx::Addr(&KeyDword17::SetS5_11), kS5_11, "KeyDword17::SetS5_11");
}
DIFF_TEST(anim_res_build_quant_d9_7, 0xa17500)
{
    TestSet<true>(ctx, 0xa17500, anfx::Addr(&KeyDword17::SetS9_7), kS9_7, "KeyDword17::SetS9_7");
}
DIFF_TEST(anim_res_build_class8_7, 0xa1ad40)
{
    TestClass(ctx, 0xa1ad40, reinterpret_cast<void *>(&nGZSceneDBAnim::RangeClassS8_7), kS8_7, "RangeClassS8_7");
}
DIFF_TEST(anim_res_build_class9_7, 0xa1ada0)
{
    TestClass(ctx, 0xa1ada0, reinterpret_cast<void *>(&nGZSceneDBAnim::RangeClassS9_7), kS9_7, "RangeClassS9_7");
}
