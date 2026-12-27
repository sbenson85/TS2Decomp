// Differential tests for the roof cover tests (lane 261116e, scenegraph LT3d, src/sg/RoofCover.*): RoofObjectBounds
// (0x3f1480), IsRoofInnerEdgeOnOtherRoof (0x3edd90), IsRoofPointCovered (0x3ed460) and IsRoofEdgeCovered (0x3ecf00) and
// IsPagodaPointCovered (0x3ed7e0, lane 261116k), on the fakes of tests/sg_roof_cover_fixture.h. Compared per case: the log of every call the code made (the service, the
// world database, the roof manager's slots with their arguments' bits, AddRef / Release), the answer's low byte, *height's
// bits (a sentinel when unwritten), the caller's point, the roof blocks' bytes, the fakes' counts and whether the id
// list's block was freed. The draws: NaNs (of different payloads and signs), infinities, -0, ulp neighbours of the near
// tests' edges (32 ulps around the offsets and 0.5), shared and nudged footprint corners, the own id in the list, ids for
// the same block, empty lists, the list's end moved after it was read, the point rewritten after it was read, the asked roof's corners and offset
// nudged by slots 30 / 35 in one case of three (so the order of the block's reads against those calls shows), its type
// word rewritten by slot 30 in another case of three (the type's read against that call), and in one world of eight slot
// 30's answers and the own offset drawn as quiet NaNs of different payloads together.
#include "sg_roof_cover_fixture.h"

#include "sg/RoofCover.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace {

using namespace sgcover;

constexpr uint32_t kSentinel = 0x5e5e5e5e;

// The words a case passes: the roof id, the point (and a word after it nobody should read), the level, the fifth word.
struct Args {
    uint32_t roofId;
    float point[3];
    int32_t level;
    uint32_t fifth;
};

Args DrawArgs(std::mt19937 &gen)
{
    Args a;
    a.roofId = kIdBase + gen() % kRecords;
    a.level = gen() % 6 ? int32_t(gen() % 4) : int32_t(gen());
    a.point[0] = DrawCoord(gen), a.point[1] = DrawCoord(gen), a.point[2] = Fl(kSentinel);
    static const uint32_t kFifth[] = {0, 0, 1, 0x100, 0xffffff00u, 0x80, 0xffffffffu};
    a.fifth = kFifth[gen() % 7];
    return a;
}

// Picks a corner of the own block or a point on one of its (or another block's) sides now and then.
void PointOnFootprint(std::mt19937 &gen, Args &a)
{
    if (gen() % 3) return;
    const uint8_t *r = gRecords[gen() % 2 ? (a.roofId - kIdBase) % kRecords : gen() % kRecords];
    float c[4];
    std::memcpy(&c[0], r + 8, 4), std::memcpy(&c[1], r + 0xc, 4), std::memcpy(&c[2], r + 0x14, 4), std::memcpy(&c[3], r + 0x18, 4);
    a.point[0] = c[gen() % 2 ? 0 : 2];
    a.point[1] = gen() % 2 ? c[gen() % 2 ? 1 : 3] : DrawCoord(gen);
    if (gen() % 2) std::swap(a.point[0], a.point[1]);
}

struct Outcome {
    uint32_t result;
    uint32_t height;
};

// Runs `cases` draws of one function on both sides; `call(side, args, &height)` returns the answer word.
template <class Call>
void RunCases(difftest::Context &ctx, const char *what, uint32_t salt, uint32_t cases, Call &&call, uint32_t (&paths)[4])
{
    svcfx::AllocatorScope allocator;
    sgroof::Cells cells;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[2];
        Outcome outcome[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + salt);
            Args a = DrawArgs(gen);
            DrawWorld(gen, a.roofId, a.level);
            PointOnFootprint(gen, a);
            gTouchEvery = seed % 3 == 0 ? 2 + seed / 3 % 4 : 0; // after the draws: the cases' worlds stay as they were
            gRetype = seed % 3 == 1;
            BeginSide();
            gPoint = a.point;
            float height = Fl(kSentinel);
            ctx.Mark(side ? "ours" : "original");
            const uint32_t r = call(side, a, &height) & 0xff;
            gPoint = nullptr;
            Blob &b = blobs[side];
            b = svcfx::gEv;
            b.push_back(0xdddd), b.push_back(r), b.push_back(Bits(height));
            for (float f : a.point) b.push_back(Bits(f));
            CaptureWorld(b);
            outcome[side] = {r, Bits(height)};
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, blobs[0], blobs[1], what, seed)) continue;
        // Paths (the original's): 0 false and nothing written, 1 false with the height, 2 true, 3 an empty list.
        if (outcome[0].result) ++paths[2];
        else if (outcome[0].height == kSentinel) ++paths[0];
        else ++paths[1];
        if (gIdCount == 0) ++paths[3];
    }
}

