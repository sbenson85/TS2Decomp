// Differential test of nTSSG::cSceneManager::UpdateStats 0x2be9e0 (slot 15; src/sg/cSceneManager.cpp, lane 261126c).
//
// Each case builds one object per side with our constructor (0x528 bytes filled 0xcd, the stopwatch's Start stood in),
// sets the members UpdateStats reads, and calls the original on it with the image's vtable 0xdb5344 in its first word (so
// its virtual calls of slots 23 Tick, 29-31 Average/Min/MaxFrameMs reach the image's), ours with our vtable.
//
// The world (svcfx fakes, tests/ts_services_fixture.h); each fake's behaviour is read from the producer or consumer named:
//   - F(0) the realtime debug display (cache 0x10f51a0; read by 0x9c5afa, which, with the cache null, asks the framework
//     for 0x8414a2c2 / 0x6054a2fb and stores it): slot 5 IsVisible, a bool in al (upper bytes garbage).
//   - F(1) the framework (cell 0x10c9378, RZFramework 0x14323f): slot 5 GetSystemService(id, iid, out) answers, per
//     case, the display, the globals (0x7a3e667d / 0x7a3e566d, TSGlobals 0x20ddfb's request), the render
//     statistics F(2) (0x5c585701 / 0x5c5856f8), the Esper statistics F(3) (0x8d127822 / 0x6d1922a7; per fetch, by a
//     mask) and the common system F(4) (0x8af76dc8 / 0x4af76d8c), AddRef'd as cGZFramework's GetSystemService queries the
//     service, else leaves out alone and returns false.
//   - F(2) render statistics: slot 44 takes a counter's name (logged by its text: the two sides' literals differ) and
//     returns a seeded hash of it. F(3) Esper: slots 25, 30, 31 take one float each (logged as bits). No class in the
//     image answers either service; their branches are tested as written (beyond what the game reaches).
//   - F(4) the common system: slot 4 GetEffectsManager returns F(5) or null uncounted (cTSCommonSystem returns its member);
//     F(5) slot 35 PrintStats takes counter 7's string.
//   - F(6) the statistics traversal (mStatistics; Tick 0x2be6f0 calls slot 18 with the scene F(17) every 30th call):
//     slots 19-32 return seeded counts (cCustomStatisticsTraversal's field getters).
//   - F(7) the display list (detail object 0x10f9028, GetDetailObject 0xaead80): slot 35 TakeStats(out, reset) writes six
//     seeded words and returns out (cDisplayList::TakeStats copies its counters).
//   - F(8) the globals (cell 0x10cc288): slot 31 TestingCheatsEnabled (a bool in al, garbage above), slot 22 GetConfigurationChangeManager
//     returns the configuration change manager F(9) or null; F(9) slot 26 takes counter 9's interface.
//   - F(10) mStatsSink: slot 3 takes two floats.
//   - F(11) the graphic system (cache 0x10ca87c, GetCurrentDeviceCached 0x18ae40): slot 21 GetCurrentDevice returns 0 or -1,
//     slot 24 GetDevice(index) F(12); F(12) slot 18 GetResourceManager F(13); F(13) slot 9 GetResources writes the range
//     {cursor F(14), begin F(15), end F(16)} through its hidden return pointer, each AddRef'd (cDeviceResourceManagerDX's
//     GetResources makes counted iterators), and returns it. The iterators' position is value[0]: slot 4 IsEqual(other)
//     compares positions (a bool in al), slot 5 Get returns resource F(18 + position), slot 6 Next steps.
//   - F(18..23) device resources: slot 0 QueryInterface(iid, out) answers the iids in value[0]'s mask (bit i for the i-th
//     of c9714531 5b840091 cc433302 e944343d 694312a3 bb813fed 5b7a96c6 fb7a964e) with itself AddRef'd, a bool in al;
//     slot 7 GetMemorySize returns value[1].
//   - Counters 1-10's strings get a table of two slots (both sides the same): 31 Sprintf (__cdecl varargs) logs the
//     counter, the format's text and the arguments it names (%f as the double's bits, the rest as words); 19
//     Append(const cIGZString&) logs the counter, the argument and the argument's text (read from cRZString's layout).
// Stood in (both sides): the stopwatch's ElapsedAsFloat 0x1c9368 (shape::StandIn; the frame's ms for mFrameWatch, the
// second's elapsed for mSecondWatch). Patched in the image (so both the original and our OriginalFunction<> calls reach
// them): the stopwatch's restart 0x1c95ec (mStart set to a count of calls, the accumulated count zeroed), the memory
// snapshot 0x1bbf19 (a bool in al per case) and its getters 0x1bc1d2 / 0x1bc274 / 0x1bc1bd (seeded words). operator new
// (the image's 0x824632, ours) is malloc filled 0xcd; deletes are recorded (shape::DeleteRecorder).
//
// The gates (thread-safe statics in the original: guard 0x10d92c8 / 0x10d92d0 / 0x10d92d8, value 0x10d92c4 / 0x10d92cc /
// 0x10d92d4; ours cSceneManager::sRenderStats / sTestingCheats / sEsperStats) start fresh, settled off or settled on. The
// spinner (0xffce38; ours sSpinner) starts at each of its three states or another character, the tick counter
// 0x10d92dc at 0, 29 or others.
//
// Boundaries planted: the frame's ms (ms * 0.001 one float step either side of the epsilon 0xda1a28, its negatives, 0,
// NaN, 2^63 and beyond for the signed conversion), the frame times' average (sums 0, 1, -1, overflowing), the second's
// elapsed (1.0 and one step either side, NaN, 0), the ring index (98, 99, 0), the sample count (0, 999, 1000, 1001, 4000,
// 2^32, 2^32 + 704: 64-bit modulo, 32-bit index), the cache counts (0, top bit, a wrapping sum), every resource iid alone,
// none and several, the device index -1, the snapshot false, the page faults wrapping.
//
// Compared: every word of the object (the vtable as "this side's own", pointers normalised, the samples vector as size,
// capacity and contents), the gates, the spinner, the tick counter, every logged call in order, the deletes (the block
// as "the old samples buffer" and the size), every fake's reference count and value words.
//
// Narrowing (docs/lane/test.md): with the render statistics and testing cheats both on, counter 5's cache hit rate is
// not compared: the original reads two stack words it never wrote there (an output the original does not determine; the
// second check below runs the original twice over differently filled stacks and shows the argument changes).
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "hook/hooks.h" // MemberAddress
#include "rz/cRZStopwatch.h"
#include "sg/cSceneManager.h"

