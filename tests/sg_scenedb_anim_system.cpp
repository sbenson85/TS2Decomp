// nGZSceneDBAnim::cSceneDBAnimSystem (src/sg/cSceneDBAnimSystem.h), lane 261124m: the whole class.
//
//   SG_SceneDBAnimSystem           the image's creator (0x9dae50: the original's object, its tables) against our Create,
//                                  each seed a drawn run of every slot of the three faces, then the end (the last Release
//                                  through either counted face, or the deleting destructor with either flag).
//   SG_SceneDBAnimSystem_Slots     every slot of our three tables (46 / 13 / 6) is our code, and every slot (each once in
//                                  order, twice, then drawn ones) does on our object through our tables what the image's
//                                  slot does through the image's tables written over ours.
//   SG_SceneDBAnimSystem_Adapters  the nine hooked bodies (cSceneDBAnimSystemAdapters) against the image's, on objects
//                                  whose primary table is swapped for marker stubs (each logs its slot, then forwards to
//                                  the side's own table): an adapter's cast, adjustment and its own non-virtual dispatch
//                                  show as the markers it reaches, or does not.
//
// Each side logs the object's words after each operation (the three table words mapped to the image's, the members by
// kind, both vectors, both maps walked from the sentinel, the bucket vectors), every call the object makes to the fakes
// below (with its arguments), the fakes' counts and words, the channel strategy cell's words, the shared empty history,
// the deletes of the end window and the svcfx fakes. Both sides seed the generator from the same drawn clock (the
// constructor's two -1 seeds, keyed by their call sites).
//
// Fakes (VFake: a vtable, a vbptr, the virtual cIGZUnknown / cISGResource base's vtable; ids 300 + index):
//   0-7   resources, as cAnimResource (src/sg/cAnimResource.h, the producer AnimResource loading gives this system) does
//         for the slots this system calls: 29 SetHeld (counted), 30 SetPreviousLink, 31 SetFlagBits, 32 InstanceAndResource,
//         56 SizeKB, 58 / 59 FlagBit0 / FlagBit1 (a byte: junk above it), 60 Held, 61 PreviousLink; the base's 1 AddRef,
//         2 Release, 17 GetName (cISGResource).
//   8-10  timers, as cAnimTimer (src/sg/cAnimTimer.h): 1 Stop, 15 ListenerCount (the listeners its managers hold).
//   11-13 managers, as cAnimManager (cIAnimManager face, image vtable 0xe67bac): 0 SetTimer (the timer counts the
//         manager as a listener and holds a reference), 1 Detach, 13 GetSceneNode (a drawn word standing for the node), 14 Timer.
//   14    the Perlin noise object, as nGZNumerics::cPerlinNoise (src/numerics/PerlinNoise.h) from the COM: 0 Init.
// svcfx fakes: F(0) the director's framework (cIGZCOM slot 3 GetClassObject, as cGZCOMDirector's: the noise object),
// F(1) the service object (cIGZFrameWork slot 5 GetSystemService, as the framework's: the scene graph F(2)), F(2) the
// scene graph (slot 4 GetFactory: F(5), as cSceneGraphSystem's), F(5) its factory (slot 0 RegisterClass), F(3) an input
// stream (cRZMemoryStream-like: GetSint32 / GetUint32 pop drawn words, GetGZStr), F(4) an output stream (SetSint32 /
// SetUint32 / SetGZStr, which logs the string's text through its slot 5 ToChar).
//
// Narrowings (what the game never does, or what crashes the original the same way; docs/lane/test.md):
//   - RemoveResource is never given null; AddTimer / AddManager only real fakes; indices are always in range.
//   - AddResident is never given a resource whose key is mapped to null (AddKey) or to a resource of another name: the
//     original (and ours, ORIGINAL-BUG) then removes a null resource. The test asks FindResource first and skips those.
//   - Init always finds the scene graph, GetPerlin always gets an object (ORIGINAL-BUG: neither is checked).
//   - Resources start with no flags and no links (as cAnimResource's constructor leaves them).
//   - The three words at +0x44 are not compared: nothing writes them (the original leaves them as the allocator did).
#include "code_patch.h"
#include "ts_services_fixture.h"
#include "vtable_faces.h"

#include "rz/cRZRandom.h"
#include "sg/cSceneDBAnimSystem.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <utility>
#include <vector>

#define SDB_TABLES(X)                                                                                                   \
    X(SdbPrimary, "??_7cSceneDBAnimSystem@nGZSceneDBAnim@@6B@", 0xe62544)                         \
    X(SdbService, "??_7cSceneDBAnimSystem@nGZSceneDBAnim@@6BcIGZSystemService@@@", 0xe62600)                            \
    X(SdbUnknown, "??_7cSceneDBAnimSystem@nGZSceneDBAnim@@6BcRZUnknownMT@@@", 0xe62638)
VTFACES_TABLES(SDB_TABLES);

namespace {

using namespace svcfx;
using Sys = nGZSceneDBAnim::cSceneDBAnimSystem;
using Adapters = nGZSceneDBAnim::cSceneDBAnimSystemAdapters;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

uint32_t At(const void *p, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + off, 4);
    return w;
}
bool InImage(const void *p)
{
    const auto at = reinterpret_cast<uintptr_t>(p);
    return at >= reinterpret_cast<uintptr_t>(GameAddress<void>(0x1000)) && at < reinterpret_cast<uintptr_t>(GameAddress<void>(0x1200000));
}
uint32_t VtWord(uint32_t w) { return VTFACES_MAP(SDB_TABLES, w, w); }

enum Mode { kOriginal, kOursImageTables, kOurs };

