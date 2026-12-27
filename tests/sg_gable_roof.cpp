// Differential tests for the plain gable scene roofs (lane 261116f, scenegraph row LT3e; src/sg/cGableRoof.cpp): nTSSG::
// cGableRoof, cTallGableRoof and cGlassGableRoof. Hook shape: the original and ours run on the same roof block (gBigRoof
// of tests/sg_base_roof_fixture.h, on a copy of the class's image vtable), over that fixture's fakes.
//
// - AddTopFaces (slot 14, shared_vf_3e0fc0, the gable, tall gable and glass gable's), at both x87 precisions, through each
//   class's vtable (the image's slot 14 is checked to be that body; the original is called through the vtable copy): the
//   roof object's counts 1 to 16 each (0 would loop 2^32 times on both sides), its eaves flag +0x25 (0, 1, junk), the
//   inline roof's corners (a half-unit grid, ulp neighbours, -0, wide values, NaNs, infinities), eaves widths, flags,
//   type, id and level, the heights (two arrays), the position base and normal index (small, wrapping, large), GetRoofs
//   null or a roof manager. 0x3ecf00 (IsRoofEdgeCovered, ours) is stood in on both sides: it logs its words and the
//   point's bits, writes a height, answers covered never, always or drawn (junk in eax's upper bytes). Stood in on both
//   sides (shape::StandIn; ours since lane 261116i): 0x3f0240 (logs the normal's bits, answers a drawn side byte with junk above it), 0x3f14f0
//   (logs id, level, the three points' bits, the records' words as cleared and the side word; fills the records, bit 2
//   drawn, answers open or not with junk), the four triangle constructors (log every argument: the records by their
//   words, the heights record and mesh by tag; put a marker and a builder face, or null, in the triangle) and 0x413510
//   (logs the marker and the face). 0x3ec470 runs as the image's. In half the cases the stand-ins move the heights
//   record's data, the inline roof's corners, eaves flags, id and level and the roof object's +0x25 (all but the last
//   read again where the original does). Outcome: the log, the fakes' counts, the heap blocks, the block's words. Path
//   counters: each triangle of each diagonal built, covered and refused, empty rows and columns, +0x25 both ways, GetRoofs
//   null, each class. One case in eight has the corners, eaves and heights quiet NaNs of drawn payloads and signs.
// - BuildMesh (slot 24, 0x3eb0d0), at both precisions: the base elevation (NaN, infinities, -0, denormals), +0x25 and the
//   counts drawn; the roof's slots 9, 11, 12, 14 and the mesh's 0, 1, 10, 27 log.
// - HeightAt (slot 16, shared_vf_3ec440, all roofs; ours is a member, not hooked), at both precisions: the roof type's
//   InterpolatedHeight runs for real on both sides (the image's, ours), its slot 20 a logging fake.
// - Rebuild (slot 19: gable 0x3ef2e0, tall 0x3efe80): the roof's slots 8, 7, 24 (the tall gable: our BuildMesh and the
//   image's 0x3eb0d0 stood in), the scene graph cell cached or empty, the level word, the shape's state word +0x10 zero or
//   not (in the copy or in a block slot 52 hands back): the log, the cell, the counts. The level's node is never null
//   (the original calls its slot 94 without a test: ORIGINAL-BUG in src).
// - The glass gable's Rebuild (0x3ef450) and AttachShape (0x3f13b0): the node null or set, the old glass object null or
//   set, GetClassObject's result word drawn, 0x3d4890 and 0x20df51 patched over (logging; the latter hands out a service
//   fake whose slot 11 logs).
// - The destructors (0x3d3560, 0x3d3fa0, 0x3d36a0) and deleting destructors (slot 3: 0x3d45e0, 0x3d4850, 0x3d4620) on heap
//   blocks: the shape and mesh builder null or set (the node never: cBaseSGRoof::ClearParts calls it untested), the heights
//   (none, a few, past 0x1000 bytes), the glass parts null or set, the name short or long, flags 0, 1 and junk: the
//   log (the releases in order, with the members set at each), the block's words after, the deletes (which block, size)
//   and the result.
#include "sg_gable_roof_common.h"

