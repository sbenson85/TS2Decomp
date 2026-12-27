// Differential tests for the hipped triangles' own slots (src/sg/RoofTriangles.slots.cpp, tTriangleHipped; lane 261126ad):
// slot 4 (the choice by the hip count), 17 (the count), 18 and 19 (the picks with one and two hips) of the four hipped
// classes, and the half-hipped and mansard spans (slot 16). As tests/sg_roof_triangles_slots.cpp: a 0x78-byte block of
// drawn bytes with the fields set (the cell size, often small so the spans' cap and halvings meet; the normal and its
// copy near the lean thresholds; the edge words' bits 0, 1 and 2; the count around 1 and 2), the vtable the logging one
// (tests/sg_roof_triangles_fixture.h, slots 3-19 with drawn results) or one of the class's three in the image (hipped,
// mansard, half-hipped: the original slots throughout). Each compares the result (a float by its bits), the block's
// bytes, every call in order and the reference count.
#include "difftest.h"
#include "sg/RoofTriangles.h"
#include "sg_roof_triangles_fixture.h"
#include "sg_roof_triangles_ours.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

using namespace roof_tri;

constexpr int kCases = 8000;

using EF = nTSSG::cEvenTriangleFirstGable;
using ES = nTSSG::cEvenTriangleSecondGable;
using OF = nTSSG::cOddTriangleFirstGable;
using OS = nTSSG::cOddTriangleSecondGable;

// Each hipped class's vtables: the hipped, the mansard and the half-hipped one.
template <class G> struct Tables;
template <> struct Tables<EF> { static constexpr uint32_t k[3] = {0xdc2774, 0xdc28c4, 0xdc2b34}; };
template <> struct Tables<ES> { static constexpr uint32_t k[3] = {0xdc27c8, 0xdc2918, 0xdc2b88}; };
template <> struct Tables<OF> { static constexpr uint32_t k[3] = {0xdc281c, 0xdc296c, 0xdc2bdc}; };
template <> struct Tables<OS> { static constexpr uint32_t k[3] = {0xdc2870, 0xdc29c0, 0xdc2c30}; };

struct Side {
    alignas(16) uint8_t block[0x78];
    uint64_t result;
    std::vector<Call> calls;
    int32_t refs;
};

uint32_t DrawFlagWord(std::mt19937 &rng)
{
    const uint32_t upper = rng() % 2 ? rng() & 0xffffff00u : 0;
    switch (rng() % 4) {
    case 0: return upper;
    case 1: return upper | 1u;
    default: return upper | (rng() & 0xffu);
    }
}

// Bits 0 (marked), 1 (hip) and 2 (covered) drawn, the rest clear or any.
uint32_t DrawEdgeWord(std::mt19937 &rng)
{
    const uint32_t bits = rng() & 7u;
    return rng() % 2 ? bits : (rng() & ~7u) | bits;
}

// A cell size: small (the spans' halvings and the mansard cap of 6 at 14 / 15), else the fixture's draw.
uint32_t DrawCellSize(std::mt19937 &rng) { return rng() % 2 ? rng() % 20 : DrawSize(rng); }

void Put(uint8_t *block, size_t at, const void *value, size_t size) { std::memcpy(block + at, value, size); }

template <class G> void FillHipped(std::mt19937 &rng, uint8_t *block)
{
    for (int k = 0; k < 0x78; ++k) block[k] = static_cast<uint8_t>(rng());
    void *owner = &gFace;
    Put(block, 8, &owner, 4);
    const int32_t flipped = rng() % 3 == 0 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 2);
    Put(block, 0xc, &flipped, 4);
    const uint32_t sizes[2] = {DrawCellSize(rng), DrawCellSize(rng)};
    Put(block, 0x10, sizes, 8);
    const float normal[2] = {DrawFacing(rng), DrawFacing(rng)};
    Put(block, offsetof(G, mNormal), normal, 8);
    const uint32_t texCoord = rng() % 2 ? rng() % 0x64 : rng();
    Put(block, offsetof(G, mTexCoord), &texCoord, 4);
    const uint8_t byte = static_cast<uint8_t>(rng() % 3 == 0 ? rng() : rng() % 2);
    Put(block, offsetof(G, mMirrored), &byte, 1);
    for (size_t e = 0; e < 3; ++e) {
        const uint32_t word = DrawEdgeWord(rng);
        Put(block, offsetof(G, mEdges) + 8 * e, &word, 4);
    }
    const int32_t count = DrawCount(rng);
    Put(block, offsetof(G, mCount), &count, 4);
    const float copy[3] = {DrawFacing(rng), DrawFacing(rng), DrawHeight(rng)};
    Put(block, offsetof(G, mNormalCopy), copy, 12);
}

