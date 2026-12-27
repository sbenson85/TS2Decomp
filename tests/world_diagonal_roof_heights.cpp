// Differential tests for the rest of row LT3h2 (lane 261116m; src/world/cBaseDiagonalRoof.cpp, cDiagonalRoofHeights.cpp):
// the diagonal half gable's slots 21 (0x7fe130) and 22 (0x7f7300), the hip builders 0x7f65b0 / 0x7f6790 and the hipped
// and half hipped types' slot 6 (0x7f6090, 0x7f5e70). The fixture is tests/world_diagonal_roof_fixture.h (both sides on
// 0xd8-byte objects with the same bytes, the vertex counts logging fakes) and the pagoda settings world
// (tests/world_pagoda_settings.h, its calls in the roof fixture's log).
#include "world_diagonal_roof_fixture.h"
#include "world_pagoda_settings.h"

#include <new>

// Nested in diagroof so its names (Pair) stay apart from tests/world_diagonal_roof.cpp's.
namespace diagroof {
namespace heights {

using nTSWorld::cDiagonalHalfGableRoofType;
using nTSWorld::cDiagonalHalfHippedRoofType;
using nTSWorld::cDiagonalHippedRoofType;

constexpr int32_t kHalfPagoda = 0x15;
constexpr int32_t kHippedPagoda = 0x13;

// Both sides' objects with the same bytes and each its own heights vector: `start` heights of any bits, capacity `reserve`.
struct Pair {
    Object o[2];
    void Build(std::mt19937 &rng, size_t start, size_t reserve)
    {
        RandomObject(rng, o[0]);
        std::vector<float> values(start);
        for (float &v : values) v = rng() % 4 ? RandomHeight(rng) : FromBits(rng());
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
    bool Same()
    {
        if (std::memcmp(o[0].raw, o[1].raw, 0x40) != 0 || std::memcmp(o[0].raw + 0x4c, o[1].raw + 0x4c, 0xd8 - 0x4c) != 0)
            return false;
        const auto &a = o[0].Heights(), &b = o[1].Heights();
        return a.size() == b.size() && a.capacity() == b.capacity() &&
               (a.empty() || std::memcmp(a.data(), b.data(), a.size() * 4) == 0);
    }
    int FirstDiff()
    {
        int at = 0;
        while (at < 0xd8 && o[0].raw[at] == o[1].raw[at]) ++at;
        return at;
    }
};

// The half gable's eave path: 0 any other type; the half pagoda by +0x2d, then +0x2f (along x) or +0x2e (along y).
int HalfGablePath(Object &o)
{
    const tRoofObject &r = o.Roof();
    if (r.mType != kHalfPagoda) return 0;
    if (r.mRidgeAlongX) return r.mNoEavesY ? 1 : 2;
    return r.mNoEavesX ? 3 : 4;
}

// The half pagoda drawn half the time, its flags 0, 1 or any byte.
void HalfPagodaMaybe(std::mt19937 &rng, Object &o)
{
    if (rng() % 2) o.Roof().mType = kHalfPagoda;
}

// ---- slot 22 of the half gable: the corners set ----

void TestHalfGableSetCorners(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543b01);
    auto orig = ctx.Original<void(__thiscall *)(void *, const float *, const float *)>(0x7f7300);
    int paths[5] = {}, slopes[3] = {};
    for (int i = 0; i < 60000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Object o[2];
        RandomObject(rng, o[0]);
        HalfPagodaMaybe(rng, o[0]);
        if (rng() % 8 == 0) o[0].Roof().mEavesX = SpecialFloat(rng);
        if (rng() % 8 == 0) o[0].Roof().mEavesY = SpecialFloat(rng);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        float a[2], b[2];
        a[0] = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(static_cast<int32_t>(rng() % 120) - 20) * 0.5f;
        a[1] = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(static_cast<int32_t>(rng() % 120) - 20) * 0.5f;
        const float m = RandomLength(rng), n = RandomLength(rng);
        switch (rng() % 5) {
        case 0: b[0] = a[0] + m - n; b[1] = a[1] + m + n; break;
        case 1: b[0] = a[0] + m + n; b[1] = a[1] + m - n; break;
        case 2: b[0] = a[0] + m; b[1] = a[1] + m; break;
        case 3: b[0] = RandomCoordinate(rng); b[1] = RandomCoordinate(rng); break;
        default: b[0] = a[0] - m; b[1] = a[1] + n; break;
        }
        if (rng() % 16 == 0) b[rng() % 2] = SpecialFloat(rng);
        orig(o[0].raw, a, b);
        o[1].As<cDiagonalHalfGableRoofType>()->cDiagonalHalfGableRoofType::SetCorners({a[0], a[1], 0}, {b[0], b[1], 0}); // slot 22 reads no level
        ++ctx.cases;
        if (std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0) {
            int at = 0;
            while (at < 0xd8 && o[0].raw[at] == o[1].raw[at]) ++at;
            ctx.Fail("half vf22 case %d type %x flags %02x %02x %02x a %08x %08x b %08x %08x eaves %08x %08x: objects differ "
                     "from +0x%x",
                     i, o[0].Roof().mType, o[0].Roof().mRidgeAlongX, o[0].Roof().mNoEavesX, o[0].Roof().mNoEavesY, Bits(a[0]),
                     Bits(a[1]), Bits(b[0]), Bits(b[1]), Bits(o[0].Roof().mEavesX), Bits(o[0].Roof().mEavesY), at);
        }
        ++paths[HalfGablePath(o[0])];
        const float dy = b[1] - a[1], dx = b[0] - a[0];
        ++slopes[dy > dx ? 0 : dy != dy || dx != dx ? 2 : 1];
    }
    CheckCounts(ctx, "half vf22 (other type; pagoda +0x2d with +0x2f, without; +0x2e, without)", paths, 5);
    CheckCounts(ctx, "half vf22 (b.y - a.y over b.x - a.x, not, NaN)", slopes, 3);
}

// ---- slot 21 of the half gable: the eaves removed ----

void TestHalfGableRemoveEaves(difftest::Context &ctx)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543b02);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x7fe130);
    int paths[5] = {}, sizes[3] = {};
    for (int i = 0; i < 30000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Pair p;
        const size_t start = rng() % 4 == 0 ? 0 : rng() % 50;
        const size_t reserve = start + (rng() % 2 ? rng() % 30 : 0);
        p.Build(rng, start, reserve);
        HalfPagodaMaybe(rng, p.o[0]);
        if (rng() % 8 == 0) p.o[0].Roof().mEavesX = SpecialFloat(rng);
        if (rng() % 8 == 0) p.o[0].Roof().mEavesY = SpecialFloat(rng);
        std::memcpy(p.o[1].raw, p.o[0].raw, 0x40); // the type and eaves drawn after the copy
        for (int32_t &c : gCounts) c = static_cast<int32_t>(rng() % 8 == 0 ? 33 + rng() % 40 : rng() % 9);
        size_t allocations[2], frees[2];
        Run run[2];
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter counter;
            run[side] = Logged(p.o[side].raw, [&] {
                if (side) p.o[1].As<cDiagonalHalfGableRoofType>()->cDiagonalHalfGableRoofType::RemoveEaves();
                else orig(p.o[0].raw);
            });
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
        }
        ++ctx.cases;
        const size_t want = static_cast<size_t>(gCounts[0]) * static_cast<size_t>(gCounts[1]);
        ++sizes[want < start ? 0 : want <= reserve ? 1 : 2];
        ++paths[HalfGablePath(p.o[0])];
        if (!p.Same() || !SameRuns(run[0], run[1]) || allocations[0] != allocations[1] || frees[0] != frees[1])
            ctx.Fail("half vf21 case %d type %x flags %02x %02x %02x counts %d %d eaves %08x %08x: first byte differing +0x%x, "
                     "sizes %zu %zu, calls %d %d, blocks %zu/%zu %zu/%zu",
                     i, p.o[0].Roof().mType, p.o[0].Roof().mRidgeAlongX, p.o[0].Roof().mNoEavesX, p.o[0].Roof().mNoEavesY,
                     gCounts[0], gCounts[1], Bits(p.o[0].Roof().mEavesX), Bits(p.o[0].Roof().mEavesY), p.FirstDiff(),
                     p.o[0].Heights().size(), p.o[1].Heights().size(), run[0].count, run[1].count, allocations[0], frees[0],
                     allocations[1], frees[1]);
        p.Free();
    }
    CheckCounts(ctx, "half vf21 (other type; pagoda +0x2d with +0x2f, without; +0x2e, without)", paths, 5);
    CheckCounts(ctx, "half vf21 (shrink, within capacity, grow)", sizes, 3);
}

