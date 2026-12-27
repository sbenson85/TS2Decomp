// Differential tests for cTSAudioSoundInstance (lane 261222zq, src/audio/cTSAudioSoundInstance.h): the whole class in the
// standalone shape, and the services' getters it uses (src/audio/cTSAudioSoundInstanceServices.h).
//
// audio_sound_instance_run: three instances built by the original factory (0x22fb09: operator new 0x22f2ea, constructor
// 0x22ee5f, vtables 0xdab620 / 0xdab78c) against three built by ours, each driven through its own vtables by the same
// random operations: every one of the 90 slots and the +4 face's thunks (0x230745, 0x22f40c, 0x2307b5), the instances
// grouped with each other as master and children, then destroyed (Release 0x23078f or the deleting destructor 0x22f3ce
// through its thunk 0x22f3c6: the destructor 0x22f1f3, operator delete 0x22f357). The helpers run through the slots:
// 0x232715 (the group's blend) and 0x230db4 (group mode), both also called directly (0x231744 blends only an instance
// with children and a manager, so the way out of the group mode and the blend without a manager have no caller), 0x23110e
// (the default sound), 0x230fc3 (the data source), 0x22fb76 (the volume), and the cached services 0x23668c / 0x213f5c, 0x236634 / 0x236574, 0x236660 / 0x236599, 0x22ee3a.
// Everything outside the class is a recording fake (the manager, the listener, the services, the engine sound and its
// faces), or a real object compared by content (the property sets, the events, the messages, the log lines).
// Compared after every operation: the result, the calls in order with their arguments, every word of the three instances
// (the two vtable words through the vtable pairs), the children in order, the own properties, the definitions' counts, the
// service cells and every fake's count.
// audio_sound_instance_construct: the factory on 0xc5-filled memory. audio_sound_instance_pool: operator new and delete.
// audio_sound_instance_services: the getters with and without a framework, a service and a filled cell.
//
// Narrowings (what the tests leave out, and why; the same text is in the functions' db/status rows):
// - 0x22ee5f leaves +0x5c, +0xa8, +0xdc, +0xe0, +0xfc and the smoothed values' first words (+0x130, +0x14c, +0x168,
//   +0x184) as the pool block was; ours zeroes the first five. The run uses zeroed blocks (both sides then agree on every
//   word); the construct test checks exactly these words on a 0xc5 block.
// - 0x230b0d (SetFlag), 0x22f456 (ClearFlag) and 0x22fb01 (HasFlag) get flags 0..13: std::bitset<14> throws beyond.
// - Without a manager, only what the original can do without one: 0x231744 (Update: 0x2314d1 reads the manager),
//   0x230282 (Play), 0x230154 (Pause), 0x23089f (Resume), 0x22f765 (CreateSound: a sound then needs one), 0x22f941,
//   0x230800, 0x2314d1, 0x2315f8, 0x2316bb and 0x22f520 are not called; 0x231744 only for a category 4 sound not placed.
// - 0x2316bb (HandOverToFirstChild) is called only with a child and an engine sound, 0x22f520 (TakeOver) only from another
//   instance with an engine sound: the original dereferences both unchecked.
// - 0x231744 (Update) of an instance with a start delay running (+0x9c) has its engine sound: 0x231dd6 starts it unchecked
//   (Play sets the delay only with a sound; only Shutdown or a hand-over could take it away before the delay is over).
// - An engine sound always answers the data source holder's id (0x230fc3 and 0x2309f1 use the holder unchecked), and one
//   of a 3D instance the 3D and effect faces' (0x23110e, 0x23217a, 0x2321f6): cGZSndEa has them all. The extent face may
//   be missing.
// - Children are real instances: 0x232715 also reads the nearest member's position a second time and is passed the
//   listener's secondary point, neither used.
// - 0x231744's Get344 is never 0: 0x2324ee divides by it unchecked.
// - A NaN's sign and payload: 0x232715 (whose divisions 0x232bc5 make NaNs for a group with no weight, or an infinite one)
//   and what reads its results (0x22fc66, 0x22fb44, 0x231744) are compared with every NaN as one; nothing tells them apart.
// - GetDuration (0x22f45e) is not called on a ring of masters (it follows them without an end); AddChild (0x22f414) is
//   called only on an instance without a master (Allowed() case 73) so the random run cannot form a ring of masters.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundInstance.h"
#include "audio/cTSAudioSoundInstanceServices.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/RZFixedAllocator.h"
#include "rz/cRZStd.h"
#include "rz/cRZString.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace audiosndinst_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Inst = cTSAudioSoundInstance;

void *AsPointer(uint32_t word) { return reinterpret_cast<void *>(uintptr_t(word)); }

constexpr uint32_t kGameVT0 = 0xdab620, kGameVT4 = 0xdab78c;
template <unsigned Face> const void *OurTable()
{
    static void *const table = [] {
        alignas(8) static uint8_t memory[Inst::kSize];
        ::new (static_cast<void *>(memory)) Inst;
        void *vtable;
        std::memcpy(&vtable, memory + Face, sizeof vtable);
        return vtable;
    }();
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSAudioSoundInstance", kGameVT0, &OurTable<0>},
    {"cTSAudioSoundInstance (+4 cRZUnknown)", kGameVT4, &OurTable<4>},
};
REGISTER_VT_PAIRS(kPairs);

// The functions the run drives through the original's two tables, by slot: the construct test checks them, so a slot's
// number here and the function its db/status row names cannot part.
constexpr uint32_t kGameSlots0[] = {
    0x230721, 0x22f3fe, 0x23078f, 0x230b9f, 0x22fcf9, 0x231513, 0x1fc130, 0x230ec0, 0x230b70, 0x230bd7, // slot 0
    0x230bb4, 0x230ed0, 0x230b00, 0x230b2b, 0x230ea4, 0x230d59, 0x230c6d, 0x230c2a, 0x230bfa, 0x230a62, // slot 10
    0x230f2d, 0x22fa77, 0x22faaf, 0x230b7a, 0x230b38, 0x230e45, 0x230edd, 0x230b5d, 0x2309f1, 0x230e81, // slot 20
    0x1dff70, 0x229b60, 0x230120, 0x2309ea, 0x231570, 0x22fa70, 0x2112e7, 0x2309a7, 0x2309cc, 0x2309ae, // slot 30
    0x230141, 0x23013a, 0x2306bd, 0x23064d, 0x22fcb4, 0x22fc66, 0x22fb44, 0x22fcb0, 0x22fc4b, 0x232dca, // slot 40
    0x230148, 0x230775, 0x23074d, 0x23076e, 0x230767, 0x230760, 0x230788, 0x22fb01, 0x230b0d, 0x22f456, // slot 50
    0x230282, 0x231577, 0x230124, 0x230154, 0x23089f, 0x230265, 0x231371, 0x2314d1, 0x22f5fa, 0x22f765, // slot 60
    0x22fcee, 0x230133, 0x230ba7, 0x22f414, 0x2307bd, 0x2316bb, 0x2315f8, 0x22f520, 0x231566, 0x1694c0, // slot 70
    0x145520, 0x169f60, 0x1694c0, 0x231744, 0x22f941, 0x23167b, 0x22f45e, 0x232d28, 0x22fca0, 0x230800, // slot 80
};
constexpr uint32_t kGameSlots4[] = {
    0x230745, 0x22f40c, 0x2307b5, 0x22f3c6, 0x1b9538, 0x147a30, // slot 0
};

