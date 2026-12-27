// Differential tests for the gables' own slots (src/sg/RoofTriangles.slots.cpp, row LT3i part 2): every slot body of the
// four gables and the half gables' span, on a 0x78-byte block of drawn bytes with the fields set (the cell size, the
// normal and its copy near the facing thresholds, the edge words' bits 0 and 2, the count). The vtable is the logging
// one (tests/sg_roof_triangles_fixture.h: the slots' calls to one another, with drawn results) or one of the family's
// own in the image (the original slots throughout). Each compares the result (a bool by its byte, a float by its
// bits), the block's bytes, every call in order with its arguments and the reference count.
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

constexpr int kCases = 6000;

// The family's vtables by layout: layout A (cEvenTriangleFirstGable and its half), layout B (the other six).
const uint32_t kLayoutA[] = {0xdc25f4, 0xdc2a14};
const uint32_t kLayoutB[] = {0xdc265c, 0xdc26c4, 0xdc272c, 0xdc2a5c, 0xdc2aa4, 0xdc2aec};

struct Draw {
    float x, y, z;
    int32_t marked, raised;
    uint32_t both; // a word whose low byte is the flag
    uint32_t corner;
    uint32_t mirrored;
};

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

uint32_t DrawEdgeWord(std::mt19937 &rng)
{
    const uint32_t bits = (rng() % 2 ? 1u : 0u) | (rng() % 2 ? 4u : 0u);
    return rng() % 2 ? bits : (rng() & ~5u) | bits;
}

void Put(uint8_t *block, size_t at, const void *value, size_t size) { std::memcpy(block + at, value, size); }

// The fields of a gable laid out as G is.
template <class G> void FillGable(std::mt19937 &rng, uint8_t *block)
{
    for (int k = 0; k < 0x78; ++k) block[k] = static_cast<uint8_t>(rng());
    void *owner = &gFace;
    Put(block, 8, &owner, 4);
    const int32_t flipped = rng() % 3 == 0 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 2);
    Put(block, 0xc, &flipped, 4);
    const uint32_t sizes[2] = {DrawSize(rng), DrawSize(rng)};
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

Draw DrawArgs(std::mt19937 &rng)
{
    Draw d{};
    d.x = rng() % 2 ? DrawFacing(rng) : DrawHeight(rng);
    d.y = rng() % 2 ? DrawFacing(rng) : DrawHeight(rng);
    d.z = DrawHeight(rng);
    d.marked = DrawCount(rng);
    d.raised = DrawCount(rng);
    d.both = DrawFlagWord(rng);
    d.corner = rng() % 4 == 0 ? rng() : rng() % 16;
    d.mirrored = DrawFlagWord(rng);
    return d;
}

