// The Attribute / Camera lifecycle tests (lane 261121e, row AN-6b), one body for both classes: the constructor, the
// destructor, the deleting destructor, the factory, QueryInterface and the face's slot 0 (0x9f6f40). The two .cpp files
// (tests/anim_active_attr.cpp, tests/anim_active_camera.cpp) instantiate them with their class's Rvas.
//
// The layout: the object at gSelf (0x68 bytes in gObj's 0x80); its vbptr at +4 leads to a row laid in gRow[0] (words 1 and 2
// where the unknown's and the face's vtables go: {0x50, 0x58} in the real class's own table, others for the constructor
// with flag 0, which reads them); the data faces are XFs whose vbptr word 1 leads to an unknown XF.
#pragma once
#include "anim_active_attr_fx.h"
#include "code_patch.h"

namespace axf {

constexpr uint32_t kRowWords[] = {0x50, 0x58, 0x60, 0x68, 0x70};

// A row for the object at gSelf: word 1 and 2 as given (the unknown's and the face's), word 3 the accessor's (+0x60).
inline void LayRow(uint32_t w1, uint32_t w2, uint32_t w3 = 0x60)
{
    gRow[0][0] = -4, gRow[0][1] = int32_t(w1), gRow[0][2] = int32_t(w2), gRow[0][3] = int32_t(w3);
    PutP(gSelf + 4, gRow[0]);
}

// The block's words and the pool's: what a constructor made.
inline void DumpBlocks(Blob &b)
{
    for (unsigned i = 0; i < gBlockCount; ++i) {
        b.push_back(uint32_t(gBlockSize[i]));
        for (size_t o = 0; o + 4 <= gBlockSize[i]; o += 4) b.push_back(Rec(VtWord(Word(static_cast<uint8_t *>(gBlocks[i]) + o))));
    }
    PoolGuard::Dump(b);
}
inline void DumpXs(Blob &b)
{
    for (const XF &x : gX) b.push_back(uint32_t(x.refs));
}

// ---- the constructor ----
template <bool Camera> bool TestFaces(difftest::Context &ctx);
template <bool Camera> void TestConstruct(difftest::Context &ctx)
{
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies2<Camera>(ctx);
    Scope scope;
    svcfx::Globals globals;
    PoolGuard poolGuard;
    static const char *const names[] = {"most derived (flag 1)", "flag 0, the row read", "no list given", "GetClassObject throws",
                                        "throws after the store", "an allocation fails", "a block per element",
                                        "the pool refilled once", "flag with filler"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const unsigned flagKind = rng() % 4; // 0: flag 0, 1: 1, 2, 3: filler (nonzero)
        const uint32_t flag = flagKind == 0 ? 0 : flagKind == 1 ? 1 : (rng() | 1);
        const uint32_t w1 = kRowWords[rng() % 5];
        uint32_t w2 = kRowWords[rng() % 5];
        if (w2 == w1) w2 = w1 == 0x50 ? 0x58 : 0x50;
        const unsigned pick = rng() % 12; // 0 the list, 1 none, 2 throws, 3 throws after the store
        const unsigned perBlock = 1 + rng() % 6, extra = rng() % 3 * 4;
        const bool failAlloc = rng() % 4 == 0;
        const int failAt = failAlloc ? int(1 + rng() % 24) : 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, ~0u);
            PoolGuard::Start(perBlock, extra);
            std::mt19937 fill(seed * 7 + 31);
            LayDerived(fill);
            if (!flag) LayRow(w1, w2);
            Fake &fw = gF[fFramework];
            fw.word[0] = pick != 1, fw.word[1] = rng() % 2 ? 1 : 0, fw.word[2] = pick == 3;
            Blob &b = out[side];
            void *got = nullptr;
            gFailAt = failAt;
            gNews = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = pick == 2 ? 1 : 0;
                got = reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t)>(B2().construct)(gObj, nullptr, flag);
            });
            if (!side) how = ended;
            b.push_back(Rec(P(got)));
            for (uint32_t i = 0; i < 0x80; i += 4) b.push_back(Rec(VtWord(Word(gObj + i))));
            DumpAll(b, false);
            DumpBlocks(b);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        if (how == 0) paths.Hit(flag ? 0 : 1);
        if (pick == 1) paths.Hit(2);
        if (pick == 2) paths.Hit(3);
        if (pick == 3) paths.Hit(4);
        if (failAlloc && how == 2) paths.Hit(5);
        if (perBlock == 1) paths.Hit(6);
        if (how == 0 && perBlock > 1) paths.Hit(7);
        if (flagKind >= 2) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], r.name, seed)) return;
    }
    paths.Check(ctx, "construct");
    TestFaces<Camera>(ctx);
}