#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace svcfx;
using nTSSG::cSceneManager;
using nTSSG::cSceneManagerAdapters;

constexpr uint32_t kObjectSize = 0x528;
constexpr uint32_t kGameVTable = 0xdb5344;
constexpr uint32_t kTickCounter = 0x10d92dc;
// The original's globals behind cSceneManager's statistics gates and spinner.
constexpr uint32_t kRenderStatsGuardRva = 0x10d92c8, kRenderStatsRva = 0x10d92c4;
constexpr uint32_t kTestingCheatsGuardRva = 0x10d92d0, kTestingCheatsRva = 0x10d92cc;
constexpr uint32_t kEsperStatsGuardRva = 0x10d92d8, kEsperStatsRva = 0x10d92d4;
constexpr uint32_t kSpinnerRva = 0xffce38;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kDisplayCache = 0x10f51a0;
constexpr uint32_t kGlobalsCell = 0x10cc288;
constexpr uint32_t kDetailCell = 0x10f9028;
constexpr uint32_t kGraphicCache = 0x10ca87c;
constexpr uint32_t kEpsilonRva = 0xda1a28;

enum : uint32_t {
    evStart = 0xa0,
    evElapsed,
    evRestart,
    evSnapshot,
    evWorkingSet,
    evPagefile,
    evFaults,
    evSprintf,
    evAppend,
    evName,
    evService,
    evDelete,
};
enum : unsigned {
    fDisplay = 0,
    fFramework,
    fRender,
    fEsper,
    fCommon,
    fEffects,
    fStatistics,
    fList,
    fGlobals,
    fConfig,
    fRef520,
    fGraphics,
    fDevice,
    fManager,
    fCursor,
    fBegin,
    fEnd,
    fScene,
    fResource0 = 18,
    kResources = 6,
};

constexpr uint32_t kResourceIids[8] = {0xc9714531, 0x5b840091, 0xcc433302, 0xe944343d,
                                       0x694312a3, 0xbb813fed, 0x5b7a96c6, 0xfb7a964e};

// The gates' starting states.
enum Gate : uint32_t { kFresh, kOff, kOn };

struct Case {
    Gate gate[3]; // render, cheats, Esper
    bool framework, displayCached, displayAnswered, visible;
    bool renderAnswered, globalsCell, globalsAnswered, cheatsValue, commonAnswered, effects, config, ref520;
    uint32_t esperMask; // per Esper fetch (bit k: the k-th fetch is answered)
    float ms, elapsed;
    int32_t deviceIndex;
    bool snapshot;
    uint32_t resources;
    uint32_t masks[kResources], sizes[kResources];
    uint32_t tick;
    char spinner;
    uint32_t ring;
    bool sampling;
    uint64_t sampleCount;
    uint32_t sampleSize, sampleSlack;
    uint64_t times[100];
    uint32_t list[6];
    int32_t counts[14];
    uint32_t renderSeed;
    uint32_t mLastPageFaults, workingSet, pagefile, faults;
    // Derived.
    bool renderOn, cheatsOn, skipHitRate;
};

Case gCase;
uint8_t *gObject;
uint32_t gEsperFetches;
uint32_t gRestarts;
void *gCounterVT[96];

// ---- fakes ----------------------------------------------------------------------------------------------------------

uint32_t Bool(bool b) { return 0x5a5a5a00u | (b ? 1u : 0u); }

uint32_t SystemService(Obj *, uint32_t *a)
{
    Obj *object = nullptr;
    const uint32_t id = a[0], iid = a[1];
    if (id == 0x8414a2c2 && iid == 0x6054a2fb) object = gCase.displayAnswered ? &F(fDisplay) : nullptr;
    else if (id == 0x7a3e667d && iid == 0x7a3e566d) object = gCase.globalsAnswered ? &F(fGlobals) : nullptr;
    else if (id == 0x5c585701 && iid == 0x5c5856f8) object = gCase.renderAnswered ? &F(fRender) : nullptr;
    else if (id == 0x8d127822 && iid == 0x6d1922a7) object = gCase.esperMask >> gEsperFetches++ & 1 ? &F(fEsper) : nullptr;
    else if (id == 0x8af76dc8 && iid == 0x4af76d8c) object = gCase.commonAnswered ? &F(fCommon) : nullptr;
    else Ev(evService), Ev(0xbad);
    if (!object) return 0;
    ++object->refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = object;
    return 1;
}