#include "sg/cGableRoof.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace sgroof {
namespace {

using nTSSG::cGlassGableRoof;
using nTSSG::cTallGableRoof;

constexpr uint32_t kVTables[3] = {cGableRoof::kVTable, cTallGableRoof::kVTable, cGlassGableRoof::kVTable};
static const char *const kClassNames[3] = {"gable", "tall gable", "glass gable"};

const TopFacesCase kTopFaces = {
    "top faces", 0x3e0fc0, 3, {kVTables[0], kVTables[1], kVTables[2]}, {kClassNames[0], kClassNames[1], kClassNames[2]},
    true, false, {0x412a20, 0x412c30, 0x412e40, 0x413050}, &OurTopFaces<cGableRoof>,
};

// ======== slot 24: BuildMesh (0x3eb0d0) ========

void RunBuildMesh(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, Mesh *)>(0x3eb0d0);
    Cells cells;
    uint32_t along[2] = {}, nanCases = 0;
    SidesAtBothPrecisions(ctx, "mesh", 600, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + 0x3eb0d0u);
        BeginBigRoof(kVTables[draw % 3]);
        gBigRoofVT[9] = reinterpret_cast<void *>(&RoofSlot9);
        gBigRoofVT[11] = reinterpret_cast<void *>(&RoofSlotMesh<11>);
        gBigRoofVT[12] = reinterpret_cast<void *>(&RoofSlot12);
        gBigRoofVT[14] = reinterpret_cast<void *>(&RoofSlot14);
        for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(gen()));
        PutBlockPointer(gBigRoof, 0, gBigRoofVT);
        PutBlockPointer(gBigRoof, 8, &gFaces[0]);
        PutBlockPointer(gBigRoof, 0xc, &F(kShape));
        PutBlockPointer(gBigRoof, 0x10, &F(kNode));
        DrawRoofObject(gen);
        gCounts[0] = gen() % 8 ? DrawVertexCount(gen) : uint32_t(gen()), gCounts[1] = gen() % 8 ? DrawVertexCount(gen) : uint32_t(gen());
        const bool nan = gen() % 8 == 0;
        PutFloat(gBigRoof, 0x60, nan ? QuietNaN(gen) : gen() % 3 ? Nice(gen, 2.0f) : Wide(gen, 2.0f));
        if (side == 0 && draw < 0x100000) ++along[gRoofObject[0x25] != 0], nanCases += nan;
        Face *mesh = &gFaces[1 + gen() % 3];
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) reinterpret_cast<cGableRoof *>(gBigRoof)->cGableRoof::BuildMesh(reinterpret_cast<Mesh *>(mesh));
        else original(gBigRoof, reinterpret_cast<Mesh *>(mesh));
        heap.Stop();
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        BlockWords(b, gBigRoof, cGableRoof::kSize);
        svcfx::CaptureFakes(b);
        return b;
    });
    if (along[0] < 40) ctx.Fail("path: halves along x hit %u times (under 40)", along[0]);
    if (along[1] < 40) ctx.Fail("path: halves along y hit %u times (under 40)", along[1]);
    if (nanCases < 40) ctx.Fail("path: NaN base elevation hit %u times (under 40)", nanCases);
}

// ======== slot 16: HeightAt (shared_vf_3ec440) ========

constexpr uint32_t kGableTypeVTable = 0xe03d68; // nTSWorld::cGableRoofType
void *gTypeVT[24];
uint32_t gVertexCalls = 0;

