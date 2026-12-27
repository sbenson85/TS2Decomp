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
// Differential tests for the diagonal gable scene roofs' slot 14 and slot 19 (lane 261116p, scenegraph row LT3j1;
// src/sg/cDiagonalGableRoof.cpp): shared_vf_3db5e0 (AddTopFaces: the diagonal gable's and tall gable's) and
// shared_vf_3ee5a0 (Rebuild: the diagonal gable's, tall gable's and pagoda gable's). Hook shape: the original and ours
// run on the same block over the fakes of tests/sg_base_roof_fixture.h and the stand-ins of tests/sg_gable_roof_common.h.
//
// - TopFaces (0x3db5e0): a 0xec-byte block of drawn words on a copy of the class's image vtable (slot 17 the heights
//   fake); the inline roof (+0x1c) on the counts fake's vtable (x, y: 1..16, often 1 or 2), its corners, eaves widths and
//   flags, type, id and level drawn (sg_gable_roof_common.h's DrawInlineRoof); the step matrix (0x100fde0, saved and
//   restored) and the origin corner (+0x6c / +0x70) drawn from Nice / Wide (zeros, -0, denormals, infinities, NaNs); one
//   case in eight with the corners, eaves, matrix, origin and heights quiet NaNs of drawn payloads and signs. Stood in on
//   both sides: IsRoofPointCovered 0x3ed460 (ours), RoofNormalSide 0x3f0240 (ours), the four gable triangle constructors
//   (0x412a20, 0x412c30, 0x412e40, 0x413050, ours), Emit 0x413510 (ours) and the open test 0x3f21b0 (ours, lane
//   261117b). The cover and open stand-ins answer drawn (never, always, a third) and,
//   in half the cases, change after each call the inputs the code reads again: the heights record's data, the inline
//   roof's corners, eaves, id, level and flags, the matrix and the origin (and +0x41, read once). The world database's
//   GetRoofs answers null in one case in six. Three x87 modes (53, 24, 64-bit), 2000 cases each. Outcome: the log (every
//   stand-in's arguments: points and normals as bits, the edge records, the side word), the heap counts, the call
//   counters, the block's words, the fakes. Path counters: each [diagonal][triangle] covered and refused, each
//   constructor, each class, empty rows and columns, both halves' axes, GetRoofs null, NaN cases.
// - Rebuild (0x3ee5a0, each of the three classes): slots 8 and 7 logging fakes, the mesh builder 0x3ea450 (ours, lane
//   261117b) stood in on both sides by a logging stand-in, then the gable's subset attach: the cached state cell empty or set, slot 52's state word set or
//   clear (from the caller's copy or its own block), the node and mesh builder null or set. Outcome: the log, the cell,
//   the heap counts, the block's words, the fakes.
#include "sg_gable_roof_common.h"

#include "sg/DiagonalRoofTriangles.h"
#include "sg/cDiagonalGableRoof.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>

