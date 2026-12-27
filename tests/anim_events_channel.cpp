// Differential tests for nGZSceneDBAnim::cEventChannel and cEventChannelConstProxy (lane 261118l, row AN-3c): the
// searches of the channel face and the proxy (slots 18 to 22), and the proxy's own slots. The channel's lifecycle,
// persist face and AddKey: tests/anim_events_channel_life.cpp. Layouts: tests/anim_events_fixture.h (evfx::chan).
// Each body is called through the fixture's copy of its vtable (the image's thunks and adapters on both sides where
// the image keeps them).
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::chan;

// ---- slots 18 to 22 of the channel face and the proxy ----
// which: 0 FirstAfter, 1 FirstAtOrAfter, 2 FindValue, 3 FindValueText, 4 FindValueNumber.
void TestSearch(difftest::Context &ctx, int which, bool proxy)
{
    static const char *const what[2][5] = {
        {"channel first after", "channel first at or after", "channel find value", "channel find text",
         "channel find number"},
        {"proxy first after", "proxy first at or after", "proxy find value", "proxy find text", "proxy find number"}};
    const char *const test = what[proxy][which];
    Scope scope;
    static const char *const names[] = {"no keys", "one", "many", "found", "none found", "start at or past the end",
                                        "negative start", "reverse", "throws", "alloc fails", "count changed"};
    Paths<std::size(names)> paths{names};
    const bool time = which < 2;
    for (uint32_t seed = 0; seed < (which >= 3 ? 4000u : 1500u); ++seed) {
        std::mt19937 rng(seed * 10 + uint32_t(which) * 2 + proxy);
        KeyDraw keys;
        keys.Draw(rng);
        const unsigned count = rng() % 6 == 0 ? 0 : rng() % 5 == 0 ? 1 : 2 + rng() % 11;
        const float probe = rng() % 3 ? keys.time[rng() % kKeyFakes] : kTimes[rng() % std::size(kTimes)];
        const uint32_t value = rng() % 5 ? keys.value[rng() % kKeyFakes] : rng() % 4;
        const bool reverse = !time && rng() % 3 == 0;
        const uint32_t high = rng() & 0xffffff00u, low = 1 + rng() % 255;
        const uint32_t revWord = reverse ? high | low : high; // the bool's low byte only
        int32_t start;
        switch (rng() % 6) {
        case 0: start = 0; break;
        case 1: start = count ? int32_t(rng() % count) : 0; break;
        case 2: start = int32_t(count); break;
        case 3: start = int32_t(count + 1 + rng() % 3); break;
        case 4: start = time ? int32_t(0x80000000u | rng()) : -1 - int32_t(rng() % 3); break;
        default: start = reverse ? (rng() % 2 ? INT32_MAX : INT32_MIN) : int32_t(rng() % (count + 1)); break;
        }
        const std::string keyName = DrawKey(rng);
        std::string text = kProps[rng() % std::size(kProps)];
        if (rng() % 3 == 0)
            for (char &c : text) c = char(c >= 'a' && c <= 'z' ? c - 32 : c >= 'A' && c <= 'Z' ? c + 32 : c);
        const int32_t number = rng() % 5 ? kNumbers[rng() % std::size(kNumbers)] : int32_t(rng());
        const uint32_t throwAt = rng() % 4 == 0 ? 1 + rng() % (2 + count) : 0;
        const int failAt = which >= 3 && rng() % 2 == 0 ? 1 + int(rng() % 2) : 0;
        const uint32_t mutRate = rng() % 5 == 0 ? 1 + rng() % 3 : 0, mutSeed = rng();
        Blob out[2];
        int how0 = 0;
        uint32_t got0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 11);
            if (proxy) ProxyTables(side), LayProxy(fill, count);
            else ChannelTables(side), ChanVbt(0), LayChannel(gObj, fill, 0), AreaKeys(gObj, fill, count);
            keys.Set();
            std::memcpy(gText, keyName.c_str(), keyName.size() + 1);
            std::memcpy(gText + 0x100, text.c_str(), text.size() + 1);
            gThrowAt = throwAt;
            gMut.seed(mutSeed), gMutRate = mutRate, gProxyCase = proxy, gMutate = &Shorten;
            void *const self = proxy ? static_cast<void *>(gObj) : gObj + 0x28;
            void *const fn = gVt[proxy ? 0 : 2][18 + which];
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                switch (which) {
                case 0:
                case 1:
                    got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, float, uint32_t)>(fn)(
                        self, nullptr, probe, uint32_t(start));
                    break;
                case 2:
                    got = uint32_t(reinterpret_cast<int32_t(__fastcall *)(void *, void *, uint32_t, int32_t, uint32_t)>(
                        fn)(self, nullptr, value, start, revWord));
                    break;
                case 3:
                    got = uint32_t(reinterpret_cast<int32_t(__fastcall *)(void *, void *, uint32_t, const char *,
                                                                          const char *, int32_t, uint32_t)>(fn)(
                        self, nullptr, value, gText, gText + 0x100, start, revWord));
                    break;
                default:
                    got = uint32_t(reinterpret_cast<int32_t(__fastcall *)(void *, void *, uint32_t, const char *,
                                                                          int32_t, int32_t, uint32_t)>(fn)(
                        self, nullptr, value, gText, number, start, revWord));
                    break;
                }
            });
            gMutate = nullptr;
            if (!side) how0 = how, got0 = got;
            b.push_back(got);
            if (proxy) b.push_back(Rec(Word(gObj))), b.push_back(Rec(Word(gObj + 4))), b.push_back(Word(gArea + 0x84));
            else DumpChannel(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : 2);
        if (how0 == 0) paths.Hit(time ? (got0 < count ? 3 : 4) : (int32_t(got0) >= 0 ? 3 : 4));
        if (time ? uint32_t(start) >= count : start >= int32_t(count)) paths.Hit(5);
        if (!time && start < 0) paths.Hit(6);
        if (reverse) paths.Hit(7);
        if (how0 == 1) paths.Hit(8);
        if (how0 == 2) paths.Hit(9);
        if (mutRate) paths.Hit(10);
        if (time) paths.hits[6] = paths.hits[7] = 40;
        if (which < 3) paths.hits[9] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}
