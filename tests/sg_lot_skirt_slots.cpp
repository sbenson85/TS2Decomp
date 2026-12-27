// Differential tests for nTSSG::cLotSkirt's remaining cILotSkirt slots (lane 261112t, row LT1a4;
// src/sg/cLotSkirtSlots.cpp), each called with the face (+8) as `this`. fakes: tests/ts_services_fixture.h.
//
// LotSkirt_GetRectHeightRange (slot 11, 0x2faff0): a random skirt block whose tile rectangle (+0xfc..+0x108) is small
// (sometimes crossed) and whose heights pointer (+0x10c) points into the middle of a padded buffer of random heights
// (NaNs, infinities, both zeros), so the x walk's union (ORIGINAL-BUG in the source) stays inside it. The rectangle is
// small values, multiples of ten (exact roundings), halves, and specials that keep the walk bounded (positive NaNs and
// infinities for its low x, negative ones for its high x, any for z). The outs are sentinel cells, the rectangle's own
// words or heights the walk reads, sometimes both the same. The face's slot 10 is a hand stand-in that logs the
// rectangle and answers a random word (the result).
// LotSkirt_Shutdown (slot 4, 0x2fbf90): the nine members null or counted fakes whose releases log the skirt's member
// words (null before release shows); the ready, watching and reflecting bytes any. The framework (cell 0x10c9378) hands
// out the property manager, whose slot 6 logs the target.
// LotSkirt_TearDown (slot 6, 0x2fc470): the overlay (+0x138) and the render group (+0xe8) null or fakes; the system
// (cell 0x10cc458)'s slot 33, the overlay's slots 13 and 4 sometimes move +0x138 or +0xe8 (live re-reads).
// LotSkirt_Load (slot 16, 0x2f7330): the cached singleton (0x10cc288) slots 6 / 11 / 12, the world DB 0x20e0b2 (patched:
// slots 85 / 86 the lot size), the tile source's slot 65 the road material's name (short, long: the string's heap) and
// slots 52 / 53 the bounds, the view (GetGameStateController's cache 0x10cc2a8) slot 9 the lot terrain or none, the lot
// terrain's slots 12 / 14 (outs into the skirt), and the skirt and lot terrains' heights (slot 16, x87). Each member starts null, an old
// fake or the fake it gets (no count change). The settings (framework slot 5) absent, or giving a lotSkirtSizeIncrease
// (0, 1, small, huge) or nothing. UpdateLotOrigin 0x2f7680 (verified) is stood in on both sides.
// Compared: the result, the event log, every fake's count, the whole skirt block (the road material's string by its
// size, capacity and text) and the cells.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "gz/cIGZPropertySet.h" // GZServiceString
#include "sg/cLotSkirt.h"
#include "rz/StaticGetters.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace lotskirtslots_test {

using namespace svcfx;
using nTSSG::cLotSkirt;
using nTSSG::cLotSkirtFace;

constexpr uint32_t kSettingsId = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr uint32_t kManagerIid = 0x6bb22f38;
constexpr uint32_t evLeaves = 0x7a580001u, evRelease = 0x7a580002u, evMove = 0x7a580003u, evWorld = 0x7a580004u,
                   evOrigin = 0x7a580005u, evHeight = 0x7a580006u, evKey = 0x7a580007u, evRect = 0x7a580008u;

const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff800123u, 0x7fbfffffu, 0xff800000u,
                             0x7f800000u, 0x80000000u, 0x00000000u, 0x00000001u, 0x80000001u, 0x7f7fffffu,
                             0xff7fffffu, 0x00800000u, 0x7fe00000u, 0xffe00000u, 0x4f000000u, 0xcf000000u};
const uint32_t kNaNs[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff800123u, 0x7fbfffffu, 0x7fe00000u, 0xffe00000u};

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
uint32_t Hash(const char *s, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ uint8_t(s[i])) * 16777619u;
    return h;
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

alignas(16) uint32_t gCells[16];

void FillSkirt(std::mt19937 &gen)
{
    for (uint32_t i = 0; i < 0x13c; i += 4) Put(i, uint32_t(gen()));
    std::memset(gSkirt + 0x13c, 0x5e, 0x10);
    for (uint32_t &c : gCells) c = 0x5e5e5e00u | (gen() & 0xff);
}

