// Differential tests for nTSSG::cLotSkirt's small members (lane 261112s, row LT1a4; src/sg/cLotSkirtFace.cpp): the
// cILotSkirt face's accessors (slots 3, 7-10, 12-15, hooked at their bodies with the face (+8) as `this`), the message
// target's DoMessage 0x2fad20 (+0xc) and UpdateLotOrigin 0x2f7680.
//
// Each test runs the original and ours on the same random 0x13c-byte skirt block (with a 0x10-byte pad) and compares
// the whole block, the outs (sentinel-filled cells, or cells inside the block itself so the order of reads and writes
// shows) and the hand objects' event logs. The hand objects are vtables of __fastcall functions; the callees they stand
// for write only what the real ones do (the lot's size and position slots both of their 4-byte outs).
// ConfigureOceanReflection 0x2f7740 (verified) is stood in on both sides.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "sg/cLotSkirt.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <random>
#include <vector>

namespace lotskirtface_test {

using namespace svcfx;
using nTSSG::cLotSkirt;
using nTSSG::cLotSkirtFace;
using nTSSG::cLotSkirtTarget;

constexpr uint32_t evSlot = 0x7a570000u, evConfigure = 0x7a570100u, evQuery = 0x7a570200u, evType = 0x7a570300u,
                   evData = 0x7a570400u, evRelease = 0x7a570500u, evView = 0x7a570600u, evLot = 0x7a570700u,
                   evSizes = 0x7a570800u, evHeight = 0x7a570900u;

const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff800123u, 0x7fbfffffu, 0xff800000u,
                             0x7f800000u, 0x80000000u, 0x00000000u, 0x00000001u, 0x80000001u, 0x7f7fffffu,
                             0xff7fffffu, 0x00800000u, 0x7fe00000u, 0xffe00000u, 0x4f000000u, 0xcf000000u};