float __fastcall TypeVertexHeight(void *self, void *, uint32_t ix, uint32_t iy)
{
    Ev(evVertexHeight), Ev(Norm(P(self))), Ev(ix), Ev(iy);
    const uint32_t h = Mix(gSeed ^ ix * 31u, iy + gVertexCalls++ * 977u);
    if (h % 16 == 0) return Fl(0x7fc00000u | (h & 0x803fff00u));
    return float(int32_t(h >> 8 & 0xffff) - 0x8000) * 0.0078125f;
}

void RunHeightAt(difftest::Context &ctx)
{
    auto original = ctx.Original<float(__thiscall *)(void *, float, float)>(0x3ec440);
    Cells cells;
    uint32_t inside = 0, outside = 0, nanCases = 0;
    SidesAtBothPrecisions(ctx, "height", 4000, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + 0x3ec440u);
        BeginBigRoof(kVTables[draw % 3]);
        for (unsigned i = 0; i < 24; ++i) gTypeVT[i] = GameAddress<void *>(kGableTypeVTable)[i];
        gTypeVT[20] = reinterpret_cast<void *>(&TypeVertexHeight);
        svcfx::AddRange(gTypeVT, sizeof gTypeVT, 0x780000);
        for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(gen()));
        PutBlockPointer(gBigRoof, 0, gBigRoofVT);
        PutBlockPointer(gBigRoof, 8, &gFaces[0]);
        PutBlockPointer(gBigRoof, 0xc, &F(kShape));
        PutBlockPointer(gBigRoof, 0x10, &F(kNode));
        PutBlockPointer(gBigRoof, 0x14, gTypeVT);
        DrawInlineRoof(gen, gBigRoof);
        uint8_t *roof = gBigRoof + kRoof;
        // The point: near a corner (ulps or half steps off it), inside the box, or drawn.
        float point[2];
        for (int i = 0; i < 2; ++i) {
            float corner;
            std::memcpy(&corner, roof + (gen() % 2 ? 8 + 4 * i : 0x14 + 4 * i), 4);
            switch (gen() % 4) {
            case 0: point[i] = sgcover::Ulps(corner, int32_t(gen() % 9) - 4); break;
            case 1: point[i] = corner + float(int32_t(gen() % 9) - 4) * 0.25f; break;
            case 2: point[i] = sgcover::DrawCoord(gen); break;
            default: point[i] = corner + Nice(gen, 2.0f); break;
            }
        }
        const bool nan = gen() % 8 == 0;
        if (nan) {
            for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u, 0x30u, 0x34u})
                if (gen() % 2) PutFloat(roof, off, QuietNaN(gen));
            point[gen() % 2] = QuietNaN(gen);
        }
        gSeed = uint32_t(gen()), gVertexCalls = 0;
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        const float r = side ? reinterpret_cast<cGableRoof *>(gBigRoof)->cGableRoof::HeightAt(point[0], point[1])
                             : original(gBigRoof, point[0], point[1]);
        heap.Stop();
        if (side == 0 && draw < 0x100000) (gVertexCalls ? inside : outside) += 1, nanCases += nan;
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(Bits(r));
        b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        BlockWords(b, gBigRoof, cGableRoof::kSize);
        return b;
    });
    if (inside < 40) ctx.Fail("path: inside the roof hit %u times (under 40)", inside);
    if (outside < 40) ctx.Fail("path: outside the roof hit %u times (under 40)", outside);
    if (nanCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", nanCases);
}

// ======== slot 19: Rebuild (gable 0x3ef2e0, tall gable 0x3efe80; the runner in tests/sg_gable_roof_common.h) ========

void RunRebuild(difftest::Context &ctx, unsigned cls, uint32_t rva)
{
    RunRebuildOf(ctx, kClassNames[cls], kVTables[cls], rva, 0x3eb0d0,
                 cls == 1 ? shape::MemberCode(&cTallGableRoof::BuildMesh) : shape::CodeOf(sgcode_cGableRoofBuildMesh),
                 cls == 1 ? &OurRebuild<cTallGableRoof> : &OurRebuild<cGableRoof>);
}