uint32_t IsVisible(Obj *, uint32_t *) { return Bool(gCase.visible); }

uint32_t RenderCounter(Obj *, uint32_t *a)
{
    const char *name = reinterpret_cast<const char *>(uintptr_t(a[0]));
    uint32_t hash = gCase.renderSeed;
    Ev(evName);
    for (const char *p = name; *p; ++p) Ev(uint8_t(*p)), hash = hash * 31 + uint8_t(*p);
    return hash;
}

uint32_t TakeStats(Obj *, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gCase.list, sizeof(gCase.list));
    return a[0];
}

uint32_t TestingCheats(Obj *, uint32_t *) { return Bool(gCase.cheatsValue); }

uint32_t GetResources(Obj *, uint32_t *a)
{
    auto *range = reinterpret_cast<Obj **>(uintptr_t(a[0]));
    range[0] = &F(fCursor), range[1] = &F(fBegin), range[2] = &F(fEnd);
    for (int i = 0; i < 3; ++i) ++range[i]->refs;
    return a[0];
}

uint32_t IsEqual(Obj *self, uint32_t *a)
{
    return Bool(self->value[0] == reinterpret_cast<Obj *>(uintptr_t(a[0]))->value[0]);
}
uint32_t IteratorGet(Obj *self, uint32_t *) { return P(&F(fResource0 + self->value[0] % kResources)); }
uint32_t IteratorNext(Obj *self, uint32_t *) { return ++self->value[0], 0; }

uint32_t ResourceQuery(Obj *self, uint32_t *a)
{
    for (unsigned i = 0; i < 8; ++i) {
        if (a[0] != kResourceIids[i] || !(self->value[0] >> i & 1)) continue;
        ++self->refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = self;
        return Bool(true);
    }
    return Bool(false);
}
uint32_t ResourceSize(Obj *self, uint32_t *) { return self->value[1]; }

// The counter of a string pointer (its index in mCounters), or 99.
uint32_t CounterOf(const void *p)
{
    const uint32_t off = P(p) - P(gObject);
    return off >= 0x48 && off < 0x48 + 11 * 0x20 && (off - 0x48) % 0x20 == 0 ? (off - 0x48) / 0x20 : 99;
}

void LogText(const char *text)
{
    const size_t length = std::strlen(text);
    Ev(uint32_t(length));
    for (size_t i = 0; i < length; i += 4) {
        uint32_t word = 0;
        std::memcpy(&word, text + i, length - i < 4 ? length - i : 4);
        Ev(word);
    }
}

// cIGZString slot 31 (cRZString::Sprintf's shape): the format's arguments by its conversions.
void *__cdecl CounterSprintf(void *self, const char *format, ...)
{
    const uint32_t counter = CounterOf(self);
    Ev(evSprintf), Ev(Norm(P(self))), Ev(counter);
    LogText(format);
    va_list args;
    va_start(args, format);
    unsigned argument = 0;
    for (const char *p = format; *p; ++p) {
        if (*p != '%') continue;
        ++p;
        while (*p && std::strchr("-+ #0123456789.", *p)) ++p;
        if (*p == 'f') {
            const double d = va_arg(args, double);
            uint32_t bits[2];
            std::memcpy(bits, &d, 8);
            if (gCase.skipHitRate && counter == 5 && argument == 3) Ev(0x5c1d0000), Ev(0x5c1d0000);
            else Ev(bits[0]), Ev(bits[1]);
        } else {
            Ev(va_arg(args, uint32_t));
        }
        ++argument;
    }
    va_end(args);
    return self;
}

// cIGZString slot 19: Append(const cIGZString &) (thiscall), the argument's text from cRZString's layout (size +0x14,
// capacity +0x18, the text inline at +4 up to 15 characters, else pointed to from +4).
void *__fastcall CounterAppend(void *self, void *, const void *other)
{
    Ev(evAppend), Ev(Norm(P(self))), Ev(CounterOf(self)), Ev(Norm(P(other))), Ev(CounterOf(other));
    const auto *o = static_cast<const uint8_t *>(other);
    uint32_t size, capacity;
    std::memcpy(&size, o + 0x14, 4);
    std::memcpy(&capacity, o + 0x18, 4);
    const char *text = capacity <= 15 ? reinterpret_cast<const char *>(o + 4)
                                      : *reinterpret_cast<const char *const *>(o + 4);
    Ev(size);
    for (uint32_t i = 0; i < size && i < 256; ++i) Ev(uint8_t(text[i]));
    return self;
}

// ---- stand-ins ------------------------------------------------------------------------------------------------------

void __fastcall StandStart(cRZStopwatch *watch, void *)
{
    Ev(evStart), Ev(Norm(P(watch)));
    watch->mStart = 0x100000000ull + ++gRestarts;
}

void __fastcall StandElapsed(const cRZStopwatch *watch, void *, float *out)
{
    const uint32_t off = P(watch) - P(gObject);
    Ev(evElapsed), Ev(Norm(P(watch))), Ev(Norm(P(out)));
    *out = off == 0x30 ? gCase.ms : off == 0x4e8 ? gCase.elapsed : 12345.0f;
}

