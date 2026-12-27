// Differential tests for the diagonal roofs (lane 261116h, row LT3h; src/world/cBaseDiagonalRoof.{h,cpp}):
// nTSWorld::cBaseDiagonalRoof's slots, the diagonal gable's slot 6, the shared bodies (shared_vf_7fd240, 7f8030,
// 3ec410) and the helpers 0x7fe630 / 0x7f7fd0. The fixture is tests/world_diagonal_roof_fixture.h (namespace diagroof):
// both sides on 0xd8-byte objects with the same bytes, a copy of the gable's vtable 0xe03e30 with slots 14 and 20 logging
// fakes, the vertex counts fakes. The original runs at its RVA, ours through our members on the other object. Each test's
// body is a function in diagroof (the roof fixture's own names stay outside it).
#include "roof_type_code.h"
#include "world_diagonal_roof_fixture.h"
#include "world_pagoda_settings.h" // the pagoda builder's settings world (slot 6, type 0x14)

#include "free_recorder.h"
#include "code_patch.h"
#include "vt_pairs.h"

#include <new>

namespace diagroof {

using nTSWorld::cDiagonalGableRoofType;
using nTSWorld::cDiagonalHalfGableRoofType;
using nTSWorld::RoofPointInQuad;

constexpr uint32_t kMinusMax = 0xff7fffffu; // -FLT_MAX: the bounds tests' answer

// The original's float closeness (as src), to sort cases into paths.
int32_t Ordered(float v)
{
    const uint32_t bits = Bits(v), sign = bits >> 31;
    return static_cast<int32_t>((((0u - sign) >> 1) ^ bits) + sign);
}
bool Close(int32_t d) { return ((d >> 26 ^ d) & ~31) == 0; }

// ---- 0x7fe630: the point in a quad ----

void TestPointInQuad(difftest::Context &ctx)
{
    std::mt19937 rng(0x4c543801);
    auto orig = ctx.Original<bool(__stdcall *)(float, float, const float *)>(0x7fe630);
    int paths[7] = {};
    for (int i = 0; i < 160000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        float q[8];
        if (rng() % 5 == 0) {
            for (float &v : q) v = rng() % 3 == 0 ? RandomCoordinate(rng) : static_cast<float>(rng() % 17) * 0.5f;
        } else {
            float c[8];
            RandomDiamond(rng, c);
            if (rng() % 2) std::memcpy(q, c, sizeof q);
            else QuadAround(rng, c, q, rng() % 2 ? 0.01f : static_cast<float>(rng() % 5) * 0.5f);
        }
        float x, y;
        PointNear(rng, q, x, y);
        const bool o = orig(x, y, q);
        const bool u = RoofPointInQuad(x, y, q);
        ++ctx.cases;
        if (o != u)
            ctx.Fail("quad %08x %08x %08x %08x %08x %08x %08x %08x point %08x %08x: original %d, ours %d", Bits(q[0]), Bits(q[1]),
                     Bits(q[2]), Bits(q[3]), Bits(q[4]), Bits(q[5]), Bits(q[6]), Bits(q[7]), Bits(x), Bits(y), o, u);
        // The path, from the same sides in doubles; and whether any side was exactly zero (a point on an edge's line).
        const double s0 = double(q[5] - q[1]) * (x - q[0]) - double(q[4] - q[0]) * (y - q[1]);
        double s1, s2;
        int base;
        if (s0 > 0) {
            s1 = double(q[3] - q[1]) * (x - q[2]) - double(q[2] - q[0]) * (y - q[3]);
            s2 = double(q[5] - q[3]) * (x - q[2]) - double(q[4] - q[2]) * (y - q[3]);
            base = 0;
        } else {
            s1 = double(q[7] - q[5]) * (x - q[6]) - double(q[6] - q[4]) * (y - q[7]);
            s2 = double(q[1] - q[7]) * (x - q[6]) - double(q[0] - q[6]) * (y - q[7]);
            base = 3;
        }
        ++paths[base + (s1 > 0 ? 0 : s2 > 0 ? 1 : 2)];
        if (s0 == 0 || (!(s1 > 0) && s2 == 0) || s1 == 0) ++paths[6];
    }
    CheckCounts(ctx, "PointInQuad", paths, 7);
}

// ---- slots 15, 16, 17: the quads' tests ----

void TestQuadSlots(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543802);
    using Fn = bool(__thiscall *)(void *, float, float);
    const Fn origs[3] = {ctx.Original<Fn>(0x7fc9b0), ctx.Original<Fn>(0x7fcb30), ctx.Original<Fn>(0x7fcbf0)};
    auto inQuad = ctx.Original<bool(__stdcall *)(float, float, const float *)>(0x7fe630);
    int paths[7] = {};
    for (int i = 0; i < 90000; ++i) {
        difftest::X87Precision pc(i & 4 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = i % 3;
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        const int quad = which == 0 ? 1 : which == 1 ? 2 : static_cast<int>(rng() % 2);
        float x, y;
        PointNear(rng, o[0].Quad(quad), x, y);
        bool r[2];
        const Run a = Logged(o[0].raw, [&] { r[0] = origs[which](o[0].raw, x, y); });
        const Run b = Logged(o[1].raw, [&] {
            cBaseDiagonalRoof *t = o[1].Ours();
            r[1] = which == 0 ? t->cBaseDiagonalRoof::ContainsVertex(x, y) : which == 1 ? t->cBaseDiagonalRoof::NearCorners(x, y) : t->cBaseDiagonalRoof::IsOverEaves(x, y);
        });
        ++ctx.cases;
        if (r[0] != r[1] || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("vf%d point %08x %08x: original %d (%d calls), ours %d (%d calls)", 15 + which, Bits(x), Bits(y), r[0], a.count,
                     r[1], b.count);
        if (which < 2) ++paths[which * 2 + r[0]];
        else ++paths[inQuad(x, y, o[0].Quad(0)) ? 4 : r[0] ? 5 : 6];
    }
    CheckCounts(ctx, "quad slots", paths, 7);
}

// ---- 0x7f7fd0: to the diagonal axes ----

void TestToDiagonal(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543803);
    auto orig = ctx.Original<float *(__thiscall *)(void *, float, float, float *, float *)>(0x7f7fd0);
    int paths[2] = {};
    for (int i = 0; i < 40000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        float x, y;
        if (rng() % 2) PointOnGrid(rng, o[0].Corners(), x, y);
        else PointNear(rng, o[0].Quad(1), x, y);
        float uv[2][2];
        uv[0][0] = uv[1][0] = FromBits(rng());
        uv[0][1] = uv[1][1] = FromBits(rng());
        // The original leaves v in eax, which no caller reads: ours returns nothing.
        orig(o[0].raw, x, y, &uv[0][0], &uv[0][1]);
        o[1].Ours()->ToDiagonal(x, y, &uv[1][0], &uv[1][1]);
        ++ctx.cases;
        if (Bits(uv[0][0]) != Bits(uv[1][0]) || Bits(uv[0][1]) != Bits(uv[1][1]) ||
            std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("point %08x %08x: original %08x %08x, ours %08x %08x", Bits(x), Bits(y), Bits(uv[0][0]), Bits(uv[0][1]),
                     Bits(uv[1][0]), Bits(uv[1][1]));
        ++paths[uv[0][0] != uv[0][0] || uv[0][1] != uv[0][1]];
    }
    CheckCounts(ctx, "ToDiagonal", paths, 2);
}

// ---- slots 9 and 10, and the scene graph's 0x3ec410 ----

// The margin's test: 0 none near zero, 1 half a cell, 2 no test.
int MarginKind(float margin)
{
    if (Close(Ordered(margin))) return 0;
    return Close(Ordered(margin) - 0x3f000000) ? 1 : 2;
}

// The triangle slot 9 picks (1 to 4), from the point's diagonal coordinates in doubles and the cell's parity.
int Triangle(const float *corner1, float x, float y, bool odd)
{
    const double dx = double(x) - corner1[0], dy = double(y) - corner1[1];
    double fu = 0.5 * (dx + dy), fv = 0.5 * (dy - dx);
    fu -= std::floor(fu);
    fv -= std::floor(fv);
    if (fu >= 0.5) fu -= 0.5;
    if (fv >= 0.5) fv -= 0.5;
    if (!odd) return fv >= fu ? 1 : 2;
    return fu + fv <= 0.5 ? 3 : 4;
}

void TestHeights(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543804);
    using Fn = float(__thiscall *)(void *, float, float, float);
    const Fn orig9 = ctx.Original<Fn>(0x7fb6d0), orig10 = ctx.Original<Fn>(0x7f7cb0);
    auto origSG = ctx.Original<float(__thiscall *)(void *, float, float)>(0x3ec410);
    int paths9[5] = {}, paths10[2] = {}, pathsSG[2] = {}, margins[3][2] = {};
    for (int i = 0; i < 150000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int kind = (i >> 1) % 3; // 0 slot 9, 1 slot 10, 2 the scene graph's
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        for (float &h : gVertexHeights) h = RandomHeight(rng);
        if (rng() % 6 == 0) gVertexHeights[1] = gVertexHeights[2] = gVertexHeights[3] = gVertexHeights[0];
        const float margin = kind == 2 ? 0.0f : RandomMargin(rng);
        float x, y;
        switch (rng() % 4) {
        case 0: PointNear(rng, o[0].Quad(1), x, y); break;
        case 1: PointNear(rng, o[0].Corners(), x, y); break;
        default: PointOnGrid(rng, o[0].Corners(), x, y); break;
        }
        float r[2];
        const Run a = Logged(o[0].raw, [&] {
            r[0] = kind == 2 ? origSG(o[0].raw - 0x14, x, y) : (kind ? orig10 : orig9)(o[0].raw, x, y, margin);
        });
        const Run b = Logged(o[1].raw, [&] {
            if (kind == 2) r[1] = nTSSG::DiagonalRoofHeightAt(*o[1].Ours(), x, y);
            else if (kind == 1) r[1] = o[1].Ours()->cBaseDiagonalRoof::CellHeight(x, y, margin);
            else r[1] = o[1].Ours()->cBaseDiagonalRoof::InterpolatedHeight(x, y, margin);
        });
        ++ctx.cases;
        if (Bits(r[0]) != Bits(r[1]) || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("%s x %08x y %08x margin %08x: original %08x (%d calls), ours %08x (%d calls)",
                     kind == 2 ? "3ec410" : kind ? "vf10" : "vf9", Bits(x), Bits(y), Bits(margin), Bits(r[0]), a.count, Bits(r[1]),
                     b.count);
        const bool outside = a.count == 0 && Bits(r[0]) == kMinusMax;
        ++margins[MarginKind(margin)][outside];
        if (kind == 2) {
            ++pathsSG[outside];
        } else if (kind == 1) {
            ++paths10[outside];
        } else if (outside) {
            ++paths9[0];
        } else if (a.count > 0) {
            ++paths9[Triangle(o[0].Corners() + 2, x, y, ((a.calls[0].a + a.calls[0].b) & 1) != 0)];
        }
    }
    CheckCounts(ctx, "vf9", paths9, 5);
    CheckCounts(ctx, "vf10", paths10, 2);
    CheckCounts(ctx, "3ec410", pathsSG, 2);
    CheckCounts(ctx, "margins (zero, half: outside or not; other: inside)", &margins[0][0], 5);
}

// ---- shared_vf_7fd240 (the ridge's edges) and shared_vf_7f8030 (the ridge's height) ----

// The three bodies are shared by several types and not hooked: ours are called directly.
void TestRidge(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543805);
    auto origEdges = ctx.Original<uint8_t(__thiscall *)(void *, float, float)>(0x7fd240);
    auto origFloored = ctx.Original<uint8_t(__thiscall *)(void *, float, float)>(0x7fd4b0);
    int floored[4] = {};
    auto origRidge = ctx.Original<float(__thiscall *)(void *)>(0x7f8030);
    int edges[4] = {}, ridge[4] = {}, window[2] = {};
    for (int i = 0; i < 100000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Object o[2];
        RandomObject(rng, o[0]);
        if (rng() % 4 == 0) {
            const float pitch = rng() % 2 ? std::nextafter(0.499f, rng() % 2 ? 1.0f : 0.0f) : 0.499f;
            std::memcpy(&o[0].Roof().mPitch, &pitch, 4);
        }
        o[0].Elevation() = RandomHeight(rng);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        if ((i & 2) == 0) {
            // The edges: slot 20's height positive, zero, negative or special; slot 14's the same bits, a few ordered
            // steps either side (within the window and past it) or anything.
            float h;
            switch (rng() % 6) {
            case 0: h = 0.0f; break;
            case 1: h = -0.0f; break;
            case 2: h = SpecialFloat(rng); break;
            case 3: h = -static_cast<float>(1 + rng() % 9) * 0.5f; break;
            default: h = static_cast<float>(1 + rng() % 400) / 37.0f; break;
            }
            for (float &v : gVertexHeights) v = h;
            switch (rng() % 4) {
            case 0: gRidge = h; break;
            case 1:
            case 2: gRidge = FromBits(Bits(h) + static_cast<uint32_t>(static_cast<int32_t>(rng() % 81) - 40)); break;
            default: gRidge = RandomHeight(rng); break;
            }
            float x, y;
            if (rng() % 3) PointOnGrid(rng, o[0].Corners(), x, y);
            else PointNear(rng, o[0].Quad(1), x, y);
            uint8_t r[2];
            const Run a = Logged(o[0].raw, [&] { r[0] = origEdges(o[0].raw, x, y); });
            const Run b = Logged(o[1].raw, [&] { r[1] = o[1].Ours()->NearestVertexRidgeEdges(x, y); });
            ++ctx.cases;
            if (r[0] != r[1] || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
                ctx.Fail("7fd240 x %08x y %08x height %08x ridge %08x: original %d (%d calls), ours %d (%d calls)", Bits(x),
                         Bits(y), Bits(h), Bits(gRidge), r[0], a.count, r[1], b.count);
            uint8_t f[2];
            const Run c = Logged(o[0].raw, [&] { f[0] = origFloored(o[0].raw, x, y); });
            const Run d = Logged(o[1].raw, [&] { f[1] = o[1].Ours()->FlooredVertexRidgeEdges(x, y); });
            ++ctx.cases;
            if (f[0] != f[1] || !SameRuns(c, d) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
                ctx.Fail("7fd4b0 x %08x y %08x height %08x ridge %08x: original %d (%d calls), ours %d (%d calls)", Bits(x),
                         Bits(y), Bits(h), Bits(gRidge), f[0], c.count, f[1], d.count);
            ++floored[f[0] == 0 ? 0 : f[0] == 0xc ? 1 : 2];
            if (c.count && a.count && !(c.calls[0] == a.calls[0])) ++floored[3]; // a different vertex asked about
            if (!(h > 0.0f)) ++edges[0];
            else if (r[0] == 0) ++edges[1];
            else ++edges[r[0] == 0xc ? 2 : 3];
            if (h > 0.0f) {
                const int32_t d = Ordered(gRidge) - Ordered(h);
                if (d == 31 || d == -32) ++window[0]; // the window's last steps inside
                if (d == 32 || d == -33) ++window[1]; // and first outside
            }
        } else {
            gCounts[0] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 40);
            gCounts[1] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 40);
            float r[2];
            const Run a = Logged(o[0].raw, [&] { r[0] = origRidge(o[0].raw); });
            const Run b = Logged(o[1].raw, [&] { r[1] = o[1].Ours()->GableRidgeHeight(); });
            ++ctx.cases;
            if (Bits(r[0]) != Bits(r[1]) || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
                ctx.Fail("7f8030 counts %d %d: original %08x (%d calls), ours %08x (%d calls)", gCounts[0], gCounts[1],
                         Bits(r[0]), a.count, Bits(r[1]), b.count);
            ++ridge[(o[0].Roof().mRidgeAlongX != 0) * 2 + (o[0].Roof().mHasEaves != 0)];
        }
    }
    CheckCounts(ctx, "ridge edges", edges, 4);
    CheckCounts(ctx, "floored ridge edges", floored, 4);
    CheckCounts(ctx, "ridge height (along y, eaves)", ridge, 4);
    CheckCounts(ctx, "ridge edges' window", window, 2);
}

// ---- slot 20: a vertex's height ----

void TestVertexHeight(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543806);
    auto orig = ctx.Original<float(__thiscall *)(void *, uint32_t, uint32_t)>(0x7f7a90);
    static float heights[17 * 17];
    int paths[4] = {};
    for (int i = 0; i < 80000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Object o[2];
        RandomObject(rng, o[0]);
        for (float &h : heights) h = RandomHeight(rng);
        gCounts[0] = static_cast<int32_t>(rng() % 17);
        gCounts[1] = static_cast<int32_t>(rng() % 17);
        float *data = heights;
        std::memcpy(o[0].raw + 0x40, &data, 4);
        if (rng() % 4 == 0) {
            const float pitch = rng() % 2 ? std::nextafter(0.499f, rng() % 2 ? 1.0f : 0.0f) : 0.499f;
            std::memcpy(&o[0].Roof().mPitch, &pitch, 4);
        }
        o[0].Elevation() = RandomHeight(rng);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        const uint32_t ii = rng() % 8 == 0 ? rng() : static_cast<uint32_t>(gCounts[0]) - 1 + rng() % 3 - (rng() % 2) * (rng() % 16);
        const uint32_t jj = rng() % 8 == 0 ? rng() : static_cast<uint32_t>(gCounts[1]) - 1 + rng() % 3 - (rng() % 2) * (rng() % 16);
        float r[2];
        const Run a = Logged(o[0].raw, [&] { r[0] = orig(o[0].raw, ii, jj); });
        const Run b = Logged(o[1].raw, [&] { r[1] = o[1].Ours()->cBaseDiagonalRoof::VertexHeight(ii, jj); });
        ++ctx.cases;
        ++paths[a.count >= 3 ? 2 + (o[0].Roof().mHasEaves != 0) : a.count == 1 ? 0 : 1];
        if (Bits(r[0]) != Bits(r[1]) || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("vf20 %u %u counts %d %d: original %08x (%d calls), ours %08x (%d calls)", ii, jj, gCounts[0], gCounts[1],
                     Bits(r[0]), a.count, Bits(r[1]), b.count);
    }
    CheckCounts(ctx, "vf20", paths, 4);
}

// ---- slot 7: the elevation ----

void TestUpdateElevation(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543807);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x7fc6d0);
    uint32_t *cell = GameAddress<uint32_t>(0x10c9378);
    const uint32_t savedCell = *cell;
    *cell = reinterpret_cast<uint32_t>(&gFramework);
    int paths[2] = {};
    for (int i = 0; i < 6000; ++i) {
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        gElevation = RandomHeight(rng);
        const Run a = Logged(o[0].raw, [&] { orig(o[0].raw); });
        const Run b = Logged(o[1].raw, [&] { o[1].Ours()->cBaseDiagonalRoof::ResizeHeights(); });
        ++ctx.cases;
        if (!SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("vf7 corner %08x %08x: original %d calls elevation %08x, ours %d calls %08x", Bits(o[0].Roof().mX0),
                     Bits(o[0].Roof().mY0), a.count, Bits(o[0].Elevation()), b.count, Bits(o[1].Elevation()));
        const float x0 = o[0].Roof().mX0, y0 = o[0].Roof().mY0;
        ++paths[std::fabs(x0) < 2e9f && std::fabs(y0) < 2e9f];
    }
    *cell = savedCell;
    CheckCounts(ctx, "vf7 (corner out of int range or not)", paths, 2);
}

// ---- slot 22: the corners set ----

void TestSetCorners(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543808);
    auto orig = ctx.Original<void(__thiscall *)(void *, const float *, const float *)>(0x7f6f00);
    int paths[3] = {};
    for (int i = 0; i < 60000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        float a[2], b[2];
        a[0] = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(static_cast<int32_t>(rng() % 120) - 20) * 0.5f;
        a[1] = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(static_cast<int32_t>(rng() % 120) - 20) * 0.5f;
        const float m = RandomLength(rng), n = RandomLength(rng);
        switch (rng() % 5) {
        case 0: b[0] = a[0] + m - n; b[1] = a[1] + m + n; break; // opposite corners of a diamond
        case 1: b[0] = a[0] + m + n; b[1] = a[1] + m - n; break;
        case 2: b[0] = a[0] + m; b[1] = a[1] + m; break;         // the two differences equal
        case 3: b[0] = RandomCoordinate(rng); b[1] = RandomCoordinate(rng); break;
        default: b[0] = a[0] - m; b[1] = a[1] + n; break;
        }
        orig(o[0].raw, a, b);
        o[1].Ours()->cBaseDiagonalRoof::SetCorners({a[0], a[1], 0}, {b[0], b[1], 0}); // slot 22 reads no level
        ++ctx.cases;
        if (std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0) {
            int at = 0;
            while (at < 0xd8 && o[0].raw[at] == o[1].raw[at]) ++at;
            ctx.Fail("vf22 a %08x %08x b %08x %08x eaves %08x %08x: objects differ from +0x%x", Bits(a[0]), Bits(a[1]), Bits(b[0]),
                     Bits(b[1]), Bits(o[0].Roof().mEavesX), Bits(o[0].Roof().mEavesY), at);
        }
        const float dy = b[1] - a[1], dx = b[0] - a[0];
        ++paths[dy > dx ? 0 : dy != dy || dx != dx ? 2 : 1];
    }
    CheckCounts(ctx, "vf22 (b.y - a.y over b.x - a.x, not, NaN)", paths, 3);
}

