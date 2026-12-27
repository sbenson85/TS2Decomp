// Differential tests for nGZSceneDBAnim::cEventKeyList (lane 261118k, row AN-3b): its constructor, destructors, primary
// PushBack and Insert, and the face's slots. Fixture: tests/anim_events_fixture.h. The keys are fakes 4 to 11 (their
// AddRef and Release logged, never throwing); the face slots are called through the fixture's copy of the face vtable.
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using nGZSceneDBAnim::cEventKeyList;
using nGZSceneDBAnim::cEventKeyListAdapters;

constexpr unsigned kFirstKey = 4, kKeyFakes = 8;

// gVt[2] the list's primary table, gVt[3] its face's (slots 6, 7 GetAt and 13 Count the image's on both sides).
void ListTables(int side)
{
    using A = cEventKeyListAdapters;
    const auto at = [](auto fn) { return reinterpret_cast<void *>(fn); };
    CopyVt(2, kListVt, 3, side, {{0, at(&A::DeletingDestructor)}, {1, at(&A::Append)}, {2, at(&A::Insert)}});
    CopyVt(3, kListFaceVt, kListFaceSlots, side,
           {{0, at(&A::QueryInterface)}, {3, at(&A::Read)}, {4, at(&A::GetTypeInfo)}, {5, at(&A::Write)},
            {8, at(&A::PushBack)}, {9, at(&A::RemoveAt)}, {10, at(&A::EraseFrom)}, {11, at(&A::Clear)},
            {12, at(&A::Find)}});
}

Fake *KeyFake(unsigned i) { return &gFakes[kFirstKey + i % kKeyFakes]; }

// The alternate face fake 3 (where vbtable 2 leads): slot 8 PushBack logged, 13 Count its word 0, 6 GetAt a key fake.
uint32_t AltCount(Fake *self, unsigned, const uint32_t *) { return self->word[0]; }
uint32_t AltGetAt(Fake *, unsigned, const uint32_t *a) { return P(KeyFake(a[0])); }
void AltFace()
{
    Fake &f = gFakes[3];
    f.Set(8, "p", 0x8888);
    f.Set(13, "", 0, &AltCount);
    f.Set(6, "d", 0, &AltGetAt);
}

// The case's list at `self`: tables the copies, vbptr gVbt[vbt] (0 real, 1 shifted, 2 leading from gObj to fake 3).
void BeginList(int side, std::mt19937 &fill, uint8_t *self, unsigned vbt, int32_t shift, unsigned count, unsigned room)
{
    ListTables(side);
    MakeVbt(0, kListVbt, 0);
    MakeVbt(1, kListVbt, shift);
    MakeVbt(2, kListVbt, 0, self, &gFakes[3]);
    AltFace();
    Fake *keys[kKeyFakes];
    for (unsigned i = 0; i < kKeyFakes; ++i) keys[i] = KeyFake(i);
    LayList(self, fill, vbt, count, room, keys, kKeyFakes);
}
// The list's words as records (pointer or not: a drawn word matches no range), its keys and the fakes' counts.
void DumpAll(Blob &b, const uint8_t *self, uint32_t bytes = 0x80)
{
    for (uint32_t i = 0; i < bytes; i += 4) b.push_back(Rec(Word(self + i)));
    DumpList(b, self);
    DumpRefs(b);
}
uint8_t *ListFace() { return gObj + 0x1c; }

// Draws a list's count and spare room: empty (null words or a block), one, many, at capacity (room 0).
void DrawShape(std::mt19937 &rng, unsigned &count, unsigned &room)
{
    switch (rng() % 5) {
    case 0: count = 0, room = rng() % 2 ? 0 : 1 + rng() % 3; break;
    case 1: count = 1, room = rng() % 3; break;
    case 2: count = 2 + rng() % 7, room = 0; break;
    default: count = 2 + rng() % 12, room = rng() % 4; break;
    }
}

// ---- Construct ----
DIFF_TEST(EventKeyList_Construct, 0x9e1a30)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e1a30),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventKeyList_Constructor))};
    Scope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (shifted table)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() | 2) : 0;
        const int32_t shift = pick == 3 ? int32_t(4 * (int32_t(rng() % 12) - 4)) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            ListTables(side);
            MakeVbt(0, kListVbt, 0);
            MakeVbt(1, kListVbt, shift);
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
        if (!svcfx::Same(ctx, out[0], out[1], "list construct", seed)) return;
    }
    paths.Check(ctx, "list construct");
}