// ---- the constructor's four data faces (cChannelData's constructor stood in) ----
// cChannelData's constructor (0x9e0a80) is stood in on both sides by one that logs its call, may throw at the n-th of the four
// (the pool block it was given must then be freed: the pool's free list shows it), and lays the block with a vbptr to a row
// whose word 2 leads to data face XF 10 + n (word 1 of that XF leads to its cIGZUnknown, XF 14 + n). gProbeX shows the object's
// four members (+0x40..+0x4c) to every fake: a member stored before the data's AddRef shows in the AddRef's log.
inline unsigned gMakeCalls = 0, gMakeThrowAt = 0;
inline int32_t gMakeRow[4][4];
inline void *__fastcall StandMake(void *self, void *, uint32_t flag)
{
    Ev(evCall), Ev(0x9e0a80), Ev(Rec(P(self))), Ev(flag);
    for (const void *probe : gProbeX)
        if (probe) Ev(Rec(VtWord(Word(probe))));
    const unsigned n = gMakeCalls++;
    if (n + 1 == gMakeThrowAt) {
        Ev(evThrow);
        throw 7;
    }
    uint8_t *const block = static_cast<uint8_t *>(self);
    gMakeRow[n][0] = -4, gMakeRow[n][1] = 0, gMakeRow[n][2] = int32_t(P(XP(10 + n)) - P(block + 4)), gMakeRow[n][3] = 0;
    PutP(block + 4, gMakeRow[n]);
    return self;
}

template <bool Camera> bool TestFaces(difftest::Context &ctx)
{
    const Rvas &r = Camera ? kCamera : kAttribute; // (runs inside TestConstruct's scope, globals and pool guard)
    shape::StandIn make{0x9e0a80, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChannelData_Constructor), &StandMake};
    static const char *const names[] = {"made", "the first throws", "the second throws", "the third throws", "the fourth throws",
                                        "a block per element"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const unsigned throwAt = rng() % 3 == 0 ? 0 : 1 + rng() % 4;
        const unsigned perBlock = 1 + rng() % 6, extra = rng() % 3 * 4;
        const bool flag = rng() % 2;
        const uint32_t w1 = kRowWords[rng() % 5];
        uint32_t w2 = kRowWords[rng() % 5];
        if (w2 == w1) w2 = w1 == 0x50 ? 0x58 : 0x50;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, ~0u);
            PoolGuard::Start(perBlock, extra);
            std::mt19937 fill(seed * 7 + 91);
            LayDerived(fill);
            if (!flag) LayRow(w1, w2);
            for (unsigned i = 0; i < 4; ++i) {
                Lead(X(10 + i), 1, &gX[14 + i]);
                Set(X(10 + i), 0, "p");
            }
            Fake &fw = gF[fFramework];
            fw.word[0] = 1, fw.word[1] = 1, fw.word[2] = 0;
            gMakeCalls = 0, gMakeThrowAt = throwAt;
            Blob &b = out[side];
            void *got = nullptr;
            for (unsigned i = 0; i < 4; ++i) gProbeX[i] = gObj + 0x40 + 4 * i;
            const int ended = Ended(b, [&] {
                got = reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t)>(B2().construct)(gObj, nullptr, flag ? 1 : 0);
            });
            ClearProbeX();
            if (!side) how = ended;
            b.push_back(Rec(P(got)));
            b.push_back(uint32_t(gMakeCalls));
            for (uint32_t i = 0; i < 0x80; i += 4) b.push_back(Rec(VtWord(Word(gObj + i))));
            DumpAll(b, false);
            DumpBlocks(b);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        if (how == 0) paths.Hit(0);
        else if (throwAt) paths.Hit(throwAt);
        if (perBlock == 1) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], r.name, seed)) return false;
    }
    paths.Check(ctx, "construct (data faces)");
    return true;
}

// ---- the destructors ----
// The objects the destructor releases: the data faces (XF 10..13, each with an unknown XF 14..17) and the traversals (XF
// 20..).  A data unknown's Release may store another face into a member (word[0] set: member word[1] <- XP(word[2])).
inline uint32_t MemberStore(XF *self, unsigned, const uint32_t *)
{
    if (self->word[0]) PutP(gSelf + 0x40 + 4 * self->word[1], XP(self->word[2]));
    return uint32_t(--self->refs);
}

