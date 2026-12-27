// nTSSG::cLotSkirt's edges and mesh (lane 261112q, row LT1a3; src/sg/cLotSkirtEdges.cpp).
//
// LotSkirt_LotGridOrigin (0x2fb9b0): a lot fake whose slot 23 answers the orientation in its low byte (0-3, 4, 0x80,
// 0xff, with random upper bytes the original ignores), slot 4 the size object, whose slot 5 writes (a, b), and slot 10
// writing (x, z); the words are small, random or at the int32 limits (the sums wrap). Every call is logged in order
// with the outs' distinctness; the out buffer is four sentinel words, all compared, with every fake's count.
//
// LotSkirt_RotateLotPoint (0x2fc280): the orientation passed as a dword with random upper bytes (the original reads
// the byte), the four ints small, random or at the limits; the out buffer as above.
//
// LotSkirt_DepthWeights (0x2fb4c0): the level (+0xe0) and the position's three words from small exact values, values
// at and around the range (level - height 15, 15 +- an ulp, 0, -0 from 0 - 0 and -0 - 0), NaN payloads, infinities,
// the largest finite and denormals; x and z random; the out buffer four sentinel words, and the whole skirt block,
// compared.
#include "difftest.h"
#include "ts_services_fixture.h"

#include "sg/cLotSkirt.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

namespace lotskirtedges_test {

using namespace svcfx;
using nTSSG::cLotSkirt;

const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff800123u, 0x7fbfffffu, 0xff800000u,
                             0x7f800000u, 0x80000000u, 0x00000000u, 0x00000001u, 0x80000001u, 0x7f7fffffu,
                             0xff7fffffu, 0x00800000u};

uint32_t Word(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
float Float(uint32_t w)
{
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

int32_t DrawInt(std::mt19937 &gen)
{
    switch (gen() % 6) {
    case 0: return int32_t(gen());
    case 1: return gen() % 2 ? INT32_MAX - int32_t(gen() % 4) : INT32_MIN + int32_t(gen() % 4);
    default: return int32_t(gen() % 129) - 64;
    }
}
uint32_t DrawOrientation(std::mt19937 &gen)
{
    static const uint32_t kLow[] = {0, 1, 2, 3, 0, 1, 2, 3, 4, 5, 0x80, 0xff};
    const uint32_t low = kLow[gen() % std::size(kLow)];
    return gen() % 2 ? low : (uint32_t(gen()) & 0xffffff00u) | low;
}

// ---- LotGridOrigin (0x2fb9b0) ----
namespace origin {

enum : unsigned { kLot, kSizes };
constexpr uint32_t evOuts = 0x7a540001u;

struct World {
    int32_t a, b, x, z;
};
World gW;

uint32_t Sizes(Obj *, uint32_t *args) // slot 5 (a *, b *)
{
    Ev(evOuts), Ev(args[0] != args[1]);
    *reinterpret_cast<int32_t *>(uintptr_t(args[0])) = gW.a;
    *reinterpret_cast<int32_t *>(uintptr_t(args[1])) = gW.b;
    return 0;
}
uint32_t Position(Obj *, uint32_t *args) // slot 10 (x *, z *)
{
    Ev(evOuts), Ev(args[0] != args[1]);
    *reinterpret_cast<int32_t *>(uintptr_t(args[0])) = gW.x;
    *reinterpret_cast<int32_t *>(uintptr_t(args[1])) = gW.z;
    return 0;
}

using Fn = void(__cdecl *)(int32_t *, void *);

DIFF_TEST(LotSkirt_LotGridOrigin, 0x2fb9b0)
{
    const Fn ours = &nTSSG::LotGridOrigin;
    const Fn original = ctx.Original<Fn>(0x2fb9b0);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fb9b0u);
        gW = {DrawInt(gen), DrawInt(gen), DrawInt(gen), DrawInt(gen)};
        const uint32_t orientation = DrawOrientation(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            F(kLot).Set(23, 0, orientation);
            F(kLot).Set(4, 0, P(&F(kSizes)));
            F(kLot).Set(10, "xx", 0u, &Position);
            F(kSizes).Set(5, "xx", 0u, &Sizes);
            int32_t out[4] = {0x5e5e5e5e, 0x5e5e5e5f, 0x5e5e5e60, 0x5e5e5e61};
            ctx.Mark(side ? "ours" : "original");
            (side ? ours : original)(out + 1, &F(kLot));
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xeeee);
            CaptureFakes(b);
            for (const int32_t w : out) b.push_back(uint32_t(w));
        }
        if (!Same(ctx, outcome[0], outcome[1], "grid origin", seed)) return;
    }
}

} // namespace origin

