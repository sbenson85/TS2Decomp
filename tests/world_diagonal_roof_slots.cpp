// Differential tests for the diagonal half gable, half hipped and hipped roofs' own slots (lane 261116j, row LT3h2;
// src/world/cBaseDiagonalRoof.{h,cpp}) and the hip edge helpers 0x7ffcd0 / 0x7ffc60. The fixture is
// tests/world_diagonal_roof_fixture.h (both sides on 0xd8-byte objects with the same bytes, slots 14 and 20 and the vertex
// counts logging fakes); the half gable's slot 6 is tested with the gable's in tests/world_diagonal_roof.cpp.
#include "world_diagonal_roof_fixture.h"

// Nested in diagroof so its fixture names hide the roof fixture's file-scope ones.
namespace diagroof {
namespace slots {

using nTSWorld::cDiagonalHalfGableRoofType;
using nTSWorld::cDiagonalHalfHippedRoofType;
using nTSWorld::cDiagonalHippedRoofType;

int32_t Ordered(float v)
{
    const uint32_t bits = Bits(v), sign = bits >> 31;
    return static_cast<int32_t>((((0u - sign) >> 1) ^ bits) + sign);
}

// A vertex count: small mostly (4 * cells + 1 and others), sometimes huge or any word.
uint32_t RandomCount(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return rng();
    case 1: return 0x7ffffff0u + rng() % 32;
    case 2: return 4 * (rng() % 10) + 1;
    default: return rng() % 30;
    }
}

// An index around a count: inside, at either end, just past, wrapped below zero, anywhere.
uint32_t IndexAround(std::mt19937 &rng, uint32_t count)
{
    switch (rng() % 8) {
    case 0: return rng();
    case 1: return count;
    case 2: return count - 1 - rng() % 3;
    case 3: return count >> 1;
    case 4: return (count >> 1) + 1;
    default: return count ? rng() % (count + 2) : rng() % 3;
    }
}

// A flag byte: 0 or 1, any byte, random bits above.
uint32_t RandomFlag(std::mt19937 &rng)
{
    const uint32_t low = rng() % 3 == 0 ? rng() & 0xff : rng() % 2;
    return rng() % 2 ? low : (rng() & 0xffffff00u) | low;
}

// ---- 0x7ffcd0 (the hip's edges at a vertex) and 0x7ffc60 (the half hip's) ----

int PathOf(uint8_t r)
{
    switch (r) {
    case 0xa: return 1;
    case 6: return 2;
    case 9: return 3;
    case 5: return 4;
    default: return 0;
    }
}

void TestHipHelpers(difftest::Context &ctx)
{
    std::mt19937 rng(0x4c543501);
    auto hip = ctx.Original<uint32_t(__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t)>(0x7ffcd0);
    auto halfHip = ctx.Original<uint32_t(__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(0x7ffc60);
    int hipPaths[5] = {}, halfPaths[5] = {}, halfSides[4] = {};
    for (int n = 0; n < 120000; ++n) {
        const uint32_t xs = RandomCount(rng), ys = RandomCount(rng);
        uint32_t i = IndexAround(rng, xs), j = IndexAround(rng, ys);
        // The diagonals' exact vertices now and then (each edge's answer).
        switch (rng() % 6) {
        case 0: j = i; break;
        case 1: j = ys - i - 1; break;
        case 2: i = xs - j - 1; break;
        case 3: j = ys - (xs - i); break;
        default: break;
        }
        if ((n & 1) == 0) {
            const uint8_t a = static_cast<uint8_t>(hip(i, j, xs, ys));
            const uint8_t b = nTSWorld::RoofHipEdges(i, j, xs, ys);
            ++ctx.cases;
            if (a != b) ctx.Fail("7ffcd0 (%u, %u) counts %u %u: original %x, ours %x", i, j, xs, ys, a, b);
            ++hipPaths[PathOf(a)];
        } else {
            const uint32_t rx = RandomFlag(rng), ry = RandomFlag(rng);
            // The half hip doubles the shorter count less one and shifts the index half of it unless that side rises:
            // aim at the diagonals of the hip it hands on.
            if (rng() % 2) {
                const uint32_t w = xs * 2 - 1, h = ys * 2 - 1;
                if (xs < ys) {
                    const uint32_t shift = static_cast<uint8_t>(rx) ? 0 : w >> 1;
                    if (rng() % 2) i = j - shift;
                    else i = ys - j - 1 - shift;
                } else {
                    const uint32_t shift = static_cast<uint8_t>(ry) ? 0 : h >> 1;
                    if (rng() % 2) j = i - shift;
                    else j = xs - i - 1 - shift;
                }
            }
            const uint8_t a = static_cast<uint8_t>(halfHip(i, j, xs, ys, rx, ry));
            const uint8_t b = nTSWorld::RoofHalfHipEdges(i, j, xs, ys, rx, ry);
            ++ctx.cases;
            if (a != b) ctx.Fail("7ffc60 (%u, %u) counts %u %u rises %x %x: original %x, ours %x", i, j, xs, ys, rx, ry, a, b);
            ++halfPaths[PathOf(a)];
            ++halfSides[(xs < ys) * 2 + (static_cast<uint8_t>(xs < ys ? rx : ry) != 0)];
        }
    }
    CheckCounts(ctx, "7ffcd0 (none, 0xa, 6, 9, 5)", hipPaths, 5);
    CheckCounts(ctx, "7ffc60 (none, 0xa, 6, 9, 5)", halfPaths, 5);
    CheckCounts(ctx, "7ffc60 (wider or narrower, the side rising or not)", halfSides, 4);
}

// ---- slot 12 of the hipped (0x7fce10) and the half hipped (0x7fcd10): the hip's edges at (x, y) ----

void TestHipSlots(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543502);
    using Fn = uint32_t(__thiscall *)(void *, float, float);
    const Fn origs[2] = {ctx.Original<Fn>(0x7fce10), ctx.Original<Fn>(0x7fcd10)};
    int paths[2][5] = {};
    for (int n = 0; n < 60000; ++n) {
        difftest::X87Precision pc(n & 2 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int half = n & 1;
        Object o[2];
        RandomObject(rng, o[0]);
        gCounts[0] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 40);
        gCounts[1] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 40);
        if (rng() % 6) {
            const int32_t cells[2] = {static_cast<int32_t>(rng() % 9), static_cast<int32_t>(rng() % 9)};
            std::memcpy(o[0].raw + 0xd0, cells, 8);
        }
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        float x, y;
        if (rng() % 4) PointOnGrid(rng, o[0].Corners(), x, y);
        else PointNear(rng, o[0].Quad(1), x, y);
        uint8_t r[2];
        const Run a = Logged(o[0].raw, [&] { r[0] = static_cast<uint8_t>(origs[half](o[0].raw, x, y)); });
        const Run b = Logged(o[1].raw, [&] {
            r[1] = half ? o[1].As<cDiagonalHalfHippedRoofType>()->cDiagonalHalfHippedRoofType::HipEdges(x, y) : o[1].As<cDiagonalHippedRoofType>()->cDiagonalHippedRoofType::HipEdges(x, y);
        });
        ++ctx.cases;
        if (r[0] != r[1] || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("%s x %08x y %08x counts %d %d: original %x (%d calls), ours %x (%d calls)", half ? "7fcd10" : "7fce10", Bits(x),
                     Bits(y), gCounts[0], gCounts[1], r[0], a.count, r[1], b.count);
        ++paths[half][PathOf(r[0])];
    }
    CheckCounts(ctx, "7fce10 (none, 0xa, 6, 9, 5)", paths[0], 5);
    CheckCounts(ctx, "7fcd10 (none, 0xa, 6, 9, 5)", paths[1], 5);
}

// ---- slot 13 of the half gable (0x7fd350): the ridge's edges ----

void TestHalfGableEdges(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543503);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, float, float)>(0x7fd350);
    int paths[4] = {}, window[2] = {};
    for (int n = 0; n < 60000; ++n) {
        difftest::X87Precision pc(n & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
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
        gCounts[0] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 40);
        gCounts[1] = rng() % 8 == 0 ? gCounts[0] : static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 40);
        float x, y;
        if (rng() % 3) PointOnGrid(rng, o[0].Corners(), x, y);
        else PointNear(rng, o[0].Quad(1), x, y);
        uint8_t r[2];
        const Run a = Logged(o[0].raw, [&] { r[0] = static_cast<uint8_t>(orig(o[0].raw, x, y)); });
        const Run b = Logged(o[1].raw, [&] { r[1] = o[1].As<cDiagonalHalfGableRoofType>()->cDiagonalHalfGableRoofType::RidgeEdges(x, y); });
        ++ctx.cases;
        if (r[0] != r[1] || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("7fd350 x %08x y %08x height %08x ridge %08x counts %d %d: original %d (%d calls), ours %d (%d calls)", Bits(x),
                     Bits(y), Bits(h), Bits(gRidge), gCounts[0], gCounts[1], r[0], a.count, r[1], b.count);
        if (!(h > 0.0f)) ++paths[0];
        else if (r[0] == 0) ++paths[1];
        else ++paths[r[0] == 3 ? 2 : 3];
        if (h > 0.0f) {
            const int32_t d = Ordered(gRidge) - Ordered(h);
            if (d == 31 || d == -32) ++window[0];
            if (d == 32 || d == -33) ++window[1];
        }
    }
    CheckCounts(ctx, "7fd350 (not above zero, not the ridge, 3, 0xc)", paths, 4);
    CheckCounts(ctx, "7fd350 window", window, 2);
}