// Seed control: the image constructor's two clock seeds (cRZRandom's constructor 0x1b8bc8 and Seed 0x1b8ecb with -1)
// become the side's drawn clock keyed by the call's return site; ours asks gRZRandomClockSeedOverride with the same sites.
uint32_t gClock;
uint32_t RandomClock(int, uint32_t site) { return gClock ^ site; }
cRZRandom *__fastcall RandomStub(cRZRandom *self, void *, uint32_t seed)
{
    return self->Construct(seed == UINT32_MAX ? RandomClock(0, 0x9da01e) : seed);
}
void __fastcall SeedStub(cRZRandom *self, void *, uint32_t seed) { self->Seed(seed == UINT32_MAX ? RandomClock(0, 0x9da24b) : seed); }
struct SeedControl {
    shape::CodePatch construct{0x1b8bc8u, shape::CodeOf(&RandomStub)};
    shape::CodePatch seed{0x1b8ecbu, shape::CodeOf(&SeedStub)};
    uint32_t (*saved)(int, uint32_t) = gRZRandomClockSeedOverride;
    SeedControl() { gRZRandomClockSeedOverride = &RandomClock; }
    ~SeedControl() { gRZRandomClockSeedOverride = saved; }
    SeedControl(const SeedControl &) = delete;
    SeedControl &operator=(const SeedControl &) = delete;
};

// The fakes with a virtual base (the system's callees all have one): the face at +0, the vbptr at +4, the base at +8.
struct VFake {
    void *const *vt;
    const int32_t *vbptr;
    void *const *baseVt;
    uint32_t id;
    int32_t refs;
    uint32_t w[8];
};
constexpr int32_t kVbtable[2] = {-4, 4};
constexpr unsigned kResources = 0, kTimers = 8, kManagers = 11, kPerlin = 14, kVFakes = 15;
VFake gV[kVFakes];
const char *const kNames[3] = {"walk", "WALK", "run"};
constexpr uint32_t kInstances[5] = {0, 1, 2, 9, 0x23};

VFake *AsFake(uint32_t p) { return reinterpret_cast<VFake *>(uintptr_t(p)); }
void Logged(const VFake *self, unsigned slot)
{
    Ev(0x70);
    Ev(self->id);
    Ev(slot);
}

// Resources (cAnimResource).
uint32_t __fastcall ResSetHeld(VFake *self, void *, uint32_t p)
{
    Logged(self, 29);
    Ev(Norm(p));
    if (p) ++AsFake(p)->refs;
    if (self->w[1]) --AsFake(self->w[1])->refs;
    self->w[1] = p;
    return 0;
}
uint32_t __fastcall ResSetPreviousLink(VFake *self, void *, uint32_t v)
{
    Logged(self, 30);
    Ev(Norm(v)); // the previous resource of the list
    self->w[2] = v;
    return 0;
}
uint32_t __fastcall ResSetFlagBits(VFake *self, void *, uint32_t on, uint32_t second)
{
    Logged(self, 31);
    Ev(on & 0xff);
    Ev(second & 0xff);
    self->w[0] = (self->w[0] & ~3u) | ((on & 0xff) ? ((second & 0xff) ? 2u : 1u) : 0u);
    return 0;
}
uint32_t __fastcall ResInstanceAndResource(VFake *self, void *, uint32_t out)
{
    Logged(self, 32);
    Ev(Norm(out));
    auto *const words = reinterpret_cast<uint32_t *>(uintptr_t(out));
    words[0] = self->w[3];
    words[1] = self->w[4];
    return out;
}
uint32_t __fastcall ResSizeKB(VFake *self, void *)
{
    Logged(self, 56);
    return self->w[5];
}
uint32_t __fastcall ResFlagBit0(VFake *self, void *)
{
    Logged(self, 58);
    return 0xabcd00u | (self->w[0] & 1); // a byte: the rest of eax is junk
}
uint32_t __fastcall ResFlagBit1(VFake *self, void *)
{
    Logged(self, 59);
    return 0xabcd00u | (self->w[0] >> 1 & 1);
}
uint32_t __fastcall ResHeld(VFake *self, void *)
{
    Logged(self, 60);
    return self->w[1];
}
uint32_t __fastcall ResPreviousLink(VFake *self, void *)
{
    Logged(self, 61);
    return self->w[2];
}
// The virtual base (cISGResource / cIGZUnknown): `this` is the fake + 8.
VFake *FromBase(uint8_t *base) { return reinterpret_cast<VFake *>(base - 8); }
uint32_t __fastcall BaseAddRef(uint8_t *base, void *)
{
    VFake *const self = FromBase(base);
    ++self->refs;
    Ev(0x71);
    Ev(self->id);
    Ev(1);
    Ev(uint32_t(self->refs));
    return uint32_t(self->refs);
}
uint32_t __fastcall BaseRelease(uint8_t *base, void *)
{
    VFake *const self = FromBase(base);
    --self->refs;
    Ev(0x71);
    Ev(self->id);
    Ev(2);
    Ev(uint32_t(self->refs));
    return uint32_t(self->refs);
}
uint32_t __fastcall BaseGetName(uint8_t *base, void *)
{
    VFake *const self = FromBase(base);
    Logged(self, 17);
    return P(kNames[self->w[6]]);
}
// Timers (cAnimTimer).
uint32_t __fastcall TimerStop(VFake *self, void *)
{
    Logged(self, 1);
    return 0;
}
uint32_t __fastcall TimerListenerCount(VFake *self, void *)
{
    Logged(self, 15);
    return self->w[0];
}
// Managers (cAnimManager): w0 the scene node GetSceneNode answers, w1 the timer.
uint32_t __fastcall ManagerSetTimer(VFake *self, void *, uint32_t timer)
{
    Logged(self, 0);
    Ev(Norm(timer));
    if (timer) ++AsFake(timer)->refs, ++AsFake(timer)->w[0];
    if (self->w[1]) --AsFake(self->w[1])->w[0], --AsFake(self->w[1])->refs;
    self->w[1] = timer;
    return 0;
}
uint32_t __fastcall ManagerDetach(VFake *self, void *)
{
    Logged(self, 1);
    return 0;
}
uint32_t __fastcall ManagerSceneNode(VFake *self, void *)
{
    Logged(self, 13);
    return self->w[0];
}
uint32_t __fastcall ManagerTimer(VFake *self, void *)
{
    Logged(self, 14);
    return self->w[1];
}
// The noise object (cPerlinNoise).
uint32_t __fastcall PerlinInit(VFake *self, void *, uint32_t dimensions, uint32_t seed)
{
    Logged(self, 0);
    Ev(dimensions);
    Ev(seed);
    return 0;
}

