// Differential tests for the gable roof types' slots and height builders (lane 261116a, row LT3c;
// src/world/cBaseRoofType.{h,cpp}): nTSWorld::cGableRoofType (vtable 0xe03d68), cHalfGableRoofType (0xe03fd0) and
// cTallGableRoofType (0xe04170). The fixture (tests/world_roof_fixture.h): both sides on 0x50-byte objects with the same
// bytes, a copy of the class's image vtable whose slots 13, 14 and 20 may be logging fakes, the vertex counts fakes. The
// shared bodies (shared_vf_7f86d0, 7fd600, 7f8300, 7f60e0) are not hooked: their tests run the image's body at its RVA
// against our member, as for the hooked slots.
#include "world_pagoda_settings.h" // the roof fixture, and the pagoda builders' settings world

#include <new>

namespace {

using nTSWorld::cGableRoofType;
using nTSWorld::cHalfGableRoofType;
using nTSWorld::cTallGableRoofType;

constexpr uint32_t kGableVTable = cGableRoofType::kVTable;
constexpr uint32_t kHalfGableVTable = cHalfGableRoofType::kVTable;
constexpr uint32_t kTallGableVTable = cTallGableRoofType::kVTable;

uint8_t gEdges = 0;    // slot 13's answer
float gRidge = 0;      // slot 14's answer

uint8_t __fastcall FakeEdges(void *self, void *, float x, float y)
{
    Log(13, self, Bits(x), Bits(y));
    return gEdges;
}

float __fastcall FakeRidge(void *self, void *)
{
    Log(14, self);
    return gRidge;
}

// The class's vtable copied, slots 13, 14 and 20 the fakes where asked.
void UseVTable(difftest::Context &ctx, uint32_t vtable, bool fakeEdges, bool fakeRidge, bool fakeVertex)
{
    std::memcpy(gTypeVTable, ctx.image.At(vtable), sizeof gTypeVTable);
    if (fakeEdges) gTypeVTable[13] = reinterpret_cast<void *>(&FakeEdges);
    if (fakeRidge) gTypeVTable[14] = reinterpret_cast<void *>(&FakeRidge);
    if (fakeVertex) gTypeVTable[20] = reinterpret_cast<void *>(&FakeVertexHeight);
}

// A random flag byte as the builders get it: 0 or 1 mostly, any byte sometimes, random bits above.
uint32_t FlagArg(std::mt19937 &rng)
{
    const uint32_t low = rng() % 4 == 0 ? (rng() & 0xff) : rng() % 2;
    return (rng() % 2 ? rng() & 0xffffff00u : 0) | low;
}

uint32_t Count(std::mt19937 &rng, uint32_t lo) { return lo + rng() % (14 - lo); }

// Both sides' objects with the same bytes and each its own heights vector of `size` equal random floats.
struct Pair {
    Object o[2];
    void Build(std::mt19937 &rng, size_t size, bool special)
    {
        RandomObject(rng, o[0]);
        std::vector<float> values(size);
        for (float &v : values) v = special ? RandomHeight(rng) : static_cast<float>(rng() % 9);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        for (Object &side : o) new (&side.Heights()) std::vector<float>(values);
    }
    void Free()
    {
        for (Object &side : o) side.Heights().~vector();
    }
    // The bytes besides the vector's three words, and the heights.
    bool Same() const
    {
        if (std::memcmp(o[0].raw, o[1].raw, 0x40) != 0 || std::memcmp(o[0].raw + 0x4c, o[1].raw + 0x4c, 4) != 0) return false;
        const auto &a = const_cast<Object &>(o[0]).Heights(), &b = const_cast<Object &>(o[1]).Heights();
        return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * 4) == 0);
    }
};

} // namespace

