// Differential tests for nTSSG::cChannelFunction (src/sg/nTSSGChannelFunction.{h,cpp}, lane 261124t): the clock hands
// and turning platforms. Fixture: tests/anim_channels_fixture.h (operator new and the deletes recorded).
//
// The object is gBuf (0x80 bytes, seeded with garbage). Its vbptr (+4) is the image's vbtable for the most-derived
// constructor, else a test vbtable: for the lifetime tests with the two faces at distinct 8-byte slots of the buffer
// from +0x3c (TestLayout), for the face bodies with words 1, 2 and 3 at the fakes kUnk, kFace and kPart (FakeLayout), so
// what the bodies hand out logs as those.
//
// The fakes count their calls (Tick): the call numbered gThrowAt throws an int (Init and Update; the destructors never
// throw, as in the game: tests/anim_channels_hair_channel.cpp's note).
//   kOwner     slot 21 (the base's Init: logs the watched fields), 52 (the "platform_rot" object: value[0]), 54 (value[4]
//              bit n on its n-th call: k54 or null), 62 (Detach's index, value[3]; logs the face's vtable word and the
//              watched fields) and 22 (the index's removal);
//   kArg       the Init argument, a face over kArgU (fwfx::VirtualBaseFace): kArgU's QueryInterface answers value[0]
//              (al; high bits garbage), writing value[1] (kShared) to the out when al is set, else value[2] when that is
//              not 0 (a failed query's garbage); its AddRef / Release count;
//   kShared    the shared half's nTSSG face over kSharedU: slot 1 (Kind) answers value[1];
//   kPlatform  slot 53 copies gXform (7 floats) to the out and answers the out, or gXformAlt when value[0] is set;
//   k54 / k14  k54's slot 14 answers k14 or null by value[4] bit n on its n-th call; k14's slot 11 the time (value[0]);
//   kSingleton the cached singleton (game cell 0x10cc288): slot 3 answers value[0], the clock or null;
//   kClock     slot 15 answers value[0] (the hand's word: its low 16 bits read, signed);
//   kLink      the link: slot 4 answers gQuat (the rotation's object, +0xc8 the quaternion), value[2] (+0x14) the link
//              face (over kLinkUnk; Detach drops it through the image's 0xa26750 on both sides) or null, value[3] (+0x18)
//              the speed's source or null;
//   kSource    slot 12 answers value[0], kSpeed or null; kSpeed's slots 44 and 49 answer the floats value[4], value[5].
//
// Our side calls the hook rows' adapters (the face as `this`) and our compiler's constructor; a dumped word that is one
// of our compiler's tables is recorded as the image's table of the same face. AnimChannels_NtsFunction_Slots runs the
// tests again with our side calling through our compiler's own tables, and checks the slots the image folds with the
// base's bodies.
#include "anim_channels_fixture.h"
#include "anim_channels_function_tables.h"
#include "anim_channels_nts_function_tables.h"
#include "code_patch.h"
#include "rz/RZMemory.h"
#include "sg/nTSSGChannelFunction.h"

#include <utility>