// Any other slot: a test bug or a call the original does not make (its arguments are unknown: no safe return).
template <unsigned K, unsigned S> uint32_t __fastcall Unexpected(void *, void *)
{
    std::fprintf(stderr, "SG_SceneDBAnimSystem: fake kind %u, unexpected slot %u\n", K, S);
    std::fflush(stderr);
    std::abort();
}
using Table = std::array<void *, 64>;
template <unsigned K, size_t... S> void FillUnexpected(Table &t, std::index_sequence<S...>)
{
    ((t[S] = reinterpret_cast<void *>(&Unexpected<K, unsigned(S)>)), ...);
}
Table gResVt, gTimerVt, gManagerVt, gPerlinVt, gBaseVt;
template <class Fn> void *Code(Fn fn) { return reinterpret_cast<void *>(fn); }
void BuildTables()
{
    static bool built = false;
    if (built) return;
    built = true;
    FillUnexpected<0>(gResVt, std::make_index_sequence<64>());
    FillUnexpected<1>(gTimerVt, std::make_index_sequence<64>());
    FillUnexpected<2>(gManagerVt, std::make_index_sequence<64>());
    FillUnexpected<3>(gPerlinVt, std::make_index_sequence<64>());
    FillUnexpected<4>(gBaseVt, std::make_index_sequence<64>());
    gResVt[29] = Code(&ResSetHeld);
    gResVt[30] = Code(&ResSetPreviousLink);
    gResVt[31] = Code(&ResSetFlagBits);
    gResVt[32] = Code(&ResInstanceAndResource);
    gResVt[56] = Code(&ResSizeKB);
    gResVt[58] = Code(&ResFlagBit0);
    gResVt[59] = Code(&ResFlagBit1);
    gResVt[60] = Code(&ResHeld);
    gResVt[61] = Code(&ResPreviousLink);
    gBaseVt[1] = Code(&BaseAddRef);
    gBaseVt[2] = Code(&BaseRelease);
    gBaseVt[17] = Code(&BaseGetName);
    gTimerVt[1] = Code(&TimerStop);
    gTimerVt[15] = Code(&TimerListenerCount);
    gManagerVt[0] = Code(&ManagerSetTimer);
    gManagerVt[1] = Code(&ManagerDetach);
    gManagerVt[13] = Code(&ManagerSceneNode);
    gManagerVt[14] = Code(&ManagerTimer);
    gPerlinVt[0] = Code(&PerlinInit);
}

void BuildVFakes(std::mt19937 &r)
{
    BuildTables();
    std::memset(gV, 0, sizeof(gV));
    for (unsigned i = 0; i < kVFakes; ++i) {
        VFake &v = gV[i];
        v.vt = (i < kTimers ? gResVt : i < kManagers ? gTimerVt : i < kPerlin ? gManagerVt : gPerlinVt).data();
        v.vbptr = kVbtable;
        v.baseVt = gBaseVt.data();
        v.id = 300 + i;
        v.refs = 1;
        AddRange(&v, sizeof(VFake), 0x31000000u | (i + 1) << 8);
    }
    for (unsigned i = kResources; i < kTimers; ++i) {
        gV[i].w[3] = kInstances[r() % 5];
        gV[i].w[4] = 0x10 + r() % 2;
        gV[i].w[5] = 1 + r() % 6;
        gV[i].w[6] = r() % 3;
    }
    for (unsigned i = kManagers; i < kPerlin; ++i) {
        gV[i].w[0] = r() % 4;
        if (r() % 3) {
            VFake &timer = gV[kTimers + r() % 3];
            ++timer.refs, ++timer.w[0];
            gV[i].w[1] = P(&timer);
        }
    }
}
void LogVFakes(Blob &b)
{
    for (unsigned i = 0; i < kVFakes; ++i) {
        b.push_back(uint32_t(gV[i].refs));
        if (i < kTimers) DumpWords(b, gV[i].w, 7 * 4, "dppdddd"); // flags, held (next), word 3C (previous), key, size, name
        else if (i < kManagers) DumpWords(b, gV[i].w, 4, "d");    // listeners
        else if (i < kPerlin) DumpWords(b, gV[i].w, 8, "dp");     // key, timer
    }
}

// The svcfx fakes.
uint32_t __cdecl ComGetClassObject(Obj *, uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&gV[kPerlin]);
    ++gV[kPerlin].refs;
    return 1;
}
uint32_t __cdecl GetSystemService(Obj *, uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&F(2));
    ++F(2).refs;
    return 1;
}
std::vector<uint32_t> gStream;
size_t gStreamAt;
uint32_t __cdecl StreamPop(Obj *, uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = gStreamAt < gStream.size() ? gStream[gStreamAt++] : 0;
    return 1;
}
uint32_t __cdecl StreamPutString(Obj *, uint32_t *a)
{
    const uint32_t none[1] = {};
    const auto *const text = reinterpret_cast<const char *>(uintptr_t(vtfaces::CallSlot(reinterpret_cast<void *>(uintptr_t(a[0])), 5, 0, none)));
    const size_t n = std::strlen(text);
    Ev(0x72);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
    return 1;
}
uint8_t gChannel[0x40];