namespace sgroof {
namespace {

constexpr uint32_t kDiagSize = nTSSG::cDiagonalGableRoof::kSize;
constexpr uint32_t evMesh = 0x2b00;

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

// ======== slot 14: AddTopFaces (0x3db5e0) ========

uint32_t gDiagChanges = 0;

// The diagonal inputs read again per column (the step matrix, the origin), changed after a stand-in's call.
void PerturbDiagonal()
{
    if (!gPerturb) return;
    const uint32_t h = Mix(gSeed ^ 0xd1a90000u, gDiagChanges++);
    if (h % 5 == 0) PutFloat(gDiagRoof, 0x6c + (h >> 10 & 4), float(int32_t(h >> 16 & 0xff) - 128) * 0.125f);
}

uint32_t __cdecl StandCoveredDiag(uint32_t id, const float *point, uint32_t level, float *height, uint32_t fifth)
{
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

struct DiagClass {
    const char *name;
    uint32_t vtable;
};
constexpr DiagClass kTopClasses[2] = {{"diagonal gable", 0xdc0244}, {"diagonal tall gable", 0xdc1180}};

float DrawStep(std::mt19937 &gen) { return gen() % 6 ? Nice(gen, 1.0f) : Wide(gen, 1.0f); }

void RunTopFaces(difftest::Context &ctx)
{
    using TopFn = void(__thiscall *)(void *, Mesh *, uint32_t, uint32_t);
    const TopFn body = ctx.Original<TopFn>(0x3db5e0);
    for (const DiagClass &c : kTopClasses)
        if (GameAddress<void *>(c.vtable)[14] != reinterpret_cast<void *>(body))
            ctx.Fail("the %s vtable's slot 14 is not 0x3db5e0", c.name);
    Cells cells;
    shape::StandIn covered(0x3ed460u, &nTSSG::IsRoofPointCovered, &StandCoveredDiag);
    shape::StandIn normalSide(0x3f0240u, &nTSSG::RoofNormalSide, &StandNormalSide);
    shape::StandIn open(0x3f21b0u, &nTSSG::DiagonalRoofTriangleOpen, &StandOpenDiag);
    shape::StandIn ctor0(0x412a20u, roofours::Ours<nTSSG::cEvenTriangleFirstGable>::Constructor(), &StandTriangle<0>);
    shape::StandIn ctor1(0x412c30u, roofours::Ours<nTSSG::cEvenTriangleSecondGable>::Constructor(), &StandTriangle<1>);
    shape::StandIn ctor2(0x412e40u, roofours::Ours<nTSSG::cOddTriangleFirstGable>::Constructor(), &StandTriangle<2>);
    shape::StandIn ctor3(0x413050u, roofours::Ours<nTSSG::cOddTriangleSecondGable>::Constructor(), &StandTriangle<3>);
    shape::StandIn emit(0x413510u, &nTSSG::cBasePolygon::Emit, &StandEmit);
    std::memset(gCovered, 0, sizeof gCovered), std::memset(gRefused, 0, sizeof gRefused);
    std::memset(gBuilt, 0, sizeof gBuilt), std::memset(gAlongY, 0, sizeof gAlongY);
    std::memset(gClassCases, 0, sizeof gClassCases);
    gEmptyRows = gEmptyColumns = gNoRoofs = gNaNCases = 0;

    static const difftest::X87Pc kModes[3] = {difftest::X87Pc::Bits53, difftest::X87Pc::Bits24, difftest::X87Pc::Bits64};
    static const char *const kModeNames[3] = {"53-bit", "24-bit", "64-bit"};
    for (int mode = 0; mode < 3; ++mode) {
        difftest::X87Precision precision(kModes[mode]);
        char label[64];
        std::snprintf(label, sizeof label, "top faces at %s", kModeNames[mode]);
        for (uint32_t seed = 0; seed < 2000; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            Blob outcome[2];
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                std::mt19937 gen(draw * 2654435761u + 0x3db5e0u);
                const unsigned cls = draw % 2;
                BeginDiagRoof(kTopClasses[cls].vtable);
                gBlock = gDiagRoof;
                for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(gen()));
                PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
                PutBlockPointer(gDiagRoof, 8, &gFaces[0]);
                PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
                PutBlockPointer(gDiagRoof, 0x10, &F(kNode));
                DrawInlineRoof(gen, gDiagRoof);
                PutBlockPointer(gDiagRoof, kRoof, gRoofObjectVT);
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
                gCovers = gOpens = gSides = gBuilds = gGableCalls = gNormalCalls = gDiagChanges = 0;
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
                    gNoRoofs += noRoofs, gNaNCases += nan, ++gClassCases[cls];
                }
                ctx.Mark(side ? "ours" : "original");
                difftest::AllocationCounter heap;
                if (side) nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof)).AddTopFaces(reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                else body(gDiagRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
                heap.Stop();
                gCounting = false;
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gCovers), b.push_back(gOpens), b.push_back(gSides), b.push_back(gBuilds);
                b.push_back(gDiagChanges);
                b.push_back(Norm(P(gHeightsRecord[0] == gHeights[0] ? gHeightsRecord : nullptr)));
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
    for (unsigned k = 0; k < 2; ++k)
        if (gClassCases[k] < 40) ctx.Fail("path: the %s's vtable hit %u times (under 40)", kTopClasses[k].name, gClassCases[k]);
    if (gEmptyRows < 40) ctx.Fail("path: no rows hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: no columns hit %u times (under 40)", gEmptyColumns);
    if (gAlongY[0] < 40) ctx.Fail("path: halves along x hit %u times (under 40)", gAlongY[0]);
    if (gAlongY[1] < 40) ctx.Fail("path: halves along y hit %u times (under 40)", gAlongY[1]);
    if (gNoRoofs < 40) ctx.Fail("path: GetRoofs null hit %u times (under 40)", gNoRoofs);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
}

// ======== slot 19: Rebuild (0x3ee5a0) ========

void __fastcall StandDiagMesh(void *self, void *, Mesh *mesh) { Ev(evMesh), Ev(Norm(P(self))), Ev(Norm(P(mesh))); }

constexpr DiagClass kRebuildClasses[3] = {
    {"diagonal gable", 0xdc0244}, {"diagonal tall gable", 0xdc1180}, {"diagonal pagoda gable", 0xdc1d64}};

void __fastcall StandOurMesh(nTSSG::DiagonalRoofGeometry *geometry, void *, Mesh *mesh)
{
    StandDiagMesh(&geometry->scene, nullptr, mesh);
}

void RunRebuild(difftest::Context &ctx)
{
    using RebuildFn = void(__thiscall *)(void *);
    const RebuildFn original = ctx.Original<RebuildFn>(0x3ee5a0);
    for (const DiagClass &c : kRebuildClasses)
        if (GameAddress<void *>(c.vtable)[19] != reinterpret_cast<void *>(original))
            ctx.Fail("the %s vtable's slot 19 is not 0x3ee5a0", c.name);
    Cells cells;
    shape::CodePatch imageMesh(0x3ea450u, shape::CodeOf(&StandDiagMesh));
    shape::CodePatch ourMesh(shape::MemberCode(&nTSSG::DiagonalRoofGeometry::BuildMesh), shape::CodeOf(&StandOurMesh));
    uint32_t paths[2][2] = {}, members[4] = {}, perClass[3] = {};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const bool cached = seed % 2, stateSet = seed / 2 % 2;
        const unsigned cls = seed / 4 % 3;
        uint32_t memberKind = 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginDiagRoof(kRebuildClasses[cls].vtable);
            gDiagRoofVT[7] = reinterpret_cast<void *>(&RoofSlotPlain<7>);
            gDiagRoofVT[8] = reinterpret_cast<void *>(&RoofSlotPlain<8>);
            svcfx::AddRange(gShapeState, sizeof gShapeState, 0x7a0000);
            std::mt19937 g(seed * 2654435761u + 0x3ee5a0u);
            for (uint32_t off = 0; off < kDiagSize; off += 4) PutBlockWord(gDiagRoof, off, uint32_t(g()));
            PutBlockPointer(gDiagRoof, 0, gDiagRoofVT);
            const bool hasMesh = g() % 4 != 0, hasNode = g() % 4 != 0;
            memberKind = uint32_t(hasMesh) | uint32_t(hasNode) << 1;
            PutBlockPointer(gDiagRoof, 8, hasMesh ? &gFaces[0] : nullptr);
            PutBlockPointer(gDiagRoof, 0xc, &F(kShape));
            PutBlockPointer(gDiagRoof, 0x10, hasNode ? &F(kNode) : nullptr);
            DrawRoofObject(g);
            F(kMgr).Set(9, "d", &F(kLevel));
            F(kLevel).Set(94, "p");
            F(kShape).Set(52, "p", 0u, &ShapeState);
            F(kShape).Set(42, "d");
            F(kShape).Set(41, "pd");
            F(kShape).Set(34, "xx", 0u, &LogBindNames);
            gStateWord = stateSet ? (g() % 2 ? 1u : uint32_t(g()) | 0x100u) : 0u;
            gStateOwn = g() % 3 == 0;
            *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) nTSSG::DiagonalRoofGeometry(*reinterpret_cast<nTSSG::cDiagonalGableRoof *>(gDiagRoof)).Rebuild();
            else original(gDiagRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            BlockWords(b, gDiagRoof, kDiagSize);
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++paths[cached][stateSet], ++members[memberKind], ++perClass[cls];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], kRebuildClasses[cls].name, seed)) return;
    }
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < 2; ++s)
            if (paths[c][s] < 40) ctx.Fail("path: cell %d state word %d hit %u times (under 40)", c, s, paths[c][s]);
    for (int k = 0; k < 4; ++k)
        if (members[k] < 15) ctx.Fail("path: members %d hit %u times (under 15)", k, members[k]);
    for (int k = 0; k < 3; ++k)
        if (perClass[k] < 40) ctx.Fail("path: the %s hit %u times (under 40)", kRebuildClasses[k].name, perClass[k]);
}

} // namespace
} // namespace sgroof

DIFF_TEST(DiagonalSGRoof_TopFaces, 0x3db5e0) { sgroof::RunTopFaces(ctx); }
DIFF_TEST(DiagonalSGRoof_Rebuild, 0x3ee5a0) { sgroof::RunRebuild(ctx); }
