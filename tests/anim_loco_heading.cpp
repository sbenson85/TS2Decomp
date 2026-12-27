// Differential test for cActiveAnimLoco's heading helper 0x1a7910 (src/sg/cActiveAnimLoco.cpp, HeadingOf; lane 261123l):
// the heading about z that a quaternion gives an axis. Pure maths: the quaternion rotation 0x1a6c40 and the x87 dot
// product 0x18fbf0 run as the image's on the original side and as ours (verified) on ours; the CRT's atan2 0x831270 is
// the image's on its side. Compared: the returned float bit for bit and the three inputs (left alone), at the harness's
// x87 precision (the default mode only, notes/decisions.md 2026-11-21).
//
// Narrowing: no NaN inputs, as the rotation's own test (tests/simantics_geometry.cpp) leaves them out: two different NaNs
// meeting in one of its SSE operations give the operand order its compiler picked, which ours does not reproduce. The
// game's only caller hands fixed axes (0,1,0) and (1,0,0) and a request's rotation. NaNs the operations make themselves
// (infinities in) are the default NaN on both sides, and kept in.
#include "difftest.h"

#include "sg/cActiveAnimLoco.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>

namespace {

uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}
float FromBits(uint32_t b)
{
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}
bool IsNaN(float f) { return (Bits(f) & 0x7fffffffu) > 0x7f800000u; }

// Any non-NaN bit pattern, an edge value, or an ordinary value in [-1, 1].
float Wild(std::mt19937 &r)
{
    switch (r() % 4) {
    case 0: {
        float f;
        do f = FromBits(r()); while (IsNaN(f));
        return f;
    }
    case 1: {
        const uint32_t edges[] = {0u, 0x80000000u, 0x3f800000u, 0xbf800000u, 0x7f800000u, 0xff800000u,
                                  0x00000001u, 0x007fffffu, 0x7f7fffffu, 0x3f3504f3u, 0xbf3504f3u};
        return FromBits(edges[r() % 11]);
    }
    default: return float(int32_t(r() % 20001) - 10000) / 10000.0f;
    }
}

float Unit(std::mt19937 &r) { return float(int32_t(r() % 20001) - 10000) / 10000.0f; }

} // namespace

DIFF_TEST(ActiveAnimLoco_HeadingOf, 0x1a7910)
{
    auto original = ctx.Original<float(__cdecl *)(const float *, const float *, const float *)>(0x1a7910);
    std::mt19937 r(0x1a7910);
    for (int i = 0; i < 40000; ++i) {
        float q[4], a[3] = {0.0f, 1.0f, 0.0f}, b[3] = {1.0f, 0.0f, 0.0f};
        switch (i % 5) {
        case 0: // the game's axes, a unit-ish rotation
            for (float &f : q) f = Unit(r);
            break;
        case 1: { // the game's axes, a rotation turning +y close to z (side's xy length well above forward's)
            const float angle = 1.5707964f + Unit(r) * 0.05f, turn = Unit(r) * 3.1415927f;
            const float ax[3] = {std::cos(turn), std::sin(turn), Unit(r) * 0.1f};
            const float s = std::sin(angle * 0.5f);
            q[0] = ax[0] * s;
            q[1] = ax[1] * s;
            q[2] = ax[2] * s;
            q[3] = std::cos(angle * 0.5f);
            break;
        }
        case 2: // random axes, unit-ish
            for (float &f : q) f = Unit(r);
            for (float &f : a) f = Unit(r);
            for (float &f : b) f = Unit(r);
            if (r() % 2) a[0] = a[1] = Unit(r) * 0.001f; // forward nearly along z
            break;
        default: // anything but NaNs
            for (float &f : q) f = r() % 2 ? Wild(r) : Unit(r);
            for (float &f : a) f = r() % 3 ? Unit(r) : Wild(r);
            for (float &f : b) f = r() % 3 ? Unit(r) : Wild(r);
            break;
        }
        const float q0[4] = {q[0], q[1], q[2], q[3]}, a0[3] = {a[0], a[1], a[2]}, b0[3] = {b[0], b[1], b[2]};
        float qo[4], ao[3], bo[3], qs[4], as[3], bs[3];
        std::memcpy(qo, q0, 16);
        std::memcpy(qs, q0, 16);
        std::memcpy(ao, a0, 12);
        std::memcpy(as, a0, 12);
        std::memcpy(bo, b0, 12);
        std::memcpy(bs, b0, 12);
        const float want = original(qo, ao, bo);
        const float got = nGZSceneDBAnim::HeadingOf(qs, as, bs);
        ++ctx.cases;
        if (Bits(want) != Bits(got) || std::memcmp(qo, qs, 16) != 0 || std::memcmp(ao, as, 12) != 0 ||
            std::memcmp(bo, bs, 12) != 0 || std::memcmp(qo, q0, 16) != 0 || std::memcmp(ao, a0, 12) != 0 ||
            std::memcmp(bo, b0, 12) != 0)
            ctx.Fail("case %d: q (%08x %08x %08x %08x) a (%08x %08x %08x) b (%08x %08x %08x): original %08x ours %08x",
                     i, Bits(q0[0]), Bits(q0[1]), Bits(q0[2]), Bits(q0[3]), Bits(a0[0]), Bits(a0[1]), Bits(a0[2]),
                     Bits(b0[0]), Bits(b0[1]), Bits(b0[2]), Bits(want), Bits(got));
    }
}
