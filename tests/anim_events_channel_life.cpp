// Differential tests for nGZSceneDBAnim::cEventChannel (lane 261118l, row AN-3c): its constructor, destructors,
// factory and type id, the persist face (QueryInterface, Read, Write, the owner's root) and the channel face's AddKey
// and slots 14/15. The searches and the proxy: tests/anim_events_channel.cpp. Layouts: tests/anim_events_fixture.h
// (evfx::chan). The key list's own bodies are ours on our side (verified in row AN-3b).
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::chan;

// Three distinct face places (vbtable words 1 to 3) inside the 0x80-byte buffer, the vtordisp before each.
// An image slot without arguments, wrapped: the call logged with the fixture's probed words, then passed on.
inline void *gWrapped[3];
template <int N> uint32_t __fastcall Wrapped(void *self, void *)
{
    Ev(0x77700000u + N);
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(Word(probe)));
    return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(gWrapped[N])(self, nullptr);
}
template <int N> void Wrap(void *&slot) { gWrapped[N] = slot, slot = reinterpret_cast<void *>(&Wrapped<N>); }

void DrawPlaces(std::mt19937 &rng, int32_t (&shift)[3])
{
    int32_t places[8] = {0x1c, 0x24, 0x2c, 0x34, 0x3c, 0x44, 0x4c, 0x54};
    for (unsigned i = 8; i > 1; --i) std::swap(places[i - 1], places[rng() % i]);
    const int32_t real[3] = {0x2c, 0x1c, 0x24};
    for (unsigned i = 0; i < 3; ++i) shift[i] = places[i] - real[i];
}

// ---- Construct ----
DIFF_TEST(EventChannel_Construct, 0x9e2290)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e2290), reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventChannel_Constructor))};
    Scope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (moved faces)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() | 2) : 0;
        int32_t shift[3];
        DrawPlaces(rng, shift);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            ChannelTables(side);
            ChanVbt(0);
            ChanVbt(1, shift[0], shift[1], shift[2]);
            std::mt19937 fill(seed * 7 + 3);
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
            PutP(gObj + 4, gVbt[pick == 3 ? 1 : 0]);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](gObj, nullptr, flag); });
            b.push_back(Rec(P(result)));
            for (uint32_t i = 0; i < 0x80; i += 4) b.push_back(Rec(EventVtWord(Word(gObj + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "channel construct", seed)) return;
    }
    paths.Check(ctx, "channel construct");
}

// ---- the destructor and the deleting destructor (the object a heap block, so a delete of it is recorded) ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(deleting ? 0x9e2390 : 0x9e2330),
                          deleting ? reinterpret_cast<void *>(&nGZSceneDBAnim::cEventChannelAdapters::DeletingDestructor)
                                   : reinterpret_cast<void *>(&nGZSceneDBAnim::cEventChannelAdapters::Destruct)};
    Scope scope;
    static const char *const names[] = {"empty", "one", "many", "moved faces", "kept (0 or 4)", "deleted (1)",
                                        "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        unsigned count, room;
        DrawShape(rng, count, room);
        const bool moved = rng() % 4 == 0;
        int32_t shift[3];
        DrawPlaces(rng, shift);
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 4) : pick == 1 ? 1 + 4 * (rng() % 2) : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(0x80)); });
            ChannelTables(side);
            ChanVbt(0);
            ChanVbt(1, shift[0], shift[1], shift[2]);
            std::mt19937 fill(seed * 7 + 5);
            LayChannel(self, fill, moved ? 1 : 0);
            HeapKeys(self, fill, count, room);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(fns[side])(self, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(self, nullptr);
            });
            b.push_back(Rec(P(result)));
            DumpRefs(b);
            for (uint32_t i = 0; i < 0x80; i += 4)
                if (i < 0xc || i >= 0x18) b.push_back(Rec(EventVtWord(Word(self + i)))); // the vector's: freed state
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : 2);
        if (moved) paths.Hit(3);
        if (deleting) paths.Hit(4 + pick);
        else paths.hits[4] = paths.hits[5] = paths.hits[6] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], deleting ? "channel deleting destructor" : "channel destruct", seed))
            return;
    }
    paths.Check(ctx, deleting ? "channel deleting destructor" : "channel destruct");
}
DIFF_TEST(EventChannel_Destruct, 0x9e2330) { TestDestruct(ctx, false); }
DIFF_TEST(EventChannel_DeletingDestructor, 0x9e2390) { TestDestruct(ctx, true); }

