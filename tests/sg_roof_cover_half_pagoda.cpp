// Differential test for the half pagoda's roof cover test IsHalfPagodaPointCovered (0x3eda60, lane 261117i, scenegraph
// LT3j6, src/sg/RoofCoverHalfPagoda.*), on the fakes of tests/sg_roof_cover_fixture.h, as tests/sg_roof_cover.cpp runs
// its siblings. Compared per case: the log of every call (the service, the world database, the roof manager's slots
// with their arguments' bits, AddRef / Release), the answer's low byte, a sentinel height word nobody writes, the
// caller's point, the roof blocks' bytes, the fakes' counts and whether the id list's block was freed. The draws are the
// fixture's: NaNs of different payloads, infinities, -0, ulp neighbours of the near test's edge (32 ulps around the
// offsets), shared footprints, the own id in the list, empty lists, the list's end moved after it was read, the point
// rewritten after it was read, the asked roof's corners and offset nudged by slots 30 / 35 in one case of three and its
// type word rewritten by slot 30 in another (so each re-read of a block against those calls shows).
#include "sg_roof_cover_fixture.h"

#include "sg/RoofCoverHalfPagoda.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace {

using namespace sgcover;

constexpr uint32_t kSentinel = 0x5e5e5e5e;

struct Args {
    uint32_t roofId;
    float point[3];
    int32_t level;
    uint32_t fourth;
};

Args DrawArgs(std::mt19937 &gen)
{
    Args a;
    a.roofId = kIdBase + gen() % kRecords;
    a.level = gen() % 6 ? int32_t(gen() % 4) : int32_t(gen());
    a.point[0] = DrawCoord(gen), a.point[1] = DrawCoord(gen), a.point[2] = Fl(kSentinel);
    static const uint32_t kFourth[] = {0, 0, 1, 0x100, 0xffffff00u, 0x80, 0xffffffffu};
    a.fourth = kFourth[gen() % 7];
    return a;
}

// A corner of the own block or a point on one of its (or another block's) sides now and then.
void PointOnFootprint(std::mt19937 &gen, Args &a)
{
    if (gen() % 3) return;
    const uint8_t *r = gRecords[gen() % 2 ? (a.roofId - kIdBase) % kRecords : gen() % kRecords];
    float c[4];
    std::memcpy(&c[0], r + 8, 4), std::memcpy(&c[1], r + 0xc, 4), std::memcpy(&c[2], r + 0x14, 4),
        std::memcpy(&c[3], r + 0x18, 4);
    a.point[0] = c[gen() % 2 ? 0 : 2];
    a.point[1] = gen() % 2 ? c[gen() % 2 ? 1 : 3] : DrawCoord(gen);
    if (gen() % 2) std::swap(a.point[0], a.point[1]);
}

// Some worlds lean on the half pagoda's own tests: every record a gable kind (10, 11, 13) or a diagonal one, levels
// around the asked one, the own block's offset copied into the others (the diagonal same-offset rise).
void LeanWorld(std::mt19937 &gen, uint32_t roofId, int32_t level)
{
    const unsigned mode = gen() % 4;
    if (mode == 0) return;
    static const int32_t kKinds[] = {10, 11, 13, 12, 14, 19, 20, 21, 10, 11};
    float ownOffset;
    std::memcpy(&ownOffset, gRecords[(roofId - kIdBase) % kRecords] + 0x28, 4);
    for (unsigned i = 0; i < kRecords; ++i) {
        uint8_t *r = gRecords[i];
        if (mode != 3) PutWord(r, 0x20, uint32_t(kKinds[gen() % 10]));
        if (gen() % 2) PutWord(r, 0x10, uint32_t(level + int32_t(gen() % 3) - 1));
        if (mode == 2 && gen() % 2) r[0x25] = gRecords[(roofId - kIdBase) % kRecords][0x25]; // the same flag25
        else if (mode == 2 && gen() % 3 == 0) r[0x25] = uint8_t(gen() % 2 ? 0 : 1 + gen() % 255);
        if (gen() % 2) sgroof::PutFloat(r, 0x28, ownOffset);
    }
}

} // namespace

DIFF_TEST(sg_roof_cover_half_pagoda, 0x3eda60)
{
    using Fn = uint32_t(__cdecl *)(uint32_t, const float *, int32_t, uint32_t);
    auto original = ctx.Original<Fn>(0x3eda60);
    svcfx::AllocatorScope allocator;
    sgroof::Cells cells;
    uint32_t trues = 0, falses = 0, empty = 0, missed = 0;
    for (uint32_t seed = 0; seed < 40000; ++seed) {
        Blob blobs[2];
        uint32_t result[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + 0x3eda60u);
            Args a = DrawArgs(gen);
            DrawWorld(gen, a.roofId, a.level);
            LeanWorld(gen, a.roofId, a.level);
            PointOnFootprint(gen, a);
            gTouchEvery = seed % 3 == 0 ? 2 + seed / 3 % 4 : 0; // after the draws: the worlds stay as they were
            gRetype = seed % 3 == 1;
            BeginSide();
            gPoint = a.point;
            uint32_t after = kSentinel; // the word after the arguments: nobody writes it
            ctx.Mark(side ? "ours" : "original");
            const uint32_t r = (side ? uint32_t(nTSSG::IsHalfPagodaPointCovered(a.roofId, a.point, a.level, a.fourth))
                                     : original(a.roofId, a.point, a.level, a.fourth)) &
                               0xff;
            gPoint = nullptr;
            Blob &b = blobs[side];
            b = svcfx::gEv;
            b.push_back(0xdddd), b.push_back(r), b.push_back(after);
            for (float f : a.point) b.push_back(Bits(f));
            CaptureWorld(b);
            result[side] = r;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "half pagoda", seed)) continue;
        if (result[0]) ++trues;
        else ++falses;
        if (gIdCount == 0) ++empty;
        // the roof manager said the roof does not hold the point: no id list asked for
        bool listed = false;
        for (uint32_t w : blobs[0]) listed |= w == (evRoofSlot | 26);
        if (!listed) ++missed;
    }
    const uint32_t counts[4] = {trues, falses, empty, missed};
    static const char *const kNames[4] = {"true", "false", "empty list", "not held"};
    for (int i = 0; i < 4; ++i)
        if (counts[i] < 40) ctx.Fail("path %s hit %u times (under 40)", kNames[i], counts[i]);
}