// ---- 0x7f65b0: the hip ----

using HipFn = void(__cdecl *)(uint32_t, uint32_t, std::vector<float> *);

void TestHipHeights(difftest::Context &ctx)
{
    std::mt19937 rng(0x4c543b03);
    auto orig = ctx.Original<HipFn>(0x7f65b0);
    int paths[4] = {};
    for (int i = 0; i < 20000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const uint32_t xs = rng() % 4 == 0 ? 4 * (rng() % 12) + 1 : 1 + rng() % 47;
        const uint32_t ys = rng() % 4 == 0 ? 4 * (rng() % 12) + 1 : 1 + rng() % 47;
        std::vector<float> h[2];
        h[0].resize(xs * ys + rng() % 4);
        for (float &v : h[0]) v = FromBits(rng());
        h[1] = h[0];
        size_t allocations[2], frees[2];
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter counter;
            if (side) nTSWorld::BuildHipHeights(xs, ys, &h[1]);
            else orig(xs, ys, &h[0]);
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
        }
        ++ctx.cases;
        ++paths[(xs & 1) * 2 + (ys & 1)];
        if (std::memcmp(h[0].data(), h[1].data(), h[0].size() * 4) != 0 || allocations[0] != allocations[1] ||
            frees[0] != frees[1]) {
            size_t at = 0;
            while (Bits(h[0][at]) == Bits(h[1][at])) ++at;
            ctx.Fail("7f65b0 %u by %u: heights differ at %zu (%08x, ours %08x), blocks %zu/%zu %zu/%zu", xs, ys, at,
                     Bits(h[0][at]), Bits(h[1][at]), allocations[0], frees[0], allocations[1], frees[1]);
        }
    }
    CheckCounts(ctx, "7f65b0 (xs even, odd; ys even, odd)", paths, 4);
}

