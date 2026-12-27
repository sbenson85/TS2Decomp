// Differential tests for nGZSceneDBAnim::cActiveAnim's small bodies (lane 261121a, row AN-6a): IsActive, FindChannel,
// QueryInterface, cChannelUber::SetActiveAnim, the event key list forwarders and FindOwnerIndexFrom. Fixture:
// tests/anim_active_fixture.h. Each body is called directly (the face's with this = object + 0x40, the unknown's with
// object + 0x38), the image's on one side and ours on the other.
#include "anim_active_fixture.h"

namespace {

using namespace aafx;

// ---- IsActive (face slot 14) ----
DIFF_TEST(ActiveAnim_IsActive, 0xa28cb0)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"active (1)", "active (other)", "held (0)", "held (1)", "held (other)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        ObjectDraw d;
        const unsigned pick = rng() % 5;
        d.active = pick == 0 ? 1 : pick == 1 ? rng() | 0x100 : 0;
        d.hold = rng() % 3 == 0 ? 0 : rng() % 2 ? 1 : rng();
        Blob out[2];
        uint32_t got[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 1);
            LayObject(fill, d);
            Blob &b = out[side];
            Ended(b, [&] { got[side] = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(Side().isActive)(Face(), nullptr); });
            b.push_back(got[side]);
            DumpAll(b, false);
            Events(b);
            EndSide(b);
        }
        if (d.active) paths.Hit(d.active == 1 ? 0 : 1);
        else paths.Hit(got[0] == 0 ? 2 : got[0] == 1 ? 3 : 4);
        if (!svcfx::Same(ctx, out[0], out[1], "is active", seed)) return;
    }
    paths.Check(ctx, "is active");
}

// ---- FindChannel (face slot 15): among the first ChannelCount channels (the real face's count) ----
DIFF_TEST(ActiveAnim_FindChannel, 0xa28c70)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"found first", "found later", "not found", "no channels", "count short of the vector",
                                        "count throws", "null asked"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        ObjectDraw d;
        d.shellFace = rng() % 3 == 0;
        const unsigned count = rng() % 6 == 0 ? 0 : 1 + rng() % 7, room = rng() % 3;
        uint8_t order[8];
        for (unsigned i = 0; i < count; ++i) order[i] = uint8_t(rng() % kChannels);
        const unsigned shortCount = count ? rng() % (count + 1) : 0;
        const bool nullAsked = rng() % 8 == 0;
        const unsigned asked = rng() % kChannels;
        const uint32_t throwAt = d.shellFace && rng() % 6 == 0 ? 1 : 0;
        Blob out[2];
        int32_t got[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 2);
            LayObject(fill, d);
            LayChannels(fill, count, room, order);
            gF[fFace].Set(16, "", shortCount);
            Blob &b = out[side];
            void *const channel = nullAsked ? nullptr : Channel(asked);
            gThrowAt = throwAt;
            Ended(b, [&] {
                got[side] = reinterpret_cast<int32_t(__fastcall *)(void *, void *, void *)>(Side().findChannel)(Face(), nullptr,
                                                                                                         channel);
            });
            b.push_back(uint32_t(got[side]));
            DumpAll(b);
            Events(b);
            EndSide(b);
        }
        if (throwAt) paths.Hit(5);
        else if (got[0] == 0) paths.Hit(0);
        else if (got[0] > 0) paths.Hit(1);
        else paths.Hit((d.shellFace ? shortCount : count) == 0 ? 3 : 2);
        if (d.shellFace && shortCount < count && !throwAt) paths.Hit(4);
        if (nullAsked) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "find channel", seed)) return;
    }
    paths.Check(ctx, "find channel");
}

