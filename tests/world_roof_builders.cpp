// Differential tests for the pagoda roofs' height builders, their Bezier curve and the x87 2D dot product (lane 261116b;
// src/world/RoofHeightBuilders.cpp, src/compgeom/Dot2.cpp). The builders read three settings through the settings
// service (tests/world_pagoda_settings.h: the getter stood in on both sides, the fakes log every call); everything else
// they call (the curve 0x800280, the key string 0x1773e0, its buffer's free 0x152b80, operator new[] / delete[], the
// release 0x1cbd79) runs as each side has it: the image's on the original's side, ours on ours.
#include "world_pagoda_settings.h"

#include "compgeom/Dot2.h"

#include <algorithm>

namespace {

uint32_t NaNBits(std::mt19937 &rng)
{
    return rng() % 2 ? 0x7fc00000u | (rng() & 0x803fffffu) : 0x7f800001u | (rng() & 0x803ffffeu);
}

// A float for the curve and dot tests, as bits: NaNs (each operand often, so pairs of different payloads meet),
// infinities, zeros, denormals, any bits, or a value around the roofs' sizes.
uint32_t OperandBits(std::mt19937 &rng, float scale)
{
    switch (rng() % 14) {
    case 0:
    case 1:
    case 2: return NaNBits(rng);
    case 3: return (rng() & 0x80000000u) | 0x7f800000u;
    case 4: return rng() & 0x80000000u;
    case 5: return (rng() & 0x80000000u) | (rng() & 0x007fffffu);
    case 6: return rng();
    case 7: return Bits(static_cast<float>(rng() % 27) * 0.5f);
    default: return Bits(static_cast<float>(static_cast<int32_t>(rng() % 20001) - 10000) / 10000.0f * scale);
    }
}

// A flag byte as the builders get it: 0 or 1 mostly, any byte sometimes, random bits above.
uint32_t FlagArg(std::mt19937 &rng)
{
    const uint32_t low = rng() % 4 == 0 ? (rng() & 0xff) : rng() % 2;
    return (rng() % 2 ? rng() & 0xffffff00u : 0) | low;
}

// A flag word whose low byte (the one the builders test) is zero under non-zero high bytes, or the reverse.
uint32_t HighBytesOnly(std::mt19937 &rng) { return (rng() | 0x100u) & 0xffffff00u; }
uint32_t LowByteOnly(std::mt19937 &rng) { return 1 + rng() % 255; }

// ---- the ordered heap log (as tests/sg_composited_texture_factories.cpp's): every allocation in order by size, every
// free by the number of the block it frees (the newest allocation at that address; kOldBlock for one from before), so
// the order of the builders' last two frees (the curve, then the samples) is compared, not only their sizes. A fixed
// array: nothing allocates in a callback.
constexpr uint32_t kAllocTag = 0xa110c000u, kFreeTag = 0xf4ee0000u, kResizeTag = 0x4e510000u, kOldBlock = 0xffffu;
constexpr unsigned kMaxHeapEvents = 32;
struct HeapEvent {
    uint32_t tag, word;
    uintptr_t at;
};
HeapEvent gHeapLog[kMaxHeapEvents];
unsigned gHeapCount;
bool gHeapOverflow;

void HeapRecord(uint32_t tag, uint32_t word, void *p)
{
    if (gHeapCount == kMaxHeapEvents) return void(gHeapOverflow = true);
    gHeapLog[gHeapCount++] = {tag, word, uintptr_t(p)};
}
uint32_t HeapBlockAt(void *p)
{
    for (unsigned k = gHeapCount; k-- > 0;)
        if (gHeapLog[k].tag == kAllocTag && gHeapLog[k].at == uintptr_t(p)) {
            uint32_t number = 0;
            for (unsigned j = 0; j < k; ++j) number += gHeapLog[j].tag == kAllocTag;
            return number;
        }
    return kOldBlock;
}
void HeapLogAllocated(void *p, size_t bytes) { HeapRecord(kAllocTag, uint32_t(bytes), p); }
void HeapLogResized(void *p, size_t bytes) { HeapRecord(kResizeTag | HeapBlockAt(p), uint32_t(bytes), p); }
void HeapLogFreed(void *p) { HeapRecord(kFreeTag, HeapBlockAt(p), p); }
const difftest::HeapWatcher gHeapLogWatcher{&HeapLogAllocated, &HeapLogResized, &HeapLogFreed};

// One side's run of a builder: the calls (service, slot 5, the reads, the release), the heap blocks and bytes it
// left, the sizes of the blocks it freed, whether each heap key buffer was freed, and the ordered heap log.
struct BuildRun {
    Run run;
    long long blocks, bytes;
    size_t freedSizes[8];
    size_t freed;
    bool keysFreed[4];
    size_t keys;
    uint32_t heapLog[kMaxHeapEvents][2]; // tag, word
    unsigned heapCount;
    bool heapOverflow;
};

template <typename Fn> BuildRun RunBuilder(const PagodaWorld &world, Fn fn)
{
    gPagoda = world;
    svcfx::gAllocated.clear();
    BuildRun r{};
    Object scratch{};
    r.run = Logged(scratch, [&] {
        difftest::AllocationCounter heap;
        difftest::FreeRecorder frees;
        gHeapCount = 0, gHeapOverflow = false;
        difftest::WatchHeap(&gHeapLogWatcher);
        fn();
        difftest::WatchHeap(nullptr);
        frees.Stop();
        heap.Stop();
        r.blocks = heap.Blocks();
        r.bytes = heap.Bytes();
        r.freed = frees.SortedSizes(r.freedSizes, 8);
    });
    r.keys = std::min<size_t>(svcfx::gAllocated.size(), 4);
    for (size_t i = 0; i < r.keys; ++i) r.keysFreed[i] = svcfx::BlockFreed(svcfx::gAllocated[i]);
    r.heapCount = gHeapCount, r.heapOverflow = gHeapOverflow;
    for (unsigned i = 0; i < gHeapCount; ++i) r.heapLog[i][0] = gHeapLog[i].tag, r.heapLog[i][1] = gHeapLog[i].word;
    return r;
}

bool SameBuild(const BuildRun &a, const BuildRun &b)
{
    return SameRuns(a.run, b.run) && a.blocks == b.blocks && a.bytes == b.bytes && a.freed == b.freed &&
           std::equal(a.freedSizes, a.freedSizes + std::min<size_t>(a.freed, 8), b.freedSizes) && a.keys == b.keys &&
           std::equal(a.keysFreed, a.keysFreed + a.keys, b.keysFreed) && !a.heapOverflow && !b.heapOverflow &&
           a.heapCount == b.heapCount && std::memcmp(a.heapLog, b.heapLog, sizeof(a.heapLog[0]) * a.heapCount) == 0;
}

} // namespace

