// Differential test of nTSSG::cSceneManager as a whole class (src/sg/cSceneManager.cpp, lane 261123j): the factory
// 0x2be660, the constructor 0x2bd480, every slot of the vtable 0xdb5344 (0-33, called through each side's own vtable), the
// destructor 0x2bd900 through the deleting destructor 0x2bde20 (slot 28).
// Own slots by RVA: 3 Init 0x2be750, 4 Shutdown 0x2bffd0, 5 SetFrameRange 0x2bfd00, 6 CreateScene 0x2be200, 7 AddNode
// 0x2bde50, 8 AddNodeToFrame 0x2bde80, 9 RemoveNode 0x2bfae0, 10 RemoveNodeFromFrame 0x2bfaf0, 11 AddChildNode 0x2bfa10,
// 12 SetFrameFlag 0x2bfe30, 13 SetFrameBoundFlag 0x2bfcc0, 27 PrintFrameStats 0x2be340, 29 AverageFrameMs 0x2bdee0,
// 30 MinFrameMs 0x2be920, 31 MaxFrameMs 0x2be850, 32 AddFrame 0x2bdf50, 33 RemoveFrame 0x2bfb40.
//
// Each case builds one object per side, the original's (its constructor on a fresh block, or every fourth seed its
// factory) and ours (placement new, or Create), and runs the same random steps on both through the object's own vtable:
// the image's on the original's side, our compiler's on ours, so the slots that call other slots virtually (5 calls 19,
// 20, 32, 33; 6 calls 5; 8 calls 22; 12 calls 13 and 20) stay on their side. The object is captured after every step,
// then slot 28 runs (delete or not) with operator delete recorded.
//
// The world (svcfx fakes, tests/ts_services_fixture.h); each fake's behaviour is read from the producer named:
//   - F(0) the COM director (the director framework, GZCOM 0x1ae18d): slot 3 GetClassObject hands out
//     the scene F(1) for class 0x25232b11, the viewer F(2) for 0xdca76dbb, the statistics traversal F(3) for 0xfa2e6efa and
//     the next explicit bound node of F(9..19) for 0x5d3a239c, each AddRef'd as cRZCOMDllDirector's GetClassObject returns
//     a counted instance. Each fetch of the director is logged (gOnDirectorFramework) to order it against the calls.
//   - F(4) the framework (cell 0x10c9378, RZFramework 0x1427b5): slot 5 GetSystemService(id, iid, out) hands out the
//     common system F(5), AddRef'd (cGZFramework's GetSystemService queries the service). F(5) slot 3 returns the camera
//     controller manager F(6) uncounted (cTSCommonSystem's getter returns its member); F(6) slot 24 takes the viewer.
//   - F(7) the realtime debug display (cache 0x10f51a0, read by 0x9c5afa): slots 6 / 7 take a counter's address.
//   - F(8) an out string for slot 27: its slot 31 (Sprintf, __cdecl varargs) logs the format's text and the six doubles'
//     bits (the format pointers differ: the image's literal and ours).
//   - F(9..23) tree nodes: AddChild 45 / RemoveChild 46 log; GetParent 34 returns value[0] and TestFlag 48 the flag bit of
//     value[1], as cCompositionTreeNode's flag word test (a bool in al; the upper bytes are set to garbage here, which the
//     consumer must ignore).
//   - The viewer F(2) answers slot 124 (ResizeEntries) through a longer table than svcfx's.
// Stood in on both sides (shape::StandIn): SetBoundFlagInTree 0xaeb210 and SetNodeTag 0xae78f0 (logged; ours are verified
// on their own), the stopwatch's Start 0x1c982b (reads the performance counter: logged, mStart set to a count of calls).
// UpdateStats 0x2be9e0 (slot 15) is stood in on both sides by a logger, so the slot on both tables is checked to reach it
// with the object (its 4129 bytes are tested on their own: tests/sg_scene_manager_update_stats.cpp). operator new (the image's 0x824632, ours) is malloc with the block filled 0xcd, so
// both sides' untouched bytes match; operator delete is shape::DeleteRecorder's.
//
// Narrowings (docs/lane/test.md): SetBoundFlagInTree's value from slot 12's calls of slot 13 is compared by its low byte
// (the original passes a byte widened on the stack, the upper bytes whatever the stack held: output the original does not
// determine); slot 12 is not called for a frame whose previous frame is outside the window (the original reads outside
// the deque there) nor are slots that read a frame called with none in range, and nothing is called with a null scene,
// statistics, out string or parent (the original calls through them).
//
// Compared: results (al for the bools and the byte, the float bits, pointers normalised), every word of the object (its
// vtable as "this side's own", the pointers normalised, the frame deque's map and blocks read as frames, the samples
// vector as size, capacity and contents), every fake's reference count and value words, the tick counter 0x10d92dc, every
// logged call in order, and the deletes of slot 28 (blocks normalised, sizes).
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "sg/SGUtilities.h"
#include "sg/cSceneManager.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>

