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
// Differential tests for the diagonal pagoda roofs' slot-14 top faces (lane 261117g, scenegraph row LT3j5;
// src/sg/DiagonalPagodaTopFaces.cpp): the pagoda gable's (0x3de290), the pagoda half gable's (0x3deed0) and the pagoda
// hipped's (0x3dfb30, lane 261117i: vtable 0xdc1bc0, the hip heights 0x7f65b0, the square open test 0x3f14f0 and
// RoofNormalSlopeIndex 0x3f01b0 stood in too, the latter drawing indices 0..3 or a wide word; path counters per slope
// index kind instead of the halves; 0x3eda60 expected on both splits). Hook shape:
// the original and ours run on the same block over the fakes of tests/sg_base_roof_fixture.h and the stand-ins of
// tests/sg_gable_roof_common.h, as the diagonal half gable's test (tests/sg_diagonal_roof_top_faces.cpp).
//
// - Each body through its own class's vtable (0xdc1d64, 0xdc1e34; checked to hold the body at slot 14): a 0xec-byte
//   block of drawn words on a copy of the class's image vtable (slot 17 the heights fake, slot 18 the roof object fake
//   with its +0x25 / +0x26 / +0x27 bytes drawn); the inline roof (+0x1c) on the counts fake's vtable (x, y: 1..16, often
//   1 or 2), its corners, eaves widths and flags, type, id and level drawn; +0x41 (the along-y byte the gable's halves
//   follow) drawn; the step matrix (0x100fde0, the image's: not drawn, see below) and the origin corner (+0x6c / +0x70) drawn from
//   Nice / Wide; one case in eight with the corners, eaves, matrix, origin and heights quiet NaNs of drawn payloads.
// - Stood in on both sides (ours): IsPagodaPointCovered 0x3ed7e0, IsRoofPointCovered 0x3ed460, RoofNormalSide
//   0x3f0240, the open test 0x3f21b0, the gable heights 0x7fe920 / 0x7fea40 (one value in eight a NaN), the four
//   triangle constructors of the class, the slot-3 bodies 0x414870 / 0x414890, Emit 0x413510 and the half gable's
//   rising-split cover test IsHalfPagodaPointCovered 0x3eda60 (lane 261117i). The cover and open
//   stand-ins answer drawn (never, always, a third) and, in half the cases, change after each call the inputs the code
//   reads again (the heights record's data, the inline roof, the matrix, the origin). GetRoofs null in one case in six.
// - Five float modes (x87 53 / 24-bit nearest, 53-bit down, up, chop; the SSE rounding with the x87's), 1500 cases each.
//   Outcome: the log (every stand-in's arguments: points and normals as bits, the edge records, the side word, the
//   triangle marker slot 3 sees), the heap counts, the call counters, the block's words, the matrix, the fakes. Path
//   counters: each [diagonal][triangle] covered and refused, each constructor, each slot 3, each cover test, the cells'
//   column and row parities, halves along x and y (gable), empty rows and columns, GetRoofs null, NaN cases, NaN gable
//   heights, side words 0, 1 and wide.
#include "sg_gable_roof_common.h"

#include "sg/DiagonalHippedTopFaces.h"
#include "sg/DiagonalPagodaTopFaces.h"
#include "sg/DiagonalRoofTriangles.h"
#include "sg/RoofCover.h"
#include "sg/RoofCoverHalfPagoda.h"
#include "sg/cDiagonalGableRoof.h"
#include "world/cBaseDiagonalRoof.h"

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
constexpr uint32_t evHalfPagodaCovered = 0x1960;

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

// The x87 and SSE rounding for a scope (the precision is difftest::X87Precision's).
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

// ======== the stand-ins' diagonal extras ========

uint32_t gDiagChanges = 0;
uint32_t gParity[4] = {};        // cells seen by the first cover call: column parity + 2 * row parity
uint32_t gCoverCalls[3] = {};    // 0x3ed7e0, 0x3eda60, 0x3ed460 (counted cases)

// The diagonal inputs read again per column (the step matrix, the origin), changed after a stand-in's call.
void PerturbDiagonal()
{
    if (!gPerturb) return;
    const uint32_t h = Mix(gSeed ^ 0xd1a90000u, gDiagChanges++);
    if (h % 5 == 0) PutFloat(gDiagRoof, 0x6c + (h >> 10 & 4), float(int32_t(h >> 16 & 0xff) - 128) * 0.125f);
}