// ---- 0x7f6790: the hipped pagoda ----

// An odd vertex count (an even one reads past the samples, an original bug): small, 4 * cells + 1, around the eave's
// cap (half 19.5) and past it.
uint32_t PagodaCount(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 4 * (rng() % 13) + 1;
    case 1: return 37 + 2 * (rng() % 4); // half 18.5 .. 21.5
    case 2: return 1 + 2 * (rng() % 3);
    default: return 1 + 2 * (rng() % 26);
    }
}

// Whether the lift's index (the eave setting doubled past the middle row's start) stays inside xs * ys heights: the
// original does not bound it (an original bug), so the settings world is redrawn until it does.
bool LiftInside(uint32_t xs, uint32_t ys)
{
    const bool service = !gPagoda.serviceNull && gPagoda.handOut;
    float eave = 3.0f;
    if (service && gPagoda.write[3]) std::memcpy(&eave, &gPagoda.answer[3], 4);
    const double at = (static_cast<double>(eave) + static_cast<double>(eave)) + static_cast<double>((ys >> 1) * xs);
    if (!(at > -9.3e18 && at < 9.3e18)) return true; // the conversion's indefinite: index 0
    const int32_t k = static_cast<int32_t>(static_cast<int64_t>(at));
    return k >= 0 && static_cast<uint32_t>(k) < xs * ys;
}

