// Differential test for nGZCompGeom::LookMatrix 0x1a50c0 (lane 261127d, src/compgeom/LookMatrix.cpp): the 3x3 rotation
// looking along a direction with an up vector, through its hook table replacement against the original at its RVA. The
// nine output floats and the guard floats around them are compared bit for bit, with the returned pointer; the inputs
// must stay as they were.
//
// Inputs: random vectors of small integers, decimals, wide exponents, denormals, zeros, infinities and NaNs (up to two
// NaNs per case, of different payloads and signs: SSE keeps the first operand's, so this checks the image's operand
// order); ups along or against the direction with a small perturbation (the replacement branch); the boundary of that
// branch, |up . direction| exactly 0.999f and one ulp either side (direction a unit axis, up {c, s, 0} with c*c + s*s
// exactly 1 in float, so the normalised up is the given one); and the largest-component choice's ties (|y| = |x|,
// |z| = max(|x|, |y|)), zero vectors and axis directions.
//
// The x87 dot (Dot87, ours 0x18fbf0) rounds by the precision control: the cases run at the harness's 53-bit and again at
// the game's 24-bit.
#include "compgeom/CompGeom.h"
#include "difftest.h"
#include "hook/hooks.h"

#include <cmath>
#include <cstring>
#include <random>

namespace {

using nGZCompGeom::Vec3;
using Fn = float *(__cdecl *)(float *, const Vec3 *, const Vec3 *);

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
    0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x00000001, 0x80000001, 0x007fffff, 0x00800000,
    0x7f7fffff, 0xff7fffff, 0x7f800000, 0xff800000, 0x3f000000, 0x3f7fbe77, 0x1e3ce508, 0x5f7fffff,
};

float Num(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0:
    case 1:
    case 2: return float(int(rng() % 9) - 4);
    case 3:
    case 4:
    case 5: return float(int(rng() % 20001) - 10000) / 100.0f;
    case 6: return Float((rng() & 0x80000000u) | ((96 + rng() % 64) << 23) | (rng() & 0x7fffff));
    case 7: return Float(kEdges[rng() % std::size(kEdges)]);
    case 8: {
        const float f = Float(rng());
        return std::isnan(f) ? 2.5f : f;
    }
    default: return Float(rng() & 0x807fffffu); // denormal
    }
}

float NaN(std::mt19937 &rng)
{
    return Float((rng() & 0x80000000u) | 0x7f800000u | (rng() % 4 ? 0x00400000u : 0) | (1 + rng() % 0x3ffffe));
}

// The branch boundary: direction a (signed) unit axis, up {c, s, 0} rotated onto the same axes, where c is 0.999f or
// one ulp either side and c*c + s*s is exactly 1 in float (so the up's scale is exactly 1 and up . direction is +-c).
bool Boundary(Vec3 &direction, Vec3 &up, std::mt19937 &rng)
{
    const uint32_t c0 = Bits(0.999f);
    const float c = Float(c0 + uint32_t(int(rng() % 3) - 1));
    float s = static_cast<float>(std::sqrt(1.0 - double(c) * double(c)));
    for (int tries = 0; c * c + s * s != 1.0f && tries < 8; ++tries) s = Float(Bits(s) + 1);
    if (c * c + s * s != 1.0f) return false;
    const float sign = rng() % 2 ? 1.0f : -1.0f;
    float d[3] = {0, 0, 0}, u[3] = {0, 0, 0};
    const unsigned axis = rng() % 3, other = (axis + 1 + rng() % 2) % 3;
    d[axis] = rng() % 2 ? 1.0f : -1.0f;
    u[axis] = sign * c * d[axis];
    u[other] = rng() % 2 ? s : -s;
    direction = {d[0], d[1], d[2]};
    up = {u[0], u[1], u[2]};
    return true;
}