// ---- the destructor and the deleting destructor (the object a heap block, so a delete of it can be recorded) ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(deleting ? 0x9e1ac0 : 0x9e1a90),
                          deleting ? reinterpret_cast<void *>(&cEventKeyListAdapters::DeletingDestructor)
                                   : reinterpret_cast<void *>(&cEventKeyListAdapters::Destruct)};
    Scope scope;
    static const char *const names[] = {"empty", "one", "many", "shifted table", "kept (0 or 4)", "deleted (1)",
                                        "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        unsigned count, room;
        DrawShape(rng, count, room);
        const bool shifted = rng() % 4 == 0;
        const int32_t shift = int32_t(4 * (1 + rng() % 12));
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 4) : pick == 1 ? 1 + 4 * (rng() % 2) : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 5);
            BeginList(side, fill, self, shifted ? 1 : 0, shift, count, room);
            Blob &b = out[side];
            void *result = nullptr;
            gProbe[0] = self; // the vtable word as the keys' releases find it (ours stamped: our tables, mapped)
            gProbeMap = &EventVtWord;
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(fns[side])(self, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(self, nullptr);
            });
            gProbe[0] = nullptr;
            gProbeMap = nullptr;
            b.push_back(Rec(P(result)));
            DumpRefs(b);
            for (uint32_t i = 0; i < 0x80; i += 4) // the vector's words are freed state
                if (i < 0xc || i >= 0x18) b.push_back(Rec(EventVtWord(Word(self + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : 2);
        if (shifted) paths.Hit(3);
        if (deleting) paths.Hit(4 + pick);
        else paths.hits[4] = paths.hits[5] = paths.hits[6] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], deleting ? "list deleting destructor" : "list destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "list deleting destructor" : "list destruct");
}
DIFF_TEST(EventKeyList_Destruct, 0x9e1a90) { TestDestruct(ctx, false); }
DIFF_TEST(EventKeyList_DeletingDestructor, 0x9e1ac0) { TestDestruct(ctx, true); }

// ---- PushBack (primary slot 1 and face slot 8) and Insert (primary slot 2) ----
void TestAdd(difftest::Context &ctx, int which)
{
    static const char *const what[] = {"list push back", "list face push back", "list insert"};
    static const uint32_t rvas[] = {0x9e1ca0, 0x9e1af0, 0x9e1c10};
    Scope scope;
    static const char *const names[] = {"a key", "null", "room left", "grown", "alloc fails", "at the front",
                                        "at the end", "in the middle"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 3 + uint32_t(which));
        unsigned count, room;
        DrawShape(rng, count, room);
        const bool null = rng() % 5 == 0;
        const unsigned keyIndex = rng() % kKeyFakes;
        const int failAt = room == 0 && rng() % 3 == 0 ? 1 : 0;
        const uint32_t index = count ? (rng() % 3 == 0 ? 0 : rng() % 3 == 0 ? count : rng() % (count + 1)) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 6);
            BeginList(side, fill, gObj, 0, 0, count, room);
            cIGZUnknown *const key = null ? nullptr : reinterpret_cast<cIGZUnknown *>(KeyFake(keyIndex));
            Blob &b = out[side];
            uint32_t got = 0;
            (void)rvas;
            Ended(b, [&] {
                gFailAt = failAt;
                if (which == 0)
                    got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, void *)>(gVt[2][1])(gObj, nullptr,
                                                                                                     key);
                else if (which == 1)
                    got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, void *)>(gVt[3][8])(ListFace(),
                                                                                                     nullptr, key);
                else
                    got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, void *, uint32_t)>(gVt[2][2])(
                        gObj, nullptr, key, index);
            });
            // Insert returns nothing as the image declares it; its eax is the key's Release when there is a key (ours
            // passes that on), and the insert's leftover otherwise, which nothing determines: not compared then.
            b.push_back(Rec(which == 2 && !key ? 0 : got));
            DumpAll(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(null ? 1 : 0);
        paths.Hit(room ? 2 : 3);
        if (failAt) paths.Hit(4);
        if (which == 2) paths.Hit(index == 0 ? 5 : index == count ? 6 : 7);
        else paths.hits[5] = paths.hits[6] = paths.hits[7] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what[which], seed)) return;
    }
    paths.Check(ctx, what[which]);
}
DIFF_TEST(EventKeyList_PushBack, 0x9e1ca0) { TestAdd(ctx, 0); }
DIFF_TEST(EventKeyList_FacePushBack, 0x9e1af0) { TestAdd(ctx, 1); }
DIFF_TEST(EventKeyList_Insert, 0x9e1c10) { TestAdd(ctx, 2); }