void BuildServices(Globals &g)
{
    gFrameworkIndex = 0;
    F(0).Set(3, "ddp", 1, &ComGetClassObject);
    g.Set(0x10c9378, &F(1));
    F(1).Set(5, "ddp", 1, &GetSystemService);
    F(2).Set(4, "", &F(5));
    F(5).Set(0, "d");
    F(3).Set(8, "p", 0, &StreamPop);
    F(3).Set(9, "p", 0, &StreamPop);
    F(3).Set(15, "p", 1);
    F(4).Set(8, "d", 1);
    F(4).Set(9, "d", 1);
    F(4).Set(15, "x", 1, &StreamPutString); // the string: its text logged by the custom
    std::memset(gChannel, 0, sizeof(gChannel));
    g.Set(0x10f5ba0, gChannel);
    for (uint32_t i = 0; i < 16; ++i) g.SetWord(0x10f5b20 + 4 * i, 0xd1d1d100u + i); // the empty history, cleared by every ctor
    std::memset(&Sys::sEmptyHistory, 0xd2, sizeof(Sys::sEmptyHistory));
}

// The system's primary face from the creator (the original's, or ours with the image's tables written over ours),
// counted once (the creator leaves 0).
uint8_t *MakeSystem(Mode mode)
{
    void *const made = mode == kOriginal ? reinterpret_cast<void *(__cdecl *)()>(GameAddress<void>(0x9dae50))() : Sys::Create();
    auto *const self = static_cast<uint8_t *>(made);
    if (mode == kOursImageTables) {
        *reinterpret_cast<void **>(self) = GameAddress<void>(Sys::kVTable);
        *reinterpret_cast<void **>(self + 4) = GameAddress<void>(Sys::kSystemServiceVTable);
        *reinterpret_cast<void **>(self + 8) = GameAddress<void>(Sys::kUnknownVTable);
        std::memset(GameAddress<void>(0x10f5b20), 0, 0x40); // the image's slots use the image's (our ctor cleared ours)
    }
    const uint32_t none[1] = {};
    Ev(vtfaces::CallSlot(self, 1, 0, none));
    return self;
}
const void *EmptyHistory(Mode mode) { return mode == kOurs ? static_cast<const void *>(&Sys::sEmptyHistory) : GameAddress<void>(0x10f5b20); }
const void *gEmpty; // this side's

void LogVector(Blob &b, const uint8_t *v)
{
    const uint32_t first = At(v, 0), last = At(v, 4), end = At(v, 8);
    b.push_back((last - first) / 4);
    b.push_back((end - first) / 4);
    for (uint32_t p = first; p != last; p += 4) b.push_back(Norm(At(reinterpret_cast<const void *>(uintptr_t(p)), 0)));
}
// A map: its list from the sentinel (each node, its previous, the key, the value), then its bucket vector.
void LogMap(Blob &b, const uint8_t *map, bool predictive)
{
    const uint32_t head = At(map, 4), size = At(map, 8);
    uint32_t node = At(reinterpret_cast<const void *>(uintptr_t(head)), 0);
    for (uint32_t i = 0; node != head && i <= size; ++i) {
        const auto *const n = reinterpret_cast<const uint8_t *>(uintptr_t(node));
        b.push_back(Norm(node));
        b.push_back(Norm(At(n, 4)));
        b.push_back(At(n, 8));
        b.push_back(At(n, 0xc));
        if (predictive)
            for (uint32_t k = 0; k < 16; ++k) b.push_back(At(n, 0x10 + 4 * k));
        else
            b.push_back(Norm(At(n, 0x10)));
        node = At(n, 0);
    }
    b.push_back(node == head);
    const uint32_t first = At(map, 0xc), last = At(map, 0x10);
    b.push_back((last - first) / 4);
    for (uint32_t p = first; p != last; p += 4) b.push_back(Norm(At(reinterpret_cast<const void *>(uintptr_t(p)), 0)));
}
void LogObject(Blob &b, const uint8_t *self)
{
    for (uint32_t off = 0; off < 12; off += 4) b.push_back(VtWord(At(self, off)));
    // count, id, priority, tick priority, running; timers, managers (logged below); the generator; +0x44 (not compared:
    // never written); the noise object; resident KB, count, head, tail; limit, cached KB, count, head, tail; both maps'
    // load factor, sentinel, size, buckets (logged below), mask, max index; lookups, evictions.
    DumpWords(b, self + 0xc, 0xb4, "dddd b pxx pxx ddd xxx p dd pp ddd pp dpdpxxdd dpdpxxdd dd");
    LogVector(b, self + 0x20);
    LogVector(b, self + 0x2c);
    LogMap(b, self + 0x78, false);
    LogMap(b, self + 0x98, true);
    DumpWords(b, gChannel, 0x10, "dddd");
    LogVFakes(b);
}

uint32_t Count(const uint8_t *self, uint32_t off) { return (At(self, off + 4) - At(self, off)) / 4; }
uint32_t JunkBool(std::mt19937 &r) { return (r() & 0xffffff00u) | (r() % 2); }
void DrawKey(std::mt19937 &r, uint32_t key[2])
{
    key[0] = kInstances[r() % 5];
    key[1] = 0x10 + r() % 2;
}
// A stream for Read: the magic (right or not), a version (older, current, newer, "negative"), the counts and key words.
void DrawStream(std::mt19937 &r)
{
    difftest::NotCounted bookkeeping;
    gStream.clear();
    gStreamAt = 0;
    const uint32_t versions[6] = {0, 1, 2, 2, 3, 0x80000001u};
    gStream.push_back(r() % 4 ? Sys::kStreamMagic : r());
    gStream.push_back(versions[r() % 6]);
    gStream.push_back(uint32_t(int32_t(r() % 5) - 1));
    gStream.push_back(uint32_t(int32_t(r() % 11) - 1));
    const uint32_t words[7] = {0, 1, 2, 9, 0x23, 0x10, 0x11};
    for (unsigned i = 0; i < 64; ++i) gStream.push_back(words[r() % 7]);
}

constexpr unsigned kPrimarySlots = 46, kServiceSlots = 13;
constexpr unsigned kUnknownSlots[5] = {0, 1, 2, 4, 5}; // 3 (the deleting destructor) is the end's
constexpr unsigned kOpCount = kPrimarySlots + kServiceSlots + 5;
constexpr unsigned kWeighted[7] = {13, 15, 16, 17, 23, 5, 10};

