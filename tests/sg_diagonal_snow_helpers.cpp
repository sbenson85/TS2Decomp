// Differential tests for the diagonal snow roofs' helpers (lane 261117j, scenegraph row LT3j6;
// src/sg/DiagonalSnowTopFaces.cpp):
//
// - SnowGridSide (0x3ec630): x and y from a list around both thresholds (0 and (size - 1) - inset: the float each side,
//   zeros of both signs, denormals, infinities, quiet and signalling NaNs of both signs) with sizes and insets from
//   their own lists (NaNs among them), every pair of the list for (x, y) on drawn sizes, then drawn quintuples, in five
//   float modes. Each answer, NaN in each argument and -0 counted. The hook's shim (SnowGridSideKeepingRegisters) and
//   the original are each called from inline asm with sentinels in ecx, edx, ebx, esi, edi and xmm3-7: the answer and
//   edx, ebx, esi, edi, xmm5-7 after the call compared (the image's callers keep edx and xmm5-7 live across it).
// - RoofEdgeSharedWithLowerId (0x3ec7a0) and RoofTriangleSharedWithLowerId (0x3ecaf0) on the roof cover fakes
//   (tests/sg_roof_cover_fixture.h), slot 30 wrapped: it can move the id list's end over its spare ids at a drawn call
//   (the list's ends' reads against the own height's call) and rewrite a point after a drawn call (the points' copies).
//   One point is the fixture's moving point (rewritten by slot 26: the copies after the list). Compared per case: the
//   log (every slot call with its arguments' bits, AddRef / Release, the service), the answer's low byte, the points,
//   the fakes' counts, the list block's freeing, and the heap's blocks and allocations (the sets' nodes and heads, the
//   unused corner records). Paths from the original's calls: an empty set, an empty first (and second) intersection,
//   the lowest shared id at or above the own one, true; an empty list; the list's end moved.
#include "sg_roof_cover_fixture.h"

#include "sg/DiagonalSnowTopFaces.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <set>
#include <xmmintrin.h>

