// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// Differential tests for the square snow roofs' shared bodies (lane 261117l, scenegraph row LT3g;
// src/sg/SquareSnowRoof.cpp): shared_vf_3e1810 (slot 14 of cGableRoofSnow and cTallGableRoofSnow), shared_vf_3eb3d0
// (slot 24 of those two and cPagodaGableRoofSnow) and shared_vf_3ee9a0 (slot 19 of nine square and four diagonal snow
// classes). Hook shape: the original and ours run on the same block (gBigRoof of tests/sg_base_roof_fixture.h, on a copy
// of each class's image vtable in turn, each checked to hold the body at its slot) over that fixture's fakes and the
// pieces of tests/sg_gable_roof_common.h. A file of its own: tests/sg_snow_roof_faces.cpp's names (its grid stand-ins)
// clash with the common header's.
//
// - Slot 14 (0x3e1810): tests/sg_snow_top_faces_fixture.h's runner (its comment lists the inputs, stand-ins and
//   throws).
// - Slot 24 (0x3eb3d0): the base elevation (+0x60: nice, wide, NaN payloads, -0, infinities, denormals), the group
//   name cell 0x100f964 (the image's or a drawn word); the roof's slots 9 and 14 and the mesh's 0, 1, 27 log; the mesh
//   reset moves the base and slot 9 the name cell, in half the cases.
// - Slot 19 (0x3ee9a0): the roof's slots 7, 8, 24 log; the scene graph cell cached or empty; the level node (one of two,
//   never null: the original calls its slot 94 untested); the shape's state word +0x10 zero or not (in the copy or in a
//   block slot 52 hands back); in half the cases slot 7 moves the mesh builder (+8), slot 52 the shape (+0xc, to a
//   second shape fake) and the geometry node (+0x10), slot 42 the geometry node again.
// - Five float modes (x87 53 / 24-bit nearest, 53-bit down, up, chop) for slots 14 and 24. Outcome: the log, the heap
//   counts, the call counters, the block's words, the fakes. Path counters as each runner's checks list.
#include "sg_gable_roof_common.h"
#include "sg/SquareSnowRoofTypes.h"
#include "sg_snow_top_faces_fixture.h"

#include "sg/DiagonalSnowTopFaces.h"
#include "sg/RoofCover.h"
#include "sg/RoofTriangles.h"
#include "sg/SnowRoofFaces.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <xmmintrin.h>