// 0x1c95ec: start = now, the accumulated count (+0x10) cleared.
void __fastcall StandRestart(uint8_t *watch, void *)
{
    Ev(evRestart), Ev(Norm(P(watch)));
    const uint64_t start = 0x200000000ull + ++gRestarts, zero = 0;
    std::memcpy(watch + 8, &start, 8);
    std::memcpy(watch + 0x10, &zero, 8);
}

uint32_t __fastcall StandSnapshot(void *self, void *, void *out)
{
    Ev(evSnapshot), Ev(Norm(P(self))), Ev(P(out));
    return Bool(gCase.snapshot);
}
uint32_t __fastcall StandWorkingSet(void *self, void *) { return Ev(evWorkingSet), Ev(Norm(P(self))), gCase.workingSet; }
uint32_t __fastcall StandPagefile(void *self, void *) { return Ev(evPagefile), Ev(Norm(P(self))), gCase.pagefile; }
uint32_t __fastcall StandFaults(void *self, void *) { return Ev(evFaults), Ev(Norm(P(self))), gCase.faults; }

void *__cdecl FilledNew(size_t size)
{
    void *p = std::malloc(size ? size : 1);
    if (!p) std::abort();
    std::memset(p, 0xcd, size);
    return p;
}

// ---- the object -----------------------------------------------------------------------------------------------------

template <class R, class... A> R Call(void *object, unsigned slot, A... a)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void ***>(object))[slot])(object, a...);
}

uint32_t Word(const uint8_t *m, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, m + off, 4);
    return w;
}

// The kind of each word: pointers at 8, 0xc (scene, viewer), 0x10 (the deque's proxy), 0x14 (its map), 0x51c, 0x520;
// the vtable and the samples vector (0x1ac..0x1b4) are logged on their own; the rest data (the counters' tables are the
// test's one table on both sides).
std::string Kinds()
{
    std::string k(kObjectSize / 4, 'd');
    for (uint32_t off : {0x8u, 0xcu, 0x10u, 0x14u, 0x51cu, 0x520u}) k[off / 4] = 'p';
    for (uint32_t off : {0x0u, 0x1acu, 0x1b0u, 0x1b4u, 0x500u}) k[off / 4] = 'x';
    return k;
}

// The block a vector's buffer was allocated as: MSVC's allocator (the game's and ours) over-allocates buffers of 4 KB or
// more and aligns them to 32 bytes, keeping the block's address in the word before (the delete gets the block).
uint32_t BlockOf(uint32_t begin, uint32_t capacityBytes)
{
    return begin && capacityBytes >= 4096 ? reinterpret_cast<const uint32_t *>(uintptr_t(begin))[-1] : begin;
}

// The memory statistics member's vtable (0x500): our class's on both sides (Build constructs both objects with our
// constructor and swaps only the object's own table).
bool KeptMemoryVTable(const uint8_t *m)
{
    const rz::cRZProcessMemoryInfo ours;
    return Word(m, 0x500) == Word(reinterpret_cast<const uint8_t *>(&ours), 0);
}

void Capture(Blob &o, const uint8_t *m, const void *ownVT, uint32_t oldSamples)
{
    static const std::string kinds = Kinds();
    o.push_back(0xcafe);
    o.push_back(reinterpret_cast<const void *>(uintptr_t(Word(m, 0))) == ownVT);
    o.push_back(KeptMemoryVTable(m));
    for (uint32_t off = 4; off < kObjectSize; off += 4) Field(o, Word(m, off), kinds.c_str(), off);
    const uint32_t begin = Word(m, 0x1ac), end = Word(m, 0x1b0), capacity = Word(m, 0x1b4);
    // (the buffer as "the same as before" or not: a new one's address within its block follows malloc's alignment)
    o.push_back(begin == oldSamples);
    o.push_back((end - begin) / 8);
    o.push_back((capacity - begin) / 8);
    for (uint32_t p = begin; p < end; p += 4) o.push_back(*reinterpret_cast<const uint32_t *>(uintptr_t(p)));
    o.push_back(*GameAddress<uint32_t>(kTickCounter));
    CaptureFakes(o);
}

// Our class's vtable (read from a probe object built and destroyed once), for VirtualMemberCode.
void *const *OurVTable()
{
    static void *const *vt = [] {
        alignas(8) static unsigned char probe[sizeof(cSceneManager)];
        auto *m = new (probe) cSceneManager;
        void *const *v = *reinterpret_cast<void *const *const *>(m);
        m->~cSceneManager();
        return v;
    }();
    return vt;
}