DIFF_TEST(EventChannel_FirstAfter, 0x9e2a20) { TestSearch(ctx, 0, false); }
DIFF_TEST(EventChannel_FirstAtOrAfter, 0x9e2980) { TestSearch(ctx, 1, false); }
DIFF_TEST(EventChannel_FindValue, 0x9e25c0) { TestSearch(ctx, 2, false); }
DIFF_TEST(EventChannel_FindValueText, 0x9e2670) { TestSearch(ctx, 3, false); }
DIFF_TEST(EventChannel_FindValueNumber, 0x9e2800) { TestSearch(ctx, 4, false); }
DIFF_TEST(EventChannelConstProxy_FirstAfter, 0xa29780) { TestSearch(ctx, 0, true); }
DIFF_TEST(EventChannelConstProxy_FirstAtOrAfter, 0xa29700) { TestSearch(ctx, 1, true); }
DIFF_TEST(EventChannelConstProxy_FindValue, 0xa293b0) { TestSearch(ctx, 2, true); }
DIFF_TEST(EventChannelConstProxy_FindValueText, 0xa29440) { TestSearch(ctx, 3, true); }
DIFF_TEST(EventChannelConstProxy_FindValueNumber, 0xa295a0) { TestSearch(ctx, 4, true); }

// ---- the proxy's constructor ----
DIFF_TEST(EventChannelConstProxy_Construct, 0xa29320)
{
    using Fn = void *(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa29320),
                       reinterpret_cast<Fn>(
                           const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventChannelConstProxy_Constructor))};
    Scope scope;
    static const char *const names[] = {"built"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 3);
            for (uint32_t i = 0; i < 0x10; i += 4) Put(gObj + i, Drawn(fill()));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](gObj, nullptr); });
            b.push_back(Rec(P(result)));
            b.push_back(Rec(side ? vtpair::ToGame(Word(gObj)) : Word(gObj)));
            for (uint32_t i = 4; i < 0x10; i += 4) b.push_back(Rec(Word(gObj + i)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(0);
        if (!svcfx::Same(ctx, out[0], out[1], "proxy construct", seed)) return;
    }
    paths.Check(ctx, "proxy construct");
}

// ---- the proxy's QueryInterface ----
uint32_t __fastcall LogAddRef(void *self, void *)
{
    Ev(0xadd0), Ev(P(self)), Ev(Word(gArea)); // the out word as the AddRef sees it
    return 7;
}

