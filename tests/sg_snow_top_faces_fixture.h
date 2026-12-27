#pragma once
// The square snow roofs' slot 14 runner (lane 261117l's, made common by lane 261117p for tests/sg_snow_roof_top_faces.cpp
// (the gable's 0x3e1810) and tests/sg_snow_roof_top_faces2.cpp (the half gable's 0x3e2740, half hipped's 0x3e35a0,
// hipped's 0x3e4490, mansard's 0x3e5380)). Include after tests/sg_gable_roof_common.h; definitions in an anonymous
// namespace: one copy per test file.
//
// Hook shape: the original and ours run on the same block (gBigRoof of tests/sg_base_roof_fixture.h, on a copy of each
// class's image vtable in turn, each checked to hold the body at slot 14) over that fixture's fakes and the pieces of
// tests/sg_gable_roof_common.h. The block's words drawn; the inline roof (+0x1c) drawn by DrawInlineRoof (corners,
// eaves widths and flags, type, id, level) on the counts fake's vtable (never called: its counts would log); slot 18's
// roof object (the counts x, y: 1..16, often 1 or 2); the heights (two arrays), the position base and normal index
// (small, wrapping, large), GetRoofs null in one case in six; one case in eight with the corners and eaves widths quiet
// NaNs of drawn payloads. Stood in on both sides (ours), each its own stand-in: SnowGridSide 0x3ec630 (register-keeping:
// the image keeps dl and xmm5-7 across it; the true side in half the calls, else a drawn 0..4 or a wide word whose low
// byte is 0, 1 or 3); IsRoofEdgeCovered 0x3ecf00 (writes a height; answers in the low byte, junk above), or for the
// pagodas (Body::pagodaCover; tests/sg_snow_roof_top_faces3.cpp) IsPagodaPointCovered 0x3ed7e0 (the same, no height);
// RoofEdgeSharedWithLowerId 0x3ec7a0 and RoofTriangleSharedWithLowerId 0x3ecaf0 (the same); the four snow triangle
// constructors (0x413260, 0x4132a0, 0x4132e0, 0x413320; a marker and a builder face or null); Emit 0x413510. Every
// stand-in logs its arguments (points as bits) and, in half the cases, changes after the call what the code reads again
// (the inline roof's corners, eaves, id and level, the heights record) or must not (the counts). In one case in three a
// stand-in kind (drawn) throws at its drawn nth call (an int, caught by the runner): the frames' unwinding (the roof
// manager released, the triangle in flight after its constructor released, the world reference released) is compared
// through the fakes' counts. Five float modes (x87 53 / 24-bit nearest, 53-bit down, up, chop). Outcome: how the call
// ended, the log, the heap counts, the call counters, the block's words, the fakes. Path counters as the runner checks.
#include "sg/DiagonalSnowTopFaces.h"
#include "sg/RoofCover.h"
#include "sg/RoofTriangles.h"
#include "sg_roof_triangles_ours.h"

#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <random>
#include <vector>
#include <xmmintrin.h>