enum : unsigned {
    kFrameWork = 0, kComFw, kManager, kListener, kAmbience, kResources, kMessages, kStats, kSoundA, kSoundB, kSnd3D, kExtent,
    kEffects, kHolder, kStreamed, kNotify, kCompletion, kPlaylist, kSource, kNotDefinition,
};
constexpr unsigned kInstances = 3;
constexpr uint32_t kPageTag = 0x7c000000; // the instances' pool page
constexpr uint32_t kEventTag = 0x7b000000;
constexpr uint32_t kDefinitionTag = 0x7a000000;

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }
uint32_t Roll(uint32_t in = 2) { return 0x5500u | (Draw(in) != 0); } // true all but one time in `in`
uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
// A float's word with every NaN as one (the narrowing in the header).
uint32_t OneNaN(uint32_t w) { return (w & 0x7fffffff) > 0x7f800000 ? 0x7fc00000u : w; }
float Unit() { return float(Draw(1001)) / 1000.0f; }
float Between(float lo, float hi) { return lo + (hi - lo) * Unit(); }

// ---- the world (a seed's) ----
struct World {
    bool manager;   // the instances have a manager
    bool sound3D;   // the engine sound has the 3D faces
    bool extent;    // and the extent face
    bool streamed;  // and the streamed face
    bool notify;    // and the completion notification
    bool completes; // the manager has a completion function
    bool stats;     // there is an Esper statistics service
    bool messages;  // and a message server
    bool cells;     // the service cells are filled at the start
};
World gWorld;

