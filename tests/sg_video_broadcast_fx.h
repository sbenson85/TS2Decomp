#pragma once
// Fixture for the video-broadcast tests (lane 261123i; tests/sg_video_broadcast_proxy.cpp): the fakes a
// nTSSG::cVideoBroadcastSoundEmitterProxy talks to, an event log, the object's dump, our tables mapped to the image's.
//
// Fakes (each modelled on the image's own producer or consumer):
//   - FakeSound: the proxy's target (+0x10), a cIGZSnd modelled on the EA sound object cGZSndEa (vtable 0xe800e4): its
//     QueryInterface answers 1 and cIGZSnd's iid with itself and, when the variant has one, the elapsed-time iid with its
//     elapsed-time face (cGZSndEa's +0x10 face, 0xe80208, slot 3 0xb141e1, which writes the position and answers true);
//     IsPlaying (slot 7, cGZSndEa's 0xb14392) answers a bool. Its count is a plain number (cGZSndEa's 0xb14128). The
//     other slots are never called by the proxy and log an unexpected call.
//   - FakeSource: the data source a holder is given (cGZSndEa's own holder slot 3, 0xb1481c, takes one the same way), a
//     counted cIGZUnknown.
// Every call a fake takes is logged with the proxy's lock count at that moment (the lock the proxy holds around its
// target's and source's calls), or kNoLock while the object is being destroyed.
#include "code_patch.h"
#include "vt_pairs.h"
#include "difftest.h"
#include "shape.h"
#include "vtable_faces.h"

#include "gz/cGZAny.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSnd.h"
#include "rz/DirectoryScan.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZIniFile.h"
#include "sg/cTextureManager.h"
#include "sg/cVideoBroadcastChannel.h"
#include "sg/cVideoBroadcastManager.h"
#include "sg/cVideoBroadcastReceiver.h"
#include "sg/cVideoBroadcastSoundEmitterProxy.h"

#include <windows.h>

#include <cctype>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <list>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <set>
#include <vector>

namespace vbfx {

using Blob = std::vector<uint32_t>;
using shape::P;
using shape::Word;
using Proxy = nTSSG::cVideoBroadcastSoundEmitterProxy;

// Our compiler's three tables for the proxy, named for the linker and mapped to the image's (tests/vtable_faces.h).
#define VB_PROXY_TABLES(X)                                                                                               \
    X(ProxySnd, "??_7cVideoBroadcastSoundEmitterProxy@nTSSG@@6BcIGZSnd@@@", 0xdc22f8)                                   \
    X(ProxyHolder, "??_7cVideoBroadcastSoundEmitterProxy@nTSSG@@6BcIGZSndDataSourceHolder@@@", 0xdc2394)                \
    X(ProxyElapsed, "??_7cVideoBroadcastSoundEmitterProxy@nTSSG@@6BcIGZSndGetElapsedTime@@@", 0xdc23ac)
VTFACES_TABLES(VB_PROXY_TABLES);

// ---- the event log (fixed: nothing allocates while a side runs) ----
enum Event : uint32_t {
    kEvAddRef = 0xe1,
    kEvRelease,
    kEvQuery,
    kEvIsPlaying,
    kEvElapsed,
    kEvUnexpected,
    kEvDelete,
};
constexpr uint32_t kNoLock = 0xdd;
constexpr unsigned kMaxEvents = 4096;
inline uint32_t gEvents[kMaxEvents];
inline unsigned gEventCount;
inline uint8_t *gObj;         // the proxy under test
inline bool gLockReadable;    // the object is whole (not inside its destructor)

inline void Log(uint32_t w)
{
    if (gEventCount < kMaxEvents) gEvents[gEventCount++] = w;
}
// The proxy's lock count now (its cRZCriticalSection at +0x18: the block at +0x1c, the count after the section).
inline uint32_t LockCount()
{
    if (!gObj || !gLockReadable) return kNoLock;
    const auto *lock = reinterpret_cast<const cRZCriticalSection *>(gObj + 0x18);
    return lock->mBlock ? uint32_t(lock->mBlock->lockCount) : 0xbb;
}
inline void Ev(Event e, uint32_t who, uint32_t a = 0, uint32_t b = 0)
{
    Log(e), Log(who), Log(a), Log(b), Log(LockCount());
}

// ---- the fakes ----
constexpr unsigned kFakes = 3;

struct FakeSound;
// The elapsed-time face (cGZSndEa's +0x10): counts with its sound.
struct FakeElapsed : cIGZSndGetElapsedTime {
    FakeSound *owner = nullptr;
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
    bool GetElapsedTime(uint32_t *elapsed) override;
};

#define VB_UNEXPECTED(...)                                                                                               \
    {                                                                                                                    \
        Ev(kEvUnexpected, id, __LINE__);                                                                                 \
        return {};                                                                                                       \
    }
struct FakeSound : cIGZSnd {
    uint32_t id = 0;
    int32_t refs = 1;
    bool hasElapsed = true, playing = false, elapsedAnswer = true;
    uint32_t elapsedValue = 0;
    FakeElapsed elapsed;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Ev(kEvQuery, id, riid);
        void *face = nullptr;
        if (riid == 1 || riid == cIGZSnd::kIid) face = static_cast<cIGZSnd *>(this);
        else if (riid == cIGZSndGetElapsedTime::kIid && hasElapsed) face = &elapsed;
        if (!face) return false;
        ++refs;
        *out = face;
        return true;
    }
    uint32_t AddRef() override
    {
        Ev(kEvAddRef, id);
        return uint32_t(++refs);
    }
    uint32_t Release() override
    {
        Ev(kEvRelease, id);
        return uint32_t(--refs);
    }
    bool Init() override VB_UNEXPECTED()
    bool Shutdown() override VB_UNEXPECTED()
    bool UnidentifiedSlot5(uint32_t, uint32_t, uint32_t, uint32_t) override VB_UNEXPECTED()
    bool Play(uint32_t, uint32_t, uint32_t) override VB_UNEXPECTED()
    bool IsPlaying() override
    {
        Ev(kEvIsPlaying, id);
        return playing;
    }
    bool Stop() override VB_UNEXPECTED()
    bool Finish() override VB_UNEXPECTED()
    bool UnidentifiedSlot10() override VB_UNEXPECTED()
    uint32_t UnidentifiedSlot11() override VB_UNEXPECTED()
    uint32_t GetId() override VB_UNEXPECTED()
    void SetId(uint32_t) override { Ev(kEvUnexpected, id, 13); }
    bool Load() override VB_UNEXPECTED()
    bool Unload() override VB_UNEXPECTED()
    bool IsLoaded() override VB_UNEXPECTED()
    bool Pause(uint32_t) override VB_UNEXPECTED()
    bool Resume() override VB_UNEXPECTED()
    bool IsPaused() override VB_UNEXPECTED()
    uint32_t GetVolume() override VB_UNEXPECTED()
    bool SetVolume(uint32_t) override VB_UNEXPECTED()
    bool FadeTo(uint32_t, uint32_t, uint32_t, uint32_t) override VB_UNEXPECTED()
    bool IsFading() override VB_UNEXPECTED()
    uint32_t GetPan() override VB_UNEXPECTED()
    bool SetPan(uint32_t) override VB_UNEXPECTED()
    uint32_t UnidentifiedSlot26() override VB_UNEXPECTED()
    bool SetPitch(uint32_t) override VB_UNEXPECTED()
    uint32_t UnidentifiedSlot28() override VB_UNEXPECTED()
    bool UnidentifiedSlot29(uint32_t, uint32_t) override VB_UNEXPECTED()
    bool UnidentifiedSlot30(uint32_t, uint32_t) override VB_UNEXPECTED()
    uint32_t UnidentifiedSlot31() override VB_UNEXPECTED()
    void UnidentifiedSlot32(uint32_t) override { Ev(kEvUnexpected, id, 32); }
    bool UnidentifiedSlot33(uint32_t) override VB_UNEXPECTED()
    bool UnidentifiedSlot34(int32_t *) override VB_UNEXPECTED()
    bool UnidentifiedSlot35(const char *, uint32_t, uint32_t) override VB_UNEXPECTED()
    bool UnidentifiedSlot36(cIGZString *, uint32_t) override VB_UNEXPECTED()
};
#undef VB_UNEXPECTED

inline bool FakeElapsed::QueryInterface(uint32_t riid, void **out) { return owner->QueryInterface(riid, out); }
inline uint32_t FakeElapsed::AddRef()
{
    Ev(kEvAddRef, owner->id | 0x10);
    return uint32_t(++owner->refs);
}
inline uint32_t FakeElapsed::Release()
{
    Ev(kEvRelease, owner->id | 0x10);
    return uint32_t(--owner->refs);
}
inline bool FakeElapsed::GetElapsedTime(uint32_t *out)
{
    Ev(kEvElapsed, owner->id, P(out) == 0 ? 0 : 1);
    *out = owner->elapsedValue;
    return owner->elapsedAnswer;
}

struct FakeSource : cIGZUnknown {
    uint32_t id = 0;
    int32_t refs = 1;
    bool QueryInterface(uint32_t riid, void **) override
    {
        Ev(kEvQuery, id, riid);
        return false;
    }
    uint32_t AddRef() override
    {
        Ev(kEvAddRef, id);
        return uint32_t(++refs);
    }
    uint32_t Release() override
    {
        Ev(kEvRelease, id);
        return uint32_t(--refs);
    }
};

inline FakeSound gSounds[kFakes];
inline FakeSource gSources[kFakes];

// Each side's start: the log emptied, the fakes rebuilt from the same draws.
inline void StartSide(std::mt19937 &draw)
{
    gEventCount = 0;
    std::memset(gEvents, 0, sizeof gEvents);
    gObj = nullptr;
    gLockReadable = false;
    for (unsigned i = 0; i < kFakes; ++i) {
        FakeSound &s = gSounds[i];
        s.~FakeSound();
        ::new (&s) FakeSound;
        s.id = 0x50 + i;
        s.elapsed.owner = &s;
        s.hasElapsed = draw() % 3 != 0;
        s.playing = draw() % 2 != 0;
        s.elapsedAnswer = draw() % 4 != 0;
        s.elapsedValue = draw();
        FakeSource &src = gSources[i];
        src.~FakeSource();
        ::new (&src) FakeSource;
        src.id = 0x60 + i;
    }
}

// A word as both sides can compare it: our tables as the image's, the object's own faces and the fakes' as tags.
inline uint32_t Norm(uint32_t w)
{
    w = VTFACES_MAP(VB_PROXY_TABLES, w, w);
    if (gObj && w >= P(gObj) && w < P(gObj) + Proxy::kSize) return 0x0b000000u + (w - P(gObj));
    for (unsigned i = 0; i < kFakes; ++i) {
        if (w == P(static_cast<cIGZSnd *>(&gSounds[i]))) return 0x0f000050u + i;
        if (w == P(&gSounds[i].elapsed)) return 0x0f000150u + i;
        if (w == P(static_cast<cIGZUnknown *>(&gSources[i]))) return 0x0f000060u + i;
    }
    return w;
}

// The object: its words up to the lock (normalised), the lock's table (cRZCriticalSection's on either side, a vtable pair)
// sides) and its count.
inline void DumpObject(Blob &b, const uint8_t *obj)
{
    for (uint32_t at = 0; at < 0x18; at += 4) b.push_back(Norm(Word(obj, at)));
    b.push_back(vtpair::IsTable(Word(obj, 0x18), cRZCriticalSection::kVTable) ? 0x10c4u : 0xbad);
    const auto *lock = reinterpret_cast<const cRZCriticalSection *>(obj + 0x18);
    b.push_back(lock->mBlock ? uint32_t(lock->mBlock->lockCount) : 0xbb);
}
// The fakes' counts and the events so far (then the log emptied).
inline void DumpFakes(Blob &b)
{
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(gSounds[i].refs)), b.push_back(uint32_t(gSources[i].refs));
    b.push_back(gEventCount);
    for (unsigned i = 0; i < gEventCount; ++i) b.push_back(gEvents[i]);
    gEventCount = 0;
}
// The deletes a window recorded: the object's (tag 0x0b) or another block's, and the size passed.
inline void DumpDeletes(Blob &b, const shape::DeleteRecorder &deletes, const uint8_t *obj)
{
    b.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i)
        b.push_back(deletes.At(i).block == obj ? 0x0b000000u : 0x0c000000u), b.push_back(deletes.At(i).size);
}

template <size_t N> struct Paths {
    const char *const (&names)[N];
    unsigned hits[N] = {};
    void Hit(size_t i) { ++hits[i]; }
    // `skip`: the paths this test cannot take (bit i: path i).
    void Check(difftest::Context &ctx, const char *test, uint64_t skip = 0, unsigned wanted = 20)
    {
        for (size_t i = 0; i < N; ++i)
            if (!(skip >> i & 1) && hits[i] < wanted) ctx.Fail("%s: path %s hit %u times (%u wanted)", test, names[i], hits[i], wanted);
    }
};

inline bool Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (vtpair::SameWords(a, b)) return true;
    size_t i = vtpair::FirstDiff(a, b);
    ctx.Fail("%s seed %u: differs at word %u of %u/%u (orig %08x ours %08x)", what, seed, unsigned(i), unsigned(a.size()),
             unsigned(b.size()), i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0);
    // The words before it (the step's mark 0x53xx is among them).
    for (size_t k = i > 12 ? i - 12 : 0; k < i && k < a.size(); ++k) ctx.Fail("  word %u: %08x", unsigned(k), a[k]);
    return false;
}

// The image's operator new (0x824632, the lock's block) stood in for by the heap's, so the test's DeleteRecorder takes
// its blocks back.
inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }

// Calls `fn` as a thiscall with `args` stack words; eax.
inline uint32_t CallFn(void *fn, void *self, unsigned args, const uint32_t *a)
{
    switch (args) {
    case 0: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fn)(self, nullptr);
    case 1: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fn)(self, nullptr, a[0]);
    case 2: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t)>(fn)(self, nullptr, a[0], a[1]);
    case 3:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t)>(fn)(self, nullptr, a[0],
                                                                                                        a[1], a[2]);
    default:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t)>(fn)(
            self, nullptr, a[0], a[1], a[2], a[3]);
    }
}

// =====================================================================================================================
// nTSSG::cVideoBroadcastManager's fakes (tests/sg_video_broadcast_manager.cpp). Each logs its calls (Ev; the lock word
// is kNoLock throughout, gObj staying null).
//   - FakeChannel: the real cVideoBroadcastChannel (vtable 0xdbea3c; lane 261124e) with its count faked and nine
//     members (0x3bd8d0 IsPlaying, 0x3bd5d0 HasReceiver, 0x3bd9d0 RemoveReceiver, 0x3bcb40 AddReceiver, 0x3bdf70 Stop,
//     0x3bdc90 Close, 0x3be060 StopReceivers, 0x3be0f0 Advance, 0x3bdad0 Start) stood in on both sides (StandIn: the
//     image's at their RVAs, ours over our members): Stop clears playing, Start sets it, the receivers a bit set of ids
//     0-7. Its ended and stopping bytes (+0x31, +0x94) are the class's own, drawn by the test.
//   - FakeService: the two objects Initialize keeps (+0x18, +0x1c), counted.
//   - FakeSegment: a resource segment (cGZDBSegmentDirectoryFiles' slots): slot 12 (whether it has resources) a drawn
//     word, slot 19 (GetResourceKeyList) the key vector filled from the heap the fake allocator service frees into.
//   - FakeMessage: a cGZMessage2Standard (QueryInterface for its standard iid, slot 4 the type, slot 29 the string's
//     QueryInterface), FakeString a cRZString (slot 5 ToChar). Both always answer (see the test's narrowing).
//   - FakeAllocatorService: the allocator service the image caches (0x10c95d4, guard 0x10c95d8), slots 3 and 4 the
//     process heap's, as cGZAllocatorService's.
// Any other slot of a fake logs kEvUnexpected.
// =====================================================================================================================

enum MgrEvent : uint32_t {
    kEvChannel = 0xc1, // + the member (ChannelFn) in `a`
    kEvInitialize,
    kEvReadOne,
    kEvKeyFromFile,
    kEvWalk6,
    kEvHasResources,
    kEvKeyList,
    kEvType,
    kEvString,
    kEvToChar,
    kEvFrees,
};
inline void Ev(MgrEvent e, uint32_t who, uint32_t a = 0, uint32_t b = 0) { Ev(Event(e), who, a, b); }
enum ChannelFn : uint32_t {
    cfIsPlaying, cfHasReceiver, cfRemoveReceiver, cfAddReceiver, cfStop, cfClose, cfNotify, cfAdvance, cfStart, kChannelFns
};

constexpr unsigned kChannels = 6, kServices = 2, kSegments = 3;

// The real class (lane 261124e) with its count and members stood in; its ended and stopping bytes (+0x31, +0x94: the
// folded getters 0x3bd8f0 and 0x3bd900, inline in ours) are the class's own, read by both sides as they are.
struct FakeChannel : nTSSG::cVideoBroadcastChannel {
    uint32_t id = 0;
    int32_t refs = 1;
    bool playing = false, addAnswer = true;
    uint32_t receivers = 0; // bit i: receiver i (0-7)
    bool QueryInterface(uint32_t riid, void **) override
    {
        Ev(kEvQuery, id, riid);
        return false;
    }
    uint32_t AddRef() override
    {
        Ev(kEvAddRef, id);
        return uint32_t(++refs);
    }
    uint32_t Release() override
    {
        Ev(kEvRelease, id);
        return uint32_t(--refs);
    }
};
inline FakeChannel gChannels[kChannels];
inline FakeSource gServices[kServices]; // a counted cIGZUnknown