namespace {

using namespace anfx;
using Function = nTSSG::cChannelFunction;
using FA = nTSSG::cChannelFunctionAdapters;

enum : unsigned {
    kOwner = 0, kArg, kArgU, kShared, kSharedU, kPlatform, k54, k14, kSingleton, kClock, kLink, kLinkFace, kLinkUnk,
    kSource, kSpeed, kUnk, kFace, kPart, kCount
};

alignas(16) uint8_t gBuf[0x80];
alignas(16) uint8_t gQuat[0x100];
alignas(16) uint8_t gArena[0x800];
float gXform[7], gXformAlt[7];
constexpr uint32_t kBufTag = 0x0c000000, kQuatTag = 0x0b000000;
constexpr uint32_t kNoTime = 0x80000100;
constexpr uint32_t kElementSize = 0xffc7d0, kBlockSize = 0xffc7d4, kBlocks = 0xffc7d8, kFree = 0xffc7dc;
constexpr uint32_t kSingletonCell = 0x10cc288, kPlatformRate = 0xffc4f4;
constexpr uint32_t kNtsIid = 0x2c35154a;

uint32_t &Global(uint32_t rva) { return *GameAddress<uint32_t>(rva); }
void *Fake(unsigned f) { return &F(f); }

// The pool's globals, the singleton's cell and the platforms' rate, saved and restored around a test.
struct Globals {
    static constexpr uint32_t kRvas[6] = {kElementSize, kBlockSize, kBlocks, kFree, kSingletonCell, kPlatformRate};
    uint32_t saved[6];
    Globals()
    {
        for (int i = 0; i < 6; ++i) saved[i] = Global(kRvas[i]);
    }
    ~Globals()
    {
        for (int i = 0; i < 6; ++i) Global(kRvas[i]) = saved[i];
    }
};

// Our compiler's tables as the image's: this class's, then cChannelFunction's (left by our base destructor).
uint32_t MapWord(uint32_t w) { return nts_function_tables::OwnWord(w, chfnfx::MapWord(w)); }
void MappedWords(Blob &b, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        b.push_back(MapWord(w));
    }
}
// The hook row's adapter, or in the slots test the slot of our compiler's table.
void *Ours(void *adapter, uint32_t tableRva, unsigned slot)
{
    return chfnfx::gOwnTables ? nts_function_tables::OwnSlot(tableRva, slot) : adapter;
}

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// ---- the counting, throwing fakes ----
unsigned gCalls = 0, gThrowAt = 0;
void Tick()
{
    if (++gCalls == gThrowAt) throw 1;
}
template <unsigned V> uint32_t Value(svcfx::Obj *self, uint32_t *)
{
    Tick();
    return self->value[V];
}
uint32_t Up(svcfx::Obj *self, uint32_t *)
{
    Tick();
    return uint32_t(++self->refs);
}
uint32_t Down(svcfx::Obj *self, uint32_t *)
{
    Tick();
    return uint32_t(--self->refs);
}
// The object's fields as they stand at a call (+0x10..+0x34), so the order of the body's stores and calls shows (raw:
// the object and the fakes sit at the same addresses on both sides).
const uint8_t *gWatched = nullptr;
void LogWatched(uint32_t tag)
{
    svcfx::gEv.push_back(tag);
    for (uint32_t off = 0x10; off <= 0x34; off += 4) {
        uint32_t w;
        std::memcpy(&w, gWatched + off, 4);
        svcfx::gEv.push_back(w);
    }
}
uint32_t OwnerRegister(svcfx::Obj *self, uint32_t *)
{
    LogWatched(0x21f0);
    Tick();
    return self->value[5];
}
uint32_t OwnerIndex(svcfx::Obj *self, uint32_t *args)
{
    svcfx::gEv.push_back(0x62f0);
    svcfx::gEv.push_back(MapWord(*reinterpret_cast<const uint32_t *>(uintptr_t(args[0]))));
    LogWatched(0x62f1);
    return self->value[3];
}
// Slot 54 of the owner, 14 of k54: `target` or null by value[4] bit n on the n-th call.
template <unsigned Target> uint32_t Sequence(svcfx::Obj *self, uint32_t *)
{
    Tick();
    const uint32_t n = self->value[7]++;
    return self->value[4] >> (n & 31) & 1 ? P(Fake(Target)) : 0;
}
uint32_t ArgQuery(svcfx::Obj *self, uint32_t *args)
{
    LogWatched(0x00f0);
    Tick();
    void *const out = reinterpret_cast<void *>(uintptr_t(args[1]));
    if (self->value[0] & 0xff) Put(out, self->value[1]);
    else if (self->value[2]) Put(out, self->value[2]);
    return self->value[0];
}
uint32_t PlatformTransform(svcfx::Obj *self, uint32_t *args)
{
    Tick();
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), gXform, sizeof(gXform));
    return self->value[0] ? P(gXformAlt) : args[0];
}
uint32_t LinkSlot6(svcfx::Obj *self, uint32_t *)
{
    LogWatched(0x06f0);
    return self->value[0];
}
float __fastcall SpeedA(svcfx::Obj *self, void *)
{
    Tick();
    svcfx::gEv.push_back(0x44f0);
    return Float(self->value[4]);
}
float __fastcall SpeedB(svcfx::Obj *self, void *)
{
    Tick();
    svcfx::gEv.push_back(0x49f0);
    return Float(self->value[5]);
}

