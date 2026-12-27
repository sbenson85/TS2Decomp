// Five plain gables, four plain hipped roofs (lane 261212p: hipped, half hipped, mansard, pagoda hipped), three plain
// round roofs (lane 261212r: conical, dome, octogonal) and twelve square snow roofs: construction, destruction and deleting slot 3.
// The original and ours run on the same block (0x64 bytes of
// drawn words, or a heap block for the destructors) over the fakes of tests/sg_base_roof_fixture.h. Modelled on lane
// 261116p's tests/sg_diagonal_gable_roof.cpp.
//
// - Construct (each class): cBaseSGRoofSnow's constructor runs for real (ours on both sides: the image's is hooked).
//   Stood in on both sides: the nine roof type constructors (log the type's address, the id, the corners by tag, the
//   remaining argument words and the block's +0 word at that moment; write markers into the type's vtable words, its
//   has-eaves byte and pitch word, which the constructor must overwrite after; set the block's mesh builder, shape and
//   node words to fakes or null by a drawn mask; place a heights vector at +0x54 unless they throw), CreateParts 0x3ec5c0
//   (logs the three vtable words, the has-eaves byte and the pitch word it sees), the three UpdateElevation bodies
//   (0x7fc760 ResizeHeights, the round types' 0x7fc860, the octogonal's 0x7fc8e0) and the six heights builders (0x7f6200,
//   0x7f6250, 0x7f62c0, 0x7f6530, 0x7f6580, the tall gable's shared 0x7f60e0). Throw points, each a quarter of the cases:
//   none; the roof type's constructor throws (state 0: the node, shape and builder released, cRZUnknown's part); CreateParts
//   throws or the elevation throws (state 1: the roof type's destructor runs for real first, freeing the heights). Every
//   Release and the type destructor's effects log the block's three vtable words at that moment, so the order is compared.
//   The world database cell 0x10cc45c is empty or set; GetRoofs answers a fake whose slot 25 logs the id and answers a
//   0x38-byte record of drawn bytes (the pitch word any bits). The has-eaves argument word carries junk above its byte.
//   Outcome: thrown, the result, the log, the block's words, the cell, the fakes, the heap counts.
// - Destruct / DeletingDestructor (each class): as the diagonal ones: a heap block of drawn words, the builder (+8) and
//   the shape (+0xc) null or set, the node (+0x10) set, the heights vector (+0x54) empty, small or large; ClearParts
//   (node slot 33) and every Release log the vtable words; the roof type's destructor runs for real. Flags with bit 0
//   clear, 1, and junk with bit 0 set. The destructors' frames are noexcept (every state terminates), so no throws.
//
// No float arithmetic (the pitch is copied as a word), so the x87 modes do not apply.
#include "sg_roof_lifetime.h"
#include "sg_roof_layout.h"
#include "free_recorder.h"
#include "code_patch.h"
#include "difftest.h"
#include "sg_base_roof_fixture.h"
#include "ts_services_fixture.h"

#include "sg/SquareSnowRoofTypes.h"
#include "sg/cBaseSGRoof.h"
#include "world/WorldService.h"
#include "world/cBaseRoofType.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace sgsnowtypes {
namespace {

using namespace sgroof;
using svcfx::Blob;

constexpr uint32_t kSize = nTSSG::cGableRoof::kSize;
constexpr uint32_t evTypeCtor = 0x2b00, evCreateParts = 0x2b10, evElevation = 0x2b18, evHeights = 0x2b20,
                   evGetRoof = 0x2b30, evVTablesSeen = 0x2b40, evClearParts = 0x2b41;

uint32_t Word(const uint8_t *at, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, at + offset, 4);
    return w;
}
void PutWord(uint8_t *at, uint32_t offset, uint32_t w) { std::memcpy(at + offset, &w, 4); }

// ======== the classes ========