// For the counters: the cell's column and row parities as the code works them out (the image's GetMinX / GetMinY).
void CountParity(unsigned which)
{
    if (!gCounting) return;
    ++gCoverCalls[which];
    if (gCovers & 1) return;
    const uint32_t cell = gCovers >> 1;
    const uint32_t column = cell % gColumns, row = cell / gColumns;
    using MinFn = float(__thiscall *)(const void *);
    const float minX = reinterpret_cast<MinFn>(GameAddress<void>(0x3f00d0))(gBlock + kRoof);
    const float minY = reinterpret_cast<MinFn>(GameAddress<void>(0x3f0140))(gBlock + kRoof);
    const volatile float x0 = float(column) * 0.5f + minX, y0 = float(row) * 0.5f + minY;
    const auto parity = [](float v) { return uint32_t(int64_t(double(v) + double(v))) & 1; };
    ++gParity[parity(x0) + 2 * parity(y0)];
}

uint32_t __cdecl StandPagodaCoveredDiag(uint32_t id, const float *point, uint32_t level, uint32_t fourth)
{
    CountParity(0);
    const uint32_t r = StandPagodaCovered(id, point, level, fourth);
    PerturbDiagonal();
    return r;
}

// 0x3eda60: the half pagoda cover test with its own event; answers 0 or 1 in the low byte, junk above.
uint32_t __cdecl StandHalfPagodaCovered(uint32_t id, const float *point, uint32_t level, uint32_t fourth)
{
    CountParity(1);
    Ev(evHalfPagodaCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fourth);
    bool covered;
    const uint32_t h = CoverAnswer(covered);
    Perturb(h);
    PerturbDiagonal();
    return (h & 0xffffff00u) | uint32_t(covered);
}

uint32_t __cdecl StandCoveredDiag(uint32_t id, const float *point, uint32_t level, float *height, uint32_t fifth)
{
    CountParity(2);
    const uint32_t r = StandCovered(id, point, level, height, fifth);
    PerturbDiagonal();
    return r;
}

uint32_t __cdecl StandOpenDiag(uint32_t id, uint32_t level, const float *a, const float *b, const float *c, Record *edges,
                               uint32_t side)
{
    const uint32_t r = StandOpen(id, level, a, b, c, edges, side);
    PerturbDiagonal();
    return r;
}

float DrawStep(std::mt19937 &gen) { return gen() % 6 ? Nice(gen, 1.0f) : Wide(gen, 1.0f); }

// ======== the pagoda hipped's extras ========

constexpr uint32_t evSlope = 0x1961, evHipHeights = 0x1962, evSquareOpen = 0x1963;
uint32_t gSlopes = 0, gSlopeKinds[5] = {}, gSquareOpens = 0, gDiagonalOpens = 0;

// 0x3f14f0, the square open test: marked in the log, then the diagonal one's answers.
uint32_t __cdecl StandOpenSquare(uint32_t id, uint32_t level, const float *a, const float *b, const float *c,
                                 Record *edges, uint32_t side)
{
    Ev(evSquareOpen);
    if (gCounting) ++gSquareOpens;
    return StandOpenDiag(id, level, a, b, c, edges, side);
}

uint32_t __cdecl StandOpenDiagonal(uint32_t id, uint32_t level, const float *a, const float *b, const float *c,
                                   Record *edges, uint32_t side)
{
    if (gCounting) ++gDiagonalOpens;
    return StandOpenDiag(id, level, a, b, c, edges, side);
}

// 0x7f65b0: the hip heights into the local vector, as the gable heights' stand-in fills it.
void __cdecl StandHipHeights(uint32_t xs, uint32_t ys, float **vector)
{
    Ev(evHipHeights), Ev(xs), Ev(ys);
    FillGableHeights(vector);
}

// 0x3f01b0: a drawn slope index (0..3, or a wide word in one case in five), the inputs changed after it.
uint32_t __cdecl StandSlopeWorker(const float *n)
{
    Ev(evSlope), Ev(Bits(n[0])), Ev(Bits(n[1])), Ev(Bits(n[2]));
    const uint32_t h = Mix(gSeed ^ 0x3f01b0u, gSlopes++);
    const uint32_t kind = (h >> 4) % 5;
    if (gCounting) ++gSlopeKinds[kind];
    Perturb(h >> 2);
    PerturbDiagonal();
    return kind < 4 ? kind : h;
}