// 0x800280 (a quadratic Bezier curve's point, __cdecl): random control points and t, any of them a NaN often (quiet or
// signalling, both signs, any payload), infinities, zeros, denormals, any bits. Compared: both written floats' bits,
// the returned pointer, the rest of the output buffer.
DIFF_TEST(RoofBezierPoint, 0x800280)
{
    std::mt19937 rng(0x4c543b01);
    auto original = ctx.Original<float *(__cdecl *)(float *, const float *, float)>(0x800280);
    int nans = 0;
    for (int i = 0; i < 60000; ++i) {
        uint32_t curve[6];
        for (uint32_t &c : curve) c = OperandBits(rng, 20.0f);
        if (rng() % 3 == 0) curve[0] = curve[1] = 0; // the builders' start
        const uint32_t tBits = rng() % 3 == 0 ? OperandBits(rng, 1.5f) : Bits(static_cast<float>(rng() % 14) / 13.0f);
        float t;
        std::memcpy(&t, &tBits, 4);
        float curveF[6];
        std::memcpy(curveF, curve, sizeof curve);
        uint32_t out[2][4];
        for (int k = 0; k < 4; ++k) out[0][k] = out[1][k] = rng();
        float *r0 = original(reinterpret_cast<float *>(out[0]), curveF, t);
        float *r1 = nTSWorld::RoofBezierPoint(reinterpret_cast<float *>(out[1]), curveF, t);
        ++ctx.cases;
        if (r0 != reinterpret_cast<float *>(out[0]) || r1 != reinterpret_cast<float *>(out[1]))
            ctx.Fail("case %d: the returned pointer is not the output", i);
        if (std::memcmp(out[0], out[1], sizeof out[0]) != 0)
            ctx.Fail("case %d: original %08x %08x, ours %08x %08x", i, out[0][0], out[0][1], out[1][0], out[1][1]);
        nans += (out[0][0] & 0x7fffffffu) > 0x7f800000u;
    }
    if (nans < 1000) ctx.Fail("only %d NaN results", nans);
}