// ---- slot 21 (the eaves removed) and slot 6 (the gable's heights): the heights vector ----

// Both sides' objects with the same bytes and each its own heights vector: `start` random heights, capacity `reserve`.
struct Pair {
    Object o[2];
    void Build(std::mt19937 &rng, size_t start, size_t reserve)
    {
        RandomObject(rng, o[0]);
        std::vector<float> values(start);
        for (float &v : values) v = RandomHeight(rng);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        for (Object &side : o) {
            new (&side.Heights()) std::vector<float>();
            side.Heights().reserve(reserve);
            side.Heights() = values;
        }
    }
    void Free()
    {
        for (Object &side : o) side.Heights().~vector();
    }
    // The bytes besides the vector's three words, and the vectors (size, capacity, contents).
    bool Same()
    {
        if (std::memcmp(o[0].raw, o[1].raw, 0x40) != 0 || std::memcmp(o[0].raw + 0x4c, o[1].raw + 0x4c, 0xd8 - 0x4c) != 0)
            return false;
        const auto &a = o[0].Heights(), &b = o[1].Heights();
        return a.size() == b.size() && a.capacity() == b.capacity() &&
               (a.empty() || std::memcmp(a.data(), b.data(), a.size() * 4) == 0);
    }
};

void TestRemoveEaves(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543809);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x7fde30);
    int paths[3] = {}, sides[2] = {};
    for (int i = 0; i < 20000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Pair p;
        const size_t start = rng() % 4 == 0 ? 0 : rng() % 50;
        const size_t reserve = start + (rng() % 2 ? rng() % 30 : 0);
        p.Build(rng, start, reserve);
        for (int32_t &c : gCounts) c = static_cast<int32_t>(rng() % 8 == 0 ? 33 + rng() % 40 : rng() % 9);
        size_t allocations[2], frees[2];
        Run run[2];
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter counter;
            run[side] = Logged(p.o[side].raw, [&] {
                if (side) p.o[1].Ours()->cBaseDiagonalRoof::RemoveEaves();
                else orig(p.o[0].raw);
            });
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
        }
        ++ctx.cases;
        const size_t want = static_cast<size_t>(gCounts[0]) * static_cast<size_t>(gCounts[1]);
        ++paths[want < start ? 0 : want <= reserve ? 1 : 2];
        const float *c = p.o[0].Corners();
        ++sides[c[0] == c[0] && c[2] == c[2] && c[3] == c[3]];
        if (!p.Same() || !SameRuns(run[0], run[1]) || allocations[0] != allocations[1] || frees[0] != frees[1]) {
            int at = 0;
            while (at < 0xd8 && p.o[0].raw[at] == p.o[1].raw[at]) ++at;
            ctx.Fail("vf21 start %zu reserve %zu counts %d %d eaves %08x %08x: first byte differing +0x%x, sizes %zu %zu, calls "
                     "%d %d, blocks %zu/%zu %zu/%zu",
                     start, reserve, gCounts[0], gCounts[1], Bits(p.o[0].Roof().mEavesX), Bits(p.o[0].Roof().mEavesY), at,
                     p.o[0].Heights().size(), p.o[1].Heights().size(), run[0].count, run[1].count, allocations[0], frees[0],
                     allocations[1], frees[1]);
        }
        p.Free();
    }
    CheckCounts(ctx, "vf21 (shrink, within capacity, grow)", paths, 3);
    CheckCounts(ctx, "vf21 corners (a NaN, none)", sides, 2);
}

