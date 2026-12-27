// Differential tests for nGZSceneDBAnim::cAnimTarget (lane 261118m, row AN-3d): its constructor, destructors, factory,
// QueryInterface, reference counts, the owner's slot 6, the name and the kind. Read, Write and GetTypeInfo:
// tests/anim_events_target_stream.cpp; the channels and chains: tests/anim_events_target_items.cpp and
// tests/anim_events_target_find.cpp. Layouts: tests/anim_events_fixture.h (evfx::target).
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::target;

// ---- Construct ----
DIFF_TEST(AnimTarget_Construct, 0xa0dc00)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0dc00),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimTarget_Constructor))};
    Scope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (moved face)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() | 2) : 0;
        const int32_t face = 0xc + 4 * int32_t(rng() % 28); // vbtable word 1: the face anywhere in the buffer
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            MakeVbt(0, kTargetVbt, face - 0x4c);
            std::mt19937 fill(seed * 7 + 3);
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
            if (pick == 2) PutP(gObj + 4, GameAddress<void>(kTargetVbt));
            if (pick == 3) PutP(gObj + 4, gVbt[0]);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](gObj, nullptr, flag); });
            b.push_back(Rec(P(result)));
            for (uint32_t i = 0; i < 0x80; i += 4) b.push_back(Rec(TargetWord(side, Word(gObj + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "target construct", seed)) return;
    }
    paths.Check(ctx, "target construct");
}

// ---- the destructor and the deleting destructor (the object a heap block, so a delete of it is recorded) ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(deleting ? 0xa0dd40 : 0xa0dcb0),
                          deleting ? static_cast<void *>(OurTarget().face[0][0])
                                   : const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimTarget_Destructor)};
    Scope scope;
    static const char *const names[] = {"no channels", "channels", "no chains", "chains", "long name", "moved face",
                                        "kept (0 or 4)", "deleted (1)", "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        unsigned count[2], room[2];
        DrawShape(rng, count[0], room[0]);
        DrawShape(rng, count[1], room[1]);
        const unsigned name = rng() % std::size(kNames);
        const bool moved = rng() % 4 == 0;
        const int32_t face = 0x54 + 4 * int32_t(rng() % 10);
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 4) : pick == 1 ? 1 + 4 * (rng() % 2) : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(0x80)); });
            MakeVbt(0, kTargetVbt, face - 0x4c);
            std::mt19937 fill(seed * 7 + 5);
            LayTarget(self, fill, moved ? gVbt[0] : nullptr, NameAt(name));
            LayItems(self + 0x34, fill, count[0], room[0], &ChannelFake);
            LayItems(self + 0x40, fill, count[1], room[1], &ChainFake);
            Blob &b = out[side];
            void *result = nullptr;
            gProbe[0] = self; // the vtable word as the items' releases find it
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(fns[side])(self, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(self, nullptr);
            });
            gProbe[0] = nullptr;
            b.push_back(Rec(P(result)));
            DumpRefs(b);
            // The vectors' words and the name's string are freed state: the name's vtable, size, capacity, count and
            // its first text byte compare.
            for (uint32_t i = 0; i < 0x80; i += 4)
                if (i < 0x10 || i == 0x30 || i >= 0x4c) b.push_back(Rec(TargetWord(side, Word(self + i))));
            b.push_back(Rec(Word(self + 0x10))), b.push_back(Word(self + 0x14) & 0xff);
            b.push_back(Word(self + 0x24)), b.push_back(Word(self + 0x28)), b.push_back(Word(self + 0x2c));
            Events(b);
            EndSide(b);
        }
        paths.Hit(count[0] ? 1 : 0);
        paths.Hit(count[1] ? 3 : 2);
        if (std::strlen(kNames[name]) > 15) paths.Hit(4);
        if (moved) paths.Hit(5);
        if (deleting) paths.Hit(6 + pick);
        else paths.hits[6] = paths.hits[7] = paths.hits[8] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], deleting ? "target deleting destructor" : "target destruct", seed))
            return;
    }
    paths.Check(ctx, deleting ? "target deleting destructor" : "target destruct");
}
DIFF_TEST(AnimTarget_Destruct, 0xa0dcb0) { TestDestruct(ctx, false); }
DIFF_TEST(AnimTarget_DeletingDestructor, 0xa0dd40) { TestDestruct(ctx, true); }

