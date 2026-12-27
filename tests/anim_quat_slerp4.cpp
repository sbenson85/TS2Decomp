// Differential test for nGZCompGeom::QuatSlerp4 0x1a6890 (src/compgeom/QuatSlerp4.cpp, lane 261118c, row AN-2f).
//
// Both sides get the same drawn quaternions, time, output aliasing (none, out = a, out = b) and floating-point modes: an
// x87 control word (precision 24, 53 or 64 bits, every rounding mode) and an SSE rounding mode, all drawn per case. The
// blob holds the return, the eight words around out (out at +2), both inputs after the call, and the x87 control word and
// MXCSR control bits after the call. Dot4 0x1a6840 is the image's on the original side and ours on ours.
//
// Drawn on purpose: unit pairs, equal, nearly equal and opposite pairs (the sign flip), orthogonal and zero quaternions,
// both thresholds from each side (1 - c around 0.001 by an exact dot product; c + 1 around 0.001 by quaternions whose
// squared sums overflow, the only finite way to the opposite branch), NaNs of different payloads in a and in t (the
// products and sums of the opposite branch), infinities, denormals and huge values.
#include "anim_channels_fixture.h"
#include "compgeom/QuatSlerp4.h"

#include <bit>
#include <cmath>
#include <xmmintrin.h>

namespace {

using anfx::Bits;
using anfx::Blob;
using anfx::Float;
using anfx::Paths;
using anfx::SomeFloat;

uint16_t GetCw()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}
void SetCw(uint16_t cw)
{
    __asm fldcw cw
}

float NextUp(float f, int ulps) { return std::bit_cast<float>(std::bit_cast<uint32_t>(f) + uint32_t(ulps)); }
float Uniform(std::mt19937 &rng, float lo, float hi) { return lo + (hi - lo) * float(rng() % 1000001) / 1000000.0f; }
uint32_t NaNBits(std::mt19937 &rng) { return (rng() % 2 ? 0x80000000u : 0u) | 0x7fc00000u | (rng() & 0x3fffffu); }

void Unit(std::mt19937 &rng, float *q)
{
    float n = 0.0f;
    for (int k = 0; k < 4; ++k) q[k] = Uniform(rng, -1.0f, 1.0f), n += q[k] * q[k];
    n = n > 0.0f ? 1.0f / std::sqrt(n) : 1.0f;
    for (int k = 0; k < 4; ++k) q[k] *= n;
}

enum Kind { kUnits, kEqual, kNearlyEqual, kLinearEdge, kOppositeEdge, kSpecial, kNaNPair, kZero, kOrthogonal, kKinds };

struct Case {
    Kind kind;
    float t;
    alignas(16) float a[4];
    alignas(16) float b[4];
    int alias; // 0 none, 1 out = a, 2 out = b
    uint16_t cw;
    unsigned sseRc;
};

float DrawT(std::mt19937 &rng)
{
    switch (rng() % 14) {
    case 0: return 0.0f;
    case 1: return 1.0f;
    case 2: return 0.5f;
    case 3: return -0.0f;
    case 4: return Uniform(rng, -2.0f, 3.0f);
    case 5: return Float(NaNBits(rng));
    case 6: return rng() % 2 ? INFINITY : -INFINITY;
    case 7: return SomeFloat(rng);
    default: return Uniform(rng, 0.0f, 1.0f);
    }
}