// 0x7fe920 (the gable heights, __cdecl) and 0x7fea40 (the half gable's): every vertex count from 1 to 13 (0 too for the
// half gable's, which skips them), both directions, flag bytes of any value with random bits above, raised or not.
// Compared: every height (the vectors filled with the same random bits first). Paths: each builder's direction.
DIFF_TEST(GableHeights, 0x7fe920)
{
    std::mt19937 rng(0x4c543311);
    auto gable = ctx.Original<void(__cdecl *)(uint32_t, uint32_t, uint32_t, std::vector<float> *, uint32_t)>(0x7fe920);
    auto half = ctx.Original<void(__cdecl *)(uint32_t, uint32_t, uint32_t, std::vector<float> *, uint32_t, uint32_t, uint32_t)>(0x7fea40);
    int directions[2] = {}, halfDirections[2] = {};
    for (int i = 0; i < 20000; ++i) {
        const bool isHalf = (i & 1) != 0;
        const uint32_t xs = Count(rng, isHalf && rng() % 8 == 0 ? 0 : 1), ys = Count(rng, isHalf && rng() % 8 == 0 ? 0 : 1);
        const uint32_t alongY = FlagArg(rng), risesX = FlagArg(rng), risesY = FlagArg(rng), raised = FlagArg(rng);
        std::vector<float> h[2];
        h[0].resize(xs * ys);
        for (float &v : h[0]) v = FromBits(rng());
        h[1] = h[0];
        if (isHalf) {
            half(xs, ys, alongY, &h[0], risesX, risesY, raised);
            nTSWorld::BuildHalfGableHeights(xs, ys, alongY, &h[1], risesX, risesY, raised);
            ++halfDirections[(alongY & 0xff) != 0];
        } else {
            gable(xs, ys, alongY, &h[0], raised);
            nTSWorld::BuildGableHeights(xs, ys, alongY, &h[1], raised);
            ++directions[(alongY & 0xff) != 0];
        }
        ++ctx.cases;
        if (!h[0].empty() && std::memcmp(h[0].data(), h[1].data(), h[0].size() * 4) != 0)
            ctx.Fail("%s %ux%u along %08x rises %08x %08x raised %08x: heights differ", isHalf ? "half" : "gable", xs, ys, alongY,
                     risesX, risesY, raised);
    }
    CheckCounts(ctx, "gable direction", directions, 2);
    CheckCounts(ctx, "half gable direction", halfDirections, 2);
}

// Slot 6 (build the heights) of the three: gable 0x7f6200 (0x7fe920, or the pagoda's 0x7feb60 for type 0x11), half gable
// 0x7f6250 (0x7fea40 raised, or the half pagoda's 0x7ff150 for type 0x12), tall gable shared_vf_7f60e0 (the gable
// heights, the counts asked the other way round). The pagoda builders run as each side has them (the image's, ours),
// with the settings world drawn per case (tests/world_pagoda_settings.h); the pagoda's count along is odd (an even one
// reads past its samples) and the half pagoda's rises bytes 0 or 1 unless that count is 1 (others read past them).
// Random objects with a heights vector of xs * ys; compared: the calls (counts, the settings service's), the heights and
// the object. Paths: per class, each builder.
DIFF_TEST(GableRoofTypes_BuildHeights, 0x7f6200)
{
    std::mt19937 rng(0x4c543312);
    PagodaScope scope;
    using Fn = void(__thiscall *)(void *);
    const Fn originals[3] = {ctx.Original<Fn>(0x7f6200), ctx.Original<Fn>(0x7f6250), ctx.Original<Fn>(0x7f60e0)};
    const uint32_t vtables[3] = {kGableVTable, kHalfGableVTable, kTallGableVTable};
    int paths[3][2] = {};
    for (int i = 0; i < 12000; ++i) {
        const int which = i % 3;
        UseVTable(ctx, vtables[which], false, false, false);
        Pair p;
        for (;;) {
            gCounts[0] = static_cast<int32_t>(Count(rng, 1));
            gCounts[1] = static_cast<int32_t>(Count(rng, 1));
            p.Build(rng, static_cast<size_t>(gCounts[0]) * static_cast<size_t>(gCounts[1]), true);
            if (rng() % 3 == 0) p.o[0].Roof().mType = p.o[1].Roof().mType = which == 0 ? 0x11 : 0x12;
            const int32_t along = gCounts[p.o[0].Roof().mRidgeAlongX != 0 ? 1 : 0];
            if (which == 0 && p.o[0].Roof().mType == 0x11 && (along & 1) == 0) { // the pagoda's count along must be odd
                p.Free();
                continue;
            }
            if (which == 1 && p.o[0].Roof().mType == 0x12 && along != 1)
                for (Object &side : p.o) {
                    side.Roof().mNoEavesX &= 1;
                    side.Roof().mNoEavesY &= 1;
                }
            break;
        }
        DrawPagodaWorld(rng);
        svcfx::gAllocated.clear();
        const PagodaWorld world = gPagoda;
        const Run a = Logged(p.o[0], [&] { originals[which](p.o[0].raw); });
        gPagoda = world;
        const Run b = Logged(p.o[1], [&] {
            if (which == 0) p.o[1].As<cGableRoofType>()->cGableRoofType::BuildHeights();
            else if (which == 1) p.o[1].As<cHalfGableRoofType>()->cHalfGableRoofType::BuildHeights();
            else p.o[1].As<cTallGableRoofType>()->cTallGableRoofType::BuildHeights();
        });
        ++ctx.cases;
        if (!SameRuns(a, b)) ctx.Fail("class %d case %d: calls differ (%d / %d)", which, i, a.count, b.count);
        if (!p.Same()) ctx.Fail("class %d case %d: object or heights differ", which, i);
        const int32_t type = p.o[0].Roof().mType;
        ++paths[which][which == 0 ? type == 0x11 : which == 1 ? type == 0x12 : (p.o[0].Roof().mRidgeAlongX != 0)];
        p.Free();
    }
    CheckCounts(ctx, "gable", paths[0], 2);
    CheckCounts(ctx, "half gable", paths[1], 2);
    CheckCounts(ctx, "tall gable", paths[2], 2);
}

