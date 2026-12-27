// Differential tests for nGZSceneDBAnim::cActiveAnimSkeletal's lifetime (lane 261121d, row AN-6d): the constructor
// 0x9f7ab0, the destructor 0x9f7cb0, the deleting destructor 0x9f7d90 and the factory 0x9f7e20. Fixture:
// tests/anim_active_skel_fx.h (the base's constructor and destructor, the pool, cChannelData's constructor and the type
// singletons stood in on both sides).
#include "anim_active_skel_fx.h"

namespace {

using namespace skfx;

using Construct = void *(__fastcall *)(void *, void *, uint32_t);

// A layout drawn for an object built with mostDerived 0: the unknown at +0x40 or later, the face 8 or more past it.
struct Layout {
    int32_t unknown = 0x40, face = 0x48, part = 0x50;
};
Layout DrawLayout(std::mt19937 &rng)
{
    Layout l;
    if (rng() % 3 == 0) l.unknown += 8 * int32_t(rng() % 3);
    l.face = l.unknown + 8 + (rng() % 3 == 0 ? 8 * int32_t(rng() % 3) : 0);
    l.part = rng() % 2 ? 0x50 : 0x30;
    return l;
}

void DumpObject(Blob &b, const uint8_t *obj, uint32_t bytes)
{
    // (our class's tables, the compiler's, recorded as the image's of the same face: VtWord)
    for (uint32_t i = 0; i < bytes; i += 4) b.push_back(Rec(VtWord(Word(obj + i))));
}

// ---- the constructor ----
DIFF_TEST(ActiveAnimSkeletal_Construct, 0x9f7ab0)
{
    LoadSk(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"most derived", "not most derived", "a shifted layout", "a null type",
                                        "the base throws", "the Q data throws", "the XYZ data throws", "completed"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t mostDerived = rng() % 2 ? (rng() % 2 ? 1 : rng() | 0x100) : 0;
        const Layout l = DrawLayout(rng);
        const uint32_t instanceNull = rng() % 6 == 0 ? 1 + rng() % 3 : 0;
        const uint32_t throwPick = rng() % 12;
        const uint32_t throwAt = throwPick < 4 ? 1 + rng() % 8 : throwPick < 6 ? 1 : 0;
        Blob out[2];
        uint32_t standCalls = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSkeletal(side);
            std::mt19937 fill(seed * 7 + 31);
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
            if (!mostDerived) LayObjectRow(l.unknown, gObj + l.face, l.part);
            gInstanceNull = instanceNull;
            Blob &b = out[side];
            void *got = nullptr;
            // the data members as each fake call sees them (the new data's AddRef, Release and SetType)
            gProbe[0] = gObj + 0x34, gProbe[1] = gObj + 0x38;
            Ended(b, [&] {
                gThrowAt = throwAt;
                got = reinterpret_cast<Construct>(Sk().construct)(gObj, nullptr, mostDerived);
            });
            if (!side) standCalls = gCalls;
            gThrowAt = 0;
            gProbe[0] = gProbe[1] = nullptr;
            b.push_back(Rec(P(got)));
            DumpObject(b, gObj, 0x80);
            DumpSkeletal(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(mostDerived ? 0 : 1);
        if (!mostDerived && (l.unknown != 0x40 || l.face != 0x48)) paths.Hit(2);
        if (instanceNull) paths.Hit(3);
        // calls counted: the base 1, then per data member PoolAlloc, Construct, Instance, SetType
        if (throwAt && throwAt <= standCalls) paths.Hit(throwAt == 1 ? 4 : throwAt <= 5 ? 5 : 6);
        else paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- the destructor and the deleting destructor ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    LoadSk(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"no data", "rotation data", "translation data", "a release stores +0x34",
                                        "a release stores +0x38", "a shifted layout", "kept (0)", "deleted (1)",
                                        "other flags", "both releases store"};
    Paths<std::size(names)> paths{names};
    const char *const what = deleting ? "deleting destructor" : "destruct";
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        const Layout l = DrawLayout(rng);
        const bool q = rng() % 4 != 0, xyz = rng() % 4 != 0;
        // the Q (1) or XYZ (2) unknown's release stores, or both (3: Q's into +0x34, XYZ's into +0x38, so the final two
        // releases both find a member and their order shows)
        const unsigned storer = rng() % 2 == 0 ? 1 + rng() % 3 : 0;
        const uint32_t storeAt = rng() % 2 ? 0x34 : 0x38;
        const uint32_t pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 4) : pick == 1 ? 1 + 4 * (rng() % 2) : rng() | 2;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSkeletal(side);
            if (deleting) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 32);
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gSelf + i, Drawn(fill()));
            LayObjectRow(l.unknown, gSelf + l.face, l.part);
            PutP(gSelf + 0x34, q ? Sh(sData0) : nullptr);
            PutP(gSelf + 0x38, xyz ? Sh(sData0 + 1) : nullptr);
            if (storer == 3) {
                gK[kDataU0].word[3] = 0x34, gK[kDataU0].word[4] = P(Sh(sData0 + 2));
                gK[kDataU0 + 1].word[3] = 0x38, gK[kDataU0 + 1].word[4] = P(Sh(sData0));
            } else if (storer) {
                Fake &u = gK[kDataU0 + storer - 1];
                u.word[3] = storeAt, u.word[4] = P(Sh(sData0 + 2));
            }
            gProbe[0] = gSelf + 0x34, gProbe[1] = gSelf + 0x38;
            Blob &b = out[side];
            void *got = nullptr;
            Ended(b, [&] {
                if (deleting) got = reinterpret_cast<Construct>(Sk().deleting)(gSelf, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(Sk().destruct)(gSelf, nullptr);
            });
            gProbe[0] = gProbe[1] = nullptr;
            b.push_back(Rec(P(got)));
            DumpObject(b, gSelf, 0x80);
            DumpSkeletal(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(!q && !xyz ? 0 : q ? 1 : 2);
        if (xyz) paths.Hit(2);
        if (storer && storer < 3 && ((storer == 1 && q) || (storer == 2 && xyz))) paths.Hit(storeAt == 0x34 ? 3 : 4);
        if (storer == 3 && q && xyz) paths.Hit(9);
        if (l.unknown != 0x40 || l.face != 0x48) paths.Hit(5);
        if (deleting) paths.Hit(6 + pick);
        else paths.hits[6] = paths.hits[7] = paths.hits[8] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(ActiveAnimSkeletal_Destruct, 0x9f7cb0) { TestDestruct(ctx, false); }
DIFF_TEST(ActiveAnimSkeletal_DeletingDestructor, 0x9f7d90) { TestDestruct(ctx, true); }

// ---- the factory ----
DIFF_TEST(ActiveAnimSkeletal_Create, 0x9f7e20)
{
    LoadSk(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"built", "operator new throws", "the constructor throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + 5000);
        const int failAt = rng() % 6 == 0 ? 1 : 0;
        const uint32_t throwAt = rng() % 3 == 0 ? 1 + rng() % 8 : 0;
        const uint32_t instanceNull = rng() % 6 == 0 ? 1 + rng() % 3 : 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSkeletal(side);
            gInstanceNull = instanceNull;
            Blob &b = out[side];
            void *got = nullptr;
            const int ended = Ended(b, [&] {
                gFailAt = failAt;
                gThrowAt = throwAt;
                got = reinterpret_cast<void *(__cdecl *)()>(Sk().create)();
            });
            if (!side) how = ended;
            gThrowAt = 0;
            b.push_back(Rec(P(got)));
            if (gBlockCount) DumpObject(b, static_cast<const uint8_t *>(gBlocks[0]), 0x54);
            DumpSkeletal(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(how == 2 ? 1 : how == 1 ? 2 : 0);
        if (!svcfx::Same(ctx, out[0], out[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
}

} // namespace