// ---- two pools over real pages: the instances' and the events' ----
struct Pool {
    uint32_t blockSize, blocks, pageSize, cell, lock, tag;
    uint8_t *memory = nullptr;
    void Build(uint8_t fill)
    {
        if (!memory)
            memory = static_cast<uint8_t *>(VirtualAlloc(nullptr, pageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        std::memset(memory, fill, pageSize);
        auto *const page = reinterpret_cast<RZFixedPage *>(memory);
        uint8_t *first = nullptr;
        for (uint32_t k = blocks; k-- > 0;) {
            ::new (static_cast<void *>(Block(k))) uint8_t *(first);
            first = Block(k);
        }
        page->freeList = first;
        page->used = 0;
        page->next = page->prev = page;
        uint32_t *const pool = GameAddress<uint32_t>(cell);
        pool[0] = 0; // no slot of the pool is reached: a page never runs out, and the last one is kept
        pool[1] = P(page);
        pool[2] = 0;
    }
    uint8_t *Block(uint32_t k) const { return memory + 16 + k * blockSize; }
};
Pool gInstances{Inst::kSize, 57, 0x8000, Inst::kPool, Inst::kPoolLock, kPageTag};
Pool gEvents{0x34, 78, 0x1000, cTSAudioEvent::kPool, cTSAudioEvent::kPoolLock, kEventTag};

bool gLogLocks = false;
int32_t __fastcall LockLock(void *, void *)
{
    if (gLogLocks) Ev(0x10c1);
    return 1;
}
int32_t __fastcall LockUnlock(void *, void *)
{
    if (gLogLocks) Ev(0x10c2);
    return 0;
}
void *gLockVT[6] = {nullptr, reinterpret_cast<void *>(&LockLock), reinterpret_cast<void *>(&LockUnlock)};

// ---- what is logged by content ----
void LogText(const char *s)
{
    if (!s) return Ev(0xdead0003);
    uint32_t hash = 2166136261u, length = 0;
    for (; *s; ++s, ++length) hash = (hash ^ uint8_t(*s)) * 16777619u;
    Ev(length);
    Ev(hash);
}
void DumpAny(Blob &b, void *any)
{
    if (!any) return b.push_back(0xdead0001);
    b.push_back((*static_cast<uint32_t(__thiscall ***)(void *)>(any))[4](any));
    b.push_back(static_cast<const uint32_t *>(any)[1]);
}
template <class Set> void DumpProperties(Blob &b, Set *set)
{
    uint32_t key = 0;
    void *value = nullptr;
    for (bool ok = set->GetFirst(&key, &value); ok; ok = set->GetNext(&key, &value)) {
        b.push_back(key);
        DumpAny(b, value);
    }
}
// The log line: cRZStd's slot 2 (cdecl): the object, the channel and level, the format, the arguments by the format.
int32_t __cdecl LogLine(cRZStd *self, const char *channel, int32_t level, const char *format, ...)
{
    Ev(0x10600);
    LogText(self->mFile);
    Ev(self->mLine);
    Ev(self->mFlags);
    Ev(P(channel));
    Ev(uint32_t(level));
    LogText(format);
    va_list args;
    va_start(args, format);
    for (const char *f = format; *f; ++f) {
        if (*f != '%') continue;
        ++f;
        while ((*f >= '0' && *f <= '9') || *f == '.') ++f;
        if (*f == 's') {
            LogText(va_arg(args, const char *));
        } else if (*f == 'f') {
            const double d = va_arg(args, double);
            uint32_t w[2];
            std::memcpy(w, &d, 8);
            Ev(w[0]);
            Ev(w[1]);
        } else {
            const uint32_t w = va_arg(args, uint32_t);
            const uint32_t at = w - P(gInstances.memory); // SetOnListenerLevel (0x230edd) logs the object's address
            Ev(at < gInstances.pageSize ? kPageTag | at : w);
        }
    }
    va_end(args);
    return 0;
}
struct VtablePatch {
    void **slot;
    void *saved;
    VtablePatch(uint32_t vtable, unsigned index, void *stand) : slot(GameAddress<void *>(vtable + index * 4))
    {
        DWORD old;
        VirtualProtect(slot, 4, PAGE_READWRITE, &old);
        saved = *slot;
        *slot = stand;
    }
    ~VtablePatch() { *slot = saved; }
    VtablePatch(const VtablePatch &) = delete;
    VtablePatch &operator=(const VtablePatch &) = delete;
};

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDeleteSized(void *p, size_t) { ::operator delete(p); }
void __cdecl GameDelete(void *p) { ::operator delete(p); }

// ---- the fakes ----
uint32_t HandOut(uint32_t out, Obj &obj)
{
    ++obj.refs;
    *static_cast<void **>(AsPointer(out)) = &obj;
    return 0x5501u;
}
// A slot that returns a float (in st0, which the generic fakes cannot), `Args` words of arguments logged as they are.
using FloatFn = float (*)();
FloatFn gFloats[svcfx::kSlots];
template <unsigned Slot> float __fastcall Float0(Obj *self, void *)
{
    Ev(0x610000 | Slot);
    Ev(self->id);
    return gFloats[Slot]();
}
template <unsigned Slot> float __fastcall Float1(Obj *self, void *, uint32_t a)
{
    Ev(0x611000 | Slot);
    Ev(self->id);
    Ev(OneNaN(a));
    return gFloats[Slot]();
}
template <unsigned Slot, unsigned Args> void SetFloat(Obj &o, FloatFn fn)
{
    gFloats[Slot] = fn;
    o.table[Slot] = Args ? reinterpret_cast<void *>(&Float1<Slot>) : reinterpret_cast<void *>(&Float0<Slot>);
}
float CurveValue() { return Draw(8) == 0 ? 70000.0f : Between(0.0f, 65535.0f); }
float Fraction() { return Draw(6) == 0 ? 0.0f : Draw(5) == 0 ? 1.0f : Unit(); }

// The instance an operation runs on: the fakes read it to answer exactly on its limits now and then.
const uint8_t *gTarget;
template <class T> T Field(uint32_t offset) { return *reinterpret_cast<const T *>(gTarget + offset); }

void Point(uint32_t out)
{
    auto *const p = reinterpret_cast<float *>(uintptr_t(out));
    if (Draw(6) == 0) { // as far away as the sound's largest distance
        p[0] = Field<float>(0x70) + Field<float>(0x94);
        p[1] = Field<float>(0x74);
        p[2] = Field<float>(0x78);
        return;
    }
    const float reach = Draw(3) ? 12.0f : 90.0f;
    for (int i = 0; i < 3; ++i) p[i] = Between(-reach, reach);
}
uint32_t ListenerPoint(Obj *, uint32_t *a) { return Point(a[0]), 0x5501u; }
uint32_t ListenerPoints(Obj *, uint32_t *a) { return Point(a[0]), Point(a[1]), 0x5501u; }
uint32_t ListenerCamera(Obj *, uint32_t *a)
{
    Point(a[0]);
    auto *const forward = reinterpret_cast<float *>(uintptr_t(a[1]));
    for (int i = 0; i < 3; ++i) forward[i] = Between(-0.6f, 0.6f);
    return 0x5501u;
}

uint32_t GetSystemService(Obj *, uint32_t *a)
{
    struct Service {
        uint32_t id, iid;
        unsigned fake;
    };
    static const Service kServices[] = {{0x2ba80390, 0x4b8d3d02, kListener},
                                        {0x0c1e612a, 0x6c1a7e3d, kAmbience},
                                        {0x6d92870d, 0xcce5d62f, kResources},
                                        {0x8d127822, 0x6d1922a7, kStats}};
    for (const Service &s : kServices)
        if (s.id == a[0] && s.iid == a[1]) return s.fake == kStats && !gWorld.stats ? 0x5500u : HandOut(a[2], F(s.fake));
    return 0x5500u;
}
uint32_t GetClassObject(Obj *, uint32_t *a) { return Draw(8) == 0 ? 0x5500u : HandOut(a[2], F(kSoundA + Draw(2))); }

uint32_t ManagerQuery(Obj *, uint32_t *a)
{
    return a[0] == 0x1b3637c6 && gWorld.completes ? HandOut(a[1], F(kCompletion)) : 0x5500u;
}
uint32_t ManagerPost(Obj *, uint32_t *a)
{
    auto *const e = reinterpret_cast<cITSAudioEvent *>(uintptr_t(a[0]));
    Ev(e->GetEventId());
    DumpProperties(svcfx::gEv, e);
    return 0x5500u;
}
uint32_t ManagerName(Obj *, uint32_t *a)
{
    static const char *const kNames[] = {"name one", "the second", "third name of all", "4"};
    return P(kNames[(a[0] * 7 + a[1]) % 4]);
}
uint32_t RollHalf(Obj *, uint32_t *) { return Roll(); }
uint32_t RollMost(Obj *, uint32_t *) { return Roll(8); }
uint32_t RollRare(Obj *, uint32_t *) { return 0x5500u | (Draw(4) == 0); }
uint32_t GameSpeed(Obj *, uint32_t *) { return Draw(5); }
uint32_t gDivisor = 1;
uint32_t SpeedDivisor(Obj *, uint32_t *) { return gDivisor = 1 + Draw(4); }
uint32_t Elapsed(Obj *, uint32_t *)
{
    const uint32_t start = Field<uint32_t>(0x88), end = Field<uint32_t>(0x8c);
    switch (Draw(4)) {
    case 0: return start + (end - start) / gDivisor; // the sound's share of its time, exactly
    case 1: return end - Draw(260);                  // about to end (0x232d28 fades the priority over the last 250)
    }
    return Draw(3000);
}

cGZPropertySetUint32 *gDefinitions[2];
uint32_t GetSoundDefinition(Obj *, uint32_t *a)
{
    if (Draw(4) == 0) return 0x5500u;
    cGZPropertySetUint32 *const definition = gDefinitions[Draw(2)];
    definition->AddRef();
    *static_cast<void **>(AsPointer(a[3])) = definition;
    return 0x5501u;
}
uint32_t GetHitList(Obj *, uint32_t *a) { return Draw(4) == 0 ? 0x5500u : HandOut(a[3], F(kPlaylist)); }
uint32_t OpenDecoder(Obj *, uint32_t *a) { return Draw(4) == 0 ? 0x5500u : HandOut(a[2], F(kSource)); }
uint64_t __fastcall PickSoundId(Obj *self, void *)
{
    Ev(0x620000);
    Ev(self->id);
    return uint64_t(Draw(5)) << 32 | (0x1000 + Draw(5));
}
uint32_t PostMessageFake(Obj *, uint32_t *a)
{
    auto *const m = reinterpret_cast<cIGZMessage2Standard *>(uintptr_t(a[0]));
    Ev(m->GetType());
    Ev(m->HasData1());
    Ev(m->GetData1());
    Ev(m->HasData2());
    Ev(m->HasIGZUnknown());
    return 0x5501u;
}
uint32_t StatsName(Obj *, uint32_t *a)
{
    LogText(reinterpret_cast<const cRZString *>(uintptr_t(a[0]))->mString.c_str());
    return 0;
}
uint32_t SoundQuery(Obj *, uint32_t *a)
{
    switch (a[0]) {
    case 0x306077d2: return gWorld.sound3D ? HandOut(a[1], F(kSnd3D)) : 0x5500u;
    case 0x6b0446eb: return gWorld.sound3D && gWorld.extent ? HandOut(a[1], F(kExtent)) : 0x5500u;
    case 0x4b79c1a9: return gWorld.sound3D ? HandOut(a[1], F(kEffects)) : 0x5500u;
    case 0x09d002d2: return HandOut(a[1], F(kHolder));
    case 0x0c60e969: return gWorld.streamed ? HandOut(a[1], F(kStreamed)) : 0x5500u;
    case 0xe9d00a9a: return gWorld.notify ? HandOut(a[1], F(kNotify)) : 0x5500u;
    }
    return 0x5500u;
}
uint32_t SoundPosition(Obj *, uint32_t *a) { return Ev(OneNaN(a[0])), Ev(OneNaN(a[1])), Ev(OneNaN(a[2])), 0x5501u; }
uint32_t EffectLevel(Obj *, uint32_t *a) { return Ev(OneNaN(a[0])), 0; }
uint32_t HeldSource(Obj *, uint32_t *) { return Draw(4) == 0 ? P(&F(kSource)) : 0; }
uint32_t gFormat[2];
uint32_t SourceFormat(Obj *, uint32_t *)
{
    gFormat[1] = Draw(6) == 0 ? 0 : 8000 + Draw(40000);
    return Draw(5) == 0 ? 0 : P(gFormat);
}
uint32_t SourceSamples(Obj *, uint32_t *) { return Draw(8) == 0 ? 0x90000000u + Draw(99) : Draw(1000000); }

constexpr uint32_t kKeys[] = {0xff53dbf3, 0xff90aac8, 0xff050a94, 0xff3c2160, 0xff99d2d5, 0xffbdb196, 0xffa42951,
                              0xffaec905, 0xff0d6bf5, 0xff099db2, 0xff3ec880, 0xffff4e79, 0xff595ffd, 0xff0246fe,
                              0x8edd153b, 0xcef267ba, 0xfffbd55d, 0xeef50068, 0x0c433334, 0xff3071b9, 0x12345678};
constexpr unsigned kKeyCount = unsigned(std::size(kKeys));
constexpr uint32_t kFloatKeys[] = {0x0c433334, 0xff3071b9};

uint32_t KeyValue(uint32_t key, uint32_t r)
{
    switch (key) {
    case 0xeef50068: return r % 2;
    case 0xffff4e79: case 0xff595ffd: case 0xff0246fe: return r % 3 ? r % 700 : 0; // milliseconds
    case 0xffbdb196: case 0xffa42951: return r % 65536;
    case 0xff3c2160: return r % 2 ? r % 100 : 0;
    }
    return r % 5 ? r % 1500 : 0;
}
cGZPropertySetUint32 *MakeDefinition(std::mt19937 &rng, uint32_t tag)
{
    auto *const set = new cGZPropertySetUint32;
    set->AddRef();
    const unsigned sparse = 2 + rng() % 4;
    for (uint32_t key : kKeys) {
        if (rng() % sparse) continue;
        if (key == kFloatKeys[0] || key == kFloatKeys[1]) {
            gz::AnyFloat32 any(float(rng() % 300) / 100.0f);
            set->SetProperty(&key, &any);
        } else {
            gz::AnyUint32 any(KeyValue(key, rng()));
            set->SetProperty(&key, &any);
        }
    }
    svcfx::AddRange(set, sizeof(*set), tag);
    return set;
}

constexpr uint32_t kServiceCells[] = {0x10cc644, 0x10cc650, 0x10cc654, 0x10f5194};

void BuildWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 3u);
    svcfx::ResetAll();
    gWorld.manager = rng() % 12 != 0;
    gWorld.sound3D = rng() % 6 != 0;
    gWorld.extent = rng() % 4 != 0;
    gWorld.streamed = rng() % 2 != 0;
    gWorld.notify = rng() % 4 != 0;
    gWorld.completes = rng() % 4 != 0;
    gWorld.stats = rng() % 2 != 0;
    gWorld.messages = rng() % 4 != 0;
    gWorld.cells = rng() % 2 != 0;

