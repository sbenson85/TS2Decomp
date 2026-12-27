// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// Differential tests for nTSSG::cBaseSGRoof's small slots (lane 261116c, scenegraph row LT3c2; src/sg/cBaseSGRoof.cpp and
// cBaseSGRoof.grid.cpp). Hook shape: the original and ours run on the same roof block, over the fakes of
// tests/sg_base_roof_fixture.h.
//
// - Destruct (slot 3, 0x3d4230): each of the three members null or set, flags 0, 1 and junk above bit 0, the refcount
//   word drawn: the log (the releases in order), the block's words after (the cRZUnknown vtable written), the deletes
//   (count, block, size) and the result.
// - CreateParts (slot 6, 0x3ec5c0) and AddBuilders (slot 7, 0x3f2be0): the old members null or set, each GetClassObject
//   answer handed out (counted), null or nothing written, its result word drawn (0, 1, high bits): the log (the director
//   getter, the ids, the out pointers, AddPart's parts as their virtual bases, the releases), the result, the block's
//   words, every fake's count and the heap blocks.
// - ClearParts (slot 8, 0x3d9cd0): the node's slot 33.
// - AddGridPositions (slot 9, 0x3d5440) and AddDiagonalGridPositions (slot 10, 0x3d4f40), at both x87 precisions: the roof
//   object's corners, type, eaves flags and widths, pitch and level drawn (NaN, infinities, -0, denormals), the counts 0
//   to 16 each, the heights, x / y / z and the origin (the diagonal matrix 0x100fde0 is the image's own, a read-only
//   constant in the source: not drawn, not changed); half the cases change the heights record's data pointer, the origin
//   and the pitches between positions (the first two must be read again for every vertex, the pitches once): the log (slots 17 / 18, the counts, every position's
//   bits) and the heap blocks.
// - AddGridTexCoords (slot 11, 0x3d5ce0), at both precisions: the hundred coordinates.
// - AttachShape (slot 21, 0x3f12e0): the scene graph cell cached or empty (the framework service hands the system out,
//   counted, and it is released), the manager's node or none, mShape set or null, the level word drawn: the log, the
//   cell, the counts.
#include "difftest.h"
#include "hook/SGRoofCode.h"
#include "sg_base_roof_fixture.h"
#include "sg_lighting_common.h"

#include "sg/cBaseSGRoof.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace sgroof {

using nTSSG::cBaseSGRoof;
using Mesh = nGZSceneGraph::cIIndexedMeshBuilder;

cBaseSGRoof *Ours(void *block) { return reinterpret_cast<cBaseSGRoof *>(block); }

void PutWord(uint8_t *at, uint32_t offset, uint32_t w) { std::memcpy(at + offset, &w, 4); }
void PutPointer(uint8_t *at, uint32_t offset, const void *p) { PutWord(at, offset, P(p)); }

uint32_t DrawResult(std::mt19937 &gen)
{
    switch (gen() % 5) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 0xffffff00u | (gen() & 0xff);
    case 3: return 0x80000000u;
    default: return uint32_t(gen());
    }
}

void PlanAnswer(unsigned i, unsigned mode, uint32_t result, void *object, unsigned counted)
{
    gAnswers[i] = Answer{mode, result, object, counted};
    gAnswerCount = i + 1;
}