// The gates, the spinner and the tick counter on both sides, restored at the end.
struct Statics {
    difftest::Context &ctx;
    static constexpr uint32_t kGuards[3] = {kRenderStatsGuardRva, kTestingCheatsGuardRva,
                                            kEsperStatsGuardRva};
    static constexpr uint32_t kValues[3] = {kRenderStatsRva, kTestingCheatsRva,
                                            kEsperStatsRva};
    static cSceneManager::StatsGate &Ours(int i)
    {
        return i == 0 ? cSceneManager::sRenderStats : i == 1 ? cSceneManager::sTestingCheats : cSceneManager::sEsperStats;
    }
    int32_t savedGuard[3];
    uint32_t savedValue[3];
    cSceneManager::StatsGate savedOurs[3];
    char savedSpinner, savedOurSpinner;
    explicit Statics(difftest::Context &c) : ctx(c)
    {
        for (int i = 0; i < 3; ++i) {
            savedGuard[i] = *ctx.image.At<int32_t>(kGuards[i]);
            savedValue[i] = *ctx.image.At<uint32_t>(kValues[i]);
            savedOurs[i] = Ours(i);
        }
        savedSpinner = *ctx.image.At<char>(kSpinnerRva);
        savedOurSpinner = cSceneManager::sSpinner;
    }
    ~Statics()
    {
        for (int i = 0; i < 3; ++i) {
            *ctx.image.At<int32_t>(kGuards[i]) = savedGuard[i];
            *ctx.image.At<uint32_t>(kValues[i]) = savedValue[i];
            Ours(i) = savedOurs[i];
        }
        *ctx.image.At<char>(kSpinnerRva) = savedSpinner;
        cSceneManager::sSpinner = savedOurSpinner;
    }
    // A settled gate: guard INT_MIN (never newer than the thread's epoch: the header's fast path) and the flag; a fresh
    // one: guard 0 (the header claims it), the flag filled.
    void Prepare(int side)
    {
        for (int i = 0; i < 3; ++i) {
            const Gate g = gCase.gate[i];
            if (side == 0) {
                *ctx.image.At<int32_t>(kGuards[i]) = g == kFresh ? 0 : INT_MIN;
                *ctx.image.At<uint8_t>(kValues[i]) = g == kOn ? 1 : g == kOff ? 0 : 0xcd;
            } else {
                Ours(i) = {g != kFresh, g == kOn};
            }
        }
        if (side == 0) *ctx.image.At<char>(kSpinnerRva) = gCase.spinner;
        else cSceneManager::sSpinner = gCase.spinner;
    }
    void Capture(Blob &o, int side)
    {
        o.push_back(0x6a7e);
        for (int i = 0; i < 3; ++i) {
            if (side == 0) {
                const bool ready = *ctx.image.At<int32_t>(kGuards[i]) != 0;
                o.push_back(ready);
                o.push_back(ready ? *ctx.image.At<uint8_t>(kValues[i]) : 0xcd);
            } else {
                o.push_back(Ours(i).ready);
                o.push_back(Ours(i).ready ? uint32_t(Ours(i).on) : 0xcd);
            }
        }
        o.push_back(uint8_t(side == 0 ? *ctx.image.At<char>(kSpinnerRva) : cSceneManager::sSpinner));
    }
};

struct Fixture {
    Globals globals;
    void *const *ourVT = OurVTable(); // (before the Start stand-in: the probe's Start is the real one)
    shape::StandIn start{0x1c982b, shape::MemberCode(&cRZStopwatch::Start), &StandStart};
    shape::StandIn elapsed{0x1c9368u, &cRZStopwatch::ElapsedAsFloat, &StandElapsed};
    shape::StandIn restart{0x1c95ec, &cRZStopwatch::Restart, &StandRestart};
    shape::CodePatch snapshot{0x1bbf19u, reinterpret_cast<const void *>(&StandSnapshot)};
    shape::CodePatch workingSet{0x1bc1d2u, reinterpret_cast<const void *>(&StandWorkingSet)};
    shape::CodePatch pagefile{0x1bc274u, reinterpret_cast<const void *>(&StandPagefile)};
    shape::CodePatch faults{0x1bc1bdu, reinterpret_cast<const void *>(&StandFaults)};
    shape::CodePatch ourSnapshot{MemberAddress(&rz::cRZProcessMemoryInfo::Snapshot),
                                 reinterpret_cast<const void *>(&StandSnapshot)};
    shape::CodePatch ourWorkingSet{MemberAddress(&rz::cRZProcessMemoryInfo::WorkingSetBytes),
                                   reinterpret_cast<const void *>(&StandWorkingSet)};
    shape::CodePatch ourPagefile{MemberAddress(&rz::cRZProcessMemoryInfo::PagefileBytes),
                                 reinterpret_cast<const void *>(&StandPagefile)};
    shape::CodePatch ourFaults{MemberAddress(&rz::cRZProcessMemoryInfo::PageFaultCount),
                               reinterpret_cast<const void *>(&StandFaults)};
    shape::CodePatch imageNew{0x824632u, reinterpret_cast<const void *>(&FilledNew)};
    shape::CodePatch ourNew{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                            reinterpret_cast<const void *>(&FilledNew)};
    shape::DeleteRecorder deletes;
    Fixture()
    {
        // Every cell this test sets, remembered once (restored at the end).
        for (uint32_t rva : {kFrameworkCell, kDisplayCache, kGlobalsCell, kDetailCell, kGraphicCache, kTickCounter})
            globals.SetWord(rva, *GameAddress<uint32_t>(rva));
    }
};

// ---- the cases ------------------------------------------------------------------------------------------------------

float Step(float f, int steps)
{
    for (; steps > 0; --steps) f = std::nextafter(f, std::numeric_limits<float>::infinity());
    for (; steps < 0; ++steps) f = std::nextafter(f, -std::numeric_limits<float>::infinity());
    return f;
}

