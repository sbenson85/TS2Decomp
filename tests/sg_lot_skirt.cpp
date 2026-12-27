// Differential tests for nTSSG::cLotSkirt's helpers (lane 261112o, row LT1a1; src/sg/cLotSkirt.h).
//
// LotSkirt_TransformRange (0x2f55f0), LotSkirt_ProjectPositions (0x2f5970), LotSkirt_TransformNormals (0x2f5760): the
// counted range world of tests/sg_geometry_range_fakes.h (shared with tests/ts_nhood_terrain_mesh.cpp: a range of
// iterator fakes, by value here, so the callee releases it; the clones counted) and a vector filled first. The elements
// are mostly small exact floats (quarters in [-16, 16], zero vectors among them: a normal of length 0), else the shared
// world's random words and NaN / infinity patterns; the matrices the same mix plus 0 and 1. 0x2f55f0's usage is
// position, normal, a near miss or a random word; its two workers run for real on each side (the original's under the
// original), and are also called directly. The image's new / delete over 0x824632 / 0x824624. Compared: every iterator
// call in order, the vector's words, every fake.
//
// LotSkirt_Sample (0x2fb310), LotSkirt_AnySampleAtOrBelowLevel (0x2fb930), LotSkirt_DeepWeights (0x2fae90),
// LotSkirt_ShallowWeights (0x2fb440): a 0x13c-byte skirt of random words with: at +8 a vtable whose slot 14 (lot to world)
// logs its arguments and writes drawn integers (near the rectangle and the lot's edges, sometimes nothing); the lot
// terrain +0xe4 null in some Sample seeds (never for the others: see the ORIGINAL-BUG in Sample's caller); the terrain
// +0xf8 an object whose slot 64 logs (x, z) and returns a drawn float through x87; the lot's size (+0xd8 / +0xdc, often a
// multiple of 10 so the edges are hit), the rectangle +0xfc..+0x108 and a heights vector (+0x10c, empty, short or the
// rectangle's size, or null). The level and the position's height are drawn around each other (exact steps, NaN and
// infinities among them). Sample runs for real under the other three on each side. Compared: the call log, the out words
// (set to a sentinel first) and the skirt's words.
//
// LotSkirt_ClearBuffers (0x3bc7e0): 0x70 bytes of random words with begin == end for some of the eight vectors; every
// word compared.
#include "code_patch.h"
#include "difftest.h"
#include "sg_geometry_range_fakes.h"
#include "sg_lot_imposter_display_fakes.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "sg/cLotSkirt.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace lotskirt_test {

using namespace svcfx;
using namespace geomrange_test;
using lotimpdisp_test::GameDelete;
using lotimpdisp_test::GameNew;
using nTSSG::cLotSkirt;

using Vec3 = nGZSceneGraph::cGeometryVector<3>;
using Vec = std::vector<Vec3>;
struct RangePod {
    uint32_t w[3];
};
struct Mat4 {
    uint32_t w[16];
};
struct Mat3 {
    uint32_t w[9];
};

constexpr uint32_t kPosition = 0x5b830781, kNormal = 0x3b83078b;
const uint32_t kSpecial[] = {0x7fc00000u, 0xff800000u, 0x80000000u, 0x7f800000u, 0xffc00001u, 0x00000001u, 0x7f7fffffu};