// ---- slot 3 ----
void RunDestruct(difftest::Context &ctx)
{
    auto original = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x3d4230);
    Cells cells;
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 0; seed < 8 * 4 * 4; ++seed) {
        const unsigned members = seed % 8, flagKind = seed / 8 % 4;
        std::mt19937 gen(seed * 2654435761u + 0x3d4230u);
        const uint32_t refs = uint32_t(gen());
        const uint32_t flags = flagKind == 0 ? 0 : flagKind == 1 ? 1 : flagKind == 2 ? (gen() | 1u) : (gen() & ~1u);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            uint8_t *roof = static_cast<uint8_t *>(::operator new(0x14));
            svcfx::AddRange(roof, 0x14, 0x790000);
            PutPointer(roof, 0, gRoofVT);
            PutWord(roof, 4, refs);
            PutPointer(roof, 8, members & 1 ? &gFaces[0] : nullptr);
            PutPointer(roof, 0xc, members & 2 ? &F(kShape) : nullptr);
            PutPointer(roof, 0x10, members & 4 ? &F(kNode) : nullptr);
            gWatchedRoof = roof; // read by the parts' Release, before the block is freed
            ctx.Mark(side ? "ours" : "original");
            deletes.Begin();
            void *r = side ? reinterpret_cast<decltype(original)>(&sgcode_cBaseSGRoofDelete)(roof, flags) : original(roof, flags);
            deletes.End();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(r == roof);
            RoofWords(b, roof);
            b.push_back(uint32_t(deletes.Count()));
            bool deleted = false;
            for (int i = 0; i < deletes.Count(); ++i) {
                b.push_back(deletes.At(i).block == roof), b.push_back(deletes.At(i).size);
                deleted = deleted || deletes.At(i).block == roof;
            }
            svcfx::CaptureFakes(b);
            deletes.Release();
            if (!deleted) ::operator delete(roof);
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "destruct", seed)) return;
    }
}

// ---- slots 6 and 7 ----
void RunCreateParts(difftest::Context &ctx)
{
    auto original = ctx.Original<uint32_t(__thiscall *)(void *)>(0x3ec5c0);
    Cells cells;
    for (uint32_t seed = 0; seed < 36 * 8; ++seed) {
        const unsigned old = seed % 4, modes = seed / 4 % 9;
        std::mt19937 gen(seed * 2654435761u + 0x3ec5c0u);
        const uint32_t refs = uint32_t(gen()), results[2] = {DrawResult(gen), DrawResult(gen)};
        const bool mesh = gen() % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            PlanAnswer(0, modes % 3, results[0], &F(kNewShape), kNewShape);
            PlanAnswer(1, modes / 3, results[1], &F(kNewNode), kNewNode);
            PutPointer(gRoof, 0, gRoofVT);
            PutWord(gRoof, 4, refs);
            PutPointer(gRoof, 8, mesh ? &gFaces[0] : nullptr);
            PutPointer(gRoof, 0xc, old & 1 ? &F(kShape) : nullptr);
            PutPointer(gRoof, 0x10, old & 2 ? &F(kNode) : nullptr);
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            const uint32_t r = side ? Ours(gRoof)->cBaseSGRoof::CreateParts() : original(gRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(r), b.push_back(gAnswered);
            RoofWords(b, gRoof);
            svcfx::CaptureFakes(b);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "create parts", seed)) return;
    }
}

void RunAddBuilders(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3f2be0);
    Cells cells;
    for (uint32_t seed = 0; seed < 54 * 6; ++seed) {
        const bool old = seed % 2;
        const unsigned modes = seed / 2 % 27;
        std::mt19937 gen(seed * 2654435761u + 0x3f2be0u);
        const uint32_t refs = uint32_t(gen()), results[3] = {DrawResult(gen), DrawResult(gen), DrawResult(gen)};
        const bool shape = gen() % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            PlanAnswer(0, modes % 3, results[0], &gFaces[1], kNewMesh);
            PlanAnswer(1, modes / 3 % 3, results[1], &gFaces[2], kCompactor);
            PlanAnswer(2, modes / 9, results[2], &gFaces[3], kBounds);
            PutPointer(gRoof, 0, gRoofVT);
            PutWord(gRoof, 4, refs);
            PutPointer(gRoof, 8, old ? &gFaces[0] : nullptr);
            PutPointer(gRoof, 0xc, shape ? &F(kShape) : nullptr);
            PutPointer(gRoof, 0x10, &F(kNode));
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) Ours(gRoof)->cBaseSGRoof::AddBuilders();
            else original(gRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(gAnswered);
            RoofWords(b, gRoof);
            svcfx::CaptureFakes(b);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "add builders", seed)) return;
    }
}

// ---- slot 8 ----
void RunClearParts(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3d9cd0);
    Cells cells;
    for (uint32_t seed = 0; seed < 8; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            F(kNode).Set(33, "", seed * 0x01010101u);
            PutPointer(gRoof, 0, gRoofVT);
            PutWord(gRoof, 4, seed);
            PutPointer(gRoof, 8, seed & 1 ? &gFaces[0] : nullptr);
            PutPointer(gRoof, 0xc, seed & 2 ? &F(kShape) : nullptr);
            PutPointer(gRoof, 0x10, &F(kNode));
            ctx.Mark(side ? "ours" : "original");
            if (side) Ours(gRoof)->cBaseSGRoof::ClearParts();
            else original(gRoof);
            Blob b = svcfx::gEv;
            RoofWords(b, gRoof);
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "clear parts", seed)) return;
    }
}

