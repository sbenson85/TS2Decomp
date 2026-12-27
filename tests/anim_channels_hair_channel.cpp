// Differential tests for cChannelFunctionHair (src/sg/cChannelFunctionHair.{h,cpp}, lane 261118a, row AN-2e). Fixture:
// tests/anim_channels_fixture.h.
//
// The object is gObj (0x100 bytes, seeded with garbage). Its vbptr (+4) is the image's vbtable for the most-derived
// constructor, else a test vbtable whose words 1 and 2 put the faces (each after its vtordisp) at distinct 8-byte slots
// past the object's 0xac bytes, so a face reached through the wrong word shows. QueryInterface's layout puts words 1, 2
// and 3 at fakes instead (kUnk, kFace, kPart), so what it hands out logs as those.
//
// The fakes count their calls (Tick): the call numbered gThrowAt throws an int, so every call can throw once.
//   - the owner (kOwner): slot 21 (cChannelFunction's Init), 52 (the two named objects: value[0] then value[1]), 54
//     (value[2], the source), 62 (Detach: value[3] the index; it also logs the watched fields and puts value[4]'s
//     choice of fakes back into them, so the destructor's own releases run), 22 (the index's removal);
//   - the Init argument (kArg, a face over kArgU): kArgU's QueryInterface answers value[0]'s low byte, writing value[1]
//     (the settings' face kHair, over kHairU) when it answers; kHairU's slot 21 the hair id, kHair's slot 18 enabled;
//   - held directly (+0x20, +0x24): kA, kB; held through their vbptr (+0x74, +0x78): the faces kFa, kFb, kFc, kFd over
//     their unknowns; the source kSource (slot 14) and the service object kSvc (slot 43) answer one of those;
//   - the framework (game global 0x10c9378) is kFw: its slot 5 writes kSvc to the out word (a stack address: logged
//     as 'x', not compared). With no framework, or none written, the original calls through null: never tested.
//
// Since lane 261123c the class is real C++: our side calls the hook rows' adapters (the face as `this`) and our
// compiler's constructor, and a dumped word that is one of our compiler's tables is recorded as the image's table of the
// same face (tests/anim_channels_function_tables.h). AnimChannels_HairChannel_Slots runs the tests again with our side
// calling through our compiler's own tables (with SpringAxis, Integrate and Update in their own files' tests).
#include "anim_channels_fixture.h"
#include "anim_channels_function_tables.h"
#include "code_patch.h"
#include "rz/RZMemory.h"
#include "sg/cChannelFunctionHair.h"

#include <float.h>

#include <cmath>
#include <cstdio>
#include <utility>

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;
using chfnfx::gOwnTables;
using chfnfx::MappedWords;
using chfnfx::Ours;

enum : unsigned {
    kOwner = 0, kArg, kArgU, kHair, kHairU, kA, kB, kFa, kFaU, kFb, kFbU, kFc, kFcU, kFd, kFdU, kSource, kFw, kSvc,
    kUnk, kFace, kPart, kCount
};
constexpr unsigned kHeldFaces[4] = {kFa, kFb, kFc, kFd};

alignas(16) uint8_t gObj[0x100];
alignas(16) uint8_t gArena[0x800];
constexpr uint32_t kObjTag = 0x0c000000;
constexpr uint32_t kElementSize = 0x1065514, kBlockSize = 0x1065518, kBlocks = 0x106551c, kFree = 0x1065520;
constexpr uint32_t kFramework = 0x10c9378;

uint32_t &Global(uint32_t rva) { return *GameAddress<uint32_t>(rva); }

// The hair pool's globals and the framework global, saved and restored around a test.
struct Globals {
    uint32_t saved[5];
    static constexpr uint32_t kRvas[5] = {kElementSize, kBlockSize, kBlocks, kFree, kFramework};
    Globals()
    {
        for (int i = 0; i < 5; ++i) saved[i] = Global(kRvas[i]);
    }
    ~Globals()
    {
        for (int i = 0; i < 5; ++i) Global(kRvas[i]) = saved[i];
    }
};

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}
void *Fake(unsigned f) { return &F(f); }