Case Draw(std::mt19937 &rng)
{
    Case c{};
    c.kind = Kind(rng() % kKinds);
    c.t = DrawT(rng);
    Unit(rng, c.a);
    Unit(rng, c.b);
    const bool flip = rng() % 2;
    switch (c.kind) {
    case kUnits: break;
    case kEqual:
        for (int k = 0; k < 4; ++k) c.b[k] = flip ? -c.a[k] : c.a[k];
        break;
    case kNearlyEqual:
        for (int k = 0; k < 4; ++k) c.b[k] = NextUp(flip ? -c.a[k] : c.a[k], int(rng() % 2001) - 1000);
        break;
    case kLinearEdge: {
        // a0 b0 is the dot product exactly: 1 - c lands on each side of 0.001 (c of either sign: the sign flip).
        const int k = int(rng() % 7) - 3;
        const float c0 = NextUp(0.999f, int(rng() % 9) - 4);
        c.a[0] = std::ldexp(1.0f, k);
        c.b[0] = std::ldexp(flip ? -c0 : c0, -k);
        c.b[1] = c.b[2] = c.b[3] = 0.0f;
        break;
    }
    case kOppositeEdge: {
        // The squared sum and difference both overflow (not flipped), and c = a0 b0 lands near -0.999 or elsewhere.
        const float c0 = rng() % 4 ? NextUp(0.999f, int(rng() % 9) - 4) : Uniform(rng, -1.0f, 1.0f);
        c.a[0] = std::ldexp(flip ? -1.0f : 1.0f, 70);
        c.b[0] = std::ldexp(flip ? c0 : -c0, -70);
        c.b[1] = c.b[2] = c.b[3] = 0.0f;
        if (rng() % 3 == 0) c.t = Float(NaNBits(rng));
        break;
    }
    case kSpecial:
        for (int k = 0; k < 4; ++k) {
            if (rng() % 3 == 0) c.a[k] = SomeFloat(rng);
            if (rng() % 3 == 0) c.b[k] = SomeFloat(rng);
        }
        break;
    case kNaNPair:
        // NaNs of different payloads in a (so the dot is a NaN: the opposite branch) and in t.
        for (int k = 0; k < 4; ++k)
            if (rng() % 2) c.a[k] = Float(NaNBits(rng));
        c.a[rng() % 4] = Float(NaNBits(rng));
        if (rng() % 3) c.t = Float(NaNBits(rng));
        break;
    case kZero:
        for (int k = 0; k < 4; ++k) (rng() % 2 ? c.a : c.b)[k] = 0.0f;
        if (rng() % 2)
            for (float &v : c.b) v = 0.0f;
        break;
    case kOrthogonal: {
        const int i = int(rng() % 4), j = int(i + 1 + rng() % 3) % 4;
        for (int k = 0; k < 4; ++k) c.a[k] = c.b[k] = 0.0f;
        c.a[i] = Uniform(rng, -2.0f, 2.0f);
        c.b[j] = Uniform(rng, -2.0f, 2.0f);
        c.a[j] = rng() % 2 ? 0.0f : Uniform(rng, -1.0f, 1.0f);
        break;
    }
    default: break;
    }
    if (rng() % 8 == 0) c.a[rng() % 4] = Float(0x00000001u + rng() % 0x7fffff); // a denormal
    c.alias = rng() % 4 == 0 ? int(1 + rng() % 2) : 0;
    static const uint16_t kPrecision[] = {0, 2, 3};
    c.cw = uint16_t(0x7f | kPrecision[rng() % 3] << 8 | (rng() % 4) << 10);
    c.sseRc = rng() % 2 ? 0 : rng() % 4;
    return c;
}

enum PathId {
    pFlip, pNoFlip, pOpposite, pOppositeNaN, pOppositeFinite, pLinear, pSlerp, pLinearEdgeIn, pLinearEdgeOut,
    pOppositeEdgeIn, pOppositeEdgeOut, pAliasA, pAliasB, pTNaN, pNaNPair, pPc24, pPc53, pPc64, pSseDirected
};
const char *const kPathNames[] = {"flipped", "not flipped", "opposite", "opposite by a NaN", "opposite finite", "linear",
                                  "slerp", "linear edge taken", "linear edge missed", "opposite edge taken",
                                  "opposite edge missed", "out = a", "out = b", "t a NaN", "NaN in a and t", "24-bit",
                                  "53-bit", "64-bit", "SSE directed rounding"};
static_assert(std::size(kPathNames) == pSseDirected + 1);