uint32_t Word(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

// Quarters in [-16, 16] mostly, else a special or random bits.
uint32_t DrawFloat(std::mt19937 &gen, bool unit = false)
{
    const uint32_t d = gen() % 10;
    if (d < 6) return Word(float(int32_t(gen() % 129) - 64) / 4.0f);
    if (d == 6 && unit) return gen() % 2 ? Word(1.0f) : Word(0.0f);
    if (d < 8) return Word(float(int32_t(gen() % 9) - 4));
    if (d == 8) return kSpecial[gen() % std::size(kSpecial)];
    return uint32_t(gen());
}

enum class Mode { Range, Positions, Normals };

void RunTransform(difftest::Context &ctx, Mode mode, uint32_t rva, uint32_t seeds)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    using FnRange = void(__cdecl *)(RangePod, Vec *, uint32_t, const Mat4 *, const Mat3 *);
    using FnPositions = void(__cdecl *)(RangePod, Vec *, Mat4);
    using FnNormals = void(__cdecl *)(RangePod, Vec *, Mat3);
    const FnRange ours0 = reinterpret_cast<FnRange>(&nTSSG::AppendTransformedRange);
    const FnPositions ours1 = reinterpret_cast<FnPositions>(&nTSSG::AppendProjectedPositions);
    const FnNormals ours2 = reinterpret_cast<FnNormals>(&nTSSG::AppendTransformedNormals);
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2246822519u + rva);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        CopyWorld w = DrawCopy(gen, 3);
        if (draw(4)) // mostly exact elements (zero vectors among them)
            for (auto &e : w.elements)
                for (uint32_t &x : e) x = draw(8) ? Word(float(int32_t(draw(65)) - 32) / 4.0f) : 0u;
        Mat4 m4;
        Mat3 m3;
        for (uint32_t &x : m4.w) x = DrawFloat(gen, true);
        for (uint32_t &x : m3.w) x = DrawFloat(gen, true);
        if (draw(4) == 0) { // a plain affine matrix: the last row 0 0 0 1
            m4.w[12] = m4.w[13] = m4.w[14] = Word(0.0f);
            m4.w[15] = Word(1.0f);
        }
        static const uint32_t kUsages[] = {kPosition, kNormal, kPosition, kNormal, kPosition + 1, kNormal ^ 0x80000000u};
        const uint32_t usage = draw(8) ? kUsages[draw(std::size(kUsages))] : uint32_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginCopy(w);
            Vec v;
            v.reserve(w.initialCapacity);
            for (uint32_t i = 0; i < w.initialSize; ++i) {
                Vec3 e;
                std::memcpy(e.v, w.initial[i], 12);
                v.push_back(e);
            }
            const RangePod range{{P(&F(tCursor)), P(&F(tBegin)), P(&F(tEnd))}};
            gCopyVector = reinterpret_cast<const uint32_t *>(&v);
            ctx.Mark(side ? "ours" : "original");
            switch (mode) {
            case Mode::Range:
                (side ? ours0 : ctx.Original<FnRange>(rva))(range, &v, usage, &m4, &m3);
                break;
            case Mode::Positions: (side ? ours1 : ctx.Original<FnPositions>(rva))(range, &v, m4); break;
            case Mode::Normals: (side ? ours2 : ctx.Original<FnNormals>(rva))(range, &v, m3); break;
            }
            gCopyVector = nullptr;
            outcome[side] = EndCopy<3>(range.w, v);
        }
        if (!Same(ctx, outcome[0], outcome[1], "transform", seed)) return;
    }
}

// ---- the skirt world ----
enum : uint32_t { evToWorld = 0x5c00, evHeight };

struct SkirtWorld {
    uint32_t words[0x13c / 4];
    bool noLotTerrain = false;
    int32_t world[25 * 2 + 2][2]; // lot to world answers, by call
    bool silent[25 * 2 + 2];      // the call writes nothing
    uint32_t heights[25 * 2 + 2]; // the terrain's answers, by call
    std::vector<uint32_t> grid;   // the heights vector's words
    bool nullGrid = false;
};
SkirtWorld gSw;
unsigned gToWorldCalls, gHeightCalls;

void __fastcall ToWorld(void *self, void *, int32_t x, int32_t z, int32_t *wx, int32_t *wz)
{
    Ev(evToWorld), Ev(uint32_t(x)), Ev(uint32_t(z));
    Ev(uint32_t(*wx)), Ev(uint32_t(*wz)); // the caller's zeros
    (void)self;
    const unsigned k = gToWorldCalls++ % std::size(gSw.world);
    if (gSw.silent[k]) return;
    *wx = gSw.world[k][0];
    *wz = gSw.world[k][1];
}
float __fastcall TerrainHeight(void *, void *, int32_t x, int32_t z)
{
    Ev(evHeight), Ev(uint32_t(x)), Ev(uint32_t(z));
    float f;
    std::memcpy(&f, &gSw.heights[gHeightCalls++ % std::size(gSw.heights)], 4);
    return f;
}