// The channel's members.
inline FakeChannel &ChannelOf(void *self) { return *static_cast<FakeChannel *>(static_cast<nTSSG::cVideoBroadcastChannel *>(self)); }
inline bool __fastcall ChIsPlaying(void *self, void *)
{
    Ev(kEvChannel, ChannelOf(self).id, cfIsPlaying);
    return ChannelOf(self).playing;
}
inline bool HasBit(const FakeChannel &c, uint32_t r) { return r < 8 && (c.receivers >> r & 1); }
inline bool __fastcall ChHasReceiver(void *self, void *, uint32_t r)
{
    Ev(kEvChannel, ChannelOf(self).id, cfHasReceiver, r);
    return HasBit(ChannelOf(self), r);
}
inline bool __fastcall ChRemoveReceiver(void *self, void *, uint32_t r)
{
    Ev(kEvChannel, ChannelOf(self).id, cfRemoveReceiver, r);
    const bool had = HasBit(ChannelOf(self), r);
    if (r < 8) ChannelOf(self).receivers &= ~(1u << r);
    return had;
}
inline bool __fastcall ChAddReceiver(void *self, void *, uint32_t r)
{
    FakeChannel &c = ChannelOf(self);
    Ev(kEvChannel, c.id, cfAddReceiver, r);
    if (r < 8 && c.addAnswer) c.receivers |= 1u << r;
    return c.addAnswer;
}
inline bool __fastcall ChStop(void *self, void *)
{
    Ev(kEvChannel, ChannelOf(self).id, cfStop);
    ChannelOf(self).playing = false;
    return true;
}
inline bool __fastcall ChClose(void *self, void *)
{
    Ev(kEvChannel, ChannelOf(self).id, cfClose);
    return true;
}
inline void __fastcall ChNotify(void *self, void *) { Ev(kEvChannel, ChannelOf(self).id, cfNotify); }
inline void __fastcall ChAdvance(void *self, void *) { Ev(kEvChannel, ChannelOf(self).id, cfAdvance); }
inline bool __fastcall ChStart(void *self, void *)
{
    Ev(kEvChannel, ChannelOf(self).id, cfStart);
    ChannelOf(self).playing = true;
    return true;
}
// The members stood in on both sides: the image's at their RVAs, ours over our members' code.
struct ChannelStandIns {
    using C = nTSSG::cVideoBroadcastChannel;
    shape::StandIn isPlaying{0x3bd8d0, &C::IsPlaying, &ChIsPlaying};
    shape::StandIn hasReceiver{0x3bd5d0, &C::HasReceiver, &ChHasReceiver};
    shape::StandIn removeReceiver{0x3bd9d0, &C::RemoveReceiver, &ChRemoveReceiver};
    shape::StandIn addReceiver{0x3bcb40, &C::AddReceiver, &ChAddReceiver};
    shape::StandIn stop{0x3bdf70, &C::Stop, &ChStop};
    shape::StandIn close{0x3bdc90, &C::Close, &ChClose};
    shape::StandIn notify{0x3be060, &C::StopReceivers, &ChNotify};
    shape::StandIn advance{0x3be0f0, &C::Advance, &ChAdvance};
    shape::StandIn start{0x3bdad0, &C::Start, &ChStart};
};

// A fake with a hand-made table (the interfaces with many slots): slot i of `table` or the unexpected entry.
struct FakeTabled {
    void **vtbl;
    uint32_t id;
    int32_t refs;
};
inline uint32_t __fastcall TabUnexpected(FakeTabled *self, void *)
{
    Ev(kEvUnexpected, self->id);
    return 0;
}
inline uint32_t __fastcall TabAddRef(FakeTabled *self, void *)
{
    Ev(kEvAddRef, self->id);
    return uint32_t(++self->refs);
}
inline uint32_t __fastcall TabRelease(FakeTabled *self, void *)
{
    Ev(kEvRelease, self->id);
    return uint32_t(--self->refs);
}

struct FakeSegment : FakeTabled {
    uint32_t hasResources;
    unsigned keyCount;
    cGZPersistResourceKey keys[6];
};
inline bool __fastcall SegQuery(FakeTabled *self, void *, uint32_t riid, void **)
{
    Ev(kEvQuery, self->id, riid);
    return false;
}
inline uint32_t __fastcall SegHasResources(FakeSegment *self, void *)
{
    Ev(kEvHasResources, self->id);
    return self->hasResources;
}
// Slot 19: the keys appended (the vector arrives empty), the storage from the process heap (the fake allocator's).
inline uint32_t __fastcall SegKeyList(FakeSegment *self, void *, uint32_t *vec, void *filter)
{
    Ev(kEvKeyList, self->id, P(filter), vec[0] == 0 && vec[1] == 0 && vec[2] == 0);
    if (self->keyCount) {
        auto *keys = static_cast<cGZPersistResourceKey *>(HeapAlloc(GetProcessHeap(), 0, self->keyCount * sizeof(cGZPersistResourceKey)));
        for (unsigned i = 0; i < self->keyCount; ++i) keys[i] = self->keys[i];
        vec[0] = P(keys), vec[1] = vec[2] = P(keys + self->keyCount);
    }
    return 1;
}
inline void *gSegmentTable[20];

struct FakeString : FakeTabled {
    const char *text;
};
inline const char *__fastcall StrToChar(FakeString *self, void *)
{
    Ev(kEvToChar, self->id);
    return self->text;
}
inline void *gStringTable[33];

struct FakeMessage : FakeTabled {
    uint32_t type;
    FakeString *string;
};
inline bool __fastcall MsgQuery(FakeMessage *self, void *, uint32_t riid, void **out)
{
    Ev(kEvQuery, self->id, riid);
    if (riid != cIGZMessage2Standard::kIid) return false;
    ++self->refs;
    *out = self;
    return true;
}
inline uint32_t __fastcall MsgType(FakeMessage *self, void *)
{
    Ev(kEvType, self->id);
    return self->type;
}
inline bool __fastcall MsgString(FakeMessage *self, void *, uint32_t riid, void **out)
{
    Ev(kEvString, self->id, riid);
    ++self->string->refs;
    *out = self->string;
    return true;
}
inline void *gMessageTable[37];

inline void FillTables()
{
    for (void *&v : gSegmentTable) v = shape::CodeOf(&TabUnexpected);
    for (void *&v : gStringTable) v = shape::CodeOf(&TabUnexpected);
    for (void *&v : gMessageTable) v = shape::CodeOf(&TabUnexpected);
    for (void **t : {gSegmentTable, gStringTable, gMessageTable}) {
        t[0] = shape::CodeOf(&SegQuery), t[1] = shape::CodeOf(&TabAddRef), t[2] = shape::CodeOf(&TabRelease);
    }
    gSegmentTable[12] = shape::CodeOf(&SegHasResources);
    gSegmentTable[19] = shape::CodeOf(&SegKeyList);
    gStringTable[5] = shape::CodeOf(&StrToChar);
    gMessageTable[0] = shape::CodeOf(&MsgQuery);
    gMessageTable[4] = shape::CodeOf(&MsgType);
    gMessageTable[29] = shape::CodeOf(&MsgString);
}

inline FakeSegment gSegments[kSegments];
inline FakeString gString;
inline FakeMessage gMessage;

// The broadcast names the tests use ("tvstation_none" detaches; the last has no channel).
inline const char *const kStationNames[] = {"tvstation_none", "tvstation_cooking", "tvstation_news", "tvstation_sports",
                                            "radio_rock", "radio_classical", "tvstation_lost"};
constexpr unsigned kStationCount = sizeof(kStationNames) / sizeof(kStationNames[0]);

// Each manager side's start: the log emptied, every fake rebuilt from the same draws.
inline void StartManagerSide(std::mt19937 &draw)
{
    gEventCount = 0;
    std::memset(gEvents, 0, sizeof gEvents);
    gObj = nullptr;
    gLockReadable = false;
    FillTables();
    for (unsigned i = 0; i < kChannels; ++i) {
        FakeChannel &c = gChannels[i];
        c.~FakeChannel();
        ::new (&c) FakeChannel;
        c.id = 0x70 + i;
        c.playing = draw() % 2, c.mPlayOnce = draw() % 3 == 0, c.mDontRestart = draw() % 3 == 0, c.addAnswer = draw() % 4 != 0;
        c.receivers = draw() & 0xff;
    }
    for (unsigned i = 0; i < kServices; ++i) {
        FakeSource &s = gServices[i];
        s.~FakeSource();
        ::new (&s) FakeSource;
        s.id = 0x80 + i;
    }
    for (unsigned i = 0; i < kSegments; ++i) {
        FakeSegment &s = gSegments[i];
        std::memset(&s, 0, sizeof s);
        s.vtbl = gSegmentTable, s.id = 0x90 + i, s.refs = 1;
        s.hasResources = draw() % 3 == 0 ? 0 : draw() % 2 ? 1 : draw();
        s.keyCount = draw() % 7;
        for (unsigned k = 0; k < s.keyCount; ++k) {
            cGZPersistResourceKey &key = s.keys[k];
            key.type = draw() % 2 ? 0x7b1acb32u : draw();
            key.group = draw() % 2 ? nTSSG::cVideoBroadcastManager::kSettingsGroup : draw() % 2 ? draw() : 0xce8b45b6u;
            key.instance = draw(), key.resource = draw();
        }
    }
    std::memset(&gString, 0, sizeof gString);
    gString.vtbl = gStringTable, gString.id = 0xa0, gString.refs = 1;
    std::memset(&gMessage, 0, sizeof gMessage);
    gMessage.vtbl = gMessageTable, gMessage.id = 0xa1, gMessage.refs = 1, gMessage.string = &gString;
}

// The allocator service the image caches (0x10c95d4, guard 0x10c95d8 set past its initialisation), as
// cGZAllocatorService: slot 3 allocates, slot 4 frees, both the process heap's. Restored when it goes.
inline void *__fastcall AllocSlot3(void *, void *, uint32_t size) { return HeapAlloc(GetProcessHeap(), 0, size ? size : 1); }
inline void __fastcall FreeSlot4(void *, void *, void *mem)
{
    Ev(kEvFrees, 0, mem != nullptr);
    HeapFree(GetProcessHeap(), 0, mem);
}
struct FakeAllocatorService {
    void *table[8] = {};
    void *object = table;
    void **cache;
    int *guard;
    void *savedCache;
    int savedGuard;
    explicit FakeAllocatorService(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int>(0x10c95d8)), savedCache(*cache), savedGuard(*guard)
    {
        table[3] = shape::CodeOf(&AllocSlot3), table[4] = shape::CodeOf(&FreeSlot4);
        *cache = &object;
        *guard = INT_MIN;
    }
    FakeAllocatorService(const FakeAllocatorService &) = delete;
    FakeAllocatorService &operator=(const FakeAllocatorService &) = delete;
    ~FakeAllocatorService() { *cache = savedCache, *guard = savedGuard; }
};

// =====================================================================================================================
// KeyFromFileName 0x2ab5e0's fakes (lane 261124a; tests/sg_video_broadcast_keys.cpp and the manager test's converter
// call). Each logs its calls with the manager events below.
//   - FakeName: the file name, a cIGZString read through slot 6 (Data) and slot 7 (Strlen), as KeyFromFileName reads
//     it. Its texts are canonical absolute paths (see the keys test's narrowing).
//   - FakeExtensionMap: the segment's extension map, modelled on cGZRESIDtoExtensionMap::GetTypeForExtension 0x9a0dd0
//     (the map embedded at +0x7c of cGZDBSegmentDirectoryFiles): the extension's Strlen and Data, a stored extension
//     matched case-insensitively with or without a leading '.', else eight hexadecimal digits (after an optional '.')
//     read as the type. It logs the extension's length and a hash of its text.
//   - FakeMapSegment: a segment whose slot 12 (cGZDBSegmentDirectoryFiles' 0x1d3ae0, the map's address) answers the
//     map or, drawn, null.
// =====================================================================================================================

enum KeyEvent : uint32_t {
    kEvNameData = 0xd1,
    kEvNameLength,
    kEvExtensionMap,
    kEvTypeForExtension,
};
inline void Ev(KeyEvent e, uint32_t who, uint32_t a = 0, uint32_t b = 0) { Ev(Event(e), who, a, b); }

struct FakeName : FakeTabled {
    const char *text;
};
inline const char *__fastcall NameData(FakeName *self, void *)
{
    Ev(kEvNameData, self->id);
    return self->text;
}
inline uint32_t __fastcall NameLength(FakeName *self, void *)
{
    Ev(kEvNameLength, self->id);
    return uint32_t(std::strlen(self->text));
}
inline void *gNameTable[33];

struct FakeExtensionMap : FakeTabled {
    static constexpr unsigned kMax = 5;
    unsigned count;
    uint32_t types[kMax];
    const char *extensions[kMax]; // stored without the dot, as AddExtension 0x99f0f0 keeps them
};
inline uint32_t TextHash(const char *text, uint32_t length)
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < length; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    return h;
}
inline bool __fastcall MapTypeForExtension(FakeExtensionMap *self, void *, const cIGZString *extension, uint32_t *type)
{
    const uint32_t length = extension->Strlen();
    const char *const data = extension->Data();
    Ev(kEvTypeForExtension, self->id, length, TextHash(data, length));
    for (unsigned i = 0; i < self->count; ++i) {
        const uint32_t stored = uint32_t(std::strlen(self->extensions[i]));
        const char *given;
        uint32_t n;
        if (stored == length) given = data, n = length;
        else if (stored + 1 == length && length != 0 && data[0] == '.') given = data + 1, n = length - 1;
        else continue;
        if (_strnicmp(given, self->extensions[i], n) == 0) {
            *type = self->types[i];
            return true;
        }
    }
    const char *const text = extension->ToChar();
    const uint32_t dot = text[0] == '.' ? 1 : 0;
    if (length - dot != 8) return false;
    *type = std::strtoul(text + dot, nullptr, 16);
    return true;
}
inline void *gMapTable[10];

struct FakeMapSegment : FakeTabled {
    bool hasMap;
};
inline FakeExtensionMap gExtensionMap;
inline uint32_t __fastcall MapSegmentMap(FakeMapSegment *self, void *)
{
    Ev(kEvExtensionMap, self->id, self->hasMap);
    return self->hasMap ? P(&gExtensionMap) : 0;
}
inline void *gMapSegmentTable[20];

inline FakeName gName;
inline FakeMapSegment gMapSegment;

// The names KeyFromFileName meets: known extensions in any case, an unknown one, a hexadecimal type, none, a dot alone.
inline const char *const kFileNames[] = {
    "C:\\Media\\Clip01.avi",          "C:\\Media\\TV\\News_Intro.AVI",   "D:\\a\\b\\Cooking.Bik",
    "C:\\Media\\settings.txt",        "C:\\Media\\Radio\\Rock.mp3",       "C:\\x\\Unknown.dat",
    "C:\\x\\Typed.ce8b3fb8",          "C:\\x\\Typed2.AE8B3FAC",          "C:\\x\\Odd.12345678",
    "C:\\x\\NoExtension",             "C:\\x\\Dot.",                     "C:\\Mixed\\CaSe\\StAtIoN_Sports.TxT",
    "E:\\deep\\er\\path\\name.with.dots.avi", "C:\\x\\.avi",              "C:\\x\\Short.ce8b3fb",
};
constexpr unsigned kFileNameCount = sizeof(kFileNames) / sizeof(kFileNames[0]);

// The settings paths (the manager's +0x30, GroupOfDirectory's argument): directories with and without the trailing
// separator, forward separators, a root, mixed case, empty.
inline const char *const kSettingsPaths[] = {
    "C:\\Program Files\\EA GAMES\\The Sims 2\\TSData\\Res\\Video\\",
    "C:\\Program Files\\EA GAMES\\The Sims 2\\TSData\\Res\\Video",
    "c:/games/sims2/res/broadcast/",
    "C:\\Mixed/Separators\\Here/",
    "C:\\",
    "C:\\OneLevel",
    "",
    "\\",
    "Relative\\Dir\\",
    "C:\\a\\b\\c\\d\\e\\f\\g\\VeryLongDirectoryNameToForceTheHeapBuffer\\",
};
constexpr unsigned kSettingsPathCount = sizeof(kSettingsPaths) / sizeof(kSettingsPaths[0]);

// Each side's start for these fakes (after StartManagerSide): tables filled, the map's contents and the segment's
// answer drawn.
inline void StartKeySide(std::mt19937 &draw)
{
    for (void *&v : gNameTable) v = shape::CodeOf(&TabUnexpected);
    for (void *&v : gMapTable) v = shape::CodeOf(&TabUnexpected);
    for (void *&v : gMapSegmentTable) v = shape::CodeOf(&TabUnexpected);
    for (void **t : {gNameTable, gMapTable, gMapSegmentTable}) {
        t[0] = shape::CodeOf(&SegQuery), t[1] = shape::CodeOf(&TabAddRef), t[2] = shape::CodeOf(&TabRelease);
    }
    gNameTable[6] = shape::CodeOf(&NameData);
    gNameTable[7] = shape::CodeOf(&NameLength);
    gMapTable[4] = shape::CodeOf(&MapTypeForExtension);
    gMapSegmentTable[12] = shape::CodeOf(&MapSegmentMap);
    std::memset(&gName, 0, sizeof gName);
    gName.vtbl = gNameTable, gName.id = 0xb1, gName.refs = 1, gName.text = kFileNames[0];
    std::memset(&gMapSegment, 0, sizeof gMapSegment);
    gMapSegment.vtbl = gMapSegmentTable, gMapSegment.id = 0xb2, gMapSegment.refs = 1, gMapSegment.hasMap = true;
    std::memset(&gExtensionMap, 0, sizeof gExtensionMap);
    gExtensionMap.vtbl = gMapTable, gExtensionMap.id = 0xb3, gExtensionMap.refs = 1;
    static const char *const kExtensions[] = {"avi", "bik", "txt", "mp3", "dat"};
    static const uint32_t kTypes[] = {nTSSG::cVideoBroadcastManager::kMediaType, nTSSG::cVideoBroadcastManager::kMediaType,
                                      nTSSG::cVideoBroadcastManager::kSettingsType, 0x2026960b, 0x7b1acb32};
    for (unsigned i = 0; i < FakeExtensionMap::kMax; ++i) {
        if (draw() % 5 == 0) continue; // some extensions unknown this trial
        gExtensionMap.extensions[gExtensionMap.count] = kExtensions[i];
        gExtensionMap.types[gExtensionMap.count++] = kTypes[i];
    }
}


