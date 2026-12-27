#pragma once
// Shared pieces of the timers' difftests (tests/anim_timer_*.cpp, lane 261118j, row AN-3a): cAnimTimer
// (src/sg/cAnimTimer.cpp) and nTSSG::cCustomAnimTimer2 (src/sg/cCustomAnimTimer2.cpp).
//
// A case lays the object out the same way on both sides, in gObj or in a block of the operator new stub: its words
// drawn, its faces' vtables the fixture's copies (logging fakes; the slot under test holds the image's thunk on the
// original side and our body on ours), its virtual-base pointer one of the fixture's tables (gVbt: 0 the real words,
// 1 words leading to the fake faces gAlt, 2 the real words shifted). The stopwatch's methods are stood in for on both
// sides (the harness traps the counters). The stand-ins and the fakes answer from the case's script and may change the
// object's fields (Mutate), so that a field read again after a call shows.
#include "anim_channels_hair_fixture.h"
#include "gz/cFileParser.h"
#include "rz/cRZStopwatch.h"
#include "sg/cAnimTimer.h"
#include "sg/cCustomAnimTimer2.h"
#include "vtable_faces.h"

#include <cstdio>
#include <cstdlib>
#include <utility>

// Since lane 261123c cAnimTimer and cCustomAnimTimer2 are real C++ classes: our side's bodies are the hook rows'
// adapters (cAnimTimerAdapters, cCustomAnimTimer2Adapters),
// and our compiler's tables, where our constructor or destructor stores them, are recorded as the image's of the same
// face (the dumps' RangeRec maps them). An object our constructor or destructor stamped compares with one the image's
// stamped, and a table at the wrong face does not.
#define ATFX_TIMER_TABLES(X)                                                                                            \
    X(AtVt, "??_7cAnimTimer@nGZSceneDBAnim@@6B@", 0xe679c0)                                                             \
    X(AtUnknownVt, "??_7cAnimTimer@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe679c8)                                         \
    X(AtFaceVt, "??_7cAnimTimer@nGZSceneDBAnim@@6BcIAnimTimer@1@@", 0xe679d8)                                           \
    X(AtVbt, "??_8cAnimTimer@nGZSceneDBAnim@@7B01@@", 0xe67a24)                                                         \
    X(AtFaceVbt, "??_8cAnimTimer@nGZSceneDBAnim@@7BcIAnimTimer@1@@", 0xe67a30)                                         \
    X(CtVt, "??_7cCustomAnimTimer2@nTSSG@@6B01@@", 0xdb3fec)                                                             \
    X(CtUnknownVt, "??_7cCustomAnimTimer2@nTSSG@@6BcIGZUnknown@@@", 0xdb3ff4)                                           \
    X(CtFaceVt, "??_7cCustomAnimTimer2@nTSSG@@6BcIAnimTimer@nGZSceneDBAnim@@@", 0xdb4004)                               \
    X(CtCustomVt, "??_7cCustomAnimTimer2@nTSSG@@6BcICustomAnimTimer2@1@@", 0xdb4054)                                    \
    X(CtVbt, "??_8cCustomAnimTimer2@nTSSG@@7B@", 0xdb4074)                                                             \
    X(CtFaceVbt, "??_8cCustomAnimTimer2@nTSSG@@7BcIAnimTimer@nGZSceneDBAnim@@@", 0xdb4084)                              \
    X(CtCustomVbt, "??_8cCustomAnimTimer2@nTSSG@@7BcICustomAnimTimer2@1@@", 0xdb408c)
VTFACES_TABLES(ATFX_TIMER_TABLES);

namespace atfx {

// A word that is one of our cAnimTimer's or cCustomAnimTimer2's tables as the image's (else the word).
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(ATFX_TIMER_TABLES, w, w); }

using namespace anfx;
using hairfx::DrawEnv;
using hairfx::Env;
using hairfx::InEnv;
using normwords::Drawn;
using normwords::DrawnBytes;

// Field offsets of the two classes (0: the field does not exist).
struct Kind {
    uint32_t size, unknown, face, ticks, frac, listeners, last, callbacks;
    uint32_t total, carry, overrideTime, maxStep, maxDelta, clamp;
    unsigned vbWords;
    uint32_t vbTable, vTable, unknownVt, faceVt;
};
constexpr uint32_t kRefs = 0x10, kRate = 0x30;
constexpr Kind kKinds[2] = {
    {0x6c, 0x5c, 0x64, 0x34, 0x38, 0x3c, 0x48, 0x4c, 0, 0, 0, 0, 0, 0, 3, 0xe67a24, 0xe679c0, 0xe679c8, 0xe679d8},
    {0x90, 0x74, 0x7c, 0x3c, 0x4c, 0x50, 0x5c, 0x60, 0x40, 0x44, 0x48, 0x34, 0x38, 0x6c, 4, 0xdb4074, 0xdb3fec, 0xdb3ff4,
     0xdb4004},
};
constexpr int32_t kWrap = 0x3dcc5000;
constexpr uint32_t kTimerIid = 0x3afef2ed, kCustomIid = 0xea67505d;
enum : uint32_t {
    evSw = 0xa700, evSlot = 0xa720, evListener = 0xa740, evCallback = 0xa750, evUnknown = 0xa760, evPrimary = 0xa770,
    evMutate = 0xa780
};

alignas(16) inline uint8_t gObj[0x200];
struct AltFace {
    void **vt;
    uint32_t words[3];
};
inline AltFace gAlt[3];
inline int32_t gVbt[3][4];
inline void *gFaceVt[19], *gUnknownVt[3], *gPrimaryVt[1], *gCustomVt[8];
struct Lis {
    void **vt;
    uint32_t id, calls, stubborn;
};
inline Lis gLis[4];
inline void *gLisVt[4];
inline void *gCbs[4];
inline const Kind *gKind = nullptr;
inline uint8_t *gSelf = nullptr;
inline uint32_t *gOut = nullptr;

// What the fakes answer, the same on both sides.
struct Script {
    uint32_t times[8] = {};    // the stopwatch's elapsed times (and slot 12's), in turn
    uint8_t running[8] = {};   // slot 9's and the stopwatch's IsRunning, in turn
    int32_t listenerCount = 0; // slot 15
    uint32_t callbackCount = 0; // slot 18
    int32_t resetTicks = 0;    // slot 2 writes these ticks when resetWrites
    bool resetWrites = false;
    unsigned mutRate = 0;      // in 8: the chance that a fake call changes a field
    uint32_t mutSeed = 0;
    bool outWrite = false;     // the AddRef fake writes a mark into *gOut
    uint8_t stubborn[4] = {};  // listener i erases itself on SetTimer(null) call stubborn[i] + 1
};
inline Script gScript;
inline unsigned gTimeAt, gRunAt, gLGets, gCGets, gMutations, gWraps, gCalls;
inline std::mt19937 gMut;
inline bool gSwapVbt = false;

// A word as its record (a fixture range, a heap block, the stack) or, a drawn word (normwords::Drawn) or anything else,
// as it is.
inline uint32_t Rec(uint32_t v, const std::source_location &where = std::source_location::current())
{
    return normwords::Permissive(v, svcfx::gRanges, where);
}
inline uint32_t Word(const void *p)
{
    uint32_t w;
    std::memcpy(&w, p, 4);
    return w;
}

inline int32_t SomeTicks(std::mt19937 &rng)
{
    switch (rng() % 7) {
    case 0: return 0;
    case 1: return kWrap - 1 - int32_t(rng() % 300);
    case 2: return kWrap + int32_t(rng() % 50) - 25;
    case 3: return int32_t(rng());
    case 4: return -int32_t(rng() % 1000);
    case 5: return 0x7fffffff - int32_t(rng() % 200);
    default: return int32_t(rng() % 100000);
    }
}
inline float SomeRate(std::mt19937 &rng)
{
    static constexpr float rates[] = {1.0f, 0.5f, 2.0f, 1.5f, 0.333f, 10.0f, 100.0f, -1.0f, 0.1f, 3.7f};
    return rng() % 4 == 0 ? SomeFloat(rng) : rates[rng() % std::size(rates)];
}
inline float SomeFraction(std::mt19937 &rng)
{
    return rng() % 4 == 0 ? SomeFloat(rng) : float(rng() % 1000) / 1000.0f;
}

// A fake's call may change one of the object's fields (or the counts the fakes answer, or the virtual-base pointer).
inline void Mutate()
{
    if (gScript.mutRate == 0 || gMut() % 8 >= gScript.mutRate) return;
    ++gMutations;
    const Kind &k = *gKind;
    const unsigned what = gMut() % (k.total ? 12 : 7);
    const uint32_t v = gMut();
    Ev(evMutate), Ev(what);
    switch (what) {
    case 0: Put(gSelf + k.ticks, Drawn(uint32_t(SomeTicks(gMut)))); break;
    case 1: Put(gSelf + k.frac, Drawn(Bits(SomeFraction(gMut)))); break;
    case 2: Put(gSelf + kRate, Drawn(Bits(SomeRate(gMut)))); break;
    case 3: Put(gSelf + k.last, Drawn(v)); break;
    case 4:
        if (gSwapVbt) PutP(gSelf + 8, gVbt[v % 2]);
        break;
    case 5: gScript.listenerCount = int32_t(v % 4); break;
    case 6: gScript.callbackCount = v % 4; break;
    case 7: Put(gSelf + k.carry, Drawn(v % 3 ? v % 1500 : v)); break;
    case 8: Put(gSelf + k.overrideTime, Drawn(v % 3 ? 0 : v)); break;
    case 9: Put(gSelf + k.maxStep, Drawn(v % 120 - 10)); break;
    case 10: Put(gSelf + k.maxDelta, Drawn(v % 300 - 10)); break;
    default: gSelf[k.clamp] = uint8_t(v % 3 ? v % 2 : v), DrawnBytes(gSelf + k.clamp / 4 * 4, 4); break;
    }
}

// ---- the fakes ----
template <unsigned S> void __fastcall Unexpected(void *, void *)
{
    std::fprintf(stderr, "anim_timer: unexpected call of a fake's slot %u\n", S);
    std::abort();
}
template <size_t... N> void FillUnexpected(void **vt, std::index_sequence<N...>)
{
    ((vt[N] = reinterpret_cast<void *>(&Unexpected<N>)), ...);
}

inline void LogSlot(unsigned slot, const void *self)
{
    ++gCalls;
    Ev(evSlot + slot), Ev(Rec(P(self)));
}
inline void __fastcall SStart(void *self, void *) { LogSlot(0, self), Mutate(); }
inline void __fastcall SStop(void *self, void *) { LogSlot(1, self), Mutate(); }
inline void __fastcall SReset(void *self, void *, int32_t ticks)
{
    LogSlot(2, self), Ev(uint32_t(ticks));
    if (gScript.resetWrites) Put(gSelf + gKind->ticks, Drawn(uint32_t(gScript.resetTicks)));
    Mutate();
}
inline void __fastcall SSetRate(void *self, void *, float rate) { LogSlot(3, self), Ev(Bits(rate)); }
inline uint32_t __fastcall SRunning(void *self, void *)
{
    LogSlot(9, self), Mutate();
    return 0x5e5e5e00u | gScript.running[gRunAt++ % 8];
}
inline uint32_t __fastcall SGetTime(void *self, void *)
{
    LogSlot(12, self), Mutate();
    return Drawn(gScript.times[gTimeAt++ % 8]);
}
inline void *__fastcall SGetListener(void *self, void *, int32_t i)
{
    LogSlot(13, self), Ev(uint32_t(i));
    if (++gLGets > 5) throw 13;
    return &gLis[uint32_t(i) % 4];
}
inline int32_t __fastcall SListenerCount(void *self, void *)
{
    LogSlot(15, self);
    return gScript.listenerCount;
}
inline void *__fastcall SGetCallback(void *self, void *, uint32_t i)
{
    LogSlot(16, self), Ev(i);
    if (++gCGets > 5) throw 16;
    return gCbs[i % 4];
}
inline uint32_t __fastcall SCallbackCount(void *self, void *)
{
    LogSlot(18, self);
    return gScript.callbackCount;
}

// The unknown face's AddRef logs the out word as it stands (and may overwrite it); the primary slot 0 logs.
inline uint32_t __fastcall UAddRef(void *self, void *)
{
    ++gCalls;
    Ev(evUnknown + 1), Ev(Rec(P(self)));
    if (gOut) {
        Ev(Rec(*gOut));
        if (gScript.outWrite) *gOut = 0x0ddba11u;
    }
    return 0x5e5e5e5e;
}
inline uint32_t __fastcall URelease(void *self, void *)
{
    ++gCalls;
    Ev(evUnknown + 2), Ev(Rec(P(self)));
    return 0x5e5e5e5e;
}
inline void *__fastcall PDelete(void *self, void *, uint32_t flags)
{
    ++gCalls;
    Ev(evPrimary), Ev(Rec(P(self))), Ev(flags);
    return self;
}

// A listener: SetTimer(null) erases it from the object's list (after `stubborn` calls); OnTimerWrap logs.
inline void EraseSelf(const void *item)
{
    uint8_t *const v = gSelf + gKind->listeners;
    const uint32_t first = Word(v), last = Word(v + 4);
    for (uint32_t p = first; p < last; p += 4) {
        if (Word(reinterpret_cast<void *>(uintptr_t(p))) != P(item)) continue;
        std::memmove(reinterpret_cast<void *>(uintptr_t(p)), reinterpret_cast<void *>(uintptr_t(p + 4)), last - p - 4);
        Put(v + 4, last - 4);
        return;
    }
}
inline void __fastcall LSetTimer(Lis *self, void *, void *timer)
{
    ++gCalls;
    Ev(evListener), Ev(self->id), Ev(Rec(P(timer)));
    // the callbacks the timer holds now, in bytes (a destructor has cleared them by this call)
    Ev(Word(gSelf + gKind->callbacks + 4) - Word(gSelf + gKind->callbacks));
    Mutate();
    if (timer == nullptr && self->calls++ >= self->stubborn) EraseSelf(self);
}
inline void __fastcall LWrap(Lis *self, void *, int32_t delta)
{
    ++gWraps;
    Ev(evListener + 3), Ev(self->id), Ev(uint32_t(delta));
    Mutate();
}
template <unsigned K> void __cdecl Cb(int32_t delta)
{
    ++gWraps;
    Ev(evCallback + K), Ev(uint32_t(delta));
    Mutate();
}

// ---- the stopwatch's stand-ins ----
inline cRZStopwatch *__fastcall SwConstruct(cRZStopwatch *self, void *, int32_t mode)
{
    Ev(evSw), Ev(Rec(P(self))), Ev(uint32_t(mode));
    uint8_t *const p = reinterpret_cast<uint8_t *>(self);
    Put(p, 0x5a000000u | uint32_t(mode));
    for (uint32_t i = 8; i < 0x18; i += 4) Put(p + i, 0x5a5a0000u | i);
    return self;
}
inline void __fastcall SwStart(cRZStopwatch *self, void *) { Ev(evSw + 1), Ev(Rec(P(self))), Mutate(); }
inline uint32_t __fastcall SwElapsed(const cRZStopwatch *self, void *)
{
    Ev(evSw + 2), Ev(Rec(P(self))), Mutate();
    return Drawn(gScript.times[gTimeAt++ % 8]);
}
inline void __fastcall SwStop(cRZStopwatch *self, void *) { Ev(evSw + 3), Ev(Rec(P(self))), Mutate(); }
inline void ResetLog(cRZStopwatch *self) { Ev(evSw + 4), Ev(Rec(P(self))), Mutate(); }
inline void __fastcall SwResetImage(cRZStopwatch *self, void *) { ResetLog(self); }
inline void __cdecl SwResetOurs(cRZStopwatch *self) { ResetLog(self); }
inline uint32_t __fastcall SwRunning(cRZStopwatch *self, void *)
{
    Ev(evSw + 5), Ev(Rec(P(self))), Mutate();
    return 0x5e5e5e00u | gScript.running[gRunAt++ % 8];
}

// The stopwatch stood in for on both sides: Construct, Start, Elapsed and Stop (ours and the image's), ResetStopwatch
// (the image's thiscall one and our cdecl one), and IsRunning.
struct Stands {
    shape::StandIn construct{0x1c9030, &cRZStopwatch::Construct, &SwConstruct};
    shape::StandIn start{0x1c982b, &cRZStopwatch::Start, &SwStart};
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &SwElapsed};
    shape::StandIn stop{0x1c9842, &cRZStopwatch::Stop, &SwStop};
    shape::CodePatch resetImage{0x1c95ddu, reinterpret_cast<const void *>(&SwResetImage)};
    shape::CodePatch resetOurs{reinterpret_cast<void *>(static_cast<void (*)(cRZStopwatch *)>(&nGZCommandParser::ResetStopwatch)),
                               reinterpret_cast<const void *>(&SwResetOurs)};
    shape::StandIn running{0x1c95cf, &cRZStopwatch::IsRunning, &SwRunning};
};