namespace sgroof {
namespace {

constexpr uint32_t kMeshVTables[3] = {0xdc00a8, 0xdc0fe4, 0xdc1960}; // and cPagodaGableRoofSnow
constexpr uint32_t kRebuildVTables[13] = {0xdc00a8, 0xdc0fe4, 0xdc1960, 0xdc0974, 0xdc0b08, 0xdc04a8, 0xdc07e0,
                                          0xdc1af4, 0xdc17c8, 0xdc0bd4, 0xdc0d78, 0xdc0574, 0xdc1c90};

// ======== slot 14: the gable's (0x3e1810; tests/sg_snow_top_faces_fixture.h) ========

constexpr uint32_t kTopVTables[2] = {0xdc00a8, 0xdc0fe4}; // cGableRoofSnow, cTallGableRoofSnow

void OurGableTop(uint8_t *block, Mesh *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    reinterpret_cast<nTSSG::cGableRoofSnow *>(block)->cGableRoofSnow::AddTopFaces(mesh, positionBase, normalIndex);
}

void RunSnowTopFaces(difftest::Context &ctx)
{
    static const snowtop::Body kBody = {"square snow top faces", 0x3e1810, kTopVTables, 2, &OurGableTop, true};
    snowtop::RunTopFaces(ctx, kBody);
}

// ======== slot 24: BuildSnowMesh (0x3eb3d0) ========

uint32_t gMeshChanges = 0;

// The mesh's reset: logged as the fixture's; then (perturbing) the base elevation moved (read after it).
void __fastcall SnowFaceReset(Face *self, void *, uint32_t v)
{
    FaceReset(self, nullptr, v);
    if (gPerturb) PutFloat(gBigRoof, 0x60, float(int32_t(Mix(gSeed, gMeshChanges++) >> 8 & 0xff) - 128) * 0.125f);
}

// Slot 9: logged as the common fake; then (perturbing) the group name cell and the base moved (neither read again).
void __fastcall SnowSlot9(void *self, void *, Mesh *mesh, float x, float y, float z)
{
    RoofSlot9(self, nullptr, mesh, x, y, z);
    if (!gPerturb) return;
    ++gMeshChanges;
    PutFloat(gBigRoof, 0x60, float(int32_t(Mix(gSeed, gMeshChanges++) >> 8 & 0xff) - 128) * 0.25f);
}

float DrawBase(std::mt19937 &gen, unsigned kind)
{
    switch (kind) {
    case 0: return Nice(gen, 2.0f);
    case 1: return Wide(gen, 2.0f);
    case 2: return QuietNaN(gen);
    case 3: return -0.0f;
    case 4: return gen() % 2 ? INFINITY : -INFINITY;
    default: {
        const uint32_t w = (uint32_t(gen()) & 0x807fffffu) | 1u; // a denormal of either sign
        float f;
        std::memcpy(&f, &w, 4);
        return f;
    }
    }
}

void RunSnowMesh(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, Mesh *)>(0x3eb3d0);
    for (uint32_t vt : kMeshVTables)
        if (GameAddress<void *>(vt)[24] != reinterpret_cast<void *>(original)) ctx.Fail("vtable 0x%x's slot 24 is not 0x3eb3d0", vt);
    Cells cells;
    uint32_t kinds[6] = {}, perVtable[3] = {}, changed = 0;
    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "square snow mesh at %s", kModes[mode].name);
        for (uint32_t seed = 0; seed < 900; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            const unsigned v = seed % 3, kind = seed / 3 % 6;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                BeginSide();
                gFaceVT[0] = reinterpret_cast<void *>(&SnowFaceReset);
                std::mt19937 gen(draw * 2654435761u + 0x3eb3d0u);
                BeginBigRoof(kMeshVTables[v]);
                gBigRoofVT[9] = reinterpret_cast<void *>(&SnowSlot9);
                gBigRoofVT[14] = reinterpret_cast<void *>(&RoofSlot14);
                gBlock = gBigRoof;
                for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(gen()));
                PutBlockPointer(gBigRoof, 0, gBigRoofVT);
                PutBlockPointer(gBigRoof, 8, &gFaces[0]);
                PutBlockPointer(gBigRoof, 0xc, &F(kShape));
                PutBlockPointer(gBigRoof, 0x10, &F(kNode));
                PutFloat(gBigRoof, 0x60, DrawBase(gen, kind));
                gPerturb = gen() % 2, gSeed = uint32_t(gen()), gMeshChanges = 0;
                Face *mesh = &gFaces[1 + gen() % 3];
                if (run == 0 && mode == 0) ++kinds[kind], ++perVtable[v], changed += gPerturb;
                ctx.Mark(run ? "ours" : "original");
                difftest::AllocationCounter heap;
                if (run) reinterpret_cast<nTSSG::cGableRoofSnow *>(gBigRoof)->cGableRoofSnow::BuildSnowMesh(reinterpret_cast<Mesh *>(mesh));
                else original(gBigRoof, reinterpret_cast<Mesh *>(mesh));
                heap.Stop();
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gMeshChanges);
                BlockWords(b, gBigRoof, sizeof gBigRoof);
                svcfx::CaptureFakes(b);
                outcome[run] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    for (int k = 0; k < 6; ++k)
        if (kinds[k] < 40) ctx.Fail("path: base kind %d hit %u times (under 40)", k, kinds[k]);
    for (int k = 0; k < 3; ++k)
        if (perVtable[k] < 40) ctx.Fail("path: vtable 0x%x hit %u times (under 40)", kMeshVTables[k], perVtable[k]);
    if (changed < 40) ctx.Fail("path: perturbed cases %u (under 40)", changed);
}

// ======== slot 19: RebuildSnow (0x3ee9a0) ========

// Slot 7: logged; then (perturbing) the mesh builder moved (slot 24 reads it after).
void __fastcall SnowSlot7(void *self, void *)
{
    RoofSlotPlain<7>(self, nullptr);
    if (!gPerturb) return;
    const uint32_t h = Mix(gSeed, 7);
    PutBlockPointer(gBigRoof, 8, h % 3 == 0 ? nullptr : &gFaces[1 + h % 3]);
}

// The geometry node the shape calls may move it to (read for slot 41).
uint32_t gRebuildChanges = 0;
void MoveGeometryNode()
{
    const uint32_t h = Mix(gSeed ^ 0x3ee9a0u, gRebuildChanges++);
    PutBlockPointer(gBigRoof, 0x10, h % 3 == 0 ? nullptr : h % 3 == 1 ? &F(kNode) : &F(kPart6c));
}