// Slot 14 (the ridge's height): gable shared_vf_7f8300 (the middle height), half gable 0x7f8400 (the larger of the end
// heights), tall gable 0x7f8630 (half the count across the ridge); random heights (NaNs too), pitches, eaves, both x87
// precisions (the eaves' drop is x87). Compared: the result's bits, the calls, the object. Paths: per class, the
// pitch under or over the eaves limit; the half gable's larger end; the tall gable's direction.
DIFF_TEST(GableRoofTypes_RidgeHeight, 0x7f8300)
{
    std::mt19937 rng(0x4c543313);
    using Fn = float(__thiscall *)(void *);
    const Fn originals[3] = {ctx.Original<Fn>(0x7f8300), ctx.Original<Fn>(0x7f8400), ctx.Original<Fn>(0x7f8630)};
    const uint32_t vtables[3] = {kGableVTable, kHalfGableVTable, kTallGableVTable};
    int drops[3][2] = {}, ends[2] = {}, across[2] = {};
    for (int i = 0; i < 30000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = (i >> 1) % 3;
        UseVTable(ctx, vtables[which], false, false, false);
        gCounts[0] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : Count(rng, 0));
        gCounts[1] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : Count(rng, 0));
        Pair p;
        p.Build(rng, 1 + rng() % 30, rng() % 2 != 0);
        p.o[1].Elevation() = p.o[0].Elevation() = RandomHeight(rng);
        float r[2];
        const Run a = Logged(p.o[0], [&] { r[0] = originals[which](p.o[0].raw); });
        const Run b = Logged(p.o[1], [&] {
            if (which == 0) r[1] = p.o[1].As<cGableRoofType>()->cGableRoofType::RidgeHeight();
            else if (which == 1) r[1] = p.o[1].As<cHalfGableRoofType>()->cHalfGableRoofType::RidgeHeight();
            else r[1] = p.o[1].As<cTallGableRoofType>()->cTallGableRoofType::RidgeHeight();
        });
        ++ctx.cases;
        if (Bits(r[0]) != Bits(r[1])) ctx.Fail("class %d case %d: original %08x, ours %08x", which, i, Bits(r[0]), Bits(r[1]));
        if (!SameRuns(a, b)) ctx.Fail("class %d case %d: calls differ", which, i);
        if (!p.Same()) ctx.Fail("class %d case %d: object differs", which, i);
        float pitch;
        std::memcpy(&pitch, &p.o[0].Roof().mPitch, 4);
        ++drops[which][0.499f > pitch];
        const auto &h = p.o[0].Heights();
        if (which == 1) ++ends[h.back() > h.front()];
        if (which == 2) ++across[p.o[0].Roof().mRidgeAlongX != 0];
        p.Free();
    }
    for (int k = 0; k < 3; ++k) CheckCounts(ctx, "drop", drops[k], 2);
    CheckCounts(ctx, "half gable end", ends, 2);
    CheckCounts(ctx, "tall gable direction", across, 2);
}