// ---- QueryInterface ----
DIFF_TEST(EventKeyList_QueryInterface, 0x9e1d30)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
    Scope scope;
    static const char *const names[] = {"iid 1", "iid 0x5b0aaa74", "iid key list", "other iid", "no out pointer",
                                        "alternate table"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {1, 0x5b0aaa74, 0xbb427bfe, 0x5b42776d, 0, 0xbb427bff};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t riid = pick < 5 ? iids[pick] : rng();
        const bool noOut = rng() % 5 == 0;
        const bool alt = rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 9);
            BeginList(side, fill, gObj, alt ? 2 : 0, 0, 1, 0);
            Put(gArea, 0x5e5e5e5e);
            Blob &b = out[side];
            bool result = false;
            gProbe[0] = gArea; // the out word as AddRef finds it
            Ended(b, [&] {
                result = reinterpret_cast<Fn>(gVt[3][0])(ListFace(), nullptr, riid,
                                                         noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result);
            b.push_back(Rec(Word(gArea)));
            DumpAll(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 4 : pick <= 2 ? pick : 3);
        if (alt) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "list query", seed)) return;
    }
    paths.Check(ctx, "list query");
}

// ---- Read: the record, the count, then each key read as an object and pushed back through the face's slot 8 ----
uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return 0x1234;
}
// ReadObject (slot 24: iid, &out): the next scripted key (a fake, AddRef'd as a reader gives it, or null).
inline std::mt19937 gKeys;
uint32_t ReadObject(Fake *self, unsigned, const uint32_t *a)
{
    const uint32_t r = gKeys();
    Fake *const key = r % 5 == 0 ? nullptr : KeyFake(r);
    if (key) ++key->refs;
    PutP(Ptr(a[1]), key);
    return self->word[4];
}
// The case's change: the list's vbptr swapped to the table leading to fake 3 (the face re-read through it).
inline std::mt19937 gMut;
inline uint32_t gMutRate = 0;
void SwapTable()
{
    if (!gMutRate || gMut() % gMutRate) return;
    Ev(evMutate);
    PutP(gObj + 4, gVbt[gMut() % 2 ? 2 : 0]);
}

DIFF_TEST(EventKeyList_Read, 0x9e1d90)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"a record string", "no record string", "count 0", "many keys", "a null key",
                                        "throws", "grow fails", "table swapped"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        unsigned count, room;
        DrawShape(rng, count, room);
        const bool record = rng() % 3 != 0;
        // one case in twelve: a count of 2^31 or more (the loop is unsigned), ended by the first object read throwing
        const bool huge = rng() % 12 == 0;
        const uint32_t reads = huge ? 0x80000000u + rng() % 3 : rng() % 4 == 0 ? 0 : 1 + rng() % 9;
        const uint32_t keySeed = rng(), typeId = rng(), version = rng() % 8, objResult = rng();
        const uint32_t throwAt = huge ? 3 : rng() % 4 == 0 ? 1 + rng() % (2 + 2 * reads) : 0;
        const int failAt = rng() % 5 == 0 ? 1 : 0;
        const uint32_t mutRate = rng() % 4 == 0 ? 1 + rng() % 4 : 0, mutSeed = rng();
        unsigned nulls = 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 1);
            BeginList(side, fill, gObj, 0, 0, count, room);
            Fake &reader = gFakes[0], &string = gFakes[1];
            reader.word[0] = record ? P(&string) : 0, reader.word[1] = typeId, reader.word[2] = version;
            reader.word[4] = objResult;
            reader.Set(26, "p", 0, &ReadInfo);
            reader.Set(10, "", reads);
            reader.Set(24, "dp", 0, &ReadObject);
            gKeys.seed(keySeed);
            gThrowAt = throwAt;
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &SwapTable;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[3][3])(ListFace(), nullptr, &reader);
            });
            gMutate = nullptr;
            b.push_back(Rec(got)); // a new element's address when the last key read was null
            DumpAll(b, gObj);
            Events(b);
            EndSide(b);
        }
        std::mt19937 keys(keySeed);
        for (uint32_t i = 0; !huge && i < reads; ++i) nulls += keys() % 5 == 0;
        paths.Hit(record ? 0 : 1);
        if (!reads) paths.Hit(2);
        if (reads > 3 && !huge) paths.Hit(3);
        if (nulls) paths.Hit(4);
        if (throwAt) paths.Hit(5);
        if (failAt && reads && !room) paths.Hit(6);
        if (mutRate && reads) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "list read", seed)) return;
    }
    paths.Check(ctx, "list read");
}