// One slot body against its original: `call(s, self)` runs one side (s 0 the original) and returns its result. The
// vtable is the logging one half the time, else one of the class's own.
template <class G, class Fn> void RunSlot(difftest::Context &ctx, uint32_t seed, Fn call)
{
    std::mt19937 rng(seed);
    InstallFace();
    InstallGable();
    bool failed = false;
    for (int i = 0; i < kCases && !failed; ++i) {
        Side side[2];
        FillHipped<G>(rng, side[0].block);
        const bool real = rng() % 2 == 0;
        const void *vtable = real ? ctx.Original<const void *>(Tables<G>::k[rng() % 3]) : gGableVT;
        Put(side[0].block, 0, &vtable, 4);
        std::memcpy(side[1].block, side[0].block, sizeof side[0].block);
        gMarkedRet = DrawCount(rng);
        gRaisedRet = DrawCount(rng);
        gPairRet = DrawFlagWord(rng);
        gSpanRet = DrawHeight(rng);
        gHipsRet = DrawCount(rng);
        for (int s = 0; s < 2; ++s) {
            gCalls.clear();
            gFace.base.refs = 1;
            side[s].result = call(s, side[s].block);
            side[s].calls = gCalls;
            side[s].refs = gFace.base.refs;
        }
        ++ctx.cases;
        for (int s = 0; s < 2; ++s)
            for (Call &c : side[s].calls)
                if (c.self == side[s].block) c.self = nullptr;
        if (side[0].result != side[1].result || side[0].calls != side[1].calls || side[0].refs != side[1].refs ||
            std::memcmp(side[0].block, side[1].block, sizeof side[0].block) != 0) {
            int at = -1;
            for (int k = 0; k < 0x78 && at < 0; ++k)
                if (side[0].block[k] != side[1].block[k]) at = k;
            ctx.Fail("case %d: real vtable %d: result %llx / %llx, first byte differing +0x%x, calls %zu / %zu, "
                     "refs %d / %d",
                     i, real, static_cast<unsigned long long>(side[0].result),
                     static_cast<unsigned long long>(side[1].result), at, side[0].calls.size(), side[1].calls.size(),
                     side[0].refs, side[1].refs);
            failed = true;
        }
    }
}

// The hipped triangle on gable G's base, and our body behind its slot member `m` (called as the original is, on the
// block, so its calls to other slots go through the block's vtable).
template <class G> struct HippedOf;
template <class Base> struct HippedOf<nTSSG::tTriangleGable<Base>> {
    using type = nTSSG::tTriangleHipped<Base>;
};
template <class G> using Hipped = typename HippedOf<G>::type;
template <class Fn, class G, class M> Fn OurBody(M m) { return reinterpret_cast<Fn>(roofours::Body<Hipped<G>>(m)); }

template <class G, class M> void RunVoid(difftest::Context &ctx, uint32_t rva, uint32_t seed, M m)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fn[2] = {ctx.Original<Fn>(rva), OurBody<Fn, G>(m)};
    RunSlot<G>(ctx, seed, [&](int s, uint8_t *self) -> uint64_t {
        fn[s](self);
        return 0;
    });
}

template <class G> void RunCountHips(difftest::Context &ctx, uint32_t rva, uint32_t seed)
{
    using Fn = int32_t(__thiscall *)(void *);
    const Fn fn[2] = {ctx.Original<Fn>(rva), OurBody<Fn, G>(&Hipped<G>::CountHips)};
    RunSlot<G>(ctx, seed, [&](int s, uint8_t *self) -> uint64_t { return static_cast<uint32_t>(fn[s](self)); });
}