    F(kFrameWork).Set(5, "ddp", 0, &GetSystemService);
    F(kComFw).Set(3, "ddp", 0, &GetClassObject);

    Obj &m = F(kManager);
    m.Set(0, "dp", 0, &ManagerQuery);
    m.Set(17, "x", 0, &ManagerPost); // the event, logged by content
    m.Set(60, "dd", 0, &ManagerName);
    m.Set(61, "d", 0x6100);
    m.Set(62, 0, 0, &Elapsed);
    m.Set(63, 0, 0, &RollHalf);
    m.Set(64, 0, 0, &RollMost);
    m.Set(65, 0, 0, &RollHalf);
    SetFloat<66, 0>(m, &Fraction);
    SetFloat<67, 0>(m, &Fraction);
    SetFloat<68, 1>(m, &Fraction);
    SetFloat<69, 1>(m, &CurveValue);
    SetFloat<70, 1>(m, &CurveValue);
    SetFloat<71, 1>(m, &CurveValue);
    SetFloat<72, 1>(m, &CurveValue);
    SetFloat<73, 1>(m, &CurveValue);
    SetFloat<74, 0>(m, &Fraction);
    SetFloat<75, 1>(m, &Fraction);
    SetFloat<76, 0>(m, [] { return Draw(5) == 0 ? 0.0f : Between(0.1f, 3.0f); });
    m.Set(77, 0, 0, &RollRare);
    m.Set(78, 0, 0, &GameSpeed);
    SetFloat<79, 0>(m, [] { return Draw(3) ? 1.0f : Between(0.5f, 3.0f); });
    SetFloat<80, 0>(m, &Fraction);
    SetFloat<81, 0>(m, [] { return Between(0.0f, 2.0f); });
    m.Set(82, 0, 0, &SpeedDivisor);

    Obj &l = F(kListener);
    l.Set(6, "p", 0, &ListenerPoint);
    l.Set(9, "pp", 0, &ListenerPoints);
    l.Set(11, "pp", 0, &ListenerCamera);
    SetFloat<9, 1>(F(kAmbience), &Fraction);
    Obj &r = F(kResources);
    r.Set(8, "dddp", 0, &GetSoundDefinition);
    r.Set(9, "dddp", 0, &GetHitList);
    r.Set(10, "ddp", 0, &OpenDecoder);
    F(kMessages).Set(4, "xd", 0, &PostMessageFake); // the message, logged by content
    F(kStats).Set(21, "x", 0, &StatsName);          // the name, logged by content
    F(kStats).Set(22, "x", 0, &StatsName);

    for (unsigned i : {kSoundA, kSoundB}) {
        Obj &s = F(i);
        s.Set(0, "dp", 0, &SoundQuery);
        s.Set(3, 0, 0, &RollMost);
        s.Set(6, "ddd", 0, &RollMost);
        s.Set(7, 0, 0, &RollMost);
        s.Set(8, 0, 0x5501);
        s.Set(9, 0, 0x5501);
        s.Set(13, "d");
        s.Set(17, "d", 0x5501);
        s.Set(18, 0, 0x5501);
        s.Set(21, "d", 0x5501);
        s.Set(22, "dddd", 0x5501);
        s.Set(25, "d", 0x5501);
        s.Set(27, "d", 0x5501);
    }
    F(kSnd3D).Set(5, "xxx", 0, &SoundPosition); // floats, every NaN logged as one
    F(kSnd3D).Set(12, "d", 0x5501);
    F(kSnd3D).Set(14, "d", 0x5501);
    F(kExtent).Set(4, "ddd");
    F(kEffects).Set(3, "x", 0, &EffectLevel); // floats, every NaN logged as one
    F(kEffects).Set(4, "x", 0, &EffectLevel);
    F(kEffects).Set(5, "d");
    F(kEffects).Set(6, "d");
    F(kHolder).Set(3, "pd", 0x5501);
    F(kHolder).Set(4, 0, 0, &HeldSource);
    F(kStreamed).Set(3, "d");
    F(kStreamed).Set(4, "d");
    F(kNotify).Set(3, "p", 0, &RollHalf);
    F(kPlaylist).table[12] = reinterpret_cast<void *>(&PickSoundId);
    F(kSource).Set(9, 0, 0, &SourceSamples);
    F(kSource).Set(12, 0, 0, &SourceFormat);
    F(kNotDefinition).Set(0, "dp", 0x5500);