uint32_t Word(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
float AsFloat(uint32_t w)
{
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

// A float word: a special value, a small float, an integer-valued one, or any bits.
uint32_t DrawFloat(std::mt19937 &gen)
{
    const uint32_t d = gen() % 8;
    if (d < 2) return kSpecial[gen() % std::size(kSpecial)];
    if (d < 5) return Word(float(int32_t(gen() % 257) - 128) / 4.0f);
    if (d < 7) return Word(float(int32_t(gen() % 129) - 64));
    return uint32_t(gen());
}

// An integer word: small, near the extremes, mid-sized, or any.
uint32_t DrawInt(std::mt19937 &gen)
{
    const uint32_t d = gen() % 8;
    if (d < 4) return uint32_t(int32_t(gen() % 129) - 64);
    if (d < 5) return 0x80000000u + gen() % 4;
    if (d < 6) return 0x7fffffffu - gen() % 4;
    if (d < 7) return uint32_t(int32_t(gen() % 0x2000000) - 0x1000000);
    return uint32_t(gen());
}

// An orientation word: 0-3 mostly, else past 3 or negative.
uint32_t DrawOrientation(std::mt19937 &gen)
{
    const uint32_t d = gen() % 12;
    if (d < 10) return d % 4;
    return d == 10 ? 4 + gen() % 300 : 0x80000000u | uint32_t(gen());
}

alignas(16) uint8_t gSkirt[0x13c + 0x10];
void Put(uint32_t offset, uint32_t value) { std::memcpy(gSkirt + offset, &value, 4); }
uint32_t Get(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gSkirt + offset, 4);
    return v;
}
void *Face() { return gSkirt + 8; }
cLotSkirtFace *OurFace() { return reinterpret_cast<cLotSkirtFace *>(gSkirt + 8); }

// Cells for outs that lie outside the block (sentinel-filled), and a heights buffer.
alignas(16) uint32_t gCells[16];
alignas(16) uint32_t gHeights[32];

void Fill(std::mt19937 &gen)
{
    for (uint32_t i = 0; i < 0x13c; i += 4) Put(i, uint32_t(gen()));
    std::memset(gSkirt + 0x13c, 0x5e, 0x10);
    for (uint32_t &c : gCells) c = 0x5e5e5e00u | (gen() & 0xff);
    for (uint32_t &h : gHeights) h = DrawFloat(gen);
}

void Begin()
{
    ResetAll();
    gEv.clear();
}

// The whole block, the cells and the heights (no pointer words differ between the sides: the tests point only at their
// own static objects).
void Capture(Blob &b)
{
    b.push_back(0xeeeeu);
    for (uint32_t i = 0; i < sizeof gSkirt; i += 4) b.push_back(Get(i));
    for (uint32_t c : gCells) b.push_back(c);
    for (uint32_t h : gHeights) b.push_back(h);
}

void Check(difftest::Context &ctx, const char *what, std::initializer_list<unsigned> counts)
{
    std::fprintf(stderr, "%s reached:", what);
    for (unsigned n : counts) std::fprintf(stderr, " %u", n);
    std::fprintf(stderr, "\n");
    for (unsigned n : counts)
        if (n < 40) return ctx.Fail("%s: a path was reached only %u times (see the counts above)", what, n);
}

// Snapshot, run both sides, compare. `run(side)` returns the result words to log first.
template <class Run> bool Both(difftest::Context &ctx, const char *what, uint32_t seed, Run &&run)
{
    std::vector<uint8_t> skirt(gSkirt, gSkirt + sizeof gSkirt);
    uint32_t cells[std::size(gCells)], heights[std::size(gHeights)];
    std::memcpy(cells, gCells, sizeof cells);
    std::memcpy(heights, gHeights, sizeof heights);
    Blob outcome[2];
    for (int side = 0; side < 2; ++side) {
        std::memcpy(gSkirt, skirt.data(), sizeof gSkirt);
        std::memcpy(gCells, cells, sizeof cells);
        std::memcpy(gHeights, heights, sizeof heights);
        Begin();
        ctx.Mark(side ? "ours" : "original");
        const uint32_t result = run(side);
        outcome[side] = gEv;
        outcome[side].push_back(0xdddd);
        outcome[side].push_back(result);
        Capture(outcome[side]);
    }
    return Same(ctx, outcome[0], outcome[1], what, seed);
}

// ---- MarkReady 0x2fb500 ----
DIFF_TEST(LotSkirt_MarkReady, 0x2fb500)
{
    using Fn = bool(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2fb500);
    unsigned wasSet = 0, wasClear = 0;
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fb500u);
        Fill(gen);
        if (gen() % 2) gSkirt[0x10] = 0;
        (gSkirt[0x10] ? wasSet : wasClear) += 1;
        if (!Both(ctx, "mark ready", seed, [&](int side) {
                return uint32_t(side == 0 ? original(Face()) : OurFace()->MarkReady());
            }))
            return;
    }
    Check(ctx, "mark ready", {wasSet, wasClear});
}

// ---- SetShown 0x2fbf60: the face's slots 16, 5 and 6 ----
void *gFaceTableA[20], *gFaceTableB[20];
uint32_t gSwapMode; // bit 0: slot 16 swaps the face's vtable; bit 1: slot 16 flips the shown byte

template <uint32_t Tag> void __fastcall FaceSlot(void *self, void *)
{
    Ev(evSlot | Tag), Ev(self == Face()), Ev(gSkirt[0x11]);
    if (Tag != 16) return;
    if (gSwapMode & 1) Put(8, P(gFaceTableB));
    if (gSwapMode & 2) gSkirt[0x11] ^= 1;
}

