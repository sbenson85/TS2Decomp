// Differential tests for nTSSG::cGlassGableRoof (lane 261212w, WL-RF2c; src/sg/cGableRoof.cpp):
// - cGlassGableRoof::cGlassGableRoof (0x3d1cb0): base cGableRoof ctor (0x3d1ad0 stood in), 3 vtable pairs
//   (sgroof::CheckTables), zeroed glass members, world DB cache (0x10cc45c), GetRoofs -> GetRoof(id) -> +0x2c
//   ("Green", "Metal", "White").
// - BeginGlassBatch (0x3f0290): COM shape + merged geometry node creation, AddShape, QueryInterface(cIGeometryNode),
//   AddPart, mMergeBatchCount++, mMergedPieceCount = 0.
// - AddGlassPiece (0x3d59d0): pieceIndex 0..8 and >=9, model name prefix + mName (SSO and heap), sgSystem cache
//   (0x10cc458) FindModel, FirstShapeOfSubtree (0x3bc4d0 stood in), pieceNode creation, Z-axis quaternion math
//   (including -0 and NaN angles), SetTranslation, SetRotation, AddShape, AddSource, mMergedPieceCount++, release order.
// - BuildCollisionMesh (0x3ebfb0): ridgeAlongX 0/1, GroundHeightAt (0x7e4680 stood in), TriangleSet Resize/SetVertex/
//   SetTriangle/Build (0x195af0/0x196d00/0x196cc0/0x196300 stood in), SetBounds refcount handling.
// - FinishGlassBatch (0x3d9ce0): QueryInterface(cIGeometryNode), Rebuild, mMergeBatchCount == 1 (BuildCollisionMesh
//   0x3ebfb0 stood in + mGeometryNode ref-counted swap), ListSubsetNames (0/1/2+ short and long strings), BindMaterial +
//   AddRenderGroup("Props"/"Shade"), Slot4, member clear-before-release, GZServiceAllocator cleanup.
// - BuildGlassMesh (0x3d4890): both x87 precisions, ridgeAlongX 0/1, odd/even/zero/large spans, floor of GetMax-GetMin,
//   eaves, batch flush when mMergedPieceCount > 64, all 9 piece indices 0..8 (BeginGlassBatch/AddGlassPiece/FinishGlassBatch
//   stood in).
#include "sg_gable_roof_common.h"
#include "sg_roof_layout.h"

#include "compgeom/TriangleSet.h"
#include "sg/cGableRoof.h"
#include "sg/cLotImposterDisplay.h"
#include "sg/cMergedGeometryNode.h"
#include "world/WorldHeights.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace sgroof {
namespace {

using nTSSG::cGableRoof;
using nTSSG::cGlassGableRoof;
using nTSWorld::tRoofCorner;

constexpr uint32_t kWorldCell = 0x10cc45cu;

void PrepareGlassBlock(std::mt19937 &g)
{
    for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(g()));
    PutBlockPointer(gBigRoof, 0, gBigRoofVT);
    PutBlockPointer(gBigRoof, 8, &gFaces[0]);
    PutBlockPointer(gBigRoof, 0xc, &F(kShape));
    PutBlockPointer(gBigRoof, 0x10, &F(kNode));
    PutBlockPointer(gBigRoof, 0x64, &F(kGlass));
    PutBlockPointer(gBigRoof, 0x68, &F(kPart68));
    PutBlockPointer(gBigRoof, 0x6c, &F(kPart6c));
    DrawRoofObject(g);
}

// Reuse unused fake slots from sg_base_roof_fixture.h (all < svcfx::kMax = 24, defined in tests/lotfx_node.h:115).
// Safe because BeginSide() resets all fake slots before each test side, and each DIFF_TEST below uses only a disjoint
// subset (e.g. kGlassShapeNew and kBound share kNewShape but belong to BeginGlassBatch and BuildCollisionMesh only).
enum : unsigned {
    kGlassShapeNew = kNewShape,
    kGlassMergerNew = kNewNode,
    kGeomNode = kNewMesh,
    kOldGeomNode = kCompactor,
    kModel = kBounds,
    kFoundShape = kMgr,
    kPieceNode = kLevel,
    kBound = kNewShape,
};

constexpr uint32_t evGableCtor = 0x1a00, evFirstShape = 0x1a01, evGroundHeight = 0x1a02, evTriResize = 0x1a03,
                   evTriVertex = 0x1a04, evTriSet = 0x1a05, evTriBuild = 0x1a06, evBuildColl = 0x1a07,
                   evBeginBatch = 0x1a08, evAddPiece = 0x1a09, evFinishBatch = 0x1a0a, evFindModel = 0x1a0b,
                   evBindMat = 0x1a0c, evAddGroup = 0x1a0d, evSetTrans = 0x1a0e, evSetRot = 0x1a0f,
                   evSetBounds = 0x1a10, evRelShape = 0x1a11, evRelMerger = 0x1a12;