    for (unsigned i = 0; i < 2; ++i) gDefinitions[i] = MakeDefinition(rng, kDefinitionTag + i * 0x1000);
    *GameAddress<void *>(0x10c9378) = &F(kFrameWork);
    *GameAddress<void *>(0x10f5194) = rng() % 2 ? &F(kFrameWork) : nullptr;
    *GameAddress<void *>(0x10f519c) = gWorld.messages ? &F(kMessages) : nullptr;
    *GameAddress<void *>(0x10cc644) = gWorld.cells ? &F(kListener) : nullptr;
    *GameAddress<void *>(0x10cc650) = gWorld.cells ? &F(kAmbience) : nullptr;
    *GameAddress<void *>(0x10cc654) = gWorld.cells ? &F(kResources) : nullptr;
    svcfx::gFrameworkIndex = kComFw;
}

// ---- driving an instance ----
template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot])(face, a...);
}
uint32_t Word(const void *object, uint32_t offset)
{
    return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(object) + offset);
}
void *Face4(void *object) { return static_cast<uint8_t *>(object) + 4; }

struct ListNode {
    ListNode *next, *prev;
    void *value;
};
unsigned ChildCount(const void *object) { return Word(object, 0x108); }

// The words of an instance: +0 / +4 the tables, +0x4c the own properties and +0x104 the children's list apart.
constexpr char kWords[] = "xxdd dddd dddd d" // +0x00
                          "ppp pppx pp"       // +0x34 (the manager, the sound, its faces, the sets, ...)
                          "ddd ddd dddd dddd" // +0x58
                          "dddd dddd dddd dddd dddd dddd ddddd" // +0x90
                          "xdp"               // +0x104
                          "dddd dddd dddd dddd dddd dddd dddd dddd dddd dddd"; // +0x110

void Dump(Blob &b, void *object, vtpair::Side side)
{
    b.push_back(vtpair::IsTableOf(Word(object, 0), side, kGameVT0) ? 0x7a000000u : 0xbad);
    b.push_back(vtpair::IsTableOf(Word(object, 4), side, kGameVT4) ? 0x7a000004u : 0xbad);
    uint32_t words[Inst::kSize / 4];
    std::memcpy(words, object, Inst::kSize);
    for (uint32_t at = 0xb0; at < 0xfc; at += 4) words[at / 4] = OneNaN(words[at / 4]); // the distances .. the filters
    for (uint32_t at : {0x70, 0x74, 0x78, 0x7c, 0x80, 0x84, 0xa4, 0xa8, 0xac, 0x1a0, 0x1a4})
        words[at / 4] = OneNaN(words[at / 4]);
    svcfx::DumpWords(b, words, Inst::kSize, kWords);
    auto *const head = static_cast<ListNode *>(AsPointer(Word(object, 0x104)));
    for (ListNode *n = head->next; n != head; n = n->next) {
        b.push_back(svcfx::Norm(P(n->value)));
        if (n->next->prev != n) b.push_back(0xbad);
    }
    if (auto *const own = static_cast<cGZPropertySetUint32 *>(AsPointer(Word(object, 0x4c)))) {
        b.push_back(own->mRefCount);
        DumpProperties(b, own);
    } else {
        b.push_back(0);
    }
}

struct Op {
    unsigned kind, target;
    uint32_t a, b, c;
};
constexpr unsigned kFace4 = 100; // the +4 face's slots
constexpr unsigned kGroupMode = 110; // SetGroupMode 0x230db4
constexpr unsigned kBlend = 111;     // BlendGroup 0x232715

// Both are private: their addresses through explicit instantiations, which access checks leave alone.
using GroupModeFn = void (Inst::*)(bool);
using BlendFn = void (Inst::*)(const Inst::Vec3 &, const Inst::Vec3 &, const Inst::Vec3 &);
GroupModeFn GroupModeMember();
BlendFn BlendMember();
template <GroupModeFn GroupMode, BlendFn Blend> struct PrivateAccess {
    friend GroupModeFn GroupModeMember() { return GroupMode; }
    friend BlendFn BlendMember() { return Blend; }
};
template struct PrivateAccess<&Inst::SetGroupMode, &Inst::BlendGroup>;
void SetGroupMode(void *object, bool on, vtpair::Side side)
{
    if (side == vtpair::Side::Ours) (static_cast<Inst *>(object)->*GroupModeMember())(on);
    else reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(GameAddress<void>(0x230db4))(object, on);
}
void Blend(void *object, const Inst::Vec3 (&points)[3], vtpair::Side side)
{
    if (side == vtpair::Side::Ours) return (static_cast<Inst *>(object)->*BlendMember())(points[0], points[1], points[2]);
    using Fn = void(__thiscall *)(void *, const void *primary, const void *secondary, const void *camera, const void *front);
    reinterpret_cast<Fn>(GameAddress<void>(0x232715))(object, &points[0], nullptr, &points[1], &points[2]);
}

// Finite, mostly ordinary; a few large ones. The original's float to integer conversions see both.
float Number(uint32_t r)
{
    static const float kNumbers[] = {0.0f, 1.0f, 0.5f, -1.0f, 2.0f, 64.0f, 1000.0f, 65535.0f, -0.0f, 1e10f, 3e19f, -3e9f};
    return r % 3 ? float(int32_t(r / 3 % 20001) - 10000) / 512.0f : kNumbers[r / 3 % std::size(kNumbers)];
}
float Seconds(uint32_t r)
{
    static const float kSeconds[] = {0.0f, 0.0f, 0.1f, 0.5f, 2.0f, 0.0004f};
    return kSeconds[r % std::size(kSeconds)];
}
uint32_t Milliseconds(uint32_t r)
{
    static const uint32_t kMilliseconds[] = {0, 1, 16, 33, 100, 250, 1000, 5000};
    return kMilliseconds[r % std::size(kMilliseconds)];
}