// QueryInterface / AddRef / Release on one face.
bool UnknownOp(std::mt19937 &r, uint8_t *self, uint8_t *face, unsigned slot)
{
    uint32_t a[4] = {};
    if (slot == 0) {
        const uint32_t iids[4] = {Sys::kClassId, nGZSceneDBAnim::cISceneDBAnimSystem::kIid, 1, 0x287fb697};
        a[0] = r() % 5 < 4 ? iids[r() % 4] : r();
        uint32_t out = 0x5e5e5e5e;
        a[1] = r() % 6 ? P(&out) : 0;
        const uint32_t before = At(self, 0xc);
        Ev(vtfaces::CallSlot(face, 0, 2, a) & 0xff);
        Ev(NormOut(out));
        if (At(self, 0xc) > before) Ev(vtfaces::CallSlot(reinterpret_cast<void *>(uintptr_t(out)), 2, 0, a));
        return true;
    }
    if (slot == 1) return Ev(vtfaces::CallSlot(face, 1, 0, a)), true;
    if (slot == 2) {
        if (At(self, 0xc) > 1) Ev(vtfaces::CallSlot(face, 2, 0, a));
        return true;
    }
    return false;
}

void RunOp(std::mt19937 &r, uint8_t *self, unsigned op)
{
    uint32_t a[8] = {};
    uint32_t key[2] = {}, next[2] = {};
    if (op >= kPrimarySlots + kServiceSlots) { // the cRZUnknownMT face
        const unsigned slot = kUnknownSlots[op - kPrimarySlots - kServiceSlots];
        if (UnknownOp(r, self, self + 8, slot)) return;
        if (slot == 4 && At(self, 0xc) >= 2) Ev(vtfaces::CallSlot(self + 8, 4, 0, a)); // RemoveRef
        if (slot == 5) Ev(vtfaces::CallSlot(self + 8, 5, 0, a));                      // RefCount
        return;
    }
    if (op >= kPrimarySlots) { // the service face
        const unsigned slot = op - kPrimarySlots;
        uint8_t *const face = self + 4;
        if (UnknownOp(r, self, face, slot)) return;
        switch (slot) {
        case 4: a[0] = r() % 3 ? Sys::kServiceId : r(); vtfaces::CallSlot(face, 4, 1, a); break;
        case 7: a[0] = JunkBool(r); vtfaces::CallSlot(face, 7, 1, a); break;
        case 6:
        case 8:  // Init
        case 9:  // Shutdown
            Ev(vtfaces::CallSlot(face, slot, 0, a) & 0xff);
            break;
        case 10:
        case 11: a[0] = r(); Ev(vtfaces::CallSlot(face, slot, 1, a) & 0xff); break;
        default: Ev(vtfaces::CallSlot(face, slot, 0, a)); break; // 3, 5, 12
        }
        return;
    }
    const unsigned slot = op;
    if (UnknownOp(r, self, self, slot)) return;
    VFake &res = gV[kResources + r() % 8];
    switch (slot) {
    case 3:
    case 4:
        if (!Count(self, 0x20)) return;
        a[0] = r() % Count(self, 0x20);
        Ev(Norm(vtfaces::CallSlot(self, slot, 1, a)));
        return;
    case 5: a[0] = P(&gV[kTimers + r() % 3]); vtfaces::CallSlot(self, 5, 1, a); return;
    case 6:
        if (!Count(self, 0x20)) return;
        a[0] = r() % Count(self, 0x20);
        vtfaces::CallSlot(self, 6, 1, a);
        return;
    case 7:
    case 8:
        if (!Count(self, 0x2c)) return;
        a[0] = r() % Count(self, 0x2c);
        Ev(Norm(vtfaces::CallSlot(self, slot, 1, a)));
        return;
    case 9: a[0] = r() % 5; Ev(Norm(vtfaces::CallSlot(self, 9, 1, a))); return;
    case 10: a[0] = P(&gV[kManagers + r() % 3]); vtfaces::CallSlot(self, 10, 1, a); return;
    case 11:
        if (!Count(self, 0x2c)) return;
        a[0] = r() % Count(self, 0x2c);
        a[1] = JunkBool(r);
        vtfaces::CallSlot(self, 11, 2, a);
        return;
    case 12: a[0] = r(); vtfaces::CallSlot(self, 12, 1, a); return; // the mode is the low byte
    case 13: {
        // Narrowing: not onto a key mapped to null or to another name (the original's null RemoveResource).
        if (!(res.w[0] & 2)) {
            const uint32_t k[2] = {res.w[3], res.w[4]};
            uint32_t out = 0x5e5e5e5e;
            const uint32_t q[3] = {P(k), P(kNames[res.w[6]]), P(&out)};
            const uint32_t found = vtfaces::CallSlot(self, 17, 3, q) & 0xff;
            Ev(found);
            Ev(NormOut(out));
            if (found && out == 0) return;
            if (found && out != 0x5e5e5e5e) --AsFake(out)->refs; // the caller's reference, dropped
        }
        a[0] = P(&res);
        vtfaces::CallSlot(self, 13, 1, a);
        return;
    }
    case 14: DrawKey(r, key); a[0] = P(key); vtfaces::CallSlot(self, 14, 1, a); return;
    case 15: a[0] = P(&res); a[1] = r(); vtfaces::CallSlot(self, 15, 2, a); return;
    case 16: a[0] = P(&res); vtfaces::CallSlot(self, 16, 1, a); return;
    case 17: {
        const char *const names[4] = {nullptr, "walk", "WALK", "run"};
        DrawKey(r, key);
        uint32_t out = 0x5e5e5e5e;
        a[0] = P(key);
        a[1] = P(names[r() % 4]);
        a[2] = P(&out);
        Ev(vtfaces::CallSlot(self, 17, 3, a) & 0xff);
        Ev(NormOut(out));
        if (out != 0x5e5e5e5e && out) --AsFake(out)->refs;
        return;
    }
    case 18:
    case 19: Ev(Norm(vtfaces::CallSlot(self, slot, 0, a))); return;
    case 20: {
        const uint32_t limits[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, Sys::kCacheLimitKB};
        a[0] = limits[r() % 12];
        vtfaces::CallSlot(self, 20, 1, a);
        return;
    }
    case 21:
    case 22:
    case 25:
    case 26: vtfaces::CallSlot(self, slot, 0, a); return;
    case 23:
        DrawKey(r, key);
        DrawKey(r, next);
        a[0] = P(key);
        a[1] = P(next);
        a[2] = r();
        a[3] = r();
        vtfaces::CallSlot(self, 23, 4, a);
        return;
    case 24: DrawKey(r, key); a[0] = P(key); vtfaces::CallSlot(self, 24, 1, a); return;
    case 27: DrawStream(r); a[0] = P(&F(3)); Ev(vtfaces::CallSlot(self, 27, 1, a) & 0xff); return;
    case 28: a[0] = P(&F(4)); Ev(vtfaces::CallSlot(self, 28, 1, a) & 0xff); return;
    case 29: a[0] = r() % 4 ? P(&gV[kTimers + r() % 3]) : 0; Ev(vtfaces::CallSlot(self, 29, 1, a)); return;
    case 31: a[0] = r() % 4 ? P(&gV[kManagers + r() % 3]) : 0; Ev(vtfaces::CallSlot(self, 31, 1, a)); return;
    case 38: {
        DrawKey(r, key);
        a[0] = P(key);
        const uint32_t found = vtfaces::CallSlot(self, 38, 1, a);
        Ev(found == P(gEmpty)); // the shared empty history (each side's own), or a node's
        if (found != P(gEmpty)) Ev(Norm(found));
        for (uint32_t k = 0; k < 16; ++k) Ev(At(reinterpret_cast<const void *>(uintptr_t(found)), 4 * k));
        return;
    }
    case 40: {
        uint32_t out[8];
        std::memset(out, 0x5e, sizeof(out));
        a[0] = P(out);
        Ev(vtfaces::CallSlot(self, 40, 1, a));
        for (uint32_t w : out) Ev(w);
        return;
    }
    case 43: Ev(Norm(vtfaces::CallSlot(self, 43, 0, a))); return;
    case 45: {
        const float f = reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(self, 45))(self, nullptr);
        uint32_t bits;
        std::memcpy(&bits, &f, 4);
        Ev(bits);
        return;
    }
    default: Ev(vtfaces::CallSlot(self, slot, 0, a)); return; // 30, 32-37, 39, 41, 42, 44
    }
}