// What one case gives the fakes.
struct World {
    bool argument;     // Init's argument given
    uint32_t query;    // kArgU's answer (al), and garbage written on a failure
    uint32_t junk;
    uint32_t kind;
    bool clock;        // the singleton's slot 3 answers the clock
    uint32_t hand;     // the clock's slot 15
    bool platform;
    bool altTransform; // slot 53 answers gXformAlt instead of the out
    uint32_t mask54, mask14;
    uint32_t time;     // k14's slot 11
    unsigned owner;    // 0 none, 1 index -1, 2 an index
    uint32_t index;
    unsigned link;     // 0 none, 1 without a face, 2 with one
    bool source, speed;
    uint32_t speedA, speedB;
    uint32_t rate;
    unsigned throwAt;
};
float SomeComponent(std::mt19937 &rng) { return rng() % 10 ? float(int32_t(rng() % 2001) - 1000) / 1000.0f : SomeFloat(rng); }
World DrawWorld(std::mt19937 &rng)
{
    World w{};
    w.argument = rng() % 8 != 0;
    w.query = rng() % 4 ? (rng() & ~0xffu) | (1 + rng() % 0xff) : rng() & ~0xffu;
    w.junk = rng() % 2 ? rng() : 0;
    const unsigned pick = rng() % 9;
    w.kind = pick < 8 ? pick / 2 : rng() % 2 ? 4 + rng() % 8 : rng();
    w.clock = rng() % 4 != 0;
    w.hand = rng() % 2 ? rng() % 60 : rng() % 4 ? rng() % 24 + (rng() & 0xffff0000u) : rng();
    w.platform = rng() % 5 != 0;
    w.altTransform = rng() % 3 == 0;
    // The game's owners answer the same object each time (a null answer later on would be called through on both sides).
    w.mask54 = rng() % 4 ? 7 : 0;
    w.mask14 = rng() % 4 ? 3 : 0;
    w.time = rng() % 5 == 0 ? kNoTime : rng() % 2 ? rng() % 100000 : rng();
    w.owner = rng() % 3;
    w.index = rng() % 4 ? rng() % 16 : rng();
    if (w.index == 0xffffffffu) w.index = 0;
    w.link = rng() % 6 == 0 ? 0 : 1 + rng() % 2;
    w.source = rng() % 4 != 0;
    w.speed = rng() % 4 != 0;
    w.speedA = Bits(rng() % 4 ? float(rng() % 400) / 100.0f : SomeFloat(rng));
    w.speedB = Bits(rng() % 4 ? float(rng() % 400) / 100.0f : SomeFloat(rng));
    w.rate = Bits(rng() % 4 ? 0.00078539824f : SomeFloat(rng));
    w.throwAt = rng() % 4 == 0 ? 1 + rng() % 10 : 0;
    for (float &f : gXform) f = SomeComponent(rng);
    for (float &f : gXformAlt) f = SomeComponent(rng);
    return w;
}