// ---- Create ----
DIFF_TEST(AnimTarget_Create, 0xa0df40)
{
    using Fn = nGZSceneDBAnim::cIAnimTarget *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa0df40), &cAnimTarget::Create};
    Scope scope;
    static const char *const names[] = {"made", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const int failAt = seed % 3 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                result = fns[side]();
            });
            b.push_back(Rec(P(result)));
            if (how == 0 && gBlockCount)
                for (uint32_t i = 0; i < cAnimTarget::kSize; i += 4) b.push_back(Rec(TargetWord(side, Word(static_cast<uint8_t *>(gBlocks[0]) + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(failAt);
        if (!svcfx::Same(ctx, out[0], out[1], "target create", seed)) return;
    }
    paths.Check(ctx, "target create");
}

// ---- QueryInterface (face slot 0): the root through the vbtable, AddRef'd through its slot 1 ----
DIFF_TEST(AnimTarget_QueryInterface, 0xa0e2e0)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
    Scope scope;
    static const char *const names[] = {"target iid", "iid 1", "iid 0x5b0aaa74", "iid 0xbb11a53e", "other iid",
                                        "no out pointer", "real", "decoy", "self fake"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0xa9de45ae, 1, 0x5b0aaa74, 0xbb11a53e, 0xa9de45ba, 0xfb01a840};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t riid = pick < 4 ? iids[pick] : pick == 4 ? iids[4 + rng() % 2] : rng();
        const bool noOut = rng() % 6 == 0;
        const unsigned mode = rng() % 3;
        const uint32_t throwAt = rng() % 8 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 9);
            const void *const vbt = LayMode(mode, fill);
            LayTarget(gObj, fill, vbt, NameAt(fill()));
            Put(gArea, 0x5e5e5e5e);
            gFakes[kSelfFake].noThrow[1] = !throwAt;
            gThrowAt = throwAt;
            Blob &b = out[side];
            bool result = false;
            Ended(b, [&] {
                result = FaceSlot<Fn>(0)(gObj + 0x50, nullptr, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            b.push_back(result);
            b.push_back(Rec(Word(gArea)));
            DumpAll(b, mode);
            Events(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 5 : pick < 4 ? pick : 4);
        paths.Hit(6 + mode);
        if (!svcfx::Same(ctx, out[0], out[1], "target query", seed)) return;
    }
    paths.Check(ctx, "target query");
}

// ---- AddRef and Release (face slots 1 and 2): at 0 the object goes through its primary slot 0 (logged here) ----
void TestReferences(difftest::Context &ctx, bool release)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"add", "release to 0", "release to other", "release from 0", "near 2^32",
                                        "add 2^31"};
    Paths<std::size(names)> paths{names};
    if (release) paths.hits[0] = paths.hits[5] = 40;
    else paths.hits[1] = paths.hits[2] = paths.hits[3] = 40;
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 5;
        const uint32_t refs = pick == 0 ? 1 : pick == 1 ? 0 : pick == 2 ? 0xffffffffu : pick == 3 ? 0x7fffffffu : rng() % 9;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 2);
            LayTarget(gObj, fill, nullptr, NameAt(fill()), 2);
            Put(gObj + 8, refs);
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] { got = FaceSlot<Fn>(release ? 2 : 1)(gObj + 0x50, nullptr); });
            b.push_back(got);
            DumpTarget(b, gObj);
            Events(b);
            EndSide(b);
        }
        if (!release) paths.Hit(refs == 0x7fffffffu ? 5 : 0);
        else paths.Hit(refs == 1 ? 1 : refs == 0 ? 3 : 2);
        if (refs >= 0xfffffffeu || refs == 0) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], release ? "target release" : "target add ref", seed)) return;
    }
    paths.Check(ctx, release ? "target release" : "target add ref");
}
DIFF_TEST(AnimTarget_AddRef, 0xa0de20) { TestReferences(ctx, false); }
DIFF_TEST(AnimTarget_Release, 0xa0e580) { TestReferences(ctx, true); }