DIFF_TEST(LotSkirt_SetShown, 0x2fbf60)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x2fbf60);
    gFaceTableA[16] = reinterpret_cast<void *>(&FaceSlot<16>);
    gFaceTableA[5] = reinterpret_cast<void *>(&FaceSlot<5>);
    gFaceTableA[6] = reinterpret_cast<void *>(&FaceSlot<6>);
    gFaceTableB[5] = reinterpret_cast<void *>(&FaceSlot<0x105>);
    gFaceTableB[6] = reinterpret_cast<void *>(&FaceSlot<0x106>);
    unsigned same = 0, shownN = 0, hidden = 0, swapped = 0, flipped = 0, wide = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fbf60u);
        Fill(gen);
        Put(8, P(gFaceTableA));
        const uint32_t pick = gen() % 4;
        const uint8_t old = pick == 0 ? 0 : pick == 1 ? 1 : uint8_t(gen());
        gSkirt[0x11] = old;
        const uint32_t d = gen() % 4;
        const uint8_t shown = d == 0 ? old : d == 1 ? 0 : d == 2 ? 1 : uint8_t(gen());
        // The high bytes any: the body reads the low byte only.
        const uint32_t argument = (uint32_t(gen()) & 0xffffff00u) | shown;
        gSwapMode = gen() % 4;
        if (!Both(ctx, "set shown", seed, [&](int side) {
                if (side == 0)
                    original(Face(), argument);
                else
                    OurFace()->SetShown(shown);
                return 0u;
            }))
            return;
        if (shown == old) {
            ++same;
        } else if (shown) {
            ++shownN;
            swapped += (gSwapMode & 1) != 0;
            flipped += (gSwapMode & 2) != 0;
            wide += shown > 1;
        } else {
            ++hidden;
        }
    }
    Check(ctx, "set shown", {same, shownN, hidden, swapped, flipped, wide});
}

// An out cell: one of the sentinel cells, or a word of the block itself (`offsets`).
uint32_t *PickOut(std::mt19937 &gen, std::initializer_list<uint32_t> offsets, unsigned &aliased)
{
    if (gen() % 3) return &gCells[gen() % std::size(gCells)];
    ++aliased;
    const uint32_t k = gen() % uint32_t(offsets.size());
    return reinterpret_cast<uint32_t *>(gSkirt + offsets.begin()[k]);
}

// ---- GetWorldOrigin 0x2fb2d0 ----
DIFF_TEST(LotSkirt_GetWorldOrigin, 0x2fb2d0)
{
    using Fn = void(__thiscall *)(void *, int32_t *, int32_t *);
    const Fn original = ctx.Original<Fn>(0x2fb2d0);
    unsigned plain = 0, aliased = 0, same = 0, overflow = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fb2d0u);
        Fill(gen);
        Put(0xfc, DrawInt(gen)), Put(0x100, DrawInt(gen));
        unsigned a = 0;
        int32_t *x = reinterpret_cast<int32_t *>(PickOut(gen, {0xfc, 0x100}, a));
        int32_t *z = gen() % 8 == 0 ? x : reinterpret_cast<int32_t *>(PickOut(gen, {0xfc, 0x100}, a));
        same += x == z, aliased += a != 0, plain += a == 0;
        const float big = 2147483648.0f;
        const float fx = float(int32_t(Get(0xfc))) * 10.0f;
        overflow += !(fx < big && fx >= -big);
        if (!Both(ctx, "world origin", seed, [&](int side) {
                if (side == 0)
                    original(Face(), x, z);
                else
                    OurFace()->GetWorldOrigin(x, z);
                return 0u;
            }))
            return;
    }
    Check(ctx, "world origin", {plain, aliased, same, overflow});
}

// ---- GetHeights 0x2faf40 ----
DIFF_TEST(LotSkirt_GetHeights, 0x2faf40)
{
    using Fn = void(__thiscall *)(void *, float **, int32_t *, int32_t *);
    const Fn original = ctx.Original<Fn>(0x2faf40);
    unsigned plain = 0, aliased = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2faf40u);
        Fill(gen);
        for (uint32_t o = 0xfc; o <= 0x108; o += 4) Put(o, DrawInt(gen));
        unsigned a = 0;
        const auto pick = [&] { return PickOut(gen, {0xfc, 0x100, 0x104, 0x108, 0x10c}, a); };
        float **heights = reinterpret_cast<float **>(pick());
        int32_t *width = reinterpret_cast<int32_t *>(pick());
        int32_t *depth = reinterpret_cast<int32_t *>(pick());
        aliased += a != 0, plain += a == 0;
        if (!Both(ctx, "heights", seed, [&](int side) {
                if (side == 0)
                    original(Face(), heights, width, depth);
                else
                    OurFace()->GetHeights(heights, width, depth);
                return 0u;
            }))
            return;
    }
    Check(ctx, "heights", {plain, aliased});
}