std::vector<Op> MakeOps(uint32_t seed)
{
    std::mt19937 rng(seed);
    std::vector<Op> ops;
    const auto add = [&](unsigned kind, unsigned target, uint32_t a) {
        ops.push_back({kind, target, a, uint32_t(rng()), uint32_t(rng())});
    };
    const bool eager = rng() % 8 != 0; // most seeds set the instances up as the manager does
    for (unsigned i = 0; i < kInstances; ++i) {
        add(3, i, 1);
        if (!eager) continue;
        if (rng() % 4) add(58, i, 10);
        if (rng() % 6) add(18, i, rng());
        for (uint32_t flag : {2, 3, 4, 9})
            if (rng() % 3 == 0) add(58, i, flag);
        add(13, i, rng() % 9);
        if (rng() % 6) add(4, i, 0);
        if (rng() % 2) add(20, i, rng());
        if (rng() % 2) add(9, i, rng()), add(10, i, rng());
        if (rng() % 4 == 0) add(23, i, rng());
        if (rng() % 4 == 0) add(24, i, rng());
        if (rng() % 2) add(25, i, rng());
        if (rng() % 5) add(60, i, 0);
    }
    if (rng() % 5 == 0) { // a child with a child of its own, then handed the group (0x2316bb joins the two lists)
        add(73, 1, 2);
        add(73, 0, 2);
        if (rng() % 2) add(83, 0, rng());
        add(75, 0, 0);
    }
    if (rng() % 3 == 0) add(73, 0, 1);
    if (rng() % 3 == 0) add(73, 0, 2);
    const unsigned n = 12 + rng() % 34;
    for (unsigned i = 0; i < n; ++i) {
        const uint32_t pick = rng() % 100;
        const unsigned target = rng() % 2 ? 0 : rng() % kInstances;
        if (pick < 40) add(83, target, rng());
        else if (pick < 44) add(60, target, rng());
        else if (pick < 48) add(16, target, rng());
        else if (pick < 50) add(kFace4 + rng() % 3, target, rng());
        else if (pick < 52) add(rng() % 2 ? kGroupMode : kBlend, target, rng());
        else if (pick < 57) add(87, target, rng());
        else add(rng() % 90, target, rng());
    }
    return ops;
}

// Whether the original can run this operation (the narrowings above); read from the instance's words (the same on
// both sides).
bool Allowed(void *const (&objects)[kInstances], const Op &op)
{
    void *const o = objects[op.target];
    void *const other = objects[(op.target + 1 + op.a % 2) % kInstances];
    const uint32_t flags = Word(o, 0xc);
    if (!gWorld.manager) {
        switch (op.kind) {
        case 60: case 63: case 64: case 66: case 67: case 69: case 75: case 76: case 77: case 84: case 89: return false;
        case 83: return Word(o, 0x114) == 4 && !(flags >> 1 & 1);
        }
    }
    switch (op.kind) {
    case 58: return op.a % 14 != 10 || (gWorld.sound3D && (!Word(o, 0x38) || Word(o, 0x3c)));
    case 73: return Word(o, 0x10c) == 0;
    case 75: return ChildCount(o) && Word(o, 0x38);
    case 77: return Word(other, 0x38) != 0;
    case 83: return Word(o, 0x38) || !Word(o, 0x9c);
    case 86: {
        const void *at = o;
        for (unsigned i = 0; i <= kInstances; ++i)
            if (!(at = AsPointer(Word(at, 0x10c)))) return true;
        return false;
    }
    }
    return true;
}

void RunOp(Blob &b, void *const (&objects)[kInstances], const Op &op, vtpair::Side side)
{
    void *const o = objects[op.target];
    void *const other = objects[(op.target + 1 + op.a % 2) % kInstances];
    const uint32_t key = kKeys[op.a % kKeyCount];
    const auto word = [&](uint32_t v) { b.push_back(v); };
    const auto low = [&](uint32_t v) { b.push_back(v & 0xff); };
    const auto number = [&](float v) { b.push_back(OneNaN(Bits(v))); };
    const auto vector = [&](const float *v) {
        for (int i = 0; i < 3; ++i) b.push_back(OneNaN(Bits(v[i])));
    };
    float v[3] = {Number(op.a), Number(op.b), Number(op.c)};
    gTarget = static_cast<const uint8_t *>(o);
    gDivisor = 1;
    switch (op.kind) {
    case 0: case kFace4 + 0: {
        static const uint32_t kIids[] = {1, Inst::kIid, 0x12345678, 0x2d8ccccc};
        void *const face = op.kind ? Face4(o) : o;
        uint32_t out = 0x5e5e5e5e;
        const uint32_t ok = Slot<uint32_t>(face, 0, kIids[op.b % 4], &out) & 0xff;
        low(ok);
        word(svcfx::NormOut(out));
        if (ok) word(Slot<uint32_t>(face, 2));
        break;
    }
    case 1: word(Slot<uint32_t>(o, 1)); word(Slot<uint32_t>(Face4(o), 2)); break;
    case 2: case kFace4 + 1: case kFace4 + 2: word(Slot<uint32_t>(Face4(o), 1)); word(Slot<uint32_t>(o, 2)); break;
    case 3: Slot<void>(o, 3, gWorld.manager ? static_cast<void *>(&F(kManager)) : nullptr); break;
    case 4: low(Slot<uint32_t>(o, 4)); break;
    case 5: low(Slot<uint32_t>(o, 5)); break;
    case 6: case 7: case 8: case 14: Slot<void>(o, op.kind, op.a); break;
    case 9: Slot<void>(o, 9, float(1 + op.a % 40) / 4.0f); break;
    case 10: Slot<void>(o, 10, float(op.a % 100)); break;
    case 11: case 12: Slot<void>(o, op.kind, op.a % 4000); break;
    case 13: Slot<void>(o, 13, op.a % 10); break;
    case 15: Slot<void>(o, 15, v[0]); break;
    case 16: Slot<void>(o, 16, key, KeyValue(key, op.b), op.c % 3 == 0); break;
    case 17: Slot<void>(o, 17, op.b % 4 ? kFloatKeys[op.a % 2] : key, v[2], op.c % 2); break;
    case 18: case 19: Slot<void>(o, op.kind, static_cast<const float *>(v)); break;
    case 20: Slot<void>(o, 20, float(op.a % 200) / 128.0f, Seconds(op.b)); break;
    case 21: Slot<void>(o, 21, float(op.a % 200) / 128.0f, Milliseconds(op.b)); break;
    case 22: Slot<void>(o, 22, v[0], v[1], Milliseconds(op.c)); break;
    case 23: case 24: Slot<void>(o, op.kind, float(op.a % 65536)); break;
    case 25: Slot<void>(o, 25, op.a % 3 ? op.a : op.a << 16, op.b); break;
    case 26: Slot<void>(o, 26, op.a % 2); break;
    case 27: Slot<void>(o, 27, op.a % 3 ? static_cast<void *>(&F(kPlaylist)) : nullptr); break;
    case 28: Slot<void>(o, 28, op.a % 3 ? static_cast<void *>(&F(kSource)) : nullptr); break;
    case 29: Slot<void>(o, 29, op.a % 3000); break;
    case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 38: case 39: word(Slot<uint32_t>(o, op.kind)); break;
    case 37: case 40: case 41: case 47: case 48: case 53: case 54: case 55: case 56: number(Slot<float>(o, op.kind)); break;
    case 42: word(Slot<uint32_t>(o, 42, key)); break;
    case 43: number(Slot<float>(o, 43, op.b % 3 ? kFloatKeys[op.a % 2] : key)); break;
    case 44: low(Slot<uint32_t>(o, 44, key)); break;
    case 45: case 46: Slot<void>(o, op.kind, static_cast<float *>(v)); vector(v); break;
    case 49: case 50: case 62: case 66: case 67: case 70: low(Slot<uint32_t>(o, op.kind)); break;
    case 51: case 52: b.push_back(Slot<float *>(o, op.kind, static_cast<float *>(v)) == v); vector(v); break;
    case 57: low(Slot<uint32_t>(o, 57, op.a % 14)); break;
    case 58: case 59: Slot<void>(o, op.kind, op.a % 14); break;
    case 60: low(Slot<uint32_t>(o, 60)); break;
    case 61: low(Slot<uint32_t>(o, 61, op.a % 2)); break;
    case 63: case 64: word(Slot<uint32_t>(o, op.kind, op.a % 6, Seconds(op.b))); break;
    case 65: low(Slot<uint32_t>(o, 65, op.a % 7 ? op.a % 6 : 0xffffffffu)); break;
    case 68: {
        void *const definitions[] = {nullptr, gDefinitions[0], gDefinitions[1], &F(kNotDefinition)};
        low(Slot<uint32_t>(o, 68, definitions[op.a % 4]));
        break;
    }
    case 69: low(Slot<uint32_t>(o, 69, op.a)); break;
    case 71: word(svcfx::Norm(P(Slot<void *>(o, 71)))); break;
    case 72: Slot<void>(o, 72, static_cast<void *>(nullptr)); break;
    case 73: low(Slot<uint32_t>(o, 73, op.b % 6 ? other : nullptr)); break;
    case 74: low(Slot<uint32_t>(o, 74, op.b % 6 ? other : nullptr)); break;
    case 75: Slot<void>(o, 75); break;
    case 76: Slot<void>(o, 76, op.a % 2); break;
    case 77: Slot<void>(o, 77, other); break;
    case 78: case 79: case 80: case 82: word(svcfx::Norm(P(Slot<void *>(o, op.kind)))); break;
    case 81: word(P(Slot<void *>(o, 81)) == Word(o, 0x4c)); break; // the set itself is dumped by content
    case 83: Slot<void>(o, 83, Milliseconds(op.a)); break;
    case 84: low(Slot<uint32_t>(o, 84, op.a % 2)); break;
    case 85: word(Slot<uint32_t>(o, 85)); break;
    case 86: number(Slot<float>(o, 86)); break;
    case 87: Slot<void>(o, 87, op.a); break;
    case 88: word(Slot<uint32_t>(o, 88)); break;
    case 89: Slot<void>(o, 89, op.a % 2); break;
    case kGroupMode: SetGroupMode(o, op.a % 2, side); break;
    case kBlend: {
        Inst::Vec3 points[3];
        for (Inst::Vec3 &point : points) Point(P(&point));
        Blend(o, points, side);
        break;
    }
    default: std::abort();
    }
}