struct LifeDraw {
    uint32_t w1, w2;
    unsigned faces;         // mask of the members laid
    unsigned count, room;   // the traversals
    bool keys;
    unsigned storeKind;     // 0 none; else a release of data face i stores face (i + 1) % 4 into member (i + 2) % 4 ...
    unsigned throwAt;
    bool throwable;
};
inline LifeDraw DrawLife(std::mt19937 &rng)
{
    LifeDraw d;
    d.w1 = 0x50, d.w2 = 0x58;
    if (rng() % 3 == 0) {
        d.w1 = kRowWords[rng() % 5];
        do d.w2 = kRowWords[rng() % 5];
        while (d.w2 == d.w1);
    }
    d.faces = rng() % 3 == 0 ? rng() & 15 : 15;
    d.count = rng() % 3 == 0 ? 0 : 1 + rng() % 4;
    d.room = rng() % 3;
    d.keys = rng() % 5 != 0;
    d.storeKind = rng() % 4 == 0 ? 1 + rng() % 4 : 0;
    d.throwable = false; (void)rng(); // a throw terminates the original (see below)
    d.throwAt = d.throwable ? 1 + rng() % 12 : 0;
    return d;
}
inline void LayLife(std::mt19937 &fill, const LifeDraw &d)
{
    LayDerived(fill);
    Put(gSelf, Drawn(fill() | 0x10000)); // (the destructor stores the vtable words again: a stale word is laid for it to replace)
    LayRow(d.w1, d.w2);
    Put(gSelf + 8, fill() & 0xffff);
    Put(gSelf + 0xc, 0), Put(gSelf + 0x10, Drawn(fill() % 3));
    for (uint32_t o : {0x14u, 0x18u, 0x1cu, 0x24u, 0x28u, 0x2cu}) Put(gSelf + o, 0);
    Put(gSelf + 0x20, d.keys ? P(&gF[fKeys]) : 0);
    Put(gSelf + 0x30, Drawn(fill() % 4));
    LayVector(gSelf + 0x34, fill, d.count, d.room, [&](unsigned i) { return P(XP(20 + i % 3)); });
    for (unsigned i = 0; i < 4; ++i) {
        XF &face = X(10 + i);
        Lead(face, 1, &gX[14 + i]);
        PutP(gSelf + 0x40 + 4 * i, (d.faces >> i & 1) ? XP(10 + i) : nullptr);
        if (d.storeKind && (d.faces >> i & 1)) {
            XF &unk = X(14 + i);
            unk.handler[2] = &MemberStore;
            unk.word[0] = 1, unk.word[1] = (i + d.storeKind) % 4, unk.word[2] = 10 + (i + 2) % 4;
        }
    }
    // (a throw out of the data faces' or the traversals' Release ends the original in std::terminate: they are inlined
    // destructors of counted references, which are noexcept; only the base's key list may throw)
    gF[fKeys].noThrow[2] = !d.throwable;
}

template <bool Camera> void TestDestruct(difftest::Context &ctx, bool deleting)
{
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies2<Camera>(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"all four data faces", "some members null", "traversals released", "no traversals",
                                        "no key list", "a release stores a member", "(a throw ends the original in terminate: not run)", "other rows",
                                        "kept (0)", "deleted (1)", "other flags"};
    Paths<std::size(names)> paths{names};
    const char *const what = deleting ? "deleting destructor" : "destruct";
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        const LifeDraw d = DrawLife(rng);
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 4) : pick == 1 ? 1 + 4 * (rng() % 2) : rng() | 2;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, ~0u);
            if (deleting) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 32);
            LayLife(fill, d);
            Blob &b = out[side];
            void *got = nullptr;
            gProbe[0] = gSelf + 0x34;
            gProbe[1] = gSelf + 0x40;
            // The object's own words as the releases see them: the primary vtable, the two vtordisps, the unknown's and face's
            // vtables and the vbptr (stored on the way down).
            gProbeX[0] = gSelf, gProbeX[1] = gSelf + 0x50, gProbeX[2] = gSelf + 0x54, gProbeX[3] = gSelf + 0x58,
            gProbeX[4] = gSelf + 0x5c, gProbeX[5] = gSelf + 0x60;
            const int ended = Ended(b, [&] {
                gThrowAt = d.throwAt;
                if (deleting)
                    got = reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t)>(B2().deleting)(gSelf, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(B2().destruct)(gSelf, nullptr);
            });
            gProbe[0] = gProbe[1] = nullptr;
            ClearProbeX();
            if (!side) how = ended;
            b.push_back(Rec(P(got)));
            DumpAll(b, ended != 0);
            DumpVector(b, gSelf + 0x34);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        paths.hits[6] = 40;
        if (d.faces == 15) paths.Hit(0);
        else paths.Hit(1);
        if (d.count) paths.Hit(2);
        else paths.Hit(3);
        if (!d.keys) paths.Hit(4);
        if (d.storeKind) paths.Hit(5);
        if (d.w1 != 0x50) paths.Hit(7);
        if (deleting) paths.Hit(8 + pick);
        else paths.hits[8] = paths.hits[9] = paths.hits[10] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}