// Slot 6 of the diagonal gable: the gable heights (0x7fe920), or the pagoda's (0x7feb60, eaves set) for type 0x14; the
// pagoda's settings world drawn per case (tests/world_pagoda_settings.h), its calls logged in the roof fixture's log and
// compared too. The pagoda's count along must be odd (an even one reads past its samples). With half (lane 261116j),
// slot 6 of the diagonal half gable (0x7f5e00): the half gable heights (0x7fea40) or the half pagoda's (0x7ff150) for
// type 0x15, +0x2e / +0x2f the rises (0 or 1 for the half pagoda, whose samples are read by them).
void TestBuildHeights(difftest::Context &ctx, bool half)
{
    InitFakes(ctx);
    std::mt19937 rng(half ? 0x4c54390a : 0x4c54380a);
    PagodaScope scope;
    const int32_t pagoda = half ? 0x15 : 0x14;
    auto orig = ctx.Original<void(__thiscall *)(void *)>(half ? 0x7f5e00 : 0x7f5db0);
    int paths[4] = {};
    for (int i = 0; i < 12000; ++i) {
        Pair p;
        for (;;) {
            gCounts[0] = static_cast<int32_t>(1 + rng() % 13);
            gCounts[1] = static_cast<int32_t>(1 + rng() % 13);
            const size_t size = static_cast<size_t>(gCounts[0]) * static_cast<size_t>(gCounts[1]);
            p.Build(rng, rng() % 3 ? size : rng() % 40, size + rng() % 8);
            if (rng() % 2 == 0)
                for (Object &side : p.o) side.Roof().mType = pagoda;
            if (half) {
                if (p.o[0].Roof().mType == pagoda) {
                    const uint8_t risesX = static_cast<uint8_t>(rng() % 2), risesY = static_cast<uint8_t>(rng() % 2);
                    for (Object &side : p.o) {
                        side.Roof().mNoEavesX = risesX;
                        side.Roof().mNoEavesY = risesY;
                    }
                }
                break;
            }
            const int32_t along = gCounts[p.o[0].Roof().mRidgeAlongX != 0 ? 1 : 0];
            if (p.o[0].Roof().mType == pagoda && (along & 1) == 0) {
                p.Free();
                continue;
            }
            break;
        }
        DrawPagodaWorld(rng);
        svcfx::gAllocated.clear();
        const PagodaWorld world = gPagoda;
        ::Run settings[2];
        Run run[2];
        size_t allocations[2], frees[2];
        for (int side = 0; side < 2; ++side) {
            gPagoda = world;
            ::gCallCount = 0;
            ::gBase = p.o[side].raw;
            difftest::AllocationCounter counter;
            run[side] = Logged(p.o[side].raw, [&] {
                if (side && half) p.o[1].As<cDiagonalHalfGableRoofType>()->cDiagonalHalfGableRoofType::BuildHeights();
                else if (side) p.o[1].As<cDiagonalGableRoofType>()->cDiagonalGableRoofType::BuildHeights();
                else orig(p.o[0].raw);
            });
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
            settings[side].count = ::gCallCount;
            std::memcpy(settings[side].calls, ::gCalls, sizeof ::gCalls);
        }
        ++ctx.cases;
        if (!SameRuns(run[0], run[1]) || !::SameRuns(settings[0], settings[1]) || !p.Same() || allocations[0] != allocations[1] ||
            frees[0] != frees[1])
            ctx.Fail("vf6 case %d type %x along %d counts %d %d: calls %d/%d, settings calls %d/%d, sizes %zu %zu, blocks %zu/%zu "
                     "%zu/%zu",
                     i, p.o[0].Roof().mType, p.o[0].Roof().mRidgeAlongX, gCounts[0], gCounts[1], run[0].count, run[1].count,
                     settings[0].count, settings[1].count, p.o[0].Heights().size(), p.o[1].Heights().size(), allocations[0],
                     frees[0], allocations[1], frees[1]);
        ++paths[(p.o[0].Roof().mType == pagoda) * 2 + (p.o[0].Roof().mRidgeAlongX != 0)];
        p.Free();
    }
    CheckCounts(ctx, "vf6 (gable, pagoda; along x, y)", paths, 4);
}