void *gSkirtVt[17];
void *gTerrainVt[65];
struct VtObject {
    void *const *vt;
};
VtObject gTerrain{gTerrainVt};
alignas(16) uint8_t gSkirt[0x13c + 0x10];
uint8_t gLotTerrain[16];

SkirtWorld DrawSkirt(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    SkirtWorld w;
    for (uint32_t &x : w.words) x = uint32_t(gen());
    auto set = [&](uint32_t offset, uint32_t value) { w.words[offset / 4] = value; };
    const int32_t width = draw(3) ? int32_t(10 * (1 + draw(6))) : int32_t(draw(70)) - 5;
    const int32_t depth = draw(3) ? int32_t(10 * (1 + draw(6))) : int32_t(draw(70)) - 5;
    set(0xd8, uint32_t(width)), set(0xdc, uint32_t(depth));
    const int32_t minX = int32_t(draw(9)) - 4, minZ = int32_t(draw(9)) - 4;
    const int32_t maxX = minX + int32_t(draw(9)) - 1, maxZ = minZ + int32_t(draw(9)) - 1;
    set(0xfc, uint32_t(minX)), set(0x100, uint32_t(minZ)), set(0x104, uint32_t(maxX)), set(0x108, uint32_t(maxZ));
    const int32_t cells = (maxX - minX + 1) * (maxZ - minZ + 1);
    const uint32_t shortBy = draw(4) ? 0 : draw(3);
    const uint32_t gridSize = draw(4) == 0 ? draw(6) : cells > int32_t(shortBy) ? uint32_t(cells) - shortBy : 0;
    w.nullGrid = gridSize == 0 && draw(2);
    // The level and the heights around each other.
    const float level = float(int32_t(draw(41)) - 20) / 2.0f;
    set(0xe0, draw(12) ? Word(level) : kSpecial[draw(std::size(kSpecial))]);
    // A quarter of the worlds lift every height above the level, so no sample is at or below it (the weights' "not near
    // the level" branch at short distances).
    const float lift = draw(4) == 0 ? 4.5f : 0.0f;
    auto height = [&]() -> uint32_t {
        if (draw(10) == 0) return kSpecial[draw(std::size(kSpecial))];
        return Word(level + lift + float(int32_t(draw(17)) - 8) / 2.0f);
    };
    for (uint32_t i = 0; i < gridSize; ++i) w.grid.push_back(height());
    for (uint32_t &h : w.heights) h = height();
    for (unsigned k = 0; k < std::size(w.world); ++k) {
        w.silent[k] = draw(12) == 0;
        // Near the rectangle mostly; on the lot's edges (scaled by 10) sometimes; anywhere rarely.
        const uint32_t d = draw(8);
        if (d < 5) {
            w.world[k][0] = minX + int32_t(draw(13)) - 3;
            w.world[k][1] = minZ + int32_t(draw(13)) - 3;
        } else if (d < 7) {
            static const int32_t kEdge[] = {0, 1, -1};
            w.world[k][0] = draw(2) ? width / 10 : kEdge[draw(3)];
            w.world[k][1] = draw(2) ? depth / 10 : kEdge[draw(3)];
            if (draw(2)) std::swap(w.world[k][0], w.world[k][1]);
        } else {
            w.world[k][0] = int32_t(gen()) >> draw(32);
            w.world[k][1] = int32_t(gen()) >> draw(32);
        }
    }
    return w;
}