namespace {

using namespace sgcover;

// ---- float modes ----

struct Rounding {
    unsigned savedX87 = 0, savedSse = 0;
    unsigned mxcsr = 0;
    explicit Rounding(unsigned rc)
    {
        mxcsr = _mm_getcsr();
        __control87_2(0, 0, &savedX87, &savedSse);
        unsigned x87, sse;
        __control87_2(rc, _MCW_RC, &x87, &sse);
    }
    ~Rounding()
    {
        unsigned x87;
        __control87_2(savedX87, _MCW_RC, &x87, nullptr);
        _mm_setcsr(mxcsr);
    }
    Rounding(const Rounding &) = delete;
    Rounding &operator=(const Rounding &) = delete;
};

struct FloatMode {
    difftest::X87Pc precision;
    unsigned rounding;
    const char *name;
};
constexpr FloatMode kModes[5] = {
    {difftest::X87Pc::Bits53, _RC_NEAR, "53-bit nearest"}, {difftest::X87Pc::Bits24, _RC_NEAR, "24-bit nearest"},
    {difftest::X87Pc::Bits53, _RC_DOWN, "53-bit down"},    {difftest::X87Pc::Bits53, _RC_UP, "53-bit up"},
    {difftest::X87Pc::Bits53, _RC_CHOP, "53-bit chop"},
};

// ======== 0x3ec630 ========

struct Sentinels {
    float xmm[5][4]; // xmm3-7
    uint32_t ecx, edx, ebx, esi, edi;
};
struct After {
    float xmm[5][4];
    uint32_t ecx, edx, ebx, esi, edi;
    uint32_t eax;
};
static_assert(sizeof(Sentinels) == 100 && sizeof(After) == 104, "the asm's offsets");

// Calls fn(a[0..4]) (cdecl, five words) with the sentinels loaded, and stores the registers after it.
__declspec(noinline) void CallWithSentinels(const void *fn, const float *a, const Sentinels *sent, After *got)
{
    __asm {
        push ebx
        push esi
        push edi
        mov eax, a
        push dword ptr [eax + 16]
        push dword ptr [eax + 12]
        push dword ptr [eax + 8]
        push dword ptr [eax + 4]
        push dword ptr [eax]
        mov eax, sent
        movups xmm3, [eax]
        movups xmm4, [eax + 16]
        movups xmm5, [eax + 32]
        movups xmm6, [eax + 48]
        movups xmm7, [eax + 64]
        mov ecx, [eax + 80]
        mov edx, [eax + 84]
        mov ebx, [eax + 88]
        mov esi, [eax + 92]
        mov edi, [eax + 96]
        mov eax, fn
        call eax
        add esp, 20
        push eax
        mov eax, got
        movups [eax], xmm3
        movups [eax + 16], xmm4
        movups [eax + 32], xmm5
        movups [eax + 48], xmm6
        movups [eax + 64], xmm7
        mov [eax + 80], ecx
        mov [eax + 84], edx
        mov [eax + 88], ebx
        mov [eax + 92], esi
        mov [eax + 96], edi
        pop dword ptr [eax + 100]
        pop edi
        pop esi
        pop ebx
    }
}

float Near(float f, int32_t ulps) { return Fl(Bits(f) + uint32_t(ulps)); }

// A coordinate around a threshold `t`: t itself, a few ulps either side, the floats next to it, or a special value.
float AroundThreshold(std::mt19937 &gen, float t)
{
    static const uint32_t kSpecial[] = {0x00000000u, 0x80000000u, 0x00000001u, 0x80000001u, 0x7f800000u, 0xff800000u,
                                        0x7fc00000u, 0xffc12345u, 0x7f800001u, 0xff812345u, 0x3f800000u, 0xbf800000u};
    switch (gen() % 8) {
    case 0: return Fl(kSpecial[gen() % 12]);
    case 1: return t;
    case 2: return std::nextafter(t, INFINITY);
    case 3: return std::nextafter(t, -INFINITY);
    case 4: return Near(t, int32_t(gen() % 9) - 4);
    case 5: return float(int32_t(gen() % 41) - 10) * 0.5f;
    default: return gen() % 2 ? Fl(uint32_t(gen())) : float(int32_t(gen() % 4001) - 2000) * 0.01f;
    }
}

float DrawSize(std::mt19937 &gen)
{
    static const float kSizes[] = {1.0f, 2.0f, 3.0f, 5.0f, 16.0f, 0.0f, -0.0f, 1.5f, 64.0f, 1e30f};
    switch (gen() % 12) {
    case 0: return Fl((uint32_t(gen()) & 0x803fffffu) | 0x7fc00000u);
    case 1: return gen() % 2 ? INFINITY : -INFINITY;
    default: return kSizes[gen() % 10];
    }
}
float DrawInset(std::mt19937 &gen)
{
    static const float kInsets[] = {0.0f, 0.0f, -0.0f, 0.5f, 1.0f, 0.25f, -0.5f, 2.0f};
    switch (gen() % 12) {
    case 0: return Fl((uint32_t(gen()) & 0x803fffffu) | 0x7fc00000u);
    case 1: return Fl(1 + gen() % 3);
    default: return kInsets[gen() % 8];
    }
}

} // namespace