void Fill(Vec3 &direction, Vec3 &up, std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0:
        if (Boundary(direction, up, rng)) return;
        [[fallthrough]];
    case 1: { // up along or against the direction, a little off
        direction = {Num(rng), Num(rng), Num(rng)};
        const float k = rng() % 2 ? float(1 + rng() % 5) : -float(1 + rng() % 5);
        const float e = float(int(rng() % 201) - 100) / float(1u << (8 + rng() % 16));
        up = {direction.x * k + e, direction.y * k, direction.z * k - e};
        return;
    }
    case 2: { // ties of the largest component (and zeros), up parallel or not
        static const float kTies[][3] = {{1, 1, 0},  {1, -1, 0}, {1, 1, 1},  {-1, 1, -1}, {0, 0, 1}, {1, 0, 1},
                                         {0, 1, 1},  {0, 0, 0},  {1, 0, 0},  {0, -1, 0},  {2, 2, 1}, {1, 2, 2},
                                         {3, 0, -3}, {0, 3, -3}, {1, 1, -1}, {-2, -2, -2}};
        const float *t = kTies[rng() % std::size(kTies)];
        const float m = float(1 + rng() % 4) / 2.0f;
        direction = {t[0] * m, t[1] * m, t[2] * m};
        up = rng() % 2 ? Vec3{direction.x, direction.y, direction.z} : Vec3{Num(rng), Num(rng), Num(rng)};
        if (rng() % 3 == 0) up = {-up.x, -up.y, -up.z};
        return;
    }
    case 3: // the camera's: up +z
        direction = {Num(rng), Num(rng), Num(rng)};
        up = {0.0f, 0.0f, 1.0f};
        return;
    default:
        direction = {Num(rng), Num(rng), Num(rng)};
        up = {Num(rng), Num(rng), Num(rng)};
        return;
    }
}

constexpr unsigned kCases = 40000;

struct alignas(16) Buf {
    float f[16]; // the matrix at f[3..11]
    Vec3 direction, up;
};

void Run(difftest::Context &ctx, const char *name, std::mt19937 &rng)
{
    const HookSpec *h = nullptr;
    for (const HookSpec *s : RegisteredHooks())
        if (s->rva == 0x1a50c0) h = s;
    if (!h) {
        ctx.Fail("no hook at 0x1a50c0");
        return;
    }
    const Fn fn[2] = {ctx.Original<Fn>(0x1a50c0), reinterpret_cast<Fn>(h->replacement)};
    unsigned failures = 0;
    for (unsigned i = 0; i < kCases && failures < 5; ++i) {
        Buf b[2];
        std::memset(&b[0], 0x5c, sizeof(Buf));
        Fill(b[0].direction, b[0].up, rng);
        if (rng() % 3 == 0) {
            float *const at[] = {&b[0].direction.x, &b[0].direction.y, &b[0].direction.z,
                                 &b[0].up.x,        &b[0].up.y,        &b[0].up.z};
            const unsigned n = rng() % 3;
            for (unsigned k = 0; k < n; ++k) *at[rng() % 6] = NaN(rng);
        }
        std::memcpy(&b[1], &b[0], sizeof(Buf));
        float *ret[2];
        for (unsigned s = 0; s < 2; ++s) ret[s] = fn[s](&b[s].f[3], &b[s].direction, &b[s].up);
        ++ctx.cases;
        if (ret[0] != &b[0].f[3] || ret[1] != &b[1].f[3]) {
            ctx.Fail("%s case %u: returned %p / %p", name, i, static_cast<void *>(ret[0]), static_cast<void *>(ret[1]));
            ++failures;
        } else if (std::memcmp(&b[0], &b[1], sizeof(Buf)) != 0) {
            const float *p0 = reinterpret_cast<const float *>(&b[0]), *p1 = reinterpret_cast<const float *>(&b[1]);
            unsigned first = 0;
            while (first < sizeof(Buf) / 4 && Bits(p0[first]) == Bits(p1[first])) ++first;
            ctx.Fail("%s case %u: differs at float %u (%08x / %08x); direction %08x %08x %08x up %08x %08x %08x", name,
                     i, first, Bits(p0[first]), Bits(p1[first]), Bits(b[0].direction.x), Bits(b[0].direction.y),
                     Bits(b[0].direction.z), Bits(b[0].up.x), Bits(b[0].up.y), Bits(b[0].up.z));
            ++failures;
        }
    }
}

} // namespace

DIFF_TEST(CompGeom_LookMatrix, 0x1a50c0)
{
    std::mt19937 rng(0x1a50c0);
    Run(ctx, "LookMatrix", rng);
    difftest::X87Precision single(difftest::X87Pc::Bits24);
    Run(ctx, "LookMatrix at 24-bit", rng);
}
