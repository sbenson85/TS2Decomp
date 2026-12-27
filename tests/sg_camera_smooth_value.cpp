// Differential test for the game's smoothed values' steps (lane 261124f, src/sg/cTSCameraSmoothValue.cpp): Step
// 0x98b980, StepAngle 0x98b870 and the point's Step 0x98ba40, each through its hook table replacement against the
// original at its RVA, on random values, the whole object and the guard floats around it compared bit for bit.
//
// Values: small integers, decimals, wide exponents, denormals, zeros, infinities and NaNs (up to two per case, of
// different payloads and signs: SSE picks the first operand's, so this checks each sum and product keeps the image's
// operand order); step counts from 1 to 20 and any word (0, negative: the image divides by them as unsigned); elapsed
// times 0 to 200 ms and any word (above 2^31, where the unsigned conversion corrects). The smallest change is sometimes
// near the step, sometimes zero, NaN or negative; the target is sometimes the current value plus a few ulps. The word
// +0x00 and the bytes after the flag are filled (0x5c) and must stay as they are.
//
// Narrowing (written down per the rules): StepAngle's values are finite and within +-2^14. The image wraps by
// adding or subtracting 2 pi until the value is in range, which never ends for infinities or for values whose ulp is
// 2 pi or more (both sides would hang); every angle the game feeds it is a heading in radians.
//
// The point's step measures through the x87 Dot87 (ours, 0x18fbf0), whose rounding follows the precision control: the
// cases run at the harness's 53-bit and again at the game's 24-bit.
//
// The quaternion's Step 0x98bca0 (lane 261127d) is the point's four-wide, measured through Dot4 (ours, 0x1a6840; SSE,
// run at both precisions too); a sixth of its cases sit on the comparisons' boundaries (exact squared lengths, the smallest
// change's square equal to the distance's, an ulp either side, the half step's, zero; zeros of both signs).
#include "difftest.h"
#include "hook/hooks.h"
#include "sg/cTSCameraSmoothValue.h"

#include <cmath>
#include <cstddef>
#include <cstring>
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

constexpr uint32_t kEdges[] = {
    0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x00000001, 0x80000001, 0x007fffff, 0x00800000, 0x7f7fffff,
    0xff7fffff, 0x7f800000, 0xff800000, 0x7fc00000, 0xffc00001, 0x7fa00000, 0x3f000000, 0x40c90fdb, 0x40490fdb,
    0xc0490fdb, 0xc0c90fdb, 0x3c23d70a, 0x3d4ccccd,
};
int gNaNBudget;

float Num(std::mt19937 &rng)
{
    float f;
    switch (rng() % 10) {
    case 0:
    case 1:
    case 2: f = float(int(rng() % 9) - 4); break;
    case 3:
    case 4:
    case 5: f = float(int(rng() % 20001) - 10000) / 100.0f; break;
    case 6: f = Float((rng() & 0x80000000u) | ((96 + rng() % 64) << 23) | (rng() & 0x7fffff)); break;
    case 7: f = Float(kEdges[rng() % std::size(kEdges)]); break;
    case 8: f = Float(rng()); break;
    default: f = Float(rng() & 0x807fffffu); break; // denormal
    }
    if (std::isnan(f)) {
        if (gNaNBudget <= 0) return 0.75f;
        --gNaNBudget;
    }
    return f;
}

// An angle: finite and within +-2^14 (the narrowing above), with the wrap's edges.
float Angle(std::mt19937 &rng)
{
    float f = Num(rng);
    if (std::isnan(f)) return f;
    if (!std::isfinite(f) || std::fabs(f) > 16384.0f) f = float(int(rng() % 2001) - 1000) / 37.0f;
    switch (rng() % 8) {
    case 0: f = 6.28318548f * float(int(rng() % 7) - 3); break;
    case 1: f = 3.14159274f * float(int(rng() % 7) - 3); break;
    default: break;
    }
    return f;
}

// Two NaNs with different payloads at two random places among the given floats.
void TwoNaNs(float *const *at, unsigned n, std::mt19937 &rng)
{
    const unsigned a = rng() % n;
    unsigned b = rng() % (n - 1);
    if (b >= a) ++b;
    for (const unsigned p : {a, b})
        *at[p] = Float((rng() & 0x80000000u) | 0x7f800000u | (rng() % 4 ? 0x00400000u : 0) | (1 + rng() % 0x3ffffe));
}

// The case: the object at f[4..] between guard floats.
struct alignas(16) Buf {
    float f[24];
};
constexpr unsigned kAt = 4;