DIFF_TEST(sg_snow_grid_side, 0x3ec630)
{
    using Fn = uint32_t(__cdecl *)(float, float, float, float, float);
    const Fn original = ctx.Original<Fn>(0x3ec630);
    uint32_t answers[5] = {}, nan[5] = {}, minusZero = 0, shims = 0;
    std::mt19937 gen(0x3ec630u);
    for (const FloatMode &mode : kModes) {
        difftest::X87Precision precision(mode.precision);
        Rounding rounding(mode.rounding);
        for (uint32_t i = 0; i < 40000; ++i) {
            float a[5];
            a[2] = DrawSize(gen), a[3] = DrawSize(gen), a[4] = DrawInset(gen);
            const float farX = (a[2] - 1.0f) - a[4], farY = (a[3] - 1.0f) - a[4];
            a[0] = AroundThreshold(gen, gen() % 2 ? 0.0f : farX);
            a[1] = AroundThreshold(gen, gen() % 2 ? 0.0f : farY);
            const uint32_t want = original(a[0], a[1], a[2], a[3], a[4]);
            const uint32_t got = nTSSG::SnowGridSide(a[0], a[1], a[2], a[3], a[4]);
            ++ctx.cases;
            if (want != got) {
                ctx.Fail("%s: (%08x, %08x, %08x, %08x, %08x): original %u, ours %u", mode.name, Bits(a[0]), Bits(a[1]),
                         Bits(a[2]), Bits(a[3]), Bits(a[4]), want, got);
                return;
            }
            if (want < 5) ++answers[want];
            for (int k = 0; k < 5; ++k) nan[k] += std::isnan(a[k]);
            minusZero += Bits(a[0]) == 0x80000000u || Bits(a[1]) == 0x80000000u;
            // The hook's shim against the original, every 5th case: the answer and the registers after the call.
            if (i % 5 == 0) {
                Sentinels in;
                for (auto &x : in.xmm)
                    for (float &f : x) f = Fl(uint32_t(gen()));
                in.ecx = uint32_t(gen()), in.edx = uint32_t(gen()), in.ebx = uint32_t(gen());
                in.esi = uint32_t(gen()), in.edi = uint32_t(gen());
                After r[2];
                std::memset(r, 0, sizeof r);
                CallWithSentinels(reinterpret_cast<const void *>(original), a, &in, &r[0]);
                CallWithSentinels(reinterpret_cast<const void *>(&nTSSG::SnowGridSideKeepingRegisters), a, &in, &r[1]);
                ++shims;
                const bool kept = std::memcmp(r[1].xmm[2], in.xmm[2], 3 * sizeof in.xmm[0]) == 0 && r[1].edx == in.edx &&
                                  r[1].ebx == in.ebx && r[1].esi == in.esi && r[1].edi == in.edi;
                const bool same = r[0].eax == r[1].eax && std::memcmp(r[0].xmm[2], r[1].xmm[2], 3 * sizeof in.xmm[0]) == 0 &&
                                  r[0].edx == r[1].edx && r[0].ebx == r[1].ebx && r[0].esi == r[1].esi &&
                                  r[0].edi == r[1].edi;
                if (!kept || !same) {
                    ctx.Fail("%s: shim (%08x, %08x): eax %u / %u, edx %08x / %08x (sent %08x), xmm5-7 or callee-saved "
                             "registers differ",
                             mode.name, Bits(a[0]), Bits(a[1]), r[0].eax, r[1].eax, r[0].edx, r[1].edx, in.edx);
                    return;
                }
            }
        }
    }
    for (int k = 0; k < 5; ++k) {
        if (answers[k] < 40) ctx.Fail("path: answer %d hit %u times (under 40)", k, answers[k]);
        if (nan[k] < 40) ctx.Fail("path: NaN argument %d hit %u times (under 40)", k, nan[k]);
    }
    if (minusZero < 40) ctx.Fail("path: -0 hit %u times (under 40)", minusZero);
    if (shims < 40) ctx.Fail("path: shim checks %u (under 40)", shims);
}

// ======== 0x3ec7a0 / 0x3ecaf0 ========