// The branch a case takes, from the inputs (plain float arithmetic: the order only matters for which NaN).
void Count(Paths<std::size(kPathNames)> &paths, const Case &c)
{
    const float *a = c.a, *b = c.b;
    float dot = a[1] * b[1] + a[0] * b[0] + a[2] * b[2] + a[3] * b[3];
    float sumSq = 0.0f, diffSq = 0.0f;
    for (int k = 0; k < 4; ++k) {
        const float s = a[k] + b[k], d = a[k] - b[k];
        sumSq += s * s, diffSq += d * d;
    }
    const bool flip = diffSq > sumSq;
    paths.Hit(flip ? pFlip : pNoFlip);
    if (flip) dot = -dot;
    const bool opposite = !(dot + 1.0f > 0.001f);
    if (opposite) {
        paths.Hit(pOpposite);
        paths.Hit(std::isnan(dot) ? pOppositeNaN : pOppositeFinite);
        if (std::isnan(dot) && std::isnan(c.t)) paths.Hit(pNaNPair);
    } else {
        paths.Hit(!(1.0f - dot > 0.001f) ? pLinear : pSlerp);
    }
    if (c.kind == kLinearEdge) paths.Hit(!opposite && !(1.0f - dot > 0.001f) ? pLinearEdgeIn : pLinearEdgeOut);
    if (c.kind == kOppositeEdge) paths.Hit(opposite ? pOppositeEdgeIn : pOppositeEdgeOut);
    if (c.alias) paths.Hit(c.alias == 1 ? pAliasA : pAliasB);
    if (std::isnan(c.t)) paths.Hit(pTNaN);
    const unsigned pc = c.cw >> 8 & 3;
    paths.Hit(pc == 0 ? pPc24 : pc == 2 ? pPc53 : pPc64);
    if (c.sseRc) paths.Hit(pSseDirected);
}

struct Buffers {
    alignas(16) uint32_t a[8], b[8], out[8];
};

} // namespace

DIFF_TEST(AnimChannels_QuatSlerp4, 0x1a6890)
{
    using Fn = float *(__cdecl *)(float *, float, const float *, const float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x1a6890), &nGZCompGeom::QuatSlerp4};
    Paths<std::size(kPathNames)> paths{kPathNames};
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        std::mt19937 rng(seed * 11 + 5);
        const Case c = Draw(rng);
        const uint32_t fill = uint32_t(rng());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Buffers buf;
            std::mt19937 fillRng(fill);
            for (uint32_t &w : buf.a) w = uint32_t(fillRng());
            for (uint32_t &w : buf.b) w = uint32_t(fillRng());
            for (uint32_t &w : buf.out) w = uint32_t(fillRng());
            std::memcpy(buf.a + 2, c.a, sizeof(c.a));
            std::memcpy(buf.b + 2, c.b, sizeof(c.b));
            float *const a = reinterpret_cast<float *>(buf.a + 2);
            float *const b = reinterpret_cast<float *>(buf.b + 2);
            float *const out = c.alias == 1 ? a : c.alias == 2 ? b : reinterpret_cast<float *>(buf.out + 2);
            const unsigned csr = _mm_getcsr();
            const uint16_t cwBefore = GetCw();
            uint16_t cwAfter = 0;
            unsigned csrAfter = 0;
            float *result = nullptr;
            SetCw(c.cw);
            _mm_setcsr((csr & ~0x6000u) | c.sseRc << 13);
            result = fns[side](out, c.t, a, b);
            csrAfter = _mm_getcsr();
            cwAfter = GetCw();
            _mm_setcsr(csr);
            SetCw(cwBefore);
            Blob &o = outcome[side];
            o.push_back(result == out);
            o.push_back(cwAfter);
            o.push_back(csrAfter & ~0x3fu);
            o.insert(o.end(), std::begin(buf.out), std::end(buf.out));
            o.insert(o.end(), std::begin(buf.a), std::end(buf.a));
            o.insert(o.end(), std::begin(buf.b), std::end(buf.b));
        }
        Count(paths, c);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "slerp", seed)) return;
    }
    paths.Check(ctx, "slerp");
}