struct ClassCase {
    const char *name;
    uint32_t ctor, dtor, deleting;
    void *ourCtor, *ourDtor, *ourDeleting;
    const Table *tables;
    void (*checkTables)(difftest::Context &, uint8_t *, int);
    bool typeArg; // the five-argument constructor (ret 0x14)
};

#define SGSNOW_CASE(N, c, d, v, t)                                                                                     \
    ClassCase                                                                                                           \
    {                                                                                                                   \
        #N, c, d, v, shape::CodeOf(sgcode_##N##Ctor), shape::CodeOf(sgcode_##N##Dtor),                                 \
            shape::CodeOf(sgcode_##N##Delete), Layout<nTSSG::N>::tables, &CheckTables<nTSSG::N>, t                      \
    }

std::vector<ClassCase> Classes()
{
    return {
        SGSNOW_CASE(cGableRoof, 0x3d1ad0, 0x3d3560, 0x3d45e0, true),
        SGSNOW_CASE(cHalfGableRoof, 0x3d1df0, 0x3d3780, 0x3d4650, true),
        SGSNOW_CASE(cTallGableRoof, 0x3d2820, 0x3d3fa0, 0x3d4850, false),
        SGSNOW_CASE(cPagodaGableRoof, 0x3d26a0, 0x3d3dc0, 0x3d4790, false),
        SGSNOW_CASE(cPagodaHalfGableRoof, 0x3d2720, 0x3d3e60, 0x3d47d0, false),
        SGSNOW_CASE(cHalfHippedRoof, 0x3d1fd0, 0x3d38c0, 0x3d4690, false),
        SGSNOW_CASE(cHippedRoof, 0x3d2190, 0x3d3a00, 0x3d46d0, true),
        SGSNOW_CASE(cMansardRoof, 0x3d2370, 0x3d3b40, 0x3d4710, false),
        SGSNOW_CASE(cPagodaHippedRoof, 0x3d27a0, 0x3d3f00, 0x3d4810, false),
        SGSNOW_CASE(cConicalRoof, 0x3d0d30, 0x3d2b10, 0x3d42c0, false),
        SGSNOW_CASE(cDomeRoof, 0x3d1910, 0x3d33d0, 0x3d45a0, false),
        SGSNOW_CASE(cOctogonalRoof, 0x3d24e0, 0x3d3c80, 0x3d4750, true),
        SGSNOW_CASE(cConicalRoofSnow, 0x3d0e10, 0x3d2bb0, 0x3d42e0, false),
        SGSNOW_CASE(cDomeRoofSnow, 0x3d19f0, 0x3d3470, 0x3d45c0, false),
        SGSNOW_CASE(cGableRoofSnow, 0x3d1bc0, 0x3d3600, 0x3d4600, true),
        SGSNOW_CASE(cHalfGableRoofSnow, 0x3d1ee0, 0x3d3820, 0x3d4670, true),
        SGSNOW_CASE(cHalfHippedRoofSnow, 0x3d20b0, 0x3d3960, 0x3d46b0, false),
        SGSNOW_CASE(cHippedRoofSnow, 0x3d2280, 0x3d3aa0, 0x3d46f0, true),
        SGSNOW_CASE(cMansardRoofSnow, 0x3d2400, 0x3d3be0, 0x3d4730, false),
        SGSNOW_CASE(cOctogonalRoofSnow, 0x3d25c0, 0x3d3d20, 0x3d4770, true),
        SGSNOW_CASE(cTallGableRoofSnow, 0x3d2900, 0x3d4040, 0x3d4870, false),
        SGSNOW_CASE(cPagodaGableRoofSnow, 0x3d26e0, 0x3d3e10, 0x3d47b0, false),
        SGSNOW_CASE(cPagodaHalfGableRoofSnow, 0x3d2760, 0x3d3eb0, 0x3d47f0, false),
        SGSNOW_CASE(cPagodaHippedRoofSnow, 0x3d27e0, 0x3d3f50, 0x3d4830, false),
    };
}
#undef SGSNOW_CASE

// ======== the constructors ========

alignas(16) uint8_t gBlock[kSize];
alignas(16) uint8_t gRecord[0x38]; // the world roof record slot 25 answers
float gCorners[2][3];

// The case's plan: where it throws (0 none, 1 the type constructor, 2 CreateParts, 3 the elevation), the parts the type
// constructor leaves set (bit 0 builder, 1 shape, 2 node), the heights it places.
uint32_t gThrowAt = 0, gParts = 0, gHeightsCount = 0;

PartReleaseTables releaseTables;

void LogVTables(const uint8_t *block)
{
    for (uint32_t off : {0u, 0x14u, 0x1cu}) Ev(roofcode::Destroyed(block, off));
}

// The roof type constructors (K: 0 conical, 1 dome, 2 gable, 3 half gable, 4 half hipped, 5 hipped, 6 mansard,
// 7 octogonal, 8 tall gable).
void TypeBody(uint8_t *self, uint32_t k)
{
    uint8_t *const block = self - 0x14;
    releaseTables.Observe(block);
    Ev(Word(block, 0));
    PutWord(self, 0, 0x7e000000u | k);    // the type's vtable
    PutWord(self, 8, 0x7e100000u | k);    // its roof object's
    self[0x2c] = uint8_t(0xc0 | k);       // has eaves
    PutWord(self, 0x30, 0x7e300000u | k); // pitch
    PutWord(block, 8, gParts & 1 ? P(&gFaces[0]) : 0);
    PutWord(block, 0xc, gParts & 2 ? P(&F(kShape)) : 0);
    PutWord(block, 0x10, gParts & 4 ? P(&F(kNode)) : 0);
    if (gThrowAt == 1) throw 7;
    new (self + 0x40) std::vector<float>(gHeightsCount, 2.5f);
}
template <uint32_t K>
void *__fastcall StandTypeCtor3(uint8_t *self, void *, uint32_t id, const float *c0, const float *c1)
{
    Ev(evTypeCtor + K), Ev(Norm(P(self))), Ev(id), Ev(Norm(P(c0))), Ev(Norm(P(c1)));
    TypeBody(self, K);
    return self;
}
template <uint32_t K>
void *__fastcall StandTypeCtor4(uint8_t *self, void *, uint32_t id, const float *c0, const float *c1, int32_t type)
{
    Ev(evTypeCtor + K), Ev(Norm(P(self))), Ev(id), Ev(Norm(P(c0))), Ev(Norm(P(c1))), Ev(uint32_t(type));
    TypeBody(self, K);
    return self;
}
template <uint32_t K>
void *__fastcall StandTypeCtor5(uint8_t *self, void *, uint32_t id, const float *c0, const float *c1, uint32_t eaves,
                                int32_t type)
{
    Ev(evTypeCtor + K), Ev(Norm(P(self))), Ev(id), Ev(Norm(P(c0))), Ev(Norm(P(c1))), Ev(eaves), Ev(uint32_t(type));
    TypeBody(self, K);
    return self;
}
uint32_t __fastcall StandCreateParts(uint8_t *self, void *)
{
    Ev(evCreateParts), Ev(Norm(P(self)));
    releaseTables.Observe(self);
    LogVTables(self);
    Ev(self[0x40]), Ev(Word(self, 0x44));
    if (gThrowAt == 2) throw 7;
    return 0x5a5a0001u;
}
// K: 0 ResizeHeights 0x7fc760, 1 the round types' 0x7fc860, 2 the octogonal's 0x7fc8e0.
template <uint32_t K> void __fastcall StandElevation(uint8_t *self, void *)
{
    Ev(evElevation + K), Ev(Norm(P(self))), Ev(Word(self, 0x30)), Ev(self[0x2c]);
    LogVTables(self - 0x14);
    if (gThrowAt == 3) throw 7;
}
template <uint32_t K> void __fastcall StandHeights(uint8_t *self, void *)
{
    Ev(evHeights + K), Ev(Norm(P(self)));
    LogVTables(self - 0x14);
}

uint32_t GetRoof(svcfx::Obj *, uint32_t *args)
{
    Ev(evGetRoof), Ev(args[0]);
    return P(gRecord);
}

const uint8_t *gWatched = nullptr;
uint32_t ReleaseSeeingVTables(svcfx::Obj *self, uint32_t *args)
{
    Ev(evVTablesSeen);
    for (uint32_t off : {0u, 0x14u, 0x1cu}) Ev(releaseTables.AtRelease(gWatched, off));
    Ev(Word(gWatched, 0x54) != 0);
    return ReleaseSeeingRoof(self, args);
}
uint32_t ClearSeeingVTables(svcfx::Obj *, uint32_t *)
{
    releaseTables.Observe(gWatched);
    Ev(evClearParts);
    LogVTables(gWatched);
    return 0;
}

// The pitch word's bits: plain values, ulp neighbours, -0, infinities, NaNs of drawn payloads and signs, denormals.
uint32_t DrawPitch(std::mt19937 &gen)
{
    switch (gen() % 6) {
    case 0: return 0x80000000u;
    case 1: return gen() % 2 ? 0x7f800000u : 0xff800000u;
    case 2: return 0x7f800000u | (gen() & 0x807fffffu) | 1u;
    case 3: return gen() & 0x807fffffu;
    case 4: {
        const float f = float(gen() % 64) * 0.25f;
        uint32_t w;
        std::memcpy(&w, &f, 4);
        return w + (gen() % 3) - 1;
    }
    default: return uint32_t(gen());
    }
}

void RunConstruct(difftest::Context &ctx)
{
    using Ctor5 = void *(__thiscall *)(void *, uint32_t, const float *, const float *, uint32_t, int32_t);
    using Ctor4 = void *(__thiscall *)(void *, uint32_t, const float *, const float *, uint32_t);
    const std::vector<ClassCase> classes = Classes();
    Cells cells;
    cells.globals.Set(worldsvc::kWorldDbCell, nullptr);
    uint32_t *const cell = GameAddress<uint32_t>(worldsvc::kWorldDbCell);
    using namespace nTSWorld;
    // The roof types' constructors and height members, both sides'.
    shape::StandIn t0(0x7f4770, roofcode::Of(ts2code_ConicalCtor), &StandTypeCtor3<0>);
    shape::StandIn t1(0x7f4d30, roofcode::Of(ts2code_DomeCtor), &StandTypeCtor3<1>);
    shape::StandIn t2(0x7f4ed0, roofcode::Of(ts2code_GableCtor), &StandTypeCtor4<2>);
    shape::StandIn t3(0x7f50c0, roofcode::Of(ts2code_HalfGableCtor), &StandTypeCtor4<3>);
    shape::StandIn t4(0x7f5240, roofcode::Of(ts2code_HalfHippedCtor), &StandTypeCtor3<4>);
    shape::StandIn t5(0x7f52a0, roofcode::Of(ts2code_HippedCtor), &StandTypeCtor4<5>);
    shape::StandIn t6(0x7f5420, roofcode::Of(ts2code_MansardCtor), &StandTypeCtor3<6>);
    shape::StandIn t7(0x7f5460, roofcode::Of(ts2code_OctogonalCtor), &StandTypeCtor5<7>);
    shape::StandIn t8(0x7f57c0, roofcode::Of(ts2code_TallGableCtor), &StandTypeCtor3<8>);
    shape::StandIn create(0x3ec5c0, sgcode_cBaseSGRoofCreateParts, &StandCreateParts);
    shape::StandIn e0(0x7fc760, roofcode::Of(ts2code_ResizeHeights), &StandElevation<0>);
    shape::StandIn e1(0x7fc860, roofcode::Of(ts2code_ConicalResizeHeights), &StandElevation<1>);
    shape::CodePatch e1dome(roofcode::Of(ts2code_DomeResizeHeights), shape::CodeOf(&StandElevation<1>)); // the shared body's other half
    shape::StandIn e2(0x7fc8e0, roofcode::Of(ts2code_OctogonalResizeHeights), &StandElevation<2>);
    shape::StandIn h0(0x7f6200, roofcode::Of(ts2code_GableHeights), &StandHeights<0>);
    shape::StandIn h1(0x7f6250, roofcode::Of(ts2code_HalfGableHeights), &StandHeights<1>);
    shape::StandIn h2(0x7f62c0, roofcode::Of(ts2code_HalfHippedHeights), &StandHeights<2>);
    shape::StandIn h3(0x7f6530, roofcode::Of(ts2code_HippedHeights), &StandHeights<3>);
    shape::StandIn h4(0x7f6580, roofcode::Of(ts2code_MansardHeights), &StandHeights<4>);
    shape::StandIn h5(0x7f60e0, roofcode::Of(ts2code_TallGableHeights), &StandHeights<5>);
    uint32_t paths[2] = {}, eavesKinds[3] = {}, throwPaths[4] = {}, partPaths[8] = {};
    std::vector<uint32_t> perClass(classes.size()), perClassThrow(classes.size() * 4);
    for (uint32_t seed = 0; seed < 4200; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3d1bc0u);
        const unsigned which = seed % classes.size();
        const ClassCase &c = classes[which];
        const uint32_t throwAt = (seed / uint32_t(classes.size())) % 4;
        const uint32_t parts = gen() % 8;
        const uint32_t heightsCount = gen() % 3 ? gen() % 8 : 0;
        const bool cellSet = gen() % 2;
        const unsigned eavesKind = gen() % 3;
        const uint32_t hasEaves = (uint32_t(gen()) & 0xffffff00u) | (eavesKind == 0 ? 0u : eavesKind == 1 ? 1u : gen() & 0xff);
        const uint32_t id = gen() % 4 ? gen() % 64 : uint32_t(gen());
        const int32_t type = int32_t(gen() % 4 ? gen() % 0x20 : gen());
        uint32_t words[kSize / 4], record[0x38 / 4];
        for (uint32_t &w : words) w = uint32_t(gen());
        for (uint32_t &w : record) w = uint32_t(gen());
        record[0x28 / 4] = DrawPitch(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            F(kRoofs).Set(25, "d", 0u, &GetRoof);
            for (unsigned part : {unsigned(kShape), unsigned(kNode), unsigned(kOldMesh)})
                F(part).Set(2, "", 0u, &ReleaseSeeingVTables);
            std::memcpy(gBlock, words, kSize);
            std::memcpy(gRecord, record, sizeof gRecord);
            svcfx::AddRange(gBlock, sizeof gBlock, 0x750000);
            svcfx::AddRange(gRecord, sizeof gRecord, 0x760000);
            svcfx::AddRange(gCorners[0], sizeof gCorners[0], 0x770000);
            svcfx::AddRange(gCorners[1], sizeof gCorners[1], 0x780000);
            *cell = cellSet ? P(&F(kWorld)) : 0;
            gThrowAt = throwAt, gParts = parts, gHeightsCount = heightsCount;
            gWatched = gBlock;
            releaseTables = {side != 0};
            gWatchedRoof = gBlock;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            difftest::FreeRecorder frees;
            void *result = nullptr;
            bool thrown = false;
            try {
                if (c.typeArg) {
                    const Ctor5 fn = side ? reinterpret_cast<Ctor5>(c.ourCtor) : ctx.Original<Ctor5>(c.ctor);
                    result = fn(gBlock, id, gCorners[0], gCorners[1], hasEaves, type);
                } else {
                    const Ctor4 fn = side ? reinterpret_cast<Ctor4>(c.ourCtor) : ctx.Original<Ctor4>(c.ctor);
                    result = fn(gBlock, id, gCorners[0], gCorners[1], hasEaves);
                }
            } catch (int) {
                thrown = true;
            }
            frees.Stop();
            heap.Stop();
            if (!thrown) c.checkTables(ctx, gBlock, side);
            Blob b = svcfx::gEv;
            b.push_back(uint32_t(frees.Count()));
            b.push_back(0xeeee), b.push_back(thrown), b.push_back(result == gBlock), b.push_back(Norm(*cell));
            for (uint32_t off = 0; off < kSize; off += 4) {
                const uint32_t w = roofcode::Destroyed(gBlock, off);
                if (off == 8 || off == 0xc || off == 0x10) b.push_back(Norm(w));
                else if (throwAt != 1 && (off == 0x54 || off == 0x58 || off == 0x5c)) b.push_back(w != 0);
                else b.push_back(w);
            }
            svcfx::CaptureFakes(b);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            outcome[side] = b;
            // The heights the stand-in placed, when nothing freed them.
            if (!thrown && throwAt != 1) reinterpret_cast<std::vector<float> *>(gBlock + 0x54)->~vector();
        }
        gThrowAt = 0;
        *cell = 0;
        ++paths[cellSet], ++eavesKinds[eavesKind], ++throwPaths[throwAt], ++partPaths[parts], ++perClass[which];
        ++perClassThrow[which * 4 + throwAt];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], c.name, seed)) return;
    }
    for (int k = 0; k < 2; ++k)
        if (paths[k] < 200) ctx.Fail("path: world cell %s hit %u times (under 200)", k ? "set" : "empty", paths[k]);
    for (int k = 0; k < 3; ++k)
        if (eavesKinds[k] < 200) ctx.Fail("path: has-eaves kind %d hit %u times (under 200)", k, eavesKinds[k]);
    for (int k = 0; k < 4; ++k)
        if (throwPaths[k] < 200) ctx.Fail("path: throw point %d hit %u times (under 200)", k, throwPaths[k]);
    for (int k = 0; k < 8; ++k)
        if (partPaths[k] < 100) ctx.Fail("path: parts mask %d hit %u times (under 100)", k, partPaths[k]);
    for (size_t i = 0; i < classes.size(); ++i)
        for (int k = 0; k < 4; ++k)
            if (perClassThrow[i * 4 + k] < 40)
                ctx.Fail("path: %s throw point %d hit %u times (under 40)", classes[i].name, k, perClassThrow[i * 4 + k]);
}