int32_t Steps(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return static_cast<int32_t>(rng());
    case 1: return int32_t(rng() % 3) - 1;
    default: return 1 + int32_t(rng() % 20);
    }
}
uint32_t Ms(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return rng();
    case 1: return 0x80000000u + rng() % 100;
    default: return rng() % 201;
    }
}
// The smallest change: near the step's size, zero, or any value.
float MinChange(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return 0.0f;
    case 1: return Num(rng);
    default: return float(1 + rng() % 200) / 1000.0f;
    }
}
// A target near `current` (a few ulps, a small step) or anywhere.
float Near(float current, std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return Float(Bits(current) + rng() % 5);
    case 1: return current + float(int(rng() % 201) - 100) / 1000.0f;
    default: return Num(rng);
    }
}

constexpr unsigned kCases = 30000;

template <class T, class Setup>
void Run(difftest::Context &ctx, const char *name, uint32_t rva, std::mt19937 &rng, Setup setup)
{
    using Fn = void(__thiscall *)(T *, uint32_t);
    const HookSpec *h = nullptr;
    for (const HookSpec *s : RegisteredHooks())
        if (s->rva == rva) h = s;
    if (!h) {
        ctx.Fail("no hook at 0x%x", rva);
        return;
    }
    const Fn fn[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(h->replacement)};
    unsigned failures = 0;
    for (unsigned i = 0; i < kCases && failures < 5; ++i) {
        Buf b[2];
        std::memset(&b[0], 0x5c, sizeof(Buf));
        gNaNBudget = int(rng() % 4) - 1;
        T *const v0 = reinterpret_cast<T *>(&b[0].f[kAt]);
        const uint32_t ms = setup(*v0, rng);
        b[1] = b[0];
        for (unsigned s = 0; s < 2; ++s) fn[s](reinterpret_cast<T *>(&b[s].f[kAt]), ms);
        ++ctx.cases;
        if (std::memcmp(&b[0], &b[1], sizeof(Buf)) != 0) {
            unsigned first = 0;
            while (first < 24 && Bits(b[0].f[first]) == Bits(b[1].f[first])) ++first;
            ctx.Fail("%s case %u (ms %u): differs at float %u (%08x / %08x)", name, i, ms, first, Bits(b[0].f[first]),
                     Bits(b[1].f[first]));
            ++failures;
        }
    }
}

void FillFloat(cTSCameraSmoothFloat &v, std::mt19937 &rng, bool angle)
{
    v.mSteps = Steps(rng);
    v.mMinChange = MinChange(rng);
    v.mMinChangeSq = rng() % 4 ? v.mMinChange * v.mMinChange : Num(rng);
    v.mCurrent = angle ? Angle(rng) : Num(rng);
    v.mTarget = angle ? (rng() % 3 ? v.mCurrent + Angle(rng) / 8.0f : Angle(rng)) : Near(v.mCurrent, rng);
    if (angle && (!std::isfinite(v.mTarget) || std::fabs(v.mTarget) > 16384.0f)) v.mTarget = 1.0f;
    v.mStarted = rng() % 2 != 0;
    if (rng() % 3 == 0) {
        float *const at[] = {&v.mMinChange, &v.mMinChangeSq, &v.mCurrent, &v.mTarget};
        TwoNaNs(at, 4, rng);
    }
}

} // namespace

DIFF_TEST(SG_CameraSmoothValue_Float, 0x98b980)
{
    std::mt19937 rng(0x98b980);
    Run<cTSCameraSmoothFloat>(ctx, "Step", 0x98b980, rng, [](cTSCameraSmoothFloat &v, std::mt19937 &rng) {
        FillFloat(v, rng, false);
        return Ms(rng);
    });
    Run<cTSCameraSmoothFloat>(ctx, "StepAngle", 0x98b870, rng, [](cTSCameraSmoothFloat &v, std::mt19937 &rng) {
        FillFloat(v, rng, true);
        return Ms(rng);
    });
}

DIFF_TEST(SG_CameraSmoothValue_Vec3, 0x98ba40)
{
    std::mt19937 rng(0x98ba40);
    const auto setup = [](cTSCameraSmoothVec3 &v, std::mt19937 &rng) {
        v.mSteps = Steps(rng);
        v.mMinChange = MinChange(rng);
        v.mMinChangeSq = rng() % 4 ? v.mMinChange * v.mMinChange : Num(rng);
        float *const cur[] = {&v.mCurrent.x, &v.mCurrent.y, &v.mCurrent.z};
        float *const tgt[] = {&v.mTarget.x, &v.mTarget.y, &v.mTarget.z};
        const bool flat = rng() % 3 == 0; // a point in the plane (z equal), as the camera's
        for (unsigned i = 0; i < 3; ++i) {
            *cur[i] = Num(rng);
            *tgt[i] = Near(*cur[i], rng);
        }
        if (flat) v.mTarget.z = v.mCurrent.z;
        v.mStarted = rng() % 2 != 0;
        if (rng() % 3 == 0) {
            float *const at[] = {&v.mMinChange, &v.mMinChangeSq, cur[0], cur[1], cur[2], tgt[0], tgt[1], tgt[2]};
            TwoNaNs(at, 8, rng);
        }
        return Ms(rng);
    };
    Run<cTSCameraSmoothVec3>(ctx, "Vec3 Step", 0x98ba40, rng, setup);
    difftest::X87Precision single(difftest::X87Pc::Bits24);
    Run<cTSCameraSmoothVec3>(ctx, "Vec3 Step at 24-bit", 0x98ba40, rng, setup);
}