// ---- LeavesLot 0x2fbaf0 ----
DIFF_TEST(LotSkirt_LeavesLot, 0x2fbaf0)
{
    using Fn = bool(__thiscall *)(void *, const float *);
    const Fn original = ctx.Original<Fn>(0x2fbaf0);
    unsigned byCondition[4] = {}, inside = 0, nan = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fbaf0u);
        Fill(gen);
        Put(0xd8, DrawInt(gen)), Put(0xdc, DrawInt(gen));
        // Mostly inside-ish rectangles, so each condition is the first to hold now and then.
        for (uint32_t k = 0; k < 4; ++k)
            gCells[k] = gen() % 3 ? Word(float(int32_t(gen() % 80) - 8)) : DrawFloat(gen);
        if (gen() % 4 == 0) {
            const float w = float(int32_t(Get(0xd8))), d = float(int32_t(Get(0xdc)));
            gCells[1] = Word(gen() % 2 ? w : w + 1.0f), gCells[3] = Word(gen() % 2 ? d : d + 1.0f);
        }
        const float *rect = reinterpret_cast<const float *>(gCells);
        const float w = float(int32_t(Get(0xd8))), d = float(int32_t(Get(0xdc)));
        if (0.0f > rect[0])
            ++byCondition[0];
        else if (rect[1] > w)
            ++byCondition[1];
        else if (rect[3] > d)
            ++byCondition[2];
        else if (0.0f > rect[2])
            ++byCondition[3];
        else
            ++inside;
        for (uint32_t k = 0; k < 4; ++k) nan += rect[k] != rect[k];
        if (!Both(ctx, "leaves lot", seed, [&](int side) {
                return uint32_t(side == 0 ? original(Face(), rect) : OurFace()->LeavesLot(rect));
            }))
            return;
    }
    Check(ctx, "leaves lot", {byCondition[0], byCondition[1], byCondition[2], byCondition[3], inside, nan});
}

// ---- GetHeightRange 0x2faf80 ----
DIFF_TEST(LotSkirt_GetHeightRange, 0x2faf80)
{
    using Fn = void(__thiscall *)(void *, float *, float *);
    const Fn original = ctx.Original<Fn>(0x2faf80);
    unsigned empty = 0, some = 0, ragged = 0, intoHeights = 0, same = 0, nan = 0, endOver = 0, zeros = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2faf80u);
        Fill(gen);
        const uint32_t start = gen() % 8, count = gen() % 5 == 0 ? 0 : 1 + gen() % 20;
        const uint32_t extra = gen() % 3 == 0 ? 1 + gen() % 3 : 0; // a byte length not a multiple of 4
        const uint32_t begin = P(&gHeights[start]);
        Put(0x10c, begin), Put(0x110, begin + 4 * count + extra);
        (count ? some : empty) += 1, ragged += extra != 0;
        if (count && gen() % 4 == 0) { // only signed zeros and ones: equal values decide which bits are kept
            ++zeros;
            for (uint32_t k = 0; k < count; ++k)
                gHeights[start + k] = gen() % 3 ? (gen() % 2 ? 0x80000000u : 0u) : (gen() % 2 ? 0xbf800000u : 0x3f800000u);
        }
        for (uint32_t k = 0; k < count; ++k) nan += AsFloat(gHeights[start + k]) != AsFloat(gHeights[start + k]);
        float *lo, *hi;
        const auto pick = [&]() -> float * {
            if (gen() % 4) return reinterpret_cast<float *>(&gCells[gen() % std::size(gCells)]);
            ++intoHeights;
            return reinterpret_cast<float *>(&gHeights[start + gen() % (count + 1)]);
        };
        lo = pick(), hi = gen() % 8 == 0 ? lo : pick();
        same += lo == hi;
        // `lowest` over the vector's end word, with heights that put it back (the count is re-read each step): FLT_MAX
        // there makes the count huge until the first height (the end's own bits, a tiny positive float) is stored back;
        // the rest stay above it. (An out over the begin word can't be tested: the outs' first stores precede the begin's
        // read, and FLT_MAX / -FLT_MAX there is no address.)
        const uint32_t end = Get(0x110);
        if (count >= 2 && end < 0x3e000000u && gen() % 3 == 0) {
            lo = reinterpret_cast<float *>(gSkirt + 0x110), hi = reinterpret_cast<float *>(&gCells[3]);
            gHeights[start] = end;
            for (uint32_t k = 1; k < count; ++k) gHeights[start + k] = Word(float(1 + gen() % 64) / 4.0f);
            ++endOver;
        }
        if (!Both(ctx, "height range", seed, [&](int side) {
                if (side == 0)
                    original(Face(), lo, hi);
                else
                    OurFace()->GetHeightRange(lo, hi);
                return 0u;
            }))
            return;
    }
    Check(ctx, "height range", {empty, some, ragged, intoHeights, same, nan, endOver, zeros});
}