// The eave answer in range, at the edges of the grid, or a special: the settings world's answer 3 replaced now and then.
void DrawPagodaWorldFor(std::mt19937 &rng, uint32_t xs, uint32_t ys)
{
    for (;;) {
        DrawPagodaWorld(rng);
        if (rng() % 3 == 0) {
            const int32_t middle = static_cast<int32_t>((ys >> 1) * xs), size = static_cast<int32_t>(xs * ys);
            float e;
            switch (rng() % 5) {
            case 0: e = static_cast<float>(size - 1 - middle) * 0.5f; break; // the last height
            case 1: e = static_cast<float>(-middle) * 0.5f; break;           // the first
            case 2: e = rng() % 2 ? -0.0f : 0.0f; break;
            case 3: e = static_cast<float>(static_cast<int32_t>(rng() % 17) - 8) * 0.25f; break;
            default: e = SpecialFloat(rng); break;
            }
            std::memcpy(&gPagoda.answer[3], &e, 4);
        }
        if (LiftInside(xs, ys)) return;
    }
}

using PagodaFn = void(__cdecl *)(uint32_t, uint32_t, std::vector<float> *, uint32_t, uint32_t);

void TestHippedPagoda(difftest::Context &ctx)
{
    std::mt19937 rng(0x4c543b04);
    PagodaScope scope;
    auto orig = ctx.Original<PagodaFn>(0x7f6790);
    int paths[4] = {}, worlds[3] = {}, caps[2] = {};
    for (int i = 0; i < 12000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const uint32_t xs = PagodaCount(rng), ys = rng() % 4 == 0 ? xs : PagodaCount(rng);
        const uint32_t eaves = (rng() % 2 ? 1u : rng() % 3 ? 0u : rng() & 0xffu) | (rng() % 2 ? rng() & 0xffffff00u : 0u);
        const uint32_t raised = (rng() % 2 ? 1u : rng() % 3 ? 0u : rng() & 0xffu) | (rng() % 2 ? rng() & 0xffffff00u : 0u);
        std::vector<float> h[2];
        h[0].resize(xs * ys + rng() % 3);
        for (float &v : h[0]) v = rng() % 4 ? RandomHeight(rng) : FromBits(rng());
        h[1] = h[0];
        DrawPagodaWorldFor(rng, xs, ys);
        svcfx::gAllocated.clear();
        const PagodaWorld world = gPagoda;
        ::Run settings[2];
        size_t allocations[2], frees[2];
        for (int side = 0; side < 2; ++side) {
            gPagoda = world;
            ::gCallCount = 0;
            ::gBase = nullptr;
            difftest::AllocationCounter counter;
            if (side) nTSWorld::BuildHippedPagodaHeights(xs, ys, &h[1], eaves, raised);
            else orig(xs, ys, &h[0], eaves, raised);
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
            settings[side].count = ::gCallCount;
            std::memcpy(settings[side].calls, ::gCalls, sizeof ::gCalls);
        }
        ++ctx.cases;
        const bool withEaves = (eaves & 0xff) != 0 && (xs >= 3 || ys >= 3);
        ++paths[withEaves * 2 + ((raised & 0xff) != 0)];
        ++worlds[world.serviceNull ? 0 : world.handOut ? 2 : 1];
        if (withEaves) ++caps[(xs < ys ? xs : ys) > 39];
        if (std::memcmp(h[0].data(), h[1].data(), h[0].size() * 4) != 0 || !::SameRuns(settings[0], settings[1]) ||
            allocations[0] != allocations[1] || frees[0] != frees[1]) {
            size_t at = 0;
            while (at < h[0].size() && Bits(h[0][at]) == Bits(h[1][at])) ++at;
            ctx.Fail("7f6790 case %d %u by %u eaves %x raised %x answers %08x %08x %08x %08x: heights differ at %zu, settings "
                     "calls %d/%d, blocks %zu/%zu %zu/%zu",
                     i, xs, ys, eaves, raised, world.answer[0], world.answer[1], world.answer[2], world.answer[3], at,
                     settings[0].count, settings[1].count, allocations[0], frees[0], allocations[1], frees[1]);
        }
    }
    CheckCounts(ctx, "7f6790 (no eave, eave; raised or not)", paths, 4);
    CheckCounts(ctx, "7f6790 (no service, no settings, settings)", worlds, 3);
    CheckCounts(ctx, "7f6790 (eave below its cap, at it)", caps, 2);
}

