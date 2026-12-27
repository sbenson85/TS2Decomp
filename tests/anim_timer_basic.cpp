// Differential tests for the timers' object side (lane 261118j, row AN-3a): cAnimTimer and nTSSG::cCustomAnimTimer2's
// constructors, destructors, deleting destructors, factories, type ids and cIGZUnknown slots.
// Fixture: tests/anim_timer_fixture.h (the object laid out alike on both sides, fake faces, the stopwatch stood in for).
#include "anim_timer_fixture.h"

namespace {

using namespace atfx;
using nGZSceneDBAnim::cAnimTimer;
using nGZSceneDBAnim::cAnimTimerAdapters;
using nTSSG::cCustomAnimTimer2;
using nTSSG::cCustomAnimTimer2Adapters;

// ---- the constructors: most derived (any nonzero flag), or as a base with the real or a shifted table ----
void TestConstruct(difftest::Context &ctx, int kind)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Kind &k = kKinds[kind];
    const Fn fns[2] = {ctx.Original<Fn>(kind ? 0x2b7080 : 0xa24cf0),
                       reinterpret_cast<Fn>(kind ? const_cast<uint8_t *>(&nTSSG::AN_cCustomAnimTimer2_Constructor)
                                                 : const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimTimer_Constructor))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (shifted table)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed * 4 + uint32_t(kind));
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() % 2 ? 0x100u : rng() | 2) : 0;
        const int32_t shift = pick == 3 ? int32_t(4 * (1 + rng() % 12)) : 0;
        const Env env = DrawEnv(rng);
        Script s;
        s.mutRate = rng() % 2 ? rng() % 4 : 0, s.mutSeed = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3);
            BeginSide(k, gObj, s, shift);
            Lay(k, gObj, fill, pick == 3 ? 2 : 0);
            Blob &b = out[side];
            void *result = nullptr;
            InEnv(env, b, [&] { b.push_back(uint32_t(Ended([&] { result = fns[side](gObj, nullptr, flag); }))); });
            b.push_back(Rec(P(result)));
            Dump(b, gObj, sizeof(gObj), k);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- the destructors: the callbacks cleared, each listener told (erasing itself, perhaps late), stopped ----
void TestDestruct(difftest::Context &ctx, int kind)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Kind &k = kKinds[kind];
    const Fn fns[2] = {ctx.Original<Fn>(kind ? 0x2b71e0 : 0xa24dd0),
                       reinterpret_cast<Fn>(kind ? reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Destruct)
                                                 : reinterpret_cast<void *>(&cAnimTimerAdapters::Destruct))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"no listeners", "listeners", "a listener erased late", "no callbacks",
                                        "callbacks", "a null list", "shifted table", "fields changed"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed * 4 + uint32_t(kind));
        const unsigned nl = rng() % 5, roomL = rng() % 3, nc = rng() % 5, roomC = rng() % 3;
        const bool shifted = rng() % 4 == 0;
        const int32_t shift = int32_t(4 * (1 + rng() % 12));
        const Env env = DrawEnv(rng);
        Script s;
        for (uint32_t &t : s.times) t = rng();
        for (uint8_t &st : s.stubborn) st = uint8_t(rng() % 4 == 0 ? 1 + rng() % 2 : 0);
        s.mutRate = rng() % 2 ? 1 + rng() % 4 : 0, s.mutSeed = rng();
        Blob out[2];
        unsigned mutations = 0, late = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5);
            BeginSide(k, gObj, s, shift);
            Lay(k, gObj, fill, shifted ? 2 : 0);
            MakeVector(gObj + k.listeners, fill, nl, roomL, gListenerPool);
            MakeVector(gObj + k.callbacks, fill, nc, roomC, gCbs);
            late = 0;
            const uint32_t first = Word(gObj + k.listeners);
            for (unsigned i = 0; i < nl; ++i)
                late += reinterpret_cast<const Lis *>(uintptr_t(Word(reinterpret_cast<void *>(uintptr_t(first + 4 * i)))))->stubborn != 0;
            Blob &b = out[side];
            InEnv(env, b, [&] { b.push_back(uint32_t(Ended([&] { fns[side](gObj, nullptr); }))); });
            Dump(b, gObj, sizeof(gObj), k);
            Events(b);
            EndSide(b);
            mutations = gMutations;
        }
        paths.Hit(nl ? 1 : 0);
        if (late) paths.Hit(2);
        paths.Hit(nc ? 4 : 3);
        if (nl + roomL == 0 || nc + roomC == 0) paths.Hit(5);
        if (shifted) paths.Hit(6);
        if (mutations) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "destruct", seed)) return;
    }
    paths.Check(ctx, "destruct");
}

