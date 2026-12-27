// Differential tests for nGZSceneDBAnim::cActiveAnimEvent's life (lane 261121f, row AN-6c): the factory 0xa0a560,
// Construct 0xa09030, Destruct 0xa092b0, the deleting destructor 0xa093e0 (primary slot 0, through the class's vtable
// copy) and the cIGZUnknown's QueryInterface 0xa0a650 (through the unknown's vtable copy: the image's vtordisp thunk,
// our adjuster). Fixture: tests/anim_active_event_fx.h. The base's Construct and Destruct run as each side has them.
#include "anim_active_event_fx.h"

namespace {

using namespace aefx;

// The framework's GetClassObject in turn: 0 the base's key list, 1 the channel, 2-5 the keys. Per ask (gClassMode):
// bit 0 stores gClassOut, bit 1 throws after.
uint32_t gClassMode[6];
void *gClassOut[6];
uint32_t SeqClassObject(Fake *self, unsigned, const uint32_t *a)
{
    const uint32_t n = self->word[3]++;
    // Narrowed (lane 261210f): the first call is the base's key list, whose out pointer is a local in ours (the member's
    // address in the image), so only its presence is compared; the class's own calls after it log theirs as records.
    self->kinds[3][2] = 'p';
    const uint32_t mode = n < 6 ? gClassMode[n] : 1;
    if (mode & 1) PutP(Ptr(a[2]), n < 6 ? gClassOut[n] : nullptr);
    if (mode & 2) {
        Ev(evThrow);
        gThrowAt = 0; // (one throw per case: a second one in the unwind would terminate the image)
        throw 7;
    }
    return self->word[1];
}

// The event keys' and the channel's slots (7 SetTime, 8 SetValue), their counts throwing when asked.
void SetMade(bool countsThrow)
{
    for (unsigned i = 0; i < 4; ++i) gX[xKey0 + i].Set(7, "d"), gX[xKey0 + i].Set(8, "d");
    for (unsigned i = 0; i < 5; ++i) gX[xChannel + i].noThrow[1] = gX[xChannel + i].noThrow[2] = !countsThrow;
}

struct ConstructDraw {
    uint32_t flag;
    unsigned layout; // flag 0: the rows laid (0-2)
    uint32_t modes[6];
    uint32_t throwAt;
    bool countsThrow;
};
ConstructDraw DrawConstruct(std::mt19937 &rng)
{
    ConstructDraw d;
    const unsigned pick = rng() % 4;
    d.flag = pick == 0 ? 0 : pick == 1 ? rng() | 2 : 1;
    d.layout = d.flag ? 0 : rng() % 3;
    for (uint32_t &m : d.modes) m = 1;
    if (rng() % 3 == 0) d.modes[1] = 0; // no channel
    if (rng() % 3 == 0) d.modes[rng() % 6] |= 2;
    if (rng() % 7 == 0) d.modes[0] = rng() % 2 ? 0 : 2;
    for (unsigned i = 2; i < 6; ++i) d.modes[i] |= 1; // (the keys are used at once: never null)
    d.throwAt = rng() % 3 == 0 ? 1 + rng() % 16 : 0;
    d.countsThrow = false; // (a Release in the constructor's unwind must not throw: the image's would terminate)
    return d;
}

// Runs the factory (create) or Construct on gSelf; returns how it ended.
int RunConstruct(difftest::Context &ctx, Blob &b, const ConstructDraw &d, bool create, int side, uint32_t seed)
{
    StartEvent(side);
    std::mt19937 fill(seed * 5 + 31);
    LayEvent(fill, d.layout, false);
    if (d.flag && !create) Put(gSelf + 4, Drawn(fill())); // laid by the constructor
    Fake &fw = gF[fFramework];
    fw.Set(3, "ddo", 0, &SeqClassObject);
    fw.word[1] = fill() % 2 ? 0 : fill();
    for (unsigned i = 0; i < 6; ++i) gClassMode[i] = d.modes[i];
    gClassOut[0] = &gF[fKeys], gClassOut[1] = &gX[xChannel];
    for (unsigned i = 0; i < 4; ++i) gClassOut[2 + i] = &gX[xKey0 + i];
    SetMade(d.countsThrow);
    gProbe[0] = gSelf + 0x3c, gProbe[1] = gSelf + 0x4c;
    void *got = nullptr;
    using Make = void *(__cdecl *)();
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const int how = Ended(b, [&] {
        gThrowAt = d.throwAt;
        if (create)
            got = side ? cActiveAnimEvent::Create() : ctx.Original<Make>(0xa0a560)();
        else
            got = (side ? reinterpret_cast<Ctor>(OurConstructor()) : ctx.Original<Ctor>(0xa09030))(
                gSelf, nullptr, d.flag);
    });
    gProbe[0] = gProbe[1] = nullptr;
    b.push_back(Rec(P(got)));
    if (create) {
        for (unsigned i = 0; i < gBlockCount; ++i)
            if (BlockSizeAt(i) == cActiveAnimEvent::kSize && how == 0) DumpObject(b, static_cast<uint8_t *>(gBlocks[i]), 0x78);
    } else {
        DumpObject(b);
    }
    DumpX(b);
    Events(b);
    EndSide(b);
    return how;
}

DIFF_TEST(ActiveAnimEvent_Construct, 0xa09030)
{
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "not (0)",        "a moved row",
                                        "no channel",       "throws: base list", "throws: channel", "throws: a key",
                                        "throws: a key's slot", "completes"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1400; ++seed) {
        std::mt19937 rng(seed);
        const ConstructDraw d = DrawConstruct(rng);
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            const int ended = RunConstruct(ctx, out[side], d, false, side, seed);
            if (!side) how = ended;
        }
        paths.Hit(d.flag == 1 ? 0 : d.flag ? 1 : 2);
        if (d.layout) paths.Hit(3);
        if (!(d.modes[1] & 1)) paths.Hit(4);
        if (how) {
            // which call threw: from the events of the original side
            unsigned ask = 6;
            for (unsigned i = 0; i < 6; ++i)
                if (d.modes[i] & 2) {
                    ask = i;
                    break;
                }
            if (d.throwAt == 0 && ask < 6) paths.Hit(ask == 0 ? 5 : ask == 1 ? 6 : 7);
            else paths.Hit(8);
        } else {
            paths.Hit(9);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

DIFF_TEST(ActiveAnimEvent_Create, 0xa0a560)
{
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"made", "the constructor throws", "operator new fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + 7000);
        ConstructDraw d = DrawConstruct(rng);
        d.flag = 1, d.layout = 0;
        const bool failNew = rng() % 6 == 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Blob &b = out[side];
            const int ended = [&] {
                StartEvent(side);
                std::mt19937 fill(seed * 5 + 31);
                LayEvent(fill, 0, false);
                Fake &fw = gF[fFramework];
                fw.Set(3, "ddo", 0, &SeqClassObject);
                for (unsigned i = 0; i < 6; ++i) gClassMode[i] = d.modes[i];
                gClassOut[0] = &gF[fKeys], gClassOut[1] = &gX[xChannel];
                for (unsigned i = 0; i < 4; ++i) gClassOut[2 + i] = &gX[xKey0 + i];
                SetMade(d.countsThrow);
                if (failNew) gFailAt = 1;
                void *got = nullptr;
                const int e = Ended(b, [&] {
                    gThrowAt = d.throwAt;
                    got = side ? cActiveAnimEvent::Create() : ctx.Original<void *(__cdecl *)()>(0xa0a560)();
                });
                b.push_back(Rec(P(got)));
                if (e == 0 && gBlockCount) DumpObject(b, static_cast<uint8_t *>(gBlocks[0]), 0x78);
                DumpX(b);
                Events(b);
                EndSide(b);
                return e;
            }();
            if (!side) how = ended;
        }
        paths.Hit(how == 0 ? 0 : how == 1 ? 1 : 2);
        if (!svcfx::Same(ctx, out[0], out[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
}

// ---- Destruct and the deleting destructor ----
// A member's Release storing a word back into a member (word 0 the address, word 1 the value).
uint32_t StoreBack(XFake *self, unsigned, const uint32_t *)
{
    if (self->word[0]) Put(static_cast<uint8_t *>(Ptr(self->word[0])), self->word[1]);
    self->word[0] = 0;
    return uint32_t(--self->refs);
}

void TestDestruct(difftest::Context &ctx, bool deleting)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"no channel", "a channel", "a null key", "all keys", "stored back",
                                        "no key list", "a moved row", "kept (0)",
                                        "deleted (1)", "other flags", "two stored back"};
    Paths<std::size(names)> paths{names};
    const char *const what = deleting ? "deleting destructor" : "destruct";
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed * 2 + deleting + 9000);
        const unsigned layout = rng() % 4 == 0 ? 1 + rng() % 2 : 0;
        const bool channel = rng() % 4 != 0;
        bool keys[4];
        bool anyNull = false;
        for (bool &k : keys) k = rng() % 5 != 0, anyNull |= !k;
        const bool storeBack = rng() % 3 == 0;
        const unsigned storeFrom = rng() % 5, storeInto = rng() % 5; // 0 the channel, 1-4 the keys
        // a second store-back (another source, into another key), so the second pass's release order shows
        const bool storeTwo = storeBack && rng() % 2;
        const unsigned storeFrom2 = (storeFrom + 1 + rng() % 4) % 5;
        unsigned storeInto2 = 1 + rng() % 4;
        if (storeInto2 == storeInto) storeInto2 = 1 + storeInto2 % 4;
        const bool keyList = rng() % 5 != 0;
        // No member's Release throws (lane 261122g). The destructor is the C++ one now, and MSVC 14.40 destroys the base
        // (~cActiveAnim) when a destructor's body throws; the image's 0xa092b0 frame has no unwind actions, so it leaves
        // the base as it was. C++ can't express the image's form, and no caller can produce the state: the members hold
        // only what the constructor made, a cEventChannel (+0x3c) and cEventKeys (+0x40..+0x4c) (src/sg/cEventChannel.h,
        // src/sg/cEventKey.h, ours), whose Release is a count and a delete that does not throw.
        (void)(rng() % 4); // (the draw kept, so most cases keep their other values)
        const bool countsThrow = false;
        const uint32_t throwAt = 0;
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 4) : pick == 1 ? 1 + 4 * (rng() % 2) : rng() | 2;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartEvent(side);
            if (deleting) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 23);
            LayEvent(fill, layout, true);
            PutP(gSelf, GameAddress<void>(kEvVt));
            gEvVt[0] = side ? reinterpret_cast<void *>(&cActiveAnimEventAdapters::DeletingDestructor) : ImageSlot(kEvVt, 0);
            Put(gSelf + 0x3c, channel ? P(&gX[xChannel]) : 0);
            for (unsigned i = 0; i < 4; ++i) Put(gSelf + 0x40 + 4 * i, keys[i] ? P(&gX[xKey0 + i]) : 0);
            if (!keyList) Put(gSelf + 0x20, 0);
            for (unsigned i = 0; i < 5; ++i) {
                XFake &f = gX[xChannel + i];
                f.noThrow[1] = f.noThrow[2] = !countsThrow;
            }
            // (the stored-back member's release, in the members' own destructors, terminates the image if it throws)
            gX[xExtra].noThrow[2] = gX[xRequest].noThrow[2] = true;
            // (a throw out of the base's Destruct terminates the image: only the members' Releases throw)
            for (Fake &f : gF) std::fill(std::begin(f.noThrow), std::end(f.noThrow), true);
            if (storeBack) {
                XFake &f = gX[xChannel + storeFrom];
                f.Set(2, "", 0, &StoreBack);
                f.noThrow[2] = !countsThrow;
                f.word[0] = P(gSelf + 0x3c + 4 * storeInto), f.word[1] = P(&gX[xExtra]);
            }
            if (storeTwo) {
                XFake &f = gX[xChannel + storeFrom2];
                f.Set(2, "", 0, &StoreBack);
                f.noThrow[2] = !countsThrow;
                f.word[0] = P(gSelf + 0x3c + 4 * storeInto2), f.word[1] = P(&gX[xRequest]);
            }
            Blob &b = out[side];
            void *got = nullptr;
            gProbe[0] = gSelf + 0x3c, gProbe[1] = gSelf + 0x40 + 4 * (seed % 4);
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                if (deleting)
                    got = reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t)>(gEvVt[0])(gSelf, nullptr, flags);
                else
                    (side ? reinterpret_cast<void(__fastcall *)(void *, void *)>(&cActiveAnimEventAdapters::Destruct)
                          : ctx.Original<void(__fastcall *)(void *, void *)>(0xa092b0))(gSelf, nullptr);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) how = ended;
            b.push_back(Rec(P(got)));
            if (!(deleting && ended == 0 && (flags & 1))) DumpObject(b);
            DumpX(b);
            Events(b);
            EndSide(b);
        }
        if (!how) {
            paths.Hit(channel ? 1 : 0);
            paths.Hit(anyNull ? 2 : 3);
            const bool stored = storeBack && (storeFrom == 0 ? channel : keys[storeFrom - 1]);
            if (stored) paths.Hit(4);
            if (stored && storeTwo && (storeFrom2 == 0 ? channel : keys[storeFrom2 - 1])) paths.Hit(10);
            if (!keyList) paths.Hit(5);
        }
        if (layout) paths.Hit(6);
        if (deleting) paths.Hit(7 + pick);
        else paths.hits[7] = paths.hits[8] = paths.hits[9] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(ActiveAnimEvent_Destruct, 0xa092b0) { TestDestruct(ctx, false); }