// Installs gSw into the skirt and the tables; the out words set to the sentinel.
void BeginSkirt(const SkirtWorld &w, bool allowNoLotTerrain)
{
    ResetAll();
    gEv.reserve(1 << 10);
    gSw = w;
    gToWorldCalls = gHeightCalls = 0;
    std::memcpy(gSkirt, w.words, sizeof w.words);
    std::memset(gSkirt + 0x13c, 0x5e, 0x10);
    gSkirtVt[14] = reinterpret_cast<void *>(&ToWorld);
    gTerrainVt[64] = reinterpret_cast<void *>(&TerrainHeight);
    auto put = [](uint32_t offset, uint32_t value) { std::memcpy(gSkirt + offset, &value, 4); };
    put(8, P(gSkirtVt));
    put(0xe4, allowNoLotTerrain && w.noLotTerrain ? 0u : P(gLotTerrain));
    put(0xf8, P(&gTerrain));
    const uint32_t begin = gSw.nullGrid ? 0u : P(gSw.grid.data());
    put(0x10c, begin), put(0x110, begin + uint32_t(gSw.grid.size()) * 4), put(0x114, begin + uint32_t(gSw.grid.size()) * 4);
}

Blob EndSkirt(const uint32_t *out, unsigned outWords, uint32_t result)
{
    Blob b = lotimpdisp_test::Take(result);
    for (unsigned i = 0; i < outWords; ++i) b.push_back(out[i]);
    b.push_back(gToWorldCalls), b.push_back(gHeightCalls);
    for (unsigned i = 0; i < (0x13c + 0x10) / 4; ++i) {
        uint32_t x;
        std::memcpy(&x, gSkirt + i * 4, 4);
        b.push_back(i == 2 || i == 0xe4 / 4 || i == 0xf8 / 4 || (i >= 0x10c / 4 && i <= 0x114 / 4) ? 0u : x);
    }
    return b;
}

cLotSkirt *Skirt() { return reinterpret_cast<cLotSkirt *>(gSkirt); }

// Runs `call(side, out)` on both sides of each seed's world; `result` is what it returns (masked by the caller).
template <class Call>
void RunSkirt(difftest::Context &ctx, uint32_t rva, uint32_t seeds, bool allowNoLotTerrain, unsigned outWords, Call call)
{
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        SkirtWorld w = DrawSkirt(gen);
        w.noLotTerrain = gen() % 6 == 0;
        // The arguments the call draws come after the world.
        const uint32_t argSeed = uint32_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSkirt(w, allowNoLotTerrain);
            std::mt19937 args(argSeed);
            uint32_t out[3] = {0x5e5e5e5eu, 0x5e5e5e5eu, 0x5e5e5e5eu};
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result = call(side, args, out);
            outcome[side] = EndSkirt(out, outWords, result);
        }
        if (!Same(ctx, outcome[0], outcome[1], "skirt", seed)) return;
    }
}

// A lot coordinate pair: small, near the drawn rectangle's corner, or anything.
void DrawPoint(std::mt19937 &args, int32_t &x, int32_t &z)
{
    if (args() % 8) {
        x = int32_t(args() % 17) - 8;
        z = int32_t(args() % 17) - 8;
    } else {
        x = int32_t(args());
        z = int32_t(args());
    }
}

// A position whose height is around the level (its x and y are random words: unread).
cLotSkirt::Position DrawPosition(std::mt19937 &args)
{
    float level;
    std::memcpy(&level, gSkirt + 0xe0, 4);
    cLotSkirt::Position p;
    uint32_t xw = uint32_t(args()), yw = uint32_t(args());
    std::memcpy(&p.x, &xw, 4);
    std::memcpy(&p.y, &yw, 4);
    const uint32_t d = args() % 12;
    if (d < 9) p.z = level + float(int32_t(args() % 97) - 48) / 2.0f;
    else if (d < 11) p.z = level - 20.0f + float(int32_t(args() % 41)) / 2.0f;
    else std::memcpy(&p.z, &kSpecial[args() % std::size(kSpecial)], 4);
    return p;
}

} // namespace lotskirt_test

using namespace lotskirt_test;

DIFF_TEST(LotSkirt_TransformRange, 0x2f55f0)
{
    RunTransform(ctx, Mode::Range, 0x2f55f0, 4000);
}

