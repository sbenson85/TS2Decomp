// Differential tests for the Euler-angle helpers (lane 261126e, src/compgeom/Matrix4.cpp) and the relative rotation
// (src/misc/Quaternion.cpp), each against the original at its RVA, outputs and guard words compared bit for bit:
//   CompGeom_Matrix3ToEulerAngles       0x1a7400  rotation matrices, random and special elements (zeros of both signs,
//                                                  denormals, infinities, NaNs of different payloads), cy on the gimbal
//                                                  threshold 0x37480000 and one ulp either side, `out` aliasing `m`
//   CompGeom_QuaternionToEulerAngles    0x1a77c0  unit and non-unit quaternions, specials, near the gimbal pose
//   CompGeom_EulerAnglesToQuaternion    0x1a72c0  (lane 261126i) angles within a turn, a thousand turns and specials,
//                                                  `out` aliasing `angles`
//   Quaternion_PreMultiplyConjugateNormalised  0x1a71a0  as Quaternion_PreMultiplyNormalised (tests/startup_objects.cpp),
//                                                  signed zeros in rhs, rhs aliasing this
// RVAs these tests reach: 0x1a7400, 0x1a77c0, 0x1a72c0 (with the CRT's cos and sin), 0x1a77f0 (QuaternionToMatrix, ours), 0x1a71a0, 0x1a7020
// (PreMultiplyNormalised, ours), the CRT's atan2 0x831270 and sqrt 0x82fc60.
// Float mode: the game's default only (docs/lane/test/floats.md).

#include "difftest.h"
#include "compgeom/Matrix4.h"
#include "compgeom/Rigid.h"
#include "misc/Quaternion.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>

namespace {

uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}
float Float(uint32_t b)
{
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

constexpr uint32_t kThreshold = 0x37480000u; // 0x1a748f's comiss operand, .rdata 0xda2108

// Special elements: zeros, ones, denormals, the largest finite, infinities, NaNs (quiet and signalling, both signs,
// different payloads), the threshold and its neighbours.
constexpr uint32_t kSpecials[] = {0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x00000001, 0x80000001, 0x00800000,
                                  0x7f7fffff, 0xff7fffff, 0x7f800000, 0xff800000, 0x7fc00000, 0xffc00001, 0x7fa00000,
                                  0x7fc12345, kThreshold, kThreshold - 1, kThreshold + 1, 0xb7480000};

float Element(std::mt19937 &rng)
{
    std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
    switch (rng() % 8) {
    case 0: return Float(kSpecials[rng() % std::size(kSpecials)]);
    case 1: return unit(rng) * 1000.0f;
    case 2: return unit(rng) * 1e-5f;
    default: return unit(rng);
    }
}

void RandomQuaternion(float *q, std::mt19937 &rng, bool specials)
{
    std::normal_distribution<float> normal;
    float length = 0.0f;
    for (int k = 0; k < 4; ++k) {
        q[k] = normal(rng);
        length += q[k] * q[k];
    }
    length = std::sqrt(length);
    for (int k = 0; k < 4; ++k) q[k] /= length;
    if (rng() % 4 == 0) q[rng() % 4] *= 1.5f;
    if (specials && rng() % 3 == 0) q[rng() % 4] = Float(kSpecials[rng() % std::size(kSpecials)]);
}

// A matrix: a rotation (from a quaternion, by the verified QuaternionToMatrix), random elements, or a rotation with the
// first column's two words set so that cy lands on the threshold or one ulp either side.
void RandomMatrix(float *m, std::mt19937 &rng, int i)
{
    switch (i % 5) {
    case 0:
    case 1: {
        float q[4];
        RandomQuaternion(q, rng, false);
        nGZCompGeom::QuaternionToMatrix(m, q);
        break;
    }
    case 2:
        for (int k = 0; k < 9; ++k) m[k] = Element(rng);
        break;
    default: {
        for (int k = 0; k < 9; ++k) m[k] = Element(rng);
        // cy = sqrt(m0 m0 + m3 m3): the threshold's square is exact, so m0 = +-threshold, m3 = 0 puts cy on it.
        const int step = static_cast<int>(rng() % 3) - 1; // -1, 0, +1 ulp
        const float edge = Float(static_cast<uint32_t>(static_cast<int64_t>(kThreshold) + step));
        const bool swap = rng() % 2;
        const float sign = rng() % 2 ? -1.0f : 1.0f;
        m[swap ? 3 : 0] = edge * sign;
        m[swap ? 0 : 3] = rng() % 2 ? 0.0f : -0.0f;
        if (rng() % 4 == 0) m[swap ? 0 : 3] = Float(rng() % 0x00800000u); // a denormal beside it
        break;
    }
    }
}

} // namespace