void Check(difftest::Context &ctx, const char *what, std::initializer_list<unsigned> counts)
{
    std::fprintf(stderr, "%s reached:", what);
    for (unsigned n : counts) std::fprintf(stderr, " %u", n);
    std::fprintf(stderr, "\n");
    for (unsigned n : counts)
        if (n < 40) return ctx.Fail("%s: a path was reached only %u times (see the counts above)", what, n);
}

void Begin()
{
    ResetAll();
    gEv.reserve(1 << 12);
    AddRange(gSkirt, sizeof gSkirt, 0x51000000u);
    AddRange(gCells, sizeof gCells, 0x52000000u);
}

// The skirt's member words (the releases log them: the original nulls each member before releasing it).
uint32_t MemberSum()
{
    uint32_t h = gSkirt[0x10] | uint32_t(gSkirt[0x134]) << 8 | uint32_t(gSkirt[0x124]) << 16;
    for (uint32_t o : {0xe4u, 0xe8u, 0xecu, 0xf0u, 0xf4u, 0xf8u, 0x128u, 0x12cu, 0x130u, 0x138u}) h = h * 0x9e3779b1u ^ Get(o);
    return h;
}
uint32_t LoggedRelease(Obj *self, uint32_t *)
{
    Ev(evRelease), Ev(self->id), Ev(MemberSum());
    return uint32_t(--self->refs);
}

// ---- GetRectHeightRange 0x2faff0 (slot 11) ----
alignas(16) uint32_t gPad[640];
constexpr uint32_t kBase = 320;
void *gFaceTable[12];
uint32_t gLeavesAnswer;

uint32_t __fastcall StandLeaves(void *self, void *, const float *rect)
{
    const auto *w = reinterpret_cast<const uint32_t *>(rect);
    Ev(evLeaves), Ev(self == Face()), Ev(rect == reinterpret_cast<const float *>(gCells)), Ev(w[0]), Ev(w[1]), Ev(w[2]),
        Ev(w[3]);
    return gLeavesAnswer;
}

// A rectangle word: small values (quarters, multiples of ten, halves) or a special that keeps the x walk bounded
// (`sign`: +1 the low x, which may be any positive NaN or infinity; -1 the high x, any negative one; 0 a z, any).
uint32_t DrawRectWord(std::mt19937 &gen, int sign)
{
    const uint32_t d = gen() % 10;
    if (d < 3) return Word(float(int32_t(gen() % 221) - 110));
    if (d < 5) return Word(float(10 * (int32_t(gen() % 21) - 10)));
    if (d < 6) return Word(float(int32_t(gen() % 41) - 20) * 5.0f); // multiples of five: the halves after the tenth
    if (d < 7) return Word(float(int32_t(gen() % 441) - 220) / 4.0f);
    if (sign > 0) {
        const uint32_t up[] = {0x7fc00000u, 0x7f800001u, 0x7f800000u, 0x7f7fffffu, 0x4f000000u, 0x00000001u, 0x80000000u,
                               0x80000001u, 0x7fbfffffu, 0x4e6e6b28u};
        return up[gen() % std::size(up)];
    }
    if (sign < 0) {
        const uint32_t down[] = {0xffc00001u, 0xff800123u, 0xff800000u, 0xff7fffffu, 0xcf000000u, 0x00000001u,
                                 0x80000000u, 0x80000001u, 0xffe00000u, 0xce6e6b28u};
        return down[gen() % std::size(down)];
    }
    return kSpecial[gen() % std::size(kSpecial)];
}