DIFF_TEST(LotSkirt_ProjectPositions, 0x2f5970)
{
    RunTransform(ctx, Mode::Positions, 0x2f5970, 3000);
}

DIFF_TEST(LotSkirt_TransformNormals, 0x2f5760)
{
    RunTransform(ctx, Mode::Normals, 0x2f5760, 3000);
}

DIFF_TEST(LotSkirt_Sample, 0x2fb310)
{
    using Fn = void(__thiscall *)(void *, int32_t, int32_t, float *);
    const Fn original = ctx.Original<Fn>(0x2fb310);
    RunSkirt(ctx, 0x2fb310, 6000, true, 3, [&](int side, std::mt19937 &args, uint32_t *out) -> uint32_t {
        int32_t x, z;
        DrawPoint(args, x, z);
        float *o = reinterpret_cast<float *>(out);
        if (side == 0) original(gSkirt, x, z, o);
        else Skirt()->Sample(x, z, o);
        return 0;
    });
}

DIFF_TEST(LotSkirt_AnySampleAtOrBelowLevel, 0x2fb930)
{
    using Fn = uint32_t(__thiscall *)(void *, int32_t, int32_t);
    const Fn original = ctx.Original<Fn>(0x2fb930);
    RunSkirt(ctx, 0x2fb930, 4000, false, 0, [&](int side, std::mt19937 &args, uint32_t *) -> uint32_t {
        int32_t x, z;
        DrawPoint(args, x, z);
        if (side == 0) return original(gSkirt, x, z) & 0xff;
        return Skirt()->AnySampleAtOrBelowLevel(x, z) ? 1u : 0u;
    });
}

DIFF_TEST(LotSkirt_DeepWeights, 0x2fae90)
{
    using Fn = void(__thiscall *)(void *, cLotSkirt::Position, float *, int32_t, int32_t);
    const Fn original = ctx.Original<Fn>(0x2fae90);
    RunSkirt(ctx, 0x2fae90, 4000, false, 2, [&](int side, std::mt19937 &args, uint32_t *out) -> uint32_t {
        int32_t x, z;
        DrawPoint(args, x, z);
        const cLotSkirt::Position p = DrawPosition(args);
        float *o = reinterpret_cast<float *>(out);
        if (side == 0) original(gSkirt, p, o, x, z);
        else Skirt()->DeepWeights(p, o, x, z);
        return 0;
    });
}

DIFF_TEST(LotSkirt_ShallowWeights, 0x2fb440)
{
    using Fn = void(__thiscall *)(void *, cLotSkirt::Position, float *, int32_t, int32_t);
    const Fn original = ctx.Original<Fn>(0x2fb440);
    RunSkirt(ctx, 0x2fb440, 4000, false, 2, [&](int side, std::mt19937 &args, uint32_t *out) -> uint32_t {
        int32_t x, z;
        DrawPoint(args, x, z);
        const cLotSkirt::Position p = DrawPosition(args);
        float *o = reinterpret_cast<float *>(out);
        if (side == 0) original(gSkirt, p, o, x, z);
        else Skirt()->ShallowWeights(p, o, x, z);
        return 0;
    });
}

DIFF_TEST(LotSkirt_ClearBuffers, 0x3bc7e0)
{
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x3bc7e0);
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 40503u + 0x3bc7e0u);
        uint32_t words[0x70 / 4];
        for (uint32_t &x : words) x = uint32_t(gen());
        for (unsigned v = 0; v < 8; ++v) {
            if (gen() % 3 == 0) words[v * 3 + 1] = words[v * 3];               // empty already
            if (gen() % 5 == 0) words[v * 3 + 2] = words[v * 3 + 1];           // full
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            uint32_t buffer[std::size(words)];
            std::memcpy(buffer, words, sizeof words);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(buffer);
            else reinterpret_cast<nTSSG::LotGeometryBuffers *>(buffer)->Clear();
            outcome[side].assign(buffer, buffer + std::size(buffer));
        }
        if (!Same(ctx, outcome[0], outcome[1], "clear", seed)) return;
    }
}