// ---- slot 14 of the half gable (0x7f80e0) and the half hipped (0x7f81c0): the ridge's height ----

void TestRidgeHeights(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543504);
    using Fn = float(__thiscall *)(void *);
    const Fn origs[2] = {ctx.Original<Fn>(0x7f80e0), ctx.Original<Fn>(0x7f81c0)};
    int paths[2][4] = {};
    for (int n = 0; n < 60000; ++n) {
        difftest::X87Precision pc(n & 2 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = n & 1;
        Object o[2];
        RandomObject(rng, o[0]);
        if (rng() % 4 == 0) {
            const float pitch = rng() % 2 ? std::nextafter(0.499f, rng() % 2 ? 1.0f : 0.0f) : 0.499f;
            std::memcpy(&o[0].Roof().mPitch, &pitch, 4);
        }
        o[0].Elevation() = RandomHeight(rng);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        gCounts[0] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 40);
        gCounts[1] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 40);
        float r[2];
        const Run a = Logged(o[0].raw, [&] { r[0] = origs[which](o[0].raw); });
        const Run b = Logged(o[1].raw, [&] {
            r[1] = which ? o[1].As<cDiagonalHalfHippedRoofType>()->cDiagonalHalfHippedRoofType::RidgeHeight() : o[1].As<cDiagonalHalfGableRoofType>()->cDiagonalHalfGableRoofType::RidgeHeight();
        });
        ++ctx.cases;
        if (Bits(r[0]) != Bits(r[1]) || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("%s counts %d %d: original %08x (%d calls), ours %08x (%d calls)", which ? "7f81c0" : "7f80e0", gCounts[0],
                     gCounts[1], Bits(r[0]), a.count, Bits(r[1]), b.count);
        const uint32_t xs = static_cast<uint32_t>(gCounts[0]), ys = static_cast<uint32_t>(gCounts[1]);
        // The half gable: which count is shorter; the half hipped: whether the longer half or the shorter less one wins.
        const bool first = which ? (std::max(xs >> 1, ys >> 1) < std::min(xs, ys) - 1u) : xs < ys;
        ++paths[which][first * 2 + (o[0].Roof().mHasEaves != 0)];
    }
    CheckCounts(ctx, "7f80e0 (y or x shorter; eaves)", paths[0], 4);
    CheckCounts(ctx, "7f81c0 (shorter less one or longer half; eaves)", paths[1], 4);
}

} // namespace slots
} // namespace diagroof