// ---- GetSkirtRect 0x2faf20 ----
DIFF_TEST(LotSkirt_GetSkirtRect, 0x2faf20)
{
    using Fn = uint8_t(__thiscall *)(void *, int32_t *);
    const Fn original = ctx.Original<Fn>(0x2faf20);
    unsigned notReady = 0, ready = 0, overReady = 0, overSource = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2faf20u);
        Fill(gen);
        const uint32_t d = gen() % 3;
        gSkirt[0x10] = d == 0 ? 0 : d == 1 ? 1 : uint8_t(gen());
        int32_t *out = reinterpret_cast<int32_t *>(&gCells[gen() % 12]);
        const uint32_t where = gen() % 6;
        if (where == 0) out = reinterpret_cast<int32_t *>(gSkirt + 0x10 - 4 * (gen() % 4)), overReady += gSkirt[0x10] != 0;
        if (where == 1) out = reinterpret_cast<int32_t *>(gSkirt + 0x34 + 4 * (int32_t(gen() % 7) - 3)), ++overSource;
        (gSkirt[0x10] ? ready : notReady) += 1;
        if (!Both(ctx, "skirt rect", seed, [&](int side) {
                return uint32_t(side == 0 ? original(Face(), out) : OurFace()->GetSkirtRect(out));
            }))
            return;
    }
    Check(ctx, "skirt rect", {notReady, ready, overReady, overSource});
}

// ---- LotToWorldTile 0x2fc310 ----
alignas(8) uint32_t gTerrainWords[2]; // the lot terrain's stand-in: a vtable and a word

DIFF_TEST(LotSkirt_LotToWorldTile, 0x2fc310)
{
    using Fn = void(__thiscall *)(void *, int32_t, int32_t, int32_t *, int32_t *);
    const Fn original = ctx.Original<Fn>(0x2fc310);
    unsigned byOrientation[5] = {}, noTerrain = 0, same = 0, aliased = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fc310u);
        Fill(gen);
        const bool terrain = gen() % 6 != 0;
        Put(0xe4, terrain ? P(gTerrainWords) : 0);
        Put(0x118, DrawOrientation(gen));
        Put(0x11c, DrawInt(gen)), Put(0x120, DrawInt(gen));
        const int32_t x = int32_t(DrawInt(gen)), z = int32_t(DrawInt(gen));
        unsigned a = 0;
        int32_t *wx = reinterpret_cast<int32_t *>(PickOut(gen, {0x118, 0x11c, 0x120, 0xe4}, a));
        int32_t *wz = gen() % 8 == 0 ? wx : reinterpret_cast<int32_t *>(PickOut(gen, {0x118, 0x11c, 0x120}, a));
        same += wx == wz, aliased += a != 0;
        if (!terrain)
            ++noTerrain;
        else
            ++byOrientation[Get(0x118) < 4 ? Get(0x118) : 4];
        if (!Both(ctx, "lot to world tile", seed, [&](int side) {
                if (side == 0)
                    original(Face(), x, z, wx, wz);
                else
                    OurFace()->LotToWorldTile(x, z, wx, wz);
                return 0u;
            }))
            return;
    }
    Check(ctx, "lot to world tile", {byOrientation[0], byOrientation[1], byOrientation[2], byOrientation[3],
                                     byOrientation[4], noTerrain, same, aliased});
}