// ---- the deleting destructors (primary slot 0), on an object in a block: freed when flag bit 0 is set ----
void TestDeletingDestructor(difftest::Context &ctx, int kind)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Kind &k = kKinds[kind];
    void *const ours = kind ? reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::DeletingDestructor)
                            : reinterpret_cast<void *>(&cAnimTimerAdapters::DeletingDestructor);
    Scope scope;
    Stands stands;
    static const char *const names[] = {"kept (0)", "freed (1)", "kept (other)", "freed (other)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 4 + uint32_t(kind));
        const unsigned pick = rng() % 4;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : (rng() & ~1u) | (pick == 3 ? 1 : 0);
        const unsigned nl = rng() % 3, nc = rng() % 3, room = rng() % 2;
        const Env env = DrawEnv(rng);
        Script s;
        for (uint32_t &t : s.times) t = rng();
        s.mutSeed = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            BeginSide(k, gObj, s);
            gArmed = true;
            uint8_t *const block = static_cast<uint8_t *>(NewStub(k.size)); // block 0
            gArmed = false;
            gSelf = block;
            Lay(k, block, fill, 0);
            MakeVector(block + k.listeners, fill, nl, room, gListenerPool);
            MakeVector(block + k.callbacks, fill, nc, 1, gCbs);
            gPrimaryVt[0] = side ? ours : ImageSlot(k.vTable, 0);
            Blob &b = out[side];
            void *result = nullptr;
            InEnv(env, b, [&] {
                b.push_back(uint32_t(Ended([&] { result = reinterpret_cast<Fn>(gPrimaryVt[0])(block, nullptr, flags); })));
            });
            b.push_back(Rec(P(result)));
            Dump(b, block, k.size, k);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "deleting destructor", seed)) return;
    }
    paths.Check(ctx, "deleting destructor");
}