// What every test of this file stands in: the image's allocation, the event's class, the pools' locks, the log line.
struct Fixture {
    svcfx::Globals globals;
    svcfx::AllocatorScope allocator; // the message (0x1be3b0) and its deleting destructor
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDeleteSized{0x824624, shape::CodeOf(&GameDeleteSized)};
    shape::CodePatch gameDelete{0x82540f, shape::CodeOf(&GameDelete)};
    shape::CodePatch eventNew{0x210087,
                              reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&cTSAudioEvent::operator new))};
    shape::CodePatch eventCtor{0x20ff24, shape::CodeOf(&cTSAudioEventAdapters::Construct)};
    VtablePatch logLine{cRZStd::kVTable, 2, reinterpret_cast<void *>(&LogLine)};
    vtpair::MirrorSlots ourLogLine{cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {2}};
    Fixture()
    {
        for (uint32_t cell : {0x10c9378u, 0x10f5194u, 0x10f519cu, 0x10cc644u, 0x10cc650u, 0x10cc654u})
            globals.SetWord(cell, 0);
        for (const Pool *pool : {&gInstances, &gEvents}) {
            for (uint32_t i = 0; i < 3; ++i) globals.SetWord(pool->cell + i * 4, 0);
            globals.SetWord(pool->lock, P(gLockVT));
        }
    }
};

void *Create(difftest::Context &ctx, bool ours)
{
    return ours ? static_cast<void *>(Inst::Create()) : ctx.Original<void *(__cdecl *)()>(0x22fb09)();
}

void DumpPool(Blob &b, const Pool &pool)
{
    const auto *const page = reinterpret_cast<const RZFixedPage *>(pool.memory);
    b.push_back(P(page->freeList) - P(pool.memory));
    b.push_back(page->used);
}

} // namespace audiosndinst_test
using namespace audiosndinst_test;

DIFF_TEST(audio_sound_instance_run, 0x22fb09)
{
    Fixture fixture;
    for (uint32_t seed = 1; seed <= 4000; ++seed) {
        const std::vector<Op> ops = MakeOps(seed);
        std::vector<Blob> original;
        for (int side = 0; side < 2; ++side) {
            const vtpair::Side which = side ? vtpair::Side::Ours : vtpair::Side::Original;
            BuildWorld(seed);
            for (Pool *pool : {&gInstances, &gEvents}) {
                pool->Build(0);
                svcfx::AddRange(pool->memory, pool->pageSize, pool->tag);
            }
            void *objects[kInstances];
            for (void *&o : objects) {
                o = Create(ctx, side == 1);
                Slot<uint32_t>(o, 1); // the owner's reference
            }
            for (size_t i = 0; i <= ops.size(); ++i) {
                Blob b;
                gRng.seed(seed * 1000 + uint32_t(i) + 17);
                if (i < ops.size()) {
                    if (Allowed(objects, ops[i])) RunOp(b, objects, ops[i], which);
                    for (void *o : objects) Dump(b, o, which);
                } else if (seed % 4 == 0) { // through the +4 face's deleting destructor
                    for (void *o : objects) b.push_back(Slot<void *>(Face4(o), 3, 1) == o);
                } else {
                    for (void *o : objects) b.push_back(Slot<uint32_t>(o, 2)); // the last release
                }
                b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
                svcfx::gEv.clear();
                svcfx::CaptureFakes(b);
                svcfx::DumpCells(b, kServiceCells, "pppp");
                for (cGZPropertySetUint32 *definition : gDefinitions) b.push_back(definition->mRefCount);
                DumpPool(b, gInstances);
                DumpPool(b, gEvents);
                if (side == 0) {
                    original.push_back(std::move(b));
                } else if (!svcfx::Same(ctx, original[i], b, "audio_sound_instance_run", seed)) {
                    if (svcfx::gTrace)
                        for (size_t w = 0; w < original[i].size() || w < b.size(); ++w)
                            fprintf(stderr, "%3u %08x %08x\n", unsigned(w), w < original[i].size() ? original[i][w] : 0,
                                    w < b.size() ? b[w] : 0);
                    ctx.Fail("  at op %u of %u (kind %u, target %u)", unsigned(i), unsigned(ops.size()),
                             i < ops.size() ? ops[i].kind : 99u, i < ops.size() ? ops[i].target : 0u);
                    return;
                }
            }
            for (cGZPropertySetUint32 *definition : gDefinitions) definition->Release();
            svcfx::gRanges.clear();
        }
    }
}