// ---- Create and TypeId ----
DIFF_TEST(EventChannel_Create, 0x9e2520)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9e2520), reinterpret_cast<Fn>(&cEventChannel::Create)};
    Scope scope;
    static const char *const names[] = {"made", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const int failAt = seed % 3 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                result = fns[side]();
            });
            b.push_back(Rec(P(result)));
            if (how == 0 && gBlockCount)
                for (uint32_t i = 0; i < cEventChannel::kSize; i += 4)
                    b.push_back(Rec(EventVtWord(Word(static_cast<uint8_t *>(gBlocks[0]) + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(failAt);
        if (!svcfx::Same(ctx, out[0], out[1], "channel create", seed)) return;
    }
    paths.Check(ctx, "channel create");
}

DIFF_TEST(EventChannel_TypeId, 0x9e2590)
{
    using Fn = uint32_t(__cdecl *)();
    const uint32_t a = ctx.Original<Fn>(0x9e2590)(), b = cEventChannel::TypeId();
    if (a != b) ctx.Fail("channel type id: %#x original, %#x ours", a, b);
}

// ---- the persist face's QueryInterface ----
DIFF_TEST(EventChannel_QueryInterface, 0x9e2b00)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
    Scope scope;
    static const char *const names[] = {"persist iid", "channel iid", "iid 1", "iid 0x5b0aaa74", "key list iid",
                                        "other iid", "no out pointer"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0xbb11a53e, 0xfb426c63, 1, 0x5b0aaa74, 0xbb427bfe};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t riid = pick < 5 ? iids[pick] : rng();
        const bool noOut = rng() % 6 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 9);
            ChannelTables(side);
            ChanVbt(0);
            LayChannel(gObj, fill, 0);
            AreaKeys(gObj, fill, 1);
            Put(gArea, 0x5e5e5e5e);
            Wrap<0>(gVt[1][1]); // the persist face's AddRef: the out word as it finds it
            gProbe[0] = gArea;
            Blob &b = out[side];
            bool result = false;
            Ended(b, [&] {
                result = reinterpret_cast<Fn>(gVt[1][0])(gObj + 0x20, nullptr, riid,
                                                         noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result);
            b.push_back(Rec(Word(gArea)));
            DumpChannel(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 6 : pick);
        if (!svcfx::Same(ctx, out[0], out[1], "channel query", seed)) return;
    }
    paths.Check(ctx, "channel query");
}

// ---- Read: the reader's type record, then the key list's Read (each key placed through AddKey) ----
uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return 0x1234;
}
// ReadObject (slot 24: iid, &out): the next scripted key, AddRef'd as a reader gives it (never null: AddKey reads its
// time).
inline std::mt19937 gKeys;
uint32_t ReadObject(Fake *self, unsigned, const uint32_t *a)
{
    Fake *const key = KeyFake(gKeys());
    ++key->refs;
    PutP(Ptr(a[1]), key);
    return self->word[4];
}