// =====================================================================================================================
// nTSSG::cVideoBroadcastReceiver's fakes (lane 261124a; tests/sg_video_broadcast_receiver.cpp). Each logs its calls
// with the receiver events below (the lock word kNoLock throughout, gObj staying null). Tabled fakes; any other slot
// logs kEvUnexpected.
//   - gRcvFramework: the framework RZFramework (0x14323f) gives, drawn null. Slot 5, GetSystemService, as
//     cGZFramework's 0x1428e2: the id looked up, then the service's QueryInterface, so a present service is counted
//     and written, an absent one answers false and leaves the out alone. The three services (the renderer 0x23cecba0,
//     the sound manager 0xcba95d2d, the settings 0x0ac1887e) are each drawn present or absent.
//   - gRcvDirector: the director framework (GZCOM 0x1ae18d). Slot 3, GetClassObject, as the COM
//     director's: a new object of the class with count 1 (the next event of the pool) or, drawn, none (false).
//   - FakeEvent: a cITSAudioEvent modelled on cTSAudioEvent: slot 5 SetEventId (answers the id), slot 12 SetUint32,
//     slot 6 AsMessage its +4 message face, whose slot 33 SetIGZUnknown keeps the object counted (cGZMessage2Standard's,
//     released when the event goes, the old one released when replaced).
//   - FakeSoundManager: cTSAudioSoundManager's slot 22 (Request22: the answer drawn; the event not kept) and slot 27
//     (Request27).
//   - FakeRenderer: the sound renderer's slot 8 (an event posted; the answers drawn in turn).
//   - FakeStream: the channel's stream (its 0x3afd825f face); slot 12 its format record (drawn null), the format the
//     record's word at +4.
//   - FakeRcvSettings: the settings property set, slot 9 GetPropertyValue as cGZPropertySetString's: the key's text and
//     the Any's table logged; when the set has the key (drawn) the drawn volume written into the Any (+4) and true.
//   - gRcvGlobals (TSGlobals 0x20ddfb, drawn null): cTSGlobals' slot 26 the object table (never null: the
//     receiver does not check it); the table's slot 29 the object of an id, uncounted (drawn none), as cTSObjectTable's;
//     the object's slot 21 its owner word count (drawn), slot 16 an owner word set.
// =====================================================================================================================

enum RcvEvent : uint32_t {
    kEvGetService = 0xe1 + 0x20,
    kEvClassObject,
    kEvEventId,
    kEvEventUint,
    kEvEventMessage,
    kEvEventObject,
    kEvRequest22,
    kEvRequest27,
    kEvRendererPost,
    kEvFormat,
    kEvGetProperty,
    kEvObjectTable,
    kEvObjectOf,
    kEvOwnerCount,
    kEvOwnerWord,
    kEvEventGone,
    kRcvEventKinds = kEvEventGone - kEvGetService + 1
};
inline unsigned gRcvCalls[kRcvEventKinds]; // per event kind, for the test's path counts
inline void Ev(RcvEvent e, uint32_t who, uint32_t a = 0, uint32_t b = 0)
{
    ++gRcvCalls[e - kEvGetService];
    Ev(Event(e), who, a, b);
}
inline unsigned RcvCalls(RcvEvent e) { return gRcvCalls[e - kEvGetService]; }

constexpr unsigned kRcvEvents = 24, kRcvStreams = 2; // events ids 0x100 + i (a seed's Starts take up to three each)

inline uint8_t *gRcvObj; // the receiver under test (its words tagged 0x0b...)

struct FakeEvent : FakeTabled {
    void **msgVtbl; // the +4 message face (AsMessage)
    cIGZUnknown *held;
    uint32_t eventId;
};
struct FakeRcvService : FakeTabled {
    bool present;
};
struct FakeSoundManager : FakeRcvService {
    uint32_t answers; // bit per Request22 in turn: 1 accepted
};
struct FakeRenderer : FakeRcvService {
    uint32_t answers; // bit per post in turn: 1 accepted
};
struct FakeStream : FakeTabled {
    bool hasFormat;
    uint32_t record[2]; // +4 the format
};
struct FakeRcvSettings : FakeRcvService {
    bool hasKey;
    float volume;
    uint32_t answer;
};
struct FakeRcvObject : FakeTabled {
    int16_t ownerWords;
};
struct FakeRcvTable : FakeTabled {
    bool hasObject;
};

inline FakeTabled gRcvFramework, gRcvDirector, gRcvGlobals;
inline FakeSoundManager gRcvSoundManager;
inline FakeRenderer gRcvRenderer;
inline FakeRcvSettings gRcvSettings;
inline FakeEvent gRcvEvents[kRcvEvents];
inline FakeStream gRcvStreams[kRcvStreams];
inline FakeRcvObject gRcvObject;
inline FakeRcvTable gRcvTable;
inline unsigned gRcvNextEvent;
inline uint32_t gRcvEventMisses; // bit per GetClassObject in turn: 1 none given
inline bool gRcvFrameworkNull, gRcvGlobalsNull;

inline void *gRcvFrameworkTable[6], *gRcvDirectorTable[4], *gRcvEventTable[13], *gRcvMessageTable[34],
    *gRcvSoundManagerTable[28], *gRcvRendererTable[9], *gRcvStreamTable[13], *gRcvSettingsTable[10],
    *gRcvGlobalsTable[27], *gRcvTableTable[30], *gRcvObjectTable[22];

// A word as both sides can compare it: the receiver's own table as the image's, words inside the receiver as tags
// (its instance is the receiver itself), the fakes as their ids.
// cRZUnknown's table is what the base destructor (the image's 0x1b9096, ours rz::cRZUnknown's) leaves at +0.
#define VB_RECEIVER_TABLES(X)                                                                                          \
    X(Receiver, "??_7cVideoBroadcastReceiver@nTSSG@@6B@", 0xdc22a4)                                                    \
    X(RcvRZUnknown, "??_7cRZUnknown@@6B@", 0xda2fd0)                                                              \
    X(RcvAnyFloat32, "??_7AnyFloat32@gz@@6B@", 0xda3d70)
VTFACES_TABLES(VB_RECEIVER_TABLES);

inline uint32_t RcvNorm(uint32_t w)
{
    w = VTFACES_MAP(VB_RECEIVER_TABLES, w, w);
    if (gRcvObj && w >= P(gRcvObj) && w < P(gRcvObj) + nTSSG::cVideoBroadcastReceiver::kSize)
        return 0x0b000000u + (w - P(gRcvObj));
    const FakeTabled *const fixed[] = {&gRcvFramework, &gRcvDirector, &gRcvGlobals, &gRcvSoundManager, &gRcvRenderer,
                                       &gRcvSettings,  &gRcvObject,   &gRcvTable};
    for (const FakeTabled *f : fixed)
        if (w == P(f)) return 0x0f000000u + f->id;
    for (const FakeEvent &e : gRcvEvents) {
        if (w == P(&e)) return 0x0f000000u + e.id;
        if (w == P(&e.msgVtbl)) return 0x0f000100u + e.id;
    }
    for (const FakeStream &s : gRcvStreams) {
        if (w == P(&s)) return 0x0f000000u + s.id;
        if (w == P(s.record)) return 0x0f000200u + s.id;
    }
    return w;
}
inline uint32_t RcvId(const void *p) { return RcvNorm(P(p)); }

inline uint32_t __fastcall RcvQuery(FakeTabled *self, void *, uint32_t riid, void **)
{
    Ev(kEvQuery, self->id, riid);
    return 0;
}

// The framework's slot 5 (cGZFramework::GetSystemService 0x1428e2).
inline bool __fastcall RcvGetSystemService(FakeTabled *self, void *, uint32_t id, uint32_t iid, void **out)
{
    Ev(kEvGetService, self->id, id, iid);
    FakeRcvService *const services[] = {&gRcvRenderer, &gRcvSoundManager, &gRcvSettings};
    const uint32_t ids[] = {nTSSG::cVideoBroadcastReceiver::kRendererId, nTSSG::cVideoBroadcastReceiver::kSoundManagerId,
                            nTSSG::cVideoBroadcastReceiver::kSettingsId};
    for (unsigned i = 0; i < 3; ++i) {
        if (id != ids[i] || !services[i]->present) continue;
        ++services[i]->refs;
        *out = services[i];
        return true;
    }
    return false;
}

// The director's slot 3: a new event (count 1) or none.
inline bool __fastcall RcvGetClassObject(FakeTabled *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    const bool miss = gRcvEventMisses & 1;
    gRcvEventMisses >>= 1;
    Ev(kEvClassObject, self->id, cls, iid);
    Log(miss), Log(P(*out) == 0);
    if (miss || gRcvNextEvent >= kRcvEvents) return false;
    FakeEvent &e = gRcvEvents[gRcvNextEvent++];
    e.refs = 1;
    *out = &e;
    return true;
}

inline FakeEvent &EventOfMessage(void *face)
{
    return *reinterpret_cast<FakeEvent *>(static_cast<uint8_t *>(face) - offsetof(FakeEvent, msgVtbl));
}
inline uint32_t __fastcall RcvEventRelease(FakeEvent *self, void *)
{
    Ev(kEvRelease, self->id);
    if (--self->refs == 0) {
        Ev(kEvEventGone, self->id, RcvId(self->held));
        if (cIGZUnknown *const held = self->held) self->held = nullptr, held->Release();
    }
    return uint32_t(self->refs);
}
inline uint32_t __fastcall RcvEventSetId(FakeEvent *self, void *, uint32_t id)
{
    Ev(kEvEventId, self->id, id);
    self->eventId = id;
    return id;
}
inline void *__fastcall RcvEventMessage(FakeEvent *self, void *)
{
    Ev(kEvEventMessage, self->id);
    return &self->msgVtbl;
}
inline void __fastcall RcvEventUint(FakeEvent *self, void *, uint32_t key, uint32_t value)
{
    Ev(kEvEventUint, self->id, key, RcvNorm(value));
}
inline void __fastcall RcvMessageObject(void *face, void *, cIGZUnknown *object)
{
    FakeEvent &e = EventOfMessage(face);
    Ev(kEvEventObject, e.id, RcvId(object));
    if (object == e.held) return;
    if (object) object->AddRef();
    cIGZUnknown *const old = e.held;
    e.held = object;
    if (old) old->Release();
}
inline uint32_t __fastcall RcvMessageAddRef(void *face, void *) { return TabAddRef(&EventOfMessage(face), nullptr); }
inline uint32_t __fastcall RcvMessageRelease(void *face, void *) { return RcvEventRelease(&EventOfMessage(face), nullptr); }

inline bool __fastcall RcvRequest22(FakeSoundManager *self, void *, uint32_t a, uint32_t b, uint32_t c, void *object)
{
    const bool ok = self->answers & 1;
    self->answers = self->answers >> 1 | 0x80000000u; // past the drawn 32, accepted
    Ev(kEvRequest22, self->id, a, b);
    Log(RcvNorm(c)), Log(RcvId(object)), Log(ok);
    return ok;
}
inline void __fastcall RcvRequest27(FakeSoundManager *self, void *, uint32_t a, uint32_t flag)
{
    Ev(kEvRequest27, self->id, RcvNorm(a), flag);
}
inline bool __fastcall RcvRendererPost(FakeRenderer *self, void *, FakeEvent *event)
{
    const bool ok = self->answers & 1;
    self->answers = self->answers >> 1 | 0x80000000u; // past the drawn 32, accepted
    Ev(kEvRendererPost, self->id, RcvId(event), event ? event->eventId : 0xdead);
    Log(ok);
    return ok;
}
inline void *__fastcall RcvStreamFormat(FakeStream *self, void *)
{
    Ev(kEvFormat, self->id, self->hasFormat);
    return self->hasFormat ? self->record : nullptr;
}
inline bool __fastcall RcvGetProperty(FakeRcvSettings *self, void *, const GZServiceString *key, void *value)
{
    uint32_t type;
    std::memcpy(&type, value, 4);
    Ev(kEvGetProperty, self->id, TextHash(key->c_str(), uint32_t(key->size())), uint32_t(key->size()));
    Log(VTFACES_MAP(VB_RECEIVER_TABLES, type, type) == P(GameAddress<const void>(gzany::kFloat32VTable)));
    if (!self->hasKey) return false;
    std::memcpy(static_cast<uint8_t *>(value) + 4, &self->volume, 4);
    return self->answer != 0;
}
inline void *__fastcall RcvObjectTable(FakeTabled *self, void *)
{
    Ev(kEvObjectTable, self->id);
    return &gRcvTable;
}
inline void *__fastcall RcvObjectOf(FakeRcvTable *self, void *, uint32_t id)
{
    Ev(kEvObjectOf, self->id, id, self->hasObject);
    return self->hasObject ? &gRcvObject : nullptr;
}
inline int16_t __fastcall RcvOwnerCount(FakeRcvObject *self, void *)
{
    Ev(kEvOwnerCount, self->id);
    return self->ownerWords;
}
inline void __fastcall RcvOwnerWord(FakeRcvObject *self, void *, uint32_t index, uint32_t value)
{
    Ev(kEvOwnerWord, self->id, index, value);
}

inline void *RcvStandService()
{
    return gRcvFrameworkNull ? nullptr : &gRcvFramework;
}
inline void *RcvStandDirector() { return &gRcvDirector; }
inline void *RcvStandGlobals() { return gRcvGlobalsNull ? nullptr : &gRcvGlobals; }

// The volumes the settings give ("tvVolume"): the default, halves, past one, a fraction that truncates, zero, negative.
inline const float kRcvVolumes[] = {1.0f, 0.5f, 0.0f, 1.5f, 0.3337f, 0.999f, 2.0f, 0.75f, -0.25f, 0.001f};

inline void RcvFill(void **table, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) table[i] = shape::CodeOf(&TabUnexpected);
    table[0] = shape::CodeOf(&RcvQuery), table[1] = shape::CodeOf(&TabAddRef), table[2] = shape::CodeOf(&TabRelease);
}
inline void RcvInit(FakeTabled &f, void **table, uint32_t id)
{
    f.vtbl = table, f.id = id, f.refs = 1;
}

// Each receiver side's start: the log emptied, the tables filled, every fake rebuilt from the same draws.
inline void StartReceiverSide(std::mt19937 &draw)
{
    gEventCount = 0;
    std::memset(gEvents, 0, sizeof gEvents);
    gObj = nullptr;
    gLockReadable = false;
    gRcvObj = nullptr;
    std::memset(gRcvCalls, 0, sizeof gRcvCalls);
    RcvFill(gRcvFrameworkTable, 6), RcvFill(gRcvDirectorTable, 4), RcvFill(gRcvEventTable, 13);
    RcvFill(gRcvMessageTable, 34), RcvFill(gRcvSoundManagerTable, 28), RcvFill(gRcvRendererTable, 9);
    RcvFill(gRcvStreamTable, 13), RcvFill(gRcvSettingsTable, 10), RcvFill(gRcvGlobalsTable, 27);
    RcvFill(gRcvTableTable, 30), RcvFill(gRcvObjectTable, 22);
    gRcvFrameworkTable[5] = shape::CodeOf(&RcvGetSystemService);
    gRcvDirectorTable[3] = shape::CodeOf(&RcvGetClassObject);
    gRcvEventTable[2] = shape::CodeOf(&RcvEventRelease);
    gRcvEventTable[5] = shape::CodeOf(&RcvEventSetId);
    gRcvEventTable[6] = shape::CodeOf(&RcvEventMessage);
    gRcvEventTable[12] = shape::CodeOf(&RcvEventUint);
    gRcvMessageTable[1] = shape::CodeOf(&RcvMessageAddRef);
    gRcvMessageTable[2] = shape::CodeOf(&RcvMessageRelease);
    gRcvMessageTable[33] = shape::CodeOf(&RcvMessageObject);
    gRcvSoundManagerTable[22] = shape::CodeOf(&RcvRequest22);
    gRcvSoundManagerTable[27] = shape::CodeOf(&RcvRequest27);
    gRcvRendererTable[8] = shape::CodeOf(&RcvRendererPost);
    gRcvStreamTable[12] = shape::CodeOf(&RcvStreamFormat);
    gRcvSettingsTable[9] = shape::CodeOf(&RcvGetProperty);
    gRcvGlobalsTable[26] = shape::CodeOf(&RcvObjectTable);
    gRcvTableTable[29] = shape::CodeOf(&RcvObjectOf);
    gRcvObjectTable[16] = shape::CodeOf(&RcvOwnerWord);
    gRcvObjectTable[21] = shape::CodeOf(&RcvOwnerCount);

    RcvInit(gRcvFramework, gRcvFrameworkTable, 0xc0);
    RcvInit(gRcvDirector, gRcvDirectorTable, 0xc1);
    RcvInit(gRcvGlobals, gRcvGlobalsTable, 0xc2);
    gRcvSoundManager = {}, RcvInit(gRcvSoundManager, gRcvSoundManagerTable, 0xc3);
    gRcvRenderer = {}, RcvInit(gRcvRenderer, gRcvRendererTable, 0xc4);
    gRcvSettings = {}, RcvInit(gRcvSettings, gRcvSettingsTable, 0xc5);
    gRcvObject = {}, RcvInit(gRcvObject, gRcvObjectTable, 0xc6);
    gRcvTable = {}, RcvInit(gRcvTable, gRcvTableTable, 0xc7);
    for (unsigned i = 0; i < kRcvEvents; ++i) {
        FakeEvent &e = gRcvEvents[i];
        e = {};
        RcvInit(e, gRcvEventTable, 0x100 + i);
        e.refs = 0;
        e.msgVtbl = gRcvMessageTable;
    }
    for (unsigned i = 0; i < kRcvStreams; ++i) {
        FakeStream &s = gRcvStreams[i];
        s = {};
        RcvInit(s, gRcvStreamTable, 0xe0 + i);
        s.hasFormat = draw() % 4 != 0;
        s.record[0] = draw(), s.record[1] = draw() % 2 ? draw() % 8 : draw();
    }
    gRcvNextEvent = 0;
    gRcvFrameworkNull = draw() % 10 == 0;
    gRcvGlobalsNull = draw() % 8 == 0;
    gRcvEventMisses = draw() % 2 == 0 ? draw() & draw() : 0;
    gRcvRenderer.present = draw() % 5 != 0;
    gRcvSoundManager.present = draw() % 5 != 0;
    gRcvSettings.present = draw() % 4 != 0;
    gRcvSoundManager.answers = draw() % 3 == 0 ? draw() : ~0u;
    gRcvRenderer.answers = draw() % 3 ? draw() : ~0u;
    gRcvSettings.hasKey = draw() % 4 != 0;
    gRcvSettings.volume = kRcvVolumes[draw() % std::size(kRcvVolumes)];
    gRcvSettings.answer = draw() % 6 ? 1 : 0;
    gRcvTable.hasObject = draw() % 4 != 0;
    static const int16_t kOwnerWords[] = {0, 5, 11, 12, 13, 40, -1, 12};
    gRcvObject.ownerWords = kOwnerWords[draw() % std::size(kOwnerWords)];
}