// ---- the throwing fakes ----
unsigned gCalls = 0, gThrowAt = 0;
// The destructor tests stop throwing once Detach is over (after the owner's slot 62, or its slot 22 with an index): a
// throw from the destructor's own releases ends in std::terminate on both sides (the original's unwind table makes
// that section noexcept, and ours is the noexcept guards' destructors), which the harness cannot compare.
bool gDisarmAfterDetach = false;
void Tick()
{
    if (++gCalls == gThrowAt) throw 1;
}
void DetachOver()
{
    if (gDisarmAfterDetach) gThrowAt = 0;
}
uint32_t OwnerRemove(svcfx::Obj *self, uint32_t *)
{
    Tick();
    DetachOver();
    return self->value[6];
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
template <unsigned V> uint32_t Value(svcfx::Obj *self, uint32_t *)
{
    Tick();
    return self->value[V];
}
// Owner slot 52: value[0] on its first call, value[1] after.
uint32_t Named(svcfx::Obj *self, uint32_t *)
{
    Tick();
    return self->value[self->value[7]++ ? 1 : 0];
}
uint8_t *gWatched = nullptr;
void LogWatched(uint32_t tag)
{
    svcfx::gEv.push_back(tag);
    for (uint32_t off : {0x10u, 0x14u, 0x1cu, 0x20u, 0x24u, 0x74u, 0x78u}) {
        uint32_t w;
        std::memcpy(&w, gWatched + off, 4);
        svcfx::gEv.push_back(w);
    }
}
// Owner slot 62 (Detach's unregistering): logs the face's vtable word and the watched fields, then puts back the fakes
// value[4] chooses (bits 0..3: +0x20 kA, +0x24 kB, +0x74 kFa, +0x78 kFc), each AddRef'd as a holder would.
uint32_t OwnerIndex(svcfx::Obj *self, uint32_t *args)
{
    svcfx::gEv.push_back(0x62f0);
    svcfx::gEv.push_back(chfnfx::MapWord(*reinterpret_cast<const uint32_t *>(uintptr_t(args[0])))); // (ours as the image's)
    LogWatched(0x62f1);
    Tick();
    if (self->value[3] == 0xffffffffu) DetachOver();
    const uint32_t mask = self->value[4];
    const uint32_t offsets[4] = {0x20, 0x24, 0x74, 0x78};
    const unsigned fakes[4] = {kA, kB, kFa, kFc};
    for (int i = 0; i < 4; ++i)
        if (mask >> i & 1) PutP(gWatched + offsets[i], Fake(fakes[i]));
    return self->value[3];
}
uint32_t ArgQuery(svcfx::Obj *self, uint32_t *args)
{
    LogWatched(0x00f0);
    Tick();
    if (self->value[0] & 0xff) PutP(reinterpret_cast<void *>(uintptr_t(args[1])), reinterpret_cast<void *>(uintptr_t(self->value[1])));
    else if (self->value[2]) Put(reinterpret_cast<void *>(uintptr_t(args[1])), self->value[2]); // a failed query's garbage
    return self->value[0];
}
// The service object's Release (Init's last call): notes when it is the one that throws.
bool gServiceReleaseThrew = false, gThrowAtServiceRelease = false;
uint32_t ServiceRelease(svcfx::Obj *self, uint32_t *)
{
    if (gCalls + 1 == gThrowAt || gThrowAtServiceRelease) gServiceReleaseThrew = true;
    if (gThrowAtServiceRelease) {
        ++gCalls;
        throw 1;
    }
    Tick();
    return uint32_t(--self->refs);
}
uint32_t FrameworkService(svcfx::Obj *self, uint32_t *args)
{
    Tick();
    PutP(reinterpret_cast<void *>(uintptr_t(args[2])), Fake(kSvc));
    return self->value[0];
}

// The fakes, after StartSide: every slot the bodies reach, each counting.
void SetupFakes(std::mt19937 &fill, unsigned throwAt)
{
    gCalls = 0;
    gThrowAt = throwAt;
    gDisarmAfterDetach = false;
    gServiceReleaseThrew = false;
    gThrowAtServiceRelease = false;
    gWatched = gObj;
    svcfx::AddRange(gObj, sizeof(gObj), kObjTag);
    F(kOwner).Set(21, "p", 0u, &Value<5>);
    F(kOwner).value[5] = fill();
    F(kOwner).Set(52, "d", 0u, &Named);
    F(kOwner).Set(54, "", 0u, &Value<2>);
    F(kOwner).Set(62, "p", 0u, &OwnerIndex);
    F(kOwner).Set(22, "d", 0u, &OwnerRemove);
    F(kOwner).value[6] = fill();
    fwfx::VirtualBaseFace(kArg, kArgU);
    F(kArgU).Set(0, "dp", 0u, &ArgQuery);
    fwfx::VirtualBaseFace(kHair, kHairU);
    F(kHair).Set(18, "", 0u, &Value<0>);
    F(kHairU).Set(21, "", 0u, &Value<0>);
    for (unsigned f : {kA, kB, kHairU, kFaU, kFbU, kFcU, kFdU, kSvc, kUnk}) {
        F(f).Set(1, "", 0u, &Up);
        F(f).Set(2, "", 0u, &Down);
    }
    for (unsigned face : kHeldFaces) fwfx::VirtualBaseFace(face, face + 1);
    F(kSource).Set(14, "", 0u, &Value<0>);
    F(kFw).Set(5, "ddx", 0u, &FrameworkService); // the out word is Init's local: not compared, its use is
    F(kFw).value[0] = fill();
    F(kSvc).Set(43, "", 0u, &Value<0>);
    F(kSvc).Set(2, "", 0u, &ServiceRelease);
    Global(kFramework) = P(Fake(kFw));
}

// One of null, the first or the second of two fakes.
void *Pick(std::mt19937 &rng, unsigned first, unsigned second)
{
    const unsigned pick = rng() % 4;
    return pick == 0 ? nullptr : Fake(pick == 1 ? first : second);
}
unsigned Which(const void *p, unsigned first, unsigned second) { return !p ? 0 : p == Fake(first) ? 1 : 2; }

void Outcome(Blob &b)
{
    MappedWords(b, gObj, sizeof(gObj));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    for (unsigned f = 0; f < kCount; ++f) b.push_back(uint32_t(F(f).refs));
    b.push_back(gCalls);
}

// ---- layouts ----
int32_t gVbt[4];
// Words 1 and 2 at distinct 8-byte slots from 0xb0 (past the object), word 3 anywhere in the buffer.
void TestLayout(std::mt19937 &rng)
{
    gVbt[0] = -4;
    gVbt[1] = int32_t((0x16 + rng() % 8) * 8);
    do gVbt[2] = int32_t((0x16 + rng() % 8) * 8);
    while (gVbt[2] == gVbt[1]);
    gVbt[3] = int32_t(rng() % 0x3c * 4);
}
void FakeLayout()
{
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(Fake(kUnk)) - P(gObj + 4));
    gVbt[2] = int32_t(P(Fake(kFace)) - P(gObj + 4));
    gVbt[3] = int32_t(P(Fake(kPart)) - P(gObj + 4));
    PutP(gObj + 4, gVbt);
}

