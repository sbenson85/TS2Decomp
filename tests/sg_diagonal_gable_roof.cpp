// Differential tests for the diagonal scene roofs' constructors and destructors (lane 261116p, scenegraph row LT3j1;
// src/sg/cDiagonalGableRoof.cpp): cBaseSGRoof's and cBaseSGRoofSnow's constructors (0x3d0cc0, 0x3d0d10) and, for each of
// the 14 nTSSG cDiagonal* classes, the constructor, the destructor and the deleting destructor (slot 3). Hook shape: the
// original and ours run on the same block (a 0xec-byte block of drawn bytes, or a heap block for the destructors) over
// the fakes of tests/sg_base_roof_fixture.h.
//
// - BaseConstruct: a 0x14-byte block of drawn words; the result and the words (both store the image's vtables).
// - Construct (each class): the bases' constructors run for real (the image's, ours). Stood in on both sides
//   (shape::StandIn; all ours): the five roof type constructors (log the type's address, the id, the corners by tag,
//   the type word and the block's +0 word at that moment; write markers into the type's vtable words, its has-eaves byte
//   and pitch word, which the constructor must overwrite after), CreateParts 0x3ec5c0 (logs the three vtable words, the
//   has-eaves byte and the pitch word it sees), ResizeHeights 0x7fc6d0 (logs the pitch and the eaves byte) and the
//   five BuildHeights (0x7f5db0, 0x7f5e00, 0x7f5e70, 0x7f6090, the tall gable's shared 0x7f60e0). The world database
//   cell 0x10cc45c is empty (the framework service's slot 5 hands it out, the reference released) or set; GetRoofs
//   (world slot 36) hands out a fake whose slot 25 logs the id and answers a 0x38-byte record of drawn bytes (the pitch
//   word +0x28 any bits: NaN payloads, infinities, -0, denormals). The has-eaves argument word carries junk above its
//   byte. Outcome: the result, the log, the block's words, the cell, the fakes, the heap counts.
// - Destruct / DeletingDestructor (each class): a heap block of drawn words, the mesh builder (+8) and the shape (+0xc)
//   null or set, the node (+0x10) set (ClearParts calls it with no test), the heights vector (+0x54) empty, small or
//   large. ClearParts (node slot 33) and every Release log the three vtable words at that moment; the roof type's
//   destructor runs for real (the image's, ours). Flags with bit 0 clear, 1, and junk with bit 0 set. Outcome: the log,
//   the result, the block's words, the deletes (block, size), the fakes, the heap counts.
//
// The constructors and destructors do no float arithmetic (the pitch is copied as a word), so the x87 modes do not
// apply.
#include "sg_roof_lifetime.h"
#include "sg_roof_layout.h"
#include "free_recorder.h"
#include "code_patch.h"
#include "difftest.h"
#include "sg_base_roof_fixture.h"
#include "ts_services_fixture.h"