DIFF_TEST(EventChannelConstProxy_QueryInterface, 0xa29810)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
    Scope scope;
    static const char *const names[] = {"iid 1", "iid 0x5b0aaa74", "key list iid", "channel iid", "other iid",
                                        "no out pointer"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {1, 0x5b0aaa74, 0xbb427bfe, 0xfb426c63, 0xbb11a53e};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t riid = pick < 5 ? iids[pick] : rng();
        const bool noOut = rng() % 5 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 9);
            ProxyTables(side);
            gVt[0][1] = reinterpret_cast<void *>(&LogAddRef); // the AddRef logged, on both sides
            LayProxy(fill, 2);
            Put(gArea, 0x5e5e5e5e);
            Blob &b = out[side];
            bool result = false;
            Ended(b, [&] {
                result = reinterpret_cast<Fn>(gVt[0][0])(gObj, nullptr, riid,
                                                         noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            b.push_back(result);
            b.push_back(Rec(Word(gArea)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 5 : pick < 4 ? pick : 4);
        if (!svcfx::Same(ctx, out[0], out[1], "proxy query", seed)) return;
    }
    paths.Check(ctx, "proxy query");
}

// ---- GetTypeInfo, the proxy's (slot 4) and the channel persist face's (slot 4): allocations failed one at a time ----
void TestTypeInfo(difftest::Context &ctx, bool proxy)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    const char *const test = proxy ? "proxy type info" : "channel type info";
    Scope scope;
    static const char *const names[] = {"built", "first alloc fails", "second alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed * 2 + proxy);
        const int failAt = rng() % 3 ? 0 : 1 + int(rng() % (proxy ? 2 : 1));
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 2);
            if (proxy) ProxyTables(side), LayProxy(fill, 1);
            else ChannelTables(side), ChanVbt(0), LayChannel(gObj, fill, 0);
            uint8_t *const record = gArea + 0x300;
            for (uint32_t i = 0; i < 0x10; i += 4) Put(record + i, Drawn(fill()));
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                result = proxy ? reinterpret_cast<Fn>(gVt[0][4])(gObj, nullptr, record)
                               : reinterpret_cast<Fn>(gVt[1][4])(gObj + 0x20, nullptr, record);
            });
            if (!side) how0 = how;
            b.push_back(Rec(P(result)));
            for (uint32_t i = 0; i < 0x10; i += 4) b.push_back(Rec(Word(record + i)));
            if (how == 0) {
                const uint8_t *const s = static_cast<const uint8_t *>(Ptr(Word(record)));
                for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(Rec(Word(s + i)));
                LogString(s);
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(how0 == 0 ? 0 : failAt);
        if (!proxy) paths.hits[2] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}
DIFF_TEST(EventChannelConstProxy_GetTypeInfo, 0xa29870) { TestTypeInfo(ctx, true); }
DIFF_TEST(EventChannel_GetTypeInfo, 0x9e2ce0) { TestTypeInfo(ctx, false); }

// ---- the proxy's GetAt (6, 7), Count (13) and Find (12) ----
void TestProxyAccess(difftest::Context &ctx, int which)
{
    static const char *const what[] = {"proxy get at", "proxy count", "proxy find"};
    Scope scope;
    static const char *const names[] = {"no keys", "one", "many", "found", "none found", "negative start",
                                        "start at or past the end", "slot 7"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 3 + uint32_t(which));
        const unsigned count = rng() % 6 == 0 ? 0 : rng() % 5 == 0 ? 1 : 2 + rng() % 11;
        const uint32_t index = rng() % 4 ? rng() % (count + 4) : rng();
        const bool slot7 = rng() % 2;
        const int32_t j = int32_t(rng() % (count + 4)) - 3; // a record from three before the first to one past
        const unsigned keyKind = rng() % 4;                  // 0, 1 a record, 2 between records, 3 null
        int32_t start;
        switch (rng() % 5) {
        case 0: start = 0; break;
        case 1: start = -1 - int32_t(rng() % 3); break;
        case 2: start = int32_t(count + rng() % 3); break;
        default: start = count ? int32_t(rng() % count) : 0; break;
        }
        Blob out[2];
        int32_t got0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 6);
            ProxyTables(side);
            LayProxy(fill, count);
            // the count alone: sometimes 0x8000 and more (an unsigned 16-bit word)
            if (which == 1 && seed % 4 == 0) Put(gArea + 0x84, (Word(gArea + 0x84) & 0xffff0000u) | 0x8000u | (seed * 2654435761u >> 17));
            void *const key = keyKind < 2   ? static_cast<void *>(RecBase() + 14 * j)
                              : keyKind == 2 ? static_cast<void *>(RecBase() + 14 * j + 7)
                                             : nullptr;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                if (which == 0)
                    got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(gVt[0][slot7 ? 7 : 6])(
                        gObj, nullptr, index);
                else if (which == 1) got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(gVt[0][13])(gObj, nullptr);
                else
                    got = uint32_t(reinterpret_cast<int32_t(__fastcall *)(void *, void *, void *, int32_t)>(gVt[0][12])(
                        gObj, nullptr, key, start));
            });
            if (!side) got0 = int32_t(got);
            b.push_back(Rec(got));
            b.push_back(Rec(Word(gObj))), b.push_back(Rec(Word(gObj + 4)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : 2);
        if (which == 2) {
            paths.Hit(got0 >= 0 ? 3 : 4);
            if (start < 0) paths.Hit(5);
            if (start >= int32_t(count)) paths.Hit(6);
        } else paths.hits[3] = paths.hits[4] = paths.hits[5] = paths.hits[6] = 40;
        if (which == 0 && slot7) paths.Hit(7);
        if (which != 0) paths.hits[7] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what[which], seed)) return;
    }
    paths.Check(ctx, what[which]);
}
DIFF_TEST(EventChannelConstProxy_GetAt, 0xa29340) { TestProxyAccess(ctx, 0); }
DIFF_TEST(EventChannelConstProxy_Count, 0xa29800) { TestProxyAccess(ctx, 1); }
DIFF_TEST(EventChannelConstProxy_Find, 0xa29360) { TestProxyAccess(ctx, 2); }

} // namespace