namespace {

using namespace svcfx;
using nTSSG::cSceneManager;
using nTSSG::cSceneManagerAdapters;

constexpr uint32_t kObjectSize = 0x528;
constexpr uint32_t kTickCounter = 0x10d92dc;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kDisplayCache = 0x10f51a0;
constexpr uint32_t kGameVTable = 0xdb5344;

enum : uint32_t {
    evDirector = 0x90,
    evBoundFlag,
    evTag,
    evStart,
    evUpdate,
    evResize,
    evPrint,
    evDelete,
    evStep,
};
enum : unsigned {
    fDirector = 0,
    fScene,
    fViewer,
    fStatistics,
    fFramework,
    fCommon,
    fCameras,
    fDisplay,
    fOut,
    fBound0 = 9,
    kBoundCount = 11,
    fLoose0 = 20,
    kLooseCount = 4,
};

unsigned gNextBound;
uint32_t gStarts;
bool gNarrow;
void *gOurVT;
void *gViewerVT[125];

// ---- fakes ----------------------------------------------------------------------------------------------------------

uint32_t ClassObject(Obj *, uint32_t *a)
{
    Obj *object = nullptr;
    switch (a[0]) {
    case 0x25232b11: object = &F(fScene); break;
    case 0xdca76dbb: object = &F(fViewer); break;
    case 0xfa2e6efa: object = &F(fStatistics); break;
    case 0x5d3a239c: object = &F(fBound0 + gNextBound++ % kBoundCount); break;
    default: std::abort();
    }
    ++object->refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = object;
    return 1;
}

uint32_t SystemService(Obj *, uint32_t *a)
{
    ++F(fCommon).refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &F(fCommon);
    return 1;
}

uint32_t GetParentFn(Obj *self, uint32_t *) { return self->value[0]; }
uint32_t TestFlagFn(Obj *self, uint32_t *a) { return 0x5a5a5a00u | (self->value[1] >> (a[0] & 31) & 1); }

void __fastcall ViewerResize(Obj *self, void *, uint32_t count)
{
    Ev(evResize), Ev(self->id), Ev(count);
}

cIGZString *__cdecl OutSprintf(Obj *self, const char *format, ...)
{
    Ev(evPrint), Ev(self->id);
    const size_t length = std::strlen(format);
    Ev(uint32_t(length));
    for (size_t i = 0; i < length; i += 4) {
        uint32_t word = 0;
        std::memcpy(&word, format + i, length - i < 4 ? length - i : 4);
        Ev(word);
    }
    va_list args;
    va_start(args, format);
    for (int i = 0; i < 6; ++i) {
        const double d = va_arg(args, double);
        uint32_t bits[2];
        std::memcpy(bits, &d, 8);
        Ev(bits[0]), Ev(bits[1]);
    }
    va_end(args);
    return reinterpret_cast<cIGZString *>(self);
}

void OnDirector() { Ev(evDirector); }

// ---- stand-ins (both sides) -----------------------------------------------------------------------------------------

void __cdecl StandBoundFlag(void *node, uint32_t value, uint32_t maskA, uint32_t maskB, uint32_t maskC, uint32_t maskD)
{
    Ev(evBoundFlag), Ev(Norm(P(node)));
    Ev(gNarrow && maskA == 0 ? value & 0xff : value);
    Ev(maskA), Ev(maskB), Ev(maskC), Ev(maskD);
}

void __cdecl StandSetNodeTag(void *node, const char *tag)
{
    Ev(evTag), Ev(Norm(P(node)));
    const size_t length = std::strlen(tag);
    Ev(uint32_t(length));
    for (size_t i = 0; i < length; ++i) Ev(uint8_t(tag[i]));
}

void __fastcall StandStart(cRZStopwatch *watch, void *)
{
    Ev(evStart), Ev(Norm(P(watch)));
    watch->mStart = 0x100000000ull + ++gStarts;
}

void __fastcall StandUpdateStats(void *self, void *)
{
    Ev(evUpdate), Ev(Norm(P(self)));
}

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

// The kind of each word (svcfx::Field): pointers at 8, 0xc (the scene and viewer), 0x10 (the deque's proxy), 0x14 (its
// map), 0x51c and 0x520; the vtable and the samples vector (0x1ac..0x1b4) are logged on their own; the rest data.
std::string Kinds()
{
    std::string k(kObjectSize / 4, 'd');
    for (uint32_t off : {0x8u, 0xcu, 0x10u, 0x14u, 0x51cu, 0x520u}) k[off / 4] = 'p';
    for (uint32_t off : {0x0u, 0x1acu, 0x1b0u, 0x1b4u, 0x500u}) k[off / 4] = 'x';
    return k;
}

void Capture(Blob &o, const uint8_t *m, int side)
{
    static const std::string kinds = Kinds();
    o.push_back(0xcafe);
    const void *vt = reinterpret_cast<const void *>(uintptr_t(Word(m, 0)));
    o.push_back(vt == (side ? gOurVT : GameAddress<void>(kGameVTable)));
    // The memory statistics member's vtable (0x500): the game's on the original's object, our class's on ours.
    const rz::cRZProcessMemoryInfo memory;
    o.push_back(Word(m, 0x500) == (side ? Word(reinterpret_cast<const uint8_t *>(&memory), 0)
                                        : uint32_t(uintptr_t(GameAddress<void>(0xda31e0)))));
    for (uint32_t off = 4; off < kObjectSize; off += 4) Field(o, Word(m, off), kinds.c_str(), off);
    // The frames: map[(offset + i) / 2 % map size], entry (offset + i) % 2.
    const auto *map = reinterpret_cast<const uint32_t *>(uintptr_t(Word(m, 0x14)));
    const uint32_t mapSize = Word(m, 0x18), offset = Word(m, 0x1c), count = Word(m, 0x20);
    for (uint32_t i = 0; i < count && i < 64; ++i) {
        const uint32_t at = offset + i;
        const auto *block = reinterpret_cast<const uint8_t *>(uintptr_t(map[at / 2 % mapSize]));
        o.push_back(Norm(Word(block, at % 2 * 8)));
        o.push_back(block[at % 2 * 8 + 4]);
    }
    // The samples: begin (normalised), size, capacity, contents.
    const uint32_t begin = Word(m, 0x1ac), end = Word(m, 0x1b0), capacity = Word(m, 0x1b4);
    o.push_back(Norm(begin));
    o.push_back((end - begin) / 8);
    o.push_back((capacity - begin) / 8);
    for (uint32_t p = begin; p < end; p += 4) o.push_back(*reinterpret_cast<const uint32_t *>(uintptr_t(p)));
    CaptureFakes(o);
    o.push_back(*GameAddress<uint32_t>(kTickCounter));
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

struct Fixture {
    Globals globals;
    void *const *ourVT = OurVTable(); // (before the Start stand-in: the probe's Start is the real one)
    shape::StandIn boundFlag{0xaeb210, &nGZSceneGraph::SetBoundFlagInTree, &StandBoundFlag};
    shape::StandIn nodeTag{0xae78f0, &nGZSceneGraph::SetNodeTag, &StandSetNodeTag};
    shape::StandIn start{0x1c982b, shape::MemberCode(&cRZStopwatch::Start), &StandStart};
    shape::StandIn update{0x2be9e0, shape::VirtualMemberCode(&cSceneManager::UpdateStats, OurVTable()),
                          &StandUpdateStats};
    shape::CodePatch imageNew{0x824632u, reinterpret_cast<const void *>(&FilledNew)};
    shape::CodePatch ourNew{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                            reinterpret_cast<const void *>(&FilledNew)};
    shape::DeleteRecorder deletes;
    Fixture()
    {
        globals.Set(kFrameworkCell, &F(fFramework));
        globals.Set(kDisplayCache, &F(fDisplay));
        globals.SetWord(kTickCounter, 0);
        gOnDirectorFramework = &OnDirector;
    }
    ~Fixture() { gOnDirectorFramework = nullptr; }
};

// Every fake and the per-side counters, as each side starts.
void World(const uint32_t (&parents)[kLooseCount], const uint32_t (&flags)[kLooseCount])
{
    ResetAll();
    gNextBound = 0;
    gStarts = 0;
    gNarrow = false;
    F(fDirector).Set(3, "ddp", 1, &ClassObject);
    F(fScene).Set(45, "p");
    F(fScene).Set(46, "p");
    std::memcpy(gViewerVT, F(fViewer).table, sizeof(F(fViewer).table));
    gViewerVT[124] = reinterpret_cast<void *>(&ViewerResize);
    F(fViewer).vt = gViewerVT;
    F(fStatistics).Set(18, "p");
    F(fFramework).Set(5, "ddp", 1, &SystemService);
    F(fCommon).Set(3, "", &F(fCameras));
    F(fCameras).Set(24, "p");
    F(fDisplay).Set(6, "p");
    F(fDisplay).Set(7, "p");
    F(fOut).Set(31, 0);
    F(fOut).table[31] = reinterpret_cast<void *>(&OutSprintf);
    for (unsigned i = fBound0; i < fLoose0 + kLooseCount; ++i) {
        F(i).Set(34, "", 0, &GetParentFn);
        F(i).Set(45, "p");
        F(i).Set(46, "p");
        F(i).Set(48, "d", 0, &TestFlagFn);
    }
    for (unsigned i = 0; i < kLooseCount; ++i) {
        Obj &node = F(fLoose0 + i);
        node.Values("pd");
        node.value[0] = parents[i] < kLooseCount ? P(&F(fLoose0 + parents[i])) : 0;
        node.value[1] = flags[i];
    }
}

// The harness's mark for a step (the side and the step's operation), kept for the run.
const char *StepLabel(int side, uint32_t op)
{
    static char labels[2][32][24];
    char *label = labels[side][op];
    if (!*label) std::snprintf(label, sizeof(labels[0][0]), "%s step %u", side ? "ours" : "original", op);
    return label;
}

Obj *Loose(std::mt19937 &gen) { return &F(fLoose0 + gen() % kLooseCount); }

} // namespace

// 0x2be660 / 0x2bd480 (and every slot): up to 40 random steps per case.
DIFF_TEST(sg_scene_manager_lifecycle, 0x2bd480)
{
    Fixture fixture;
    auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x2bd480);
    auto create = ctx.Original<void *(__cdecl *)()>(0x2be660);
    for (uint32_t seed = 0; seed < 500; ++seed) {
        // The loose nodes' tree: each one's parent is a later node or none (no cycles); flag bits 1 and 11.
        uint32_t parents[kLooseCount], flags[kLooseCount];
        {
            std::mt19937 g(seed * 31u + 7u);
            for (unsigned i = 0; i < kLooseCount; ++i) {
                parents[i] = i + 1 + g() % (kLooseCount + 1 - i);
                flags[i] = (g() % 2) << 1 | (g() % 2) << 11 | (g() & 0xfffff7fdu);
            }
        }
        const uint32_t counter = seed % 3 == 0 ? 0 : seed % 37;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            World(parents, flags);
            *GameAddress<uint32_t>(kTickCounter) = counter;
            std::mt19937 gen(seed * 7919u + 0x2bd480u);
            const bool factory = seed % 4 == 0;
            ctx.Mark(side ? "ours" : "original");
            uint8_t *m;
            if (factory) {
                m = static_cast<uint8_t *>(side ? static_cast<void *>(cSceneManager::Create()) : create());
            } else {
                m = static_cast<uint8_t *>(::operator new(kObjectSize));
                if (side) cSceneManagerAdapters::Construct(m, nullptr);
                else construct(m);
            }
            ctx.Mark(StepLabel(side, 30));
            if (side) gOurVT = *reinterpret_cast<void **>(m);
            AddRange(m, kObjectSize, 0x7a000000);
            Blob &o = outcome[side];
            Capture(o, m, side);
            // The test's model of the object: the scene and statistics held, the frame window.
            bool scene = false, statistics = false;
            int32_t first = 0, count = 0;
            const unsigned steps = 1 + gen() % 40;
            for (unsigned i = 0; i < steps; ++i) {
                const uint32_t op = gen() % 24;
                uint32_t result = 0x5e5e5e5e;
                const int32_t frame = count ? first + int32_t(gen() % uint32_t(count)) : 0;
                Ev(evStep), Ev(op);
                ctx.Mark(StepLabel(side, op));                switch (op) {
                case 0:
                    result = Call<bool>(m, 3) ? 1 : 0;
                    statistics = true;
                    break;
                case 1:
                    result = Call<bool>(m, 4) ? 1 : 0;
                    scene = statistics = false;
                    break;
                case 2:
                case 3: {
                    if (op == 3 && !scene) break;
                    const int32_t from = int32_t(gen() % 8) - 3, to = from + int32_t(gen() % 6);
                    Call<void>(m, op == 2 ? 6 : 5, from, to);
                    scene = true;
                    first = from, count = to - from + 1;
                    break;
                }
                case 4:
                    if (scene) Call<void>(m, 7, static_cast<void *>(Loose(gen)));
                    break;
                case 5:
                    if (count) Call<void>(m, 8, static_cast<void *>(Loose(gen)), frame);
                    break;
                case 6:
                    if (scene) Call<void>(m, 9, static_cast<void *>(Loose(gen)));
                    break;
                case 7:
                    if (count) Call<void>(m, 10, static_cast<void *>(Loose(gen)), frame);
                    break;
                case 8: {
                    Obj *parent = Loose(gen), *node = Loose(gen);
                    Call<void>(m, 11, static_cast<void *>(parent), static_cast<void *>(node));
                    break;
                }
                case 9: {
                    const uint32_t flag = gen() % 4 == 0 ? gen() : gen() % 2;
                    // A third of the time slot 14 sets the blend flag first (slot 12 reads it for the neighbours).
                    if (count && gen() % 3 == 0) Call<void>(m, 14, true);
                    if (count && gen() % 2 == 0) {
                        // Every frame of the window in order (from the second when the first's previous is outside).
                        gNarrow = true;
                        for (int32_t f = first < 1 ? first : first + 1; f < first + count; ++f)
                            Call<void>(m, 12, f, gen() % 4 == 0 ? gen() : gen() % 2);
                        gNarrow = false;
                    } else if (count && (frame < 1 || frame - 1 >= first)) {
                        gNarrow = true;
                        Call<void>(m, 12, frame, flag);
                        // Half the time the next frame too, so a frame's neighbour's flag is often set.
                        if (gen() % 2 == 1 && frame + 1 < first + count) Call<void>(m, 12, frame + 1, gen() % 2);
                        gNarrow = false;
                    }
                    break;
                }
                case 10: {
                    const uint32_t value = gen() % 3 == 0 ? gen() : gen() % 2, mask = 1u << (gen() % 32);
                    if (count) Call<void>(m, 13, frame, value, mask);
                    break;
                }
                case 11: Call<void>(m, 14, gen() % 2 == 1); break;
                case 12: Call<void>(m, 15); break;
                case 13: {
                    const unsigned which = gen() % 4;
                    Obj *object = which == 0 ? nullptr : which == 1 ? &F(fStatistics) : Loose(gen);
                    Call<void>(m, 16, static_cast<void *>(object));
                    break;
                }
                case 14: {
                    const unsigned slot = 17 + gen() % 6;
                    if (slot < 21) result = Call<uint32_t>(m, slot);
                    else if (count) result = Call<uint32_t>(m, slot, frame);
                    else break;
                    if (slot == 17 || slot == 18 || slot == 21) result = Norm(result);
                    if (slot == 22) result &= 0xff;
                    break;
                }
                case 15:
                    if (statistics || *GameAddress<uint32_t>(kTickCounter) != 0) result = Norm(Call<uint32_t>(m, 23));
                    break;
                case 16: result = Norm(Call<uint32_t>(m, 24 + gen() % 2)); break;
                case 17: Call<void>(m, 26); break;
                case 18: Call<void>(m, 27, static_cast<void *>(&F(fOut))); break;
                case 19: {
                    // Frame times (64-bit; some with the top bit set, read as negative), then one of the statistics.
                    // (Half the pokes small times only: a large one would hide the low digits in the float.)
                    if (gen() % 2) {
                        const bool large = gen() % 2 == 1;
                        for (uint32_t t = 0; t < 100; ++t) {
                            const uint64_t time =
                                large && gen() % 5 == 0 ? (uint64_t(gen()) << 32 | gen()) : gen() % 200000;
                            std::memcpy(m + 0x1c0 + 8 * t, &time, 8);
                        }
                    }
                    const float f = Call<float>(m, 29 + gen() % 3);
                    std::memcpy(&result, &f, 4);
                    break;
                }
                case 20: {
                    const bool back = gen() % 2 == 1;
                    const int32_t number = int32_t(gen() % 16) - 4;
                    if (scene && count < 10) {
                        Call<void>(m, 32, back, number);
                        ++count;
                    }
                    break;
                }
                case 21: {
                    const bool back = gen() % 2 == 1;
                    if (scene && count) {
                        Call<void>(m, 33, back);
                        --count;
                    }
                    break;
                }
                case 22: {
                    const unsigned slot = gen() % 3;
                    static const uint32_t kIids[] = {1, 0x69512c64, 0x69512c6d, 0x69512c65, 0};
                    const uint32_t iid = kIids[gen() % 5];
                    const bool nullOut = gen() % 4 == 0;
                    if (slot == 0) {
                        uint32_t cell = 0xcdcdcdcd;
                        result = Call<bool>(m, 0, iid, nullOut ? nullptr : &cell) ? 1 : 0;
                        o.push_back(NormOut(cell, 0xcdcdcdcd));
                    } else if (slot == 1) {
                        result = Call<uint32_t>(m, 1);
                    } else if (Word(m, 4) >= 2) { // (the last reference is slot 28's below)
                        result = Call<uint32_t>(m, 2);
                    }
                    break;
                }
                default: {
                    // Samples: a buffer from operator new (if none yet), random contents, a size and a sample count
                    // up to its capacity.
                    uint32_t begin = Word(m, 0x1ac), capacity = Word(m, 0x1b4);
                    if (!begin) {
                        const uint32_t n = 1 + gen() % 6;
                        begin = P(::operator new(n * 8));
                        capacity = begin + n * 8;
                    }
                    const uint32_t n = (capacity - begin) / 8, size = gen() % (n + 1);
                    const bool large = gen() % 2 == 1;
                    for (uint32_t s = 0; s < n; ++s) {
                        const uint64_t sample =
                            large && gen() % 6 == 0 ? (uint64_t(gen()) << 32 | gen()) : gen() % 100000;
                        std::memcpy(reinterpret_cast<void *>(uintptr_t(begin + 8 * s)), &sample, 8);
                    }
                    const uint32_t words[3] = {begin, begin + size * 8, capacity};
                    std::memcpy(m + 0x1ac, words, 12);
                    const uint64_t samples = gen() % (n + 1);
                    std::memcpy(m + 0x1b8, &samples, 8);
                    if (gen() % 2) m[0x1a8] = 1;
                    break;
                }
                }
                o.push_back(0x100 + op);
                o.push_back(result);
                Capture(o, m, side);
            }
            // Slot 28: the deleting destructor (usually with delete).
            const uint32_t deleteFlags = seed % 5 == 4 ? 0 : 1;
            ctx.Mark(StepLabel(side, 28));
            fixture.deletes.Begin();
            const uint32_t returned = Call<uint32_t>(m, 28, deleteFlags);
            fixture.deletes.End();
            o.push_back(Norm(returned));
            o.insert(o.end(), gEv.begin(), gEv.end());
            o.push_back(evDelete);
            o.push_back(uint32_t(fixture.deletes.Count()));
            for (int d = 0; d < fixture.deletes.Count(); ++d) {
                o.push_back(Norm(P(fixture.deletes.At(d).block)));
                o.push_back(fixture.deletes.At(d).size);
            }
            CaptureFakes(o);
            fixture.deletes.Release();
            if (!deleteFlags) ::operator delete(m);
        }
        Same(ctx, outcome[0], outcome[1], "lifecycle", seed);
    }
}