namespace {

constexpr uint32_t evMoved = 0x1661;
constexpr uint32_t kSentinel = 0x5e5e5e5e;

// The case's slot 30 wrapper: the fixture's answer, the list's end moved at call gGrowAtHeight, a point rewritten at
// call gMoveAtHeight. On the original's side it also counts which path the call sequence takes.
unsigned gHeightCalls = 0, gGrowAtHeight = ~0u, gMoveAtHeight = ~0u;
float (*gPoints)[3] = nullptr;
unsigned gPointCount = 0;
bool gCounting = false;
uint32_t gRoofId = 0;
int gOwnCalls = 0;
float gOwn = 0.0f;
std::set<uint32_t> gSets[3];

bool NearUlps(float a, float b)
{
    auto ordered = [](float f) {
        const uint32_t bits = Bits(f);
        return (bits & 0x80000000u) ? 0u - (bits & 0x7fffffffu) : bits;
    };
    const int32_t d = int32_t(ordered(a) - ordered(b));
    return (d >> 5) == (d >> 31);
}

// In boundary cases the other roofs' heights sit 31, 32 or 33 ulps either side of the last own height (the near test's
// edges: it takes -32 but not +32 when the own height comes first); gBoundaryHits counts the +-32 answers.
bool gBoundary = false;
float gLastOwn = 0.0f;
uint32_t gBoundaryHits = 0;

float __fastcall HeightWrapper(Obj *self, void *edx, uint32_t id, float x, float y, uint32_t level, uint32_t last)
{
    float h = sgcover::RoofHeightAt(self, edx, id, x, y, level, last);
    const unsigned n = gHeightCalls++;
    if (id == gRoofId) {
        gLastOwn = h;
    } else if (gBoundary) {
        static constexpr int32_t kDeltas[6] = {-33, -32, -31, 31, 32, 33};
        const int32_t delta = kDeltas[Hash(n, id) % 6];
        h = Fl(Bits(gLastOwn) + uint32_t(delta));
        if (gCounting && (delta == 32 || delta == -32)) ++gBoundaryHits;
    }
    if (n == gGrowAtHeight && gList && gList->mLast) {
        Ev(evGrow);
        gList->mLast = gList->mEnd;
    }
    if (n == gMoveAtHeight && gPoints) {
        Ev(evMoved);
        const uint32_t m = Hash(n, 0x77);
        gPoints[m % gPointCount][m >> 4 & 1] = float(int32_t(m >> 8 & 0xff) - 128) * 0.25f;
    }
    if (gCounting) {
        if (id == gRoofId) {
            ++gOwnCalls;
            gOwn = h;
        } else if (gOwnCalls >= 1 && gOwnCalls <= 3 && NearUlps(gOwn, h)) {
            difftest::NotCounted bookkeeping;
            gSets[gOwnCalls - 1].insert(id);
        }
    }
    return h;
}

// Paths: 0 a set empty, 1 the first intersection empty, 2 the second empty (three points), 3 lowest at or above, 4 true,
// 5 an empty list, 6 the list's end moved, 7 a point moved by slot 30.
constexpr const char *kPathNames[8] = {"a set empty",      "first intersection empty", "second intersection empty",
                                       "lowest not below", "true",                     "empty list",
                                       "list end moved",   "point moved"};

template <unsigned kPoints, class Call>
void RunShared(difftest::Context &ctx, const char *what, uint32_t salt, uint32_t cases, Call &&call)
{
    svcfx::AllocatorScope allocator;
    sgroof::Cells cells;
    uint32_t paths[8] = {};
    gBoundaryHits = 0;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[2];
        uint32_t results[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + salt);
            const uint32_t roofId = kIdBase + gen() % kRecords;
            const int32_t level = gen() % 6 ? int32_t(gen() % 4) : int32_t(gen());
            DrawWorld(gen, roofId, level);
            if (gen() % 3 == 0) gHeightCount = 1 + gen() % 2; // few answers: shared heights at every point
            float points[3][3];
            for (auto &p : points) {
                p[0] = DrawCoord(gen), p[1] = DrawCoord(gen), p[2] = Fl(kSentinel);
                if (gen() % 3 == 0) std::memcpy(p, points[0], 8); // repeated points
            }
            gGrowAt = ~0u; // GetRoof is never called here; the wrapper moves the list
            gGrowAtHeight = gen() % 4 == 0 ? gen() % 8 : ~0u;
            gMoveAtHeight = gen() % 4 == 0 ? gen() % 8 : ~0u;
            gBoundary = gen() % 4 == 0, gLastOwn = 0.0f;
            gTouchEvery = 0;
            gRetype = false;
            BeginSide();
            F(kRoofs).table[30] = reinterpret_cast<void *>(&HeightWrapper);
            gPoint = points[gen() % kPoints];
            gPoints = points, gPointCount = kPoints;
            gHeightCalls = 0;
            gCounting = side == 0, gRoofId = roofId, gOwnCalls = 0;
            if (side == 0)
                for (auto &s : gSets) s.clear();
            difftest::AllocationCounter heap;
            ctx.Mark(side ? "ours" : "original");
            const uint32_t r = call(side, roofId, level, points) & 0xff;
            heap.Stop();
            gCounting = false;
            gPoint = nullptr, gPoints = nullptr;
            Blob &b = blobs[side];
            b = svcfx::gEv;
            b.push_back(0xdddd), b.push_back(r);
            for (const auto &p : points)
                for (float f : p) b.push_back(Bits(f));
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Bytes())), b.push_back(uint32_t(heap.Allocations()));
            CaptureWorld(b);
            results[side] = r;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, blobs[0], blobs[1], what, seed)) continue;
        // The original's path, from its calls (gSets as it filled them).
        if (gIdCount == 0) ++paths[5];
        if (gGrowAtHeight < gHeightCalls) ++paths[6];
        if (gMoveAtHeight < gHeightCalls) ++paths[7];
        bool anyEmpty = false;
        for (unsigned i = 0; i < kPoints; ++i) anyEmpty |= gSets[i].empty();
        if (anyEmpty) {
            ++paths[0];
            continue;
        }
        std::set<uint32_t> first;
        for (uint32_t id : gSets[0])
            if (gSets[1].count(id)) first.insert(id);
        if (first.empty()) {
            ++paths[1];
            continue;
        }
        if constexpr (kPoints == 3) {
            std::set<uint32_t> second;
            for (uint32_t id : first)
                if (gSets[2].count(id)) second.insert(id);
            if (second.empty()) {
                ++paths[2];
                continue;
            }
        }
        ++paths[results[0] ? 4 : 3];
    }
    for (unsigned i = 0; i < 8; ++i) {
        if (i == 2 && kPoints != 3) continue;
        if (paths[i] < 40) ctx.Fail("%s: path %s hit %u times (under 40)", what, kPathNames[i], paths[i]);
    }
    if (gBoundaryHits < 40) ctx.Fail("%s: heights 32 ulps off the own one %u times (under 40)", what, gBoundaryHits);
    gBoundary = false;
}

} // namespace

DIFF_TEST(sg_snow_shared_edge, 0x3ec7a0)
{
    using Fn = uint32_t(__cdecl *)(uint32_t, int32_t, const float *, const float *);
    const Fn original = ctx.Original<Fn>(0x3ec7a0);
    RunShared<2>(ctx, "shared edge", 0x3ec7a0u, 30000, [&](int side, uint32_t id, int32_t level, float (*p)[3]) -> uint32_t {
        return side ? uint32_t(nTSSG::RoofEdgeSharedWithLowerId(id, level, p[0], p[1])) : original(id, level, p[0], p[1]);
    });
}

DIFF_TEST(sg_snow_shared_triangle, 0x3ecaf0)
{
    using Fn = uint32_t(__cdecl *)(uint32_t, int32_t, const float *, const float *, const float *);
    const Fn original = ctx.Original<Fn>(0x3ecaf0);
    RunShared<3>(ctx, "shared triangle", 0x3ecaf0u, 30000,
                 [&](int side, uint32_t id, int32_t level, float (*p)[3]) -> uint32_t {
                     return side ? uint32_t(nTSSG::RoofTriangleSharedWithLowerId(id, level, p[0], p[1], p[2]))
                                 : original(id, level, p[0], p[1], p[2]);
                 });
}