// The fakes' counts and the events so far (then the log emptied).
inline void DumpReceiverFakes(Blob &b)
{
    const FakeTabled *const fixed[] = {&gRcvFramework, &gRcvDirector, &gRcvGlobals, &gRcvSoundManager, &gRcvRenderer,
                                       &gRcvSettings,  &gRcvObject,   &gRcvTable};
    for (const FakeTabled *f : fixed) b.push_back(uint32_t(f->refs));
    for (const FakeEvent &e : gRcvEvents) b.push_back(uint32_t(e.refs)), b.push_back(RcvId(e.held));
    for (const FakeStream &s : gRcvStreams) b.push_back(uint32_t(s.refs));
    b.push_back(gRcvNextEvent);
    b.push_back(gEventCount);
    for (unsigned i = 0; i < gEventCount; ++i) b.push_back(gEvents[i]);
    gEventCount = 0;
}

// =====================================================================================================================
// nTSSG::cVideoBroadcastChannel's fakes (lane 261124e; tests/sg_video_broadcast_channel.cpp). Each logs its calls with
// the channel events below (the lock word kNoLock throughout, gObj staying null). Tabled fakes (FakeChn); any other
// slot logs kEvUnexpected. Answers a fake gives in turn come from its `answers` word, rotated one bit per answer.
//   - gChnFramework (RZFramework 0x14323f, drawn null now and then): slot 5 GetSystemService as cGZFramework's
//     0x1428e2 (the renderer 0x23cecba0, the persist system 0x056b906e and the sound manager 0xcba95d2d each drawn
//     present: counted and written; absent: false, the out left alone).
//   - gChnDirector (GZCOM 0x1ae18d): slot 3 GetClassObject as the COM director's: a new object of
//     the class (count 1, the next of its pool: files, record wrappers, decoders, textures, events) or, drawn or the pool
//     spent, none (false).
//   - gChnPersist: cTSPersistSystem's slot 3 (its resource manager, uncounted) and slot 35 ListKeysOfType, which appends
//     the group's keys to the vector (as cTSPersistSystem's 0x1f5d10 does through the allocator service: the storage the
//     fake allocator's heap); the number of keys per group drawn (by the group's low three bits).
//   - gChnResources: cGZPersistResourceManager's slot 34 FindSegmentWithKey: one of three segments by the key (counted),
//     or, drawn, none.
//   - Segments (cGZDBSegmentDirectoryFiles / cGZDBSegmentPackedFile): QueryInterface for the directory face (iid
//     0x856c8cf7) answered by the directory kind only; slot 18 GetFilePath writes a path through the string's FromChar
//     (cGZDBSegmentDirectoryFiles::GetFilePath 0x9a1520); slot 22 OpenRecord gives one of four records, counted (always:
//     see the test's narrowing).
//   - Records (cGZDBSerialRecord): QueryInterface for the serial iid answered as drawn; slot 6 Close.
//   - Record wrappers (cGZDBSerialRecordAsIGZFile): slot 3 SetRecord, slot 5 AsFile (its file face, which counts with
//     the wrapper).
//   - Files (cRZFile, and the wrappers' faces): Open, Close, SeekToBegin, Read (always the three bytes: "MAD" or other;
//     see the narrowing), SetPath, SetBuffering.
//   - Decoders (the MadCow and DirectShow decoders' cIGZVideoDecoder): Init, Play, IsPlaying and GetSize answer as
//     drawn; QueryInterface for the stream face (0x3afd825f) answered as drawn; SetSound records the emitter proxy.
//   - The strategy: 0x404f50 (cVideoTextureUpdateStrategy's constructor, called on the new 0x34 block) stood in: a fake
//     made in the block, count 0, its QueryInterface answering cIVideoTextureUpdateStrategy's iid, slot 3 SetDecoder;
//     released to 0 it deletes its block (sized 0x34), as the class's deleting destructor does.
//   - Textures (cProceduralTexture): slot 10 CreateClosest, slot 12 Redraw. gChnTextures (nGZSceneGraph::TextureManager
//     0xae8750, drawn null): slot 20 Add. gChnMaterials (GetCachedQueriedObject 0xae8900, drawn null): slot 25 Reset.
//   - gChnGlobals (TSGlobals 0x20ddfb, always present: see the narrowing): slot 31 TestingCheatsEnabled.
//   - Events (cTSAudioEvent): slot 5 SetEventId, slot 12 SetUint32, slot 21 SetText. gChnRenderer: the sound
//     renderer's slot 8 (an event posted). gChnSounds: slot 40 GetSoundEmitter of cTSAudioSoundManager writes a sound
//     (counted) as drawn. Sounds take AddRef and Release only (the proxy's calls).
//   - The receivers are the real class (the image's constructor 0x404210 on the original side, ours on ours) with
//     their four members stood in on both sides: CreateRenderer (the renderer kept as drawn), Start (the instance set as
//     drawn), Stop (the instance cleared), ReleaseObjects (the renderer and stream let go).
// Receivers, emitter proxies and strategies are registered when first seen and tagged by their index; their deletes
// are logged.
// =====================================================================================================================

#define VB_CHANNEL_TABLES(X) X(Channel, "??_7cVideoBroadcastChannel@nTSSG@@6B@", 0xdbea3c)
VTFACES_TABLES(VB_CHANNEL_TABLES);

enum ChnEvent : uint32_t {
    kChnService = 0x180,
    kChnClass,
    kChnKeys,
    kChnResources,
    kChnFindSegment,
    kChnSegQuery,
    kChnFilePath,
    kChnOpenRecord,
    kChnRecQuery,
    kChnRecClose,
    kChnSetRecord,
    kChnAsFile,
    kChnFileOpen,
    kChnFileClose,
    kChnSeek,
    kChnRead,
    kChnSetPath,
    kChnBuffering,
    kChnDecQuery,
    kChnDecInit,
    kChnDecShutdown,
    kChnDecOpen,
    kChnDecSound,
    kChnDecPlay,
    kChnDecStop,
    kChnDecIsPlaying,
    kChnDecSize,
    kChnStratMade,
    kChnStratQuery,
    kChnStratDecoder,
    kChnStratGone,
    kChnTexCreate,
    kChnTexRedraw,
    kChnTexAdd,
    kChnMatReset,
    kChnCheats,
    kChnEventId,
    kChnEventUint,
    kChnEventText,
    kChnPost,
    kChnEmitter,
    kChnRcvCreate,
    kChnRcvStart,
    kChnRcvStop,
    kChnRcvRelease,
    kChnDead,
    kChnQuery,
    kChnEventKinds = kChnQuery - kChnService + 1
};
inline unsigned gChnCalls[kChnEventKinds]; // per event kind, for the test's path counts
inline void Ev(ChnEvent e, uint32_t who, uint32_t a = 0, uint32_t b = 0)
{
    ++gChnCalls[e - kChnService];
    Ev(Event(e), who, a, b);
}
inline unsigned ChnCalls(ChnEvent e) { return gChnCalls[e - kChnService]; }

struct FakeChn : FakeTabled {
    uint32_t answers; // rotated one bit per drawn answer
    FakeChn *owner;   // a wrapper's file face: counts with its wrapper
    FakeChn *face;    // a wrapper's file face
    uint32_t kind;    // segments: 1 directory; files: the magic's index; decoders: the size's index
    uint32_t spare;
};
static_assert(sizeof(FakeChn) <= nTSSG::cVideoBroadcastChannel::kStrategySize, "a strategy is made in its 0x34 block");

inline bool NextAnswer(uint32_t &answers)
{
    const bool bit = answers & 1;
    answers = answers >> 1 | uint32_t(bit) << 31;
    return bit;
}

constexpr unsigned kChnPool = 8, kChnSegments = 3, kChnRecords = 4, kChnRegistry = 48;
struct ChnPool {
    FakeChn fakes[kChnPool];
    unsigned next;
};
struct ChnRegistered {
    uint8_t *block;
    bool alive;
};
struct ChnRegistry {
    ChnRegistered entries[kChnRegistry];
    unsigned count;
    uint32_t size;
    uint32_t tag;
    int Find(const void *p) const
    {
        for (unsigned i = 0; i < count; ++i)
            if (entries[i].block == p) return int(i);
        return -1;
    }
    void Add(void *p)
    {
        if (p && Find(p) < 0 && count < kChnRegistry) entries[count++] = {static_cast<uint8_t *>(p), true};
    }
};

inline FakeChn gChnFramework, gChnDirector, gChnGlobals, gChnRenderer, gChnPersist, gChnSoundManager, gChnResources,
    gChnMaterials, gChnTextures;
inline FakeChn gChnSegments[kChnSegments], gChnRecords[kChnRecords];
inline ChnPool gChnFiles, gChnWrappers, gChnFaces, gChnDecoders, gChnTexturePool, gChnEvents, gChnSoundPool;
inline ChnRegistry gChnReceivers, gChnProxies, gChnStrategies;
inline uint8_t *gChnObj;                  // the channel under test (its words tagged 0x0a...)
inline uint32_t gChnMisses;               // the director: bit per GetClassObject in turn, 1 none given
inline uint32_t gChnRcvAnswers;           // the receivers' CreateRenderer and Start answers in turn
inline uint32_t gChnGroupKeys[8];         // the keys of a group (by its low three bits)
inline uint32_t gChnRandomSeed;           // the generator's state the stand-in writes
inline bool gChnFrameworkNull, gChnMaterialsNull, gChnTexturesNull;
inline bool gChnHasRenderer, gChnHasPersist, gChnHasSounds;
inline unsigned gChnNextRecord;
constexpr uint32_t kChnKeyType = 0x8db5e4f2; // the keys' type (any: the channel does not read it)

// The file names a directory segment gives, the magic bytes files read, the movies' sizes.
inline const char *const kChnPaths[] = {"C:\\TS2\\Movies\\show.mad", "C:\\TS2\\Movies\\advert.avi", "",
                                        "D:\\a\\very\\long\\path\\to\\the\\games\\channel\\file.mad"};
inline const char kChnMagic[][4] = {"MAD", "MAX", "AVI", "xAD", "MAD"};
inline const uint32_t kChnWidths[] = {0, 1, 91, 92, 182, 183, 320, 640, 1024, 5851, 5852, 6000, 100000, 0x80000000u, 0xffffffffu};

inline void *gChnFrameworkTable[6], *gChnDirectorTable[4], *gChnGlobalsTable[32], *gChnRendererTable[9],
    *gChnPersistTable[36], *gChnSoundManagerTable[41], *gChnResourcesTable[35], *gChnMaterialsTable[26],
    *gChnTexturesTable[21], *gChnSegmentTable[23], *gChnRecordTable[7], *gChnWrapperTable[6], *gChnFileTable[33],
    *gChnDecoderTable[13], *gChnTextureTable[13], *gChnEventTable[22], *gChnSoundTable[3], *gChnStrategyTable[4];

// A word as both sides can compare it: our tables as the image's, words inside the channel, a receiver, a proxy or a
// strategy as tags, inside a fake as its id.
inline uint32_t ChnNorm(uint32_t w)
{
    w = VTFACES_MAP(VB_CHANNEL_TABLES, w, w);
    w = VTFACES_MAP(VB_RECEIVER_TABLES, w, w);
    w = VTFACES_MAP(VB_PROXY_TABLES, w, w);
    if (gChnObj && w >= P(gChnObj) && w < P(gChnObj) + nTSSG::cVideoBroadcastChannel::kSize)
        return 0x0a000000u + (w - P(gChnObj));
    for (const ChnRegistry *r : {&gChnReceivers, &gChnProxies, &gChnStrategies})
        for (unsigned i = 0; i < r->count; ++i)
            if (w >= P(r->entries[i].block) && w < P(r->entries[i].block) + r->size)
                return r->tag | i << 8 | (w - P(r->entries[i].block));
    const FakeChn *const fixed[] = {&gChnFramework, &gChnDirector,  &gChnGlobals,   &gChnRenderer, &gChnPersist,
                                    &gChnSoundManager, &gChnResources, &gChnMaterials, &gChnTextures};
    auto in = [&](const FakeChn &f) { return w >= P(&f) && w < P(&f) + sizeof(FakeChn); };
    for (const FakeChn *f : fixed)
        if (in(*f)) return 0x0f000000u + (f->id << 8) + (w - P(f));
    for (const FakeChn &f : gChnSegments)
        if (in(f)) return 0x0f000000u + (f.id << 8) + (w - P(&f));
    for (const FakeChn &f : gChnRecords)
        if (in(f)) return 0x0f000000u + (f.id << 8) + (w - P(&f));
    for (const ChnPool *pool : {&gChnFiles, &gChnWrappers, &gChnFaces, &gChnDecoders, &gChnTexturePool, &gChnEvents,
                                &gChnSoundPool})
        for (const FakeChn &f : pool->fakes)
            if (in(f)) return 0x0f000000u + (f.id << 8) + (w - P(&f));
    return w;
}
inline uint32_t ChnId(const void *p) { return ChnNorm(P(p)); }

inline uint32_t __fastcall ChnQuery(FakeChn *self, void *, uint32_t riid, void **)
{
    Ev(kChnQuery, self->id, riid);
    return 0;
}
// A counted fake's AddRef and Release (a wrapper's face counts with its wrapper).
inline uint32_t __fastcall ChnAddRef(FakeChn *self, void *)
{
    FakeChn *const counted = self->owner ? self->owner : self;
    Ev(kEvAddRef, self->id);
    return uint32_t(++counted->refs);
}
inline uint32_t __fastcall ChnRelease(FakeChn *self, void *)
{
    FakeChn *const counted = self->owner ? self->owner : self;
    Ev(kEvRelease, self->id);
    return uint32_t(--counted->refs);
}

// The framework's slot 5 (cGZFramework::GetSystemService 0x1428e2).
inline bool __fastcall ChnGetSystemService(FakeChn *self, void *, uint32_t id, uint32_t iid, void **out)
{
    Ev(kChnService, self->id, id, iid);
    using C = nTSSG::cVideoBroadcastChannel;
    FakeChn *const services[] = {&gChnRenderer, &gChnPersist, &gChnSoundManager};
    const uint32_t ids[] = {C::kRendererId, C::kPersistId, C::kSoundManagerId};
    const bool present[] = {gChnHasRenderer, gChnHasPersist, gChnHasSounds};
    for (unsigned i = 0; i < 3; ++i) {
        if (id != ids[i] || !present[i]) continue;
        ++services[i]->refs;
        *out = services[i];
        return true;
    }
    return false;
}

// The director's slot 3: a new object of the class's pool (count 1) or none.
inline bool __fastcall ChnGetClassObject(FakeChn *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    const bool miss = NextAnswer(gChnMisses);
    Ev(kChnClass, self->id, cls, iid);
    Log(miss), Log(ChnId(*out));
    ChnPool *pool = nullptr;
    switch (cls) {
    case 0xeb0abb55: pool = &gChnFiles; break;
    case 0x0a32c0da: pool = &gChnWrappers; break;
    case nTSSG::cIGZVideoDecoder::kMadCowClass:
    case nTSSG::cIGZVideoDecoder::kDirectShowClass: pool = &gChnDecoders; break;
    case nTSSG::cVideoBroadcastChannel::kTextureClass: pool = &gChnTexturePool; break;
    case nTSSG::cVideoBroadcastChannel::kEventClass: pool = &gChnEvents; break;
    default: break;
    }
    if (!pool || miss || pool->next >= kChnPool) return false;
    FakeChn &f = pool->fakes[pool->next++];
    f.refs = 1;
    *out = &f;
    return true;
}

// The persist system: slot 3 the resource manager, slot 35 the group's keys appended.
inline void *__fastcall ChnResourceManager(FakeChn *self, void *)
{
    Ev(kChnResources, self->id);
    return &gChnResources;
}
inline uint32_t __fastcall ChnListKeys(FakeChn *self, void *, uint32_t *vec, uint32_t group)
{
    const uint32_t n = gChnGroupKeys[group & 7];
    const uint32_t had = (vec[1] - vec[0]) / sizeof(cGZPersistResourceKey);
    Ev(kChnKeys, self->id, group, n);
    Log(had), Log((vec[2] - vec[0]) / sizeof(cGZPersistResourceKey) >= had);
    if (!n) return 0;
    auto *keys = static_cast<cGZPersistResourceKey *>(HeapAlloc(GetProcessHeap(), 0, (had + n) * sizeof(cGZPersistResourceKey)));
    if (had) std::memcpy(keys, reinterpret_cast<void *>(uintptr_t(vec[0])), had * sizeof(cGZPersistResourceKey));
    for (uint32_t k = 0; k < n; ++k) keys[had + k] = cGZPersistResourceKey{kChnKeyType, group, group * 16 + k, k & 1};
    if (vec[0]) HeapFree(GetProcessHeap(), 0, reinterpret_cast<void *>(uintptr_t(vec[0])));
    vec[0] = P(keys), vec[1] = vec[2] = P(keys + had + n);
    return n;
}