// A span, ours the slot 16 body of class T (each calls its span helper).
template <class G, class T> void RunSpan(difftest::Context &ctx, uint32_t rva, uint32_t seed)
{
    using Fn = float(__thiscall *)(void *);
    const Fn fn[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(roofours::Body<T>(&T::Span))};
    RunSlot<G>(ctx, seed, [&](int s, uint8_t *self) -> uint64_t { return Bits(fn[s](self)); });
}

} // namespace

// ---- slot 4: the choice by the hip count (one body for the whole family) ----
DIFF_TEST(RoofTriangle_Hipped_ChooseTexCoord, 0x413ef0)
{
    RunVoid<EF>(ctx, 0x413ef0, 0x52540301, &Hipped<EF>::ChooseTexCoord);
    RunVoid<ES>(ctx, 0x413ef0, 0x52540302, &Hipped<ES>::ChooseTexCoord);
    RunVoid<OF>(ctx, 0x413ef0, 0x52540303, &Hipped<OF>::ChooseTexCoord);
    RunVoid<OS>(ctx, 0x413ef0, 0x52540304, &Hipped<OS>::ChooseTexCoord);
}

// ---- slot 17: the hip count ----
DIFF_TEST(RoofTriangle_HippedA_CountHips, 0x414df0)
{
    RunCountHips<EF>(ctx, 0x414df0, 0x52540305);
}
DIFF_TEST(RoofTriangle_HippedB_CountHips, 0x414e20)
{
    RunCountHips<ES>(ctx, 0x414e20, 0x52540306);
    RunCountHips<OF>(ctx, 0x414e20, 0x52540307);
    RunCountHips<OS>(ctx, 0x414e20, 0x52540308);
}

// ---- slots 18 and 19: the picks with one and two hips ----
#define HIP_TEST(name, rva, G, member, seed)                                                                           \
    DIFF_TEST(RoofTriangle_##name, rva) { RunVoid<G>(ctx, rva, seed, &Hipped<G>::member); }
HIP_TEST(EvenFirstHipped_ChooseOneHip, 0x414eb0, EF, ChooseOneHip, 0x52540310)
HIP_TEST(EvenSecondHipped_ChooseOneHip, 0x415100, ES, ChooseOneHip, 0x52540311)
HIP_TEST(OddFirstHipped_ChooseOneHip, 0x4152d0, OF, ChooseOneHip, 0x52540312)
HIP_TEST(OddSecondHipped_ChooseOneHip, 0x415500, OS, ChooseOneHip, 0x52540313)
HIP_TEST(EvenFirstHipped_ChooseTwoHips, 0x415710, EF, ChooseTwoHips, 0x52540314)
HIP_TEST(EvenSecondHipped_ChooseTwoHips, 0x4157f0, ES, ChooseTwoHips, 0x52540315)
HIP_TEST(OddFirstHipped_ChooseTwoHips, 0x4158d0, OF, ChooseTwoHips, 0x52540316)
HIP_TEST(OddSecondHipped_ChooseTwoHips, 0x4159b0, OS, ChooseTwoHips, 0x52540317)
#undef HIP_TEST

// ---- slot 16: the half-hipped and mansard spans ----
DIFF_TEST(RoofTriangle_HalfHippedSpan, 0x414690)
{
    RunSpan<EF, nTSSG::cEvenTriangleFirstHalfHipped>(ctx, 0x414690, 0x52540320);
    RunSpan<OS, nTSSG::cOddTriangleSecondHalfHipped>(ctx, 0x414690, 0x52540321);
}
DIFF_TEST(RoofTriangle_MansardSpan, 0x414720)
{
    RunSpan<EF, nTSSG::cEvenTriangleFirstMansard>(ctx, 0x414720, 0x52540322);
    RunSpan<OS, nTSSG::cOddTriangleSecondMansard>(ctx, 0x414720, 0x52540323);
}
