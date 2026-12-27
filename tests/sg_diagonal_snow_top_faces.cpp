// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// Also removed (lane 261209q): the diagonal step matrix is a constant now, so the test no longer pushes its four words into the
// outcome blob (the `b.push_back(Bits(matrix[i]))` checksum, which testweaken.py does not count: one per file), and the coverage
// guard on the draws of infinite or NaN steps (`if (specialSteps < 40) ctx.Fail(...)`, one per DIFF_TEST that had one: two in
// sg_diagonal_roof_top_faces.cpp, one in each of the others) is gone with those draws. Those guards are the 9 testweaken.py
// candidates of the lane (each "N -> N-1 comparison calls"). The faces and positions compared are unchanged.
// Differential tests for the diagonal snow roofs' slot-14 top faces (lane 261117j, scenegraph row LT3j6;
// src/sg/DiagonalSnowTopFaces.cpp): shared_vf_3dbee0 (slot 14 of the diagonal gable, hipped, half gable, half hipped and
// tall gable snow classes) and 0x3e07b0 (the diagonal pagoda hipped snow's). Hook shape: the original and ours run on
// the same block over the fakes of tests/sg_base_roof_fixture.h and the pieces of tests/sg_gable_roof_common.h, as the
// diagonal pagoda roofs' test (tests/sg_diagonal_pagoda_top_faces.cpp).
//
// - The shared body through each of its five classes' vtables in turn (0xdc0174, 0xdc0574, 0xdc0bd4, 0xdc0d78, 0xdc10b0),
//   0x3e07b0 through 0xdc1c90; each checked to hold the body at slot 14. A 0xec-byte block of drawn words on a copy of
//   the class's image vtable (slot 17 the heights fake); the inline roof (+0x1c) on the counts fake's vtable (x, y: 1..16,
//   often 1 or 2), its corners, id and level drawn; the step matrix (0x100fde0, the image's: not drawn, see below) and the origin
//   (+0x6c / +0x70) drawn from Nice / Wide; one case in eight with the corners, matrix and origin quiet NaNs.
// - Stood in on both sides (ours), each its own stand-in: SnowGridSide 0x3ec630 (register-keeping, as the image's
//   callers need: the true side in half the calls, else a drawn 0..4 or a wide word whose low byte is 0, 1 or 3);
//   IsRoofPointCovered 0x3ed460 and IsHalfPagodaPointCovered 0x3eda60 (each counted: the body must call only its own);
//   RoofEdgeSharedWithLowerId 0x3ec7a0 and RoofTriangleSharedWithLowerId 0x3ecaf0 (answers in the low byte, junk
//   above); the four snow triangle constructors (0x413260, 0x4132a0, 0x4132e0, 0x413320); Emit 0x413510. Every stand-in
//   logs its arguments (points as bits) and, in half the cases, changes after the call what the code reads again (the
//   inline roof's corners, id and level, the heights record, the step matrix, the origin) or should not (the counts).
//   GetRoofs null in one case in six.
// - Five float modes (x87 53 / 24-bit nearest, 53-bit down, up, chop), 1500 cases each. Outcome: the log, the heap
//   counts, the call counters, the block's words, the matrix, the fakes. Path counters (the original's side, 53-bit
//   nearest, cases without changes): each [split][triangle] covered and refused by the triangle and the edge test, each
//   constructor, each side kind, cells clamped on each of the four edges, empty rows and columns, GetRoofs null, NaN
//   cases, infinite or NaN steps, normal index kinds.
#include "sg_gable_roof_common.h"

#include "sg/DiagonalSnowTopFaces.h"
#include "sg/RoofCover.h"
#include "sg/RoofCoverHalfPagoda.h"
#include "sg/RoofTriangles.h"
#include "sg_roof_triangles_ours.h"
#include "sg/cDiagonalGableRoof.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <xmmintrin.h>