// The resource manager's slot 34: one of the segments by the key, counted, or (drawn) none.
inline uint32_t __fastcall ChnFindSegment(FakeChn *self, void *, const cGZPersistResourceKey *key, void **out)
{
    Ev(kChnFindSegment, self->id, key->group, key->instance);
    Log(key->type), Log(key->resource), Log(ChnId(*out));
    if (!NextAnswer(self->answers)) return 0;
    FakeChn &s = gChnSegments[(key->group + key->instance + key->resource) % kChnSegments];
    ++s.refs;
    *out = &s;
    return 1;
}
inline bool __fastcall ChnSegQuery(FakeChn *self, void *, uint32_t riid, void **out)
{
    Ev(kChnSegQuery, self->id, riid);
    if (riid != 0x856c8cf7 || self->kind != 1) return false;
    ++self->refs;
    *out = self;
    return true;
}
inline bool __fastcall ChnFilePath(FakeChn *self, void *, cGZPersistResourceKey *key, cIGZString *out)
{
    Ev(kChnFilePath, self->id, key->instance);
    out->FromChar(kChnPaths[key->instance % std::size(kChnPaths)]);
    return true;
}
inline uint32_t __fastcall ChnOpenRecord(FakeChn *self, void *, const cGZPersistResourceKey *key, void **out, uint32_t mode)
{
    Ev(kChnOpenRecord, self->id, key->instance, mode);
    Log(ChnId(*out));
    FakeChn &r = gChnRecords[gChnNextRecord++ % kChnRecords];
    ++r.refs;
    *out = &r;
    return 1;
}
inline bool __fastcall ChnRecQuery(FakeChn *self, void *, uint32_t riid, void **out)
{
    Ev(kChnRecQuery, self->id, riid);
    if (riid != 0xc56b8f08 || !NextAnswer(self->answers)) return false;
    ++self->refs;
    *out = self;
    return true;
}
inline uint32_t __fastcall ChnRecClose(FakeChn *self, void *)
{
    Ev(kChnRecClose, self->id);
    return 1;
}
inline uint32_t __fastcall ChnSetRecord(FakeChn *self, void *, void *record)
{
    Ev(kChnSetRecord, self->id, ChnId(record));
    return 1;
}
inline void *__fastcall ChnAsFile(FakeChn *self, void *)
{
    Ev(kChnAsFile, self->id);
    return self->face;
}
inline bool __fastcall ChnFileOpen(FakeChn *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    Ev(kChnFileOpen, self->id, access, creation);
    Log(sharing);
    return NextAnswer(self->answers);
}
inline bool __fastcall ChnFileClose(FakeChn *self, void *)
{
    Ev(kChnFileClose, self->id);
    return true;
}
inline int32_t __fastcall ChnSeek(FakeChn *self, void *)
{
    Ev(kChnSeek, self->id);
    return 0;
}
inline bool __fastcall ChnRead(FakeChn *self, void *, void *dst, uint32_t length)
{
    Ev(kChnRead, self->id, length);
    std::memcpy(dst, kChnMagic[self->kind % std::size(kChnMagic)], length < 3 ? length : 3);
    return true;
}
inline void __fastcall ChnSetPath(FakeChn *self, void *, const cIGZString *path)
{
    const char *const text = path->ToChar();
    Ev(kChnSetPath, self->id, TextHash(text, uint32_t(std::strlen(text))));
}
inline bool __fastcall ChnBuffering(FakeChn *self, void *, int32_t read, int32_t write)
{
    Ev(kChnBuffering, self->id, uint32_t(read), uint32_t(write));
    return true;
}

// The decoders.
inline bool __fastcall ChnDecQuery(FakeChn *self, void *, uint32_t riid, void **out)
{
    Ev(kChnDecQuery, self->id, riid);
    if (riid != nTSSG::cVideoBroadcastChannel::kStreamIid || !NextAnswer(self->answers)) return false;
    ++self->refs;
    *out = self;
    return true;
}
inline bool __fastcall ChnDecInit(FakeChn *self, void *)
{
    Ev(kChnDecInit, self->id);
    return NextAnswer(self->answers);
}
inline bool __fastcall ChnDecShutdown(FakeChn *self, void *)
{
    Ev(kChnDecShutdown, self->id);
    return true;
}
inline bool __fastcall ChnDecOpen(FakeChn *self, void *, void *file, uint32_t mode)
{
    Ev(kChnDecOpen, self->id, ChnId(file), mode);
    return true;
}
inline bool __fastcall ChnDecSound(FakeChn *self, void *, void *sound)
{
    gChnProxies.Add(sound);
    Ev(kChnDecSound, self->id, ChnId(sound));
    return true;
}
inline bool __fastcall ChnDecPlay(FakeChn *self, void *)
{
    Ev(kChnDecPlay, self->id);
    return NextAnswer(self->answers);
}
inline bool __fastcall ChnDecStop(FakeChn *self, void *)
{
    Ev(kChnDecStop, self->id);
    return true;
}
inline bool __fastcall ChnDecIsPlaying(FakeChn *self, void *)
{
    Ev(kChnDecIsPlaying, self->id);
    return NextAnswer(self->answers);
}
inline bool __fastcall ChnDecSize(FakeChn *self, void *, uint32_t *width, uint32_t *height)
{
    Ev(kChnDecSize, self->id); // the words' values on the way in are the caller's stack left-overs: not logged
    if (!NextAnswer(self->answers)) return false;
    *width = kChnWidths[self->kind % std::size(kChnWidths)];
    *height = kChnWidths[(self->kind + 3) % std::size(kChnWidths)];
    return true;
}

// The strategy (0x404f50 stood in on the new block).
inline bool __fastcall ChnStratQuery(FakeChn *self, void *, uint32_t riid, void **out)
{
    Ev(kChnStratQuery, self->id, riid);
    if (riid != nTSSG::cIVideoTextureUpdateStrategy::kIid) return false;
    ++self->refs;
    *out = self;
    return true;
}
inline uint32_t __fastcall ChnStratRelease(FakeChn *self, void *)
{
    Ev(kEvRelease, self->id);
    const int32_t refs = --self->refs;
    if (refs == 0) {
        Ev(kChnStratGone, self->id);
        ::operator delete(self, nTSSG::cVideoBroadcastChannel::kStrategySize);
    }
    return uint32_t(refs);
}
inline void __fastcall ChnStratDecoder(FakeChn *self, void *, void *decoder)
{
    Ev(kChnStratDecoder, self->id, ChnId(decoder));
}
inline void *__fastcall ChnStratMake(void *memory, void *)
{
    gChnStrategies.Add(memory);
    auto *const f = static_cast<FakeChn *>(memory);
    std::memset(f, 0, sizeof *f);
    f->vtbl = gChnStrategyTable, f->id = 0x1f0 + gChnStrategies.count - 1;
    Ev(kChnStratMade, f->id);
    return f;
}

// The textures, the texture and material managers, the globals.
inline void __fastcall ChnTexCreate(FakeChn *self, void *, void *strategy, uint32_t width, uint32_t height, uint32_t a,
                                    uint32_t b, uint32_t c, float scale)
{
    Ev(kChnTexCreate, self->id, ChnId(strategy), width);
    uint32_t bits;
    std::memcpy(&bits, &scale, 4);
    Log(height), Log(a), Log(b), Log(c), Log(bits);
}
inline void __fastcall ChnTexRedraw(FakeChn *self, void *) { Ev(kChnTexRedraw, self->id); }
inline uint32_t __fastcall ChnTexAdd(FakeChn *self, void *, void *texture, const char *name, uint32_t flags)
{
    Ev(kChnTexAdd, self->id, ChnId(texture), TextHash(name, uint32_t(std::strlen(name))));
    Log(flags);
    return 7;
}
inline void __fastcall ChnMatReset(FakeChn *self, void *, const char *name, uint32_t flags)
{
    Ev(kChnMatReset, self->id, TextHash(name, uint32_t(std::strlen(name))), flags);
}
inline bool __fastcall ChnCheats(FakeChn *self, void *)
{
    Ev(kChnCheats, self->id);
    return NextAnswer(self->answers);
}

// The events, the renderer, the sound manager.
inline uint32_t __fastcall ChnEventId(FakeChn *self, void *, uint32_t id)
{
    Ev(kChnEventId, self->id, id);
    return id;
}
inline void __fastcall ChnEventUint(FakeChn *self, void *, uint32_t key, uint32_t value) { Ev(kChnEventUint, self->id, key, value); }
inline void __fastcall ChnEventText(FakeChn *self, void *, uint32_t key, const cIGZString *text)
{
    const char *const s = text->ToChar();
    Ev(kChnEventText, self->id, key, TextHash(s, uint32_t(std::strlen(s))));
}
inline bool __fastcall ChnPost(FakeChn *self, void *, void *event)
{
    Ev(kChnPost, self->id, ChnId(event));
    return NextAnswer(self->answers);
}
inline bool __fastcall ChnEmitter(FakeChn *self, void *, uint32_t instance, uint32_t master, uint32_t out)
{
    void **const slot = reinterpret_cast<void **>(uintptr_t(out));
    Ev(kChnEmitter, self->id, ChnNorm(instance), master);
    Log(ChnId(*slot));
    if (!NextAnswer(self->answers) || gChnSoundPool.next >= kChnPool) return false;
    FakeChn &s = gChnSoundPool.fakes[gChnSoundPool.next++];
    s.refs = 1;
    *slot = &s;
    return true;
}

// The receivers' members (stood in on both sides over the real class).
using ChnReceiver = nTSSG::cVideoBroadcastReceiver;
inline bool __fastcall ChnRcvCreate(ChnReceiver *self, void *)
{
    gChnReceivers.Add(self);
    Ev(kChnRcvCreate, ChnId(self));
    const bool made = NextAnswer(gChnRcvAnswers);
    if (made) self->mRenderer.Assign(reinterpret_cast<cIGZUnknown *>(static_cast<FakeTabled *>(&gChnRenderer)));
    return made;
}
inline bool __fastcall ChnRcvStart(ChnReceiver *self, void *)
{
    Ev(kChnRcvStart, ChnId(self), ChnNorm(Word(self, 8)));
    const bool started = NextAnswer(gChnRcvAnswers);
    if (started) self->mInstance = P(self);
    return started;
}
inline bool __fastcall ChnRcvStop(ChnReceiver *self, void *)
{
    Ev(kChnRcvStop, ChnId(self));
    self->mInstance = 0;
    return true;
}
inline bool __fastcall ChnRcvRelease(ChnReceiver *self, void *)
{
    Ev(kChnRcvRelease, ChnId(self));
    self->mRenderer.Reset();
    self->mStream.Reset();
    return true;
}

// The getters stood in.
inline void *ChnStandService() { return gChnFrameworkNull ? nullptr : &gChnFramework; }
inline void *ChnStandDirector() { return &gChnDirector; }
inline void *ChnStandGlobals() { return &gChnGlobals; }
inline void *ChnStandMaterials() { return gChnMaterialsNull ? nullptr : &gChnMaterials; }
inline nGZSceneGraph::cITextureManager *ChnStandTextures()
{
    return gChnTexturesNull ? nullptr : reinterpret_cast<nGZSceneGraph::cITextureManager *>(static_cast<FakeTabled *>(&gChnTextures));
}

// A delete of a registered object (the channel, a receiver, a proxy) logged; other blocks are not.
inline void ChnOnDelete(void *block)
{
    if (block == gChnObj) Ev(kChnDead, 0x0a000000u);
    for (ChnRegistry *r : {&gChnReceivers, &gChnProxies}) {
        const int i = r->Find(block);
        if (i < 0) continue;
        r->entries[i].alive = false;
        Ev(kChnDead, r->tag | uint32_t(i) << 8);
    }
}

inline void ChnFill(void **table, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) table[i] = shape::CodeOf(&TabUnexpected);
    table[0] = shape::CodeOf(&ChnQuery), table[1] = shape::CodeOf(&ChnAddRef), table[2] = shape::CodeOf(&ChnRelease);
}
inline void ChnInit(FakeChn &f, void **table, uint32_t id, uint32_t answers = 0, uint32_t kind = 0)
{
    std::memset(&f, 0, sizeof f);
    f.vtbl = table, f.id = id, f.answers = answers, f.kind = kind;
}
// An answer word: all yes, all no, or mixed.
inline uint32_t ChnAnswers(std::mt19937 &draw)
{
    const uint32_t r = draw() % 8;
    return r == 0 ? 0u : r == 1 ? ~0u : draw() | (r < 5 ? draw() : 0);
}

// Each channel side's start: the log emptied, the tables filled, every fake rebuilt from the same draws.
inline void StartChannelSide(std::mt19937 &draw)
{
    gEventCount = 0;
    std::memset(gEvents, 0, sizeof gEvents);
    std::memset(gChnCalls, 0, sizeof gChnCalls);
    gObj = nullptr;
    gLockReadable = false;
#define VB_CHN_FILL(t) ChnFill(t, unsigned(std::size(t)))
    VB_CHN_FILL(gChnFrameworkTable), VB_CHN_FILL(gChnDirectorTable), VB_CHN_FILL(gChnGlobalsTable);
    VB_CHN_FILL(gChnRendererTable), VB_CHN_FILL(gChnPersistTable), VB_CHN_FILL(gChnSoundManagerTable);
    VB_CHN_FILL(gChnResourcesTable), VB_CHN_FILL(gChnMaterialsTable), VB_CHN_FILL(gChnTexturesTable);
    VB_CHN_FILL(gChnSegmentTable), VB_CHN_FILL(gChnRecordTable), VB_CHN_FILL(gChnWrapperTable);
    VB_CHN_FILL(gChnFileTable), VB_CHN_FILL(gChnDecoderTable), VB_CHN_FILL(gChnTextureTable);
    VB_CHN_FILL(gChnEventTable), VB_CHN_FILL(gChnSoundTable), VB_CHN_FILL(gChnStrategyTable);
#undef VB_CHN_FILL
    gChnFrameworkTable[5] = shape::CodeOf(&ChnGetSystemService);
    gChnDirectorTable[3] = shape::CodeOf(&ChnGetClassObject);
    gChnGlobalsTable[31] = shape::CodeOf(&ChnCheats);
    gChnRendererTable[8] = shape::CodeOf(&ChnPost);
    gChnPersistTable[3] = shape::CodeOf(&ChnResourceManager);
    gChnPersistTable[35] = shape::CodeOf(&ChnListKeys);
    gChnSoundManagerTable[40] = shape::CodeOf(&ChnEmitter);
    gChnResourcesTable[34] = shape::CodeOf(&ChnFindSegment);
    gChnMaterialsTable[25] = shape::CodeOf(&ChnMatReset);
    gChnTexturesTable[20] = shape::CodeOf(&ChnTexAdd);
    gChnSegmentTable[0] = shape::CodeOf(&ChnSegQuery);
    gChnSegmentTable[18] = shape::CodeOf(&ChnFilePath);
    gChnSegmentTable[22] = shape::CodeOf(&ChnOpenRecord);
    gChnRecordTable[0] = shape::CodeOf(&ChnRecQuery);
    gChnRecordTable[6] = shape::CodeOf(&ChnRecClose);
    gChnWrapperTable[3] = shape::CodeOf(&ChnSetRecord);
    gChnWrapperTable[5] = shape::CodeOf(&ChnAsFile);
    gChnFileTable[3] = shape::CodeOf(&ChnFileOpen);
    gChnFileTable[5] = shape::CodeOf(&ChnFileClose);
    gChnFileTable[9] = shape::CodeOf(&ChnSeek);
    gChnFileTable[14] = shape::CodeOf(&ChnRead);
    gChnFileTable[29] = shape::CodeOf(&ChnSetPath);
    gChnFileTable[32] = shape::CodeOf(&ChnBuffering);
    gChnDecoderTable[0] = shape::CodeOf(&ChnDecQuery);
    gChnDecoderTable[3] = shape::CodeOf(&ChnDecInit);
    gChnDecoderTable[4] = shape::CodeOf(&ChnDecShutdown);
    gChnDecoderTable[5] = shape::CodeOf(&ChnDecOpen);
    gChnDecoderTable[6] = shape::CodeOf(&ChnDecSound);
    gChnDecoderTable[7] = shape::CodeOf(&ChnDecPlay);
    gChnDecoderTable[8] = shape::CodeOf(&ChnDecStop);
    gChnDecoderTable[9] = shape::CodeOf(&ChnDecIsPlaying);
    gChnDecoderTable[12] = shape::CodeOf(&ChnDecSize);
    gChnTextureTable[10] = shape::CodeOf(&ChnTexCreate);
    gChnTextureTable[12] = shape::CodeOf(&ChnTexRedraw);
    gChnEventTable[5] = shape::CodeOf(&ChnEventId);
    gChnEventTable[12] = shape::CodeOf(&ChnEventUint);
    gChnEventTable[21] = shape::CodeOf(&ChnEventText);
    gChnStrategyTable[0] = shape::CodeOf(&ChnStratQuery);
    gChnStrategyTable[2] = shape::CodeOf(&ChnStratRelease);
    gChnStrategyTable[3] = shape::CodeOf(&ChnStratDecoder);

    ChnInit(gChnFramework, gChnFrameworkTable, 0x180);
    ChnInit(gChnDirector, gChnDirectorTable, 0x181);
    ChnInit(gChnGlobals, gChnGlobalsTable, 0x182, ChnAnswers(draw));
    ChnInit(gChnRenderer, gChnRendererTable, 0x183, ChnAnswers(draw));
    ChnInit(gChnPersist, gChnPersistTable, 0x184);
    ChnInit(gChnSoundManager, gChnSoundManagerTable, 0x185, ChnAnswers(draw));
    ChnInit(gChnResources, gChnResourcesTable, 0x186, draw() % 6 ? draw() | draw() : draw() % 2 ? 0u : ~0u);
    ChnInit(gChnMaterials, gChnMaterialsTable, 0x187);
    ChnInit(gChnTextures, gChnTexturesTable, 0x188);
    for (unsigned i = 0; i < kChnSegments; ++i) ChnInit(gChnSegments[i], gChnSegmentTable, 0x190 + i, 0, draw() % 2);
    for (unsigned i = 0; i < kChnRecords; ++i) ChnInit(gChnRecords[i], gChnRecordTable, 0x1a0 + i, ChnAnswers(draw));
    for (unsigned i = 0; i < kChnPool; ++i) {
        ChnInit(gChnFiles.fakes[i], gChnFileTable, 0x1b0 + i, ChnAnswers(draw), draw() % std::size(kChnMagic));
        ChnInit(gChnWrappers.fakes[i], gChnWrapperTable, 0x1c0 + i);
        ChnInit(gChnFaces.fakes[i], gChnFileTable, 0x1c8 + i, 0, draw() % std::size(kChnMagic));
        gChnWrappers.fakes[i].face = &gChnFaces.fakes[i], gChnFaces.fakes[i].owner = &gChnWrappers.fakes[i];
        ChnInit(gChnDecoders.fakes[i], gChnDecoderTable, 0x1d0 + i, ChnAnswers(draw) | (draw() % 3 ? 1 : 0),
                draw() % std::size(kChnWidths));
        ChnInit(gChnTexturePool.fakes[i], gChnTextureTable, 0x1e0 + i);
        ChnInit(gChnEvents.fakes[i], gChnEventTable, 0x200 + i);
        ChnInit(gChnSoundPool.fakes[i], gChnSoundTable, 0x210 + i);
    }
    for (ChnPool *p : {&gChnFiles, &gChnWrappers, &gChnFaces, &gChnDecoders, &gChnTexturePool, &gChnEvents, &gChnSoundPool})
        p->next = 0;
    std::memset(&gChnReceivers, 0, sizeof gChnReceivers);
    std::memset(&gChnProxies, 0, sizeof gChnProxies);
    std::memset(&gChnStrategies, 0, sizeof gChnStrategies);
    gChnReceivers.size = nTSSG::cVideoBroadcastReceiver::kSize, gChnReceivers.tag = 0x0b000000u;
    gChnProxies.size = Proxy::kSize, gChnProxies.tag = 0x0e000000u;
    gChnStrategies.size = nTSSG::cVideoBroadcastChannel::kStrategySize, gChnStrategies.tag = 0x0d000000u;
    gChnObj = nullptr;
    gChnMisses = draw() % 3 ? draw() & draw() & draw() : 0;
    gChnRcvAnswers = ChnAnswers(draw) | (draw() % 3 ? 0x11111111u : 0);
    for (uint32_t &n : gChnGroupKeys) {
        const uint32_t r = draw() % 6;
        n = r < 2 ? 0 : r < 4 ? 1 + draw() % 3 : 6 + draw() % 6;
    }
    gChnRandomSeed = draw();
    gChnFrameworkNull = draw() % 10 == 0;
    gChnMaterialsNull = draw() % 5 == 0;
    gChnTexturesNull = draw() % 8 == 0;
    gChnHasRenderer = draw() % 4 != 0;
    gChnHasPersist = draw() % 6 != 0;
    gChnHasSounds = draw() % 4 != 0;
    gChnNextRecord = 0;
}