// The ms whose ms * 0.001f is the epsilon's float step `steps` away (searched near eps / 0.001).
float MsAtEpsilon(int steps)
{
    const float eps = *GameAddress<const float>(kEpsilonRva);
    const float target = Step(eps, steps);
    float ms = target / 0.001f;
    for (int i = 0; i < 64 && ms * 0.001f < target; ++i) ms = Step(ms, 1);
    for (int i = 0; i < 64 && ms * 0.001f > target; ++i) ms = Step(ms, -1);
    return ms;
}

uint64_t U64(std::mt19937 &g) { return uint64_t(g()) << 32 | g(); }

Case Draw(uint32_t seed)
{
    std::mt19937 g(seed * 2654435761u + 0x2be9e0u);
    Case c{};
    for (Gate &gate : c.gate) gate = Gate(g() % 3);
    // The game's own world half the time: no render or Esper service.
    const bool gameWorld = g() % 2 == 0;
    c.framework = g() % 10 != 0;
    c.displayCached = g() % 4 != 0;
    c.displayAnswered = g() % 3 != 0;
    c.visible = g() % 2 == 0;
    c.renderAnswered = !gameWorld && g() % 2 == 0;
    c.globalsCell = g() % 3 != 0;
    c.globalsAnswered = g() % 2 == 0;
    c.cheatsValue = g() % 2 == 0;
    c.commonAnswered = g() % 4 != 0;
    c.effects = g() % 3 != 0;
    c.config = g() % 3 != 0;
    c.ref520 = g() % 2 == 0;
    c.esperMask = gameWorld ? 0 : g() % 16;
    if (gameWorld) {
        if (c.gate[0] == kOn) c.gate[0] = kOff;
        if (c.gate[2] == kOn) c.gate[2] = kOff;
    }
    // What the original can run without calling through a null: the framework for the displayed cache's fetch and a
    // render service a settled-on gate uses; the globals for a fresh cheats gate; the common system when cheats are on.
    if (!c.framework) {
        if (c.gate[0] == kOn) c.gate[0] = kOff;
        if (c.gate[1] == kOn) c.gate[1] = kOff;
        if (c.gate[1] == kFresh) c.globalsCell = true, c.cheatsValue = false;
        c.displayCached = true;
    } else {
        if (c.gate[0] == kOn) c.renderAnswered = true;
        if (c.gate[1] == kFresh && !c.globalsCell) c.globalsAnswered = true;
    }
    c.renderOn = c.gate[0] == kOn || (c.gate[0] == kFresh && c.framework && c.renderAnswered);
    c.cheatsOn = c.gate[1] == kOn || (c.gate[1] == kFresh && c.cheatsValue);
    if (c.cheatsOn) c.commonAnswered = true;
    c.skipHitRate = c.renderOn && c.cheatsOn;

    // The frame's ms.
    static const float kMs[] = {16.6f, 0.0f, -0.0f, -1.5f, 33.25f, 0.4f, 1e-30f, 9.2233715e18f, 9.223372e18f, 1e20f,
                                -9.223373e18f, std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity(), 1000.0f, 1e6f};
    switch (g() % 4) {
    case 0: c.ms = kMs[g() % (sizeof(kMs) / sizeof(kMs[0]))]; break;
    case 1: c.ms = MsAtEpsilon(int(g() % 5) - 2) * (g() % 2 ? 1.0f : -1.0f); break;
    default: c.ms = float(g() % 100000) / 1000.0f; break;
    }
    static const float kElapsed[] = {1.0f, 1.0000001f, 0.99999994f, 0.0f, 5.0f, -3.0f,
                                     std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()};
    c.elapsed = g() % 2 ? kElapsed[g() % 8] : float(g() % 3000) / 1000.0f;
    c.deviceIndex = g() % 4 == 0 ? -1 : int32_t(g() % 3);
    c.snapshot = g() % 4 != 0;
    c.resources = g() % (kResources + 1);
    for (unsigned i = 0; i < kResources; ++i) {
        const unsigned k = g() % 4;
        c.masks[i] = k == 0 ? 0 : k == 3 ? g() & 0xff : 1u << (g() % 8);
        c.sizes[i] = g() % 5 == 0 ? g() : g() % 0x400000;
    }
    static const uint32_t kTicks[] = {0, 29, 1, 15};
    c.tick = g() % 2 ? kTicks[g() % 4] : g() % 30;
    static const char kSpinners[] = {'-', '\\', '/', 'x'};
    c.spinner = kSpinners[g() % 4];
    static const uint32_t kRing[] = {0, 98, 99, 50};
    c.ring = g() % 2 ? kRing[g() % 4] : g() % 100;
    c.sampling = g() % 3 != 0;
    static const uint64_t kCounts[] = {0, 999, 1000, 1001, 2000, 4000, 0x100000000ull, 0x100000000ull + 704};
    c.sampleCount = g() % 2 ? kCounts[g() % 8] : g() % 5000;
    const uint32_t low = uint32_t(c.sampleCount);
    if (c.sampleCount % 1000 == 0) c.sampleSize = g() % 3 == 0 ? g() % 3000 : low;
    else c.sampleSize = (low / 1000 + 1) * 1000 + (g() % 3 == 0 ? g() % 500 : 0);
    c.sampleSlack = g() % 2 ? g() % 1500 : 0;
    switch (g() % 6) {
    case 0: break; // all zero
    case 1: c.times[g() % 100] = 1; break;
    case 2: c.times[g() % 100] = ~0ull; break;
    case 3:
        for (uint64_t &t : c.times) t = 0x7000000000000000ull + g();
        break;
    case 4:
        for (uint64_t &t : c.times) t = g() % 5 == 0 ? U64(g) : g() % 200000;
        break;
    default:
        for (uint64_t &t : c.times) t = g() % 200000;
        break;
    }
    for (uint32_t &w : c.list) w = g() % 3 == 0 ? g() : g() % 1000;
    switch (g() % 5) {
    case 0: c.list[2] = 0; break;
    case 1: c.list[2] = 0x80000000u | g(), c.list[3] = g() % 1000; break;
    case 2: c.list[2] = 0xf0000000u, c.list[3] = 0x20000000u; break;
    case 3: c.list[2] = 1, c.list[3] = 0; break;
    default: break;
    }
    for (int32_t &n : c.counts) n = g() % 4 == 0 ? int32_t(g()) : int32_t(g() % 2000) - 100;
    c.renderSeed = g();
    c.mLastPageFaults = g() % 3 == 0 ? 0xfffffff0u : g() % 100000;
    c.workingSet = g();
    c.pagefile = g();
    c.faults = g() % 3 == 0 ? 5 : g() % 200000;
    return c;
}