// ---- a side ----
inline void *ImageSlot(uint32_t vtable, unsigned slot) { return GameAddress<void *>(vtable)[slot]; }

// The fixture's tables and fakes for the object at `self` (`shift` added to gVbt[2]'s words 1..3).
inline void BeginSide(const Kind &k, uint8_t *self, const Script &s, int32_t shift = 0)
{
    StartSide();
    gSideBlocks = true; // the dumps take drawn words raw (Rec): blocks at the same addresses on both sides (anfx)
    gKind = &k, gSelf = self, gScript = s, gMut.seed(s.mutSeed);
    gTimeAt = gRunAt = gLGets = gCGets = gMutations = gWraps = gCalls = 0;
    gOut = nullptr, gSwapVbt = false;
    svcfx::AddRange(gObj, sizeof(gObj), 0x0b000000);
    svcfx::AddRange(gAlt, sizeof(gAlt), 0x0c000000);
    svcfx::AddRange(gLis, sizeof(gLis), 0x0d000000);
    svcfx::AddRange(gFaceVt, sizeof(gFaceVt), 0x0e000000);
    svcfx::AddRange(gUnknownVt, sizeof(gUnknownVt), 0x0f000000);
    svcfx::AddRange(gPrimaryVt, sizeof(gPrimaryVt), 0x10000000);
    svcfx::AddRange(gCustomVt, sizeof(gCustomVt), 0x11000000);
    svcfx::AddRange(gVbt, sizeof(gVbt), 0x12000000);
    FillUnexpected(gFaceVt, std::make_index_sequence<19>());
    gFaceVt[0] = reinterpret_cast<void *>(&SStart), gFaceVt[1] = reinterpret_cast<void *>(&SStop);
    gFaceVt[2] = reinterpret_cast<void *>(&SReset), gFaceVt[3] = reinterpret_cast<void *>(&SSetRate);
    gFaceVt[9] = reinterpret_cast<void *>(&SRunning), gFaceVt[12] = reinterpret_cast<void *>(&SGetTime);
    gFaceVt[13] = reinterpret_cast<void *>(&SGetListener), gFaceVt[15] = reinterpret_cast<void *>(&SListenerCount);
    gFaceVt[16] = reinterpret_cast<void *>(&SGetCallback), gFaceVt[18] = reinterpret_cast<void *>(&SCallbackCount);
    FillUnexpected(gUnknownVt, std::make_index_sequence<3>());
    gUnknownVt[1] = reinterpret_cast<void *>(&UAddRef), gUnknownVt[2] = reinterpret_cast<void *>(&URelease);
    gPrimaryVt[0] = reinterpret_cast<void *>(&PDelete);
    FillUnexpected(gCustomVt, std::make_index_sequence<8>());
    FillUnexpected(gLisVt, std::make_index_sequence<4>());
    gLisVt[0] = reinterpret_cast<void *>(&LSetTimer), gLisVt[3] = reinterpret_cast<void *>(&LWrap);
    for (unsigned i = 0; i < 4; ++i) gLis[i] = {gLisVt, 0x70 + i, 0, s.stubborn[i]};
    gCbs[0] = reinterpret_cast<void *>(&Cb<0>), gCbs[1] = reinterpret_cast<void *>(&Cb<1>);
    gCbs[2] = reinterpret_cast<void *>(&Cb<2>), gCbs[3] = reinterpret_cast<void *>(&Cb<3>);
    const int32_t *const real = GameAddress<int32_t>(k.vbTable);
    for (unsigned w = 0; w < 4; ++w) {
        gVbt[0][w] = w < k.vbWords ? real[w] : 0;
        gVbt[1][w] = w == 0 ? real[0] : int32_t(P(&gAlt[w - 1]) - P(self + 8));
        gVbt[2][w] = w == 0 || w >= k.vbWords ? gVbt[0][w] : real[w] + shift;
    }
    gAlt[0] = {gUnknownVt, {}}, gAlt[1] = {gFaceVt, {}}, gAlt[2] = {gCustomVt, {}};
}