DIFF_TEST(LotSkirt_GetRectHeightRange, 0x2faff0)
{
    using Fn = uint32_t(__thiscall *)(void *, const float *, float *, float *);
    const Fn original = ctx.Original<Fn>(0x2faff0);
    gFaceTable[10] = reinterpret_cast<void *>(&StandLeaves);
    unsigned unionLow = 0, unionHigh = 0, emptyX = 0, emptyZ = 0, walked = 0, nan = 0, exact = 0, intoRect = 0,
             intoPad = 0, same = 0, zeros = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2faff0u);
        FillSkirt(gen);
        for (uint32_t &h : gPad) h = DrawFloat(gen);
        if (gen() % 4 == 0) { // only signed zeros and ones: equal values decide which bits are kept
            ++zeros;
            for (uint32_t k = kBase - 40; k < kBase + 200; ++k)
                gPad[k] = gen() % 3 ? (gen() % 2 ? 0x80000000u : 0u) : (gen() % 2 ? 0xbf800000u : 0x3f800000u);
        }
        Put(8, P(gFaceTable));
        const int32_t minX = int32_t(gen() % 17) - 8, minZ = int32_t(gen() % 17) - 8;
        const int32_t maxX = gen() % 8 ? minX + int32_t(gen() % 9) : minX - 1 - int32_t(gen() % 4);
        const int32_t maxZ = gen() % 8 ? minZ + int32_t(gen() % 9) : minZ - 1 - int32_t(gen() % 4);
        Put(0xfc, uint32_t(minX)), Put(0x100, uint32_t(minZ)), Put(0x104, uint32_t(maxX)), Put(0x108, uint32_t(maxZ));
        Put(0x10c, P(&gPad[kBase]));
        // The rectangle: mostly near the tile rectangle (tenths of it), so the roundings meet its bounds.
        gCells[0] = gen() % 3 ? Word(float(10 * minX + int32_t(gen() % 31) - 15)) : DrawRectWord(gen, +1);
        gCells[1] = gen() % 3 ? Word(float(10 * maxX + int32_t(gen() % 31) - 15)) : DrawRectWord(gen, -1);
        gCells[2] = gen() % 3 ? Word(float(10 * minZ + int32_t(gen() % 31) - 15)) : DrawRectWord(gen, 0);
        gCells[3] = gen() % 3 ? Word(float(10 * maxZ + int32_t(gen() % 31) - 15)) : DrawRectWord(gen, 0);
        gLeavesAnswer = uint32_t(gen());
        const float *rect = reinterpret_cast<const float *>(gCells);
        // Path counts (from the rectangle as given).
        const float v0 = rect[0] * 0.1f, v1 = rect[1] * 0.1f, v2 = rect[2] * 0.1f, v3 = rect[3] * 0.1f;
        exact += std::isfinite(v0) && v0 == std::floor(v0);
        unionLow += std::ceil(v0) < float(minX);
        unionHigh += std::floor(v1) > float(maxX);
        const bool noZ = !(std::fmax(std::floor(v2), float(minZ)) <= std::fmin(std::ceil(v3), float(maxZ)));
        emptyZ += noZ;
        const bool noX = !(std::fmin(std::ceil(v0), float(minX)) <= std::fmax(std::floor(v1), float(maxX)));
        emptyX += !noZ && noX;
        walked += !noZ && !noX;
        // The outs: sentinel cells, the rectangle's words (only those that keep the walk bounded), or heights it reads.
        float *lo, *hi;
        const auto pickOut = [&](std::initializer_list<uint32_t> rectWords) -> float * {
            const uint32_t d = gen() % 6;
            if (d < 3) return reinterpret_cast<float *>(&gCells[4 + gen() % 12]);
            if (d < 5) {
                ++intoRect;
                return reinterpret_cast<float *>(&gCells[rectWords.begin()[gen() % rectWords.size()]]);
            }
            ++intoPad;
            return reinterpret_cast<float *>(&gPad[kBase + gen() % 40]);
        };
        lo = pickOut({0, 2, 3});
        hi = pickOut({1, 2, 3});
        if (gen() % 8 == 0 && lo != reinterpret_cast<float *>(&gCells[0])) hi = lo, ++same;
        for (uint32_t k = kBase - 40; k < kBase + 200; ++k) nan += AsFloat(gPad[k]) != AsFloat(gPad[k]);

        std::vector<uint8_t> skirt(gSkirt, gSkirt + sizeof gSkirt);
        std::vector<uint32_t> cells(gCells, gCells + std::size(gCells)), pad(gPad, gPad + std::size(gPad));
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, skirt.data(), sizeof gSkirt);
            std::memcpy(gCells, cells.data(), sizeof gCells);
            std::memcpy(gPad, pad.data(), sizeof gPad);
            Begin();
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result = side == 0 ? original(Face(), rect, lo, hi) : OurFace()->GetRectHeightRange(rect, lo, hi);
            Blob &b = outcome[side];
            b = gEv;
            // LeavesLot returns bool (al only); no caller reads the upper 24 bits of eax.
            b.push_back(0xdddd), b.push_back((result & 0xffu) != 0 ? 1u : 0u);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) b.push_back(Get(i));
            for (uint32_t c : gCells) b.push_back(c);
            for (uint32_t h : gPad) b.push_back(h);
        }
        if (!Same(ctx, outcome[0], outcome[1], "rect height range", seed)) return;
    }
    Check(ctx, "rect height range", {unionLow, unionHigh, emptyX, emptyZ, walked, nan, exact, intoRect, intoPad, same, zeros});
}