// The factory on a block of 0xc5: the words the original leaves alone are ours zeroed (+0x5c, +0xa8, +0xdc, +0xe0, +0xfc) or
// left alone by both (the smoothed values' first words); every other word is the same.
DIFF_TEST(audio_sound_instance_construct, 0x22ee5f)
{
    Fixture fixture;
    const auto checkSlots = [&ctx](uint32_t vtable, const auto &slots) {
        for (uint32_t slot = 0; slot < std::size(slots); ++slot)
            if (*GameAddress<void *>(vtable + slot * 4) != GameAddress<void>(slots[slot]))
                ctx.Fail("0x%x's slot %u is not 0x%x", vtable, slot, slots[slot]);
    };
    checkSlots(kGameVT0, kGameSlots0);
    checkSlots(kGameVT4, kGameSlots4);
    std::vector<uint32_t> words[2];
    for (int side = 0; side < 2; ++side) {
        gInstances.Build(0xc5);
        void *const o = Create(ctx, side == 1);
        if (o != gInstances.Block(0)) ctx.Fail("not the first block");
        const vtpair::Side which = side ? vtpair::Side::Ours : vtpair::Side::Original;
        if (!vtpair::IsTableOf(Word(o, 0), which, kGameVT0) || !vtpair::IsTableOf(Word(o, 4), which, kGameVT4))
            ctx.Fail("tables");
        auto *const head = static_cast<ListNode *>(AsPointer(Word(o, 0x104)));
        if (head->next != head || head->prev != head) ctx.Fail("children");
        for (uint32_t at = 8; at < Inst::kSize; at += 4)
            if (at != 0x104) words[side].push_back(Word(o, at));
        Slot<uint32_t>(o, 1);
        Slot<uint32_t>(o, 2);
    }
    size_t i = 0;
    for (uint32_t at = 8; at < Inst::kSize; at += 4) {
        if (at == 0x104) continue;
        const uint32_t original = words[0][i], ours = words[1][i];
        ++i;
        const bool zeroed = at == 0x5c || at == 0xa8 || at == 0xdc || at == 0xe0 || at == 0xfc;
        const bool same = zeroed ? original == 0xc5c5c5c5 && ours == 0 : original == ours;
        if (!same) ctx.Fail("+0x%x: %08x / %08x", at, original, ours);
    }
}

// operator new and delete: the instance's size from the pool under its lock, any other from the heap.
DIFF_TEST(audio_sound_instance_pool, 0x22f2ea)
{
    Fixture fixture;
    shape::DeleteRecorder deletes;
    gLogLocks = true;
    using New = void *(__cdecl *)(size_t);
    using Delete = void(__cdecl *)(void *, size_t);
    Blob logs[2];
    for (int side = 0; side < 2; ++side) {
        const New allocate = side ? static_cast<New>(&Inst::operator new) : ctx.Original<New>(0x22f2ea);
        const Delete free = side ? static_cast<Delete>(&Inst::operator delete) : ctx.Original<Delete>(0x22f357);
        svcfx::gEv.clear();
        gInstances.Build(0x5a);
        Blob &b = logs[side];
        void *held[4];
        for (void *&p : held) {
            p = allocate(Inst::kSize);
            b.push_back(P(p) - P(gInstances.memory));
            DumpPool(b, gInstances);
        }
        for (size_t size : {size_t(0x1b1), size_t(0x1af), size_t(16)}) {
            void *const p = allocate(size);
            b.push_back(p && (P(p) < P(gInstances.memory) || P(p) >= P(gInstances.memory) + gInstances.pageSize));
            std::memset(p, 0x11, size);
            deletes.Begin();
            free(p, size);
            deletes.End();
            b.push_back(deletes.Is(0, p, 0)); // back to the heap, unsized
            deletes.Release();
            DumpPool(b, gInstances);
        }
        free(nullptr, Inst::kSize);
        free(nullptr, 16);
        DumpPool(b, gInstances);
        for (int i : {2, 0, 3, 1}) {
            free(held[i], Inst::kSize);
            DumpPool(b, gInstances);
        }
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    }
    gLogLocks = false;
    svcfx::Same(ctx, logs[0], logs[1], "audio_sound_instance_pool", 0);
}

// The services' getters: the holder is filled (or cleared when there is no framework or no service); the cached ones ask
// only while their cell is null, keep the answer and release the reference.
DIFF_TEST(audio_sound_instance_services, 0x23668c)
{
    Fixture fixture;
    using Getter = void *(__cdecl *)();
    using Acquire = ScopedRef *(__fastcall *)(ScopedRef *);
    struct Cached {
        uint32_t rva, cell;
        Getter ours;
    };
    struct Fetch {
        uint32_t rva;
        Acquire ours;
    };
    const Cached cached[] = {{0x236660, 0x10cc644, reinterpret_cast<Getter>(&GetCachedAudioListener)},
                             {0x236634, 0x10cc650, reinterpret_cast<Getter>(&GetCachedAudioAmbienceSystem)},
                             {0x23668c, 0x10cc654, reinterpret_cast<Getter>(&GetCachedAudioResourceManager)}};
    const Fetch fetches[] = {{0x236599, &AcquireAudioListener},
                             {0x236574, &AcquireAudioAmbienceSystem},
                             {0x213f5c, &AcquireAudioResourceManager},
                             {0x22ee3a, &AcquireEsperStatistics}};
    for (uint32_t world = 0; world < 8; ++world) {
        Blob logs[2];
        for (int side = 0; side < 2; ++side) {
            BuildWorld(1);
            gWorld.stats = world & 1;
            if (world & 2) F(kFrameWork).Set(5, "ddp", 0x5500); // no service at all
            if (world & 4) *GameAddress<void *>(0x10c9378) = nullptr;
            *GameAddress<void *>(0x10f5194) = nullptr;
            for (const Cached &c : cached) *GameAddress<void *>(c.cell) = nullptr;
            Blob &b = logs[side];
            for (const Fetch &f : fetches) {
                ScopedRef holder;
                holder.mObject = &F(kSource); // not released
                b.push_back((side ? f.ours : ctx.Original<Acquire>(f.rva))(&holder) == &holder);
                b.push_back(svcfx::Norm(P(holder.mObject)));
            }
            for (const Cached &c : cached)
                for (int again = 0; again < 2; ++again) {
                    b.push_back(svcfx::Norm(P((side ? c.ours : ctx.Original<Getter>(c.rva))())));
                    b.push_back(svcfx::Norm(*GameAddress<uint32_t>(c.cell)));
                }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            svcfx::CaptureFakes(b);
            svcfx::gRanges.clear();
            for (cGZPropertySetUint32 *definition : gDefinitions) definition->Release();
        }
        if (!svcfx::Same(ctx, logs[0], logs[1], "audio_sound_instance_services", world)) return;
    }
}