// The start of a side: the fakes, the services, the clock, the object (counted once), logged.
uint8_t *BeginSide(Blob &b, Globals &g, std::mt19937 &r, Mode mode)
{
    gFrameworkIndex = 0;
    BuildServices(g);
    BuildVFakes(r);
    gStream.clear();
    gStreamAt = 0;
    gClock = r();
    gEmpty = EmptyHistory(mode);
    uint8_t *const self = MakeSystem(mode);
    LogObject(b, self);
    return self;
}
unsigned DrawOp(std::mt19937 &r, bool sweep, unsigned i)
{
    const unsigned op = sweep && i < 2 * kOpCount ? i % kOpCount : r() % (kOpCount + 16);
    return op < kOpCount ? op : kWeighted[op % 7];
}

// The end: the last Release (through the primary or the service face), or the deleting destructor (the cRZUnknownMT
// face's slot 3) with either flag; then the fakes' counts, the shared empty history, the calls and the svcfx fakes.
void EndSide(Blob &b, std::mt19937 &r, uint8_t *self, shape::DeleteRecorder &deletes)
{
    uint32_t none[4] = {};
    const unsigned end = r() % 4;
    {
        difftest::NotCounted bookkeeping;
        gEv.reserve(gEv.size() + 0x4000); // the log does not grow (delete its buffer) inside the window
    }
    deletes.Release();
    deletes.Begin();
    uint32_t last = 0;
    if (end < 2) {
        for (uint32_t left = At(self, 0xc); left > 1; --left) vtfaces::CallSlot(self, 2, 0, none);
        last = vtfaces::CallSlot(end ? self + 4 : self, 2, 0, none);
    } else {
        none[0] = end == 3;
        vtfaces::CallSlot(self + 8, 3, 1, none);
    }
    deletes.End();
    Ev(last);
    b.push_back(end);
    b.push_back(uint32_t(deletes.Count()));
    b.push_back(deletes.Deleted(self));
    b.push_back(deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, self, Sys::kSize));
    if (end == 2) ::operator delete(self); // destroyed, not freed
    deletes.Release();

    LogVFakes(b);
    DumpWords(b, gEmpty, 0x40, "dddddddddddddddd");
    b.insert(b.end(), gEv.begin(), gEv.end());
    CaptureFakes(b);
    CaptureAllocated(b);
    gEv.clear();
}

// One seed on one side. `sweep`: every operation twice, in order, before the drawn ones.
void RunSide(Blob &b, Mode mode, uint32_t seed, shape::DeleteRecorder &deletes, bool sweep)
{
    std::mt19937 r(seed * 2654435761u + 41);
    ResetAll();
    Globals g;
    uint8_t *const self = BeginSide(b, g, r, mode);
    const unsigned ops = sweep ? 2 * kOpCount + r() % 24 : 4 + r() % 40;
    for (unsigned i = 0; i < ops; ++i) {
        const unsigned op = DrawOp(r, sweep, i);
        Ev(0xc0de0000u | op);
        RunOp(r, self, op);
        LogObject(b, self);
    }
    EndSide(b, r, self, deletes);
}