// The fakes (after StartSide) and the globals.
void SetupFakes(std::mt19937 &fill, const World &w)
{
    gCalls = 0;
    gThrowAt = w.throwAt;
    gWatched = gBuf;
    svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
    svcfx::AddRange(gQuat, sizeof(gQuat), kQuatTag);
    FillBuffer(fill, gQuat, sizeof(gQuat));
    svcfx::Obj &owner = F(kOwner);
    owner.Set(21, "p", 0u, &OwnerRegister);
    owner.value[5] = fill();
    owner.Set(52, "d", 0u, &Value<0>);
    owner.value[0] = w.platform ? P(Fake(kPlatform)) : 0;
    owner.Set(54, "", 0u, &Sequence<k54>);
    owner.value[4] = w.mask54;
    owner.Set(62, "p", 0u, &OwnerIndex);
    owner.value[3] = w.owner == 1 ? 0xffffffffu : w.index;
    owner.Set(22, "d", fill());
    fwfx::VirtualBaseFace(kArg, kArgU);
    F(kArgU).Set(0, "dp", 0u, &ArgQuery);
    F(kArgU).value[0] = w.query;
    F(kArgU).value[1] = P(Fake(kShared));
    F(kArgU).value[2] = w.junk;
    fwfx::VirtualBaseFace(kShared, kSharedU);
    F(kShared).Set(1, "", 0u, &Value<1>);
    F(kShared).value[1] = w.kind;
    for (unsigned f : {kArgU, kSharedU, kUnk}) {
        F(f).Set(1, "", 0u, &Up);
        F(f).Set(2, "", 0u, &Down);
    }
    F(kPlatform).Set(53, "p", 0u, &PlatformTransform);
    F(kPlatform).value[0] = w.altTransform;
    F(k54).Set(14, "", 0u, &Sequence<k14>);
    F(k54).value[4] = w.mask14;
    F(k14).Set(11, "", 0u, &Value<0>);
    F(k14).value[0] = w.time;
    F(kSingleton).Set(3, "", 0u, &Value<0>);
    F(kSingleton).value[0] = w.clock ? P(Fake(kClock)) : 0;
    Global(kSingletonCell) = P(Fake(kSingleton));
    F(kClock).Set(15, "d", 0u, &Value<0>);
    F(kClock).value[0] = w.hand;
    F(kLink).Set(4, "", 0u, &Value<6>);
    F(kLink).value[6] = P(gQuat);
    F(kLink).value[2] = w.link == 2 ? P(Fake(kLinkFace)) : 0; // +0x14
    F(kLink).value[3] = w.source ? P(Fake(kSource)) : 0;      // +0x18
    fwfx::VirtualBaseFace(kLinkFace, kLinkUnk);
    F(kLinkFace).Set(6, "p", 0u, &LinkSlot6);
    F(kLinkFace).value[0] = fill();
    F(kSource).Set(12, "", 0u, &Value<0>);
    F(kSource).value[0] = w.speed ? P(Fake(kSpeed)) : 0;
    F(kSpeed).value[4] = w.speedA;
    F(kSpeed).value[5] = w.speedB;
    F(kSpeed).table[44] = reinterpret_cast<void *>(&SpeedA); // float answers: straight in the table
    F(kSpeed).table[49] = reinterpret_cast<void *>(&SpeedB);
    Global(kPlatformRate) = w.rate;
}

void Outcome(Blob &b, const uint8_t *obj, size_t bytes)
{
    MappedWords(b, obj, bytes);
    Words(b, gQuat, sizeof(gQuat));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    for (unsigned f = 0; f < kCount; ++f) b.push_back(uint32_t(F(f).refs));
    b.push_back(gCalls);
}

// ---- layouts ----
int32_t gVbt[4];
// Words 1 and 2 at distinct 8-byte slots from +0x38 (a face at +4 + word, its vtordisp at + word), word 3 anywhere.
void TestLayout(std::mt19937 &rng)
{
    gVbt[0] = -4;
    gVbt[1] = int32_t((7 + rng() % 8) * 8);
    do gVbt[2] = int32_t((7 + rng() % 8) * 8);
    while (gVbt[2] == gVbt[1]);
    gVbt[3] = int32_t((2 + rng() % 0x1c) * 4);
}
void FakeLayout()
{
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(Fake(kUnk)) - P(gBuf + 4));
    gVbt[2] = int32_t(P(Fake(kFace)) - P(gBuf + 4));
    gVbt[3] = int32_t(P(Fake(kPart)) - P(gBuf + 4));
    PutP(gBuf + 4, gVbt);
}