// ---- WorldToLot 0x2fc3a0: the lot terrain's slot 16 (x87) ----
struct HandTerrain {
    void **vt;
};
HandTerrain gLotTerrain;
void *gTerrainTable[20];
uint32_t gLevel;
float *gPoint;
bool gTouchHeight;

float __fastcall TerrainLevel(HandTerrain *self, void *)
{
    Ev(evHeight), Ev(self == &gLotTerrain);
    if (gTouchHeight) gPoint[2] = AsFloat(Word(gPoint[2]) ^ 0x00400001u);
    return AsFloat(gLevel);
}

DIFF_TEST(LotSkirt_WorldToLot, 0x2fc3a0)
{
    using Fn = void(__thiscall *)(void *, float *);
    const Fn original = ctx.Original<Fn>(0x2fc3a0);
    gLotTerrain.vt = gTerrainTable;
    gTerrainTable[16] = reinterpret_cast<void *>(&TerrainLevel);
    unsigned byOrientation[5] = {}, noTerrain = 0, touched = 0, inBlock = 0, nanLevel = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fc3a0u);
        Fill(gen);
        const bool terrain = gen() % 6 != 0;
        Put(0xe4, terrain ? P(&gLotTerrain) : 0);
        Put(0x118, DrawOrientation(gen));
        Put(0x11c, DrawInt(gen)), Put(0x120, DrawInt(gen));
        gLevel = DrawFloat(gen);
        gTouchHeight = gen() % 5 == 0;
        float *point = reinterpret_cast<float *>(&gCells[gen() % 13]);
        if (gen() % 6 == 0) point = reinterpret_cast<float *>(gSkirt + 0x11c), ++inBlock;
        for (uint32_t k = 0; k < 3; ++k) {
            const uint32_t w = DrawFloat(gen);
            std::memcpy(point + k, &w, 4);
        }
        gPoint = point;
        if (!terrain) {
            ++noTerrain;
        } else {
            ++byOrientation[Get(0x118) < 4 ? Get(0x118) : 4];
            touched += gTouchHeight;
            nanLevel += AsFloat(gLevel) != AsFloat(gLevel);
        }
        if (!Both(ctx, "world to lot", seed, [&](int side) {
                if (side == 0)
                    original(Face(), point);
                else
                    OurFace()->WorldToLot(point);
                return 0u;
            }))
            return;
    }
    Check(ctx, "world to lot", {byOrientation[0], byOrientation[1], byOrientation[2], byOrientation[3],
                                byOrientation[4], noTerrain, touched, inBlock, nanLevel});
}

// ---- DoMessage 0x2fad20: the message's face 0x65297976, its type (slot 4), slot 13 and Release ----
struct HandMessage {
    void **vt;
    uint32_t tag;
};
HandMessage gMessage, gStandard, gOther;
void *gMessageTable[20];
struct MessageWorld {
    uint32_t queryResult;   // the QI's return (any word; the body tests al)
    uint32_t queryWrites;   // 0 leaves the reference, 1 the standard, 2 the other
    uint32_t type;          // slot 4's
    uint32_t typeRewrites;  // 0 none, 1 the reference to null, 2 to the other
    uint32_t data;          // slot 13's (any word)
} gM;
void **gRefOut;
unsigned gConfigured;