DIFF_TEST(CompGeom_Matrix3ToEulerAngles, 0x1a7400)
{
    auto orig = ctx.Original<float *(__cdecl *)(float *, const float *)>(0x1a7400);
    std::mt19937 rng(0x1a7400);
    int high = 0, low = 0;
    for (int i = 0; i < 60000; ++i) {
        ++ctx.cases;
        float m[9];
        RandomMatrix(m, rng, i);
        const bool alias = i % 37 == 5;
        uint32_t out[2][10];
        const uint32_t fill = rng();
        for (auto &o : out)
            for (uint32_t &w : o) w = fill;
        float *dst[2];
        if (alias) {
            for (auto &o : out) std::memcpy(o, m, sizeof m);
        }
        for (int s = 0; s < 2; ++s) dst[s] = reinterpret_cast<float *>(out[s]);
        float *const ra = orig(dst[0], alias ? dst[0] : m);
        float *const rb = nGZCompGeom::Matrix3ToEulerAngles(dst[1], alias ? dst[1] : m);
        if (ra != dst[0] || rb != dst[1]) ctx.Fail("case %d: returned %p / %p", i, ra, rb);
        if (std::memcmp(out[0], out[1], sizeof out[0]) != 0) {
            ctx.Fail("case %d%s: m0 %08x m3 %08x m6 %08x: %08x %08x %08x vs ours %08x %08x %08x", i, alias ? " aliased" : "",
                     Bits(m[0]), Bits(m[3]), Bits(m[6]), out[0][0], out[0][1], out[0][2], out[1][0], out[1][1], out[1][2]);
            return;
        }
        // Which branch ran: the z angle is a stored +0 only on the gimbal branch (a NaN or an atan2 of zeros aside).
        (Float(out[0][2]) == 0.0f && Bits(Float(out[0][2])) == 0 ? low : high)++;
    }
    if (low < 1000 || high < 1000) ctx.Fail("branch counts: %d gimbal, %d not", low, high);
}

DIFF_TEST(CompGeom_QuaternionToEulerAngles, 0x1a77c0)
{
    auto orig = ctx.Original<float *(__cdecl *)(float *, const float *)>(0x1a77c0);
    std::mt19937 rng(0x1a77c0);
    for (int i = 0; i < 40000; ++i) {
        ++ctx.cases;
        float q[4];
        RandomQuaternion(q, rng, true);
        if (i % 7 == 3) { // about a pure turn about y by a quarter: cy near zero, the gimbal branch
            const float s = std::sqrt(0.5f);
            q[0] = Element(rng) * 1e-5f;
            q[1] = rng() % 2 ? s : -s;
            q[2] = Element(rng) * 1e-5f;
            q[3] = s;
        }
        uint32_t out[2][6];
        const uint32_t fill = rng();
        for (auto &o : out)
            for (uint32_t &w : o) w = fill;
        float *const ra = orig(reinterpret_cast<float *>(out[0]), q);
        float *const rb = nGZCompGeom::QuaternionToEulerAngles(reinterpret_cast<float *>(out[1]), q);
        if (ra != reinterpret_cast<float *>(out[0]) || rb != reinterpret_cast<float *>(out[1]))
            ctx.Fail("case %d: returned %p / %p", i, ra, rb);
        if (std::memcmp(out[0], out[1], sizeof out[0]) != 0) {
            ctx.Fail("case %d: q %08x %08x %08x %08x: %08x %08x %08x vs ours %08x %08x %08x", i, Bits(q[0]), Bits(q[1]),
                     Bits(q[2]), Bits(q[3]), out[0][0], out[0][1], out[0][2], out[1][0], out[1][1], out[1][2]);
            return;
        }
    }
}