// One slot body against its original: `call(s, self, draw)` runs one side (s 0 the original) and returns its result.
// The vtable is the logging one half the time, else one of `vtables`.
template <class G, class Call_, size_t N>
void RunSlot(difftest::Context &ctx, uint32_t seed, const uint32_t (&vtables)[N], Call_ call)
{
    std::mt19937 rng(seed);
    InstallFace();
    InstallGable();
    bool failed = false;
    for (int i = 0; i < kCases && !failed; ++i) {
        Side side[2];
        FillGable<G>(rng, side[0].block);
        const bool real = rng() % 2 == 0;
        const void *vtable = real ? ctx.Original<const void *>(vtables[rng() % N]) : gGableVT;
        Put(side[0].block, 0, &vtable, 4);
        std::memcpy(side[1].block, side[0].block, sizeof side[0].block);
        gMarkedRet = DrawCount(rng);
        gRaisedRet = DrawCount(rng);
        gPairRet = DrawFlagWord(rng);
        gSpanRet = DrawHeight(rng);
        const Draw d = DrawArgs(rng);
        for (int s = 0; s < 2; ++s) {
            gCalls.clear();
            gFace.base.refs = 1;
            side[s].result = call(s, side[s].block, d);
            side[s].calls = gCalls;
            side[s].refs = gFace.base.refs;
        }
        ++ctx.cases;
        // The receivers: the blocks differ per side, so a call on the block is compared as null.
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

template <class G> constexpr bool kLayoutAOf = sizeof(G) == 0x68;

// Our body behind slot member `m` of G, called as the original is (on the block, so its calls to other slots go
// through the block's vtable).
template <class Fn, class G, class M> Fn OurBody(M m) { return reinterpret_cast<Fn>(roofours::Body<G>(m)); }

template <class G, class Call_> void RunByLayout(difftest::Context &ctx, uint32_t seed, Call_ call)
{
    if constexpr (kLayoutAOf<G>)
        RunSlot<G>(ctx, seed, kLayoutA, call);
    else
        RunSlot<G>(ctx, seed, kLayoutB, call);
}

// The calls by kind, the slot's member on our side.
template <class G, class M> void RunVoid(difftest::Context &ctx, uint32_t rva, uint32_t seed, M m)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fn[2] = {ctx.Original<Fn>(rva), OurBody<Fn, G>(m)};
    RunByLayout<G>(ctx, seed, [&](int s, uint8_t *self, const Draw &) -> uint64_t {
        fn[s](self);
        return 0;
    });
}

template <class G, class M> void RunCount(difftest::Context &ctx, uint32_t rva, uint32_t seed, M m)
{
    using Fn = int32_t(__thiscall *)(void *);
    const Fn fn[2] = {ctx.Original<Fn>(rva), OurBody<Fn, G>(m)};
    RunByLayout<G>(ctx, seed, [&](int s, uint8_t *self, const Draw &) -> uint64_t {
        return static_cast<uint32_t>(fn[s](self));
    });
}

template <class G> void RunFlag(difftest::Context &ctx, uint32_t rva, uint32_t seed)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn fn[2] = {ctx.Original<Fn>(rva), OurBody<Fn, G>(&G::PairRaised)};
    RunByLayout<G>(ctx, seed, [&](int s, uint8_t *self, const Draw &) -> uint64_t {
        return fn[s](self) & 0xffu; // the result is the low byte
    });
}

template <class G> void RunNormal(difftest::Context &ctx, uint32_t rva, uint32_t seed)
{
    using Fn = void(__thiscall *)(void *, float, float, float);
    const Fn fn[2] = {ctx.Original<Fn>(rva), OurBody<Fn, G>(&G::SetNormalCopy)};
    RunByLayout<G>(ctx, seed, [&](int s, uint8_t *self, const Draw &d) -> uint64_t {
        fn[s](self, d.x, d.y, d.z);
        return 0;
    });
}

// The flag argument is a byte passed in a full stack word: both sides get the drawn word.
template <class G, class M> void RunPick(difftest::Context &ctx, uint32_t rva, uint32_t seed, M m)
{
    using Fn = void(__thiscall *)(void *, int32_t, int32_t, uint32_t);
    const Fn fn[2] = {ctx.Original<Fn>(rva), OurBody<Fn, G>(m)};
    RunByLayout<G>(ctx, seed, [&](int s, uint8_t *self, const Draw &d) -> uint64_t {
        fn[s](self, d.marked, d.raised, d.both);
        return 0;
    });
}

// The spans (any layout: they read the cell size only), ours the slot 16 body of class T (each calls its span
// helper). The float comes back in st0, compared by its bits.
template <class G, class T, size_t N>
void RunSpan(difftest::Context &ctx, uint32_t rva, uint32_t seed, const uint32_t (&vtables)[N])
{
    using Fn = float(__thiscall *)(void *);
    const Fn fn[2] = {ctx.Original<Fn>(rva), OurBody<Fn, T>(&T::Span)};
    RunSlot<G>(ctx, seed, vtables, [&](int s, uint8_t *self, const Draw &) -> uint64_t { return Bits(fn[s](self)); });
}

using EF = nTSSG::cEvenTriangleFirstGable;
using ES = nTSSG::cEvenTriangleSecondGable;
using OF = nTSSG::cOddTriangleFirstGable;
using OS = nTSSG::cOddTriangleSecondGable;

} // namespace