uint32_t __fastcall MessageQuery(HandMessage *self, void *, uint32_t iid, void **out)
{
    Ev(evQuery), Ev(self->tag), Ev(iid), Ev(P(*out));
    gRefOut = out;
    if (gM.queryWrites) *out = gM.queryWrites == 1 ? &gStandard : &gOther;
    return gM.queryResult;
}
uint32_t __fastcall MessageType(HandMessage *self, void *)
{
    Ev(evType), Ev(self->tag);
    if (gM.typeRewrites) *gRefOut = gM.typeRewrites == 1 ? nullptr : &gOther;
    return gM.type;
}
uint32_t __fastcall MessageData(HandMessage *self, void *) { return Ev(evData), Ev(self->tag), gM.data; }
uint32_t __fastcall MessageRelease(HandMessage *self, void *) { return Ev(evRelease), Ev(self->tag), 0x1234u; }
void __fastcall StandConfigure(void *self, void *) { Ev(evConfigure), Ev(self == gSkirt), ++gConfigured; }

DIFF_TEST(LotSkirt_DoMessage, 0x2fad20)
{
    shape::StandIn configure(0x2f7740, &cLotSkirt::ConfigureOceanReflection, &StandConfigure);
    using Fn = bool(__thiscall *)(void *, void *);
    const Fn original = ctx.Original<Fn>(0x2fad20);
    gMessageTable[0] = reinterpret_cast<void *>(&MessageQuery);
    gMessageTable[2] = reinterpret_cast<void *>(&MessageRelease);
    gMessageTable[4] = reinterpret_cast<void *>(&MessageType);
    gMessageTable[13] = reinterpret_cast<void *>(&MessageData);
    gMessage = {gMessageTable, 1}, gStandard = {gMessageTable, 2}, gOther = {gMessageTable, 3};
    unsigned none = 0, refused = 0, refusedHeld = 0, otherType = 0, nulled = 0, noData = 0, configured = 0,
             rewritten = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fad20u);
        Fill(gen);
        const bool null = gen() % 10 == 0;
        const bool accepts = gen() % 5 != 0;
        gM.queryResult = (uint32_t(gen()) & 0xffffff00u) | (accepts ? 1 + gen() % 255 : 0);
        // An accepting QI always hands a reference (a null one would crash both sides).
        gM.queryWrites = accepts ? 1 + gen() % 2 * (gen() % 4 == 0) : gen() % 3;
        gM.type = gen() % 4 ? 0xcf74f75du : gen() % 2 ? 0xcf74f75cu : uint32_t(gen());
        const uint32_t r = gen() % 6;
        gM.typeRewrites = r < 4 ? 0 : r - 3;
        gM.data = (uint32_t(gen()) & 0xffffff00u) | (gen() % 3 ? 1 + gen() % 255 : 0);
        void *message = null ? nullptr : &gMessage;
        if (!Both(ctx, "do message", seed, [&](int side) {
                const bool result = side == 0 ? original(gSkirt + 0xc, message)
                                              : reinterpret_cast<cLotSkirtTarget *>(gSkirt + 0xc)->DoMessage(message);
                return uint32_t(result);
            }))
            return;
        if (null) {
            ++none;
        } else if (!accepts) {
            ++refused;
            refusedHeld += gM.queryWrites != 0;
        } else if (gM.type != 0xcf74f75du) {
            ++otherType;
            rewritten += gM.typeRewrites != 0;
        } else if (gM.typeRewrites == 1) {
            ++nulled;
        } else if ((gM.data & 0xff) == 0) {
            ++noData;
        } else {
            ++configured;
        }
    }
    Check(ctx, "do message", {none, refused, refusedHeld, otherType, nulled, noData, configured, rewritten});
}