// Every fake as each side starts.
void World()
{
    ResetAll();
    gEv.reserve(1u << 16); // (the log must not reallocate during a side: its deletes would be recorded)
    gEsperFetches = 0;
    gRestarts = 0;
    F(fDisplay).Set(5, "", 0, &IsVisible);
    F(fFramework).Set(5, "ddp", 0, &SystemService);
    F(fRender).Set(44, "x", 0, &RenderCounter); // (the name's text is logged by the custom)
    for (unsigned s : {25u, 30u, 31u}) F(fEsper).Set(s, "d");
    F(fCommon).Set(4, "", gCase.effects ? P(&F(fEffects)) : 0u);
    F(fEffects).Set(35, "p");
    F(fStatistics).Set(18, "p");
    for (unsigned s = 19; s <= 32; ++s) F(fStatistics).Set(s, "", uint32_t(gCase.counts[s - 19]));
    F(fList).Set(35, "pd", 0, &TakeStats);
    F(fGlobals).Set(31, "", 0, &TestingCheats);
    F(fGlobals).Set(22, "", gCase.config ? P(&F(fConfig)) : 0u);
    F(fConfig).Set(26, "p");
    F(fRef520).Set(3, "dd");
    F(fGraphics).Set(21, "", uint32_t(gCase.deviceIndex));
    F(fGraphics).Set(24, "d", &F(fDevice));
    F(fDevice).Set(18, "", &F(fManager));
    F(fManager).Set(9, "p", 0, &GetResources);
    for (unsigned i : {fCursor, fBegin, fEnd}) {
        F(i).Set(4, "p", 0, &IsEqual);
        F(i).Set(5, "", 0, &IteratorGet);
        F(i).Set(6, "", 0, &IteratorNext);
        F(i).Values("d");
    }
    F(fCursor).value[0] = F(fBegin).value[0] = 0;
    F(fEnd).value[0] = gCase.resources;
    for (unsigned i = 0; i < kResources; ++i) {
        Obj &r = F(fResource0 + i);
        r.Set(0, "dp", 0, &ResourceQuery);
        r.Set(7, "", 0, &ResourceSize);
        r.Values("dd");
        r.value[0] = gCase.masks[i];
        r.value[1] = gCase.sizes[i];
    }
    for (unsigned s = 0; s < 96; ++s) gCounterVT[s] = nullptr;
    gCounterVT[19] = reinterpret_cast<void *>(&CounterAppend);
    gCounterVT[31] = reinterpret_cast<void *>(&CounterSprintf);
}

void Cells()
{
    *GameAddress<uint32_t>(kFrameworkCell) = gCase.framework ? P(&F(fFramework)) : 0;
    *GameAddress<uint32_t>(kDisplayCache) = gCase.displayCached ? P(&F(fDisplay)) : 0;
    *GameAddress<uint32_t>(kGlobalsCell) = gCase.globalsCell ? P(&F(fGlobals)) : 0;
    *GameAddress<uint32_t>(kDetailCell) = P(&F(fList));
    *GameAddress<uint32_t>(kGraphicCache) = P(&F(fGraphics));
    *GameAddress<uint32_t>(kTickCounter) = gCase.tick;
}

// Builds the object (our constructor) and sets the members UpdateStats reads. Returns the counters' own tables.
uint8_t *Build(uint32_t (&savedVT)[11])
{
    auto *m = static_cast<uint8_t *>(::operator new(kObjectSize));
    cSceneManagerAdapters::Construct(m, nullptr);
    AddRange(m, kObjectSize, 0x7a000000);
    auto *sm = reinterpret_cast<cSceneManager *>(m);
    const uint32_t words[] = {P(&F(fScene)), P(&F(fStatistics)), gCase.ref520 ? P(&F(fRef520)) : 0u};
    std::memcpy(m + 0x8, &words[0], 4);
    std::memcpy(m + 0x51c, &words[1], 4);
    std::memcpy(m + 0x520, &words[2], 4);
    std::memcpy(sm->mTimes, gCase.times, sizeof(gCase.times));
    sm->mFrameIndex = gCase.ring;
    sm->mSamplesReset = gCase.sampling;
    sm->mSampleCount = gCase.sampleCount;
    sm->mLastPageFaults = gCase.mLastPageFaults;
    sm->mSamples.reserve(gCase.sampleSize + gCase.sampleSlack);
    sm->mSamples.resize(gCase.sampleSize);
    for (uint32_t i = 0; i < gCase.sampleSize; ++i) sm->mSamples[i] = 0x5a000000ull * i + 7;
    sm->mCounters[10].s.mString = "old";
    for (int i = 0; i < 11; ++i) {
        savedVT[i] = Word(m, 0x48 + 0x20 * i);
        if (i >= 1) {
            const uint32_t vt = P(gCounterVT);
            std::memcpy(m + 0x48 + 0x20 * i, &vt, 4);
        }
    }
    return m;
}