// ---- slot 2: the texture coordinates ----
DIFF_TEST(RoofTriangle_EvenFirstGable_AddTexCoords, 0x413b20)
{
    RunVoid<EF>(ctx, 0x413b20, 0x52540101, &EF::AddTexCoordIndices);
}
DIFF_TEST(RoofTriangle_EvenSecondGable_AddTexCoords, 0x413be0)
{
    RunVoid<ES>(ctx, 0x413be0, 0x52540102, &ES::AddTexCoordIndices);
}
DIFF_TEST(RoofTriangle_OddFirstGable_AddTexCoords, 0x413ca0)
{
    RunVoid<OF>(ctx, 0x413ca0, 0x52540103, &OF::AddTexCoordIndices);
}
DIFF_TEST(RoofTriangle_OddSecondGable_AddTexCoords, 0x413d60)
{
    RunVoid<OS>(ctx, 0x413d60, 0x52540104, &OS::AddTexCoordIndices);
}

// ---- slot 3: the normal's copy ----
DIFF_TEST(RoofTriangle_GableA_SetNormalCopy, 0x414870)
{
    RunNormal<EF>(ctx, 0x414870, 0x52540105);
}
DIFF_TEST(RoofTriangle_GableB_SetNormalCopy, 0x414890)
{
    RunNormal<ES>(ctx, 0x414890, 0x52540106);
}

// ---- slot 4: the texture coordinate's choice (one body for both layouts) ----
DIFF_TEST(RoofTriangle_Gable_ChooseTexCoord, 0x413e30)
{
    RunVoid<EF>(ctx, 0x413e30, 0x52540107, &EF::ChooseTexCoord);
    RunVoid<ES>(ctx, 0x413e30, 0x52540108, &ES::ChooseTexCoord);
}