// ---- slot 3 (the deleting destructor) and the roof object's vertex counts ----

void TestDestruct(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c54380b);
    auto deleting = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x7f5b30);
    int paths[2] = {};
    shape::DeleteRecorder deletes;
    for (int i = 0; i < 3000; ++i) {
        const bool free = rng() % 2 != 0;
        const uint32_t flags = free ? (1u | (rng() & ~1u)) : (rng() & ~1u);
        Object *o[2];
        Object model;
        RandomObject(rng, model);
        const size_t count = rng() % 3 == 0 ? 0 : rng() % 2 ? rng() % 20 : 1024 + rng() % 600;
        const void *buffers[2];
        for (int side = 0; side < 2; ++side) {
            o[side] = static_cast<Object *>(::operator new(sizeof(Object)));
            std::memcpy(o[side]->raw, model.raw, sizeof model.raw);
            new (&o[side]->Heights()) std::vector<float>(count, 1.5f);
            buffers[side] = o[side]->Heights().data();
        }
        void *r[2] = {};
        uint8_t after[2][0xd8];
        int deleted[2][2];
        uint32_t sizes[2];
        for (int side = 0; side < 2; ++side) {
            deletes.Begin();
            r[side] = side ? OurDeletingDestructor(cBaseDiagonalRoof::kVTable, o[1]->raw, flags) : deleting(o[0]->raw, flags);
            deletes.End();
            std::memcpy(after[side], o[side]->raw, 0xd8);
            vtpair::ToGameWords(after[side], 0xd8); // the destructed base's own table (a vtable pair)
            if (side) roofcode::AcceptDestroyedTable(model.raw, after[0], after[1]);
            deleted[side][0] = buffers[side] && deletes.Deleted(const_cast<void *>(buffers[side]));
            deleted[side][1] = deletes.Deleted(o[side]);
            sizes[side] = 0;
            for (int k = 0; k < deletes.Count(); ++k)
                if (deletes.At(k).block == o[side]) sizes[side] = deletes.At(k).size;
            const int total = deletes.Count();
            deletes.Release();
            if (!deleted[side][1]) ::operator delete(o[side]);
            deleted[side][0] += total * 16;
        }
        ++ctx.cases;
        ++paths[free];
        if (r[0] != o[0] || r[1] != o[1] || std::memcmp(after[0], after[1], 0xd8) != 0 || deleted[0][0] != deleted[1][0] ||
            deleted[0][1] != deleted[1][1] || sizes[0] != sizes[1])
            ctx.Fail("flags %x heights %zu: original deleted %d/%d size %u, ours %d/%d size %u", flags, count, deleted[0][0],
                     deleted[0][1], sizes[0], deleted[1][0], deleted[1][1], sizes[1]);
    }
    CheckCounts(ctx, "deleting destructor (kept, freed)", paths, 2);
}