// ---- the lifetime ----
void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f0dd0),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cChannelFunctionHair_Constructor))};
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
            FillBuffer(fill, gObj, sizeof(gObj));
            TestLayout(fill);
            if (!flag) PutP(gObj + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gObj, flag); })));
            b.push_back(P(result) - P(gObj));
            MappedWords(b, gObj, sizeof(gObj));
            EndSide(b);
        }
        paths.Hit(flag ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// The fields Detach and the destructor release: +0x1c garbage, +0x20 / +0x24 null, kA or kB, +0x74 null, kFa or kFb,
// +0x78 null, kFc or kFd. The owner (+0x10) is kOwner or null; no link (+0x18; cChannelFunction's tests cover it).
struct Held {
    void *h20, *h24, *h74, *h78;
    bool owner;
    uint32_t index, mask;
};
Held DrawHeld(std::mt19937 &rng)
{
    Held h{};
    h.h20 = Pick(rng, kA, kB);
    h.h24 = Pick(rng, kA, kB);
    h.h74 = Pick(rng, kFa, kFb);
    h.h78 = Pick(rng, kFc, kFd);
    h.owner = rng() % 4 != 0;
    h.index = rng() % 3 ? rng() % 8 : 0xffffffffu;
    h.mask = rng() % 3 ? rng() % 16 : 0;
    return h;
}
void PutHeld(const Held &h)
{
    PutP(gObj + 0x20, h.h20);
    PutP(gObj + 0x24, h.h24);
    PutP(gObj + 0x74, h.h74);
    PutP(gObj + 0x78, h.h78);
    PutP(gObj + 0x10, h.owner ? Fake(kOwner) : nullptr);
    Put(gObj + 0x18, 0);
    F(kOwner).value[3] = h.index;
    F(kOwner).value[4] = h.mask;
}
void HitHeld(Paths<12> &paths, const Held &h, bool threw)
{
    paths.Hit(h.h20 ? 1 : 0);
    paths.Hit(h.h24 ? 3 : 2);
    paths.Hit(h.h74 ? 5 : 4);
    paths.Hit(h.h78 ? 7 : 6);
    paths.Hit(!h.owner ? 8 : h.index == 0xffffffffu ? 9 : 10);
    if (threw) paths.Hit(11);
}
const char *const kHeldNames[12] = {"+0x20 null", "+0x20 held", "+0x24 null", "+0x24 held", "+0x74 null", "+0x74 held",
                                    "+0x78 null", "+0x78 held", "no owner", "owner, no index", "owner, index",
                                    "thrown"};

// Destruct and the deleting destructor (flag 1 frees to the pool unless flag 4) on gObj; the owner's slot 62 puts some
// of the four back, so the destructor's own releases run.
//
// A throw is drawn as before (the same draws, so every other value of a seed is unchanged) but not made (since lane
// 261123c): every call this test could make throw is inside Detach, which the destructor calls first, and the image's
// destructor frame lets that throw leave without destroying the base, while MSVC's destructor of the converted class
// destroys cChannelFunction on that unwind (its own Detach again). The game never throws there, so the destructor tests
// stop making it (the user's rule of 2026-11-22, notes/decisions.md; docs/standalone-shape.md, "Converting a hand-built
// class to real inheritance", lane 261123c). Detach's throws stay drawn and made in HairChannel_Detach below.
//
// In the slots test our side is primary slot 0 of our compiler's table, which reads flag 2 as an array delete and
// knows nothing of flag 4 (the pool's rule lives in the hook row's adapter, docs/standalone-shape.md, cBlendInterval):
// it is called with flags 0 and 1 only.
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    void *const ours = deleting ? Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::DeletingDestructor), 0xe64400, 0)
                                : reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0x9f1120 : 0x9f0fa0), reinterpret_cast<Fn>(ours)};
    Scope scope;
    Globals globals;
    static const char *const names[] = {"+0x20 null", "+0x20 held", "+0x24 null", "+0x24 held", "+0x74 null",
                                        "+0x74 held", "+0x78 null", "+0x78 held", "no owner", "owner, no index",
                                        "owner, index", "thrown", "put back", "freed", "kept"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        uint32_t flags = deleting ? rng() % 3 ? rng() % 8 : rng() : 0;
        if (gOwnTables) flags &= 1;
        const Held held = DrawHeld(rng);
        const unsigned drawnThrowAt = rng() % 3 == 0 ? 1 + rng() % 12 : 0;
        (void)drawnThrowAt;
        const unsigned throwAt = 0; // drawn, not made (above)
        Blob outcome[2];
        unsigned threw = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            FillBuffer(fill, gObj, sizeof(gObj));
            TestLayout(fill);
            PutP(gObj + 4, gVbt);
            SetupFakes(fill, throwAt);
            PutHeld(held);
            gDisarmAfterDetach = true;
            Global(kFree) = fill() % 2 ? fill() : 0;
            void *result = nullptr;
            Blob &b = outcome[side];
            const int how = Ended([&] {
                if (deleting) result = fns[side](gObj, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(gObj);
            });
            b.push_back(uint32_t(how));
            if (!side) threw = how;
            b.push_back(P(result) - P(gObj));
            b.push_back(Global(kFree) == P(gObj) ? 1 : Global(kFree));
            Outcome(b);
            EndSide(b);
        }
        Paths<12> heldPaths{kHeldNames};
        HitHeld(heldPaths, held, threw != 0);
        for (size_t i = 0; i < 12; ++i) paths.hits[i] += heldPaths.hits[i];
        // the throws are not made here (above): HairChannel_Detach covers them
        paths.hits[11] = 40;
        if (held.owner && held.mask) paths.Hit(12);
        if (!deleting) paths.Hit(13), paths.Hit(14);
        else paths.Hit((flags & 1) && !(flags & 4) ? 13 : 14);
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
    const Fn fns[2] = {ctx.Original<Fn>(0x9f1080), &cChannelFunctionHair::PoolAlloc};
    Scope scope;
    Globals globals;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"popped", "refilled", "one element", "no element"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const bool refill = rng() % 2;
        const uint32_t element = rng() % 3 ? 4 + rng() % 0x2c * 4 : 0xac;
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
    const Fn fns[2] = {ctx.Original<Fn>(0x9f1100), &cChannelFunctionHair::PoolFree};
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
            PoolSetup(fill, false, 0xac);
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
    using Fn = cIGZUnknown *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9f2320), &cChannelFunctionHair::Create};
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
            PoolSetup(fill, refill, 0xac);
            if (Global(kBlockSize) < 0xac) Global(kBlockSize) = 0xac;
            cIGZUnknown *result = nullptr;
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