// ---- Shutdown 0x2fbf90 (slot 4) ----
enum : unsigned {
    kFw, kNotifier, kMember0, // nine members
    kSystem = kMember0 + 9, kGroups, kOverlay, kOverlay2, kNode, kGroup2,
};
const uint32_t kShutdownMembers[9] = {0xe4, 0xe8, 0x128, 0x12c, 0x130, 0xec, 0xf0, 0xf4, 0xf8};

uint32_t GiveManager(Obj *, uint32_t *a)
{
    if (a[0] != kSettingsId || a[1] != kManagerIid) return 0;
    ++F(kNotifier).refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &F(kNotifier);
    return 1;
}
// RemoveAllNotifications (slot 6): the watching byte (+0x124) as it is at the call, so its clearing's order shows.
uint32_t RemoveAllSees(Obj *, uint32_t *)
{
    Ev(0x6e6f7469u), Ev(gSkirt[0x124]);
    return 0;
}

DIFF_TEST(LotSkirt_Shutdown, 0x2fbf90)
{
    Globals globals;
    globals.Set(0x10c9378, &F(kFw));
    using Fn = bool(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2fbf90);
    unsigned notReady = 0, ready = 0, watching = 0, held = 0, empty = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fbf90u);
        FillSkirt(gen);
        const uint32_t r = gen() % 4;
        gSkirt[0x10] = r == 0 ? 0 : r == 1 ? 1 : uint8_t(gen() | 1);
        const uint32_t w = gen() % 3;
        gSkirt[0x124] = w == 0 ? 0 : w == 1 ? 1 : uint8_t(gen() | 2);
        for (unsigned k = 0; k < 9; ++k) {
            const bool has = gen() % 4 != 0;
            Put(kShutdownMembers[k], has ? P(&F(kMember0 + k)) : 0);
            if (gSkirt[0x10]) (has ? held : empty) += 1;
        }
        (gSkirt[0x10] ? ready : notReady) += 1;
        watching += gSkirt[0x10] && gSkirt[0x124];
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            Begin();
            F(kFw).Set(5, "ddp", 0u, &GiveManager);
            F(kNotifier).Set(6, "p", 0u, &RemoveAllSees);
            for (unsigned k = 0; k < 9; ++k) F(kMember0 + k).Set(2, 0, 0u, &LoggedRelease);
            ctx.Mark(side ? "ours" : "original");
            const bool result = side == 0 ? original(Face()) : OurFace()->Shutdown();
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xdddd), b.push_back(result);
            CaptureFakes(b);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) b.push_back(Get(i));
        }
        if (!Same(ctx, outcome[0], outcome[1], "shutdown", seed)) return;
    }
    Check(ctx, "shutdown", {notReady, ready, watching, held, empty});
}

// ---- TearDown 0x2fc470 (slot 6) ----
const uint32_t kTearMembers[4] = {0xe8, 0x128, 0x12c, 0x130};
struct TearPlan {
    uint32_t moveGroup;   // the system's slot 33: 0 nothing, 1 the render group to another, 2 to null
    uint32_t moveOverlay; // the overlay's slot 13 (bit 0) / slot 4 (bit 1): +0x138 to the other overlay, (bit 2) or null
};
TearPlan gTear;