// Slot 13 (the ridge's edges at a point): gable shared_vf_7fd600 (12 or 3 by the direction), half gable 0x7fd740 (3 or
// 12 by which count is larger); slots 20 and 14 fakes, the ridge's height the vertex's within a few floats, further, or
// anything. Compared: the result, the calls, the object. Paths: per class, vertex not above zero, not at the ridge, each
// answer.
DIFF_TEST(GableRoofTypes_RidgeEdges, 0x7fd600)
{
    std::mt19937 rng(0x4c543314);
    using Fn = uint8_t(__thiscall *)(void *, float, float);
    const Fn originals[2] = {ctx.Original<Fn>(0x7fd600), ctx.Original<Fn>(0x7fd740)};
    const uint32_t vtables[2] = {kGableVTable, kHalfGableVTable};
    int paths[2][4] = {}, acrossSign[2] = {};
    for (int i = 0; i < 40000; ++i) {
        const int which = i & 1;
        UseVTable(ctx, vtables[which], false, true, true);
        gCounts[0] = static_cast<int32_t>(Count(rng, 0));
        gCounts[1] = static_cast<int32_t>(rng() % 4 == 0 ? gCounts[0] : static_cast<int32_t>(Count(rng, 0)));
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        const tRoofObject &roof = o[0].Roof();
        const float lx = std::fmin(roof.mX0, roof.mX1), ly = std::fmin(roof.mY0, roof.mY1);
        const float x = Around(rng, lx, std::fmax(roof.mX0, roof.mX1), 0.25f), y = Around(rng, ly, std::fmax(roof.mY0, roof.mY1), 0.25f);
        // Tiny positive heights too, against tiny negative ridges: the closeness test across the sign.
        const bool tiny = rng() % 6 == 0;
        const float height = tiny ? FromBits(1 + rng() % 40) : rng() % 5 == 0 ? (rng() % 2 ? 0.0f : -1.5f) : RandomHeight(rng);
        for (float &v : gVertexHeights) v = height;
        switch (tiny ? 4 : rng() % 4) {
        case 4: gRidge = FromBits(0x80000000u | rng() % 40); break;
        case 0: gRidge = height; break;
        case 1: gRidge = FromBits(Bits(height) + static_cast<uint32_t>(static_cast<int32_t>(rng() % 80) - 40)); break;
        case 2: gRidge = std::nextafter(height, rng() % 2 ? INFINITY : -INFINITY); break;
        default: gRidge = RandomHeight(rng); break;
        }
        uint8_t r[2];
        const Run a = Logged(o[0], [&] { r[0] = originals[which](o[0].raw, x, y); });
        const Run b = Logged(o[1], [&] {
            r[1] = which == 0 ? o[1].As<cGableRoofType>()->cGableRoofType::RidgeEdges(x, y) : o[1].As<cHalfGableRoofType>()->cHalfGableRoofType::RidgeEdges(x, y);
        });
        ++ctx.cases;
        if (r[0] != r[1]) ctx.Fail("class %d case %d: original %u, ours %u", which, i, r[0], r[1]);
        if (!SameRuns(a, b)) ctx.Fail("class %d case %d: calls differ (%d / %d)", which, i, a.count, b.count);
        if (std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0) ctx.Fail("class %d case %d: object differs", which, i);
        ++paths[which][r[0] == 0 ? (a.count < 2 || !(height > 0.0f) ? 0 : 1) : r[0] == 3 ? 2 : 3];
        if (tiny) ++acrossSign[r[0] != 0];
    }
    CheckCounts(ctx, "gable", paths[0], 4);
    CheckCounts(ctx, "half gable", paths[1], 4);
    CheckCounts(ctx, "close across the sign", acrossSign, 2);
}