// ---- Write: the record, the count, then each key as an object (the count re-read through the face each time) ----
uint32_t WriteInfo(Fake *self, unsigned, const uint32_t *a)
{
    const uint8_t *const record = static_cast<const uint8_t *>(Ptr(a[0]));
    const uint32_t s = Word(record);
    Ev(Rec(s)), Ev(Word(record + 4)), Ev(Word(record + 8));
    if (s) LogString(Ptr(s)), Ev(Word(static_cast<const uint8_t *>(Ptr(s)) + 0x1c));
    return self->word[0];
}
// The case's changes after a writer's call: the vector shortened by one, or the vbptr swapped (fake 3's count).
void ChangeList()
{
    if (!gMutRate || gMut() % gMutRate) return;
    Ev(evMutate);
    switch (gMut() % 3) {
    case 0:
        if (ListCount(gObj)) Put(gObj + 0x10, Word(gObj + 0x10) - 4);
        break;
    case 1: PutP(gObj + 4, gVbt[2]); break;
    default: PutP(gObj + 4, gVbt[0]); break;
    }
}

DIFF_TEST(EventKeyList_Write, 0x9e2120)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"empty", "one", "many", "throws", "record alloc fails", "changed",
                                        "alternate count"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        unsigned count, room;
        DrawShape(rng, count, room);
        const uint32_t throwAt = rng() % 4 == 0 ? 1 + rng() % (2 + count) : 0;
        const int failAt = rng() % 6 == 0 ? 1 : 0;
        const uint32_t mutRate = rng() % 3 == 0 ? 1 + rng() % 3 : 0, mutSeed = rng();
        // Fake 3's count: negative (signed) or at most the block's room, so a GetAt through the real face after the
        // table is swapped back stays within the vector's block.
        const uint32_t altCount = rng() % 3 == 0 ? 0x80000000u + rng() % 4 : rng() % (count + room + 1);
        const uint32_t r0 = rng(), r1 = rng(), r2 = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 4);
            BeginList(side, fill, gObj, 0, 0, count, room);
            gFakes[3].word[0] = altCount;
            Fake &writer = gFakes[0];
            writer.word[0] = r0;
            writer.Set(28, "p", 0, &WriteInfo);
            writer.Set(10, "d", r1);
            writer.Set(25, "p", r2);
            gThrowAt = throwAt;
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &ChangeList;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[3][5])(ListFace(), nullptr, &writer);
            });
            gMutate = nullptr;
            b.push_back(got);
            DumpAll(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : 2);
        if (throwAt) paths.Hit(3);
        if (failAt) paths.Hit(4);
        if (mutRate) paths.Hit(5);
        if (mutRate && count) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "list write", seed)) return;
    }
    paths.Check(ctx, "list write");
}