// ======== the glass gable: Rebuild (0x3ef450) and AttachShape (0x3f13b0) ========

void __fastcall StandGlassGeometry(uint8_t *self, void *)
{
    Ev(evGlassGeometry), Ev(Norm(P(self))), Ev(Norm(BlockWord(self, 0x64))), Ev(BlockWord(self, 0x70));
}

void *__cdecl StandLevelService()
{
    Ev(evLevelService);
    return &F(kLevelService);
}

// The old glass object's Release logs what the roof's +0x64 holds at that moment (slot 19 clears it first).
constexpr uint32_t evOldGlassReleased = 0x1932;
uint32_t ReleaseSeeingGlassMember(svcfx::Obj *self, uint32_t *)
{
    Ev(evOldGlassReleased), Ev(Norm(BlockWord(gBigRoof, 0x64)));
    return uint32_t(--self->refs);
}

void PrepareGlassBlock(std::mt19937 &g)
{
    F(kOldGlass).Set(2, "", 0u, &ReleaseSeeingGlassMember);
    for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(g()));
    PutBlockPointer(gBigRoof, 0, gBigRoofVT);
    PutBlockPointer(gBigRoof, 8, &gFaces[0]);
    PutBlockPointer(gBigRoof, 0xc, &F(kShape));
    PutBlockPointer(gBigRoof, 0x10, &F(kNode));
    PutBlockPointer(gBigRoof, 0x64, g() % 2 ? &F(kOldGlass) : nullptr);
    PutBlockPointer(gBigRoof, 0x68, &F(kPart68));
    PutBlockPointer(gBigRoof, 0x6c, &F(kPart6c));
    DrawRoofObject(g);
}

void RunGlassRebuild(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3ef450);
    Cells cells;
    shape::StandIn geometry(0x3d4890u, shape::MemberCode(&cGlassGableRoof::BuildGlassMesh),
                            reinterpret_cast<const void *>(&StandGlassGeometry));
    shape::StandIn service(0x20df51, &nTSSG::GetCachedLevelService, reinterpret_cast<const void *>(&StandLevelService));
    for (uint32_t seed = 0; seed < 8 * 48; ++seed) {
        const bool cached = seed % 2, level = seed / 2 % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(cGlassGableRoof::kVTable);
            gBigRoofVT[8] = reinterpret_cast<void *>(&RoofSlotPlain<8>);
            std::mt19937 g(seed * 2654435761u + 0x3ef450u);
            PrepareGlassBlock(g);
            F(kMgr).Set(9, "d", level ? P(&F(kLevel)) : 0u);
            F(kLevelService).Set(11, "pp");
            F(kGlass).Set(29, "dd");
            const uint32_t results[4] = {0, 1, 0x80000000u, uint32_t(g())};
            gAnswers[0] = Answer{0, results[g() % 4], &F(kGlass), kGlass};
            gAnswerCount = 1;
            *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) reinterpret_cast<cGlassGableRoof *>(gBigRoof)->cGlassGableRoof::Rebuild();
            else original(gBigRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell))), b.push_back(gAnswered);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            RoofWords(b, gBigRoof);
            for (uint32_t off = 0x14; off < sizeof gBigRoof; off += 4)
                b.push_back(off == 0x64 || off == 0x68 || off == 0x6c ? Norm(BlockWord(gBigRoof, off)) : BlockWord(gBigRoof, off));
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "glass rebuild", seed)) return;
    }
}