// ---- QueryInterface (the unknown's slot 0) ----
DIFF_TEST(ActiveAnim_QueryInterface, 0xa28d90)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"the unknown", "the face", "other iid", "no out pointer", "the image's unknown",
                                        "a fake unknown", "AddRef throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        ObjectDraw d;
        d.shellFace = rng() % 3 == 0;
        const unsigned pick = rng() % 3;
        const uint32_t iid = pick == 0 ? 1 : pick == 1 ? 0x5b008a36 : rng() % 2 ? rng() : rng() % 2 ? 0 : 0xfd558ff3;
        const bool noOut = rng() % 6 == 0;
        const bool fakeUnknown = rng() % 2 == 0;
        const uint32_t throwAt = fakeUnknown && rng() % 6 == 0 ? 1 : 0;
        Blob out[2];
        uint32_t got[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 3);
            LayObject(fill, d);
            if (fakeUnknown)
                LeadRow(0, gObj, &gF[fUnknown], d.shellFace ? static_cast<const void *>(Shell(sFace)) : Face());
            gF[fUnknown].noThrow[1] = false;
            Put(gArea + 0x300, Drawn(fill()));
            Blob &b = out[side];
            gThrowAt = throwAt;
            Ended(b, [&] {
                got[side] = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, void *)>(Side().qi)(
                                UnknownAt(), nullptr, iid, noOut ? nullptr : gArea + 0x300) &
                            0xff;
            });
            b.push_back(got[side]);
            b.push_back(Rec(Word(gArea + 0x300)));
            DumpAll(b, false);
            Events(b);
            EndSide(b);
        }
        if (noOut) paths.Hit(3);
        else paths.Hit(pick == 0 ? 0 : pick == 1 ? 1 : 2);
        if (!noOut && pick < 2) paths.Hit(fakeUnknown ? 5 : 4);
        if (throwAt && !noOut && pick < 2) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// ---- cChannelUber::SetActiveAnim ----
DIFF_TEST(ActiveAnim_ChannelSetActiveAnim, 0xa26700)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"null", "the object's face", "a shell face", "linked", "not linked (0)",
                                        "not linked (high bits)", "QueryInterface throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const unsigned target = rng() % 5 == 0 ? 0 : 1 + rng() % 2;
        const unsigned answer = rng() % 3;
        const uint32_t result = answer == 0 ? 1 + (rng() % 2 ? 0 : rng() << 8) : answer == 1 ? 0 : (1 + rng() % 0xff) << 8;
        const bool write = answer == 0 || rng() % 2;
        const uint32_t throwAt = target && rng() % 7 == 0 ? 1 : 0;
        const unsigned which = rng() % kChannels;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 4);
            ObjectDraw d;
            LayObject(fill, d);
            LayChannel(which, fill, DrawChannel(fill));
            Fake &u = gF[fUnknown];
            u.word[0] = result, u.word[1] = P(Shell(sLink)), u.word[2] = write;
            void *const face = target == 0 ? nullptr : target == 1 ? static_cast<void *>(Face()) : Shell(sFace);
            Blob &b = out[side];
            gThrowAt = throwAt;
            Ended(b, [&] {
                reinterpret_cast<void(__fastcall *)(void *, void *, void *)>(Side().setAnim)(Channel(which), nullptr, face);
            });
            DumpAll(b, false);
            Events(b);
            EndSide(b);
        }
        paths.Hit(target);
        if (target && !throwAt) paths.Hit(answer == 0 ? 3 : answer == 1 ? 4 : 5);
        if (throwAt) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "channel set active anim", seed)) return;
    }
    paths.Check(ctx, "channel set active anim");
}

// ---- the event key list forwarders (primary slots 1-4, 6-8) ----
// Covers all seven: PushBack 0xa28b00, RemoveAt 0xa28e00, EraseFrom 0xa28e10, Clear 0xa28df0, GetAt 0xa28c50,
// Find 0xa28c60, Count 0xa28cc0 (the fixture's keyRvas, in the order of `which`).
DIFF_TEST(ActiveAnim_EventKeys, 0xa28b00)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"push back", "remove at", "erase from", "clear", "get at", "find", "count",
                                        "the list throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const unsigned which = seed % 7;
        const uint32_t a = rng() % 3 == 0 ? 0 : rng() % 2 ? rng() % 8 : rng();
        const uint32_t start = rng() % 2 ? 0 : rng();
        const uint32_t result = rng();
        const bool nullKey = rng() % 4 == 0;
        const uint32_t throwAt = rng() % 6 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 5);
            ObjectDraw d;
            LayObject(fill, d);
            static const unsigned slots[7] = {8, 9, 10, 11, 7, 12, 13};
            gF[fKeys].ret[slots[which]] = result;
            void *const key = nullKey ? nullptr : &gF[fAnim0 + a % kAnims];
            void *const fn = Side().keys[which];
            Blob &b = out[side];
            uint32_t got = 0;
            gThrowAt = throwAt;
            Ended(b, [&] {
                switch (which) {
                case 0: got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, void *)>(fn)(gObj, nullptr, key); break;
                case 1:
                case 2: reinterpret_cast<void(__fastcall *)(void *, void *, uint32_t)>(fn)(gObj, nullptr, a); break;
                case 3: reinterpret_cast<void(__fastcall *)(void *, void *)>(fn)(gObj, nullptr); break;
                case 4: got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fn)(gObj, nullptr, a); break;
                case 5:
                    got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, void *, uint32_t)>(fn)(gObj, nullptr, key,
                                                                                                         start);
                    break;
                default: got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fn)(gObj, nullptr); break;
                }
            });
            if (which == 0 || which >= 4) b.push_back(got);
            DumpAll(b, false);
            Events(b);
            EndSide(b);
        }
        paths.Hit(which);
        if (throwAt) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "event keys", seed)) return;
    }
    paths.Check(ctx, "event keys");
}