// ---- slots 9 and 10 ----
struct Grid {
    float x, y, z;
};

// The roof object, the heights, the counts and x / y / z for a draw (the blocks are rewritten: both sides start alike).
Grid DrawGrid(std::mt19937 &gen)
{
    std::memset(gRoofObject, 0, sizeof gRoofObject);
    PutPointer(gRoofObject, 0, gRoofObjectVT);
    PutWord(gRoofObject, 4, uint32_t(gen()));
    for (uint32_t off : {0x8u, 0xcu, 0x14u, 0x18u}) PutFloat(gRoofObject, off, gen() % 8 ? Nice(gen, 40.0f) : Wide(gen, 40.0f));
    PutWord(gRoofObject, 0x10, gen() % 2 ? gen() % 6 : uint32_t(gen()));
    static const int32_t kTypes[] = {1, 2, 0x12, 0, 3, -1};
    PutWord(gRoofObject, 0x20, uint32_t(kTypes[gen() % 6]));
    static const uint8_t kBytes[] = {0, 1, 0x80, 0xff};
    for (uint32_t off = 0x24; off < 0x28; ++off) gRoofObject[off] = kBytes[gen() % 4];
    PutFloat(gRoofObject, 0x28, gen() % 6 ? Nice(gen, 2.0f) : Wide(gen, 2.0f));
    PutWord(gRoofObject, 0x2c, uint32_t(gen()));
    PutFloat(gRoofObject, 0x30, Wide(gen, 2.0f));
    PutFloat(gRoofObject, 0x34, Wide(gen, 2.0f));
    for (uint32_t &c : gCounts) c = gen() % 7 == 0 ? 0 : gen() % 4 == 0 ? 1 : 1 + gen() % 16;
    for (auto &array : gHeights)
        for (float &h : array) h = gen() % 10 ? Nice(gen, 4.0f) : Wide(gen, 4.0f);
    gHeightsRecord[0] = gHeights[0];
    return Grid{Wide(gen, 40.0f), Wide(gen, 40.0f), Wide(gen, 8.0f)};
}

void RunGridPositions(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, void *, float, float, float)>(0x3d5440);
    Cells cells;
    SidesAtBothPrecisions(ctx, "grid positions", 3000, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + 0x3d5440u);
        const Grid g = DrawGrid(gen);
        gPerturb = gen() % 2, gPerturbSeed = uint32_t(gen());
        PutPointer(gRoof, 0, gRoofVT);
        PutWord(gRoof, 4, uint32_t(gen()));
        PutPointer(gRoof, 8, &gFaces[0]);
        PutPointer(gRoof, 0xc, &F(kShape));
        PutPointer(gRoof, 0x10, &F(kNode));
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) Ours(gRoof)->cBaseSGRoof::AddGridPositions(reinterpret_cast<Mesh *>(&gFaces[1]), g.x, g.y, g.z);
        else original(gRoof, &gFaces[1], g.x, g.y, g.z);
        heap.Stop();
        gPerturb = false;
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        RoofWords(b, gRoof);
        return b;
    });
}