// Lane 261126i. Angles: random in a turn and in a thousand turns, the specials (NaNs of different payloads, infinities,
// denormals, signed zeros) in any of the three, `out` aliasing `angles` (the original reads all three before its first
// store, so an alias only shows the stores).
DIFF_TEST(CompGeom_EulerAnglesToQuaternion, 0x1a72c0)
{
    auto orig = ctx.Original<float *(__cdecl *)(float *, const float *)>(0x1a72c0);
    std::mt19937 rng(0x1a72c0);
    std::uniform_real_distribution<float> turn(-6.2831855f, 6.2831855f);
    for (int i = 0; i < 40000; ++i) {
        ++ctx.cases;
        float angles[3];
        for (float &a : angles) {
            switch (rng() % 6) {
            case 0: a = Float(kSpecials[rng() % std::size(kSpecials)]); break;
            case 1: a = turn(rng) * 1000.0f; break;
            default: a = turn(rng); break;
            }
        }
        const bool alias = i % 41 == 9;
        uint32_t out[2][6];
        const uint32_t fill = rng();
        for (auto &o : out) {
            for (uint32_t &w : o) w = fill;
            if (alias) std::memcpy(o, angles, sizeof angles);
        }
        float *const da = reinterpret_cast<float *>(out[0]);
        float *const db = reinterpret_cast<float *>(out[1]);
        float *const ra = orig(da, alias ? da : angles);
        float *const rb = nGZCompGeom::EulerAnglesToQuaternion(db, alias ? db : angles);
        if (ra != da || rb != db) ctx.Fail("case %d: returned %p / %p", i, ra, rb);
        if (std::memcmp(out[0], out[1], sizeof out[0]) != 0) {
            ctx.Fail("case %d: angles %08x %08x %08x: %08x %08x %08x %08x vs ours %08x %08x %08x %08x", i, Bits(angles[0]),
                     Bits(angles[1]), Bits(angles[2]), out[0][0], out[0][1], out[0][2], out[0][3], out[1][0], out[1][1],
                     out[1][2], out[1][3]);
            return;
        }
    }
}

DIFF_TEST(Quaternion_PreMultiplyConjugateNormalised, 0x1a71a0)
{
    using math::Quaternion;
    auto orig = ctx.Original<void *(__thiscall *)(void *, const void *)>(0x1a71a0);
    std::mt19937 rng(0x1a71a0);
    std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
    // NaN inputs are left out as in PreMultiplyNormalised's own test (the callee this hands the conjugate to): two NaNs
    // meeting in one commutative SSE operation give the first operand's, and our callee's operand order is not the
    // original's for every product (tests/startup_objects.cpp, the narrowing written there). Signed zeros are in: the
    // conjugate is a sign flip, so a +0 component of rhs turns into -0.
    const float specials[] = {0.0f, -0.0f, 1.0f, -1.0f, 1e-20f, 1e20f, 1e-40f, 3e38f,
                              std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), 0.5f, 0.70710678f};
    for (int i = 0; i < 20000; ++i) {
        ++ctx.cases;
        Quaternion q[2];
        for (Quaternion &x : q) {
            float *f = &x.x;
            for (int k = 0; k < 4; ++k) {
                switch (rng() % 8) {
                case 0: f[k] = specials[rng() % std::size(specials)]; break;
                case 1: f[k] = unit(rng) * 1000.0f; break;
                default: f[k] = unit(rng); break;
                }
            }
        }
        if (i % 10 == 1) q[1] = {0.0f, 0.0f, 0.0f, 1.0f}; // the identity: the result is this normalised, zeros signed
        if (i % 10 == 2) q[0] = {0.0f, 0.0f, 0.0f, 1.0f};
        const bool alias = i % 50 == 7;
        Quaternion a = q[0], b = q[0];
        const Quaternion rhs = q[1];
        void *ra = orig(&a, alias ? &a : &rhs);
        void *rb = b.PreMultiplyConjugateNormalised(alias ? &b : &rhs);
        if (ra != &a || rb != &b) ctx.Fail("returned %p / %p", ra, rb);
        if (std::memcmp(&a, &b, sizeof a) != 0) {
            ctx.Fail("case %d%s: (%g %g %g %g) / (%g %g %g %g): %08x %08x %08x %08x vs ours %08x %08x %08x %08x", i,
                     alias ? " aliased" : "", rhs.x, rhs.y, rhs.z, rhs.w, q[0].x, q[0].y, q[0].z, q[0].w, Bits(a.x),
                     Bits(a.y), Bits(a.z), Bits(a.w), Bits(b.x), Bits(b.y), Bits(b.z), Bits(b.w));
            return;
        }
    }
}