#include "sg/cBaseSGRoof.h"
#include "sg/cDiagonalGableRoof.h"
#include "world/WorldService.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace sgdiag {
namespace {

using namespace sgroof;
using svcfx::Blob;

constexpr uint32_t kSize = nTSSG::cDiagonalGableRoof::kSize;
constexpr uint32_t evTypeCtor = 0x2a00, evCreateParts = 0x2a10, evElevation = 0x2a11, evHeights = 0x2a20,
                   evGetRoof = 0x2a30, evVTablesSeen = 0x2a40, evClearParts = 0x2a41;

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

#define SGDIAG_CASE(N, c, d, v, t)                                                                                     \
    ClassCase                                                                                                           \
    {                                                                                                                   \
        #N, c, d, v, shape::CodeOf(sgcode_##N##Ctor), shape::CodeOf(sgcode_##N##Dtor),                                 \
            shape::CodeOf(sgcode_##N##Delete), Layout<nTSSG::N>::tables, &CheckTables<nTSSG::N>, t                      \
    }

std::vector<ClassCase> Classes()
{
    return {
        SGDIAG_CASE(cDiagonalGableRoof, 0x3d0ef0, 0x3d2c50, 0x3d4300, true),
        SGDIAG_CASE(cDiagonalGableRoofSnow, 0x3d0fe0, 0x3d2cf0, 0x3d4330, true),
        SGDIAG_CASE(cDiagonalHalfGableRoof, 0x3d10d0, 0x3d2d90, 0x3d4360, true),
        SGDIAG_CASE(cDiagonalHalfGableRoofSnow, 0x3d11c0, 0x3d2e30, 0x3d4390, true),
        SGDIAG_CASE(cDiagonalHalfHippedRoof, 0x3d12b0, 0x3d2ed0, 0x3d43c0, false),
        SGDIAG_CASE(cDiagonalHalfHippedRoofSnow, 0x3d1390, 0x3d2f70, 0x3d43f0, false),
        SGDIAG_CASE(cDiagonalHippedRoof, 0x3d1470, 0x3d3010, 0x3d4420, true),
        SGDIAG_CASE(cDiagonalHippedRoofSnow, 0x3d1560, 0x3d30b0, 0x3d4450, true),
        SGDIAG_CASE(cDiagonalPagodaGableRoof, 0x3d1650, 0x3d3150, 0x3d4480, false),
        SGDIAG_CASE(cDiagonalPagodaHalfGableRoof, 0x3d1690, 0x3d31a0, 0x3d44b0, false),
        SGDIAG_CASE(cDiagonalPagodaHippedRoof, 0x3d16d0, 0x3d31f0, 0x3d44e0, false),
        SGDIAG_CASE(cDiagonalPagodaHippedRoofSnow, 0x3d1710, 0x3d3240, 0x3d4510, false),
        SGDIAG_CASE(cDiagonalTallGableRoof, 0x3d1750, 0x3d3290, 0x3d4540, false),
        SGDIAG_CASE(cDiagonalTallGableRoofSnow, 0x3d1830, 0x3d3330, 0x3d4570, false),
    };
}
#undef SGDIAG_CASE

// ======== the base constructors ========

alignas(16) uint8_t gBase[0x14];

void RunBaseConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *);
    const uint32_t rvas[2] = {0x3d0cc0, 0x3d0d10};
    void *const ours[2] = {shape::CodeOf(sgcode_cBaseSGRoofCtor),
                           shape::CodeOf(sgcode_cBaseSGRoofSnowCtor)};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3d0cc0u);
        const unsigned which = seed % 2;
        uint32_t words[5];
        for (uint32_t &w : words) w = uint32_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gBase, words, sizeof gBase);
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            const Fn fn = side ? reinterpret_cast<Fn>(ours[which]) : ctx.Original<Fn>(rvas[which]);
            void *const result = fn(gBase);
            heap.Stop();
            Blob b;
            b.push_back(result == gBase);
            for (uint32_t off = 0; off < sizeof gBase; off += 4) b.push_back(Word(gBase, off));
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            outcome[side] = b;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], which ? "snow base" : "base", seed)) return;
    }
}

// ======== the constructors ========

alignas(16) uint8_t gBlock[kSize];
alignas(16) uint8_t gRecord[0x38]; // the world roof record slot 25 answers
float gCorners[2][3];