// ---- the factory ----
template <bool Camera> void TestFactory(difftest::Context &ctx)
{
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies2<Camera>(ctx);
    Scope scope;
    svcfx::Globals globals;
    PoolGuard poolGuard;
    static const char *const names[] = {"made", "the allocation fails", "a later allocation fails", "GetClassObject throws",
                                        "throws after the store", "a block per element"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6; // 1 the first allocation fails, 2 a later one, 3 throws, 4 after the store
        const int failAt = pick == 1 ? 1 : pick == 2 ? int(2 + rng() % 20) : 0;
        const unsigned perBlock = 1 + rng() % 6;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, ~0u);
            PoolGuard::Start(perBlock, 0);
            gF[fFramework].word[0] = 1, gF[fFramework].word[1] = 1, gF[fFramework].word[2] = pick == 4;
            Blob &b = out[side];
            void *got = nullptr;
            gFailAt = failAt;
            const int ended = Ended(b, [&] {
                gThrowAt = pick == 3 ? 1 : 0;
                got = reinterpret_cast<void *(__cdecl *)()>(B2().factory)();
            });
            if (!side) how = ended;
            b.push_back(Rec(P(got)));
            DumpBlocks(b);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        if (how == 0) paths.Hit(0);
        if (pick == 1) paths.Hit(1);
        if (pick == 2 && how == 2) paths.Hit(2);
        if (pick == 3) paths.Hit(3);
        if (pick == 4) paths.Hit(4);
        if (perBlock == 1) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], r.name, seed)) return;
    }
    paths.Check(ctx, "factory");
}

// ---- QueryInterface ----
template <bool Camera> void TestQuery(difftest::Context &ctx)
{
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies2<Camera>(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"the class's id", "the unknown's id (1)", "the face's id", "another id", "no ppv",
                                        "the base's AddRef"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 5;
        const uint32_t iid = pick == 0 ? r.iid : pick == 1 ? 1 : pick == 2 ? 0x5b008a36u : rng() | 0x100;
        const bool noPpv = rng() % 8 == 0;
        const unsigned unk = 1 + rng() % 3, face = 4 + rng() % 3, acc = 7 + rng() % 3;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, ~0u);
            std::mt19937 fill(seed * 7 + 33);
            LayDerived(fill);
            gRow[0][0] = -4;
            gRow[0][1] = int32_t(P(XP(unk)) - P(gSelf + 4));
            gRow[0][2] = int32_t(P(XP(face)) - P(gSelf + 4));
            gRow[0][3] = int32_t(P(XP(acc)) - P(gSelf + 4));
            PutP(gSelf + 4, gRow[0]);
            Blob &b = out[side];
            uint32_t got = 0;
            void *ppv = gArea + 0x10;
            Put(ppv, Drawn(fill()));
            gProbeX[0] = ppv; // *ppv as the AddRef sees it (the marker laid above, or the interface already stored)
            const int ended = Ended(b, [&] {
                got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, void *)>(B2().qi)(
                    gSelf + 0x54, nullptr, iid, noPpv ? nullptr : ppv);
            });
            ClearProbeX();
            b.push_back(got & 0xff);
            b.push_back(Rec(Word(ppv)));
            (void)ended;
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(noPpv ? 4 : pick);
        if (!noPpv && pick >= 1 && pick <= 2) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], r.name, seed)) return;
    }
    paths.Check(ctx, "query");
}

// ---- the face's slot 0 (0x9f6f40) ----
inline void TestReleaseNode(difftest::Context &ctx)
{
    LoadBodies2<false>(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"released", "the face's slot 12 throws", "the node answers 0", "the node's own result"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned face = 1 + rng() % 4, node = 5 + rng() % 4;
        const bool throws = rng() % 6 == 0;
        const uint32_t result = rng() % 3 == 0 ? rng() : 0;
        const uint32_t now = rng() % 4 == 0 ? 0 : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, ~0u);
            std::mt19937 fill(seed * 7 + 34);
            LayDerived(fill);
            gRow[0][0] = -4, gRow[0][1] = 0x50;
            gRow[0][2] = int32_t(P(XP(face)) - P(gSelf + 4));
            gRow[0][3] = 0x60;
            PutP(gSelf + 4, gRow[0]);
            X(face).noThrow[12] = false;
            Set(X(face), 12, "", P(XP(node)));
            Set(X(node), 2, "d", result, [](XF *s, unsigned, const uint32_t *a) { return s->ret[2] ^ a[0]; });
            X(node).noThrow[2] = false;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gThrowAt = throws ? 1 : 0;
                got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(B2().releaseNode)(gSelf + 0x5c, nullptr, now);
            });
            b.push_back(got);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(throws ? 1 : 0);
        if (!throws && result) paths.Hit(3);
        if (!throws && !result) paths.Hit(2);
        if (!svcfx::Same(ctx, out[0], out[1], "release node", seed)) return;
    }
    paths.Check(ctx, "release node");
}

} // namespace axf