// ---- the factories: a block constructed most derived, its cIGZUnknown face; or the allocation throws ----
void TestCreate(difftest::Context &ctx, int kind)
{
    using Fn = void *(__cdecl *)();
    const Kind &k = kKinds[kind];
    const Fn fns[2] = {ctx.Original<Fn>(kind ? 0x2b7420 : 0xa24fd0),
                       kind ? reinterpret_cast<Fn>(&cCustomAnimTimer2::Create) : reinterpret_cast<Fn>(&cAnimTimer::Create)};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"created", "the allocation throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed * 4 + uint32_t(kind));
        const bool fails = rng() % 2;
        const Env env = DrawEnv(rng);
        Script s;
        s.mutSeed = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            // The heap's free blocks of the object's size are filled with junk first, so the new block never holds the
            // other side's freed object (its vbtable pointers): a constructor that skipped them would pass on that.
            {
                void *junk[32];
                for (void *&p : junk) {
                    p = std::malloc(k.size);
                    if (p) std::memset(p, 0x5a ^ int(seed & 0x7f), k.size);
                }
                for (void *p : junk) std::free(p);
            }
            BeginSide(k, gObj, s);
            gFailAt = fails ? 1 : 0;
            Blob &b = out[side];
            void *result = nullptr;
            InEnv(env, b, [&] { b.push_back(uint32_t(Ended([&] { result = fns[side](); }))); });
            b.push_back(Rec(P(result)));
            // The words neither constructor writes (malloc's leftovers) are left out: +0x04, +0x0c, +0x14, the
            // stopwatch's +4 (the stand-in leaves it), and the clamp byte's padding.
            if (gBlockCount) {
                const uint8_t *const q = static_cast<const uint8_t *>(gBlocks[0]);
                for (uint32_t i = 0; i < k.size; i += 4) {
                    if (i == 0x04 || i == 0x0c || i == 0x14 || i == 0x1c) continue;
                    b.push_back(RangeRec(k.total && i == k.clamp ? q[i] : Word(q + i), PointerWord(k, i)));
                }
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(fails);
        if (!svcfx::Same(ctx, out[0], out[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
}

void TestTypeId(difftest::Context &ctx, int kind)
{
    using Fn = uint32_t(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(kind ? 0x2b7490 : 0xa25040),
                       kind ? &cCustomAnimTimer2::TypeId : &cAnimTimer::TypeId};
    static const char *const names[] = {"type id"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 60; ++seed) {
        std::mt19937 rng(seed);
        const Env env = DrawEnv(rng);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            InEnv(env, out[side], [&] { out[side].push_back(fns[side]()); });
        }
        paths.Hit(0);
        if (!svcfx::Same(ctx, out[0], out[1], "type id", seed)) return;
    }
    paths.Check(ctx, "type id");
}

// ---- the cIGZUnknown slots, through the unknown face's vtable copy ----
enum Unknown { kQuery, kAddRef, kRelease };

void TestUnknown(difftest::Context &ctx, int kind, Unknown which)
{
    const Kind &k = kKinds[kind];
    void *const ours[2][3] = {
        {reinterpret_cast<void *>(&cAnimTimerAdapters::QueryInterface), reinterpret_cast<void *>(&cAnimTimerAdapters::AddRef),
         reinterpret_cast<void *>(&cAnimTimerAdapters::Release)},
        {reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::QueryInterface), reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::AddRef),
         reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Release)}};
    Scope scope;
    Stands stands;
    static const char *const queryNames[] = {"no out pointer", "cIGZUnknown", "cIAnimTimer",
                                             "iid 0xea67505d (cAnimTimer: another iid)", "another iid",
                                             "alternative table", "out word overwritten"};
    static const char *const addNames[] = {"counted", "wrapped to zero", "alternative table"};
    static const char *const releaseNames[] = {"counted", "to zero (deleted)", "wrapped", "alternative table"};
    Paths<std::size(queryNames)> queryPaths{queryNames};
    Paths<std::size(addNames)> addPaths{addNames};
    Paths<std::size(releaseNames)> releasePaths{releaseNames};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed * 4 + uint32_t(kind));
        static constexpr uint32_t iids[] = {1, kTimerIid, kCustomIid, 0, kTimerIid ^ 1, 0x3afef2f2};
        const unsigned pick = rng() % 6;
        const uint32_t iid = pick < 3 ? iids[pick] : pick == 3 ? rng() : iids[3 + rng() % 3];
        const bool noOut = rng() % 6 == 0, alt = rng() % 3 == 0;
        const unsigned refPick = rng() % 5;
        const uint32_t refs = refPick == 0 ? 1 : refPick == 1 ? 0 : refPick == 2 ? 0xffffffffu : rng() % 2 ? rng() % 9 : rng();
        const Env env = DrawEnv(rng);
        Script s;
        s.outWrite = rng() % 2, s.mutSeed = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 2);
            BeginSide(k, gObj, s);
            Lay(k, gObj, fill, alt ? 1 : 0);
            Put(gObj + kRefs, Drawn(refs));
            uint32_t *const outWord = reinterpret_cast<uint32_t *>(gObj + 0x1f0);
            *outWord = 0x5e5e5e5e;
            gOut = noOut ? nullptr : outWord;
            gUnknownVt[which] = side ? ours[kind][which] : ImageSlot(k.unknownVt, which);
            uint8_t *const face = gObj + k.unknown;
            Blob &b = out[side];
            // Results are kept in locals: a Blob growing inside Ended would allocate through the armed stub.
            uint32_t result = 0;
            InEnv(env, b, [&] {
                b.push_back(uint32_t(Ended([&] {
                    if (which == kQuery)
                        result = reinterpret_cast<bool(__fastcall *)(void *, void *, uint32_t, void **)>(gUnknownVt[0])(
                            face, nullptr, iid, reinterpret_cast<void **>(gOut));
                    else
                        result = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(gUnknownVt[which])(face, nullptr);
                })));
            });
            b.push_back(result);
            Dump(b, gObj, sizeof(gObj), k);
            Events(b);
            EndSide(b);
        }
        if (which == kQuery) {
            const bool known = iid == 1 || iid == kTimerIid || (kind && iid == kCustomIid);
            if (noOut) queryPaths.Hit(0);
            else if (iid == kCustomIid) queryPaths.Hit(3);
            else queryPaths.Hit(!known ? 4 : iid == 1 ? 1 : 2);
            if (alt && !noOut && known) queryPaths.Hit(5);
            if (s.outWrite && !noOut && known) queryPaths.Hit(6);
        } else if (which == kAddRef) {
            addPaths.Hit(refs == 0xffffffffu ? 1 : 0);
            if (alt) addPaths.Hit(2);
        } else {
            releasePaths.Hit(refs == 1 ? 1 : refs == 0 ? 2 : 0);
            if (alt) releasePaths.Hit(3);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "unknown slot", seed)) return;
    }
    if (which == kQuery) queryPaths.Check(ctx, "query interface");
    else if (which == kAddRef) addPaths.Check(ctx, "add ref");
    else releasePaths.Check(ctx, "release");
}

} // namespace