// ---- the primary slots 1 and 2 (`this` unused) ----
void TestZeroBelow(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, float *, float);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f22c0), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::ZeroBelow), 0xe64400, 1))};
    static const char *const names[] = {"zeroed", "kept", "nan", "x87 single", "x87 double"};
    Paths<std::size(names)> paths{names};
    alignas(16) float v[2][4];
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        float init[4];
        for (float &f : init) f = rng() % 3 ? SomeFloat(rng) * (rng() % 2 ? 1e-3f : 1.0f) : SomeFloat(rng);
        const float threshold = rng() % 4 ? std::fabs(SomeFloat(rng)) : SomeFloat(rng);
        const unsigned pc = rng() % 3;
        for (int side = 0; side < 2; ++side) {
            std::memcpy(v[side], init, sizeof(init));
            unsigned x87 = 0;
            __control87_2(pc == 0 ? _PC_64 : pc == 1 ? _PC_24 : _PC_53, _MCW_PC, &x87, nullptr);
            fns[side](gObj, v[side], threshold);
            __control87_2(_PC_53, _MCW_PC, &x87, nullptr);
        }
        ++ctx.cases;
        for (int k = 0; k < 3; ++k) {
            const float m = std::fabs(init[k]);
            paths.Hit(m != m ? 2 : threshold > m ? 0 : 1);
        }
        if (pc) paths.Hit(2 + pc);
        if (std::memcmp(v[0], v[1], sizeof(v[0])) != 0)
            return ctx.Fail("zero below seed %u: %08x %08x %08x %08x, ours %08x %08x %08x %08x", seed, Bits(v[0][0]),
                            Bits(v[0][1]), Bits(v[0][2]), Bits(v[0][3]), Bits(v[1][0]), Bits(v[1][1]), Bits(v[1][2]),
                            Bits(v[1][3]));
    }
    paths.Check(ctx, "zero below");
}