// The fields Detach, the destructors and Update read: the owner (+0x10), the link (+0x18), the shared face, the clock and
// the speed source (+0x1c..+0x24; Update's own draws).
void PutFields(const World &w, std::mt19937 &rng)
{
    PutP(gBuf + 0x10, w.owner ? Fake(kOwner) : nullptr);
    PutP(gBuf + 0x18, w.link ? Fake(kLink) : nullptr);
    PutP(gBuf + 0x1c, rng() % 3 ? Fake(kShared) : nullptr);
    PutP(gBuf + 0x20, rng() % 2 ? Fake(kClock) : nullptr);
    PutP(gBuf + 0x24, rng() % 2 ? Fake(kSpeed) : nullptr);
}

// ---- the lifetime ----
void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x2bc630),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&nTSSG::AN_nTSSG_cChannelFunction_Constructor))};
    Scope scope;
    static const char *const names[] = {"most-derived", "base"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flag = rng() % 2 ? 1 + rng() % 0x7fffffff : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill);
            if (!flag) PutP(gBuf + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf, flag); })));
            b.push_back(P(result) - P(gBuf));
            MappedWords(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(flag ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// Destruct and the deleting destructor (flag 1 pools the object unless flag 4 is set too) on gBuf: every owner and link
// case. In the slots test our side is primary slot 0 of our compiler's table (flag 2 an array delete, flag 4 unknown to
// it): flags 0 and 1 only.
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    void *const ours = deleting ? Ours(reinterpret_cast<void *>(&FA::DeletingDestructor), 0xdb5064, 0)
                                : reinterpret_cast<void *>(&FA::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0x2bc800 : 0x2bc710), reinterpret_cast<Fn>(ours)};
    Scope scope;
    Globals globals;
    static const char *const names[] = {"pooled", "kept", "no owner", "owner, no index", "owner, index", "no link",
                                        "link, no face", "link, face"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        uint32_t flags = deleting ? rng() % 3 ? rng() % 8 : rng() : 0;
        if (chfnfx::gOwnTables) flags &= 1;
        World w = DrawWorld(rng);
        w.throwAt = 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill);
            PutP(gBuf + 4, gVbt);
            SetupFakes(fill, w);
            PutFields(w, fill);
            Global(kFree) = fill() % 2 ? fill() : 0;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](gBuf, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(gBuf);
            })));
            b.push_back(P(result) - P(gBuf));
            b.push_back(Global(kFree) == P(gBuf) ? 1 : Global(kFree));
            Outcome(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(deleting && (flags & 1) && !(flags & 4) ? 0 : 1);
        if (!deleting) paths.Hit(0);
        paths.Hit(2 + w.owner);
        paths.Hit(5 + w.link);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], deleting ? "deleting" : "destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "deleting" : "destruct");
}

// ---- the pool: PoolAlloc (popped or refilled), PoolFree, Create ----
void *__cdecl ArenaMalloc(uint32_t bytes)
{
    Ev(evMalloc), Ev(bytes);
    return gArena + 0x100;
}
void PoolSetup(std::mt19937 &rng, bool refill, uint32_t element)
{
    FillBuffer(rng, gArena, sizeof(gArena));
    const unsigned pick = rng() % 4;
    const uint32_t count = pick == 0 ? 0 : pick == 1 ? 1 : 2 + rng() % 7;
    Global(kElementSize) = element;
    Global(kBlockSize) = count * element + (rng() % 2 ? rng() % element : 0);
    Global(kBlocks) = rng();
    Global(kFree) = refill ? 0 : P(gArena + 0x40 + rng() % 0x20 * 4);
}
void Pool(Blob &b)
{
    for (uint32_t rva : {kElementSize, kBlockSize, kBlocks, kFree}) b.push_back(Global(rva));
    MappedWords(b, gArena, sizeof(gArena));
}

void TestPoolAlloc(difftest::Context &ctx)
{
    using Fn = void *(__cdecl *)(uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x2bc760), &Function::PoolAlloc};
    Scope scope;
    Globals globals;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"popped", "refilled", "one element", "no element"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const bool refill = rng() % 2;
        const uint32_t element = rng() % 3 ? 4 + rng() % 0x2c * 4 : Function::kSize;
        uint32_t count = 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 1);
            StartSide();
            PoolSetup(fill, refill, element);
            count = Global(kBlockSize) / element;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](rng()); })));
            b.push_back(P(result));
            Pool(b);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(refill ? 1 : 0);
        if (refill) paths.Hit(count == 1 ? 2 : count == 0 ? 3 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "pool alloc", seed)) return;
    }
    paths.Check(ctx, "pool alloc");
}