// ======== the destructors ========

// deleting: 0 Destruct, 1 the deleting destructor.
void RunDestructors(difftest::Context &ctx, bool deleting)
{
    using Destruct = void(__thiscall *)(void *);
    using Deleting = void *(__thiscall *)(void *, uint32_t);
    const std::vector<ClassCase> classes = Classes();
    Cells cells;
    shape::DeleteRecorder deletes;
    uint32_t flagPaths[3] = {}, memberPaths[4] = {}, heightPaths[3] = {};
    std::vector<uint32_t> perClass(classes.size());
    for (uint32_t seed = 0; seed < 2100; ++seed) {
        std::mt19937 gen(seed * 2654435761u + (deleting ? 0x3d4600u : 0x3d3600u));
        const unsigned which = seed % classes.size();
        const ClassCase &c = classes[which];
        const unsigned flagKind = deleting ? gen() % 3 : 0;
        const uint32_t flags = flagKind == 0 ? (uint32_t(gen()) & ~1u) : flagKind == 1 ? 1u : uint32_t(gen()) | 1u;
        const uint32_t members = gen() % 4;
        const unsigned heightKind = gen() % 3;
        const size_t heights = heightKind == 0 ? 0 : heightKind == 1 ? 1 + gen() % 20 : 1024 + gen() % 600;
        std::vector<uint32_t> words(kSize / 4);
        for (uint32_t &w : words) w = uint32_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            for (unsigned part : {unsigned(kShape), unsigned(kNode), unsigned(kOldMesh)})
                F(part).Set(2, "", 0u, &ReleaseSeeingVTables);
            F(kNode).Set(33, "", 0u, &ClearSeeingVTables);
            uint8_t *block = static_cast<uint8_t *>(::operator new(kSize));
            svcfx::AddRange(block, kSize, 0x790000);
            std::memcpy(block, words.data(), kSize);
            PutWord(block, 8, members & 1 ? P(&gFaces[0]) : 0);
            PutWord(block, 0xc, members & 2 ? P(&F(kShape)) : 0);
            PutWord(block, 0x10, P(&F(kNode)));
            auto *vec = new (block + 0x54) std::vector<float>(heights, 1.5f);
            const void *heightsBlock = vec->data();
            gWatched = block;
            releaseTables = {side != 0};
            gWatchedRoof = block;
            ctx.Mark(side ? "ours" : "original");
            void *result = nullptr;
            difftest::AllocationCounter heap;
            deletes.Begin();
            if (deleting) {
                const unsigned route = (seed / classes.size()) % 3;
                if (route == 0) {
                    const Deleting fn = side ? reinterpret_cast<Deleting>(c.ourDeleting) : ctx.Original<Deleting>(c.deleting);
                    result = fn(block, flags);
                } else {
                    const Table &face = c.tables[route - 1];
                    void **table = side ? vtpair::OurTable(face.rva) : GameAddress<void *>(face.rva);
                    PutWord(block, face.offset, P(table));
                    result = reinterpret_cast<Deleting>(table[3])(block + face.offset, flags);
                }
            } else {
                const Destruct fn = side ? reinterpret_cast<Destruct>(c.ourDtor) : ctx.Original<Destruct>(c.dtor);
                fn(block);
            }
            deletes.End();
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(result == block);
            for (uint32_t off = 0; off < kSize; off += 4) {
                const uint32_t w = roofcode::Destroyed(block, off);
                if (off == 8 || off == 0xc || off == 0x10) b.push_back(Norm(w));
                else if (off == 0x54 || off == 0x58 || off == 0x5c) b.push_back(w != 0);
                else b.push_back(w);
            }
            b.push_back(uint32_t(deletes.Count()));
            bool deleted = false;
            for (int i = 0; i < deletes.Count(); ++i) {
                const void *at = deletes.At(i).block;
                b.push_back(at == block ? 1u : at == heightsBlock ? 2u : 3u);
                b.push_back(deletes.At(i).size);
                deleted = deleted || at == block;
            }
            svcfx::CaptureFakes(b);
            b.push_back(uint32_t(heap.Allocations()));
            deletes.Release();
            if (!deleted) ::operator delete(block);
            outcome[side] = b;
        }
        ++flagPaths[flagKind], ++memberPaths[members], ++heightPaths[heightKind], ++perClass[which];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], c.name, seed)) return;
    }
    if (deleting)
        for (int k = 0; k < 3; ++k)
            if (flagPaths[k] < 200) ctx.Fail("path: flags kind %d hit %u times (under 200)", k, flagPaths[k]);
    for (int k = 0; k < 4; ++k)
        if (memberPaths[k] < 200) ctx.Fail("path: members %d hit %u times (under 200)", k, memberPaths[k]);
    for (int k = 0; k < 3; ++k)
        if (heightPaths[k] < 200) ctx.Fail("path: heights kind %d hit %u times (under 200)", k, heightPaths[k]);
    for (size_t i = 0; i < classes.size(); ++i)
        if (perClass[i] < 80) ctx.Fail("path: %s hit %u times (under 80)", classes[i].name, perClass[i]);
}

} // namespace
} // namespace sgsnowtypes

DIFF_TEST(SquareSnowRoof_Construct, 0x3d1bc0) { sgsnowtypes::RunConstruct(ctx); }
DIFF_TEST(SquareSnowRoof_Destruct, 0x3d3600) { sgsnowtypes::RunDestructors(ctx, false); }
DIFF_TEST(SquareSnowRoof_Deleting, 0x3d4600) { sgsnowtypes::RunDestructors(ctx, true); }