void LogStr(const char *s)
{
    if (!s) {
        Ev(0xffffffffu);
        return;
    }
    const size_t len = std::strlen(s);
    Ev(uint32_t(len));
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) h = (h ^ uint8_t(s[i])) * 16777619u;
    Ev(h);
}

// ======== 1. cGlassGableRoof::cGlassGableRoof (0x3d1cb0) ========

void *__fastcall StandGableCtor(void *self, void *, uint32_t id, const tRoofCorner *a, const tRoofCorner *b,
                                uint32_t hasEaves, int32_t type)
{
    Ev(evGableCtor), Ev(Norm(P(self))), Ev(id);
    Ev(Bits(a->x)), Ev(Bits(a->y)), Ev(a->level);
    Ev(Bits(b->x)), Ev(Bits(b->y)), Ev(b->level);
    Ev(hasEaves & 0xffu), Ev(uint32_t(type));
    // Zero the base region so both sides start with deterministic base bytes.
    std::memset(self, 0, cGableRoof::kSize);
    return self;
}

alignas(8) uint8_t gWorldRoofObj[0x38];
uint32_t GetRoofFake(svcfx::Obj *, uint32_t *args)
{
    Ev(0x1a20), Ev(args[0]);
    return P(gWorldRoofObj);
}

void RunGlassConstruct(difftest::Context &ctx)
{
    using CtorFn = void *(__thiscall *)(void *, uint32_t, const tRoofCorner *, const tRoofCorner *, uint32_t);
    auto original = ctx.Original<CtorFn>(0x3d1cb0);
    Cells cells;
    shape::StandIn baseCtor(0x3d1ad0u, shape::CodeOf(sgcode_cGableRoofCtor), &StandGableCtor);
    uint32_t styleHits[4] = {}; // 0: 0x17, 1: 0x18, 2: 0x19, 3: other
    uint32_t cachedHits[2] = {};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3d1cb0u);
        const bool cached = seed % 2;
        const uint32_t styleKind = (seed / 2) % 4;
        const uint32_t styleVal = styleKind == 0 ? 0x17u
                                : styleKind == 1 ? 0x18u
                                : styleKind == 2 ? 0x19u
                                                 : (gen() % 2 ? 0u : (0x1au + gen() % 100u));
        const uint32_t id = uint32_t(gen());
        const tRoofCorner c0{Nice(gen, 4.0f), Nice(gen, 4.0f), gen() % 5};
        const tRoofCorner c1{Nice(gen, 4.0f), Nice(gen, 4.0f), gen() % 5};
        const uint32_t hasEaves = (gen() & 0xffffff00u) | (gen() % 2);
        std::vector<uint32_t> initWords(cGlassGableRoof::kSize / 4);
        for (uint32_t &w : initWords) w = uint32_t(gen());

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            svcfx::AddRange(gWorldRoofObj, sizeof gWorldRoofObj, 0x770000);
            std::memset(gWorldRoofObj, 0, sizeof gWorldRoofObj);
            PutBlockWord(gWorldRoofObj, 0x2c, styleVal);
            F(kWorld).Set(36, "", &F(kRoofs));
            F(kRoofs).Set(25, "d", 0u, &GetRoofFake);
            *GameAddress<void *>(kWorldCell) = cached ? &F(kWorld) : nullptr;

            auto *block = static_cast<uint8_t *>(::operator new(cGlassGableRoof::kSize));
            svcfx::AddRange(block, cGlassGableRoof::kSize, 0x790000);
            std::memcpy(block, initWords.data(), cGlassGableRoof::kSize);

            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            void *res = nullptr;
            if (side) res = ::new (block) cGlassGableRoof(id, c0, c1, uint8_t(hasEaves));
            else res = original(block, id, &c0, &c1, hasEaves);
            heap.Stop();

            CheckTables<cGlassGableRoof>(ctx, block, side);
            const auto *name = reinterpret_cast<const cRZString *>(block + 0x78);
            const uint32_t nameVt = BlockWord(block, 0x78);
            if (!vtpair::IsTableOf(nameVt, side ? vtpair::Side::Ours : vtpair::Side::Original, cRZString::kVTable))
                ctx.Fail("cRZString vtable mismatch side %d: %x", side, nameVt);

            Blob b = svcfx::gEv;
            b.push_back(0xeeee);
            b.push_back(res == block);
            b.push_back(Norm(*GameAddress<uint32_t>(kWorldCell)));
            b.push_back(uint32_t(heap.Blocks()));
            b.push_back(uint32_t(heap.Allocations()));
            for (uint32_t off = 0x64; off < 0x78; off += 4) b.push_back(BlockWord(block, off));
            b.push_back(name->mRefCount);
            b.push_back(uint32_t(name->mString.size()));
            for (char ch : name->mString) b.push_back(uint8_t(ch));
            svcfx::CaptureFakes(b);

            reinterpret_cast<cRZString *>(block + 0x78)->Destruct();
            ::operator delete(block);
            outcome[side] = b;
        }
        ++styleHits[styleKind];
        ++cachedHits[cached];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "glass construct", seed)) return;
    }
    for (int k = 0; k < 4; ++k)
        if (styleHits[k] < 40) ctx.Fail("path: style %d hit %u times", k, styleHits[k]);
    for (int k = 0; k < 2; ++k)
        if (cachedHits[k] < 40) ctx.Fail("path: world cached %d hit %u times", k, cachedHits[k]);
}