// `writes`: the function writes *height (0x3edd90 has none: its false is path 0).
void CheckPaths(difftest::Context &ctx, const char *what, const uint32_t (&paths)[4], bool writes)
{
    static const char *const kNames[4] = {"false (nothing written)", "false (height written)", "true", "empty list"};
    for (int i = 0; i < 4; ++i) {
        if (i == 1 && !writes) continue;
        if (paths[i] < 40) ctx.Fail("%s: path %s hit %u times (under 40)", what, kNames[i], paths[i]);
    }
}

} // namespace

// ---- 0x3f1480 ----

DIFF_TEST(sg_roof_cover_bounds, 0x3f1480)
{
    using Fn = void(__cdecl *)(const void *, float *, float *, float *, float *);
    auto original = ctx.Original<Fn>(0x3f1480);
    uint32_t nanPicks = 0;
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3f1480u);
        DrawRecord(gen, 0, 0);
        const unsigned alias = gen() % 6; // 0: all four outputs the same word
        uint32_t out[2][4];
        for (int side = 0; side < 2; ++side) {
            for (uint32_t &w : out[side]) w = kSentinel;
            float *o = reinterpret_cast<float *>(out[side]);
            float *p[4] = {&o[0], &o[1], &o[2], &o[3]};
            if (alias == 0) p[1] = p[2] = p[3] = p[0];
            if (side) nTSSG::RoofObjectBounds(reinterpret_cast<const nTSWorld::tRoofObject *>(gRecords[0]), p[0], p[1], p[2], p[3]);
            else original(gRecords[0], p[0], p[1], p[2], p[3]);
        }
        ++ctx.cases;
        if (std::memcmp(out[0], out[1], sizeof out[0]) != 0)
            ctx.Fail("seed %u: %08x %08x %08x %08x vs %08x %08x %08x %08x", seed, out[0][0], out[0][1], out[0][2], out[0][3],
                     out[1][0], out[1][1], out[1][2], out[1][3]);
        float c[4];
        std::memcpy(c, gRecords[0] + 8, 8), std::memcpy(c + 2, gRecords[0] + 0x14, 8);
        nanPicks += std::isnan(c[0]) || std::isnan(c[2]);
    }
    if (nanPicks < 40) ctx.Fail("path: NaN corners hit %u times (under 40)", nanPicks);
}

// ---- 0x3edd90 ----

DIFF_TEST(sg_roof_cover_inner_edge, 0x3edd90)
{
    using Fn = uint32_t(__cdecl *)(uint32_t, const float *, int32_t);
    auto original = ctx.Original<Fn>(0x3edd90);
    uint32_t paths[4] = {};
    RunCases(ctx, "inner edge", 0x3edd90u, 30000, [&](int side, const Args &a, float *) -> uint32_t {
        return side ? uint32_t(nTSSG::IsRoofInnerEdgeOnOtherRoof(a.roofId, a.point, a.level)) : original(a.roofId, a.point, a.level);
    }, paths);
    CheckPaths(ctx, "inner edge", paths, false);
}

// ---- 0x3ed460 ----

DIFF_TEST(sg_roof_cover_point, 0x3ed460)
{
    using Fn = uint32_t(__cdecl *)(uint32_t, const float *, int32_t, float *, uint32_t);
    auto original = ctx.Original<Fn>(0x3ed460);
    uint32_t paths[4] = {};
    RunCases(ctx, "point", 0x3ed460u, 30000, [&](int side, const Args &a, float *height) -> uint32_t {
        return side ? uint32_t(nTSSG::IsRoofPointCovered(a.roofId, a.point, a.level, height, a.fifth))
                    : original(a.roofId, a.point, a.level, height, a.fifth);
    }, paths);
    CheckPaths(ctx, "point", paths, true);
}

// ---- 0x3ecf00 ----

DIFF_TEST(sg_roof_cover_edge, 0x3ecf00)
{
    using Fn = uint32_t(__cdecl *)(uint32_t, const float *, int32_t, float *, uint32_t);
    auto original = ctx.Original<Fn>(0x3ecf00);
    uint32_t paths[4] = {};
    RunCases(ctx, "edge", 0x3ecf00u, 30000, [&](int side, const Args &a, float *height) -> uint32_t {
        return side ? uint32_t(nTSSG::IsRoofEdgeCovered(a.roofId, a.point, a.level, height, a.fifth))
                    : original(a.roofId, a.point, a.level, height, a.fifth);
    }, paths);
    CheckPaths(ctx, "edge", paths, true);
}

// ---- 0x3ed7e0 (lane 261116k): the pagoda's point test; no height, the fifth word not passed (the fourth drawn) ----

DIFF_TEST(sg_roof_cover_pagoda, 0x3ed7e0)
{
    using Fn = uint32_t(__cdecl *)(uint32_t, const float *, int32_t, uint32_t);
    auto original = ctx.Original<Fn>(0x3ed7e0);
    uint32_t paths[4] = {};
    RunCases(ctx, "pagoda", 0x3ed7e0u, 30000, [&](int side, const Args &a, float *) -> uint32_t {
        return side ? uint32_t(nTSSG::IsPagodaPointCovered(a.roofId, a.point, a.level, a.fifth))
                    : original(a.roofId, a.point, a.level, a.fifth);
    }, paths);
    CheckPaths(ctx, "pagoda", paths, false);
}