// The fakes' counts, the registered objects (alive; a receiver's and a proxy's words up to the proxy's lock) and the
// events so far (then the log emptied).
inline void DumpChannelFakes(Blob &b)
{
    const FakeChn *const fixed[] = {&gChnFramework, &gChnDirector,  &gChnGlobals,   &gChnRenderer, &gChnPersist,
                                    &gChnSoundManager, &gChnResources, &gChnMaterials, &gChnTextures};
    for (const FakeChn *f : fixed) b.push_back(uint32_t(f->refs));
    for (const FakeChn &f : gChnSegments) b.push_back(uint32_t(f.refs));
    for (const FakeChn &f : gChnRecords) b.push_back(uint32_t(f.refs));
    for (const ChnPool *pool : {&gChnFiles, &gChnWrappers, &gChnDecoders, &gChnTexturePool, &gChnEvents, &gChnSoundPool}) {
        b.push_back(pool->next);
        for (unsigned i = 0; i < pool->next; ++i) b.push_back(uint32_t(pool->fakes[i].refs));
    }
    b.push_back(gChnReceivers.count);
    for (unsigned i = 0; i < gChnReceivers.count; ++i) {
        const ChnRegistered &r = gChnReceivers.entries[i];
        b.push_back(r.alive);
        if (r.alive) // +0x22: two pad bytes nobody writes (the new block's left-overs): masked
            for (uint32_t at = 0; at < nTSSG::cVideoBroadcastReceiver::kSize; at += 4)
                b.push_back(at == 0x20 ? Word(r.block, at) & 0xffffu : ChnNorm(Word(r.block, at)));
    }
    b.push_back(gChnProxies.count);
    for (unsigned i = 0; i < gChnProxies.count; ++i) {
        const ChnRegistered &r = gChnProxies.entries[i];
        b.push_back(r.alive);
        if (r.alive)
            for (uint32_t at = 0; at < 0x18; at += 4) b.push_back(ChnNorm(Word(r.block, at)));
    }
    b.push_back(gChnStrategies.count);
    b.push_back(gEventCount);
    for (unsigned i = 0; i < gEventCount; ++i) b.push_back(gEvents[i]);
    gEventCount = 0;
}

// =====================================================================================================================
// lane 261124g: the manager's settings fakes (tests/sg_video_broadcast_settings.cpp: AddBroadcastFolder 0x2aa120).
// Each modelled on the image's own producer:
//   - gSetFramework: the service object (RZFramework 0x14323f stood in), slot 5 as cGZFramework::GetSystemService
//     0x1428e2: the persist system for its id when present (counted), else nothing.
//   - gSetPersist: cTSPersistSystem, slot 3 its resource manager (not counted).
//   - gSetResources: the resource manager: slot 27 AddSegment (0x1e36e0, which keeps the segment: counted), slot 35 the
//     segment count (0x9b4f50, its +0x80), slot 36 the segment at an index or 0 past the end (0x9b4ed0, not counted),
//     slot 47 its segment cache (0x9b4f20, its +0x84, not counted).
//   - gSetSegments: the segments already open; slot 11 GetPath as cGZPersistDBSegment's 0x1d3b56 (the path written
//     through out->FromChar(data, length), slot 3).
//   - gSetCache: the segment cache, counted.
//   - gSetDirector: the COM director (GZCOM 0x1ae18d stood in), slot 3 GetClassObject: a new
//     directory-files object (count 1) or (drawn) none.
//   - gSetFiles: cGZDBSegmentDirectoryFiles' directory-files face: slot 0 QueryInterface (its segment face for the
//     segment iid, counted with the object; nothing for any other), slot 12 its extension map (0x1d3ae0: +0x7c; drawn
//     rarely null), slots 16, 28, 29 the byte setters (+0x7a, +0xb0, +0xb1), slot 23 the converter (+0xac).
//     Its segment face (gSetFaces): slots 1 and 2 counted with the object, 3 Init and 5 Open drawn answers, 12 SetPath
//     (0x1d4505) logs the text, 17 SetSegmentCache as 0x1d4540 (a different cache AddRef'd, kept, the old one Released).
//   - gSetExtMap: the extension map, slot 3 AddExtension(type, text) logged.
//   - DirectoryScan's constructor 0x1c48da and destructor 0x1c49eb stood in (SetScanNew, SetScanEnd): the directory
//     and flags logged, the count drawn (often 0).
// =====================================================================================================================

enum SetEvent : uint32_t {
    kSetService = 0x280,
    kSetResources,
    kSetSegCount,
    kSetSegAt,
    kSetGetPath,
    kSetCacheAsked,
    kSetAddSegment,
    kSetClass,
    kSetFilesQuery,
    kSetFilesFlag,
    kSetConverter,
    kSetExtMap,
    kSetAddExtension,
    kSetSetPath,
    kSetSegCache,
    kSetInit,
    kSetOpen,
    kSetScanNew,
    kSetScanEnd,
    kSetQuery,
    kSetEventKinds = kSetQuery - kSetService + 1
};
inline unsigned gSetCalls[kSetEventKinds]; // per event kind, for the test's path counts
inline void Ev(SetEvent e, uint32_t who, uint32_t a = 0, uint32_t b = 0)
{
    ++gSetCalls[e - kSetService];
    Ev(Event(e), who, a, b);
}
inline unsigned SetCalls(SetEvent e) { return gSetCalls[e - kSetService]; }

struct FakeSet : FakeTabled {
    uint32_t answers; // rotated one bit per drawn answer
    FakeSet *owner;   // a segment face: counts with its directory-files object
    FakeSet *face;    // a directory-files object's segment face
    void *cache;      // a segment face: its segment cache (+0x10)
    uint32_t kind;    // segments: the path's index
};

constexpr unsigned kSetPool = 4, kSetSegmentCount = 5;
inline FakeSet gSetFramework, gSetPersist, gSetResources, gSetCache, gSetDirector, gSetExtMap;
inline FakeSet gSetSegments[kSetSegmentCount], gSetFiles[kSetPool], gSetFaces[kSetPool];
inline unsigned gSetNextFiles, gSetSegmentsListed;
inline uint32_t gSetMisses;      // the director: bit per GetClassObject in turn, 1 none given
inline uint32_t gSetScanCount;   // the count a scan finds
inline uint32_t gSetNullAt;      // the resource manager's slot 36: bit i, segment i missing
inline bool gSetFrameworkNull, gSetHasPersist, gSetExtMapNull;
inline uint8_t *gSetMgr;         // the manager under test (its words tagged 0x0b...)
inline void *gSetFrameworkTable[6], *gSetPersistTable[36], *gSetResourcesTable[48], *gSetCacheTable[3],
    *gSetDirectorTable[4], *gSetExtMapTable[4], *gSetSegmentTable[18], *gSetFilesTable[30];

// The paths the open segments have (normalised as AddBroadcastFolder's are: '\\', a trailing one) and the folders the
// test adds (some of them those paths before NormaliseSeparators 0x1c0bb0: '/', none trailing; one case different).
inline const char *const kSetSegmentPaths[] = {"C:\\TS2\\Broadcasts\\", "D:\\Games\\TV\\", "C:\\TS2\\Other\\",
                                               "c:\\ts2\\broadcasts\\", "C:\\TS2\\Broadcasts",
                                               "E:\\New\\Channel\\Folder\\With\\A\\Long\\Name\\", "x\\"};
inline const char *const kSetFolders[] = {"C:/TS2/Broadcasts/", "C:\\TS2\\Broadcasts", "D:/Games/TV", "D:\\Games\\TV\\",
                                          "E:\\New\\Channel\\Folder\\With\\A\\Long\\Name", "x", "", "C:\\TS2\\Other/",
                                          "F:/Fresh/Channels/"};

inline uint32_t SetNorm(uint32_t w)
{
    if (gSetMgr && w >= P(gSetMgr) && w < P(gSetMgr) + nTSSG::cVideoBroadcastManager::kSize)
        return 0x0b000000u + (w - P(gSetMgr));
    const FakeSet *const fixed[] = {&gSetFramework, &gSetPersist, &gSetResources, &gSetCache, &gSetDirector, &gSetExtMap};
    auto in = [&](const FakeSet &f) { return w >= P(&f) && w < P(&f) + sizeof(FakeSet); };
    for (const FakeSet *f : fixed)
        if (in(*f)) return 0x0f000000u + (f->id << 8) + (w - P(f));
    for (const FakeSet *pool : {gSetSegments, gSetFiles, gSetFaces}) {
        const unsigned n = pool == gSetSegments ? kSetSegmentCount : kSetPool;
        for (unsigned i = 0; i < n; ++i)
            if (in(pool[i])) return 0x0f000000u + (pool[i].id << 8) + (w - P(&pool[i]));
    }
    return w;
}
inline uint32_t SetId(const void *p) { return SetNorm(P(p)); }
// A text logged: its length and hash.
inline void SetLogText(const char *text)
{
    const uint32_t n = uint32_t(std::strlen(text));
    Log(n), Log(TextHash(text, n));
}

inline uint32_t __fastcall SetQuery(FakeSet *self, void *, uint32_t riid, void **)
{
    Ev(kSetQuery, self->id, riid);
    return 0;
}
inline uint32_t __fastcall SetAddRef(FakeSet *self, void *)
{
    FakeSet *const counted = self->owner ? self->owner : self;
    Ev(kEvAddRef, self->id);
    return uint32_t(++counted->refs);
}
inline uint32_t __fastcall SetRelease(FakeSet *self, void *)
{
    FakeSet *const counted = self->owner ? self->owner : self;
    Ev(kEvRelease, self->id);
    return uint32_t(--counted->refs);
}

// The object Initialize 0x2ac040 asks the framework for (class 0x23cecba0), given when drawn (see Initialize's world).
inline FakeSet gInitHeld;
inline bool gInitHeldGiven;
constexpr uint32_t kInitHeldClass = 0x23cecba0;

// The framework's slot 5 (cGZFramework::GetSystemService 0x1428e2: the service's QueryInterface, counted, into out).
inline bool __fastcall SetGetSystemService(FakeSet *self, void *, uint32_t id, uint32_t iid, void **out)
{
    Ev(kSetService, self->id, id, iid);
    if (id == kInitHeldClass) {
        if (!gInitHeldGiven) return false;
        ++gInitHeld.refs;
        *out = &gInitHeld;
        return true;
    }
    if (id != nTSSG::cVideoBroadcastChannel::kPersistId || !gSetHasPersist) return false;
    ++gSetPersist.refs;
    *out = &gSetPersist;
    return true;
}
inline void *__fastcall SetResourceManager(FakeSet *self, void *)
{
    Ev(kSetResources, self->id);
    return &gSetResources;
}
inline uint32_t __fastcall SetAddSegment(FakeSet *self, void *, FakeSet *segment)
{
    Ev(kSetAddSegment, self->id, SetId(segment));
    SetAddRef(segment, nullptr);
    return NextAnswer(self->answers);
}
inline uint32_t __fastcall SetSegCount(FakeSet *self, void *)
{
    Ev(kSetSegCount, self->id, gSetSegmentsListed);
    return gSetSegmentsListed;
}
inline void *__fastcall SetSegAt(FakeSet *self, void *, uint32_t i)
{
    Ev(kSetSegAt, self->id, i);
    if (i >= gSetSegmentsListed || (gSetNullAt >> i & 1)) return nullptr;
    return &gSetSegments[i];
}
inline void *__fastcall SetCacheOf(FakeSet *self, void *)
{
    Ev(kSetCacheAsked, self->id);
    return &gSetCache;
}
inline void __fastcall SetGetPath(FakeSet *self, void *, cIGZString *out)
{
    const char *const path = kSetSegmentPaths[self->kind];
    Ev(kSetGetPath, self->id, self->kind);
    out->FromChar(path, uint32_t(std::strlen(path)));
}

// The director's slot 3: a new directory-files object (count 1) or none.
inline bool __fastcall SetGetClassObject(FakeSet *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    const bool miss = NextAnswer(gSetMisses);
    Ev(kSetClass, self->id, cls, iid);
    Log(miss), Log(SetId(*out));
    if (miss || gSetNextFiles >= kSetPool) return false;
    FakeSet &f = gSetFiles[gSetNextFiles++];
    f.refs = 1;
    *out = &f;
    return true;
}
inline bool __fastcall SetFilesQuery(FakeSet *self, void *, uint32_t riid, void **out)
{
    Ev(kSetFilesQuery, self->id, riid);
    if (riid != 0x656b8f0c) return false;
    ++self->refs;
    *out = self->face;
    return true;
}
inline void *__fastcall SetFilesExtMap(FakeSet *self, void *)
{
    Ev(kSetExtMap, self->id, gSetExtMapNull);
    return gSetExtMapNull ? nullptr : &gSetExtMap;
}
template <uint32_t Offset> void __fastcall SetFilesFlag(FakeSet *self, void *, uint32_t value)
{
    Ev(kSetFilesFlag, self->id, Offset, value & 0xff);
}
inline void __fastcall SetFilesConverter(FakeSet *self, void *, void *converter)
{
    Ev(kSetConverter, self->id, SetId(converter));
}
inline bool __fastcall SetAddExtension(FakeSet *self, void *, uint32_t type, const cIGZString *text)
{
    Ev(kSetAddExtension, self->id, type);
    SetLogText(text->ToChar());
    return true;
}
inline uint8_t __fastcall SetSetPath(FakeSet *self, void *, const cIGZString *path)
{
    Ev(kSetSetPath, self->id);
    SetLogText(path->ToChar());
    return 1;
}
inline void __fastcall SetSegCache(FakeSet *self, void *, FakeSet *cache)
{
    Ev(kSetSegCache, self->id, SetId(cache), SetId(self->cache));
    if (cache == self->cache) return;
    if (cache) SetAddRef(cache, nullptr);
    FakeSet *const old = static_cast<FakeSet *>(self->cache);
    self->cache = cache;
    if (old) SetRelease(old, nullptr);
}
inline bool __fastcall SetInit(FakeSet *self, void *)
{
    const bool r = NextAnswer(self->answers);
    Ev(kSetInit, self->id, r);
    return r;
}
inline bool __fastcall SetOpen(FakeSet *self, void *, uint32_t read, uint32_t write)
{
    const bool r = NextAnswer(self->answers);
    Ev(kSetOpen, self->id, read & 0xff, write & 0xff);
    Log(r);
    return r;
}

// DirectoryScan's constructor and destructor (0x1c48da, 0x1c49eb): the block cleared, the count drawn.
inline ::DirectoryScan *__fastcall SetScanNew(void *memory, void *, const cRZString *directory, bool scanNow,
                                              bool keepDotDot, bool keepDot)
{
    Ev(kSetScanNew, scanNow, keepDotDot, keepDot);
    SetLogText(directory->mString.c_str());
    std::memset(memory, 0, ::DirectoryScan::kSize);
    auto *const scan = static_cast<::DirectoryScan *>(memory);
    scan->mCount = gSetScanCount;
    return scan;
}
inline void __fastcall SetScanEnd(::DirectoryScan *self, void *) { Ev(kSetScanEnd, self->mCount); }

inline void *SetStandService() { return gSetFrameworkNull ? nullptr : &gSetFramework; }
inline void *SetStandDirector() { return &gSetDirector; }

inline void SetFill(void **table, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) table[i] = shape::CodeOf(&TabUnexpected);
    table[0] = shape::CodeOf(&SetQuery), table[1] = shape::CodeOf(&SetAddRef), table[2] = shape::CodeOf(&SetRelease);
}
inline void SetInitFake(FakeSet &f, void **table, uint32_t id, uint32_t answers = 0, uint32_t kind = 0)
{
    std::memset(&f, 0, sizeof f);
    f.vtbl = table, f.id = id, f.answers = answers, f.kind = kind;
}