namespace sgroof {
namespace {

// ======== the float modes ========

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

// ======== slot 14: the stand-ins ========

namespace snowtop {

constexpr uint32_t evSide = 0x1970, evEdgeShared = 0x1973, evTriangleShared = 0x1974, evSnowCovered = 0x1975,
                   evThrow = 0x1976;

// The stand-in kinds a case may throw from.
enum Kind : unsigned { kSide, kCover, kEdge, kTriangle, kCtor, kEmit, kKinds };

unsigned gShareMode = 0; // 0 never shared, 1 always, 2 drawn per call
uint32_t gSnowChanges = 0, gSideCalls = 0, gShares = 0;
int32_t gXs = 0, gYs = 0;                // the counts at the call (the cells' order, for the counters)
std::vector<int32_t> gCells;             // the kept cells in the walk's order: column, row pairs
bool gEven = false;                      // the current cell's split (counters)
uint32_t gTriangle = 0;                  // the current triangle of the cell (counters)
uint32_t gSideKinds[6] = {}, gClamped[4] = {}, gCoverCalls = 0, gEdgeRefused[2][2] = {}, gShareCalls[2] = {};
unsigned gThrowKind = kKinds;            // the kind that throws (kKinds: none)
uint32_t gThrowAt = 0, gKindCalls[kKinds] = {}, gThrown[kKinds] = {};
bool gCountThrows = false;

// The kept cells of a walk over xs by ys vertices (corner blocks skipped), as the bodies walk them.
void WalkCells(int32_t xs, int32_t ys)
{
    gCells.clear();
    for (int32_t row = -2; row < ys + 1; ++row)
        for (int32_t column = -2; column < xs + 1; ++column) {
            const bool left = column < 0, right = column >= xs - 1, below = row < 0, above = row >= ys - 1;
            if ((left || right) && (below || above)) continue;
            gCells.push_back(column), gCells.push_back(row);
        }
}

// A stand-in's call counted for its kind; the drawn kind throws at its drawn call (after its log).
void MaybeThrow(Kind kind)
{
    if (++gKindCalls[kind] != gThrowAt || gThrowKind != kind) return;
    Ev(evThrow), Ev(kind);
    if (gCountThrows) ++gThrown[kind];
    throw int(0x5eed0000 + kind);
}

// The common inputs (the inline roof, the heights record), then the counts (read once, at the start).
void PerturbAll(uint32_t h)
{
    Perturb(h);
    if (!gPerturb) return;
    const uint32_t g = Mix(gSeed ^ 0x5e0000u, gSnowChanges++);
    if (g % 7 == 0) gCounts[g >> 9 & 1] = 1 + (g >> 20) % 16;
    if (g % 5 == 0) PutBlockWord(gRoofObject, 0x10, g >> 8); // slot 18's level (the inline roof's is the one read)
}

// 0x3ec630: logged; the true side in half the calls, else drawn; counted.
uint32_t __cdecl StandSideWorker(float x, float y, float sizeX, float sizeY, float inset)
{
    Ev(evSide), Ev(Bits(x)), Ev(Bits(y)), Ev(Bits(sizeX)), Ev(Bits(sizeY)), Ev(Bits(inset));
    MaybeThrow(kSide);
    const uint32_t h = Mix(gSeed ^ 0x3ec630u, gSideCalls++);
    uint32_t side;
    unsigned kind;
    if (h % 2) {
        side = 0.0f > x ? 3 : 0.0f > y ? 2 : x > (sizeX - 1.0f) - inset ? 1 : y > (sizeY - 1.0f) - inset ? 4 : 0;
        kind = side;
    } else {
        kind = (h >> 4) % 6;
        static const uint32_t kLow[3] = {0, 1, 3};
        side = kind < 5 ? kind : (h & 0xfffff000u) | 0x100u | kLow[(h >> 8) % 3];
    }
    if (gCounting) ++gSideKinds[kind];
    PerturbAll(h >> 1);
    return side;
}

// The stand-in at 0x3ec630 (and over ours): ecx, edx and xmm3-7 kept, as the image's caller needs dl and xmm5-7.
__declspec(naked) uint32_t __cdecl StandSide(float, float, float, float, float)
{
    __asm {
        push ecx
        push edx
        sub esp, 80
        movups [esp], xmm3
        movups [esp + 16], xmm4
        movups [esp + 32], xmm5
        movups [esp + 48], xmm6
        movups [esp + 64], xmm7
        push dword ptr [esp + 108]
        push dword ptr [esp + 108]
        push dword ptr [esp + 108]
        push dword ptr [esp + 108]
        push dword ptr [esp + 108]
        call StandSideWorker
        add esp, 20
        movups xmm3, [esp]
        movups xmm4, [esp + 16]
        movups xmm5, [esp + 32]
        movups xmm6, [esp + 48]
        movups xmm7, [esp + 64]
        add esp, 80
        pop edx
        pop ecx
        ret
    }
}

// 0x3ecf00: by gCoverMode, counted per [split][triangle] (the cell from the walk's order: two cover tests a cell);
// writes the height as the original does.
uint32_t SnowCoverAnswer(float *height)
{
    const uint32_t index = gCovers;
    const uint32_t h = Mix(gSeed, gCovers++);
    const bool covered = gCoverMode == 1 || (gCoverMode == 2 && h % 3 == 0);
    gTriangle = index & 1;
    if (gCounting && 2 * (index >> 1) + 1 < gCells.size()) {
        const int32_t column = gCells[2 * (index >> 1)], row = gCells[2 * (index >> 1) + 1];
        gEven = ((column + row) & 1) == 0;
        if (!gTriangle)
            gClamped[0] += column < 0, gClamped[1] += column > gXs - 2, gClamped[2] += row < 0,
                gClamped[3] += row > gYs - 2;
        ++gCoverCalls, gCovered[gEven][gTriangle] += covered;
    }
    if (height) *height = float(int32_t(h >> 4 & 0xfff) - 0x800) * 0.25f;
    PerturbAll(h);
    return (h & 0xffffff00u) | uint32_t(covered);
}
uint32_t __cdecl StandSnowCovered(uint32_t id, const float *point, uint32_t level, float *height, uint32_t fifth)
{
    Ev(evSnowCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fifth);
    MaybeThrow(kCover);
    return SnowCoverAnswer(height);
}
// 0x3ed7e0 (the pagodas' cover test, no height): the same answers and counts.
uint32_t __cdecl StandSnowPagodaCovered(uint32_t id, const float *point, uint32_t level, uint32_t fourth)
{
    Ev(evPagodaCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fourth);
    MaybeThrow(kCover);
    return SnowCoverAnswer(nullptr);
}

uint32_t ShareAnswer(unsigned which)
{
    const uint32_t h = Mix(gSeed ^ 0x3ec7a0u, gShares++);
    const bool shared = gShareMode == 1 || (gShareMode == 2 && h % 3 == 0);
    if (gCounting) {
        ++gShareCalls[which];
        if (which) gRefused[gEven][gTriangle] += shared;
        else gEdgeRefused[gEven][gTriangle] += shared;
    }
    PerturbAll(h >> 2);
    return (h & 0xffffff00u) | uint32_t(shared);
}

// 0x3ec7a0: the cell's kept edge.
uint32_t __cdecl StandEdgeShared(uint32_t id, uint32_t level, const float *p0, const float *p1)
{
    Ev(evEdgeShared), Ev(id), Ev(level);
    for (const float *p : {p0, p1}) Ev(Bits(p[0])), Ev(Bits(p[1]));
    MaybeThrow(kEdge);
    return ShareAnswer(0);
}

// 0x3ecaf0: the triangle's corners.
uint32_t __cdecl StandTriangleShared(uint32_t id, uint32_t level, const float *p0, const float *p1, const float *p2)
{
    Ev(evTriangleShared), Ev(id), Ev(level);
    for (const float *p : {p0, p1, p2}) Ev(Bits(p[0])), Ev(Bits(p[1]));
    MaybeThrow(kTriangle);
    return ShareAnswer(1);
}

// The snow triangle constructors (thiscall, 9 words, ret 0x24): a marker at +0 and a builder face (counted) or null at
// +8 (a throwing one writes neither).
template <unsigned K>
void *__fastcall StandSnowTriangle(uint8_t *self, void *, uint32_t id, Mesh *mesh, uint32_t hasNormal, uint32_t xs,
                                   uint32_t ys, uint32_t column, uint32_t row, uint32_t positionBase, const void *heights)
{
    Ev(evCtor + K), Ev(id), Ev(Norm(P(mesh))), Ev(hasNormal), Ev(xs), Ev(ys), Ev(column), Ev(row), Ev(positionBase);
    Ev(Norm(P(heights)));
    MaybeThrow(kCtor);
    const uint32_t h = Mix(gSeed ^ 0x413260u, gBuilds++);
    PutBlockWord(self, 0, 0x7a000000u | K << 16 | (gBuilds & 0xffff));
    Face *face = h % 4 == 0 ? nullptr : &gFaces[1 + h % 3];
    if (face) ++F(kFaceBase[face - gFaces]).refs;
    PutBlockPointer(self, 8, face);
    if (gCounting) ++gBuilt[K];
    PerturbAll(h >> 3);
    return self;
}

// Emit: the common header's log, then maybe a throw (the triangle's builder is then released by the unwinding).
void __fastcall StandSnowEmit(uint8_t *self, void *)
{
    StandEmit(self, nullptr);
    MaybeThrow(kEmit);
}

// ======== slot 14: the run ========

using TopFn = void(__thiscall *)(void *, Mesh *, uint32_t, uint32_t);
using OursFn = void (*)(uint8_t *block, Mesh *mesh, uint32_t positionBase, uint32_t normalIndex);

struct Body {
    const char *name;
    uint32_t rva;            // the image body
    const uint32_t *vtables; // the image vtables holding it at slot 14
    unsigned vtableCount;
    OursFn ours;
    bool asksSide; // SnowGridSide asked (and the edge test made off the grid)
    bool pagodaCover = false; // the cover test is IsPagodaPointCovered (0x3ed7e0), not IsRoofEdgeCovered
};

void RunTopFaces(difftest::Context &ctx, const Body &body)
{
    const TopFn original = ctx.Original<TopFn>(body.rva);
    for (unsigned i = 0; i < body.vtableCount; ++i)
        if (GameAddress<void *>(body.vtables[i])[14] != reinterpret_cast<void *>(original))
            ctx.Fail("vtable 0x%x's slot 14 is not 0x%x", body.vtables[i], body.rva);
    Cells cells;
    shape::StandIn side(0x3ec630u, &nTSSG::SnowGridSide, &StandSide);
    std::optional<shape::StandIn> covered;
    if (body.pagodaCover)
        covered.emplace(0x3ed7e0u, &nTSSG::IsPagodaPointCovered, reinterpret_cast<const void *>(&StandSnowPagodaCovered));
    else
        covered.emplace(0x3ecf00u, &nTSSG::IsRoofEdgeCovered, reinterpret_cast<const void *>(&StandSnowCovered));
    shape::StandIn edge(0x3ec7a0u, &nTSSG::RoofEdgeSharedWithLowerId, reinterpret_cast<const void *>(&StandEdgeShared));
    shape::StandIn triangle(0x3ecaf0u, &nTSSG::RoofTriangleSharedWithLowerId,
                            reinterpret_cast<const void *>(&StandTriangleShared));
    shape::StandIn ctor0(0x413260u, roofours::Ours<nTSSG::cSnowEvenTriangleFirst>::Constructor(), &StandSnowTriangle<0>);
    shape::StandIn ctor1(0x4132a0u, roofours::Ours<nTSSG::cSnowEvenTriangleSecond>::Constructor(), &StandSnowTriangle<1>);
    shape::StandIn ctor2(0x4132e0u, roofours::Ours<nTSSG::cSnowOddTriangleFirst>::Constructor(), &StandSnowTriangle<2>);
    shape::StandIn ctor3(0x413320u, roofours::Ours<nTSSG::cSnowOddTriangleSecond>::Constructor(), &StandSnowTriangle<3>);
    shape::StandIn emit(0x413510u, &nTSSG::cBasePolygon::Emit, &StandSnowEmit);
    std::memset(gCovered, 0, sizeof gCovered), std::memset(gRefused, 0, sizeof gRefused);
    std::memset(gBuilt, 0, sizeof gBuilt), std::memset(gEdgeRefused, 0, sizeof gEdgeRefused);
    std::memset(gSideKinds, 0, sizeof gSideKinds), std::memset(gClamped, 0, sizeof gClamped);
    std::memset(gShareCalls, 0, sizeof gShareCalls), std::memset(gThrown, 0, sizeof gThrown);
    gCoverCalls = 0;
    gEmptyRows = gEmptyColumns = gNoRoofs = gNaNCases = 0;
    uint32_t normals[3] = {}, perVtable[8] = {}, unthrown = 0;

    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "%s at %s", body.name, kModes[mode].name);
        for (uint32_t seed = 0; seed < 1500; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            const unsigned v = seed % body.vtableCount;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                BeginSide();
                std::mt19937 gen(draw * 2654435761u + body.rva);
                BeginBigRoof(body.vtables[v]);
                gBlock = gBigRoof;
                for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(gen()));
                PutBlockPointer(gBigRoof, 0, gBigRoofVT);
                PutBlockPointer(gBigRoof, 8, &gFaces[0]);
                PutBlockPointer(gBigRoof, 0xc, &F(kShape));
                PutBlockPointer(gBigRoof, 0x10, &F(kNode));
                DrawInlineRoof(gen, gBigRoof);
                PutBlockPointer(gBigRoof, kRoof, gRoofObjectVT);
                DrawRoofObject(gen);
                gCounts[0] = DrawVertexCount(gen), gCounts[1] = DrawVertexCount(gen);
                for (auto &heights : gHeights)
                    for (float &h : heights) h = gen() % 6 ? Nice(gen, 4.0f) : Wide(gen, 4.0f);
                gHeightsRecord[0] = gHeights[gen() % 2];
                const bool noRoofs = gen() % 6 == 0;
                F(kWorld).Set(36, "", noRoofs ? nullptr : &F(kRoofs));
                const uint32_t positionBase = DrawWord(gen), normalIndex = gen() % 3 ? gen() % 2 : DrawWord(gen);
                gCoverMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
                gShareMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
                gPerturb = gen() % 2, gSeed = uint32_t(gen());
                gCovers = gShares = gSideCalls = gBuilds = gSnowChanges = 0;
                gTriangle = 0;
                Face *mesh = &gFaces[1 + gen() % 3];
                bool nan = false;
                if (gen() % 8 == 0) { // the corners and eaves widths quiet NaNs of drawn payloads
                    for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u, 0x30u, 0x34u}) PutFloat(gBigRoof + kRoof, off, QuietNaN(gen));
                    nan = true;
                }
                // One case in three throws: a kind drawn (of those the body calls), at its nth call.
                gThrowKind = kKinds, gThrowAt = 0;
                std::memset(gKindCalls, 0, sizeof gKindCalls);
                if (gen() % 3 == 0) {
                    static const Kind kAll[6] = {kSide, kCover, kEdge, kTriangle, kCtor, kEmit};
                    static const Kind kNoSide[4] = {kCover, kTriangle, kCtor, kEmit};
                    gThrowKind = body.asksSide ? kAll[gen() % 6] : kNoSide[gen() % 4];
                    gThrowAt = 1 + gen() % 12;
                }
                gXs = int32_t(gCounts[0]), gYs = int32_t(gCounts[1]);
                const bool first = run == 0 && mode == 0;
                gCounting = first && !gPerturb && gThrowKind == kKinds;
                gCountThrows = run == 0; // every mode's original run
                if (gCounting) WalkCells(gXs, gYs);
                if (first) {
                    gEmptyRows += gYs == 1, gEmptyColumns += gYs > 1 && gXs == 1;
                    gNoRoofs += noRoofs, gNaNCases += nan;
                    ++normals[normalIndex < 2 ? normalIndex : 2], ++perVtable[v];
                }
                ctx.Mark(run ? "ours" : "original");
                uint32_t thrown = 0;
                difftest::AllocationCounter heap;
                try {
                    if (!run) original(gBigRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                    else body.ours(gBigRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                } catch (int e) {
                    thrown = uint32_t(e);
                }
                heap.Stop();
                if (run == 0 && gThrowKind != kKinds && !thrown) ++unthrown;
                gCounting = gCountThrows = false;
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(thrown);
                b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gCovers), b.push_back(gShares), b.push_back(gSideCalls), b.push_back(gBuilds);
                b.push_back(gSnowChanges), b.push_back(gCounts[0]), b.push_back(gCounts[1]);
                for (uint32_t calls : gKindCalls) b.push_back(calls);
                b.push_back(Norm(P(gHeightsRecord[0] == gHeights[0] ? gHeightsRecord : nullptr)));
                for (uint32_t off = 0; off < sizeof gRoofObject; off += 4) b.push_back(BlockWord(gRoofObject, off));
                BlockWords(b, gBigRoof, sizeof gBigRoof);
                svcfx::CaptureFakes(b);
                outcome[run] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    static const char *const kSplits[2] = {"odd", "even"};
    for (int r = 0; r < 2; ++r)
        for (int t = 0; t < 2; ++t) {
            if (gCovered[r][t] < 40) ctx.Fail("path %s triangle %d covered hit %u times (under 40)", kSplits[r], t, gCovered[r][t]);
            if (gRefused[r][t] < 40) ctx.Fail("path %s triangle %d shared corners hit %u times (under 40)", kSplits[r], t, gRefused[r][t]);
            if (body.asksSide && gEdgeRefused[r][t] < 40)
                ctx.Fail("path %s triangle %d shared edge hit %u times (under 40)", kSplits[r], t, gEdgeRefused[r][t]);
        }
    for (int k = 0; k < 4; ++k)
        if (gBuilt[k] < 40) ctx.Fail("path: constructor %d built %u times (under 40)", k, gBuilt[k]);
    if (body.asksSide)
        for (int k = 0; k < 6; ++k)
            if (gSideKinds[k] < 40) ctx.Fail("path: side kind %d hit %u times (under 40)", k, gSideKinds[k]);
    for (int k = 0; k < 4; ++k)
        if (gClamped[k] < 40) ctx.Fail("path: clamped edge %d hit %u times (under 40)", k, gClamped[k]);
    if (gCoverCalls < 40) ctx.Fail("path: the cover test called %u times (under 40)", gCoverCalls);
    for (int k = body.asksSide ? 0 : 1; k < 2; ++k)
        if (gShareCalls[k] < 40) ctx.Fail("path: shared test %d called %u times (under 40)", k, gShareCalls[k]);
    for (int k = 0; k < 3; ++k)
        if (normals[k] < 40) ctx.Fail("path: normal index kind %d hit %u times (under 40)", k, normals[k]);
    for (unsigned k = 0; k < body.vtableCount; ++k)
        if (perVtable[k] < 40) ctx.Fail("path: vtable 0x%x hit %u times (under 40)", body.vtables[k], perVtable[k]);
    for (unsigned k = 0; k < kKinds; ++k)
        if ((body.asksSide || (k != kSide && k != kEdge)) && gThrown[k] < 40)
            ctx.Fail("path: a throw from stand-in kind %u hit %u times (under 40)", k, gThrown[k]);
    if (unthrown < 40) ctx.Fail("path: a drawn throw never reached hit %u times (under 40)", unthrown);
    if (gEmptyRows < 40) ctx.Fail("path: one row of vertices hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: one column of vertices hit %u times (under 40)", gEmptyColumns);
    if (gNoRoofs < 40) ctx.Fail("path: GetRoofs null hit %u times (under 40)", gNoRoofs);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
}

} // namespace snowtop
} // namespace
} // namespace sgroof