uint32_t SystemGroups(Obj *, uint32_t *)
{
    Ev(evMove), Ev(Get(0xe8));
    if (gTear.moveGroup == 1) Put(0xe8, P(&F(kGroup2)));
    if (gTear.moveGroup == 2) Put(0xe8, 0);
    return P(&F(kGroups));
}
void MoveOverlay()
{
    Put(0x138, gTear.moveOverlay & 4 ? 0 : P(&F(kOverlay2)));
}
uint32_t OverlayNode(Obj *, uint32_t *)
{
    if (gTear.moveOverlay & 1) MoveOverlay();
    return P(&F(kNode));
}
uint32_t OverlayDetach(Obj *self, uint32_t *)
{
    Ev(evMove), Ev(self->id), Ev(Get(0x138));
    if (gTear.moveOverlay & 2) MoveOverlay();
    return 0;
}

DIFF_TEST(LotSkirt_TearDown, 0x2fc470)
{
    Globals globals;
    globals.Set(0x10cc458, &F(kSystem));
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2fc470);
    unsigned overlay = 0, noOverlay = 0, group = 0, noGroup = 0, movedGroup = 0, movedOverlay = 0, nulledOverlay = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fc470u);
        FillSkirt(gen);
        const bool hasOverlay = gen() % 2, hasGroup = gen() % 3 != 0;
        Put(0x138, hasOverlay ? P(&F(kOverlay)) : 0);
        for (unsigned k = 0; k < 4; ++k) Put(kTearMembers[k], gen() % 4 ? P(&F(kMember0 + k)) : 0);
        Put(0xe8, hasGroup ? P(&F(kMember0)) : 0);
        gTear.moveGroup = gen() % 3 ? 0 : 1 + gen() % 2;
        // (Never nulled by slot 13: the original calls slot 4 on +0x138 again unchecked: a null faults at 0x2fc4ec.)
        gTear.moveOverlay = gen() % 2 ? 0 : 1 + gen() % 3;
        if (gTear.moveOverlay & 2 && gen() % 2) gTear.moveOverlay = 6;
        (hasOverlay ? overlay : noOverlay) += 1;
        (hasGroup ? group : noGroup) += 1;
        movedGroup += hasGroup && gTear.moveGroup != 0;
        movedOverlay += hasOverlay && (gTear.moveOverlay & 3) && !(gTear.moveOverlay & 4);
        nulledOverlay += hasOverlay && (gTear.moveOverlay & 3) && (gTear.moveOverlay & 4);
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            Begin();
            F(kSystem).Set(33, "", 0u, &SystemGroups);
            F(kGroups).Set(9, "p", 0u);
            // The overlay's slot 13 (cOverlayNode's 0x3aeff0) takes nothing; the group owner's slot 10 takes (node, 0).
            F(kGroups).Set(10, "pd", 0u);
            F(kOverlay).Set(13, "", 0u, &OverlayNode);
            F(kOverlay2).Set(13, "", 0u, &OverlayNode);
            F(kOverlay).Set(4, "", 0u, &OverlayDetach);
            F(kOverlay2).Set(4, "", 0u, &OverlayDetach);
            for (unsigned k : {unsigned(kMember0), kMember0 + 1u, kMember0 + 2u, kMember0 + 3u, unsigned(kOverlay),
                               unsigned(kOverlay2), unsigned(kGroup2)})
                F(k).Set(2, 0, 0u, &LoggedRelease);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0)
                original(Face());
            else
                OurFace()->TearDown();
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xdddd);
            CaptureFakes(b);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) b.push_back(Get(i));
        }
        if (!Same(ctx, outcome[0], outcome[1], "tear down", seed)) return;
    }
    Check(ctx, "tear down", {overlay, noOverlay, group, noGroup, movedGroup, movedOverlay, nulledOverlay});
}

// ---- Load 0x2f7330 (slot 16) ----
enum : unsigned {
    kLFw, kCache, kTile, kSkirtT, kOcc, kWorld, kView, kLot, kSettings, kOldTile, kOldSkirtT, kOldOcc, kOldWorld, kOldLot
};
struct LoadPlan {
    bool lotNone, occNone, fwNone, giveSettings, writeValue;
    uint32_t value, width, depth, boundX, boundZ, skirtHeight, lotHeight;
    uint32_t lotRect[4], block[4];
    const char *name;
};
LoadPlan gLoad;