// Three resident resources under keys of their own, then removed from the middle, the head and the tail: the drawn runs
// never unlink a resident entry that has one after it.
void RunUnlinkSide(Blob &b, Mode mode, uint32_t seed, shape::DeleteRecorder &deletes)
{
    std::mt19937 r(seed * 2654435761u + 47);
    ResetAll();
    Globals g;
    uint8_t *const self = BeginSide(b, g, r, mode);
    for (uint32_t i = 0; i < 3; ++i) {
        gV[kResources + i].w[3] = 0x7e570000u + i;
        uint32_t a[1] = {P(&gV[kResources + i])};
        vtfaces::CallSlot(self, 13, 1, a);
        LogObject(b, self);
    }
    for (uint32_t i : {1u, 2u, 0u}) {
        uint32_t a[1] = {P(&gV[kResources + i])};
        vtfaces::CallSlot(self, 16, 1, a);
        LogObject(b, self);
    }
    EndSide(b, r, self, deletes);
}

// The adapters' test: marker stubs for the primary table (each logs its slot, then calls the side's own slot).
template <size_t> using ArgWord = uint32_t;
std::array<void *, kPrimarySlots> gForward;
template <unsigned S, class Seq> struct Marker;
template <unsigned S, size_t... I> struct Marker<S, std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(void *self, void *, ArgWord<I>... args)
    {
        Ev(0x7a);
        Ev(S);
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, ArgWord<I>...)>(gForward[S])(self, nullptr, args...);
    }
};
float __fastcall MarkerFloat(void *self, void *)
{
    Ev(0x7a);
    Ev(45);
    return reinterpret_cast<float(__fastcall *)(void *, void *)>(gForward[45])(self, nullptr);
}
constexpr unsigned kArity[kPrimarySlots] = {2, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 2, 1, 3, 0, 0, 1, 0, 0,
                                            4, 1, 0, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0};
template <size_t... S> std::array<void *, kPrimarySlots> MarkerTable(std::index_sequence<S...>)
{
    std::array<void *, kPrimarySlots> t = {reinterpret_cast<void *>(&Marker<unsigned(S), std::make_index_sequence<kArity[S]>>::Fn)...};
    t[45] = reinterpret_cast<void *>(&MarkerFloat);
    return t;
}
const std::array<void *, kPrimarySlots> gMarkers = MarkerTable(std::make_index_sequence<kPrimarySlots>());

// The nine hooked bodies, as one side calls them (the image's at their RVAs, or ours).
struct AdapterSet {
    uint32_t(__fastcall *getTimer)(void *, void *, int32_t);
    uint32_t(__fastcall *getManager)(void *, void *, int32_t);
    void(__fastcall *setCacheLimit)(void *, void *, uint32_t);
    void(__fastcall *flushCached)(void *, void *);
    void(__fastcall *flushResident)(void *, void *);
    void(__fastcall *resetPredictiveStats)(void *, void *);
    int32_t(__fastcall *managerCount)(void *, void *);
    uint32_t(__fastcall *randomUint32)(void *, void *);
    float(__fastcall *randomFloat)(void *, void *);
};
template <class Fn> Fn ImageFn(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress<void>(rva)); }
AdapterSet ImageAdapters()
{
    AdapterSet s;
    s.getTimer = ImageFn<decltype(s.getTimer)>(0x9dac40);
    s.getManager = ImageFn<decltype(s.getManager)>(0x9dabe0);
    s.setCacheLimit = ImageFn<decltype(s.setCacheLimit)>(0x9dba10);
    s.flushCached = ImageFn<decltype(s.flushCached)>(0x9dada0);
    s.flushResident = ImageFn<decltype(s.flushResident)>(0x9dadd0);
    s.resetPredictiveStats = ImageFn<decltype(s.resetPredictiveStats)>(0x9db870);
    s.managerCount = ImageFn<decltype(s.managerCount)>(0x9db270);
    s.randomUint32 = ImageFn<decltype(s.randomUint32)>(0x9db390);
    s.randomFloat = ImageFn<decltype(s.randomFloat)>(0x9db370);
    return s;
}
AdapterSet OurAdapters()
{
    AdapterSet s;
    s.getTimer = reinterpret_cast<decltype(s.getTimer)>(&Adapters::GetTimer);
    s.getManager = reinterpret_cast<decltype(s.getManager)>(&Adapters::GetManager);
    s.setCacheLimit = reinterpret_cast<decltype(s.setCacheLimit)>(&Adapters::SetCacheLimit);
    s.flushCached = reinterpret_cast<decltype(s.flushCached)>(&Adapters::FlushCached);
    s.flushResident = reinterpret_cast<decltype(s.flushResident)>(&Adapters::FlushResident);
    s.resetPredictiveStats = reinterpret_cast<decltype(s.resetPredictiveStats)>(&Adapters::ResetPredictiveStats);
    s.managerCount = reinterpret_cast<decltype(s.managerCount)>(&Adapters::ManagerCount);
    s.randomUint32 = reinterpret_cast<decltype(s.randomUint32)>(&Adapters::RandomUint32);
    s.randomFloat = reinterpret_cast<decltype(s.randomFloat)>(&Adapters::RandomFloat);
    return s;
}