void TestFaceCounts(difftest::Context &ctx)
{
    std::mt19937 rng(0x4c54380c);
    using Fn = int32_t(__thiscall *)(const void *);
    const Fn origs[2] = {ctx.Original<Fn>(0x7fe8a0), ctx.Original<Fn>(0x7fe8b0)};
    int paths[2] = {};
    for (int i = 0; i < 4000; ++i) {
        Object o;
        for (uint8_t &b : o.raw) b = static_cast<uint8_t>(rng());
        if (rng() % 2) {
            const int32_t cells[2] = {static_cast<int32_t>(rng() % 40), static_cast<int32_t>(rng() % 40)};
            std::memcpy(o.raw + 0xd0, cells, 8);
        }
        const int which = i & 1;
        const auto *roof = reinterpret_cast<const nTSWorld::tRoofObject *>(o.raw + 8);
        const int32_t a = origs[which](o.raw + 8);
        const auto *ours = static_cast<const nTSWorld::cBaseDiagonalRoof *>(roof);
        const int32_t b = which ? ours->nTSWorld::cBaseDiagonalRoof::YVertexCount()
                                : ours->nTSWorld::cBaseDiagonalRoof::XVertexCount();
        ++ctx.cases;
        ++paths[which];
        if (a != b) ctx.Fail("face slot %d: original %d, ours %d", which, a, b);
    }
    CheckCounts(ctx, "face slots", paths, 2);
}

} // namespace diagroof