const char *const kNames[] = {"", "road", "lotskirt_road_15", "lotskirt_road_16c",
                              "a road material name long enough for the heap", "x"};

void *__cdecl StandWorld()
{
    Ev(evWorld);
    return &F(kWorld);
}
void __fastcall StandOrigin(void *self, void *)
{
    Ev(evOrigin), Ev(self == gSkirt), Ev(Get(0xe4) == P(&F(kLot)));
}
float __fastcall Height(Obj *self, void *)
{
    Ev(evHeight), Ev(self->id);
    return AsFloat(self == &F(kLot) ? gLoad.lotHeight : gLoad.skirtHeight);
}
uint32_t LotRect(Obj *, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gLoad.lotRect, 16);
    return 0;
}
uint32_t LotBlock(Obj *, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gLoad.block, 16);
    return 0;
}
uint32_t GiveSettings(Obj *, uint32_t *a)
{
    if (a[0] != kSettingsId || a[1] != kSettingsIid || !gLoad.giveSettings) return 0;
    ++F(kSettings).refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &F(kSettings);
    return 1;
}
uint32_t GetValue(Obj *, uint32_t *a)
{
    difftest::NotCounted bookkeeping;
    const char *const key = reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]))->c_str();
    auto *value = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
    uint32_t held;
    std::memcpy(&held, value + 4, 4);
    Ev(evKey), Ev(Hash(key, std::strlen(key))), Ev(held);
    if (gLoad.writeValue) std::memcpy(value + 4, &gLoad.value, 4);
    return gLoad.writeValue;
}

std::string *Road() { return &reinterpret_cast<cLotSkirt *>(gSkirt)->mRoadMaterial.mString; }