// ---- FindOwnerIndexFrom (0xa28cd0) ----
inline uint32_t gElement[8];
uint32_t ListAt(Fake *, unsigned, const uint32_t *a) { return gElement[a[0] & 7]; }

DIFF_TEST(ActiveAnim_FindOwnerIndexFrom, 0xa28cd0)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"no list", "start negative", "start past the count", "found", "not found",
                                        "an element is the face itself", "a held vector empty", "a step throws",
                                        "found at the start"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        ObjectDraw d;
        d.shellFace = rng() % 4 == 0;
        d.owners = rng() % 8 != 0;
        const unsigned count = rng() % 7;
        const int32_t start = rng() % 8 == 0 ? -1 - int32_t(rng() % 3) : rng() % 8 == 0 ? int32_t(count + rng() % 3)
                                                                                         : int32_t(rng() % (count + 1));
        uint8_t elements[8], heldCount[kAnims], held[kAnims][8];
        bool nullVector[kAnims];
        for (unsigned i = 0; i < 8; ++i) elements[i] = uint8_t(rng() % 6 == 0 ? kAnims : rng() % kAnims);
        for (unsigned k = 0; k < kAnims; ++k) {
            heldCount[k] = uint8_t(rng() % 4 == 0 ? 0 : 1 + rng() % 6);
            nullVector[k] = heldCount[k] == 0 && rng() % 2;
            for (unsigned j = 0; j < 8; ++j) held[k][j] = uint8_t(rng() % 5 == 0 ? kAnims : rng() % kAnims);
        }
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % 8 : 0;
        Blob out[2];
        int32_t got[2] = {};
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 6);
            LayObject(fill, d);
            const uint32_t face = d.shellFace ? P(Shell(sFace)) : P(Face());
            for (unsigned i = 0; i < 8; ++i) gElement[i] = elements[i] == kAnims ? face : P(&gF[fAnim0 + elements[i]]);
            gF[fList].Set(14, "", count);
            gF[fList].Set(5, "d", 0, &ListAt);
            for (unsigned k = 0; k < kAnims; ++k) {
                uint8_t *const v = gArea + 0x200 + 0x10 * k;
                uint8_t *const entries = gArea + 0x280 + 0x20 * k;
                for (unsigned j = 0; j < 8; ++j)
                    Put(entries + 4 * j, j < heldCount[k] ? (held[k][j] == kAnims ? face : P(&gF[fAnim0 + held[k][j]]))
                                                          : Drawn(fill()));
                PutP(v, nullVector[k] ? nullptr : entries);
                PutP(v + 4, nullVector[k] ? nullptr : entries + 4 * heldCount[k]);
                Put(v + 8, Drawn(fill()));
                gF[fAnim0 + k].word[0] = P(v);
            }
            Blob &b = out[side];
            gThrowAt = throwAt;
            const int ended = Ended(b, [&] {
                got[side] = reinterpret_cast<int32_t(__fastcall *)(void *, void *, int32_t)>(Side().findOwner)(gObj, nullptr,
                                                                                                        start);
            });
            if (!side) how = ended;
            b.push_back(uint32_t(got[side]));
            DumpAll(b, false);
            Events(b);
            EndSide(b);
        }
        const bool threw = how == 1;
        if (!d.owners) paths.Hit(0);
        else if (threw) paths.Hit(7);
        else if (start < 0) paths.Hit(1);
        else if (start >= int32_t(count)) paths.Hit(2);
        else if (got[0] >= 0) paths.Hit(got[0] == start ? 8 : 3);
        else paths.Hit(4);
        if (d.owners && !threw && start >= 0 && start < int32_t(count)) {
            for (int32_t i = start; i < int32_t(count); ++i) {
                if (elements[i] == kAnims) paths.Hit(5);
                else if (!heldCount[elements[i]]) paths.Hit(6);
                if (got[0] == i) break;
            }
        }
        if (!svcfx::Same(ctx, out[0], out[1], "find owner index from", seed)) return;
    }
    paths.Check(ctx, "find owner index from");
}

} // namespace