void TestClamp(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, float *, const float *, const float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f2250), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Clamp), 0xe64400, 2))};
    static const char *const names[] = {"above", "below", "inside", "nan", "inverted bounds"};
    Paths<std::size(names)> paths{names};
    alignas(16) float v[2][4];
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        float init[4], lo[4], hi[4];
        for (int k = 0; k < 4; ++k) {
            init[k] = SomeFloat(rng);
            lo[k] = SomeFloat(rng);
            hi[k] = SomeFloat(rng);
            if (rng() % 3 && lo[k] > hi[k]) std::swap(lo[k], hi[k]);
        }
        for (int side = 0; side < 2; ++side) {
            std::memcpy(v[side], init, sizeof(init));
            fns[side](gObj, v[side], lo, hi);
        }
        ++ctx.cases;
        for (int k = 0; k < 3; ++k) {
            if (init[k] != init[k]) paths.Hit(3);
            else if (init[k] > hi[k]) paths.Hit(0);
            else if (lo[k] > init[k]) paths.Hit(1);
            else paths.Hit(2);
            if (lo[k] > hi[k]) paths.Hit(4);
        }
        if (std::memcmp(v[0], v[1], sizeof(v[0])) != 0)
            return ctx.Fail("clamp seed %u: %08x %08x %08x %08x, ours %08x %08x %08x %08x", seed, Bits(v[0][0]),
                            Bits(v[0][1]), Bits(v[0][2]), Bits(v[0][3]), Bits(v[1][0]), Bits(v[1][1]), Bits(v[1][2]),
                            Bits(v[1][3]));
    }
    paths.Check(ctx, "clamp");
}