// ---- slot 6 of the hipped and half hipped ----

// The hipped's slot 6 (0x7f6090): the hip, or the hipped pagoda for type 0x13 (eaves the +0x2c byte, raised). The half
// hipped's (0x7f5e70): the hip on the grid doubled across +0x2d, the half kept by the rises bytes.
void TestHippedSlot6(difftest::Context &ctx, bool half)
{
    InitFakes(ctx);
    std::mt19937 rng(half ? 0x4c543b06 : 0x4c543b05);
    PagodaScope scope;
    auto orig = ctx.Original<void(__thiscall *)(void *)>(half ? 0x7f5e70 : 0x7f6090);
    int paths[4] = {};
    for (int i = 0; i < 12000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Pair p;
        bool pagoda = false;
        if (half) {
            gCounts[0] = static_cast<int32_t>(rng() % 4 == 0 ? 4 * (rng() % 10) + 1 : 1 + rng() % 30);
            gCounts[1] = static_cast<int32_t>(rng() % 4 == 0 ? 4 * (rng() % 10) + 1 : 1 + rng() % 30);
        } else {
            pagoda = rng() % 2 == 0;
            gCounts[0] = static_cast<int32_t>(pagoda ? PagodaCount(rng) : 1 + rng() % 47);
            gCounts[1] = static_cast<int32_t>(pagoda ? PagodaCount(rng) : 1 + rng() % 47);
        }
        const uint32_t xs = static_cast<uint32_t>(gCounts[0]), ys = static_cast<uint32_t>(gCounts[1]);
        const size_t size = static_cast<size_t>(xs) * ys;
        p.Build(rng, size + rng() % 3, size + 3 + rng() % 8);
        if (!half) {
            for (Object &side : p.o)
                if (pagoda) side.Roof().mType = kHippedPagoda;
                else if (side.Roof().mType == kHippedPagoda) side.Roof().mType = 0x14;
        }
        if (pagoda) DrawPagodaWorldFor(rng, xs, ys);
        else DrawPagodaWorld(rng);
        svcfx::gAllocated.clear();
        const PagodaWorld world = gPagoda;
        ::Run settings[2];
        Run run[2];
        size_t allocations[2], frees[2];
        for (int side = 0; side < 2; ++side) {
            gPagoda = world;
            ::gCallCount = 0;
            ::gBase = nullptr;
            difftest::AllocationCounter counter;
            run[side] = Logged(p.o[side].raw, [&] {
                if (side && half) p.o[1].As<cDiagonalHalfHippedRoofType>()->cDiagonalHalfHippedRoofType::BuildHeights();
                else if (side) p.o[1].As<cDiagonalHippedRoofType>()->cDiagonalHippedRoofType::BuildHeights();
                else orig(p.o[0].raw);
            });
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
            settings[side].count = ::gCallCount;
            std::memcpy(settings[side].calls, ::gCalls, sizeof ::gCalls);
        }
        ++ctx.cases;
        const tRoofObject &r = p.o[0].Roof();
        if (half) ++paths[(r.mRidgeAlongX != 0) * 2 + ((r.mRidgeAlongX ? r.mNoEavesX : r.mNoEavesY) != 0)];
        else ++paths[pagoda * 2 + (r.mHasEaves != 0)];
        if (!SameRuns(run[0], run[1]) || !::SameRuns(settings[0], settings[1]) || !p.Same() || allocations[0] != allocations[1] ||
            frees[0] != frees[1])
            ctx.Fail("%s vf6 case %d type %x flags %02x %02x %02x %02x counts %d %d: first byte differing +0x%x, calls %d/%d, "
                     "settings calls %d/%d, blocks %zu/%zu %zu/%zu",
                     half ? "half hipped" : "hipped", i, r.mType, r.mHasEaves, r.mRidgeAlongX, r.mNoEavesX, r.mNoEavesY, gCounts[0],
                     gCounts[1], p.FirstDiff(), run[0].count, run[1].count, settings[0].count, settings[1].count,
                     allocations[0], frees[0], allocations[1], frees[1]);
        p.Free();
    }
    if (half) CheckCounts(ctx, "half hipped vf6 (along y, x; the far half, the near)", paths, 4);
    else CheckCounts(ctx, "hipped vf6 (hip, pagoda; eaves or not)", paths, 4);
}

} // namespace heights
} // namespace diagroof