DIFF_TEST(AnimTimer_Construct, 0xa24cf0) { TestConstruct(ctx, 0); }
DIFF_TEST(CustomAnimTimer2_Construct, 0x2b7080) { TestConstruct(ctx, 1); }
DIFF_TEST(AnimTimer_Destruct, 0xa24dd0) { TestDestruct(ctx, 0); }
DIFF_TEST(CustomAnimTimer2_Destruct, 0x2b71e0) { TestDestruct(ctx, 1); }
DIFF_TEST(AnimTimer_DeletingDestructor, 0xa24f00) { TestDeletingDestructor(ctx, 0); }
DIFF_TEST(CustomAnimTimer2_DeletingDestructor, 0x2b7320) { TestDeletingDestructor(ctx, 1); }
DIFF_TEST(AnimTimer_Create, 0xa24fd0) { TestCreate(ctx, 0); }
DIFF_TEST(CustomAnimTimer2_Create, 0x2b7420) { TestCreate(ctx, 1); }
DIFF_TEST(AnimTimer_TypeId, 0xa25040) { TestTypeId(ctx, 0); }
DIFF_TEST(CustomAnimTimer2_TypeId, 0x2b7490) { TestTypeId(ctx, 1); }
DIFF_TEST(AnimTimer_QueryInterface, 0xa25100) { TestUnknown(ctx, 0, kQuery); }
DIFF_TEST(CustomAnimTimer2_QueryInterface, 0x2b7570) { TestUnknown(ctx, 1, kQuery); }
DIFF_TEST(AnimTimer_AddRef, 0xa24f60) { TestUnknown(ctx, 0, kAddRef); }
DIFF_TEST(CustomAnimTimer2_AddRef, 0x2b7390) { TestUnknown(ctx, 1, kAddRef); }
DIFF_TEST(AnimTimer_Release, 0xa25160) { TestUnknown(ctx, 0, kRelease); }
DIFF_TEST(CustomAnimTimer2_Release, 0x2b75f0) { TestUnknown(ctx, 1, kRelease); }