void RunGlassAttachShape(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3f13b0);
    Cells cells;
    for (uint32_t seed = 0; seed < 8 * 48; ++seed) {
        const bool cached = seed % 2, level = seed / 2 % 2, glass = seed / 4 % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(cGlassGableRoof::kVTable);
            std::mt19937 g(seed * 2654435761u + 0x3f13b0u);
            PrepareGlassBlock(g);
            PutBlockPointer(gBigRoof, 0x64, glass ? &F(kGlass) : nullptr);
            F(kMgr).Set(9, "d", level ? P(&F(kLevel)) : 0u);
            F(kLevel).Set(46, "p");
            *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) reinterpret_cast<cGlassGableRoof *>(gBigRoof)->cGlassGableRoof::DetachShape();
            else original(gBigRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            RoofWords(b, gBigRoof);
            for (uint32_t off = 0x14; off < sizeof gBigRoof; off += 4)
                b.push_back(off == 0x64 || off == 0x68 || off == 0x6c ? Norm(BlockWord(gBigRoof, off)) : BlockWord(gBigRoof, off));
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "glass attach shape", seed)) return;
    }
}
// ======== the destructors ========

const DestructorCase kDestructors[3] = {
    {"gable", cGableRoof::kVTable, 0x3d3560, 0x3d45e0, cGableRoof::kSize, false, &OurDestruct<cGableRoof>,
     &OurDeleting<sgcode_cGableRoofDelete>},
    {"tall gable", cTallGableRoof::kVTable, 0x3d3fa0, 0x3d4850, cTallGableRoof::kSize, false, &OurDestruct<cTallGableRoof>,
     &OurDeleting<sgcode_cTallGableRoofDelete>},
    {"glass gable", cGlassGableRoof::kVTable, 0x3d36a0, 0x3d4620, cGlassGableRoof::kSize, true,
     &OurDestruct<cGlassGableRoof>, &OurDeleting<sgcode_cGlassGableRoofDelete>},
};

} // namespace
} // namespace sgroof

DIFF_TEST(GableRoof_AddTopFaces, 0x3e0fc0)
{
    sgroof::RunAddTopFaces<nTSSG::cEvenTriangleFirstGable, nTSSG::cEvenTriangleSecondGable, nTSSG::cOddTriangleFirstGable,
                           nTSSG::cOddTriangleSecondGable>(ctx, sgroof::kTopFaces);
}
DIFF_TEST(GableRoof_BuildMesh, 0x3eb0d0) { sgroof::RunBuildMesh(ctx); }
DIFF_TEST(GableRoof_HeightAt, 0x3ec440) { sgroof::RunHeightAt(ctx); }
DIFF_TEST(GableRoof_Rebuild, 0x3ef2e0) { sgroof::RunRebuild(ctx, 0, 0x3ef2e0); }
DIFF_TEST(GableRoof_TallRebuild, 0x3efe80) { sgroof::RunRebuild(ctx, 1, 0x3efe80); }
DIFF_TEST(GableRoof_GlassRebuild, 0x3ef450) { sgroof::RunGlassRebuild(ctx); }
DIFF_TEST(GableRoof_GlassAttachShape, 0x3f13b0) { sgroof::RunGlassAttachShape(ctx); }
DIFF_TEST(GableRoof_Destruct, 0x3d3560) { sgroof::RunDestructors(ctx, sgroof::kDestructors[0], false); }
DIFF_TEST(GableRoof_DeletingDestructor, 0x3d45e0) { sgroof::RunDestructors(ctx, sgroof::kDestructors[0], true); }
DIFF_TEST(GableRoof_TallDestruct, 0x3d3fa0) { sgroof::RunDestructors(ctx, sgroof::kDestructors[1], false); }
DIFF_TEST(GableRoof_TallDeletingDestructor, 0x3d4850) { sgroof::RunDestructors(ctx, sgroof::kDestructors[1], true); }
DIFF_TEST(GableRoof_GlassDestruct, 0x3d36a0) { sgroof::RunDestructors(ctx, sgroof::kDestructors[2], false); }
DIFF_TEST(GableRoof_GlassDeletingDestructor, 0x3d4620) { sgroof::RunDestructors(ctx, sgroof::kDestructors[2], true); }