// 0x19d250 (the x87 2D dot product, __cdecl, st0): random pairs at both x87 precisions, each component a NaN often
// (pairs of NaNs in one product and across the sum, signalling in memory against quiet in the register), infinities,
// zeros, denormals, any bits. Compared: the double's bits.
DIFF_TEST(Dot2X87, 0x19d250)
{
    std::mt19937 rng(0x4c543b02);
    auto original = ctx.Original<double(__cdecl *)(const float *, const float *)>(0x19d250);
    for (int i = 0; i < 80000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        uint32_t a[2], b[2];
        for (uint32_t &v : a) v = OperandBits(rng, 1000.0f);
        for (uint32_t &v : b) v = OperandBits(rng, 1000.0f);
        float af[2], bf[2];
        std::memcpy(af, a, 8);
        std::memcpy(bf, b, 8);
        const double r0 = original(af, bf);
        const double r1 = nGZCompGeom::Dot2X87(af, bf);
        ++ctx.cases;
        uint64_t b0, b1;
        std::memcpy(&b0, &r0, 8);
        std::memcpy(&b1, &r1, 8);
        if (b0 != b1)
            ctx.Fail("case %d (%s): a %08x %08x b %08x %08x: original %016llx, ours %016llx", i, i & 1 ? "24" : "53", a[0],
                     a[1], b[0], b[1], b0, b1);
    }
}