// Each side's start: the log emptied, the tables filled, every fake rebuilt from the same draws.
inline void StartSettingsSide(std::mt19937 &draw)
{
    gEventCount = 0;
    std::memset(gEvents, 0, sizeof gEvents);
    std::memset(gSetCalls, 0, sizeof gSetCalls);
    gObj = nullptr;
    gLockReadable = false;
#define VB_SET_FILL(t) SetFill(t, unsigned(std::size(t)))
    VB_SET_FILL(gSetFrameworkTable), VB_SET_FILL(gSetPersistTable), VB_SET_FILL(gSetResourcesTable);
    VB_SET_FILL(gSetCacheTable), VB_SET_FILL(gSetDirectorTable), VB_SET_FILL(gSetExtMapTable);
    VB_SET_FILL(gSetSegmentTable), VB_SET_FILL(gSetFilesTable);
#undef VB_SET_FILL
    gSetFrameworkTable[5] = shape::CodeOf(&SetGetSystemService);
    gSetPersistTable[3] = shape::CodeOf(&SetResourceManager);
    gSetResourcesTable[27] = shape::CodeOf(&SetAddSegment);
    gSetResourcesTable[35] = shape::CodeOf(&SetSegCount);
    gSetResourcesTable[36] = shape::CodeOf(&SetSegAt);
    gSetResourcesTable[47] = shape::CodeOf(&SetCacheOf);
    gSetDirectorTable[3] = shape::CodeOf(&SetGetClassObject);
    gSetExtMapTable[3] = shape::CodeOf(&SetAddExtension);
    gSetSegmentTable[3] = shape::CodeOf(&SetInit);
    gSetSegmentTable[5] = shape::CodeOf(&SetOpen);
    gSetSegmentTable[11] = shape::CodeOf(&SetGetPath);
    gSetSegmentTable[12] = shape::CodeOf(&SetSetPath);
    gSetSegmentTable[17] = shape::CodeOf(&SetSegCache);
    gSetFilesTable[0] = shape::CodeOf(&SetFilesQuery);
    gSetFilesTable[12] = shape::CodeOf(&SetFilesExtMap);
    gSetFilesTable[16] = shape::CodeOf(&SetFilesFlag<0x7a>);
    gSetFilesTable[23] = shape::CodeOf(&SetFilesConverter);
    gSetFilesTable[28] = shape::CodeOf(&SetFilesFlag<0xb0>);
    gSetFilesTable[29] = shape::CodeOf(&SetFilesFlag<0xb1>);

    SetInitFake(gSetFramework, gSetFrameworkTable, 0x280);
    SetInitFake(gSetPersist, gSetPersistTable, 0x281);
    SetInitFake(gSetResources, gSetResourcesTable, 0x282, ChnAnswers(draw));
    SetInitFake(gSetCache, gSetCacheTable, 0x283);
    SetInitFake(gSetDirector, gSetDirectorTable, 0x284);
    SetInitFake(gSetExtMap, gSetExtMapTable, 0x285);
    for (unsigned i = 0; i < kSetSegmentCount; ++i)
        SetInitFake(gSetSegments[i], gSetSegmentTable, 0x290 + i, 0, draw() % std::size(kSetSegmentPaths));
    for (unsigned i = 0; i < kSetPool; ++i) {
        SetInitFake(gSetFiles[i], gSetFilesTable, 0x2a0 + i);
        // Init's and Open's answers: mostly yes.
        SetInitFake(gSetFaces[i], gSetSegmentTable, 0x2b0 + i, draw() % 4 ? ~0u : ChnAnswers(draw));
        gSetFiles[i].face = &gSetFaces[i], gSetFaces[i].owner = &gSetFiles[i];
        // A segment face's cache before SetSegmentCache: none, or (drawn) already the manager's.
        gSetFaces[i].cache = draw() % 5 == 0 ? &gSetCache : nullptr;
    }
    gSetNextFiles = 0;
    gSetSegmentsListed = draw() % 3 == 0 ? 0 : draw() % (kSetSegmentCount + 1);
    gSetNullAt = draw() % 3 == 0 ? draw() & draw() : 0;
    gSetMisses = draw() % 4 == 0 ? ~0u : 0;
    {
        const uint32_t r = draw() % 6;
        gSetScanCount = r < 1 ? 0 : r < 4 ? 1 + draw() % 3 : draw();
    }
    gSetFrameworkNull = draw() % 12 == 0;
    gSetHasPersist = draw() % 8 != 0;
    gSetExtMapNull = draw() % 8 == 0;
    gSetMgr = nullptr;
}

// The fakes' counts, the faces' caches and the events so far (then the log emptied).
inline void DumpSettingsFakes(Blob &b)
{
    const FakeSet *const fixed[] = {&gSetFramework, &gSetPersist, &gSetResources, &gSetCache, &gSetDirector, &gSetExtMap};
    for (const FakeSet *f : fixed) b.push_back(uint32_t(f->refs));
    for (const FakeSet &f : gSetSegments) b.push_back(uint32_t(f.refs));
    b.push_back(gSetNextFiles);
    for (unsigned i = 0; i < gSetNextFiles; ++i)
        b.push_back(uint32_t(gSetFiles[i].refs)), b.push_back(SetId(gSetFaces[i].cache));
    b.push_back(gEventCount);
    for (unsigned i = 0; i < gEventCount; ++i) b.push_back(gEvents[i]);
    gEventCount = 0;
}

// ---- lane 261124g: LoadBroadcastChannels 0x2aa5f0's world (tests/sg_video_broadcast_settings.cpp) ----
// Stood in on both sides, each logging its arguments (texts as length and hash):
//   - cRZIniFile's constructor 0x9c5d11 and destructor 0x9c5e5d (the reader's own tests cover them): the path logged,
//     the object marked so the other stand-ins can tell it is the one built.
//   - cRZIniFile::ForEachKey 0x9c5ef2 (slot 13): as the real one, callback(key, value, context) for each key=value of
//     the section in file order, the key and value cRZStrings; here the world's [Broadcasts] values (names with
//     spaces, tabs and upper case, repeated names) when the section is "Broadcasts", else nothing.
//   - cRZIniFile::GetString 0x9c679f (slot 6): as the real one, the section and key lowercased for the lookup; when
//     found the value assigned to out (a cRZString) and true, else out untouched and false.
//   - appinit::GetAppOptionList 0x1d0c60: as cTSAppCommonImpl's slot 5, the option's directories appended to the
//     std::list<std::string> through the allocator service (0..3 for the two movie options, none for any other).
//   - nTSSG::cVideoBroadcastManager::AddBroadcastFolder 0x2aa120 (tested on its own): the folder text and the flag's
//     low byte logged, the manager's +0x50/+0x51 as they are at the call, a drawn answer.
enum LoadEvent : uint32_t { kLoadIniNew = 0x300, kLoadIniEnd, kLoadForEach, kLoadGet, kLoadDirs, kLoadAdd };

struct LoadSection {
    const char *name;                       // lowercased, trimmed
    const char *isGames, *folder, *commercial; // null: no such key
    const char *file, *interval, *dontRestart; // likewise (ReadBroadcastSettings' keys; LoadBroadcastChannels' never)
};
constexpr unsigned kLoadMaxNames = 6, kLoadMaxSections = 6, kLoadMaxDirs = 3;
struct LoadWorld {
    const char *names[kLoadMaxNames]; // the [Broadcasts] values, in file order
    uint32_t nameCount;
    LoadSection sections[kLoadMaxSections];
    uint32_t sectionCount;
    const char *gameDirs[kLoadMaxDirs], *userDirs[kLoadMaxDirs];
    uint32_t gameCount, userCount;
    uint32_t addAnswers; // AddBroadcastFolder's answer per call in turn, rotated
};
inline LoadWorld gLoad;
inline const void *gLoadIni; // the ini the constructor stand-in built (null once destroyed)
constexpr uint32_t kLoadIniMark = 0x1a1f11e5;

inline const char *const kLoadNames[] = {"News", " Sports ", "\tMUSIC\t", "Games Channel", "news", "",
                                         "Comedy  Central", "a much longer channel name than fifteen"};
inline const char *const kLoadIsGames[] = {"1", "0", "0x1", " 1", "2", "01", "", "abc", "0X1"};
inline const char *const kLoadFolders[] = {"", "TV/News/", "tv\\sports", "Channels/Games/", "x",
                                           "Commercials/A/Long/Folder/Name/"};
inline const char *const kLoadDirTexts[] = {"C:\\TS2\\TSData\\Res\\Movies\\", "D:/Docs/EA Games/Movies/", "E:\\M\\",
                                        "C:\\EP\\Movies\\"};

inline void LoadText(const char *text, uint32_t length) { Log(length), Log(TextHash(text, length)); }
inline void LoadText(const cIGZString *s) { LoadText(s->Data(), s->Strlen()); }

inline cRZIniFile *__fastcall LoadIniNew(cRZIniFile *self, void *, const cIGZString *path)
{
    Ev(Event(kLoadIniNew), gLoadIni == nullptr);
    LoadText(path);
    std::memset(self, 0, sizeof(cRZIniFile));
    *reinterpret_cast<uint32_t *>(self) = kLoadIniMark;
    gLoadIni = self;
    return self;
}
inline void __fastcall LoadIniEnd(cRZIniFile *self, void *)
{
    Ev(Event(kLoadIniEnd), self == gLoadIni, *reinterpret_cast<uint32_t *>(self) == kLoadIniMark);
    *reinterpret_cast<uint32_t *>(self) = 0;
    gLoadIni = nullptr;
}
inline std::string LoadLower(const cIGZString *s)
{
    std::string text(s->Data(), s->Strlen());
    for (char &c : text) c = char(std::tolower(uint8_t(c)));
    return text;
}
inline bool __fastcall LoadForEach(cRZIniFile *self, void *, const cIGZString *section, cRZIniFile::KeyCallback callback,
                                   void *context)
{
    Ev(Event(kLoadForEach), self == gLoadIni, context != nullptr);
    LoadText(section);
    if (LoadLower(section) != "broadcasts") return false;
    for (uint32_t i = 0; i < gLoad.nameCount; ++i) {
        alignas(cRZString) uint8_t keyMemory[sizeof(cRZString)], valueMemory[sizeof(cRZString)];
        auto &key = *reinterpret_cast<cRZString *>(keyMemory);
        auto &value = *reinterpret_cast<cRZString *>(valueMemory);
        const char keyText[] = {'C', 'h', 'a', 'n', 'n', 'e', 'l', char('0' + i), 0};
        key.Construct(keyText);
        value.Construct(gLoad.names[i]);
        callback(key.AsInterface(), value.AsInterface(), context);
        value.Destruct();
        key.Destruct();
    }
    return true;
}
inline bool __fastcall LoadGet(cRZIniFile *self, void *, const cIGZString *section, const cIGZString *key,
                               cIGZString *out)
{
    Ev(Event(kLoadGet), self == gLoadIni);
    LoadText(section), LoadText(key), LoadText(out);
    const std::string s = LoadLower(section), k = LoadLower(key);
    for (uint32_t i = 0; i < gLoad.sectionCount; ++i) {
        const LoadSection &sec = gLoad.sections[i];
        if (s != sec.name) continue;
        const char *const value = k == "isgames"              ? sec.isGames
                                  : k == "folder"             ? sec.folder
                                  : k == "commercialfolder"   ? sec.commercial
                                  : k == "file"               ? sec.file
                                  : k == "commercialinterval" ? sec.interval
                                  : k == "dontrestart"        ? sec.dontRestart
                                                              : nullptr;
        if (!value) return false;
        reinterpret_cast<cRZString *>(out)->mString = value;
        return true;
    }
    return false;
}
using LoadDirList = std::list<GZString, GZServiceAllocator<GZString>>;
inline uint32_t __cdecl LoadDirectories(uint32_t option, uint32_t list, uint32_t c, uint32_t d, uint32_t e)
{
    auto *const dirs = reinterpret_cast<LoadDirList *>(uintptr_t(list));
    Ev(Event(kLoadDirs), option, c, d), Log(e), Log(uint32_t(dirs->size()));
    const bool game = option == nTSSG::cVideoBroadcastManager::kGameMoviesOption;
    const bool user = option == nTSSG::cVideoBroadcastManager::kUserMoviesOption;
    const uint32_t n = game ? gLoad.gameCount : user ? gLoad.userCount : 0;
    for (uint32_t i = 0; i < n; ++i) dirs->push_back(GZString(game ? gLoad.gameDirs[i] : gLoad.userDirs[i]));
    return 1;
}
inline bool __fastcall LoadAdd(void *self, void *, const cRZString *folder, uint32_t userData)
{
    const auto *const obj = static_cast<const uint8_t *>(self);
    Ev(Event(kLoadAdd), userData & 0xff, obj[0x50], obj[0x51]);
    LoadText(folder->mString.data(), uint32_t(folder->mString.size()));
    const bool answer = gLoad.addAnswers & 1;
    gLoad.addAnswers = gLoad.addAnswers >> 1 | gLoad.addAnswers << 31;
    return answer;
}

// A world from the draws: names (some sections missing, repeated or differing only in case and spaces), each
// section's keys, and the two options' directories.
inline LoadWorld MakeLoadWorld(std::mt19937 &rng)
{
    LoadWorld w{};
    w.nameCount = rng() % 5 == 0 ? 0 : 1 + rng() % kLoadMaxNames;
    for (uint32_t i = 0; i < w.nameCount; ++i) w.names[i] = kLoadNames[rng() % std::size(kLoadNames)];
    static const char *const kSectionNames[] = {"news", "sports", "music", "games channel", "", "comedy  central"};
    w.sectionCount = rng() % kLoadMaxSections + 1;
    for (uint32_t i = 0; i < w.sectionCount; ++i) {
        LoadSection &s = w.sections[i];
        s.name = kSectionNames[rng() % std::size(kSectionNames)];
        s.isGames = rng() % 3 == 0 ? nullptr : kLoadIsGames[rng() % std::size(kLoadIsGames)];
        s.folder = rng() % 4 == 0 ? nullptr : kLoadFolders[rng() % std::size(kLoadFolders)];
        s.commercial = rng() % 3 == 0 ? nullptr : kLoadFolders[rng() % std::size(kLoadFolders)];
    }
    w.gameCount = rng() % (kLoadMaxDirs + 1);
    w.userCount = rng() % (kLoadMaxDirs + 1);
    for (uint32_t i = 0; i < kLoadMaxDirs; ++i)
        w.gameDirs[i] = kLoadDirTexts[rng() % std::size(kLoadDirTexts)],
        w.userDirs[i] = kLoadDirTexts[rng() % std::size(kLoadDirTexts)];
    w.addAnswers = rng();
    return w;
}

// ---- lane 261124g: ReadBroadcastSettings 0x2acc80's world (tests/sg_video_broadcast_settings.cpp) ----
// The settings resource opened as a file (0x2abd30, run on both sides), each fake after its producer in the image:
//   - the resource manager's slot 34 FindSegmentWithKey (0x9b5260 as cGZPersistResourceManager's: the segment that
//     holds the key, counted into out, else false): gReadSegment or (drawn) none.
//   - the segment's slot 22 OpenRecord(key, out, mode) (cGZDBSegmentPackedFile's: the record counted into out); here
//     always given (the narrowing: a failed one leaves null, which the original then closes through).
//   - the record (gReadRecord): slot 0 QueryInterface for the serial record iid 0xc56b8f08 as cGZPersistDBSerialRecord's
//     (its serial face, counted with it; drawn rarely none), slot 6 Close logged.
//   - the director's slot 3 GetClassObject for cGZDBSerialRecordAsIGZFile 0x0a32c0da (a new wrapper, count 1) or
//     (drawn) none. The wrapper (gReadWrapper) as 0x9afcd0 / 0x1c04e0 / 0x9af990: slot 3 SetRecord counts the record
//     and lets the old one go, slot 5 AsFile its file face (gReadFile, +4, counted with the wrapper), the last Release
//     lets the record go.
//   - cRZIniFile's constructor on a file 0x9c5d85 (stood in on both sides: the image's and ours) logs the
//     file and marks the object as LoadIniNew does; LoadIniEnd, LoadForEach and LoadGet serve it.
//   - GetAppOptionText 0x1d0c00 for the user movies option: the drawn directory written into the cRZString, 1.
//   - EnsureDirectory 0x1c5031 (its own tests cover it): the path logged, 1.
//   - cVideoBroadcastChannel::Prepare 0x3bd610 (tested with the channel): the channel's fields logged, a drawn answer.
enum ReadEvent : uint32_t {
    kReadFind = 0x310, kReadOpenRecord, kReadRecordQuery, kReadClose, kReadClass, kReadSetRecord, kReadAsFile,
    kReadIniOnFile, kReadUserMovies, kReadEnsure, kReadPrepare, kReadResolve, kReadWrapperGone
};

struct ReadWorld {
    uint32_t findAnswers;    // FindSegmentWithKey: bit per call, 1 found
    uint32_t queryAnswers;   // the record's serial QueryInterface
    uint32_t classMisses;    // the director: 1 no wrapper
    uint32_t prepareAnswers; // Prepare, rotated
    const char *userMovies;
};
inline ReadWorld gRead;
inline FakeSet gReadSegment, gReadRecord, gReadSerial, gReadWrapper, gReadFile;
inline void *gReadSegmentTable[24], *gReadRecordTable[8], *gReadWrapperTable[6], *gReadFileTable[3];
inline FakeSet *gReadHeld; // the record the wrapper holds (SetRecord)
inline unsigned gReadCalls[kReadWrapperGone - kReadFind + 1];
inline void ReadEv(ReadEvent e, uint32_t who, uint32_t a = 0, uint32_t b = 0)
{
    ++gReadCalls[e - kReadFind];
    Ev(Event(e), who, a, b);
}
inline unsigned ReadCalls(ReadEvent e) { return gReadCalls[e - kReadFind]; }

inline const char *const kReadMovieDirs[] = {"C:\\Docs\\EA Games\\The Sims 2\\Movies\\", "D:\\M\\", "",
                                              "E:\\User Data\\Movies"};
inline const char *const kReadFiles[] = {"", "Games.avi", "C:\\TS2\\Movies\\Show One.AVI", "x", "c:\\a\\clip.bik",
                                         "D:/Games/UPPER.BIK", "E:\\a.b.c", "sub\\Name.Two.bik"};