// Slot 52: the common state answer; then (perturbing) the shape moved to the second shape fake and the node moved.
uint32_t SnowShapeState(Obj *self, uint32_t *args)
{
    const uint32_t r = ShapeState(self, args);
    if (gPerturb) {
        PutBlockPointer(gBigRoof, 0xc, &F(kPart68));
        MoveGeometryNode();
    }
    return r;
}

uint32_t SnowShapeFlag(Obj *, uint32_t *)
{
    if (gPerturb) MoveGeometryNode();
    return 0;
}

void RunRebuildSnow(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3ee9a0);
    for (uint32_t vt : kRebuildVTables)
        if (GameAddress<void *>(vt)[19] != reinterpret_cast<void *>(original)) ctx.Fail("vtable 0x%x's slot 19 is not 0x3ee9a0", vt);
    Cells cells;
    uint32_t paths[2][2] = {}, perVtable[13] = {}, owned = 0, changed = 0, nodes[2] = {};
    for (uint32_t seed = 0; seed < 2600; ++seed) {
        const bool cached = seed % 2, stateSet = seed / 2 % 2;
        const unsigned v = seed / 4 % 13;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(kRebuildVTables[v]);
            gBigRoofVT[7] = reinterpret_cast<void *>(&SnowSlot7);
            gBigRoofVT[8] = reinterpret_cast<void *>(&RoofSlotPlain<8>);
            gBigRoofVT[24] = reinterpret_cast<void *>(&RoofSlotMesh<24>);
            svcfx::AddRange(gShapeState, sizeof gShapeState, 0x7a0000);
            std::mt19937 g(seed * 2654435761u + 0x3ee9a0u);
            for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(g()));
            PutBlockPointer(gBigRoof, 0, gBigRoofVT);
            PutBlockPointer(gBigRoof, 8, g() % 4 ? &gFaces[0] : nullptr);
            PutBlockPointer(gBigRoof, 0xc, &F(kShape));
            PutBlockPointer(gBigRoof, 0x10, g() % 4 ? &F(kNode) : nullptr);
            DrawRoofObject(g);
            const bool otherNode = g() % 2;
            F(kMgr).Set(9, "d", otherNode ? &F(kPart6c) : &F(kLevel));
            for (unsigned node : {unsigned(kLevel), unsigned(kPart6c)}) F(node).Set(94, "p");
            for (unsigned shape : {unsigned(kShape), unsigned(kPart68)}) {
                F(shape).Set(52, "p", 0u, &SnowShapeState);
                F(shape).Set(42, "d", 0u, &SnowShapeFlag);
                F(shape).Set(41, "pd");
                F(shape).Set(34, "xx", 0u, &LogBindNames);
            }
            gStateWord = stateSet ? (g() % 2 ? 1u : uint32_t(g()) | 0x100u) : 0u;
            gStateOwn = g() % 3 == 0;
            gPerturb = g() % 2, gSeed = uint32_t(g()), gRebuildChanges = 0;
            *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;
            if (side == 0) owned += gStateOwn, changed += gPerturb, ++nodes[otherNode];
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) reinterpret_cast<nTSSG::cGridSnowRoof *>(gBigRoof)->cGridSnowRoof::Rebuild();
            else original(gBigRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations())), b.push_back(gRebuildChanges);
            BlockWords(b, gBigRoof, sizeof gBigRoof);
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++paths[cached][stateSet], ++perVtable[v];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "square snow rebuild", seed)) return;
    }
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < 2; ++s)
            if (paths[c][s] < 40) ctx.Fail("path: cell %d state word %d hit %u times (under 40)", c, s, paths[c][s]);
    for (int k = 0; k < 13; ++k)
        if (perVtable[k] < 40) ctx.Fail("path: vtable 0x%x hit %u times (under 40)", kRebuildVTables[k], perVtable[k]);
    for (int k = 0; k < 2; ++k)
        if (nodes[k] < 40) ctx.Fail("path: level node %d hit %u times (under 40)", k, nodes[k]);
    if (owned < 40) ctx.Fail("path: slot 52's own block hit %u times (under 40)", owned);
    if (changed < 40) ctx.Fail("path: perturbed cases %u (under 40)", changed);
}

} // namespace
} // namespace sgroof

DIFF_TEST(SquareSnowRoof_SnowTopFaces, 0x3e1810) { sgroof::RunSnowTopFaces(ctx); }
DIFF_TEST(SquareSnowRoof_BuildSnowMesh, 0x3eb3d0) { sgroof::RunSnowMesh(ctx); }
DIFF_TEST(BaseSGRoofSnow_RebuildSnow, 0x3ee9a0) { sgroof::RunRebuildSnow(ctx); }