void Destroy(uint8_t *m, const uint32_t (&savedVT)[11], void *const *ourVT)
{
    for (int i = 0; i < 11; ++i) std::memcpy(m + 0x48 + 0x20 * i, &savedVT[i], 4);
    const uint32_t vt = P(ourVT), zero = 0;
    std::memcpy(m, &vt, 4);
    for (uint32_t off : {0x8u, 0xcu, 0x51cu, 0x520u}) std::memcpy(m + off, &zero, 4);
    Call<void *>(m, 28, 1u);
}

// Leaves `fill` in the next 16 KB of stack (the original's frame reads two words of it it never wrote).
__declspec(noinline) void FillStack(uint8_t fill)
{
    volatile uint8_t buffer[16384];
    for (uint32_t i = 0; i < sizeof(buffer); ++i) buffer[i] = fill;
}

} // namespace

DIFF_TEST(sg_scene_manager_update_stats, 0x2be9e0)
{
    Fixture fixture;
    Statics statics(ctx);
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x2be9e0);
    void *const gameVT = GameAddress<void>(kGameVTable);
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        gCase = Draw(seed);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            World();
            Cells();
            statics.Prepare(side);
            uint32_t savedVT[11];
            uint8_t *m = Build(savedVT);
            gObject = m;
            const uint32_t oldSamples = Word(m, 0x1ac);
            const uint32_t oldBlock = BlockOf(oldSamples, Word(m, 0x1b4) - oldSamples);
            void *const ownVT = side ? static_cast<void *>(const_cast<void **>(fixture.ourVT)) : gameVT;
            {
                const uint32_t vt = P(ownVT);
                std::memcpy(m, &vt, 4);
            }
            ctx.Mark(side ? "ours" : "original");
            fixture.deletes.Begin();
            if (side) reinterpret_cast<cSceneManager *>(m)->UpdateStats();
            else original(m);
            fixture.deletes.End();
            ctx.Mark("after");
            Blob &o = outcome[side];
            Capture(o, m, ownVT, oldSamples);
            statics.Capture(o, side);
            o.insert(o.end(), gEv.begin(), gEv.end());
            o.push_back(evDelete);
            o.push_back(uint32_t(fixture.deletes.Count()));
            for (int d = 0; d < fixture.deletes.Count(); ++d) {
                o.push_back(P(fixture.deletes.At(d).block) == oldBlock);
                o.push_back(fixture.deletes.At(d).size);
            }
            fixture.deletes.Release();
            Destroy(m, savedVT, fixture.ourVT);
        }
        Same(ctx, outcome[0], outcome[1], "update stats", seed);
    }

    // The narrowing's evidence: with the render statistics and testing cheats on, the original's hit rate (counter 5's
    // fourth argument) follows whatever the stack held (filled 0x00, then 0x11), so it is not compared above.
    {
        gCase = Draw(0);
        Case &c = gCase;
        c.gate[0] = c.gate[1] = kOn;
        c.gate[2] = kOff;
        c.framework = c.renderAnswered = c.commonAnswered = c.displayCached = true;
        c.renderOn = c.cheatsOn = true;
        c.skipHitRate = false;
        c.list[2] = c.list[3] = 0;
        uint32_t rate[2][2] = {};
        for (int run = 0; run < 2; ++run) {
            World();
            Cells();
            statics.Prepare(0);
            uint32_t savedVT[11];
            uint8_t *m = Build(savedVT);
            gObject = m;
            const uint32_t vt = P(gameVT);
            std::memcpy(m, &vt, 4);
            fixture.deletes.Begin();
            FillStack(run ? 0x11 : 0x00);
            original(m);
            fixture.deletes.End();
            fixture.deletes.Release();
            // Find counter 5's Sprintf in the log: evSprintf, record, 5, length, the format's words, then the arguments.
            for (size_t i = 0; i + 3 < gEv.size(); ++i) {
                if (gEv[i] != evSprintf || gEv[i + 2] != 5) continue;
                const size_t args = i + 4 + (gEv[i + 3] + 3) / 4;
                rate[run][0] = gEv[args + 3], rate[run][1] = gEv[args + 4];
                break;
            }
            Destroy(m, savedVT, fixture.ourVT);
        }
        if (rate[0][0] == rate[1][0] && rate[0][1] == rate[1][1])
            ctx.Fail("the original's hit rate with render statistics on did not change with the stack (%08x%08x): the "
                     "narrowing has no evidence",
                     rate[0][1], rate[0][0]);
    }
}