inline const char *const kReadNumbers[] = {"3", "0", "1", "0x10", "abc", "", "4294967295", " 2", "0X1f"};

inline uint32_t ReadId(const void *p)
{
    const FakeSet *const fakes[] = {&gReadSegment, &gReadRecord, &gReadSerial, &gReadWrapper, &gReadFile};
    for (const FakeSet *f : fakes)
        if (P(p) >= P(f) && P(p) < P(f) + sizeof(FakeSet)) return 0x0f000000u + (f->id << 8) + (P(p) - P(f));
    return SetId(p);
}
inline void ReadLogKey(const cGZPersistResourceKey *key) { Log(key->type), Log(key->group), Log(key->instance), Log(key->resource); }

inline bool __fastcall ReadFind(FakeSet *self, void *, const cGZPersistResourceKey *key, void **out)
{
    const bool found = NextAnswer(gRead.findAnswers);
    ReadEv(kReadFind, self->id, ReadId(*out), found);
    ReadLogKey(key);
    if (!found) return false;
    ++gReadSegment.refs;
    *out = &gReadSegment;
    return true;
}
inline bool __fastcall ReadOpenRecord(FakeSet *self, void *, const cGZPersistResourceKey *key, void **out, uint32_t mode)
{
    ReadEv(kReadOpenRecord, self->id, ReadId(*out), mode);
    ReadLogKey(key);
    ++gReadRecord.refs;
    *out = &gReadRecord;
    return true;
}
inline bool __fastcall ReadRecordQuery(FakeSet *self, void *, uint32_t riid, void **out)
{
    const bool given = riid == 0xc56b8f08 && NextAnswer(gRead.queryAnswers);
    ReadEv(kReadRecordQuery, self->id, riid, ReadId(*out));
    if (!given) return false;
    ++gReadRecord.refs;
    *out = &gReadSerial;
    return true;
}
inline uint8_t __fastcall ReadClose(FakeSet *self, void *)
{
    ReadEv(kReadClose, self->id);
    return 1;
}
inline bool __fastcall ReadGetClassObject(FakeSet *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    const bool miss = NextAnswer(gRead.classMisses);
    ReadEv(kReadClass, self->id, cls, iid);
    Log(miss), Log(ReadId(*out));
    if (miss) return false;
    gReadWrapper.refs = 1;
    *out = &gReadWrapper;
    return true;
}
inline uint32_t __fastcall ReadWrapperRelease(FakeSet *self, void *)
{
    Ev(kEvRelease, self->id);
    if (--gReadWrapper.refs == 0 && gReadHeld) {
        ReadEv(kReadWrapperGone, ReadId(gReadHeld));
        FakeSet *const held = gReadHeld;
        gReadHeld = nullptr;
        SetRelease(held, nullptr);
    }
    return uint32_t(gReadWrapper.refs);
}
inline uint8_t __fastcall ReadSetRecord(FakeSet *self, void *, FakeSet *record)
{
    ReadEv(kReadSetRecord, self->id, ReadId(record), ReadId(gReadHeld));
    if (record) SetAddRef(record, nullptr);
    FakeSet *const old = gReadHeld;
    gReadHeld = record;
    if (old) SetRelease(old, nullptr);
    return 1;
}
inline void *__fastcall ReadAsFile(FakeSet *self, void *)
{
    ReadEv(kReadAsFile, self->id);
    return &gReadFile;
}
inline cRZIniFile *__fastcall ReadIniOnFile(cRZIniFile *self, void *, void *file)
{
    ReadEv(kReadIniOnFile, gLoadIni == nullptr, ReadId(file));
    std::memset(self, 0, sizeof(cRZIniFile));
    *reinterpret_cast<uint32_t *>(self) = kLoadIniMark;
    gLoadIni = self;
    return self;
}
inline uint32_t __cdecl ReadUserMovies(uint32_t option, uint32_t string, uint32_t c, uint32_t d, uint32_t e)
{
    auto *const out = reinterpret_cast<cRZString *>(uintptr_t(string));
    ReadEv(kReadUserMovies, option, c, d), Log(e);
    LoadText(out->mString.data(), uint32_t(out->mString.size()));
    out->mString.assign(gRead.userMovies);
    return 1;
}
// inifile::ResolvePathString 0x1c33df (tests/ini_file_paths.cpp) as cRZFileName's Init calls it (no base): an absolute
// path kept, any other completed against the current directory, here a fixed one (the real one asks the process, a
// trapped import).
inline bool __cdecl ReadResolve(cRZString *out, const cRZString *in, const cRZString *base)
{
    const std::string &s = in->mString;
    const bool absolute = s.size() >= 3 && std::isalpha(uint8_t(s[0])) && s[1] == ':' && (s[2] == '\\' || s[2] == '/');
    ReadEv(kReadResolve, base != nullptr, absolute);
    LoadText(s.data(), uint32_t(s.size()));
    out->mString = absolute ? s : "C:\\Current\\Dir\\" + s;
    return true;
}
inline uint8_t __cdecl ReadEnsure(cRZString *path)
{
    ReadEv(kReadEnsure, 0);
    LoadText(path->mString.data(), uint32_t(path->mString.size()));
    return 1;
}
inline bool __fastcall ReadPrepare(nTSSG::cVideoBroadcastChannel *self, void *)
{
    const auto *const b = reinterpret_cast<const uint8_t *>(self);
    const bool answer = NextAnswer(gRead.prepareAnswers);
    ReadEv(kReadPrepare, Word(b, 0x2c), b[0x31], Word(b, 0x34));
    Log(Word(b, 0x38)), Log(Word(b, 0x3c)), Log(Word(b, 0x40)), Log(Word(b, 0x44)), Log(Word(b, 0x64)), Log(b[0x94]);
    Log(Word(b, 4)); // its count: the reader's reference alone
    LoadText(self->mName.mString.AsInterface());
    Log(answer);
    return answer;
}

// Each side's start (after StartSettingsSide): the read fakes rebuilt, the director's and resource manager's slots
// pointed at them.
inline void StartReadSide(const ReadWorld &world)
{
    gRead = world;
    std::memset(gReadCalls, 0, sizeof gReadCalls);
    SetFill(gReadSegmentTable, unsigned(std::size(gReadSegmentTable)));
    SetFill(gReadRecordTable, unsigned(std::size(gReadRecordTable)));
    SetFill(gReadWrapperTable, unsigned(std::size(gReadWrapperTable)));
    SetFill(gReadFileTable, unsigned(std::size(gReadFileTable)));
    gReadSegmentTable[22] = shape::CodeOf(&ReadOpenRecord);
    gReadRecordTable[0] = shape::CodeOf(&ReadRecordQuery);
    gReadRecordTable[6] = shape::CodeOf(&ReadClose);
    gReadWrapperTable[2] = shape::CodeOf(&ReadWrapperRelease);
    gReadWrapperTable[3] = shape::CodeOf(&ReadSetRecord);
    gReadWrapperTable[5] = shape::CodeOf(&ReadAsFile);
    gReadFileTable[2] = shape::CodeOf(&ReadWrapperRelease);
    SetInitFake(gReadSegment, gReadSegmentTable, 0x2c0);
    SetInitFake(gReadRecord, gReadRecordTable, 0x2c1);
    SetInitFake(gReadSerial, gReadRecordTable, 0x2c2);
    SetInitFake(gReadWrapper, gReadWrapperTable, 0x2c3);
    SetInitFake(gReadFile, gReadFileTable, 0x2c4);
    gReadSerial.owner = &gReadRecord;
    gReadFile.owner = &gReadWrapper;
    gReadHeld = nullptr;
    gSetResourcesTable[34] = shape::CodeOf(&ReadFind);
    gSetDirectorTable[3] = shape::CodeOf(&ReadGetClassObject);
}
inline void DumpReadFakes(Blob &b)
{
    for (const FakeSet *f : {&gReadSegment, &gReadRecord, &gReadWrapper}) b.push_back(uint32_t(f->refs));
    b.push_back(ReadId(gReadHeld));
}

// The reader's world: LoadBroadcastChannels' (its draws first, unchanged) and each section's three further keys.
inline LoadWorld MakeReadWorld(std::mt19937 &rng, ReadWorld &read)
{
    LoadWorld w = MakeLoadWorld(rng);
    for (uint32_t i = 0; i < w.sectionCount; ++i) {
        LoadSection &s = w.sections[i];
        s.file = rng() % 4 == 0 ? nullptr : kReadFiles[rng() % std::size(kReadFiles)];
        s.interval = rng() % 3 == 0 ? nullptr : kReadNumbers[rng() % std::size(kReadNumbers)];
        s.dontRestart = rng() % 3 == 0 ? nullptr : kLoadIsGames[rng() % std::size(kLoadIsGames)];
    }
    read.findAnswers = rng() % 6 == 0 ? 0 : ~0u;
    read.queryAnswers = rng() % 8 == 0 ? 0 : ~0u;
    read.classMisses = rng() % 6 == 0 ? ~0u : 0;
    read.prepareAnswers = ChnAnswers(rng);
    read.userMovies = kReadMovieDirs[rng() % std::size(kReadMovieDirs)];
    return w;
}

// ---- lane 261124g: Initialize 0x2ac040's world (tests/sg_video_broadcast_settings.cpp) ----
// On top of the settings fakes above (framework, persist system, scan constructor and destructor), each stood in on
// both sides and modelled on its producer in the image:
//   - MessageIdSet::AddNotifications 0x1c0458 (the message server's subscribe for each id; the real one calls
//     through a null server here): the target and object logged, then the set's ids in order.
//   - appinit::GetAppOptionList 0x1d0c60 as cTSAppCommonImpl::GetOptionList 0xca5e80: the list emptied first, then the
//     option's directories appended through the allocator service (the user directory option and the game movies
//     option drawn, none for any other).
//   - cRZFile::PathExists 0x1c1242 and as2::DirectoryExists 0x1c4f94: the text logged, drawn answers.
//   - DirectoryScan::ListFiles 0x1c5bbd: as ListMatching, the bare names of the directory's files appended (drawn,
//     some .ini in other cases, some not), false when none match.
//   - cTSPersistSystem's slot 35 ListKeysOfType (0x1df880 / 0x1f5d10): the drawn keys of the type appended through the
//     allocator service, their count returned.
//   - LoadBroadcastChannels 0x2aa5f0 and ReadBroadcastSettings 0x2acc80 (tested on their own): `this` and the path text
//     or key logged.
//   - the path resolver 0x1c33df: ReadResolve above (a fixed current directory for the bare file names).
enum InitEvent : uint32_t {
    kInitWalk = 0x330, kInitDirs, kInitPathExists, kInitDirExists, kInitList, kInitKeys, kInitLoad, kInitRead,
    kInitEventEnd
};
inline unsigned gInitCalls[kInitEventEnd - kInitWalk];
inline void InitEv(InitEvent e, uint32_t who, uint32_t a = 0, uint32_t b = 0)
{
    ++gInitCalls[e - kInitWalk];
    Ev(Event(e), who, a, b);
}
inline unsigned InitCalls(InitEvent e) { return gInitCalls[e - kInitWalk]; }

constexpr unsigned kInitMaxFiles = 5, kInitMaxKeys = 4;
struct InitWorld {
    const char *userDirs[kLoadMaxDirs], *gameDirs[kLoadMaxDirs];
    uint32_t userCount, gameCount;
    uint32_t pathAnswers, dirAnswers, listAnswers; // rotated, one bit per call
    const char *files[kLoadMaxDirs][kInitMaxFiles]; // the names each listing finds, in turn
    uint32_t fileCount[kLoadMaxDirs];
    cGZPersistResourceKey keys[kInitMaxKeys];
    uint32_t keyCount;
};
inline InitWorld gInit;
inline unsigned gInitListings;   // ListFiles calls so far this side
inline unsigned gInitListed;     // names appended by the listings that answered true
inline unsigned gInitUserChecks; // PathExists on "...Broadcast.ini"
inline unsigned gInitUserLoads;  // LoadBroadcastChannels on "...Broadcast.ini"
inline unsigned gInitListFails;  // listings that answered false
inline FakeSet gInitOld;         // a held object an earlier Initialize left at +0x1c
inline void *gInitHeldTable[3], *gInitOldTable[3];

inline const char *const kInitDirTexts[] = {"C:\\TS2\\TSData\\Res\\Movies\\", "D:/Docs/EA Games/Movies/", "E:\\M\\",
                                            "C:\\EP\\Movies\\", "F:\\NoSlash"};
inline const char *const kInitFiles[] = {"Channels.ini", "NEWS.INI", "readme.txt", "a.ini.bak", "b.Ini", "noext",
                                         "Sports Channel.ini", "x.in"};

inline bool InitEndsWith(const std::string &s, const char *tail)
{
    const size_t n = std::strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}

inline void __fastcall InitWalk(void *self, void *, uint32_t target, void *object)
{
    InitEv(kInitWalk, SetId(self), SetNorm(target), P(object));
    const auto &ids = *static_cast<const std::set<uint32_t> *>(self);
    Log(uint32_t(ids.size()));
    for (const uint32_t id : ids) Log(id);
}
inline uint32_t __cdecl InitDirectories(uint32_t option, uint32_t list, uint32_t c, uint32_t d, uint32_t e)
{
    auto *const dirs = reinterpret_cast<LoadDirList *>(uintptr_t(list));
    InitEv(kInitDirs, option, c, d), Log(e), Log(uint32_t(dirs->size()));
    dirs->clear();
    const bool game = option == nTSSG::cVideoBroadcastManager::kGameMoviesOption, user = option == 0xade2e3ba;
    const uint32_t n = game ? gInit.gameCount : user ? gInit.userCount : 0;
    for (uint32_t i = 0; i < n; ++i) dirs->push_back(GZString(game ? gInit.gameDirs[i] : gInit.userDirs[i]));
    return 1;
}
inline bool __cdecl InitPathExists(const cIGZString *path)
{
    const std::string text(path->Data(), path->Strlen());
    const bool r = NextAnswer(gInit.pathAnswers);
    InitEv(kInitPathExists, r);
    LoadText(text.data(), uint32_t(text.size()));
    if (InitEndsWith(text, "Broadcast.ini")) ++gInitUserChecks;
    return r;
}
inline bool __cdecl InitDirExists(cRZString *path)
{
    const bool r = NextAnswer(gInit.dirAnswers);
    InitEv(kInitDirExists, r);
    LoadText(path->mString.data(), uint32_t(path->mString.size()));
    return r;
}
inline bool __fastcall InitListFiles(::DirectoryScan *self, void *, dscan::PathList *out)
{
    const unsigned k = gInitListings++ % kLoadMaxDirs;
    const bool r = NextAnswer(gInit.listAnswers) && gInit.fileCount[k] != 0;
    InitEv(kInitList, self->mCount, uint32_t(out->size()), r);
    if (!r) return ++gInitListFails, false;
    for (uint32_t i = 0; i < gInit.fileCount[k]; ++i) {
        alignas(cRZString) uint8_t memory[sizeof(cRZString)];
        auto &name = *reinterpret_cast<cRZString *>(memory);
        name.Construct(gInit.files[k][i]);
        out->emplace_back(name);
        name.Destruct();
    }
    gInitListed += gInit.fileCount[k];
    return true;
}
inline uint32_t __fastcall InitListKeys(FakeSet *self, void *, DirKeyVector *out, uint32_t type)
{
    InitEv(kInitKeys, self->id, type, uint32_t(out->size()));
    for (uint32_t i = 0; i < gInit.keyCount; ++i) out->push_back(gInit.keys[i]);
    return gInit.keyCount;
}
inline void __fastcall InitLoad(void *self, void *, const cRZString *path)
{
    InitEv(kInitLoad, SetId(self));
    LoadText(path->mString.data(), uint32_t(path->mString.size()));
    if (InitEndsWith(path->mString, "Broadcast.ini")) ++gInitUserLoads;
}
inline void __fastcall InitRead(void *self, void *, const cGZPersistResourceKey *key)
{
    InitEv(kInitRead, SetId(self), key->type, key->group);
    Log(key->instance), Log(key->resource);
}

// A world from the draws.
inline InitWorld MakeInitWorld(std::mt19937 &rng)
{
    InitWorld w{};
    w.userCount = rng() % (kLoadMaxDirs + 1);
    w.gameCount = rng() % (kLoadMaxDirs + 1);
    for (uint32_t i = 0; i < kLoadMaxDirs; ++i) {
        w.userDirs[i] = kInitDirTexts[rng() % std::size(kInitDirTexts)];
        w.gameDirs[i] = kInitDirTexts[rng() % std::size(kInitDirTexts)];
        w.fileCount[i] = rng() % (kInitMaxFiles + 1);
        for (uint32_t k = 0; k < kInitMaxFiles; ++k) w.files[i][k] = kInitFiles[rng() % std::size(kInitFiles)];
    }
    w.pathAnswers = rng(), w.dirAnswers = rng() % 5 == 0 ? 0 : rng() | rng(), w.listAnswers = rng() | rng();
    w.keyCount = rng() % (kInitMaxKeys + 1);
    for (uint32_t i = 0; i < w.keyCount; ++i) w.keys[i] = {0xce8b45b7u, rng(), rng(), rng()};
    return w;
}

// Each side's start (after StartSettingsSide): the world copied, the counts emptied, the persist system's slot 35 and
// the held objects rebuilt.
inline void StartInitSide(const InitWorld &world, bool heldGiven)
{
    gInit = world;
    gInitListings = gInitListed = gInitUserChecks = gInitUserLoads = gInitListFails = 0;
    std::memset(gInitCalls, 0, sizeof gInitCalls);
    gSetPersistTable[35] = shape::CodeOf(&InitListKeys);
    SetFill(gInitHeldTable, 3), SetFill(gInitOldTable, 3);
    SetInitFake(gInitHeld, gInitHeldTable, 0x2c0);
    SetInitFake(gInitOld, gInitOldTable, 0x2c1);
    gInitHeldGiven = heldGiven;
}
inline void DumpInitFakes(Blob &b) { b.push_back(uint32_t(gInitHeld.refs)), b.push_back(uint32_t(gInitOld.refs)); }

} // namespace vbfx