// ---- the faces ----
// The out word as the AddRef sees it (written before the AddRef).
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
    const Fn fns[2] = {ctx.Original<Fn>(0x9f25e0),
                       reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::QueryInterface), 0xe64418, 0))};
    Scope scope;
    static const char *const names[] = {"no out", "hair part", "unknown", "function", "other"};
    Paths<std::size(names)> paths{names};
    constexpr uint32_t kIids[] = {0xcc1e8548, 1, 0x4c1e66e9};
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
            svcfx::AddRange(gObj, sizeof(gObj), kObjTag);
            FillBuffer(fill, gObj, sizeof(gObj));
            FakeLayout();
            // Our compiler's slot is a vtordisp thunk that reads the word before the face: in the slots test it is 0
            // (as the constructor leaves it) on both sides.
            if (gOwnTables) Put(gObj + 0x94, 0u);
            F(kUnk).Set(1, "", 0u, &QiAddRef);
            gQiOut = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gObj + 0x98, riid, noOut ? nullptr : &gQiOut); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(gQiOut)));
            MappedWords(b, gObj, sizeof(gObj));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned f : {kUnk, kFace, kPart}) b.push_back(uint32_t(F(f).refs));
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : 1 + pick);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// Init on the face at gObj + 0xa0: every branch (see the header), each held pointer kept, replaced or cleared, and a
// throw at any call. The x87 precision varies (the step and scale products).
void TestInit(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f2390), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Init), 0xe64428, 0))};
    Scope scope;
    Globals globals;
    static const char *const names[] = {"no argument", "not the settings", "+0x20 none", "+0x20 kept",
                                        "+0x20 replaced", "+0x24 none", "+0x24 kept", "+0x24 replaced",
                                        "no source", "+0x74 kept", "+0x74 replaced", "not enabled", "+0x78 kept",
                                        "+0x78 replaced", "thrown", "x87 single",
                                        "service release throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const bool argument = rng() % 8 != 0;
        const uint32_t answer = rng() % 4 ? 1 + rng() % 255 + (rng() % 2 ? rng() & 0xffffff00u : 0) : rng() & 0xffffff00u;
        const uint32_t garbage = rng() % 2 ? rng() : 0;
        void *const old20 = Pick(rng, kA, kB), *const old24 = Pick(rng, kA, kB);
        void *const new20 = rng() % 4 ? Fake(rng() % 2 ? kA : kB) : nullptr;
        void *const new24 = rng() % 4 ? Fake(rng() % 2 ? kA : kB) : nullptr;
        const bool source = rng() % 4 != 0;
        void *const old74 = Pick(rng, kFa, kFb), *const new74 = Pick(rng, kFa, kFb);
        const uint32_t enabled = rng() % 3 ? 1 + rng() % 255 + (rng() % 2 ? rng() & 0xffffff00u : 0) : rng() & 0xffffff00u;
        void *const old78 = Pick(rng, kFc, kFd), *const new78 = Pick(rng, kFc, kFd);
        const uint32_t id = rng();
        const unsigned throwPick = rng() % 8;
        const unsigned throwAt = throwPick < 2 ? 1 + rng() % 20 : 0;
        const unsigned pc = rng() % 3;
        Blob outcome[2];
        unsigned threw = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 5);
            StartSide();
            FillBuffer(fill, gObj, sizeof(gObj));
            TestLayout(fill);
            PutP(gObj + 4, gVbt);
            if (gOwnTables) Put(gObj + 0x9c, 0u); // the function face's vtordisp (QueryInterface's note)
            SetupFakes(fill, throwAt);
            F(kArgU).value[0] = answer;
            F(kArgU).value[1] = P(Fake(kHair));
            F(kArgU).value[2] = garbage;
            F(kHairU).value[0] = id;
            F(kHair).value[0] = enabled;
            F(kOwner).value[0] = P(new20);
            F(kOwner).value[1] = P(new24);
            F(kOwner).value[2] = source ? P(Fake(kSource)) : 0;
            F(kSource).value[0] = P(new74);
            F(kSvc).value[0] = P(new78);
            gThrowAtServiceRelease = throwPick == 2; // the final service Release throws (when reached)
            PutP(gObj + 0x20, old20);
            PutP(gObj + 0x24, old24);
            PutP(gObj + 0x74, old74);
            PutP(gObj + 0x78, old78);
            uint32_t result = 0;
            Blob &b = outcome[side];
            unsigned x87 = 0;
            __control87_2(pc == 0 ? _PC_64 : pc == 1 ? _PC_24 : _PC_53, _MCW_PC, &x87, nullptr);
            const int how = Ended([&] { result = fns[side](gObj + 0xa0, Fake(kOwner), argument ? Fake(kArg) : nullptr); });
            __control87_2(_PC_53, _MCW_PC, &x87, nullptr);
            if (!side) threw = how;
            b.push_back(uint32_t(how));
            b.push_back(result & 0xff);
            Outcome(b);
            EndSide(b);
        }
        if (gServiceReleaseThrew) paths.Hit(16);
        if (threw) paths.Hit(14);
        else {
            bool found = false;
            if (!argument) paths.Hit(0);
            else if (!(answer & 0xff)) paths.Hit(1);
            else if (!new20) paths.Hit(2);
            else {
                paths.Hit(new20 == old20 ? 3 : 4);
                paths.Hit(!new24 ? 5 : new24 == old24 ? 6 : 7);
                found = new24 != nullptr;
            }
            if (!source) paths.Hit(8);
            else paths.Hit(new74 == old74 ? 9 : 10);
            if (found) {
                if (!(enabled & 0xff)) paths.Hit(11);
                else paths.Hit(new78 == old78 ? 12 : 13);
            }
        }
        if (pc == 1) paths.Hit(15);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "init", seed)) return;
    }
    paths.Check(ctx, "init");
}