DIFF_TEST(EventChannel_Read, 0x9e2b90)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"a record string", "no record string", "count 0", "many keys", "throws",
                                        "grow fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        KeyDraw keys;
        keys.Draw(rng);
        unsigned count, room;
        DrawShape(rng, count, room);
        const bool record = rng() % 3 != 0;
        const uint32_t reads = rng() % 4 == 0 ? 0 : 1 + rng() % 9;
        const uint32_t keySeed = rng(), typeId = rng(), version = rng() % 8, objResult = rng();
        const uint32_t throwAt = rng() % 4 == 0 ? 1 + rng() % (2 + 4 * reads) : 0;
        const int failAt = rng() % 5 == 0 ? 1 + int(rng() % 2) : 0;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 1);
            ChannelTables(side);
            ChanVbt(0);
            LayChannel(gObj, fill, 0);
            HeapKeys(gObj, fill, count, room);
            keys.Set();
            Fake &reader = gFakes[0], &string = gFakes[1];
            reader.word[0] = record ? P(&string) : 0, reader.word[1] = typeId, reader.word[2] = version;
            reader.word[4] = objResult;
            reader.Set(26, "p", 0, &ReadInfo);
            reader.Set(10, "", reads);
            reader.Set(24, "dp", 0, &ReadObject);
            gKeys.seed(keySeed);
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[1][3])(gObj + 0x20, nullptr, &reader);
            });
            if (!side) how0 = how;
            b.push_back(Rec(got));
            DumpChannel(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(record ? 0 : 1);
        if (!reads) paths.Hit(2);
        if (reads > 3) paths.Hit(3);
        if (how0 == 1) paths.Hit(4);
        if (how0 == 2) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "channel read", seed)) return;
    }
    paths.Check(ctx, "channel read");
}

// ---- Write: the type record written, then the key list's Write ----
uint32_t WriteInfo(Fake *self, unsigned, const uint32_t *a)
{
    const uint8_t *const record = static_cast<const uint8_t *>(Ptr(a[0]));
    const uint32_t s = Word(record);
    Ev(Rec(s)), Ev(Word(record + 4)), Ev(Word(record + 8));
    if (s) LogString(Ptr(s)), Ev(Word(static_cast<const uint8_t *>(Ptr(s)) + 0x1c));
    return self->word[0];
}

DIFF_TEST(EventChannel_Write, 0x9e2db0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"empty", "one", "many", "throws in the record", "throws later",
                                        "record alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed);
        unsigned count, room;
        DrawShape(rng, count, room);
        const uint32_t throwAt = rng() % 4 == 0 ? 1 + rng() % (2 + count) : 0;
        const int failAt = rng() % 6 == 0 ? 1 : 0;
        const uint32_t r0 = rng(), r1 = rng(), r2 = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 4);
            ChannelTables(side);
            ChanVbt(0);
            LayChannel(gObj, fill, 0);
            HeapKeys(gObj, fill, count, room);
            Fake &writer = gFakes[0];
            writer.word[0] = r0;
            writer.Set(28, "p", 0, &WriteInfo);
            writer.Set(10, "d", r1);
            writer.Set(25, "p", r2);
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[1][5])(gObj + 0x20, nullptr, &writer);
            });
            b.push_back(got);
            DumpChannel(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : 2);
        if (throwAt == 1 && !failAt) paths.Hit(3);
        if (throwAt > 1 && !failAt) paths.Hit(4);
        if (failAt) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "channel write", seed)) return;
    }
    paths.Check(ctx, "channel write");
}