// The quaternion's step (lane 261127d): as the point's, four-wide; the squared lengths by Dot4 (ours, 0x1a6840, SSE single
// precision, returned on the x87 stack; the 24-bit run checks nothing else follows the precision control). Targets are
// sometimes a unit quaternion near the current one (the first-person camera's), sometimes the current value with one
// component a few ulps away.
DIFF_TEST(SG_CameraSmoothValue_Quat, 0x98bca0)
{
    std::mt19937 rng(0x98bca0);
    const auto setup = [](cTSCameraSmoothQuat &v, std::mt19937 &rng) {
        v.mSteps = Steps(rng);
        v.mMinChange = MinChange(rng);
        v.mMinChangeSq = rng() % 4 ? v.mMinChange * v.mMinChange : Num(rng);
        float *const cur[] = {&v.mCurrent.x, &v.mCurrent.y, &v.mCurrent.z, &v.mCurrent.w};
        float *const tgt[] = {&v.mTarget.x, &v.mTarget.y, &v.mTarget.z, &v.mTarget.w};
        const bool unit = rng() % 3 == 0;
        for (unsigned i = 0; i < 4; ++i) {
            *cur[i] = unit ? float(int(rng() % 2001) - 1000) / 2000.0f : Num(rng);
            *tgt[i] = unit ? *cur[i] + float(int(rng() % 201) - 100) / 4000.0f : Near(*cur[i], rng);
        }
        if (rng() % 4 == 0) { // only one component differs
            const unsigned k = rng() % 4;
            for (unsigned i = 0; i < 4; ++i)
                if (i != k) *tgt[i] = *cur[i];
        }
        v.mStarted = rng() % 2 != 0;
        if (rng() % 6 == 0) {
            // The comparisons' boundaries: integer distances and ms = 50 k (or 25 k) with k steps, so the step is the
            // distance (or half of it) and the squared lengths are exact; the smallest change's square the distance's,
            // an ulp either side, the half step's or zero. Zeros of either sign tell landing on the target from adding a zero step
            // (-0 + +0 is +0).
            float sum = 0.0f;
            for (unsigned i = 0; i < 4; ++i) {
                *cur[i] = float(int(rng() % 9) - 4);
                if (*cur[i] == 0.0f && rng() % 2) *cur[i] = -0.0f;
                const float d = float(int(rng() % 5) - 2);
                *tgt[i] = d == 0.0f && *cur[i] == 0.0f && rng() % 2 ? -*cur[i] : *cur[i] + d;
                sum += d * d;
            }
            const uint32_t k = 1 + rng() % 4;
            v.mSteps = static_cast<int32_t>(k);
            switch (rng() % 5) {
            case 0: v.mMinChangeSq = sum; break;
            case 4: v.mMinChangeSq = sum * 0.25f; break; // the half step's square
            case 1: v.mMinChangeSq = Float(Bits(sum) + 1); break;
            case 2: v.mMinChangeSq = sum > 0.0f ? Float(Bits(sum) - 1) : 0.0f; break;
            default: v.mMinChangeSq = 0.0f; break;
            }
            v.mMinChange = std::sqrt(v.mMinChangeSq);
            return (rng() % 2 ? 50u : 25u) * k;
        }
        if (rng() % 3 == 0) {
            float *const at[] = {&v.mMinChange, &v.mMinChangeSq, cur[0], cur[1], cur[2], cur[3],
                                 tgt[0],        tgt[1],          tgt[2], tgt[3]};
            TwoNaNs(at, 10, rng);
        }
        return Ms(rng);
    };
    Run<cTSCameraSmoothQuat>(ctx, "Quat Step", 0x98bca0, rng, setup);
    difftest::X87Precision single(difftest::X87Pc::Bits24);
    Run<cTSCameraSmoothQuat>(ctx, "Quat Step at 24-bit", 0x98bca0, rng, setup);
}