DIFF_TEST(LotSkirt_Load, 0x2f7330)
{
    Globals globals;
    AllocatorScope allocator;
    globals.Set(0x10c9378, &F(kLFw));
    globals.Set(0x10cc288, &F(kCache));
    globals.Set(0x10cc2a8, &F(kView));
    shape::StandIn world{0x20e0b2u, &GetWorldDB, &StandWorld};
    shape::StandIn origin(0x2f7680, &cLotSkirt::UpdateLotOrigin, &StandOrigin);
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2f7330);
    const uint32_t road = uint32_t(reinterpret_cast<uint8_t *>(Road()) - gSkirt);
    unsigned hidden = 0, noLot = 0, inside = 0, outside = 0, noSettings = 0, zero = 0, huge = 0, heap = 0, kept = 0,
             nanPick = 0, noFw = 0, noOcc = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f7330u);
        FillSkirt(gen);
        const uint32_t s = gen() % 10;
        gSkirt[0x11] = s == 0 ? 0 : s < 6 ? 1 : uint8_t(gen() | 1);
        // The members: null, an old fake, or the fake they get.
        struct Member {
            uint32_t offset;
            unsigned now, old;
        };
        const Member members[] = {{0xec, kTile, kOldTile}, {0xf0, kSkirtT, kOldSkirtT}, {0xf4, kOcc, kOldOcc},
                                  {0xf8, kWorld, kOldWorld}, {0xe4, kLot, kOldLot}};
        bool sameAny = false;
        for (const Member &m : members) {
            const uint32_t d = gen() % 3;
            Put(m.offset, d == 0 ? 0 : P(&F(d == 1 ? m.old : m.now)));
            sameAny = sameAny || d == 2;
        }
        LoadPlan &l = gLoad;
        l.lotNone = gen() % 6 == 0;
        l.occNone = gen() % 4 == 0;
        l.fwNone = gen() % 10 == 0;
        l.giveSettings = gen() % 5 != 0;
        l.writeValue = gen() % 4 != 0;
        const uint32_t values[] = {0u, 1u, 2u, 3u, 5u, 0x7fffffffu, 0x80000000u, 0xffffffffu, 0x40000001u};
        l.value = gen() % 8 == 0 ? uint32_t(gen()) : values[gen() % std::size(values)];
        l.width = DrawInt(gen), l.depth = DrawInt(gen);
        for (uint32_t &v : l.lotRect) v = gen() % 8 == 0 ? DrawInt(gen) : uint32_t(int32_t(gen() % 24) - 4);
        for (uint32_t &v : l.block) v = uint32_t(gen());
        l.boundX = gen() % 8 == 0 ? DrawInt(gen) : uint32_t(int32_t(gen() % 24) - 2);
        l.boundZ = gen() % 8 == 0 ? DrawInt(gen) : uint32_t(int32_t(gen() % 24) - 2);
        l.skirtHeight = DrawFloat(gen), l.lotHeight = DrawFloat(gen);
        if (gen() % 4 == 0) l.lotHeight = l.skirtHeight;
        if (gen() % 8 == 0) l.skirtHeight = kNaNs[gen() % std::size(kNaNs)], l.lotHeight = kNaNs[gen() % std::size(kNaNs)];
        l.name = kNames[gen() % std::size(kNames)];
        const char *const initial = kNames[gen() % 3];

        // Path counts.
        if (!gSkirt[0x11]) {
            ++hidden;
        } else if (l.lotNone) {
            ++noLot;
        } else {
            const bool settings = !l.fwNone && l.giveSettings;
            const uint32_t v = settings && l.writeValue ? l.value : 1u;
            const uint32_t g = v < 1 ? 1 : v;
            noFw += l.fwNone, noSettings += !settings, zero += settings && l.writeValue && v == 0;
            huge += g >= 0x80000000u;
            const int32_t r0 = int32_t(l.lotRect[0] - g), r1 = int32_t(l.lotRect[1] - g), r2 = int32_t(l.lotRect[2] + g),
                          r3 = int32_t(l.lotRect[3] + g);
            const bool in = r2 >= 0 && r0 <= int32_t(l.boundX) && r3 >= 0 && r1 <= int32_t(l.boundZ);
            (in ? inside : outside) += 1;
            nanPick += AsFloat(l.skirtHeight) != AsFloat(l.skirtHeight) && AsFloat(l.lotHeight) != AsFloat(l.lotHeight);
            heap += std::strlen(l.name) > 15;
            kept += sameAny;
            noOcc += l.occNone;
        }

        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            ::new (Road()) std::string(initial);
            Begin();
            *GameAddress<uint32_t>(0x10c9378) = l.fwNone ? 0u : P(&F(kLFw));
            F(kLFw).Set(5, "ddp", 0u, &GiveSettings);
            F(kCache).Set(6, "", &F(kTile));
            F(kCache).Set(11, "", &F(kSkirtT));
            F(kCache).Set(12, "", l.occNone ? nullptr : &F(kOcc));
            F(kWorld).Set(85, "", l.width);
            F(kWorld).Set(86, "", l.depth);
            F(kTile).Set(65, "", l.name);
            F(kView).Set(9, "", l.lotNone ? nullptr : &F(kLot));
            F(kLot).Set(12, "p", 0u, &LotRect);
            F(kLot).Set(14, "p", 0u, &LotBlock);
            F(kTile).Set(52, "", l.boundX);
            F(kTile).Set(53, "", l.boundZ);
            F(kSettings).Set(9, "xx", 0u, &GetValue);
            F(kLot).table[16] = reinterpret_cast<void *>(&Height);
            F(kSkirtT).table[16] = reinterpret_cast<void *>(&Height);
            for (unsigned k = kTile; k <= kOldLot; ++k)
                if (k != kView && k != kSettings) F(k).Set(2, 0, 0u, &LoggedRelease);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0)
                original(Face());
            else
                OurFace()->Load();
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xdddd);
            CaptureFakes(b);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4)
                if (i < road || i >= road + sizeof(std::string)) b.push_back(Get(i));
            const std::string &text = *Road();
            b.push_back(uint32_t(text.size())), b.push_back(uint32_t(text.capacity()));
            b.push_back(Hash(text.data(), text.size()));
            Road()->~basic_string();
        }
        if (!Same(ctx, outcome[0], outcome[1], "load", seed)) return;
    }
    Check(ctx, "load", {hidden, noLot, inside, outside, noSettings, zero, huge, heap, kept, nanPick, noFw, noOcc});
}

} // namespace lotskirtslots_test