// 0x7feb60 (the pagoda heights) and 0x7ff150 (the half pagoda's), __cdecl: vertex counts along the curve 1..13 odd for
// the pagoda (an even count reads past its samples: ORIGINAL-BUG), 0..13 for the half pagoda; across 0..13; the flag
// bytes any value with random bits above (the half pagoda's rises bytes 0 / 1 unless the count along is 1: other
// values read past its samples); the settings world drawn (no service, no settings object, each read answered or not,
// NaNs and the rest). Compared: every height (the vectors filled with the same random bits first), the calls (the
// getter, slot 5 with its ids, each read's key and Any, the release), the heap blocks and bytes left, the sizes of the
// blocks freed, the key buffers freed, the ordered heap log (so the curve is freed before the samples). Paths:
// direction, raised, eaves, each of those two split (high bytes only, low byte only), settings object or not, per builder.
DIFF_TEST(PagodaHeights, 0x7feb60)
{
    std::mt19937 rng(0x4c543b03);
    PagodaScope scope;
    auto pagoda = ctx.Original<void(__cdecl *)(uint32_t, uint32_t, uint32_t, std::vector<float> *, uint32_t, uint32_t)>(0x7feb60);
    auto half = ctx.Original<void(__cdecl *)(uint32_t, uint32_t, uint32_t, std::vector<float> *, uint32_t, uint32_t, uint32_t,
                                             uint32_t)>(0x7ff150);
    int along[2][2] = {}, raisedPath[2][2] = {}, eavesPath[2][2] = {}, settingsPath[2][2] = {}, splitRaised[2][2] = {},
        splitEaves[2][2] = {};
    for (int i = 0; i < 16000; ++i) {
        const bool isHalf = (i & 1) != 0;
        DrawPagodaWorld(rng);
        const uint32_t alongY = FlagArg(rng);
        uint32_t raised = FlagArg(rng), eaves = FlagArg(rng);
        // The builders test the low bytes only: a third of the case pairs split each word (low byte zero under set high
        // bytes, or set under zero high bytes), in every combination, so a word read is seen.
        switch ((i >> 1) % 6) {
        case 2: raised = HighBytesOnly(rng), eaves = LowByteOnly(rng); break;
        case 3: raised = LowByteOnly(rng), eaves = HighBytesOnly(rng); break;
        case 4: raised = HighBytesOnly(rng), eaves = HighBytesOnly(rng); break;
        case 5: raised = LowByteOnly(rng), eaves = LowByteOnly(rng); break;
        default: break;
        }
        uint32_t risesX = FlagArg(rng), risesY = FlagArg(rng);
        const uint32_t n = isHalf ? rng() % 14 : 1 + 2 * (rng() % 7);
        const uint32_t across = rng() % 14;
        const bool byY = (alongY & 0xff) != 0;
        const uint32_t xs = byY ? across : n, ys = byY ? n : across;
        if (n != 1) {
            risesX = (risesX & 0xffffff00u) | (risesX & 1);
            risesY = (risesY & 0xffffff00u) | (risesY & 1);
        }
        std::vector<float> h[2];
        h[0].resize(static_cast<size_t>(xs) * ys);
        for (float &v : h[0]) v = FromBits(rng());
        h[1] = h[0];
        const PagodaWorld world = gPagoda;
        BuildRun r[2];
        if (isHalf) {
            r[0] = RunBuilder(world, [&] { half(xs, ys, alongY, &h[0], risesX, risesY, raised, eaves); });
            r[1] = RunBuilder(world, [&] { nTSWorld::BuildHalfPagodaHeights(xs, ys, alongY, &h[1], risesX, risesY, raised, eaves); });
        } else {
            r[0] = RunBuilder(world, [&] { pagoda(xs, ys, alongY, &h[0], raised, eaves); });
            r[1] = RunBuilder(world, [&] { nTSWorld::BuildPagodaHeights(xs, ys, alongY, &h[1], raised, eaves); });
        }
        ++ctx.cases;
        if (!h[0].empty() && std::memcmp(h[0].data(), h[1].data(), h[0].size() * 4) != 0) {
            size_t k = 0;
            while (Bits(h[0][k]) == Bits(h[1][k])) ++k;
            ctx.Fail("%s case %d %ux%u along %08x raised %08x eaves %08x: height %u original %08x ours %08x", isHalf ? "half" : "pagoda",
                     i, xs, ys, alongY, raised, eaves, static_cast<uint32_t>(k), Bits(h[0][k]), Bits(h[1][k]));
        }
        if (!SameBuild(r[0], r[1]))
            ctx.Fail("%s case %d: calls or heap differ (calls %d / %d, blocks %lld / %lld, freed %u / %u)", isHalf ? "half" : "pagoda", i,
                     r[0].run.count, r[1].run.count, r[0].blocks, r[1].blocks, static_cast<uint32_t>(r[0].freed),
                     static_cast<uint32_t>(r[1].freed));
        ++along[isHalf][byY];
        ++raisedPath[isHalf][(raised & 0xff) != 0];
        ++eavesPath[isHalf][(eaves & 0xff) != 0];
        ++settingsPath[isHalf][!world.serviceNull && world.handOut];
        if ((raised & 0xff) == 0 && raised != 0) ++splitRaised[isHalf][0];
        if ((raised & 0xff) != 0 && raised < 0x100) ++splitRaised[isHalf][1];
        if ((eaves & 0xff) == 0 && eaves != 0) ++splitEaves[isHalf][0];
        if ((eaves & 0xff) != 0 && eaves < 0x100) ++splitEaves[isHalf][1];
    }
    for (int k = 0; k < 2; ++k) {
        CheckCounts(ctx, "direction", along[k], 2);
        CheckCounts(ctx, "raised", raisedPath[k], 2);
        CheckCounts(ctx, "eaves", eavesPath[k], 2);
        CheckCounts(ctx, "settings", settingsPath[k], 2);
        CheckCounts(ctx, "raised split (high bytes only, low byte only)", splitRaised[k], 2);
        CheckCounts(ctx, "eaves split (high bytes only, low byte only)", splitEaves[k], 2);
    }
}