// The stand-in at 0x3f01b0 (and over ours): ecx, edx and xmm3-7 kept, as the original keeps them.
__declspec(naked) uint32_t __cdecl StandSlope(const float *)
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
        push dword ptr [esp + 92]
        call StandSlopeWorker
        add esp, 4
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

// ======== slot 14 of the two pagoda classes ========

struct PagodaCase {
    const char *what;
    uint32_t body;
    uint32_t vtable;
    bool half;
    uint32_t ctors[4];
    bool hipped;
};

template <class EvenFirst, class EvenSecond, class OddFirst, class OddSecond>
void RunPagodaTopFaces(difftest::Context &ctx, const PagodaCase &c)
{
    using TopFn = void(__thiscall *)(void *, Mesh *, uint32_t, uint32_t);
    const TopFn body = ctx.Original<TopFn>(c.body);
    if (GameAddress<void *>(c.vtable)[14] != reinterpret_cast<void *>(body))
        ctx.Fail("the %s vtable's slot 14 is not 0x%x", c.what, c.body);
    Cells cells;
    shape::StandIn pagodaCovered(0x3ed7e0u, &nTSSG::IsPagodaPointCovered,
                                 reinterpret_cast<const void *>(&StandPagodaCoveredDiag));
    shape::StandIn covered(0x3ed460u, &nTSSG::IsRoofPointCovered, reinterpret_cast<const void *>(&StandCoveredDiag));
    shape::StandIn halfCovered(0x3eda60u, &nTSSG::IsHalfPagodaPointCovered,
                               reinterpret_cast<const void *>(&StandHalfPagodaCovered));
    std::optional<shape::StandIn> gable;
    if (c.hipped)
        gable.emplace(0x7f65b0u, &nTSWorld::BuildHipHeights, reinterpret_cast<const void *>(&StandHipHeights));
    else if (c.half)
        gable.emplace(0x7fea40u, &nTSWorld::BuildHalfGableHeights, reinterpret_cast<const void *>(&StandHalfGableHeights));
    else
        gable.emplace(0x7fe920u, &nTSWorld::BuildGableHeights, reinterpret_cast<const void *>(&StandGableHeights));
    roofours::SetNormalStandIns normals(&StandSetNormal<0>, &StandSetNormal<1>);
    shape::StandIn normalSide(0x3f0240u, &nTSSG::RoofNormalSide, reinterpret_cast<const void *>(&StandNormalSide));
    shape::StandIn open(0x3f21b0u, &nTSSG::DiagonalRoofTriangleOpen,
                        reinterpret_cast<const void *>(&StandOpenDiagonal));
    shape::StandIn squareOpen(0x3f14f0u, &nTSSG::RoofTriangleOpen, reinterpret_cast<const void *>(&StandOpenSquare));
    shape::StandIn slope(0x3f01b0u, &nTSSG::RoofNormalSlopeIndex, &StandSlope);
    shape::StandIn ctor0(c.ctors[0], roofours::Ours<EvenFirst>::Constructor(), &StandTriangle<0>);
    shape::StandIn ctor1(c.ctors[1], roofours::Ours<EvenSecond>::Constructor(), &StandTriangle<1>);
    shape::StandIn ctor2(c.ctors[2], roofours::Ours<OddFirst>::Constructor(), &StandTriangle<2>);
    shape::StandIn ctor3(c.ctors[3], roofours::Ours<OddSecond>::Constructor(), &StandTriangle<3>);
    shape::StandIn emit(0x413510u, &nTSSG::cBasePolygon::Emit, &StandEmit);
    std::memset(gCovered, 0, sizeof gCovered), std::memset(gRefused, 0, sizeof gRefused);
    std::memset(gBuilt, 0, sizeof gBuilt), std::memset(gNormals, 0, sizeof gNormals);
    std::memset(gAlongY, 0, sizeof gAlongY), std::memset(gParity, 0, sizeof gParity);
    std::memset(gCoverCalls, 0, sizeof gCoverCalls), std::memset(gSlopeKinds, 0, sizeof gSlopeKinds);
    gSquareOpens = gDiagonalOpens = 0;
    gEmptyRows = gEmptyColumns = gNoRoofs = gNaNCases = gGableNaNs = 0;
    uint32_t sides[3] = {};

    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "%s top faces at %s", c.what, kModes[mode].name);
        for (uint32_t seed = 0; seed < 1500; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            Blob outcome[2];
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                std::mt19937 gen(draw * 2654435761u + c.body);
                BeginDiagRoof(c.vtable);
                gBlock = gDiagRoof;
                for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(gen()));
                PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
                PutBlockPointer(gDiagRoof, 8, &gFaces[0]);
                PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
                PutBlockPointer(gDiagRoof, 0x10, &F(kNode));
                DrawInlineRoof(gen, gDiagRoof);
                PutBlockPointer(gDiagRoof, kRoof, gRoofObjectVT);
                DrawRoofObject(gen);
                const uint32_t k = gen() % 4;
                gDiagRoof[0x41] = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : uint8_t(gen() | 1);
                for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, DrawStep(gen) * 4.0f);
                gCounts[0] = DrawVertexCount(gen), gCounts[1] = DrawVertexCount(gen);
                for (auto &heights : gHeights)
                    for (float &v : heights) v = gen() % 6 ? Nice(gen, 4.0f) : Wide(gen, 4.0f);
                gHeightsRecord[0] = gHeights[gen() % 2];
                const bool noRoofs = gen() % 6 == 0;
                F(kWorld).Set(36, "", noRoofs ? nullptr : &F(kRoofs));
                const uint32_t positionBase = DrawWord(gen), normalIndex = gen() % 3 ? gen() % 2 : DrawWord(gen);
                gCoverMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
                gOpenMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
                gPerturb = gen() % 2, gSeed = uint32_t(gen());
                gCovers = gOpens = gSides = gBuilds = gGableCalls = gNormalCalls = gDiagChanges = gSlopes = 0;
                Face *mesh = &gFaces[1 + gen() % 3];
                bool nan = false;
                if (gen() % 8 == 0) { // the corners, eaves, steps, origin and heights quiet NaNs of drawn payloads
                    for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u, 0x30u, 0x34u}) PutFloat(gDiagRoof + kRoof, off, QuietNaN(gen));
                    for (uint32_t off : {0x6cu, 0x70u}) PutFloat(gDiagRoof, off, QuietNaN(gen));
                    for (auto &heights : gHeights)
                        for (float &v : heights) v = QuietNaN(gen);
                    nan = true;
                }
                gColumns = gCounts[0] - 1;
                const bool first = side == 0 && mode == 0;
                gCounting = first && !gPerturb;
                if (first) {
                    const uint32_t xs = gCounts[0], ys = gCounts[1];
                    gEmptyRows += ys == 1, gEmptyColumns += ys > 1 && xs == 1;
                    if (xs > 1 && ys > 1) ++gAlongY[gDiagRoof[0x41] != 0];
                    gNoRoofs += noRoofs, gNaNCases += nan;
                    ++sides[normalIndex < 2 ? normalIndex : 2];
                }
                ctx.Mark(side ? "ours" : "original");
                difftest::AllocationCounter heap;
                auto ours = nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof));
                if (!side) body(gDiagRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else if (c.hipped) ours.AddPagodaHippedTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else if (c.half) ours.AddPagodaHalfGableTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else ours.AddPagodaGableTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                heap.Stop();
                gCounting = false;
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gCovers), b.push_back(gOpens), b.push_back(gSides), b.push_back(gBuilds);
                b.push_back(gGableCalls), b.push_back(gNormalCalls), b.push_back(gDiagChanges), b.push_back(gSlopes);
                b.push_back(Norm(P(gHeightsRecord[0] == gHeights[0] ? gHeightsRecord : nullptr)));
                for (uint32_t off = 0; off < sizeof gRoofObject; off += 4) b.push_back(BlockWord(gRoofObject, off));
                BlockWords(b, gDiagRoof, kDiagSize);
                svcfx::CaptureFakes(b);
                outcome[side] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    static const char *const kDiagonals[2] = {"falling", "rising"};
    for (int r = 0; r < 2; ++r)
        for (int t = 0; t < 2; ++t) {
            if (gCovered[r][t] < 40) ctx.Fail("path %s triangle %d covered hit %u times (under 40)", kDiagonals[r], t, gCovered[r][t]);
            if (gRefused[r][t] < 40) ctx.Fail("path %s triangle %d refused hit %u times (under 40)", kDiagonals[r], t, gRefused[r][t]);
        }
    for (int k = 0; k < 4; ++k)
        if (gBuilt[k] < 40) ctx.Fail("path: constructor %d built %u times (under 40)", k, gBuilt[k]);
    for (int k = 0; k < 2; ++k)
        if (gNormals[k] < 40) ctx.Fail("path: slot 3 (%d) called %u times (under 40)", k, gNormals[k]);
    // The gable tests every middle with 0x3ed7e0; the half gable the rising split's with 0x3eda60, the falling one's
    // with 0x3ed460; the hipped both splits' with 0x3eda60.
    const bool wanted[3] = {!c.half && !c.hipped, c.half || c.hipped, c.half && !c.hipped};
    for (int k = 0; k < 3; ++k) {
        if (wanted[k] && gCoverCalls[k] < 40) ctx.Fail("path: cover test %d called %u times (under 40)", k, gCoverCalls[k]);
        if (!wanted[k] && gCoverCalls[k]) ctx.Fail("path: cover test %d called %u times (none expected)", k, gCoverCalls[k]);
    }
    for (int k = 0; k < 4; ++k)
        if (gParity[k] < 40) ctx.Fail("path: cell parity %d hit %u times (under 40)", k, gParity[k]);
    for (int k = 0; k < 3; ++k)
        if (sides[k] < 40) ctx.Fail("path: side word kind %d hit %u times (under 40)", k, sides[k]);
    // The hipped's open test is the square one (0x3f14f0), the gables' the diagonal one (0x3f21b0).
    const uint32_t wantedOpens = c.hipped ? gSquareOpens : gDiagonalOpens;
    const uint32_t otherOpens = c.hipped ? gDiagonalOpens : gSquareOpens;
    if (wantedOpens < 40) ctx.Fail("path: the class's open test called %u times (under 40)", wantedOpens);
    if (otherOpens) ctx.Fail("path: the other open test called %u times (none expected)", otherOpens);
    if (c.hipped) { // no halves (+0x41 unread); each built triangle's slope index instead
        for (int k = 0; k < 5; ++k)
            if (gSlopeKinds[k] < 40) ctx.Fail("path: slope index kind %d hit %u times (under 40)", k, gSlopeKinds[k]);
    } else {
        if (gAlongY[0] < 40) ctx.Fail("path: halves along x hit %u times (under 40)", gAlongY[0]);
        if (gAlongY[1] < 40) ctx.Fail("path: halves along y hit %u times (under 40)", gAlongY[1]);
    }
    if (gEmptyRows < 40) ctx.Fail("path: no rows hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: no columns hit %u times (under 40)", gEmptyColumns);
    if (gNoRoofs < 40) ctx.Fail("path: GetRoofs null hit %u times (under 40)", gNoRoofs);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
    if (gGableNaNs < 40) ctx.Fail("path: NaN gable heights hit %u times (under 40)", gGableNaNs);
}

} // namespace
} // namespace sgroof