// ======== 2. cGlassGableRoof::BeginGlassBatch (0x3f0290) ========

uint32_t ReleaseSeeingShape(svcfx::Obj *self, uint32_t *)
{
    Ev(evRelShape), Ev(Norm(BlockWord(gBigRoof, 0x68)));
    return uint32_t(--self->refs);
}
uint32_t ReleaseSeeingMerger(svcfx::Obj *self, uint32_t *)
{
    Ev(evRelMerger), Ev(Norm(BlockWord(gBigRoof, 0x6c)));
    return uint32_t(--self->refs);
}

bool gHasGeomAnswer = false;
uint32_t QueryGeomNodeFake(svcfx::Obj *, uint32_t *args)
{
    void *const dst = reinterpret_cast<void *>(uintptr_t(args[1]));
    if (gHasGeomAnswer) {
        void *const obj = &F(kGeomNode);
        std::memcpy(dst, &obj, sizeof obj);
        ++F(kGeomNode).refs;
        return 1u;
    }
    void *const nil = nullptr;
    std::memcpy(dst, &nil, sizeof nil);
    return 0u;
}

void RunBeginGlassBatch(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3f0290);
    Cells cells;
    uint32_t oldShapeHits[2] = {}, oldMergerHits[2] = {}, geomHits[2] = {};
    for (uint32_t seed = 0; seed < 320; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3f0290u);
        const bool hadShape = seed % 2;
        const bool hadMerger = (seed / 2) % 2;
        const bool hasGeom = (seed / 4) % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(cGlassGableRoof::kVTable);
            std::mt19937 g(seed * 2654435761u + 0x3f0290u);
            PrepareGlassBlock(g);
            PutBlockPointer(gBigRoof, 0x64, &F(kGlass));
            PutBlockPointer(gBigRoof, 0x68, hadShape ? &F(kPart68) : nullptr);
            PutBlockPointer(gBigRoof, 0x6c, hadMerger ? &F(kPart6c) : nullptr);
            PutBlockWord(gBigRoof, 0x70, g() % 4);
            PutBlockWord(gBigRoof, 0x74, 1 + g() % 100);
            F(kPart68).Set(2, "", 0u, &ReleaseSeeingShape);
            F(kPart6c).Set(2, "", 0u, &ReleaseSeeingMerger);
            F(kGlass).Set(94, "p");
            F(kGlassShapeNew).Set(41, "pd");
            gHasGeomAnswer = hasGeom;
            F(kGlassMergerNew).Set(0, "dp", 0u, &QueryGeomNodeFake);
            gAnswers[0] = Answer{0, 1, &F(kGlassShapeNew), kGlassShapeNew};
            gAnswers[1] = Answer{0, 1, &F(kGlassMergerNew), kGlassMergerNew};
            gAnswerCount = 2;

            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) reinterpret_cast<cGlassGableRoof *>(gBigRoof)->BeginGlassBatch();
            else original(gBigRoof);
            heap.Stop();

            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(gAnswered);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            for (uint32_t off = 0x64; off < 0x78; off += 4)
                b.push_back(off < 0x70 ? Norm(BlockWord(gBigRoof, off)) : BlockWord(gBigRoof, off));
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++oldShapeHits[hadShape];
        ++oldMergerHits[hadMerger];
        ++geomHits[hasGeom];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "begin glass batch", seed)) return;
    }
    for (int k = 0; k < 2; ++k) {
        if (oldShapeHits[k] < 40) ctx.Fail("path: hadShape %d hit %u", k, oldShapeHits[k]);
        if (oldMergerHits[k] < 40) ctx.Fail("path: hadMerger %d hit %u", k, oldMergerHits[k]);
        if (geomHits[k] < 40) ctx.Fail("path: hasGeom %d hit %u", k, geomHits[k]);
    }
}