void TestPoolFree(difftest::Context &ctx)
{
    using Fn = void(__cdecl *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x2bc7e0), &Function::PoolFree};
    Scope scope;
    Globals globals;
    static const char *const names[] = {"block", "null"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool null = rng() % 3 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 2);
            StartSide();
            PoolSetup(fill, false, Function::kSize);
            Global(kFree) = fill() % 3 ? fill() : 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](null ? nullptr : gArena + 0x20 + seed % 0x100); })));
            Pool(b);
            EndSide(b);
        }
        paths.Hit(null ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "pool free", seed)) return;
    }
    paths.Check(ctx, "pool free");
}

void TestCreate(difftest::Context &ctx)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x2bcb10), reinterpret_cast<Fn>(&Function::Create)};
    Scope scope;
    Globals globals;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"popped", "refilled"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool refill = rng() % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 5);
            StartSide();
            PoolSetup(fill, refill, Function::kSize);
            if (Global(kBlockSize) < Function::kSize) Global(kBlockSize) = Function::kSize;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](); })));
            b.push_back(P(result));
            Pool(b);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(refill ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
}

// ---- QueryInterface: the cIGZUnknown face at gBuf + 0x3c ----
void *gQiOut;
uint32_t QiAddRef(svcfx::Obj *self, uint32_t *)
{
    svcfx::gEv.push_back(0x01f0);
    svcfx::gEv.push_back(svcfx::NormOut(P(gQiOut)));
    return uint32_t(++self->refs);
}
void TestQueryInterface(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0x2bccf0),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&FA::QueryInterface), 0xdb506c, 0))};
    Scope scope;
    static const char *const names[] = {"no out", "unknown", "function", "nTSSG", "other"};
    Paths<std::size(names)> paths{names};
    constexpr uint32_t kIids[] = {1, 0x4c1e66e9, kNtsIid};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const bool noOut = rng() % 8 == 0;
        const unsigned pick = rng() % 4;
        uint32_t riid = pick < 3 ? kIids[pick] : rng() % 2 ? rng() : kIids[rng() % 3] ^ 1u << rng() % 32;
        if (pick == 3 && (riid == kIids[0] || riid == kIids[1] || riid == kIids[2])) riid = 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 11);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout();
            // Our compiler's slot is a vtordisp thunk that reads the word before the face: in the slots test it is 0
            // (as the constructor leaves it) on both sides.
            if (chfnfx::gOwnTables) Put(gBuf + 0x38, 0u);
            F(kUnk).Set(1, "", 0u, &QiAddRef);
            gQiOut = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x3c, riid, noOut ? nullptr : &gQiOut); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(gQiOut)));
            MappedWords(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned f : {kUnk, kFace, kPart}) b.push_back(uint32_t(F(f).refs));
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : 1 + pick);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// ---- Init / Detach / Update: the function face at gBuf + 0x44 ----
void TestInit(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x2bcb90),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&FA::Init), 0xdb507c, 0))};
    Scope scope;
    Globals globals;
    static const char *const names[] = {"no argument", "query failed", "kind 0", "kind 1", "kind 2", "kind 3",
                                        "other kind", "no clock", "clock", "no platform", "no slot 54 object",
                                        "no slot 14 object", "platform ready", "thrown"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed);
        const World w = DrawWorld(rng);
        Blob outcome[2];
        int threw = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 5);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout();
            if (chfnfx::gOwnTables) Put(gBuf + 0x40, 0u); // the function face's vtordisp (QueryInterface's note)
            SetupFakes(fill, w);
            uint32_t result = 0;
            Blob &b = outcome[side];
            const int how = Ended([&] { result = fns[side](gBuf + 0x44, Fake(kOwner), w.argument ? Fake(kArg) : nullptr); });
            if (!side) threw = how;
            b.push_back(uint32_t(how));
            b.push_back(how ? 0 : result & 0xff);
            Outcome(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        if (threw) paths.Hit(13);
        else if (!w.argument) paths.Hit(0);
        else if (!(w.query & 0xff)) paths.Hit(1);
        else {
            paths.Hit(w.kind < 4 ? 2 + w.kind : 6);
            if (w.kind < 2) paths.Hit(w.clock ? 8 : 7);
            else if (w.kind < 4) {
                if (!w.platform) paths.Hit(9);
                else if ((w.mask54 & 3) != 3) paths.Hit(10);
                else if ((w.mask14 & 3) != 3) paths.Hit(11);
                else paths.Hit(12);
            }
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "init", seed)) return;
    }
    paths.Check(ctx, "init");
}