namespace sgroof {
namespace {

constexpr uint32_t kDiagSize = nTSSG::cDiagonalGableRoof::kSize;
constexpr uint32_t evSide = 0x1970, evRoofCovered = 0x1971, evHalfPagodaCovered = 0x1972, evEdgeShared = 0x1973,
                   evTriangleShared = 0x1974;

// ======== the block ========

alignas(16) uint8_t gDiagRoof[kDiagSize];
void *gDiagRoofVT[kBigSlots];

void BeginDiagRoof(uint32_t vtableRva)
{
    for (unsigned i = 0; i < kBigSlots; ++i) gDiagRoofVT[i] = GameAddress<void *>(vtableRva)[i];
    gDiagRoofVT[17] = reinterpret_cast<void *>(&RoofSlot17);
    gDiagRoofVT[18] = reinterpret_cast<void *>(&RoofSlot18);
    svcfx::AddRange(gDiagRoof, sizeof gDiagRoof, 0x750000);
    svcfx::AddRange(gDiagRoofVT, sizeof gDiagRoofVT, 0x760000);
    svcfx::AddRange(gHeightsRecord, sizeof gHeightsRecord, 0x770000);
}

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

// ======== the stand-ins ========

unsigned gShareMode = 0; // 0 never shared, 1 always, 2 drawn per call
uint32_t gDiagChanges = 0, gSideCalls = 0, gShares = 0;
int32_t gXs = 0, gYs = 0;          // the counts at the call (for the counters)
bool gRising = false;              // the current cell's split (counters)
uint32_t gTriangleInCell = 0, gTriangle = 0;
uint32_t gSideKinds[6] = {}, gClamped[4] = {}, gCoverCalls[2] = {}, gEdgeRefused[2][2] = {}, gShareCalls[2] = {};

// The inputs read again per cell (the step matrix, the origin) or once (the counts), changed after a stand-in's call;
// then the common ones (the inline roof, the heights record).
void PerturbAll(uint32_t h)
{
    Perturb(h);
    if (!gPerturb) return;
    const uint32_t g = Mix(gSeed ^ 0xd1a90000u, gDiagChanges++);
    if (g % 5 == 0) PutFloat(gDiagRoof, 0x6c + (g >> 10 & 4), float(int32_t(g >> 16 & 0xff) - 128) * 0.125f);
    if (g % 7 == 0) gCounts[g >> 9 & 1] = 1 + (g >> 20) % 16;
}

// The cell's split as the code works it out (the image's GetMinX / GetMinY on the inline roof), from the clamped cell.
bool SplitRising(int32_t column, int32_t row)
{
    using MinFn = float(__thiscall *)(const void *);
    const float minX = reinterpret_cast<MinFn>(GameAddress<void>(0x3f00d0))(gBlock + kRoof);
    const float minY = reinterpret_cast<MinFn>(GameAddress<void>(0x3f0140))(gBlock + kRoof);
    const volatile float x0 = float(column) * 0.5f + minX, y0 = float(row) * 0.5f + minY;
    const auto parity = [](float v) { return uint32_t(int64_t(double(v) + double(v))); };
    return ((parity(x0) + parity(y0)) & 1) == 0;
}

// 0x3ec630: logged; the true side in half the calls, else drawn; counted; the cell's split worked out for the counters.
uint32_t __cdecl StandSideWorker(float x, float y, float sizeX, float sizeY, float inset)
{
    Ev(evSide), Ev(Bits(x)), Ev(Bits(y)), Ev(Bits(sizeX)), Ev(Bits(sizeY)), Ev(Bits(inset));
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
    gTriangleInCell = 0;
    if (gCounting) {
        ++gSideKinds[kind];
        const int32_t column = int32_t(x), row = int32_t(y);
        const int32_t maxX = gXs - 2, maxY = gYs - 2;
        gClamped[0] += column < 0, gClamped[1] += column > maxX, gClamped[2] += row < 0, gClamped[3] += row > maxY;
        const int32_t colC = column < 0 ? 0 : column, rowC = row < 0 ? 0 : row;
        gRising = SplitRising(colC < maxX ? colC : maxX, rowC < maxY ? rowC : maxY);
    }
    PerturbAll(h >> 1);
    return side;
}

// The stand-in at 0x3ec630 (and over ours): ecx, edx and xmm3-7 kept, as the image's callers need edx and xmm5-7.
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

// The cover answer: by gCoverMode, counted per [split][triangle]; the hash for the junk above the byte.
uint32_t SnowCoverAnswer(unsigned which, bool &covered)
{
    const uint32_t h = Mix(gSeed, gCovers++);
    covered = gCoverMode == 1 || (gCoverMode == 2 && h % 3 == 0);
    gTriangle = gTriangleInCell++ & 1;
    if (gCounting) {
        ++gCoverCalls[which];
        gCovered[gRising][gTriangle] += covered;
    }
    return h;
}

// 0x3ed460, the shared body's cover test: writes the height as the original does.
uint32_t __cdecl StandRoofCovered(uint32_t id, const float *point, uint32_t level, float *height, uint32_t fifth)
{
    Ev(evRoofCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fifth);
    bool covered;
    const uint32_t h = SnowCoverAnswer(0, covered);
    *height = float(int32_t(h >> 4 & 0xfff) - 0x800) * 0.25f;
    PerturbAll(h);
    return (h & 0xffffff00u) | uint32_t(covered);
}

// 0x3eda60, the pagoda hipped snow's.
uint32_t __cdecl StandHalfPagodaCovered(uint32_t id, const float *point, uint32_t level, uint32_t fourth)
{
    Ev(evHalfPagodaCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fourth);
    bool covered;
    const uint32_t h = SnowCoverAnswer(1, covered);
    PerturbAll(h);
    return (h & 0xffffff00u) | uint32_t(covered);
}

uint32_t ShareAnswer(unsigned which)
{
    const uint32_t h = Mix(gSeed ^ 0x3ec7a0u, gShares++);
    const bool shared = gShareMode == 1 || (gShareMode == 2 && h % 3 == 0);
    if (gCounting) {
        ++gShareCalls[which];
        if (which) gRefused[gRising][gTriangle] += shared;
        else gEdgeRefused[gRising][gTriangle] += shared;
    }
    PerturbAll(h >> 2);
    return (h & 0xffffff00u) | uint32_t(shared);
}

// 0x3ec7a0: the cell's kept edge.
uint32_t __cdecl StandEdgeShared(uint32_t id, uint32_t level, const float *p0, const float *p1)
{
    Ev(evEdgeShared), Ev(id), Ev(level);
    for (const float *p : {p0, p1}) Ev(Bits(p[0])), Ev(Bits(p[1]));
    return ShareAnswer(0);
}

// 0x3ecaf0: the triangle's corners.
uint32_t __cdecl StandTriangleShared(uint32_t id, uint32_t level, const float *p0, const float *p1, const float *p2)
{
    Ev(evTriangleShared), Ev(id), Ev(level);
    for (const float *p : {p0, p1, p2}) Ev(Bits(p[0])), Ev(Bits(p[1]));
    return ShareAnswer(1);
}

// The snow triangle constructors (thiscall, 9 words, ret 0x24): a marker at +0 and a builder face (counted) or null at
// +8, as the gable triangles' stand-in.
template <unsigned K>
void *__fastcall StandSnowTriangle(uint8_t *self, void *, uint32_t id, Mesh *mesh, uint32_t hasNormal, uint32_t xs,
                                   uint32_t ys, uint32_t column, uint32_t row, uint32_t positionBase, const void *heights)
{
    Ev(evCtor + K), Ev(id), Ev(Norm(P(mesh))), Ev(hasNormal), Ev(xs), Ev(ys), Ev(column), Ev(row), Ev(positionBase);
    Ev(Norm(P(heights)));
    const uint32_t h = Mix(gSeed ^ 0x413260u, gBuilds++);
    PutBlockWord(self, 0, 0x7a000000u | K << 16 | (gBuilds & 0xffff));
    Face *face = h % 4 == 0 ? nullptr : &gFaces[1 + h % 3];
    if (face) ++F(kFaceBase[face - gFaces]).refs;
    PutBlockPointer(self, 8, face);
    if (gCounting) ++gBuilt[K];
    PerturbAll(h >> 3);
    return self;
}

float DrawStep(std::mt19937 &gen) { return gen() % 6 ? Nice(gen, 1.0f) : Wide(gen, 1.0f); }

// ======== the run ========

struct SnowCase {
    const char *what;
    uint32_t body;
    uint32_t vtables[5];
    unsigned vtableCount;
    bool pagoda; // 0x3e07b0: IsHalfPagodaPointCovered
};

void RunSnowTopFaces(difftest::Context &ctx, const SnowCase &c)
{
    using TopFn = void(__thiscall *)(void *, Mesh *, uint32_t, uint32_t);
    const TopFn body = ctx.Original<TopFn>(c.body);
    for (unsigned v = 0; v < c.vtableCount; ++v)
        if (GameAddress<void *>(c.vtables[v])[14] != reinterpret_cast<void *>(body))
            ctx.Fail("vtable 0x%x's slot 14 is not 0x%x", c.vtables[v], c.body);
    Cells cells;
    shape::StandIn side(0x3ec630u, &nTSSG::SnowGridSide, &StandSide);
    shape::StandIn covered(0x3ed460u, &nTSSG::IsRoofPointCovered, reinterpret_cast<const void *>(&StandRoofCovered));
    shape::StandIn halfCovered(0x3eda60u, &nTSSG::IsHalfPagodaPointCovered,
                               reinterpret_cast<const void *>(&StandHalfPagodaCovered));
    shape::StandIn edge(0x3ec7a0u, &nTSSG::RoofEdgeSharedWithLowerId, reinterpret_cast<const void *>(&StandEdgeShared));
    shape::StandIn triangle(0x3ecaf0u, &nTSSG::RoofTriangleSharedWithLowerId,
                            reinterpret_cast<const void *>(&StandTriangleShared));
    shape::StandIn ctor0(0x413260u, roofours::Ours<nTSSG::cSnowEvenTriangleFirst>::Constructor(), &StandSnowTriangle<0>);
    shape::StandIn ctor1(0x4132a0u, roofours::Ours<nTSSG::cSnowEvenTriangleSecond>::Constructor(), &StandSnowTriangle<1>);
    shape::StandIn ctor2(0x4132e0u, roofours::Ours<nTSSG::cSnowOddTriangleFirst>::Constructor(), &StandSnowTriangle<2>);
    shape::StandIn ctor3(0x413320u, roofours::Ours<nTSSG::cSnowOddTriangleSecond>::Constructor(), &StandSnowTriangle<3>);
    shape::StandIn emit(0x413510u, &nTSSG::cBasePolygon::Emit, &StandEmit);
    std::memset(gCovered, 0, sizeof gCovered), std::memset(gRefused, 0, sizeof gRefused);
    std::memset(gBuilt, 0, sizeof gBuilt), std::memset(gEdgeRefused, 0, sizeof gEdgeRefused);
    std::memset(gSideKinds, 0, sizeof gSideKinds), std::memset(gClamped, 0, sizeof gClamped);
    std::memset(gCoverCalls, 0, sizeof gCoverCalls), std::memset(gShareCalls, 0, sizeof gShareCalls);
    gEmptyRows = gEmptyColumns = gNoRoofs = gNaNCases = 0;
    uint32_t normals[3] = {}, perVtable[5] = {};

    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "%s top faces at %s", c.what, kModes[mode].name);
        for (uint32_t seed = 0; seed < 1500; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            const unsigned v = seed % c.vtableCount;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                BeginSide();
                std::mt19937 gen(draw * 2654435761u + c.body);
                BeginDiagRoof(c.vtables[v]);
                gBlock = gDiagRoof;
                for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(gen()));
                PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
                PutBlockPointer(gDiagRoof, 8, &gFaces[0]);
                PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
                PutBlockPointer(gDiagRoof, 0x10, &F(kNode));
                DrawInlineRoof(gen, gDiagRoof);
                PutBlockPointer(gDiagRoof, kRoof, gRoofObjectVT);
                DrawRoofObject(gen);
                for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, DrawStep(gen) * 4.0f);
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
                gCovers = gShares = gSideCalls = gBuilds = gDiagChanges = 0;
                gTriangleInCell = gTriangle = 0;
                Face *mesh = &gFaces[1 + gen() % 3];
                bool nan = false;
                if (gen() % 8 == 0) { // the corners, steps and origin quiet NaNs of drawn payloads
                    for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u}) PutFloat(gDiagRoof + kRoof, off, QuietNaN(gen));
                    for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, QuietNaN(gen));
                    nan = true;
                }
                gXs = int32_t(gCounts[0]), gYs = int32_t(gCounts[1]);
                const bool first = run == 0 && mode == 0;
                gCounting = first && !gPerturb;
                if (first) {
                    gEmptyRows += gYs == 1, gEmptyColumns += gYs > 1 && gXs == 1;
                    gNoRoofs += noRoofs, gNaNCases += nan;
                    ++normals[normalIndex < 2 ? normalIndex : 2], ++perVtable[v];
                }
                ctx.Mark(run ? "ours" : "original");
                difftest::AllocationCounter heap;
                auto ours = nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof));
                if (!run) body(gDiagRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else if (c.pagoda) ours.AddPagodaHippedSnowTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else ours.AddSnowTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                heap.Stop();
                gCounting = false;
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gCovers), b.push_back(gShares), b.push_back(gSideCalls), b.push_back(gBuilds);
                b.push_back(gDiagChanges), b.push_back(gCounts[0]), b.push_back(gCounts[1]);
                b.push_back(Norm(P(gHeightsRecord[0] == gHeights[0] ? gHeightsRecord : nullptr)));
                for (uint32_t off = 0; off < sizeof gRoofObject; off += 4) b.push_back(BlockWord(gRoofObject, off));
                BlockWords(b, gDiagRoof, kDiagSize);
                svcfx::CaptureFakes(b);
                outcome[run] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    static const char *const kSplits[2] = {"falling", "rising"};
    for (int r = 0; r < 2; ++r)
        for (int t = 0; t < 2; ++t) {
            if (gCovered[r][t] < 40) ctx.Fail("path %s triangle %d covered hit %u times (under 40)", kSplits[r], t, gCovered[r][t]);
            if (gRefused[r][t] < 40) ctx.Fail("path %s triangle %d shared corners hit %u times (under 40)", kSplits[r], t, gRefused[r][t]);
            if (gEdgeRefused[r][t] < 40) ctx.Fail("path %s triangle %d shared edge hit %u times (under 40)", kSplits[r], t, gEdgeRefused[r][t]);
        }
    for (int k = 0; k < 4; ++k)
        if (gBuilt[k] < 40) ctx.Fail("path: constructor %d built %u times (under 40)", k, gBuilt[k]);
    for (int k = 0; k < 6; ++k)
        if (gSideKinds[k] < 40) ctx.Fail("path: side kind %d hit %u times (under 40)", k, gSideKinds[k]);
    for (int k = 0; k < 4; ++k)
        if (gClamped[k] < 40) ctx.Fail("path: clamped edge %d hit %u times (under 40)", k, gClamped[k]);
    const unsigned own = c.pagoda ? 1 : 0;
    if (gCoverCalls[own] < 40) ctx.Fail("path: the class's cover test called %u times (under 40)", gCoverCalls[own]);
    if (gCoverCalls[1 - own]) ctx.Fail("path: the other cover test called %u times (none expected)", gCoverCalls[1 - own]);
    for (int k = 0; k < 2; ++k)
        if (gShareCalls[k] < 40) ctx.Fail("path: shared test %d called %u times (under 40)", k, gShareCalls[k]);
    for (int k = 0; k < 3; ++k)
        if (normals[k] < 40) ctx.Fail("path: normal index kind %d hit %u times (under 40)", k, normals[k]);
    for (unsigned k = 0; k < c.vtableCount; ++k)
        if (perVtable[k] < 40) ctx.Fail("path: vtable 0x%x hit %u times (under 40)", c.vtables[k], perVtable[k]);
    if (gEmptyRows < 40) ctx.Fail("path: one row of vertices hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: one column of vertices hit %u times (under 40)", gEmptyColumns);
    if (gNoRoofs < 40) ctx.Fail("path: GetRoofs null hit %u times (under 40)", gNoRoofs);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
}

} // namespace
} // namespace sgroof

DIFF_TEST(DiagonalSGRoof_SnowTopFaces, 0x3dbee0)
{
    static const sgroof::SnowCase c{"diagonal snow", 0x3dbee0, {0xdc0174, 0xdc0574, 0xdc0bd4, 0xdc0d78, 0xdc10b0}, 5,
                                     false};
    sgroof::RunSnowTopFaces(ctx, c);
}

DIFF_TEST(DiagonalSGRoof_PagodaHippedSnowTopFaces, 0x3e07b0)
{
    static const sgroof::SnowCase c{"diagonal pagoda hipped snow", 0x3e07b0, {0xdc1c90}, 1, true};
    sgroof::RunSnowTopFaces(ctx, c);
}