// ---- UpdateLotOrigin 0x2f7680: GetGameStateController's (cache 0x10cc2a8) slot 9, the lot's slots 23, 4 and 10, the size
// object's slot 5 ----
struct HandObject {
    void **vt;
    uint32_t tag;
};
HandObject gView, gLot, gSizes;
void *gViewTable[20], *gLotTable[30], *gSizesTable[20];
struct LotWorld {
    bool hasLot;
    uint32_t orientation; // slot 23's word (the body takes its low byte)
    uint32_t a, b, x, z;
    bool rewritesOrientation; // slot 10 also rewrites +0x118
    uint32_t newOrientation;
} gL;

void *__fastcall ViewLot(HandObject *self, void *) { return Ev(evView), Ev(self->tag), gL.hasLot ? &gLot : nullptr; }
uint32_t __fastcall LotOrientation(HandObject *self, void *) { return Ev(evLot | 23), Ev(self->tag), gL.orientation; }
void *__fastcall LotSizes(HandObject *self, void *) { return Ev(evLot | 4), Ev(self->tag), &gSizes; }
void __fastcall SizesSize(HandObject *self, void *, int32_t *a, int32_t *b)
{
    Ev(evSizes | 5), Ev(self->tag), Ev(a != b);
    *a = int32_t(gL.a), *b = int32_t(gL.b);
}
void __fastcall LotPosition(HandObject *self, void *, int32_t *x, int32_t *z)
{
    Ev(evLot | 10), Ev(self->tag), Ev(x != z), Ev(Get(0x118));
    *x = int32_t(gL.x), *z = int32_t(gL.z);
    if (gL.rewritesOrientation) Put(0x118, gL.newOrientation);
}

DIFF_TEST(LotSkirt_UpdateLotOrigin, 0x2f7680)
{
    struct SavedCache {
        uint32_t saved = *GameAddress<uint32_t>(0x10cc2a8);
        ~SavedCache() { *GameAddress<uint32_t>(0x10cc2a8) = saved; }
    } savedCache;
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2f7680);
    gView = {gViewTable, 1}, gLot = {gLotTable, 2}, gSizes = {gSizesTable, 3};
    gViewTable[9] = reinterpret_cast<void *>(&ViewLot);
    gLotTable[23] = reinterpret_cast<void *>(&LotOrientation);
    gLotTable[4] = reinterpret_cast<void *>(&LotSizes);
    gLotTable[10] = reinterpret_cast<void *>(&LotPosition);
    gSizesTable[5] = reinterpret_cast<void *>(&SizesSize);
    unsigned byOrientation[5] = {}, noLot = 0, rewritten = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f7680u);
        Fill(gen);
        gL.hasLot = gen() % 6 != 0;
        const uint32_t d = gen() % 12;
        const uint32_t low = d < 10 ? d % 4 : 4 + gen() % 252;
        gL.orientation = (uint32_t(gen()) & 0xffffff00u) | low;
        gL.a = DrawInt(gen), gL.b = DrawInt(gen), gL.x = DrawInt(gen), gL.z = DrawInt(gen);
        gL.rewritesOrientation = gen() % 5 == 0;
        gL.newOrientation = DrawOrientation(gen);
        if (!gL.hasLot) {
            ++noLot;
        } else {
            const uint32_t used = gL.rewritesOrientation ? gL.newOrientation : low;
            ++byOrientation[used < 4 ? used : 4];
            rewritten += gL.rewritesOrientation;
        }
        if (!Both(ctx, "lot origin", seed, [&](int side) {
                *GameAddress<uint32_t>(0x10cc2a8) = P(&gView);
                if (side == 0)
                    original(gSkirt);
                else
                    reinterpret_cast<cLotSkirt *>(gSkirt)->UpdateLotOrigin();
                return *GameAddress<uint32_t>(0x10cc2a8) == P(&gView) ? 1u : 0u;
            }))
            return;
    }
    Check(ctx, "lot origin", {byOrientation[0], byOrientation[1], byOrientation[2], byOrientation[3], byOrientation[4],
                              noLot, rewritten});
}

} // namespace lotskirtface_test