// The roof type constructors (K: 0 gable, 1 half gable, 2 half hipped, 3 hipped, 4 tall gable).
void TypeMarkers(uint8_t *self, uint32_t k)
{
    PutWord(self, 0, 0x7e000000u | k);      // the type's vtable
    PutWord(self, 8, 0x7e100000u | k);      // its roof object's
    self[0x2c] = uint8_t(0xc0 | k);         // has eaves
    PutWord(self, 0x30, 0x7e300000u | k);   // pitch
}
template <uint32_t K>
void *__fastcall StandTypeCtor4(uint8_t *self, void *, uint32_t id, const float *c0, const float *c1, int32_t type)
{
    Ev(evTypeCtor + K), Ev(Norm(P(self))), Ev(id), Ev(Norm(P(c0))), Ev(Norm(P(c1))), Ev(uint32_t(type));
    Ev(Word(self - 0x14, 0));
    TypeMarkers(self, K);
    return self;
}
template <uint32_t K> void *__fastcall StandTypeCtor3(uint8_t *self, void *, uint32_t id, const float *c0, const float *c1)
{
    Ev(evTypeCtor + K), Ev(Norm(P(self))), Ev(id), Ev(Norm(P(c0))), Ev(Norm(P(c1)));
    Ev(Word(self - 0x14, 0));
    TypeMarkers(self, K);
    return self;
}
uint32_t __fastcall StandCreateParts(uint8_t *self, void *)
{
    Ev(evCreateParts), Ev(Norm(P(self)));
    for (uint32_t off : {0u, 0x14u, 0x1cu}) Ev(Word(self, off));
    Ev(self[0x40]), Ev(Word(self, 0x44));
    return 0x5a5a0001u;
}
void __fastcall StandElevation(uint8_t *self, void *) { Ev(evElevation), Ev(Norm(P(self))), Ev(Word(self, 0x30)), Ev(self[0x2c]); }
template <uint32_t K> void __fastcall StandHeights(uint8_t *self, void *) { Ev(evHeights + K), Ev(Norm(P(self))); }

uint32_t GetRoof(svcfx::Obj *, uint32_t *args)
{
    Ev(evGetRoof), Ev(args[0]);
    return P(gRecord);
}