// The object's words drawn, its vtables the fixture's (vtordisps 0), virtual-base table `vbt`; gObj is drawn whole.
inline void Lay(const Kind &k, uint8_t *self, std::mt19937 &fill, unsigned vbt)
{
    const uint32_t bytes = self == gObj ? uint32_t(sizeof(gObj)) : k.size;
    for (uint32_t i = 0; i < bytes; i += 4) Put(self + i, Drawn(fill()));
    PutP(self, gPrimaryVt);
    PutP(self + 8, gVbt[vbt]);
    Put(self + k.unknown - 4, 0), PutP(self + k.unknown, gUnknownVt);
    Put(self + k.face - 4, 0), PutP(self + k.face, gFaceVt);
    if (k.total) Put(self + 0x84, 0), PutP(self + 0x88, gCustomVt);
    Put(self + kRefs, Drawn(fill() % 4 ? fill() % 5 : fill()));
    Put(self + kRate, Drawn(Bits(SomeRate(fill))));
    Put(self + k.ticks, Drawn(uint32_t(SomeTicks(fill))));
    Put(self + k.frac, Drawn(Bits(SomeFraction(fill))));
    if (k.total) {
        Put(self + k.carry, Drawn(fill() % 2 ? 0 : fill() % 1500));
        Put(self + k.overrideTime, Drawn(fill() % 4 ? 0 : fill()));
        Put(self + k.maxStep, Drawn(fill() % 2 ? 42 : fill() % 120 - 10));
        Put(self + k.maxDelta, Drawn(fill() % 2 ? 200 : fill() % 300 - 10));
        self[k.clamp] = uint8_t(fill() % 3 ? fill() % 2 : fill());
        DrawnBytes(self + k.clamp / 4 * 4, 4); // the clamp byte's word: drawn bytes all
    }
}