// 0x7fe630 (the point in a quad, __stdcall): quads from diamonds (bare, pushed out), or any floats; points at the
// corners, along the edges (their middles exact on the half-cell diamonds: sides exactly 0), inside, outside, a float
// either side, NaNs and infinities; both x87 precisions (the sides are x87 dot products stored as floats). Compared: the
// answer. Paths: the six exits (which half of the split, which edge refuses or neither) and a side exactly zero.
DIFF_TEST(DiagonalRoof_PointInQuad, 0x7fe630) { diagroof::TestPointInQuad(ctx); }

// Slots 15 (in the roof quad), 16 (in the outer quad) and 17 (in the roof quad, not the inner): random objects, points
// near the quads. Compared: the answer, the calls (none), the object. Paths: each slot's answers, slot 17's three.
DIFF_TEST(DiagonalRoof_QuadSlots, 0x7fc9b0) { diagroof::TestQuadSlots(ctx); }

// 0x7f7fd0 (to the diagonal axes from corner 1): points on the quarter-cell grid and near the roof quad, specials; both
// precisions. Compared: both outputs' bits (pre-filled with the same random bits) and the object.
DIFF_TEST(DiagonalRoof_ToDiagonal, 0x7f7fd0) { diagroof::TestToDiagonal(ctx); }