// ======== 3. cGlassGableRoof::AddGlassPiece (0x3d59d0) ========

bool gFirstShapeAnswer = false;
bool __cdecl StandFirstShape(cIGZUnknown *node, cIGZUnknown **out)
{
    Ev(evFirstShape), Ev(Norm(P(node)));
    if (gFirstShapeAnswer) {
        *out = reinterpret_cast<cIGZUnknown *>(&F(kFoundShape));
        ++F(kFoundShape).refs;
        return true;
    }
    *out = nullptr;
    return false;
}

bool gFindModelAnswer = false;
uint32_t FindModelFake(svcfx::Obj *, uint32_t *args)
{
    Ev(evFindModel);
    LogStr(reinterpret_cast<const char *>(uintptr_t(args[0])));
    Ev(args[1]), Ev(args[2]), Ev(args[3]), Ev(args[5]);
    void *const dst = reinterpret_cast<void *>(uintptr_t(args[4]));
    if (gFindModelAnswer) {
        void *const obj = &F(kModel);
        std::memcpy(dst, &obj, sizeof obj);
        ++F(kModel).refs;
    } else {
        void *const nil = nullptr;
        std::memcpy(dst, &nil, sizeof nil);
    }
    return 0;
}

uint32_t SetTranslationFake(svcfx::Obj *, uint32_t *args)
{
    const auto *p = reinterpret_cast<const float *>(uintptr_t(args[0]));
    Ev(evSetTrans), Ev(Bits(p[0])), Ev(Bits(p[1])), Ev(Bits(p[2]));
    return 0;
}

uint32_t SetRotationFake(svcfx::Obj *, uint32_t *args)
{
    const auto *q = reinterpret_cast<const float *>(uintptr_t(args[0]));
    Ev(evSetRot), Ev(Bits(q[0])), Ev(Bits(q[1])), Ev(Bits(q[2])), Ev(Bits(q[3]));
    return 0;
}

void RunAddGlassPiece(difftest::Context &ctx)
{
    using AddFn = bool(__thiscall *)(void *, uint32_t, nGZCompGeom::Vec3, float);
    auto original = ctx.Original<AddFn>(0x3d59d0);
    Cells cells;
    shape::StandIn firstShape(0x3bc4d0u, &nTSSG::FirstShapeOfSubtree, &StandFirstShape);
    uint32_t idxHits[10] = {}, modelHits[2] = {}, shapeHits[2] = {}, cachedHits[2] = {}, longNameHits = 0;
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3d59d0u);
        const uint32_t idx = seed % 10 < 9 ? (seed % 10) : (gen() % 2 ? 9u : 10u + gen() % 100u);
        const bool cached = (seed / 10) % 2;
        const bool foundModel = (seed / 20) % 3 != 0;
        const bool foundShape = (seed / 60) % 2;
        static const char *const kNames[5] = {"Green", "Metal", "White", "", "LongGreenhouseTextureSuffix20"};
        const char *const suffix = kNames[gen() % 5];
        const bool isLong = std::strlen(suffix) > 15;
        nGZCompGeom::Vec3 pos{Nice(gen, 8.0f), Nice(gen, 8.0f), Nice(gen, 8.0f)};
        if (gen() % 12 == 0) pos.x = QuietNaN(gen);
        float angle = 0.0f;
        switch (gen() % 7) {
        case 0: angle = 0.0f; break;
        case 1: angle = -0.0f; break;
        case 2: angle = 1.5707964f; break;
        case 3: angle = -1.5707964f; break;
        case 4: angle = 3.1415927f; break;
        case 5: angle = Nice(gen, 4.0f); break;
        default: angle = QuietNaN(gen); break;
        }

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(cGlassGableRoof::kVTable);
            std::mt19937 g(seed * 2654435761u + 0x3d59d0u);
            PrepareGlassBlock(g);
            PutBlockPointer(gBigRoof, 0x6c, &F(kPart6c));
            PutBlockWord(gBigRoof, 0x74, g() % 80);
            auto *name = reinterpret_cast<cRZString *>(gBigRoof + 0x78);
            name->Construct(suffix);

            gFindModelAnswer = foundModel;
            gFirstShapeAnswer = foundShape;
            F(kSys).Set(23, "pddddp", 0u, &FindModelFake);
            F(kPieceNode).Set(64, "p", 0u, &SetTranslationFake);
            F(kPieceNode).Set(65, "p", 0u, &SetRotationFake);
            F(kPieceNode).Set(94, "p");
            F(kPart6c).Set(3, "p", 1u);
            gAnswers[0] = Answer{0, 1, &F(kPieceNode), kPieceNode};
            gAnswerCount = 1;
            *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;

            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            const bool r = side ? reinterpret_cast<cGlassGableRoof *>(gBigRoof)->AddGlassPiece(idx, pos, angle)
                                : original(gBigRoof, idx, pos, angle);
            heap.Stop();

            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(uint32_t(r));
            b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            b.push_back(BlockWord(gBigRoof, 0x74));
            svcfx::CaptureFakes(b);

            name->Destruct();
            outcome[side] = b;
        }
        ++idxHits[idx < 9 ? idx : 9];
        if (idx < 9) {
            ++cachedHits[cached];
            ++modelHits[foundModel];
            if (foundModel) ++shapeHits[foundShape];
            if (isLong) ++longNameHits;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "add glass piece", seed)) return;
    }
    for (int k = 0; k < 10; ++k)
        if (idxHits[k] < 40) ctx.Fail("path: piece index %d hit %u", k, idxHits[k]);
    for (int k = 0; k < 2; ++k) {
        if (modelHits[k] < 40) ctx.Fail("path: foundModel %d hit %u", k, modelHits[k]);
        if (shapeHits[k] < 40) ctx.Fail("path: foundShape %d hit %u", k, shapeHits[k]);
        if (cachedHits[k] < 40) ctx.Fail("path: sgSystem cached %d hit %u", k, cachedHits[k]);
    }
    if (longNameHits < 40) ctx.Fail("path: long mName hit %u", longNameHits);
}