// A vector at `at` of `count` items (drawn from `pool`) with room for `room` more, its block from the armed operator
// new stub; null words when both are 0 (or, drawn, an empty block of room 1).
inline void MakeVector(uint8_t *at, std::mt19937 &fill, unsigned count, unsigned room, void *const *pool)
{
    if (count + room == 0 && fill() % 3) {
        Put(at, 0), Put(at + 4, 0), Put(at + 8, 0);
        return;
    }
    if (count + room == 0) room = 1;
    gArmed = true;
    uint8_t *const block = static_cast<uint8_t *>(NewStub((count + room) * 4));
    gArmed = false;
    for (unsigned i = 0; i < count + room; ++i) PutP(block + 4 * i, i < count ? pool[fill() % 4] : nullptr);
    PutP(at, block), PutP(at + 4, block + 4 * count), PutP(at + 8, block + 4 * (count + room));
}
inline void *gListenerPool[4] = {&gLis[0], &gLis[1], &gLis[2], &gLis[3]};

inline unsigned Count(const uint8_t *at) { return (Word(at + 4) - Word(at)) / 4; }

// A dumped word: a pointer into a registered range as its record, anything else raw. (Not Rec: the drawn words are
// data, and one may fall inside a heap block the harness watches, such as the first side's blob, on one side only.)
// The heap blocks (whose addresses differ between the sides) are mapped only where a word is a pointer (`heap`): a
// drawn data word elsewhere may fall inside one on one side only (1 run in about 20 did, lane 261118j). This file's
// static ranges (tags 0x0b to 0x12) are at the same address on both sides and are always mapped.
inline bool StaticTag(uint32_t tag) { return tag >= 0x0b000000u && tag < 0x13000000u; }
inline uint32_t RangeRec(uint32_t v, bool heap = true)
{
    if (VtWord(v) != v) return VtWord(v);
    for (const auto &r : svcfx::gRanges)
        if ((heap || StaticTag(r.tag)) && v >= r.lo && v < r.hi) return r.tag | uint32_t(v - r.lo);
    for (const auto &r : svcfx::gRanges) // a block's end (a full vector's end and capacity)
        if ((heap || StaticTag(r.tag)) && v == r.hi) return r.tag | uint32_t(v - r.lo);
    return v;
}
// Whether the object's word at `offset` is one of its vectors' three pointers (the only heap pointers it holds).
inline bool PointerWord(const Kind &k, size_t offset)
{
    return (offset >= k.listeners && offset < k.listeners + 12) || (offset >= k.callbacks && offset < k.callbacks + 12);
}
inline void Dump(Blob &b, const void *p, size_t bytes, const Kind &k)
{
    const uint8_t *const q = static_cast<const uint8_t *>(p);
    for (size_t i = 0; i + 4 <= bytes; i += 4) b.push_back(RangeRec(Word(q + i), PointerWord(k, i)));
}
// A vector's words as records and its items.
inline void DumpVector(Blob &b, const uint8_t *at)
{
    const uint32_t first = Word(at), last = Word(at + 4);
    b.push_back(RangeRec(first)), b.push_back(RangeRec(last)), b.push_back(RangeRec(Word(at + 8)));
    if (first && last >= first && last - first < 0x1000 && RangeRec(first) != first)
        for (uint32_t p = first; p < last; p += 4) b.push_back(RangeRec(Word(reinterpret_cast<void *>(uintptr_t(p)))));
}
inline void Events(Blob &b) { b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end()); }

} // namespace atfx
