// Differential tests for nGZSceneDBAnim::cActiveAnimLoco's lifetime (lane 261121g, row AN-6e part a): the constructor
// 0x9f98b0, the destructor 0x9f9a30, the deleting destructor 0x9f9b10, the factory 0x9faad0, and the face's
// ClearChannels 0x9fda40 (the destructor calls it directly). Fixture: tests/anim_active_loco_fx.h (the base's
// constructor, destructor and ClearChannels stood in on both sides).
#include "anim_active_loco_fx.h"

namespace {

using namespace locofx;

using Construct = void *(__fastcall *)(void *, void *, uint32_t);

// ---- the constructor ----
DIFF_TEST(ActiveAnimLoco_Construct, 0x9f98b0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"most derived", "not most derived", "a shifted layout", "the base throws",
                                        "completed", "most derived by a junk word"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t pick = rng() % 3;
        const uint32_t mostDerived = pick == 0 ? 0 : pick == 1 ? 1 : (rng() & 0xffffff00u) | (rng() % 2 ? 0 : 0x80);
        const Layout l = DrawLayout(rng);
        const bool baseThrows = rng() % 5 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco(side);
            std::mt19937 fill(seed * 7 + 31);
            for (uint32_t i = 0; i < sizeof(gLoco); i += 4) Put(gLoco + i, Drawn(fill()));
            if (!mostDerived) LayObjectRow(l);
            Blob &b = out[side];
            void *got = nullptr;
            Ended(b, [&] {
                gThrowAt = baseThrows ? 1 : 0;
                got = reinterpret_cast<Construct>(Lo().construct)(gLoco, nullptr, mostDerived);
            });
            gThrowAt = 0;
            b.push_back(Rec(P(got)));
            // (our class's tables, the compiler's, recorded as the image's of the same face: VtWord)
            for (uint32_t i = 0; i < sizeof(gLoco); i += 4) b.push_back(Rec(locofx::VtWord(Word(gLoco + i))));
            DumpLoco(b, nullptr);
            Events(b);
            EndSide(b);
        }
        paths.Hit(mostDerived ? 0 : 1);
        if (mostDerived > 1) paths.Hit(5);
        if (!mostDerived && Shifted(l)) paths.Hit(2);
        paths.Hit(baseThrows ? 3 : 4);
        if (!svcfx::Same(ctx, out[0], out[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- the destructor and the deleting destructor ----
// Paths shared by the destructor and ClearChannels tests.
enum : unsigned {
    pNoCycles, pCycles, pFull, pCycle44, pNoObjects, pSomeObjects, pAllObjects, pClearThrows, pCycleThrows,
    pRecorded, pStored44, pStoredNull44, pSwapped, pShifted, pKept, pDeleted, pOtherFlags, pLate44, pMutate44, kLifePaths
};
const char *const kLifeNames[] = {"no cycles", "cycles", "a full vector", "+0x44 set", "no slot objects",
                                  "some slot objects", "all slot objects", "ClearChannels throws",
                                  "a cycle's call throws", "slots 9 and 10 recorded", "+0x44 stored by ClearChannels",
                                  "+0x44 nulled by ClearChannels", "the vtable swapped at slot 9", "a shifted layout",
                                  "kept (0)", "deleted (1)", "other flags", "+0x44 stored by slot 10",
                                  "+0x44 stored after a fake call"};
static_assert(std::size(kLifeNames) == kLifePaths);

void MemberPaths(Paths<kLifePaths> &paths, const Members &m, const Change &c)
{
    paths.Hit(m.count ? pCycles : pNoCycles);
    if (m.count && !m.room) paths.Hit(pFull);
    if (m.cycle >= 0) paths.Hit(pCycle44);
    unsigned objects = 0;
    for (int o : m.objects) objects += o >= 0;
    paths.Hit(objects == 0 ? pNoObjects : objects == kLocoSlots ? pAllObjects : pSomeObjects);
    if (c.vt) paths.Hit(pRecorded);
    if (c.cycle >= 0) paths.Hit(pStored44);
    if (c.cycle == -1) paths.Hit(pStoredNull44);
    if (c.swap) paths.Hit(pSwapped);
    if (c.late >= 0) paths.Hit(pLate44);
    if (c.mutateAt && c.mutateCycle >= 0) paths.Hit(pMutate44);
}

void TestDestruct(difftest::Context &ctx, bool deleting)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    Paths<kLifePaths> paths{kLifeNames};
    const char *const what = deleting ? "deleting destructor" : "destruct";
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        const Layout l = DrawLayout(rng);
        const Members m = DrawMembers(rng);
        const Change c = DrawChange(rng);
        // A throw is drawn as before (the same draws, so every other value of a seed is unchanged) but not made: each
        // one this test could draw (the base's ClearChannels at call 1, the cycles' slots 34 and 2 and the recorders
        // later) is inside the face's ClearChannels, which the image's destructor frame lets leave without destroying
        // anything, while MSVC's destructor of the converted class destroys the base on that unwind. The game never
        // throws there, so the destructor tests stop drawing it (the user's rule of 2026-11-22, notes/decisions.md;
        // docs/standalone-shape.md, "Converting a hand-built class to real inheritance", Loco). ClearChannels' own
        // throws stay drawn in ActiveAnimLoco_ClearChannels below.
        const uint32_t throwPick = rng() % 6;
        const uint32_t drawnThrowAt = throwPick == 0 ? 1 : throwPick <= 2 ? 2 + rng() % 12 : 0;
        (void)drawnThrowAt;
        const uint32_t throwAt = 0;
        const uint32_t pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 4) : pick == 1 ? 1 + 4 * (rng() % 2) : rng() | 2;
        const uint32_t keepSeed = rng();
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco(side);
            if (deleting) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(cActiveAnimLoco::kSize)); });
            std::mt19937 fill(seed * 7 + 32);
            for (uint32_t i = 0; i < cActiveAnimLoco::kSize; i += 4) Put(gSelf + i, Drawn(fill()));
            LayObjectRow(l);
            LayMembers(fill, m);
            std::mt19937 keeps(keepSeed);
            DrawKeeps(keeps);
            SetChange(c);
            gProbe[0] = gSelf + 0x44, gProbe[1] = gSelf + 0x38;
            Blob &b = out[side];
            void *got = nullptr;
            uint8_t *const self = gSelf;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                if (deleting) got = reinterpret_cast<Construct>(Lo().deleting)(self, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(Lo().destruct)(self, nullptr);
            });
            if (!side) how = ended;
            gThrowAt = 0;
            gProbe[0] = gProbe[1] = nullptr;
            gMutate = nullptr;
            b.push_back(Rec(P(got)));
            // (a deleted block is kept by the recorder: its words stay readable)
            DumpLoco(b, self);
            Events(b);
            EndSide(b);
        }
        MemberPaths(paths, m, c);
        (void)how;
        // the throws are not drawn here (above): ActiveAnimLoco_ClearChannels covers them
        paths.hits[pClearThrows] = paths.hits[pCycleThrows] = 40;
        if (Shifted(l)) paths.Hit(pShifted);
        if (deleting) paths.Hit(pKept + pick);
        else paths.hits[pKept] = paths.hits[pDeleted] = paths.hits[pOtherFlags] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(ActiveAnimLoco_Destruct, 0x9f9a30) { TestDestruct(ctx, false); }