// Slots 9 (interpolated height) and 10 (the vertex's height) and the scene graph's 0x3ec410 (slot 9 on the type at
// +0x14, no margin): points on the diagonal grid, near the quads, specials; margins none (-0 and zero's window too), half
// a cell and the floats around it in and past the closeness window, others; slot 20's heights with NaN pairs; both
// precisions. Compared: the result's bits, slot 20's calls, the object. Paths: outside, each triangle, slot 10 and
// 0x3ec410 outside or not, each margin kind's outcomes.
DIFF_TEST(DiagonalRoof_Heights, 0x7fb6d0) { diagroof::TestHeights(ctx); }

// shared_vf_7fd240 (the ridge's edges: slot 20 at the nearest vertex against slot 14) and shared_vf_7f8030 (the ridge's
// height): heights positive, zero, negative, special; ridge heights the same bits or ordered steps around the closeness
// window; counts any; pitches around the eaves limit; both precisions. Compared: the result, the calls, the object.
DIFF_TEST(DiagonalRoof_Ridge, 0x7fd240) { diagroof::TestRidge(ctx); }

// Slot 20: counts 0 to 16, indices around them and anywhere, heights and pitches with specials, the eaves flag any
// byte; both precisions. The result, the calls, the object.
DIFF_TEST(DiagonalRoof_VertexHeight, 0x7f7a90) { diagroof::TestVertexHeight(ctx); }