// ---- the persist face's slot 6 (the owner's root) and the channel face's slots 14/15 (the persist face) ----
DIFF_TEST(EventChannel_OwnerRoot, 0x9e2c80)
{
    using Fn = void *(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"no owner", "an owner"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool owner = rng() % 3 != 0;
        const uint32_t root = rng(), lead = 4 * (rng() % 8);
        const uint32_t throwAt = rng() % 6 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 8);
            ChannelTables(side);
            ChanVbt(0);
            LayChannel(gObj, fill, 0);
            for (uint32_t i = 0; i < 0x40; i += 4) Put(gSrc + i, Drawn(fill()));
            // The owner gSrc: its vbptr (at + 4) to gVbt[3], whose word 1 leads to fake 2 (slot 6 the root).
            gVbt[3][0] = 0, gVbt[3][1] = int32_t(P(&gFakes[2]) - P(gSrc + 4)), gVbt[3][2] = int32_t(lead);
            PutP(gSrc + 4, gVbt[3]);
            gFakes[2].Set(6, "", root);
            if (owner) PutP(gObj + 0x18, gSrc);
            Wrap<1>(gVt[2][17]); // GetOwner: each call logged
            gThrowAt = throwAt;
            Blob &b = out[side];
            void *got = nullptr;
            Ended(b, [&] { got = reinterpret_cast<Fn>(gVt[1][6])(gObj + 0x20, nullptr); });
            b.push_back(Rec(P(got)));
            DumpChannel(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(owner);
        if (!svcfx::Same(ctx, out[0], out[1], "channel owner root", seed)) return;
    }
    paths.Check(ctx, "channel owner root");
}

DIFF_TEST(EventChannel_PersistFace, 0x9e24e0)
{
    using Fn = void *(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"slot 14", "slot 15", "moved persist face"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool slot15 = rng() % 2, moved = rng() % 2;
        const int32_t shift = moved ? 4 * int32_t(rng() % 16) - 0x18 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            ChannelTables(side);
            ChanVbt(0, 0, shift, 0);
            std::mt19937 fill(seed * 7 + 10);
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
            PutP(gObj + 4, gVbt[0]), Put(gObj + 0x24, 0), PutP(gObj + 0x28, gVt[2]);
            Blob &b = out[side];
            void *got = nullptr;
            Ended(b, [&] { got = reinterpret_cast<Fn>(gVt[2][slot15 ? 15 : 14])(gObj + 0x28, nullptr); });
            b.push_back(Rec(P(got)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(slot15);
        if (moved) paths.Hit(2);
        if (!svcfx::Same(ctx, out[0], out[1], "channel persist face", seed)) return;
    }
    paths.Check(ctx, "channel persist face");
}

// ---- AddKey (channel face slot 8): placed by time, through the primary's PushBack or Insert ----
DIFF_TEST(EventChannel_AddKey, 0x9e23d0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"empty", "pushed back", "inserted at the front", "inserted in the middle",
                                        "grown", "alloc fails", "throws", "the key's time NaN"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        KeyDraw keys;
        keys.Draw(rng);
        unsigned count, room;
        DrawShape(rng, count, room);
        const float time = rng() % 3 ? keys.time[rng() % kKeyFakes] : kTimes[rng() % std::size(kTimes)];
        const int failAt = room == 0 && rng() % 3 == 0 ? 1 : 0;
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % (2 + count) : 0;
        Blob out[2];
        int how0 = 0;
        int placed = -1;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 6);
            ChannelTables(side);
            ChanVbt(0);
            LayChannel(gObj, fill, 0);
            HeapKeys(gObj, fill, count, room);
            keys.Set();
            Wrap<2>(gVt[2][13]); // Count: logged among the keys' calls
            Fake &key = gFakes[3]; // the new key: not among the vector's
            key.SetFloat(11, time);
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[2][8])(gObj + 0x28, nullptr, &key);
            });
            if (!side) {
                how0 = how;
                for (unsigned i = 0; how == 0 && i < ListCount(gObj); ++i)
                    if (Word(static_cast<uint8_t *>(Ptr(Word(gObj + 0xc))) + 4 * i) == P(&key)) placed = int(i);
            }
            b.push_back(Rec(got));
            DumpChannel(b, gObj);
            Events(b);
            EndSide(b);
        }
        if (!count) paths.Hit(0);
        if (placed >= 0) paths.Hit(placed == int(count) ? 1 : placed == 0 ? 2 : 3);
        if (how0 == 0 && !room) paths.Hit(4);
        if (how0 == 2) paths.Hit(5);
        if (how0 == 1) paths.Hit(6);
        if (time != time) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "channel add key", seed)) return;
    }
    paths.Check(ctx, "channel add key");
}

} // namespace