DIFF_TEST(ActiveAnimLoco_DeletingDestructor, 0x9f9b10) { TestDestruct(ctx, true); }

// ---- the face's ClearChannels, through the face's vtable copy ----
DIFF_TEST(ActiveAnimLoco_ClearChannels, 0x9fda40)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    Paths<kLifePaths> paths{kLifeNames};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed + 9000);
        const Layout l = DrawLayout(rng);
        const Members m = DrawMembers(rng);
        const Change c = DrawChange(rng);
        const uint32_t throwPick = rng() % 6;
        const uint32_t throwAt = throwPick == 0 ? 1 : throwPick <= 2 ? 2 + rng() % 12 : 0;
        // the argument: its byte drawn, junk above it
        const uint32_t release = rng() % 2 ? rng() : (rng() & 0xffffff00u) | (rng() % 2);
        const uint32_t keepSeed = rng();
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco(side);
            std::mt19937 fill(seed * 7 + 33);
            for (uint32_t i = 0; i < sizeof(gLoco); i += 4) Put(gLoco + i, Drawn(fill()));
            LayObjectRow(l);
            LayMembers(fill, m);
            // the object as the class leaves it: its primary vtable (the image's, unless the change records), the
            // face's table copy at the face, its vtordisp leading the thunk back to the body's place
            PutP(gSelf, GameAddress<void>(locofx::kVTable));
            uint8_t *const face = gSelf + l.face;
            PutP(face, gLocoFaceVt);
            Put(face - 4, uint32_t(l.face - 0x100));
            std::mt19937 keeps(keepSeed);
            DrawKeeps(keeps);
            SetChange(c);
            gProbe[0] = gSelf + 0x44, gProbe[1] = gSelf + 0x38;
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                Slot<uint32_t>(face, 11, release);
            });
            if (!side) how = ended;
            gThrowAt = 0;
            gProbe[0] = gProbe[1] = nullptr;
            gMutate = nullptr;
            DumpLoco(b, gSelf);
            Events(b);
            EndSide(b);
        }
        MemberPaths(paths, m, c);
        if (throwAt == 1) paths.Hit(pClearThrows);
        else if (how == 1) paths.Hit(pCycleThrows);
        if (l.face != 0x100) paths.Hit(pShifted);
        paths.hits[pKept] = paths.hits[pDeleted] = paths.hits[pOtherFlags] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], "clear channels", seed)) return;
    }
    paths.Check(ctx, "clear channels");
}

// ---- the factory ----
DIFF_TEST(ActiveAnimLoco_Create, 0x9faad0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"built", "operator new throws", "the constructor throws",
                                        "built, the part's row relaid"};
    Paths<std::size(names)> paths{names};
    static const int32_t kPartWords[] = {-0x14, -0x10, -0x1c};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + 5000);
        const int failAt = rng() % 4 == 0 ? 1 : 0;
        const uint32_t throwAt = rng() % 3 == 0 ? 1 : 0;
        // the part's vbptr relaid by the base to a row whose word 1 differs from the face's (-0xc)
        const int32_t partRow = rng() % 2 ? kPartWords[rng() % 3] : 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartLoco(side);
            gPartRow = partRow;
            Blob &b = out[side];
            void *got = nullptr;
            const int ended = Ended(b, [&] {
                gFailAt = failAt;
                gThrowAt = throwAt;
                got = reinterpret_cast<void *(__cdecl *)()>(Lo().create)();
            });
            if (!side) how = ended;
            gThrowAt = 0;
            b.push_back(Rec(P(got)));
            DumpLoco(b, gBlockCount ? static_cast<const uint8_t *>(gBlocks[0]) : nullptr);
            Events(b);
            EndSide(b);
        }
        paths.Hit(how == 2 ? 1 : how == 1 ? 2 : 0);
        if (how == 0 && partRow) paths.Hit(3);
        if (!svcfx::Same(ctx, out[0], out[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
}

} // namespace