void TestDetach(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x2bcd70),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&FA::Detach), 0xdb507c, 1))};
    Scope scope;
    Globals globals;
    static const char *const names[] = {"no owner", "owner, no index", "owner, index", "no link", "link, no face",
                                        "link, face"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        World w = DrawWorld(rng);
        w.throwAt = 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 7);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout();
            if (chfnfx::gOwnTables) Put(gBuf + 0x40, 0u);
            SetupFakes(fill, w);
            PutFields(w, fill);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x44); })));
            Outcome(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(w.owner);
        paths.Hit(3 + w.link);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "detach", seed)) return;
    }
    paths.Check(ctx, "detach");
}

// Update: the time and first-update flag drawn (steps under 1 ms, negative, wrapping), the link, the shared face, the
// clock and the speed source present or not; the platform's angles any floats.
void TestUpdate(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x2bc850),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&FA::Update), 0xdb507c, 2))};
    Scope scope;
    Globals globals;
    static const char *const names[] = {"skipped", "no link", "no shared", "minutes", "hours", "no clock", "turn down",
                                        "turn up", "no time", "source asked", "source held", "no source", "other kind",
                                        "thrown", "one tick run"};
    Paths<std::size(names)> paths{names};
    // 6400 seeds (lane 261124t, from 2400): the clock hands' angles (kinds 0 and 1) drawn often enough to separate the
    // sine's precision.
    for (uint32_t seed = 0; seed < 6400; ++seed) {
        std::mt19937 rng(seed);
        const World w = DrawWorld(rng);
        const uint32_t start = rng() % 5 == 0 ? kNoTime : rng() % 2 ? rng() % 100000 : rng();
        // Steps of exactly 0, 1 and 2 ticks drawn on their own (1 is the boundary of the "under 1 ms" skip, and the
        // common step in game; lane 261124t).
        const unsigned stepPick = rng() % 8;
        const int32_t step = stepPick < 3 ? int32_t(stepPick) : stepPick == 3 ? -int32_t(rng() % 50)
                             : stepPick == 4 ? int32_t(rng()) : int32_t(1 + rng() % 2000);
        const uint32_t time = start + uint32_t(step);
        const bool first = rng() % 4 == 0;
        const bool linked = rng() % 8 != 0, shared = rng() % 8 != 0, clock = rng() % 4 != 0;
        const unsigned held = rng() % 3; // the speed source at +0x24: none, kSpeed, or asked for
        float angles[3];
        for (float &f : angles) f = SomeComponent(rng);
        Blob outcome[2];
        int threw = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 9);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout();
            if (chfnfx::gOwnTables) Put(gBuf + 0x40, 0u);
            SetupFakes(fill, w);
            Put(gBuf + 0xc, start);
            PutP(gBuf + 0x18, linked ? Fake(kLink) : nullptr);
            PutP(gBuf + 0x1c, shared ? Fake(kShared) : nullptr);
            PutP(gBuf + 0x20, clock ? Fake(kClock) : nullptr);
            PutP(gBuf + 0x24, held == 1 ? Fake(kSpeed) : nullptr);
            std::memcpy(gBuf + 0x28, angles, sizeof(angles));
            gBuf[0x34] = first ? 1 : 0;
            Blob &b = outcome[side];
            const int how = Ended([&] { fns[side](gBuf + 0x44, int32_t(time)); });
            if (!side) threw = how;
            b.push_back(uint32_t(how));
            Outcome(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        const bool skipped = 1.0f > float(step) && start != kNoTime && !first;
        if (!threw && step == 1 && start != kNoTime && !first) paths.Hit(14);
        if (threw) paths.Hit(13);
        else if (skipped) paths.Hit(0);
        else if (!linked) paths.Hit(1);
        else if (!shared) paths.Hit(2);
        else if (w.kind < 2) paths.Hit(!clock ? 5 : w.kind == 0 ? 3 : 4);
        else if (w.kind < 4) {
            if (start == kNoTime) paths.Hit(8);
            else {
                paths.Hit(w.kind == 2 ? 6 : 7);
                paths.Hit(held == 1 ? 10 : w.source && w.speed ? 9 : 11);
            }
        } else paths.Hit(12);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "update", seed)) return;
    }
    paths.Check(ctx, "update");
}

} // namespace