// ======== 4. cGlassGableRoof::BuildCollisionMesh (0x3ebfb0) ========

double gGroundAnswer = 0.0;
double __cdecl StandGroundHeight(const nTSWorld::WorldPoint *pt)
{
    Ev(evGroundHeight), Ev(Bits(pt->x)), Ev(Bits(pt->y)), Ev(uint32_t(pt->level));
    return gGroundAnswer;
}

uint32_t gDummyTriSet[4];
void __fastcall StandTriResize(void *self, void *, uint32_t verts, uint32_t tris)
{
    Ev(evTriResize), Ev(Norm(P(self))), Ev(verts), Ev(tris);
}
void __fastcall StandTriSetVertex(void *self, void *, uint32_t idx, const nGZCompGeom::Vec3 *v)
{
    Ev(evTriVertex), Ev(Norm(P(self))), Ev(idx & 0xffffu), Ev(Bits(v->x)), Ev(Bits(v->y)), Ev(Bits(v->z));
}
void __fastcall StandTriSetTriangle(void *self, void *, int32_t idx, uint32_t a, uint32_t b, uint32_t c)
{
    Ev(evTriSet), Ev(Norm(P(self))), Ev(uint32_t(idx)), Ev(a & 0xffffu), Ev(b & 0xffffu), Ev(c & 0xffffu);
}
void __fastcall StandTriBuild(void *self, void *) { Ev(evTriBuild), Ev(Norm(P(self))); }

uint32_t SetBoundsFake(svcfx::Obj *, uint32_t *args)
{
    Ev(evSetBounds), Ev(args[0]);
    uint32_t firstObj = 0;
    std::memcpy(&firstObj, reinterpret_cast<const void *>(uintptr_t(args[1])), sizeof firstObj);
    Ev(Norm(firstObj)), Ev(uint32_t(F(kBound).refs));
    return 0;
}