// The pitch word's bits: plain values, ulp neighbours, -0, infinities, NaNs of drawn payloads and signs, denormals.
uint32_t DrawPitch(std::mt19937 &gen)
{
    switch (gen() % 6) {
    case 0: return 0x80000000u;
    case 1: return gen() % 2 ? 0x7f800000u : 0xff800000u;
    case 2: return 0x7f800000u | (gen() & 0x807fffffu) | 1u; // NaN (quiet or signalling), either sign
    case 3: return gen() & 0x807fffffu;                        // denormal or zero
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
    shape::StandIn t0(0x7f47b0, roofcode::Of(ts2code_DiagonalGableCtor), &StandTypeCtor4<0>);
    shape::StandIn t1(0x7f4950, roofcode::Of(ts2code_DiagonalHalfGableCtor), &StandTypeCtor4<1>);
    shape::StandIn t2(0x7f4af0, roofcode::Of(ts2code_DiagonalHalfHippedCtor), &StandTypeCtor3<2>);
    shape::StandIn t3(0x7f4b40, roofcode::Of(ts2code_DiagonalHippedCtor), &StandTypeCtor4<3>);
    shape::StandIn t4(0x7f4ce0, roofcode::Of(ts2code_DiagonalTallGableCtor), &StandTypeCtor3<4>);
    shape::StandIn create(0x3ec5c0, sgcode_cBaseSGRoofCreateParts, &StandCreateParts);
    shape::StandIn elevation(0x7fc6d0, roofcode::Of(ts2code_DiagonalResizeHeights), &StandElevation);
    shape::StandIn h0(0x7f5db0, roofcode::Of(ts2code_DiagonalGableHeights), &StandHeights<0>);
    shape::StandIn h1(0x7f5e00, roofcode::Of(ts2code_DiagonalHalfGableHeights), &StandHeights<1>);
    shape::StandIn h2(0x7f5e70, roofcode::Of(ts2code_DiagonalHalfHippedHeights), &StandHeights<2>);
    shape::StandIn h3(0x7f6090, roofcode::Of(ts2code_DiagonalHippedHeights), &StandHeights<3>);
    shape::StandIn h4(0x7f60e0, roofcode::Of(ts2code_DiagonalTallGableHeights), &StandHeights<4>);
    uint32_t paths[2] = {}, eavesKinds[3] = {};
    std::vector<uint32_t> perClass(classes.size());
    for (uint32_t seed = 0; seed < 1400; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3d0ef0u);
        const unsigned which = seed % classes.size();
        const ClassCase &c = classes[which];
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
            std::memcpy(gBlock, words, kSize);
            std::memcpy(gRecord, record, sizeof gRecord);
            svcfx::AddRange(gBlock, sizeof gBlock, 0x750000);
            svcfx::AddRange(gRecord, sizeof gRecord, 0x760000);
            svcfx::AddRange(gCorners[0], sizeof gCorners[0], 0x770000);
            svcfx::AddRange(gCorners[1], sizeof gCorners[1], 0x780000);
            *cell = cellSet ? P(&F(kWorld)) : 0;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            void *result;
            if (c.typeArg) {
                const Ctor5 fn = side ? reinterpret_cast<Ctor5>(c.ourCtor) : ctx.Original<Ctor5>(c.ctor);
                result = fn(gBlock, id, gCorners[0], gCorners[1], hasEaves, type);
            } else {
                const Ctor4 fn = side ? reinterpret_cast<Ctor4>(c.ourCtor) : ctx.Original<Ctor4>(c.ctor);
                result = fn(gBlock, id, gCorners[0], gCorners[1], hasEaves);
            }
            heap.Stop();
            c.checkTables(ctx, gBlock, side);
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(result == gBlock), b.push_back(Norm(*cell));
            for (uint32_t off = 0; off < kSize; off += 4) b.push_back(Word(gBlock, off));
            svcfx::CaptureFakes(b);
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            outcome[side] = b;
        }
        *cell = 0;
        ++paths[cellSet], ++eavesKinds[eavesKind], ++perClass[which];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], c.name, seed)) return;
    }
    for (int k = 0; k < 2; ++k)
        if (paths[k] < 200) ctx.Fail("path: world cell %s hit %u times (under 200)", k ? "set" : "empty", paths[k]);
    for (int k = 0; k < 3; ++k)
        if (eavesKinds[k] < 200) ctx.Fail("path: has-eaves kind %d hit %u times (under 200)", k, eavesKinds[k]);
    for (size_t i = 0; i < classes.size(); ++i)
        if (perClass[i] < 80) ctx.Fail("path: %s hit %u times (under 80)", classes[i].name, perClass[i]);
}

// ======== the destructors ========

const uint8_t *gWatched = nullptr;
PartReleaseTables releaseTables;

uint32_t ReleaseSeeingVTables(svcfx::Obj *self, uint32_t *args)
{
    Ev(evVTablesSeen);
    for (uint32_t off : {0u, 0x14u, 0x1cu}) Ev(releaseTables.AtRelease(gWatched, off));
    return ReleaseSeeingRoof(self, args);
}
uint32_t ClearSeeingVTables(svcfx::Obj *, uint32_t *)
{
    releaseTables.Observe(gWatched);
    Ev(evClearParts);
    for (uint32_t off : {0u, 0x14u, 0x1cu}) Ev(roofcode::Destroyed(gWatched, off));
    return 0;
}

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
    for (uint32_t seed = 0; seed < 1400; ++seed) {
        std::mt19937 gen(seed * 2654435761u + (deleting ? 0x3d4300u : 0x3d2c50u));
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
} // namespace sgdiag

DIFF_TEST(DiagonalSGRoof_BaseConstruct, 0x3d0cc0) { sgdiag::RunBaseConstruct(ctx); }
DIFF_TEST(DiagonalSGRoof_Construct, 0x3d0ef0) { sgdiag::RunConstruct(ctx); }
DIFF_TEST(DiagonalSGRoof_Destruct, 0x3d2c50) { sgdiag::RunDestructors(ctx, false); }
DIFF_TEST(DiagonalSGRoof_Deleting, 0x3d4300) { sgdiag::RunDestructors(ctx, true); }