// 0x7ff860 (the pagoda curve's samples, __cdecl; the pagoda octagon's heights, lane 261212r): counts 0..40 (0 divides
// by zero: the step is infinite and nothing is sampled), run and rise any bits (NaNs, infinities, zeros, denormals) or
// around the roofs' sizes, the flag any byte with random bits above (split as the builders' tests are), the settings
// world drawn. Compared: every returned sample's bits, the calls (getter, slot 5, each read's key and Any, the
// release), the heap left (the samples block) and freed (the curve), the ordered heap log. Paths: raised, settings
// object or not, count zero or not.
DIFF_TEST(PagodaCurve, 0x7ff860)
{
    std::mt19937 rng(0x7ff86001);
    PagodaScope scope;
    auto curve = ctx.Original<float *(__cdecl *)(uint32_t, float, float, uint32_t)>(0x7ff860);
    int raisedPath[2] = {}, settingsPath[2] = {}, emptyPath[2] = {}, split[2] = {};
    for (int i = 0; i < 16000; ++i) {
        DrawPagodaWorld(rng);
        uint32_t raised = FlagArg(rng);
        if (i % 5 == 3) raised = HighBytesOnly(rng);
        if (i % 5 == 4) raised = LowByteOnly(rng);
        const uint32_t count = rng() % 8 == 0 ? 0 : 1 + rng() % 40;
        const float run = FromBits(OperandBits(rng, 12.0f)), rise = FromBits(OperandBits(rng, 6.0f));
        const PagodaWorld world = gPagoda;
        float *samples[2] = {};
        BuildRun r[2];
        r[0] = RunBuilder(world, [&] { samples[0] = curve(count, run, rise, raised); });
        r[1] = RunBuilder(world, [&] { samples[1] = nTSWorld::PagodaCurve(count, run, rise, raised); });
        ++ctx.cases;
        if (count && std::memcmp(samples[0], samples[1], count * sizeof(float)) != 0) {
            uint32_t k = 0;
            while (Bits(samples[0][k]) == Bits(samples[1][k])) ++k;
            ctx.Fail("case %d count %u run %08x rise %08x raised %08x: sample %u original %08x ours %08x", i, count, Bits(run),
                     Bits(rise), raised, k, Bits(samples[0][k]), Bits(samples[1][k]));
        }
        if (!SameBuild(r[0], r[1]))
            ctx.Fail("case %d: calls or heap differ (calls %d / %d, blocks %lld / %lld, freed %u / %u)", i, r[0].run.count,
                     r[1].run.count, r[0].blocks, r[1].blocks, static_cast<uint32_t>(r[0].freed), static_cast<uint32_t>(r[1].freed));
        ::operator delete[](samples[0]);
        ::operator delete[](samples[1]);
        ++raisedPath[(raised & 0xff) != 0];
        ++settingsPath[!world.serviceNull && world.handOut];
        ++emptyPath[count == 0];
        if ((raised & 0xff) == 0 && raised != 0) ++split[0];
        if ((raised & 0xff) != 0 && raised < 0x100) ++split[1];
    }
    CheckCounts(ctx, "raised", raisedPath, 2);
    CheckCounts(ctx, "settings", settingsPath, 2);
    CheckCounts(ctx, "count zero", emptyPath, 2);
    CheckCounts(ctx, "raised split (high bytes only, low byte only)", split, 2);
}