void TestDetach(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f2670), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelFunctionHairAdapters::Detach), 0xe64428, 1))};
    Scope scope;
    Paths<12> paths{kHeldNames};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        Held held = DrawHeld(rng);
        held.mask = 0;
        const unsigned throwAt = rng() % 3 == 0 ? 1 + rng() % 8 : 0;
        Blob outcome[2];
        unsigned threw = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 7);
            StartSide();
            FillBuffer(fill, gObj, sizeof(gObj));
            TestLayout(fill);
            PutP(gObj + 4, gVbt);
            if (gOwnTables) Put(gObj + 0x9c, 0u); // the function face's vtordisp (QueryInterface's note)
            SetupFakes(fill, throwAt);
            PutHeld(held);
            Blob &b = outcome[side];
            const int how = Ended([&] { fns[side](gObj + 0xa0); });
            if (!side) threw = how;
            b.push_back(uint32_t(how));
            Outcome(b);
            EndSide(b);
        }
        HitHeld(paths, held, threw != 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "detach", seed)) return;
    }
    paths.Check(ctx, "detach");
}

} // namespace

DIFF_TEST(AnimChannels_HairChannel_Construct, 0x9f0dd0) { TestConstruct(ctx); }
DIFF_TEST(AnimChannels_HairChannel_Destruct, 0x9f0fa0) { TestDestruct(ctx, false); }
DIFF_TEST(AnimChannels_HairChannel_DeletingDestructor, 0x9f1120) { TestDestruct(ctx, true); }
DIFF_TEST(AnimChannels_HairChannel_PoolAlloc, 0x9f1080) { TestPoolAlloc(ctx); }
DIFF_TEST(AnimChannels_HairChannel_PoolFree, 0x9f1100) { TestPoolFree(ctx); }
DIFF_TEST(AnimChannels_HairChannel_Create, 0x9f2320) { TestCreate(ctx); }
DIFF_TEST(AnimChannels_HairChannel_ZeroBelow, 0x9f22c0) { TestZeroBelow(ctx); }
DIFF_TEST(AnimChannels_HairChannel_Clamp, 0x9f2250) { TestClamp(ctx); }
DIFF_TEST(AnimChannels_HairChannel_QueryInterface, 0x9f25e0) { TestQueryInterface(ctx); }
DIFF_TEST(AnimChannels_HairChannel_Init, 0x9f2390) { TestInit(ctx); }
DIFF_TEST(AnimChannels_HairChannel_Detach, 0x9f2670) { TestDetach(ctx); }