// ---- RotateLotPoint (0x2fc280) ----
using RotateFn = void(__cdecl *)(uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t *);

DIFF_TEST(LotSkirt_RotateLotPoint, 0x2fc280)
{
    const RotateFn ours = reinterpret_cast<RotateFn>(&nTSSG::RotateLotPoint);
    const RotateFn original = ctx.Original<RotateFn>(0x2fc280);
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fc280u);
        const uint32_t orientation = DrawOrientation(gen);
        const int32_t x = DrawInt(gen), z = DrawInt(gen), ox = DrawInt(gen), oz = DrawInt(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            int32_t out[4] = {0x5e5e5e5e, 0x5e5e5e5f, 0x5e5e5e60, 0x5e5e5e61};
            ctx.Mark(side ? "ours" : "original");
            (side ? ours : original)(orientation, x, z, ox, oz, out + 1);
            for (const int32_t w : out) outcome[side].push_back(uint32_t(w));
        }
        if (!Same(ctx, outcome[0], outcome[1], "rotate", seed)) return;
    }
}

// ---- DepthWeights (0x2fb4c0) ----
alignas(16) uint8_t gSkirt[0x13c];

uint32_t DrawFloat(std::mt19937 &gen)
{
    const uint32_t d = gen() % 12;
    if (d < 6) return Word(float(int32_t(gen() % 161) - 80) / 4.0f);
    if (d < 8) return kSpecial[gen() % std::size(kSpecial)];
    if (d < 9) return uint32_t(gen());
    return Word(float(int32_t(gen() % 41) - 20));
}

using DepthFn = void(__thiscall *)(void *, cLotSkirt::Position, float *, int32_t, int32_t);

DIFF_TEST(LotSkirt_DepthWeights, 0x2fb4c0)
{
    const DepthFn original = ctx.Original<DepthFn>(0x2fb4c0);
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fb4c0u);
        uint32_t level = DrawFloat(gen);
        uint32_t p[3] = {DrawFloat(gen), DrawFloat(gen), DrawFloat(gen)};
        switch (gen() % 6) { // depths at the range's ends
        case 0: { // level - height exactly 15, or one ulp either side of it
            const float h = float(int32_t(gen() % 41) - 20);
            level = Word(h + 15.0f);
            p[2] = Word(h);
            if (gen() % 2) level += gen() % 2 ? 1 : uint32_t(-1);
            break;
        }
        case 1: // 0 or -0
            level = gen() % 2 ? 0x80000000u : 0u;
            p[2] = gen() % 2 ? 0x80000000u : 0u;
            break;
        case 2: p[2] = level; break;
        default: break;
        }
        const int32_t x = int32_t(gen()), z = int32_t(gen());
        std::vector<uint8_t> before(sizeof gSkirt);
        for (auto &byte : before) byte = uint8_t(gen());
        std::memcpy(before.data() + 0xe0, &level, 4);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            uint32_t out[4] = {0x5e5e5e5eu, 0x5e5e5e5fu, 0x5e5e5e60u, 0x5e5e5e61u};
            cLotSkirt::Position position{Float(p[0]), Float(p[1]), Float(p[2])};
            float *const target = reinterpret_cast<float *>(out + 1);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(gSkirt, position, target, x, z);
            else reinterpret_cast<cLotSkirt *>(gSkirt)->DepthWeights(position, target, x, z);
            Blob &b = outcome[side];
            b.assign(out, out + 4);
            const auto *w = reinterpret_cast<const uint32_t *>(gSkirt);
            b.insert(b.end(), w, w + sizeof gSkirt / 4);
        }
        if (!Same(ctx, outcome[0], outcome[1], "depth weights", seed)) return;
    }
}

} // namespace lotskirtedges_test