// Slot 22 of the diagonal half gable (0x7f7300): random objects (the half pagoda 0x15 half the time, its flags 0, 1 or any
// byte; eaves any, specials), corners as the base's test, a special now and then; both precisions. Compared: the object's
// bytes. Paths: the five eave branches, the corner order's three.
DIFF_TEST(DiagonalRoofHeights_HalfGableSetCorners, 0x7f7300) { diagroof::heights::TestHalfGableSetCorners(ctx); }

// Slot 21 of the diagonal half gable (0x7fe130): as slot 22's objects, a heights vector of any size and capacity, the
// counts small or past it; both precisions. Compared: the object's bytes, the vector (size, capacity, bits), the counts'
// calls, the allocation blocks. Paths: the five eave branches; shrink, within capacity, grow.
DIFF_TEST(DiagonalRoofHeights_HalfGableRemoveEaves, 0x7fe130) { diagroof::heights::TestHalfGableRemoveEaves(ctx); }

// 0x7f65b0 (the hip's heights, the ring index min(i, j) at each vertex and its three mirrors), __cdecl: counts 1 to 47 and
// 4 * cells + 1, heights of any bits, both precisions. Compared: every height's bits, the allocation blocks.
DIFF_TEST(DiagonalRoofHeights_Hip, 0x7f65b0) { diagroof::heights::TestHipHeights(ctx); }

// 0x7f6790 (the hipped pagoda's heights), __cdecl: odd counts (around the eave's cap too), eaves and raised bytes 0, 1, any
// with bits above, heights of any bits, the settings world drawn (NaNs, infinities, zeros, no service, no settings), the
// eave setting kept so the lift's index is inside (or drawn at its edges); both precisions. Compared: every height's bits,
// the settings calls (keys, values, releases), the allocation blocks.
DIFF_TEST(DiagonalRoofHeights_HippedPagoda, 0x7f6790) { diagroof::heights::TestHippedPagoda(ctx); }

// Slot 6 of the diagonal hipped (0x7f6090): the hip (counts 1 to 47) or the hipped pagoda (type 0x13, odd counts, the
// eaves byte any); the settings world drawn. Compared: the object, the vector, the counts' calls and their order, the
// settings calls, the allocation blocks.
DIFF_TEST(DiagonalRoofHeights_HippedSlot6, 0x7f6090) { diagroof::heights::TestHippedSlot6(ctx, false); }

// Slot 6 of the diagonal half hipped (0x7f5e70): counts 1 to 30 and 4 * cells + 1, +0x2d / +0x2e / +0x2f 0, 1 or any
// byte. Compared as the hipped's (the doubled grid's vector freed: the allocation blocks).
DIFF_TEST(DiagonalRoofHeights_HalfHippedSlot6, 0x7f5e70) { diagroof::heights::TestHippedSlot6(ctx, true); }