// Our side through our compiler's own tables: the deleting destructor and ZeroBelow / Clamp (primary slots 0-2),
// QueryInterface (unknown slot 0), Init and Detach (function slots 0, 1); SpringAxis and Integrate (primary 3, 4) are in
// AnimChannels_HairSpring_Slots, Update (function slot 2) in AnimChannels_HairUpdate_Slots. Then the slots the image
// fills with thunks into cChannelFunction's folded bodies (no rows), the image's table slot against ours: AddRef and
// Release (unknown slots 1, 2), Advance (function slot 3), the owner (4, 5), SetLink (6), the time (7), the argument (8)
// and the link (9).
DIFF_TEST(AnimChannels_HairChannel_Slots, 0x9f0dd0)
{
    const chfnfx::OwnTables own;
    DiffTest_AnimChannels_HairChannel_DeletingDestructor(ctx);
    DiffTest_AnimChannels_HairChannel_ZeroBelow(ctx);
    DiffTest_AnimChannels_HairChannel_Clamp(ctx);
    DiffTest_AnimChannels_HairChannel_QueryInterface(ctx);
    DiffTest_AnimChannels_HairChannel_Init(ctx);
    DiffTest_AnimChannels_HairChannel_Detach(ctx);
    chfnfx::TestFoldedRefCount(ctx, "add ref", gObj, cChannelFunctionHair::kSize, 0xe64418, 0x98, false);
    chfnfx::TestFoldedRefCount(ctx, "release", gObj, cChannelFunctionHair::kSize, 0xe64418, 0x98, true);
    static const struct {
        const char *what;
        unsigned slot, args;
        char ret;
    } kFolded[] = {{"advance", 3, 1, 'v'}, {"owner", 4, 0, 'd'},    {"owner 2", 5, 0, 'd'}, {"set link", 6, 1, 'v'},
                   {"time", 7, 0, 'd'},    {"argument", 8, 0, 'd'}, {"link", 9, 0, 'd'}};
    for (const auto &f : kFolded)
        chfnfx::TestFoldedSlot(ctx, f.what, gObj, cChannelFunctionHair::kSize, 0xe64428, 0xa0, f.slot, f.args, f.ret);
}