// 0x7ffcd0 (the hip's edges at vertex (i, j) of xs by ys: 0xa, 6, 9, 5 on its four diagonals from the corners to the
// middle, else 0) and 0x7ffc60 (the half hip: the shorter count doubled less one, the index shifted half of it unless
// that side rises, then 0x7ffcd0), __cdecl: counts small, 4 * cells + 1, huge or any word; indices around them, on each
// diagonal, wrapped; rises bytes 0, 1, any, with bits above. Compared: the answer's low byte. Paths: each answer.
DIFF_TEST(DiagonalRoofSlots_HipHelpers, 0x7ffcd0) { diagroof::slots::TestHipHelpers(ctx); }

// Slot 12 of the diagonal hipped (0x7fce10: counts from the roof object's slots 1 then 0) and half hipped (0x7fcd10: the
// cell counts at +0xd0 / +0xd4 and the rises bytes +0x2e / +0x2f): points on the diagonal grid and near the roof quad,
// specials; counts any; both precisions. Compared: the answer's low byte, the calls, the object. Paths: each answer.
DIFF_TEST(DiagonalRoofSlots_HipSlots, 0x7fce10) { diagroof::slots::TestHipSlots(ctx); }

// Slot 13 of the diagonal half gable (0x7fd350): slot 20 at the floored vertex, positive, zero, negative, special; the
// ridge (slot 14) the same bits, ordered steps around the closeness window, any; counts any (equal too); both precisions.
// Compared: the answer's low byte, the calls, the object. Paths: each exit, the window's edges.
DIFF_TEST(DiagonalRoofSlots_HalfGableEdges, 0x7fd350) { diagroof::slots::TestHalfGableEdges(ctx); }

// Slot 14 of the diagonal half gable (0x7f80e0) and half hipped (0x7f81c0): counts any; pitches around the eaves limit;
// eaves any byte; both precisions. Compared: the result's bits, the calls (the counts' order), the object.
DIFF_TEST(DiagonalRoofSlots_RidgeHeights, 0x7f80e0) { diagroof::slots::TestRidgeHeights(ctx); }