// ---- RemoveAt (9), EraseFrom (10), Clear (11), Find (12) ----
void TestEdit(difftest::Context &ctx, int which)
{
    static const char *const what[] = {"list remove at", "list erase from", "list clear", "list find"};
    Scope scope;
    static const char *const names[] = {"empty", "one", "many", "at the front", "at the end or past",
                                        "in the middle", "null key or none found"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed * 4 + uint32_t(which));
        unsigned count, room;
        DrawShape(rng, count, room);
        if (which == 0 && !count) count = 1 + rng() % 5;
        uint32_t index = count ? (rng() % 3 == 0 ? 0 : rng() % 3 == 0 ? count - 1 : rng() % count) : 0;
        if (which == 1 && rng() % 4 == 0) index = count;
        if (which == 3 && rng() % 5 == 0) index = rng() % 2 ? count + rng() % 3 : 0x80000000u | rng();
        const bool null = rng() % 6 == 0;
        const unsigned keyIndex = rng() % kKeyFakes;
        const bool nullSlot = null && count && rng() % 2;
        int32_t found = -1;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 2);
            BeginList(side, fill, gObj, 0, 0, count, room);
            cIGZUnknown *const key = null ? nullptr : reinterpret_cast<cIGZUnknown *>(KeyFake(keyIndex));
            if (nullSlot) PutP(Ptr(Word(gObj + 0xc)), nullptr); // a null slot to find
            Blob &b = out[side];
            int32_t got = 0;
            Ended(b, [&] {
                switch (which) {
                case 0:
                    reinterpret_cast<void(__fastcall *)(void *, void *, uint32_t)>(gVt[3][9])(ListFace(), nullptr,
                                                                                              index);
                    break;
                case 1:
                    reinterpret_cast<void(__fastcall *)(void *, void *, uint32_t)>(gVt[3][10])(ListFace(), nullptr,
                                                                                               index);
                    break;
                case 2: reinterpret_cast<void(__fastcall *)(void *, void *)>(gVt[3][11])(ListFace(), nullptr); break;
                default:
                    got = reinterpret_cast<int32_t(__fastcall *)(void *, void *, void *, uint32_t)>(gVt[3][12])(
                        ListFace(), nullptr, key, index);
                    break;
                }
            });
            found = got;
            b.push_back(uint32_t(got));
            DumpAll(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : 2);
        if (count) paths.Hit(index == 0 ? 3 : index >= count - 1 ? 4 : 5);
        if (which == 3 && (null || found < 0)) paths.Hit(6);
        if (which == 0) paths.hits[0] = 40;
        if (which == 2) paths.hits[3] = paths.hits[4] = paths.hits[5] = 40;
        if (which != 3) paths.hits[6] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what[which], seed)) return;
    }
    paths.Check(ctx, what[which]);
}
DIFF_TEST(EventKeyList_RemoveAt, 0x9e1f50) { TestEdit(ctx, 0); }
DIFF_TEST(EventKeyList_EraseFrom, 0x9e1fc0) { TestEdit(ctx, 1); }
DIFF_TEST(EventKeyList_Clear, 0x9e1ed0) { TestEdit(ctx, 2); }
DIFF_TEST(EventKeyList_Find, 0x9e1bd0) { TestEdit(ctx, 3); }

// 0x9e1b90: cEventKeyList::Create COM factory (heap-allocated cEventKeyList, returning its cIGZUnknown face).
DIFF_TEST(EventKeyList_Create, 0x9e1b90)
{
    using CreateFn = cIGZUnknown *(__cdecl *)();
    int64_t origBlocks = 0;
    int64_t oursBlocks = 0;
    uint32_t origCount = 0xffffffffu;
    uint32_t oursCount = 0xffffffffu;
    {
        difftest::AllocationCounter counter;
        cIGZUnknown *const orig = ctx.Original<CreateFn>(0x9e1b90)();
        if (!orig) return ctx.Fail("original Create returned null");
        void *face = nullptr;
        if (!orig->QueryInterface(0xbb427bfe, &face) || !face) return ctx.Fail("original QueryInterface failed");
        auto *const list = static_cast<nGZSceneDBAnim::cIEventKeyList *>(face);
        origCount = list->Count();
        list->Release();
        origBlocks = counter.Blocks();
    }
    {
        difftest::AllocationCounter counter;
        cIGZUnknown *const ours = cEventKeyList::Create();
        if (!ours) return ctx.Fail("ours Create returned null");
        void *face = nullptr;
        if (!ours->QueryInterface(0xbb427bfe, &face) || !face) return ctx.Fail("ours QueryInterface failed");
        auto *const list = static_cast<nGZSceneDBAnim::cIEventKeyList *>(face);
        oursCount = list->Count();
        list->Release();
        oursBlocks = counter.Blocks();
    }
    if (origCount != oursCount || origCount != 0 || origBlocks != 0 || oursBlocks != 0) {
        ctx.Fail("Create mismatch: count=%u/%u blocks=%lld/%lld", origCount, oursCount, origBlocks, oursBlocks);
    }
    ++ctx.cases;
}

} // namespace