// Slot 11 (the surface normal at a point, within a margin): gable shared_vf_7f86d0 (the slope of the half the point is
// in), half gable 0x7f8950 (its one slope); slot 13 a fake. Points around the extents, the margins (negative too: points
// outside both halves). Compared: the result, the normal (filled with the same random bits first), the calls, the object.
// Paths: per class, outside, on the ridge, and each normal (the gable's untouched one too).
DIFF_TEST(GableRoofTypes_SurfaceNormal, 0x7f86d0)
{
    std::mt19937 rng(0x4c543315);
    using Fn = bool(__thiscall *)(void *, float, float, float *, float);
    const Fn originals[2] = {ctx.Original<Fn>(0x7f86d0), ctx.Original<Fn>(0x7f8950)};
    const uint32_t vtables[2] = {kGableVTable, kHalfGableVTable};
    int gablePaths[7] = {}, halfPaths[6] = {};
    for (int i = 0; i < 60000; ++i) {
        const int which = i & 1;
        UseVTable(ctx, vtables[which], true, false, false);
        gEdges = rng() % 5 == 0 ? static_cast<uint8_t>(rng() % 2 ? 3 : rng()) : 0;
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        const tRoofObject &roof = o[0].Roof();
        const float margin = RandomMargin(rng);
        const float x = Around(rng, std::fmin(roof.mX0, roof.mX1), std::fmax(roof.mX0, roof.mX1), margin);
        const float y = Around(rng, std::fmin(roof.mY0, roof.mY1), std::fmax(roof.mY0, roof.mY1), margin);
        float normal[2][3];
        for (float &v : normal[0]) v = FromBits(rng());
        std::memcpy(normal[1], normal[0], sizeof normal[0]);
        const float before[3] = {normal[0][0], normal[0][1], normal[0][2]};
        bool r[2];
        const Run a = Logged(o[0], [&] { r[0] = originals[which](o[0].raw, x, y, normal[0], margin); });
        const Run b = Logged(o[1], [&] {
            r[1] = which == 0 ? o[1].As<cGableRoofType>()->cGableRoofType::SurfaceNormal(x, y, normal[1], margin)
                              : o[1].As<cHalfGableRoofType>()->cHalfGableRoofType::SurfaceNormal(x, y, normal[1], margin);
        });
        ++ctx.cases;
        if (r[0] != r[1]) ctx.Fail("class %d case %d: original %d, ours %d", which, i, r[0], r[1]);
        if (std::memcmp(normal[0], normal[1], sizeof normal[0]) != 0)
            ctx.Fail("class %d case %d: normal (%08x %08x %08x) against (%08x %08x %08x)", which, i, Bits(normal[0][0]), Bits(normal[0][1]),
                     Bits(normal[0][2]), Bits(normal[1][0]), Bits(normal[1][1]), Bits(normal[1][2]));
        if (!SameRuns(a, b)) ctx.Fail("class %d case %d: calls differ (%d / %d)", which, i, a.count, b.count);
        if (std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0) ctx.Fail("class %d case %d: object differs", which, i);
        // The path: 0 outside, 1 on the ridge, 2..5 a slope by its signs (x < 0, x > 0, y < 0, y > 0), 6 untouched.
        int path;
        if (!r[0]) path = 0;
        else if (normal[0][2] == 1.0f) path = 1;
        else if (std::memcmp(normal[0], before, sizeof before) == 0) path = 6;
        else path = normal[0][0] < 0 ? 2 : normal[0][0] > 0 ? 3 : normal[0][1] < 0 ? 4 : 5;
        if (which == 0) ++gablePaths[path];
        else ++halfPaths[path];
    }
    CheckCounts(ctx, "gable", gablePaths, 7);
    CheckCounts(ctx, "half gable", halfPaths, 6);
}