// ---- face slot 6: the owner's own face's slot 6 ----
DIFF_TEST(AnimTarget_OwnerSlot6, 0xa0e750)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"no owner", "an owner", "throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const bool owner = rng() % 3 != 0;
        const uint32_t root = rng();
        const int32_t lead = int32_t(4 * (rng() % 16));
        const uint32_t throwAt = rng() % 5 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 8);
            LayTarget(gObj, fill, nullptr, NameAt(fill()));
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gArea + i, Drawn(fill()));
            // The owner gArea: its vbptr (at + 4) to gVbt[3], whose word 1 leads to the owner's face fake (slot 6).
            gVbt[3][0] = lead, gVbt[3][1] = int32_t(P(&gFakes[kOwnerFake]) - P(gArea + 4)), gVbt[3][2] = lead + 8;
            PutP(gArea + 4, gVbt[3]);
            gFakes[kOwnerFake].Set(6, "", root);
            if (owner) PutP(gObj + 0xc, gArea);
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] { got = FaceSlot<Fn>(6)(gObj + 0x50, nullptr); });
            b.push_back(got);
            DumpTarget(b, gObj);
            Events(b);
            EndSide(b);
            if (!side && how) paths.Hit(2);
        }
        paths.Hit(owner);
        if (!svcfx::Same(ctx, out[0], out[1], "target owner slot 6", seed)) return;
    }
    paths.Check(ctx, "target owner slot 6");
}

// ---- face slots 8 (SetName), 27 (the name's text) and 29 (the kind is valid) ----
DIFF_TEST(AnimTarget_SetName, 0xa0e7a0)
{
    using Fn = void *(__fastcall *)(void *, void *, const char *);
    Scope scope;
    static const char *const names[] = {"short to short", "short to long", "long to short", "long to long",
                                        "alloc fails", "empty", "its own text"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 rng(seed);
        const unsigned from = rng() % std::size(kNames), to = rng() % std::size(kNames);
        const int failAt = rng() % 3 == 0 ? 1 : 0;
        const bool own = rng() % 8 == 0;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 11);
            LayTarget(gObj, fill, nullptr, NameAt(from));
            const char *const text = own ? Slot<const char *>(gObj + 0x10, 5) : NameAt(to);
            Blob &b = out[side];
            void *got = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = FaceSlot<Fn>(8)(gObj + 0x50, nullptr, text);
            });
            if (!side) how0 = how;
            b.push_back(Rec(P(got)));
            DumpTarget(b, gObj);
            Events(b);
            EndSide(b);
        }
        const bool longFrom = std::strlen(kNames[from]) > 15, longTo = !own && std::strlen(kNames[to]) > 15;
        if (!own) paths.Hit(longFrom * 2 + longTo);
        if (how0 == 2) paths.Hit(4);
        if (!own && !*kNames[to]) paths.Hit(5);
        if (own) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "target set name", seed)) return;
    }
    paths.Check(ctx, "target set name");
}

DIFF_TEST(AnimTarget_NameText, 0xa0e9d0)
{
    using Fn = const char *(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"short", "long", "empty"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        const unsigned name = seed % std::size(kNames);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 12);
            LayTarget(gObj, fill, nullptr, NameAt(name));
            Blob &b = out[side];
            const char *got = nullptr;
            Ended(b, [&] { got = FaceSlot<Fn>(27)(gObj + 0x50, nullptr); });
            b.push_back(Rec(P(got)));
            DumpTarget(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(!*kNames[name] ? 2 : std::strlen(kNames[name]) > 15);
        if (!svcfx::Same(ctx, out[0], out[1], "target name text", seed)) return;
    }
    paths.Check(ctx, "target name text");
}

DIFF_TEST(AnimTarget_IsValidKind, 0xa0e2b0)
{
    using Fn = bool(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"valid", "0", "7 or 8", "large"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t kind = pick == 0 ? 1 + rng() % 6 : pick == 1 ? 0 : pick == 2 ? 7 + rng() % 2
                                                                     : (rng() | 0x100) ^ (rng() % 2 ? 0x80000000u : 0);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartTarget(side);
            std::mt19937 fill(seed * 7 + 13);
            LayTarget(gObj, fill, nullptr, "k");
            Put(gObj + 0x30, kind);
            Blob &b = out[side];
            bool got = false;
            Ended(b, [&] { got = FaceSlot<Fn>(29)(gObj + 0x50, nullptr); });
            b.push_back(got);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "target valid kind", seed)) return;
    }
    paths.Check(ctx, "target valid kind");
}

} // namespace