DIFF_TEST(DiagonalSGRoof_PagodaGableTopFaces, 0x3de290)
{
    static const sgroof::PagodaCase c{"pagoda gable", 0x3de290, 0xdc1d64, false,
                                        {0x412a20, 0x412c30, 0x412e40, 0x413050}};
    sgroof::RunPagodaTopFaces<nTSSG::cEvenTriangleFirstGable, nTSSG::cEvenTriangleSecondGable,
                                nTSSG::cOddTriangleFirstGable, nTSSG::cOddTriangleSecondGable>(ctx, c);
}

DIFF_TEST(DiagonalSGRoof_PagodaHalfGableTopFaces, 0x3deed0)
{
    static const sgroof::PagodaCase c{"pagoda half gable", 0x3deed0, 0xdc1e34, true,
                                        {0x412ae0, 0x412cf0, 0x412f00, 0x413110}};
    sgroof::RunPagodaTopFaces<nTSSG::cEvenTriangleFirstHalfGable, nTSSG::cEvenTriangleSecondHalfGable,
                                nTSSG::cOddTriangleFirstHalfGable, nTSSG::cOddTriangleSecondHalfGable>(ctx, c);
}

DIFF_TEST(DiagonalSGRoof_PagodaHippedTopFaces, 0x3dfb30)
{
    static const sgroof::PagodaCase c{"pagoda hipped", 0x3dfb30, 0xdc1bc0, false,
                                        {0x412b90, 0x412da0, 0x412fb0, 0x4131c0}, true};
    sgroof::RunPagodaTopFaces<nTSSG::cEvenTriangleFirstHipped, nTSSG::cEvenTriangleSecondHipped,
                                nTSSG::cOddTriangleFirstHipped, nTSSG::cOddTriangleSecondHipped>(ctx, c);
}