void RunAdapterSide(Blob &b, Mode mode, uint32_t seed, shape::DeleteRecorder &deletes)
{
    const AdapterSet s = mode == kOriginal ? ImageAdapters() : OurAdapters();
    std::mt19937 r(seed * 2654435761u + 43);
    ResetAll();
    Globals g;
    uint8_t *const self = BeginSide(b, g, r, mode);
    for (unsigned i = 0, n = r() % 12; i < n; ++i) {
        const unsigned op = DrawOp(r, false, i);
        Ev(0xc0de0000u | op);
        RunOp(r, self, op);
    }
    uint32_t a[2] = {P(&gV[kTimers + r() % 3])};
    vtfaces::CallSlot(self, 5, 1, a); // a timer and a manager to find
    a[0] = P(&gV[kManagers + r() % 3]);
    vtfaces::CallSlot(self, 10, 1, a);
    for (unsigned i = 0, n = 1 + r() % 4; i < n; ++i) {
        a[0] = P(&gV[kResources + r() % 8]);
        a[1] = r();
        vtfaces::CallSlot(self, 15, 2, a); // cached
    }
    LogObject(b, self);

    void *const saved = *reinterpret_cast<void **>(self);
    std::memcpy(gForward.data(), saved, sizeof(gForward));
    *reinterpret_cast<const void **>(self) = gMarkers.data();
    for (unsigned round = 0; round < 2; ++round) {
        Ev(0xadad0000u | round);
        Ev(Norm(s.getTimer(self, nullptr, int32_t(r() % Count(self, 0x20)))));
        Ev(Norm(s.getManager(self, nullptr, int32_t(r() % Count(self, 0x2c)))));
        Ev(uint32_t(s.managerCount(self, nullptr)));
        Ev(s.randomUint32(self, nullptr));
        const float f = s.randomFloat(self, nullptr);
        uint32_t bits;
        std::memcpy(&bits, &f, 4);
        Ev(bits);
        s.resetPredictiveStats(self, nullptr);
        s.setCacheLimit(self, nullptr, r() % 12);
        s.flushCached(self, nullptr);
        s.flushResident(self, nullptr);
    }
    *reinterpret_cast<void **>(self) = saved;
    LogObject(b, self);
    EndSide(b, r, self, deletes);
}

} // namespace

// The creator 0x9dae50 and through it every slot of the three faces, the constructor 0x9d9f90, the destructor
// 0x9da500 and the deleting destructor 0x9da600: the original's object against ours.
// The functions reached that way (each entry of db/status/cSceneDBAnimSystem.jsonl): QueryInterface 0x9db320 and its
// adjustors 0x9db35d, 0x9db365; Init 0x9daf20; Shutdown 0x9dba40; AddTimer 0x9da6d0; RemoveTimerAt 0x9db540;
// FindManager 0x9dabf0; AddManager 0x9da630; RemoveManagerAt 0x9db3a0; SetChannelStrategyMode 0x9dba00; AddResident
// 0x9da9e0; AddKey 0x9da930; AddCached 0x9dbb00; RemoveResource 0x9db610; FindResource 0x9dac50; RecordPredictive
// 0x9da770; ErasePredictive 0x9dad00; ClearPredictive 0x9dacf0 and its map clear 0x9dbec0; Read 0x9db090; Write
// 0x9db890; IndexOfTimer 0x9daef0; IndexOfManager 0x9daec0; FindPredictive 0x9dae00; PredictiveHistogram 0x9db280;
// GetPerlin 0x9db240; the deleting destructor's adjustor 0x9da5ec; the map helpers 0x9d9af0 (resource insert),
// 0x9d9d10 (predictive insert), 0x9dbd90 (insert-at), 0x9d9ef0 (predictive search), 0x9da310 (erase).
DIFF_TEST(SG_SceneDBAnimSystem, 0x9dae50)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    SeedControl seeds;
    AllocatorScope allocator;
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 1; seed <= 300; ++seed, ++ctx.cases) {
        Blob sides[2];
        RunSide(sides[0], kOriginal, seed, deletes, seed % 8 == 0);
        RunSide(sides[1], kOurs, seed, deletes, seed % 8 == 0);
        if (!Same(ctx, sides[0], sides[1], "SceneDBAnimSystem", seed)) return;
    }
    for (uint32_t seed = 1; seed <= 20; ++seed, ++ctx.cases) {
        Blob sides[2];
        RunUnlinkSide(sides[0], kOriginal, seed, deletes);
        RunUnlinkSide(sides[1], kOurs, seed, deletes);
        if (!Same(ctx, sides[0], sides[1], "SceneDBAnimSystemUnlink", seed)) return;
    }
}

// Every slot of ours (46 primary, 13 service, 6 cRZUnknownMT) is our own code, and each one (every slot twice first,
// then drawn operations) does on our object through our tables what the image's slot does through the image's tables.
DIFF_TEST(SG_SceneDBAnimSystem_Slots, 0x9da600)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    SeedControl seeds;
    {
        auto *const self = reinterpret_cast<uint8_t *>(static_cast<nGZSceneDBAnim::cISceneDBAnimSystem *>(Sys::Create()));
        const unsigned counts[3] = {kPrimarySlots, kServiceSlots, 6};
        const uint32_t at[3] = {0, 4, 8};
        for (unsigned t = 0; t < 3; ++t) {
            const auto *const table = *reinterpret_cast<void *const *const *>(self + at[t]);
            for (unsigned i = 0; i < counts[t]; ++i, ++ctx.cases)
                if (InImage(table[i])) ctx.Fail("table +%#x slot %u is the image's", at[t], i);
        }
        uint32_t flag[1] = {1};
        vtfaces::CallSlot(self + 8, 3, 1, flag);
    }
    AllocatorScope allocator;
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 1; seed <= 200; ++seed, ++ctx.cases) {
        Blob sides[2];
        RunSide(sides[0], kOursImageTables, seed, deletes, true);
        RunSide(sides[1], kOurs, seed, deletes, true);
        if (!Same(ctx, sides[0], sides[1], "SceneDBAnimSystemSlots", seed)) return;
    }
}

// The nine hooked bodies (GetTimer 0x9dac40, GetManager 0x9dabe0, SetCacheLimit 0x9dba10, FlushCached 0x9dada0,
// FlushResident 0x9dadd0, ResetPredictiveStats 0x9db870, ManagerCount 0x9db270, RandomUint32 0x9db390, RandomFloat
// 0x9db370), each called directly on an object whose primary table is the marker table: the image's on the original's
// object, ours on ours.
DIFF_TEST(SG_SceneDBAnimSystem_Adapters, 0x9dada0)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    SeedControl seeds;
    AllocatorScope allocator;
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 1; seed <= 200; ++seed, ++ctx.cases) {
        Blob sides[2];
        RunAdapterSide(sides[0], kOriginal, seed, deletes);
        RunAdapterSide(sides[1], kOurs, seed, deletes);
        if (!Same(ctx, sides[0], sides[1], "SceneDBAnimSystemAdapters", seed)) return;
    }
}