// Slot 7: the framework (0x10c9378) hands out a fake world database; the tile from the first corner (any floats). The
// calls (the tile's words), the object (the elevation).
DIFF_TEST(DiagonalRoof_UpdateElevation, 0x7fc6d0) { diagroof::TestUpdateElevation(ctx); }

// Slot 22: corners as a diamond's opposite pair either way round, equal differences, anything; eaves any. The object.
DIFF_TEST(DiagonalRoof_SetCorners, 0x7f6f00) { diagroof::TestSetCorners(ctx); }

// Slot 21: random objects with heights vectors (empty, shorter, longer, within or past capacity), counts 0 to 72. The
// object besides the vector's words, the vector (size, capacity, contents), the calls, the blocks allocated and freed.
DIFF_TEST(DiagonalRoof_RemoveEaves, 0x7fde30) { diagroof::TestRemoveEaves(ctx); }

// Slot 6 of the diagonal gable (see TestBuildHeights).
DIFF_TEST(DiagonalGable_BuildHeights, 0x7f5db0) { diagroof::TestBuildHeights(ctx, false); }

// Slot 6 of the diagonal half gable (lane 261116j; see TestBuildHeights).
DIFF_TEST(DiagonalHalfGable_BuildHeights, 0x7f5e00) { diagroof::TestBuildHeights(ctx, true); }

// Slot 3 (0x7f5b30): objects with heights (none, a few, past 0x1000 bytes), flags with and without bit 0. The object's
// bytes after, the blocks deleted (and the object's size), the result.
DIFF_TEST(DiagonalRoof_Destruct, 0x7f5b30) { diagroof::TestDestruct(ctx); }

// The roof object's slots 0x7fe8a0 / 0x7fe8b0 (4 * cells + 1): any counts.
DIFF_TEST(DiagonalRoof_FaceCounts, 0x7fe8a0) { diagroof::TestFaceCounts(ctx); }