void RunBuildCollisionMesh(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, void *)>(0x3ebfb0);
    Cells cells;
    shape::StandIn ground(0x7e4680u, &worldheights::GroundHeightAt, &StandGroundHeight);
    shape::StandIn triResize(0x195af0u, shape::MemberCode(&nGZCompGeom::TriangleSet::Resize), &StandTriResize);
    shape::StandIn triVert(0x196d00u, shape::MemberCode(&nGZCompGeom::TriangleSet::SetVertex), &StandTriSetVertex);
    shape::StandIn triSet(0x196cc0u, shape::MemberCode(&nGZCompGeom::TriangleSet::SetTriangle), &StandTriSetTriangle);
    shape::StandIn triBuild(0x196300u, shape::MemberCode(&nGZCompGeom::TriangleSet::Build), &StandTriBuild);

    uint32_t alongHits[2] = {}, nanHits = 0;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3ebfb0u);
        const bool alongX = seed % 2;
        const bool nan = seed % 10 == 0;
        const float x0 = nan ? QuietNaN(gen) : Nice(gen, 8.0f);
        const float y0 = Nice(gen, 8.0f);
        const float x1 = Nice(gen, 8.0f);
        const float y1 = nan ? QuietNaN(gen) : Nice(gen, 8.0f);
        const uint32_t level = gen() % 6;
        const double groundZ = double(Nice(gen, 4.0f));

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(cGlassGableRoof::kVTable);
            svcfx::AddRange(gDummyTriSet, sizeof gDummyTriSet, 0x760000);
            std::mt19937 g(seed * 2654435761u + 0x3ebfb0u);
            PrepareGlassBlock(g);
            gRoofObject[0x25] = alongX ? uint8_t(1u | (g() & 0xfe)) : 0u;
            PutFloat(gBigRoof, 0x24, x0);
            PutFloat(gBigRoof, 0x28, y0);
            PutBlockWord(gBigRoof, 0x2c, level);
            PutFloat(gBigRoof, 0x30, x1);
            PutFloat(gBigRoof, 0x34, y1);
            gGroundAnswer = groundZ;
            F(kBound).Set(41, "", gDummyTriSet);
            F(kGeomNode).Set(40, "dp", 0u, &SetBoundsFake);
            gAnswers[0] = Answer{0, 1, &F(kBound), kBound};
            gAnswerCount = 1;

            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side)
                reinterpret_cast<cGlassGableRoof *>(gBigRoof)->BuildCollisionMesh(
                    reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&F(kGeomNode)));
            else original(gBigRoof, &F(kGeomNode));
            heap.Stop();

            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(gAnswered);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++alongHits[alongX];
        nanHits += nan;
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "build collision mesh", seed)) return;
    }
    for (int k = 0; k < 2; ++k)
        if (alongHits[k] < 40) ctx.Fail("path: ridgeAlongX %d hit %u", k, alongHits[k]);
    if (nanHits < 20) ctx.Fail("path: NaN corners hit %u", nanHits);
}

// ======== 5. cGlassGableRoof::FinishGlassBatch (0x3d9ce0) ========

void __fastcall StandBuildCollision(void *self, void *, void *geomNode)
{
    Ev(evBuildColl), Ev(Norm(P(self))), Ev(Norm(P(geomNode)));
}

uint32_t gSubsetCount = 0;
uint32_t ListSubsetsFake(svcfx::Obj *, uint32_t *args)
{
    auto *out = reinterpret_cast<nTSSG::GeometrySubsetNames *>(uintptr_t(args[0]));
    for (uint32_t i = 0; i < gSubsetCount; ++i) {
        nTSSG::GeometrySubsetName entry;
        if (i % 2 == 0) {
            entry.mName = "sub_short";
            entry.mMaterial = "mat_short";
        } else {
            entry.mName = "greenhouse_long_subset_name_exceeding_sso";
            entry.mMaterial = "greenhouse_long_material_name_exceeding_sso";
        }
        out->push_back(entry);
    }
    return gSubsetCount != 0;
}

uint32_t BindMaterialFake(svcfx::Obj *, uint32_t *args)
{
    Ev(evBindMat);
    LogStr(reinterpret_cast<const char *>(uintptr_t(args[0])));
    LogStr(reinterpret_cast<const char *>(uintptr_t(args[1])));
    return 0;
}

uint32_t AddRenderGroupFake(svcfx::Obj *, uint32_t *args)
{
    Ev(evAddGroup);
    LogStr(reinterpret_cast<const char *>(uintptr_t(args[0])));
    LogStr(reinterpret_cast<const char *>(uintptr_t(args[1])));
    return 0;
}