// ---- slots 5-8: the picks (each body under the first class whose vtable holds it) ----
#define PICK_TEST(name, rva, G, member, seed)                                                                          \
    DIFF_TEST(RoofTriangle_##name, rva) { RunPick<G>(ctx, rva, seed, &G::member); }
PICK_TEST(EvenFirstGable_PickXPositive, 0x4142f0, EF, PickXPositive, 0x52540110)
PICK_TEST(EvenFirstGable_PickXNegative, 0x413f20, EF, PickXNegative, 0x52540111)
PICK_TEST(EvenFirstGable_PickYPositive, 0x4144c0, EF, PickYPositive, 0x52540112)
PICK_TEST(EvenFirstGable_PickYNegative, 0x414160, EF, PickYNegative, 0x52540113)
PICK_TEST(EvenSecondGable_PickXPositive, 0x4143a0, ES, PickXPositive, 0x52540114)
PICK_TEST(EvenSecondGable_PickXNegative, 0x413f90, ES, PickXNegative, 0x52540115)
PICK_TEST(EvenSecondGable_PickYPositive, 0x4140b0, ES, PickYPositive, 0x52540116)
PICK_TEST(EvenSecondGable_PickYNegative, 0x414210, ES, PickYNegative, 0x52540117)
PICK_TEST(OddFirstGable_PickXPositive, 0x414410, OF, PickXPositive, 0x52540118)
PICK_TEST(OddFirstGable_PickXNegative, 0x414040, OF, PickXNegative, 0x52540119)
PICK_TEST(OddFirstGable_PickYPositive, 0x414530, OF, PickYPositive, 0x5254011a)
PICK_TEST(OddFirstGable_PickYNegative, 0x414280, OF, PickYNegative, 0x5254011b)
#undef PICK_TEST

// ---- slots 9-12: the corners ----
#define CORNERS_TEST(name, rva, G, member, seed)                                                                       \
    DIFF_TEST(RoofTriangle_##name, rva) { RunVoid<G>(ctx, rva, seed, &G::member); }
CORNERS_TEST(EvenFirstGable_AddCornersXNegative, 0x4148b0, EF, AddCornersXNegative, 0x52540120)
CORNERS_TEST(EvenFirstGable_AddCornersXPositive, 0x414bc0, EF, AddCornersXPositive, 0x52540121)
CORNERS_TEST(EvenFirstGable_AddCornersYNegative, 0x414a70, EF, AddCornersYNegative, 0x52540122)
CORNERS_TEST(EvenFirstGable_AddCornersYPositive, 0x414d10, EF, AddCornersYPositive, 0x52540123)
CORNERS_TEST(EvenSecondGable_AddCornersXNegative, 0x414920, ES, AddCornersXNegative, 0x52540124)
CORNERS_TEST(EvenSecondGable_AddCornersXPositive, 0x414c30, ES, AddCornersXPositive, 0x52540125)
CORNERS_TEST(EvenSecondGable_AddCornersYNegative, 0x414ae0, ES, AddCornersYNegative, 0x52540126)
CORNERS_TEST(EvenSecondGable_AddCornersYPositive, 0x414a00, ES, AddCornersYPositive, 0x52540127)
CORNERS_TEST(OddFirstGable_AddCornersXNegative, 0x414990, OF, AddCornersXNegative, 0x52540128)
CORNERS_TEST(OddFirstGable_AddCornersXPositive, 0x414ca0, OF, AddCornersXPositive, 0x52540129)
CORNERS_TEST(OddFirstGable_AddCornersYNegative, 0x414b50, OF, AddCornersYNegative, 0x5254012a)
CORNERS_TEST(OddFirstGable_AddCornersYPositive, 0x414d80, OF, AddCornersYPositive, 0x5254012b)
#undef CORNERS_TEST

// ---- slots 13-15: the edges' counts ----
DIFF_TEST(RoofTriangle_GableA_CountMarked, 0x414e50)
{
    RunCount<EF>(ctx, 0x414e50, 0x52540130, &EF::CountMarked);
}
DIFF_TEST(RoofTriangle_GableB_CountMarked, 0x414e80)
{
    RunCount<ES>(ctx, 0x414e80, 0x52540131, &ES::CountMarked);
}
DIFF_TEST(RoofTriangle_GableA_CountRaised, 0x414750)
{
    RunCount<EF>(ctx, 0x414750, 0x52540132, &EF::CountRaised);
}
DIFF_TEST(RoofTriangle_GableB_CountRaised, 0x414780)
{
    RunCount<ES>(ctx, 0x414780, 0x52540133, &ES::CountRaised);
}
DIFF_TEST(RoofTriangle_EvenFirstGable_PairRaised, 0x414810)
{
    RunFlag<EF>(ctx, 0x414810, 0x52540134);
}
DIFF_TEST(RoofTriangle_EvenSecondGable_PairRaised, 0x414830)
{
    RunFlag<ES>(ctx, 0x414830, 0x52540135);
}
DIFF_TEST(RoofTriangle_OddFirstGable_PairRaised, 0x414850)
{
    RunFlag<OF>(ctx, 0x414850, 0x52540136);
}

// ---- slot 16: the spans, and the corner mirror the corner slots call ----
DIFF_TEST(RoofTriangle_GableSpan, 0x4145f0)
{
    RunSpan<EF, EF>(ctx, 0x4145f0, 0x52540140, kLayoutA);
    RunSpan<ES, ES>(ctx, 0x4145f0, 0x52540141, kLayoutB);
}
DIFF_TEST(RoofTriangle_HalfGableSpan, 0x414640)
{
    RunSpan<EF, nTSSG::cEvenTriangleFirstHalfGable>(ctx, 0x414640, 0x52540142, kLayoutA);
    RunSpan<ES, nTSSG::cEvenTriangleSecondHalfGable>(ctx, 0x414640, 0x52540143, kLayoutB);
}
DIFF_TEST(RoofTriangle_MirrorCorner, 0x4147b0)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x4147b0);
    RunSlot<EF>(ctx, 0x52540144, kLayoutA, [&](int s, uint8_t *self, const Draw &d) -> uint64_t {
        if (s == 0) return orig(self, d.corner, d.mirrored);
        return reinterpret_cast<nTSSG::cRoofTriangle *>(self)->MirrorCorner(d.corner, static_cast<uint8_t>(d.mirrored));
    });
}