DIFF_TEST(ActiveAnimEvent_DeletingDestructor, 0xa093e0) { TestDestruct(ctx, true); }

// ---- QueryInterface ----
DIFF_TEST(ActiveAnimEvent_QueryInterface, 0xa0a650)
{
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"its own iid", "the base's unknown", "the base's face", "another iid",
                                        "no out pointer", "a moved unknown", "the unknown a fake", "the count throws"};
    Paths<std::size(names)> paths{names};
    static const uint32_t kIids[] = {0xc8ebff47, 1, 0x5b008a36};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed + 11000);
        const unsigned layout = rng() % 4;
        const unsigned iidPick = rng() % 5;
        const uint32_t riid = iidPick < 3 ? kIids[iidPick] : iidPick == 3 ? rng() : 0xc8ebff47 ^ (1u << rng() % 32);
        const bool noOut = rng() % 6 == 0;
        const bool countThrows = layout == 3 && rng() % 3 != 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartEvent(side);
            std::mt19937 fill(seed * 3 + 5);
            LayEvent(fill, layout, true);
            gX[xUnk].noThrow[1] = !countThrows;
            uint8_t *const unknown = UnknownOf(layout == 3 ? 0 : layout);
            Put(gArea + 0x300, Drawn(fill()));
            Blob &b = out[side];
            uint32_t got = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = countThrows ? 1 : 0;
                got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, void *)>(gEvUnkVt[0])(
                    unknown, nullptr, riid, noOut ? nullptr : gArea + 0x300);
            });
            if (!side) how = ended;
            b.push_back(got & 0xff);
            b.push_back(Rec(Word(gArea + 0x300)));
            DumpObject(b);
            DumpX(b);
            Events(b);
            EndSide(b);
        }
        if (noOut) paths.Hit(4);
        else paths.Hit(iidPick < 3 ? iidPick : 3);
        if (layout == 1 || layout == 2) paths.Hit(5);
        if (layout == 3) paths.Hit(6);
        if (how) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

} // namespace