void RunFinishGlassBatch(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3d9ce0);
    Cells cells;
    svcfx::AllocatorScope allocScope;
    shape::StandIn coll(0x3ebfb0u, shape::MemberCode(&cGlassGableRoof::BuildCollisionMesh), &StandBuildCollision);

    uint32_t batchOneHits[2] = {}, oldNodeHits[3] = {}, subsetHits[4] = {};
    for (uint32_t seed = 0; seed < 480; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3d9ce0u);
        const uint32_t batchCount = (seed % 3 == 0) ? 1u : (seed % 3 == 1 ? 0u : 2u + gen() % 5u);
        const uint32_t oldNodeKind = (seed / 3) % 3; // 0: null, 1: oldNode, 2: same as geomNode
        const uint32_t subCount = (seed / 9) % 4;

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(cGlassGableRoof::kVTable);
            std::mt19937 g(seed * 2654435761u + 0x3d9ce0u);
            PrepareGlassBlock(g);
            PutBlockPointer(gBigRoof, 0x10,
                            oldNodeKind == 0 ? nullptr : oldNodeKind == 1 ? &F(kOldGeomNode) : &F(kGeomNode));
            PutBlockPointer(gBigRoof, 0x68, &F(kPart68));
            PutBlockPointer(gBigRoof, 0x6c, &F(kPart6c));
            PutBlockWord(gBigRoof, 0x70, batchCount);

            gSubsetCount = subCount;
            F(kPart68).Set(2, "", 0u, &ReleaseSeeingShape);
            F(kPart68).Set(34, "xx", 0u, &BindMaterialFake);
            F(kPart68).Set(36, "xx", 0u, &AddRenderGroupFake);
            F(kPart6c).Set(2, "", 0u, &ReleaseSeeingMerger);
            F(kPart6c).Set(0, "dp", 1u, [](svcfx::Obj *, uint32_t *args) -> uint32_t {
                void *const obj = &F(kGeomNode);
                std::memcpy(reinterpret_cast<void *>(uintptr_t(args[1])), &obj, sizeof obj);
                ++F(kGeomNode).refs;
                return 1u;
            });
            F(kPart6c).Set(4, "");
            F(kPart6c).Set(5, "p", 0u, &ListSubsetsFake);
            F(kGeomNode).Set(34, "");

            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) reinterpret_cast<cGlassGableRoof *>(gBigRoof)->FinishGlassBatch();
            else original(gBigRoof);
            heap.Stop();

            Blob b = svcfx::gEv;
            b.push_back(0xeeee);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            b.push_back(Norm(BlockWord(gBigRoof, 0x10)));
            b.push_back(Norm(BlockWord(gBigRoof, 0x68)));
            b.push_back(Norm(BlockWord(gBigRoof, 0x6c)));
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        ++batchOneHits[batchCount == 1];
        ++oldNodeHits[oldNodeKind];
        ++subsetHits[subCount];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "finish glass batch", seed)) return;
    }
    for (int k = 0; k < 2; ++k)
        if (batchOneHits[k] < 40) ctx.Fail("path: batch==1 %d hit %u", k, batchOneHits[k]);
    for (int k = 0; k < 3; ++k)
        if (oldNodeHits[k] < 40) ctx.Fail("path: oldNode %d hit %u", k, oldNodeHits[k]);
    for (int k = 0; k < 4; ++k)
        if (subsetHits[k] < 40) ctx.Fail("path: subCount %d hit %u", k, subsetHits[k]);
}

// ======== 6. cGlassGableRoof::BuildGlassMesh (0x3d4890) ========

uint32_t gMeshPieceHits[9] = {};
uint32_t gMeshFlushHits = 0;
bool gMeshCounting = false;

void __fastcall StandBeginBatch(uint8_t *self, void *)
{
    Ev(evBeginBatch), Ev(Norm(P(self)));
    PutBlockWord(self, 0x70, BlockWord(self, 0x70) + 1u);
    PutBlockWord(self, 0x74, 0u);
}

bool __fastcall StandAddPiece(uint8_t *self, void *, uint32_t pieceIndex, nGZCompGeom::Vec3 pos, float angle)
{
    Ev(evAddPiece), Ev(Norm(P(self))), Ev(pieceIndex);
    Ev(Bits(pos.x)), Ev(Bits(pos.y)), Ev(Bits(pos.z)), Ev(Bits(angle));
    PutBlockWord(self, 0x74, BlockWord(self, 0x74) + 1u);
    if (gMeshCounting && pieceIndex < 9) ++gMeshPieceHits[pieceIndex];
    return true;
}

void __fastcall StandFinishBatch(uint8_t *self, void *)
{
    Ev(evFinishBatch), Ev(Norm(P(self))), Ev(BlockWord(self, 0x74));
    if (gMeshCounting && int32_t(BlockWord(self, 0x74)) > 64) ++gMeshFlushHits;
}

