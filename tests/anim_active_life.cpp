// Differential tests for nGZSceneDBAnim::cActiveAnim's constructor and destructors (lane 261121a, row AN-6a): Construct
// 0xa288f0, Destruct 0xa289f0 and the deleting destructor 0xa28ac0. Fixture: tests/anim_active_fixture.h. The
// destructors run ClearChannels (the image's or ours, called directly) on the layouts of tests/anim_active_channels.cpp.
#include "anim_active_fixture.h"

namespace {

using namespace aafx;

// ---- Construct ----
DIFF_TEST(ActiveAnim_Construct, 0xa288f0)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"the list given", "no list given", "GetClassObject throws",
                                        "throws after the store", "a derived layout"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t unknownShift = rng() % 3 == 0 ? 8 * (rng() % 3) : 0;
        const uint32_t faceShift = unknownShift + (rng() % 3 == 0 ? 8 * (rng() % 4) : 0);
        const unsigned pick = rng() % 6;
        const uint32_t flag = rng() % 2 ? 1 : rng();
        const uint32_t result = rng() % 2 ? 1 : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 21);
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
            LeadRow(0, gObj, gObj + 0x38 + unknownShift, gObj + 0x40 + faceShift);
            PutP(gObj + 4, gRow[0]);
            Fake &fw = gF[fFramework];
            fw.word[0] = pick != 1, fw.word[1] = result, fw.word[2] = pick == 3;
            Blob &b = out[side];
            void *got = nullptr;
            Ended(b, [&] {
                gThrowAt = pick == 2 ? 1 : 0;
                got = reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t)>(Side().construct)(gObj, nullptr, flag);
            });
            b.push_back(Rec(P(got)));
            DumpAll(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick == 1 ? 1 : pick == 2 ? 2 : pick == 3 ? 3 : 0);
        if (faceShift) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- Destruct and the deleting destructor ----
// The key list's Release (slot 2) may store a list again (word 5): the destructor's last release finds it.
uint32_t KeysRelease(Fake *self, unsigned, const uint32_t *)
{
    if (self->word[5]) PutP(gSelf + 0x20, &gF[fParent]);
    return uint32_t(--self->refs);
}

void TestDestruct(difftest::Context &ctx, bool deleting)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"no channels", "channels", "held animations", "no list", "a list",
                                        "Clear empties the list", "Clear changes the list", "set again by its release",
                                        "throws", "shifted face", "kept (0)", "deleted (1)", "other flags"};
    Paths<std::size(names)> paths{names};
    const char *const what = deleting ? "deleting destructor" : "destruct";
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        ClearDraw c = DrawClear(rng, true);
        c.object.keys = rng() % 6 != 0;
        c.object.owners = rng() % 2; // both cleared by the destructor
        c.object.active = rng() % 3 ? 1 + rng() % 3 : rng();
        const unsigned clearDoes = rng() % 4; // 0, 1 nothing; 2 empties the list; 3 changes it
        const bool setAgain = rng() % 5 == 0;
        if (c.throwAt) c.throwAt = 1 + rng() % 50;
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 4) : pick == 1 ? 1 + 4 * (rng() % 2) : rng() | 2;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            if (deleting) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 22);
            LayClear(fill, c);
            Fake &k = gF[fKeys];
            k.Set(11, "", 0, &KeysClear);
            k.word[3] = clearDoes >= 2, k.word[4] = clearDoes == 2 ? 0 : P(&gF[fParent]);
            k.Set(2, "", 0, &KeysRelease);
            k.word[5] = setAgain;
            k.noThrow[2] = false;
            Blob &b = out[side];
            void *got = nullptr;
            gProbe[0] = gSelf + 0x20;
            gProbe[1] = gSelf + 0x24; // the held vector's start: freed (zeroed) before the list's last release
            const int ended = Ended(b, [&] {
                gThrowAt = c.throwAt;
                if (deleting)
                    got = reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t)>(Side().deleting)(gSelf, nullptr,
                                                                                                     flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(Side().destruct)(gSelf, nullptr);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) how = ended;
            b.push_back(Rec(P(got)));
            DumpAll(b, ended != 0);
            Events(b);
            EndSide(b);
        }
        if (how == 1) paths.Hit(8);
        else {
            paths.Hit(c.count ? 1 : 0);
            if (c.held) paths.Hit(2);
            if (!c.object.keys) paths.Hit(3);
            else {
                paths.Hit(4);
                if (clearDoes == 2) paths.Hit(5);
                if (clearDoes == 3) paths.Hit(6);
                if (setAgain && clearDoes != 2) paths.Hit(7);
            }
        }
        if (c.object.faceShift) paths.Hit(9);
        if (deleting) paths.Hit(10 + pick);
        else paths.hits[10] = paths.hits[11] = paths.hits[12] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(ActiveAnim_Destruct, 0xa289f0) { TestDestruct(ctx, false); }
DIFF_TEST(ActiveAnim_DeletingDestructor, 0xa28ac0) { TestDestruct(ctx, true); }

} // namespace