DIFF_TEST(AnimChannels_NtsFunction_Construct, 0x2bc630) { TestConstruct(ctx); }
DIFF_TEST(AnimChannels_NtsFunction_Destruct, 0x2bc710) { TestDestruct(ctx, false); }
DIFF_TEST(AnimChannels_NtsFunction_DeletingDestructor, 0x2bc800) { TestDestruct(ctx, true); }
DIFF_TEST(AnimChannels_NtsFunction_PoolAlloc, 0x2bc760) { TestPoolAlloc(ctx); }
DIFF_TEST(AnimChannels_NtsFunction_PoolFree, 0x2bc7e0) { TestPoolFree(ctx); }
DIFF_TEST(AnimChannels_NtsFunction_Create, 0x2bcb10) { TestCreate(ctx); }
DIFF_TEST(AnimChannels_NtsFunction_QueryInterface, 0x2bccf0) { TestQueryInterface(ctx); }
DIFF_TEST(AnimChannels_NtsFunction_Init, 0x2bcb90) { TestInit(ctx); }
DIFF_TEST(AnimChannels_NtsFunction_Detach, 0x2bcd70) { TestDetach(ctx); }
DIFF_TEST(AnimChannels_NtsFunction_Update, 0x2bc850) { TestUpdate(ctx); }

// Our side through our compiler's own tables: the deleting destructor (primary slot 0), QueryInterface (unknown slot 0),
// Init, Detach and Update (function slots 0-2); then the slots whose image bodies are the base's: AddRef and Release
// (unknown slots 1, 2), Advance (function slot 3), the owner (4, 5), SetLink (6), the time (7), the argument (8) and the
// link (9), the image's table slot against ours.
DIFF_TEST(AnimChannels_NtsFunction_Slots, 0x2bc630)
{
    const chfnfx::OwnTables ownTables;
    DiffTest_AnimChannels_NtsFunction_DeletingDestructor(ctx);
    DiffTest_AnimChannels_NtsFunction_QueryInterface(ctx);
    DiffTest_AnimChannels_NtsFunction_Init(ctx);
    DiffTest_AnimChannels_NtsFunction_Detach(ctx);
    DiffTest_AnimChannels_NtsFunction_Update(ctx);
    auto *const own = &nts_function_tables::OwnSlot;
    chfnfx::TestFoldedRefCount(ctx, "add ref", gBuf, Function::kSize, 0xdb506c, 0x3c, false, own);
    chfnfx::TestFoldedRefCount(ctx, "release", gBuf, Function::kSize, 0xdb506c, 0x3c, true, own);
    static const struct {
        const char *what;
        unsigned slot, args;
        char ret;
    } kFolded[] = {{"advance", 3, 1, 'v'}, {"owner", 4, 0, 'd'},    {"owner 2", 5, 0, 'd'}, {"set link", 6, 1, 'v'},
                   {"time", 7, 0, 'd'},    {"argument", 8, 0, 'd'}, {"link", 9, 0, 'd'}};
    for (const auto &f : kFolded)
        chfnfx::TestFoldedSlot(ctx, f.what, gBuf, Function::kSize, 0xdb507c, 0x44, f.slot, f.args, f.ret, own);
}