void RunDiagonalPositions(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, const void *, void *, float, float, float)>(0x3d4f40);
    Cells cells;
    SidesAtBothPrecisions(ctx, "diagonal positions", 3000, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + 0x3d4f40u);
        const Grid g = DrawGrid(gen);
        // The roof type: random words, the roof object's 0x38 bytes at +8, the origin.
        for (uint32_t off = 0; off < sizeof gRoofType; off += 4) PutWord(gRoofType, off, uint32_t(gen()));
        std::memcpy(gRoofType + 8, gRoofObject, sizeof gRoofObject);
        PutFloat(gRoofType, 0x58, gen() % 6 ? Nice(gen, 40.0f) : Wide(gen, 40.0f));
        PutFloat(gRoofType, 0x5c, gen() % 6 ? Nice(gen, 40.0f) : Wide(gen, 40.0f));
        gPerturb = gen() % 2, gPerturbSeed = uint32_t(gen());
        PutPointer(gRoof, 0, gRoofVT);
        PutWord(gRoof, 4, uint32_t(gen()));
        PutPointer(gRoof, 8, &gFaces[0]);
        PutPointer(gRoof, 0xc, nullptr);
        PutPointer(gRoof, 0x10, &F(kNode));
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        const auto *roofType = reinterpret_cast<const nTSWorld::cBaseRoofType *>(gRoofType);
        if (side) Ours(gRoof)->cBaseSGRoof::AddDiagonalGridPositions(roofType, reinterpret_cast<Mesh *>(&gFaces[2]), g.x, g.y, g.z);
        else original(gRoof, gRoofType, &gFaces[2], g.x, g.y, g.z);
        heap.Stop();
        gPerturb = false;
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        RoofWords(b, gRoof);
        return b;
    });
}

// ---- slot 11 ----
void RunTexCoords(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, void *)>(0x3d5ce0);
    Cells cells;
    SidesAtBothPrecisions(ctx, "texture coordinates", 4, true, [&](uint32_t draw, int side) {
        BeginSide();
        PutPointer(gRoof, 0, gRoofVT);
        PutWord(gRoof, 4, draw);
        PutPointer(gRoof, 8, nullptr);
        PutPointer(gRoof, 0xc, nullptr);
        PutPointer(gRoof, 0x10, nullptr);
        Face *face = &gFaces[draw % 4];
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) Ours(gRoof)->cBaseSGRoof::AddGridTexCoords(reinterpret_cast<Mesh *>(face));
        else original(gRoof, face);
        heap.Stop();
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks()));
        return b;
    });
}

// ---- slot 21 ----
void RunAttachShape(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3f12e0);
    Cells cells;
    for (uint32_t seed = 0; seed < 8 * 16; ++seed) {
        const bool cached = seed % 2, level = seed / 2 % 2, shape = seed / 4 % 2;
        std::mt19937 gen(seed * 2654435761u + 0x3f12e0u);
        const uint32_t levelWord = gen() % 2 ? gen() % 6 : uint32_t(gen()), refs = uint32_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            F(kMgr).Set(9, "d", level ? P(&F(kLevel)) : 0u);
            std::memset(gRoofObject, 0, sizeof gRoofObject);
            PutPointer(gRoofObject, 0, gRoofObjectVT);
            PutWord(gRoofObject, 0x10, levelWord);
            PutPointer(gRoof, 0, gRoofVT);
            PutWord(gRoof, 4, refs);
            PutPointer(gRoof, 8, &gFaces[0]);
            PutPointer(gRoof, 0xc, shape ? &F(kShape) : nullptr);
            PutPointer(gRoof, 0x10, &F(kNode));
            *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) Ours(gRoof)->cBaseSGRoof::DetachShape();
            else original(gRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
            RoofWords(b, gRoof);
            svcfx::CaptureFakes(b);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "attach shape", seed)) return;
    }
}

} // namespace sgroof

DIFF_TEST(BaseSGRoof_Destruct, 0x3d4230) { sgroof::RunDestruct(ctx); }
DIFF_TEST(BaseSGRoof_CreateParts, 0x3ec5c0) { sgroof::RunCreateParts(ctx); }
DIFF_TEST(BaseSGRoof_AddBuilders, 0x3f2be0) { sgroof::RunAddBuilders(ctx); }
DIFF_TEST(BaseSGRoof_ClearParts, 0x3d9cd0) { sgroof::RunClearParts(ctx); }
DIFF_TEST(BaseSGRoof_AddGridPositions, 0x3d5440) { sgroof::RunGridPositions(ctx); }
DIFF_TEST(BaseSGRoof_AddDiagonalGridPositions, 0x3d4f40) { sgroof::RunDiagonalPositions(ctx); }
DIFF_TEST(BaseSGRoof_AddGridTexCoords, 0x3d5ce0) { sgroof::RunTexCoords(ctx); }
DIFF_TEST(BaseSGRoof_AttachShape, 0x3f12e0) { sgroof::RunAttachShape(ctx); }