void RunBuildGlassMesh(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x3d4890);
    Cells cells;
    shape::StandIn beginBatch(0x3f0290u, shape::MemberCode(&cGlassGableRoof::BeginGlassBatch), &StandBeginBatch);
    shape::StandIn addPiece(0x3d59d0u, shape::MemberCode(&cGlassGableRoof::AddGlassPiece), &StandAddPiece);
    shape::StandIn finishBatch(0x3d9ce0u, shape::MemberCode(&cGlassGableRoof::FinishGlassBatch), &StandFinishBatch);

    std::memset(gMeshPieceHits, 0, sizeof gMeshPieceHits);
    gMeshFlushHits = 0;
    uint32_t alongHits[2] = {}, zeroHits = 0;

    SidesAtBothPrecisions(ctx, "build glass mesh", 600, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + 0x3d4890u);
        BeginBigRoof(cGlassGableRoof::kVTable);
        PrepareGlassBlock(gen);

        const bool alongX = draw % 2;
        gRoofObject[0x25] = alongX ? uint8_t(1u | (gen() & 0xfe)) : 0u;

        // Span choices: 0, 1..6 (odd & even), 9..10 (triggers >64 flush), plus fractional offsets to test floor.
        auto drawSpan = [&](bool large) -> float {
            if (large) return float(9 + gen() % 3);
            const uint32_t k = gen() % 10;
            if (k == 0) return 0.0f;
            if (k == 1) return 0.25f; // floor -> 0
            return float(k - 1) + (gen() % 4 == 0 ? 0.25f * float(gen() % 4) : 0.0f);
        };
        const bool makeLarge = (draw % 15 == 0);
        const float x0 = float(int32_t(gen() % 11) - 5);
        const float y0 = float(int32_t(gen() % 11) - 5);
        const float sx = drawSpan(makeLarge);
        const float sy = drawSpan(makeLarge);
        const bool swapX = gen() % 2, swapY = gen() % 2;
        PutFloat(gBigRoof, 0x24, swapX ? x0 + sx : x0);
        PutFloat(gBigRoof, 0x30, swapX ? x0 : x0 + sx);
        PutFloat(gBigRoof, 0x28, swapY ? y0 + sy : y0);
        PutFloat(gBigRoof, 0x34, swapY ? y0 : y0 + sy);

        static const int32_t kTypes[4] = {1, 2, 4, 0x12};
        PutBlockWord(gBigRoof, 0x3c, uint32_t(kTypes[gen() % 4]));
        gBigRoof[0x40] = gen() % 3 == 0 ? 1 : 0; // mHasEaves
        gBigRoof[0x41] = alongX ? 1 : 0;
        gBigRoof[0x42] = gen() % 2;
        gBigRoof[0x43] = gen() % 2;
        PutFloat(gBigRoof, 0x4c, gen() % 2 ? 0.5f : 0.0f);
        PutFloat(gBigRoof, 0x50, gen() % 2 ? 0.5f : 0.0f);
        PutFloat(gBigRoof, 0x60, Nice(gen, 4.0f));
        PutBlockWord(gBigRoof, 0x70, 0);
        PutBlockWord(gBigRoof, 0x74, 0);

        gMeshCounting = (side == 0 && draw < 0x100000);
        if (gMeshCounting) {
            ++alongHits[alongX];
            if (sx < 1.0f || sy < 1.0f) ++zeroHits;
        }
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) reinterpret_cast<cGlassGableRoof *>(gBigRoof)->BuildGlassMesh();
        else original(gBigRoof);
        heap.Stop();
        gMeshCounting = false;

        Blob b = svcfx::gEv;
        b.push_back(0xeeee);
        b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        b.push_back(BlockWord(gBigRoof, 0x70)), b.push_back(BlockWord(gBigRoof, 0x74));
        return b;
    });

    for (int k = 0; k < 2; ++k)
        if (alongHits[k] < 40) ctx.Fail("path: ridgeAlongX %d hit %u", k, alongHits[k]);
    if (zeroHits < 40) ctx.Fail("path: zero span hit %u", zeroHits);
    if (gMeshFlushHits < 20) ctx.Fail("path: >64 flush hit %u", gMeshFlushHits);
    for (int p = 0; p < 9; ++p)
        if (gMeshPieceHits[p] < 40) ctx.Fail("path: piece %d hit %u", p, gMeshPieceHits[p]);
}

} // namespace
} // namespace sgroof

DIFF_TEST(GlassGableRoof_Construct, 0x3d1cb0) { sgroof::RunGlassConstruct(ctx); }
DIFF_TEST(GlassGableRoof_BeginGlassBatch, 0x3f0290) { sgroof::RunBeginGlassBatch(ctx); }
DIFF_TEST(GlassGableRoof_AddGlassPiece, 0x3d59d0) { sgroof::RunAddGlassPiece(ctx); }
DIFF_TEST(GlassGableRoof_BuildCollisionMesh, 0x3ebfb0) { sgroof::RunBuildCollisionMesh(ctx); }
DIFF_TEST(GlassGableRoof_FinishGlassBatch, 0x3d9ce0) { sgroof::RunFinishGlassBatch(ctx); }
DIFF_TEST(GlassGableRoof_BuildGlassMesh, 0x3d4890) { sgroof::RunBuildGlassMesh(ctx); }
