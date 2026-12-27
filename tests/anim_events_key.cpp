// Differential tests for nGZSceneDBAnim::cEventKey (lane 261118k, row AN-3b): its constructors, destructors, pool, face
// slots, and cEventKeyConst's slots 6 (a pooled cEventKey of the key) and 14 (a property of its text).
// Fixture: tests/anim_events_fixture.h. The face slots are called through the fixture's copy of the face vtable (the
// image's entries, the vtordisp thunks, on the original side; our bodies on ours).
// Narrowing: only the copy constructor's source can be a fake (the key-table source's GetName is a direct call), so
// fake
// sources run for which == 1 only. The fake GetGZStr answers a bool: ours returns bool, the original the whole eax, and
// ReadKey overwrites the result with Release() when a name exists (Read is void), so the narrowing is unobservable.
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using nGZSceneDBAnim::cEventKey;
using nGZSceneDBAnim::cEventKeyConst;
using nGZSceneDBAnim::cEventKeyConstAdapters;
using nGZSceneDBAnim::cEventKeyAdapters;

constexpr uint32_t kConstVt = cEventKeyConst::kVTable;

// The key's vtable copies for `side`: gVt[0] primary, gVt[1] face; gVt[2] cEventKeyConst's.
void KeyTables(int side)
{
    using A = cEventKeyAdapters;
    const auto at = [](auto fn) { return reinterpret_cast<void *>(fn); };
    CopyVt(0, kKeyVt, 1, side, {{0, at(&A::DeletingDestructor)}});
    CopyVt(1, kKeyFaceVt, kKeyFaceSlots, side,
           {{0, at(&A::QueryInterface)}, {3, at(&A::Read)}, {4, at(&A::GetTypeInfo)}, {5, at(&A::Write)},
            {6, at(&A::Clone)}, {9, at(&A::SetName)}, {10, at(&A::SetProperty)}, {13, at(&A::GetName)},
            {14, at(&A::GetProperty)}});
    CopyVt(2, kConstVt, 16, side, {{6, at(&cEventKeyConstAdapters::Clone)}, {14, at(&cEventKeyConstAdapters::GetProperty)}});
}

// A name: a property list (separator 10) or a plain text, short or long.
std::string DrawName(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return DrawValue(rng);
    default: return DrawList(rng, 10);
    }
}

// The text a fake's slot 13 (GetName) answers: word[0] of the fake, a pointer into gText.
uint32_t FakeText(Fake *self, unsigned, const uint32_t *) { return self->word[0]; }

// A fake whose slot 13 answers `text` (copied into gText at `at`).
void TextFake(Fake &f, const std::string &text, uint32_t at)
{
    std::memcpy(gText + at, text.c_str(), text.size() + 1);
    f.word[0] = P(gText + at);
    f.Set(13, "", 0, &FakeText);
}

void Pool(std::mt19937 &rng, unsigned &freeCount)
{
    static const uint32_t sizes[] = {0x3c, 0x3c, 0x40, 0x44};
    const uint32_t element = sizes[rng() % 4];
    const uint32_t block = element * (1 + rng() % 4) + (rng() % 3 ? 0 : rng() % element);
    freeCount = rng() % 3 ? 0 : 1 + rng() % 3;
    std::mt19937 order(rng());
    SetPool(element, block, rng() % 2 ? nullptr : gArea + 0x3f0, MakeFreeList(order, freeCount, 0x3c));
}

// ---- the constructors: most derived (any nonzero flag), or as a base with the real or a shifted table ----
void TestConstruct(difftest::Context &ctx, int which)
{
    static const uint32_t rvas[] = {0x9e12f0, 0x9e1150, 0x9e1220};
    using Fn0 = void *(__fastcall *)(void *, void *, uint32_t);
    using Fn1 = void *(__fastcall *)(void *, void *, const void *, uint32_t);
    void *const ours[] = {const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventKey_Constructor),
                          const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventKey_CopyConstructor),
                          const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventKey_FromConstConstructor)};
    void *const fns[2] = {ctx.Original<void *>(rvas[which]), ours[which]};
    Scope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (shifted table)", "long name", "source a fake", "GetName throws",
                                        "alloc fails"};
    Paths<std::size(names)> paths{names};
    const uint32_t seeds = which ? 1500 : 500;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 rng(seed * 3 + uint32_t(which));
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() % 2 ? 0x100u : rng() | 2) : 0;
        const int32_t shift = pick == 3 ? int32_t(4 * (int32_t(rng() % 10) - 4)) : 0;
        const std::string name = DrawName(rng);
        // Only the copy's source can be a fake: a key-table source is always a real cEventKeyConst, whose slot 13 the
        // constructor calls directly (it is not virtual in our class).
        const bool fakeSource = which == 1 && rng() % 3 == 0;
        const uint32_t throwAt = fakeSource && rng() % 3 == 0 ? 1 : 0;
        const int failAt = which && rng() % 4 == 0 ? 1 : 0;
        const uint16_t w4 = uint16_t(rng() % 3 ? rng() % 300 : rng());
        const int16_t w6 = int16_t(rng() % 3 ? int(rng() % 200) - 100 : int(rng()));
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            KeyTables(side);
            MakeVbt(0, kKeyVbt, 0);
            MakeVbt(1, kKeyVbt, shift);
            std::mt19937 fill(seed * 7 + 3);
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
            PutP(gObj + 4, gVbt[pick == 3 ? 1 : 0]);
            const void *src = gSrc;
            if (which == 1) {
                Fake &face = gFakes[0];
                TextFake(face, name, 0);
                MakeVbt(2, kKeyVbt, 0, gSrc, &face);
                LayKey(gSrc, fill, fakeSource ? 2 : 0, fakeSource ? "" : name);
            } else if (which == 2) {
                if (fakeSource) {
                    TextFake(gFakes[0], name, 0);
                    gFakes[0].id = uint32_t(w4) | uint32_t(uint16_t(w6)) << 16; // its +4 and +6 words
                    src = &gFakes[0];
                } else {
                    std::memcpy(gText, name.c_str(), name.size() + 1);
                    for (uint32_t i = 0; i < 0x20; i += 4) Put(gSrc + i, Drawn(fill()));
                    PutP(gSrc, gVt[2]);
                    std::memcpy(gSrc + 4, &w4, 2), std::memcpy(gSrc + 6, &w6, 2);
                    const uint32_t text = P(gText);
                    std::memcpy(gSrc + 0xa, &text, 4);
                }
            }
            gThrowAt = throwAt;
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                gFailAt = failAt;
                if (which == 0) result = reinterpret_cast<Fn0>(fns[side])(gObj, nullptr, flag);
                else result = reinterpret_cast<Fn1>(fns[side])(gObj, nullptr, src, flag);
            });
            b.push_back(Rec(P(result)));
            DumpKey(b, gObj, 0x80, uint32_t(0x38 + (pick == 3 ? shift : 0)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (which && name.size() > 15) paths.Hit(4);
        if (which && fakeSource) paths.Hit(5);
        if (throwAt) paths.Hit(6);
        if (failAt && name.size() > 15) paths.Hit(7);
        if (!which) paths.hits[4] = paths.hits[5] = paths.hits[6] = paths.hits[7] = 40;
        if (which == 2) paths.hits[5] = paths.hits[6] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], "key construct", seed)) return;
    }
    paths.Check(ctx, "key construct");
}

// ---- the destructor and the deleting destructor (primary slot 0) ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(deleting ? 0x9e1490 : 0x9e1370),
                          deleting ? reinterpret_cast<void *>(&cEventKeyAdapters::DeletingDestructor)
                                   : reinterpret_cast<void *>(&cEventKeyAdapters::Destruct)};
    Scope scope;
    static const char *const names[] = {"short name", "long name", "shifted table", "kept (0)", "pooled (1)",
                                        "kept (4 or 5)", "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        const bool shifted = rng() % 4 == 0;
        const int32_t shift = int32_t(4 * (1 + rng() % 6));
        const unsigned pick = rng() % 4;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : pick == 2 ? 4 + rng() % 2 : rng();
        const std::string name = DrawName(rng);
        unsigned freeCount;
        std::mt19937 pool(rng());
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            KeyTables(side);
            MakeVbt(0, kKeyVbt, 0);
            MakeVbt(1, kKeyVbt, shift);
            std::mt19937 fill(seed * 7 + 5), poolDraw = pool;
            Pool(poolDraw, freeCount);
            LayKey(gObj, fill, shifted ? 1 : 0, name);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(fns[side])(gObj, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(gObj, nullptr);
            });
            if (deleting) b.push_back(Rec(P(result)));
            DumpKey(b, gObj, 0x80, uint32_t(0x38 + (shifted ? shift : 0)), name.size() > 15);
            DumpPool(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(name.size() > 15 ? 1 : 0);
        if (shifted) paths.Hit(2);
        if (deleting) paths.Hit(3 + pick);
        else paths.hits[3] = paths.hits[4] = paths.hits[5] = paths.hits[6] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], deleting ? "key deleting destructor" : "key destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "key deleting destructor" : "key destruct");
}

DIFF_TEST(EventKey_Construct, 0x9e12f0) { TestConstruct(ctx, 0); }
DIFF_TEST(EventKey_CopyConstruct, 0x9e1150) { TestConstruct(ctx, 1); }
DIFF_TEST(EventKey_ConstructFromConst, 0x9e1220) { TestConstruct(ctx, 2); }
DIFF_TEST(EventKey_Destruct, 0x9e1370) { TestDestruct(ctx, false); }
DIFF_TEST(EventKey_DeletingDestructor, 0x9e1490) { TestDestruct(ctx, true); }

// ---- the pool: an element from the free list, or from a new block; one returned ----
DIFF_TEST(EventKey_PoolAlloc, 0x9e13f0)
{
    using Fn = void *(__cdecl *)(uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e13f0), &cEventKey::PoolAlloc};
    Scope scope;
    static const char *const names[] = {"from the free list", "a new block", "one element per block",
                                        "several elements", "a block list before", "element size 4"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        static const uint32_t sizes[] = {0x3c, 0x40, 4, 8, 0x14, 0x3c};
        const uint32_t element = sizes[rng() % std::size(sizes)];
        const uint32_t count = 1 + (rng() % 3 ? rng() % 4 : rng() % 40);
        const uint32_t block = element * count + (rng() % 3 ? 0 : rng() % element);
        const unsigned freeCount = rng() % 2 ? 0 : 1 + rng() % 4;
        const bool blocks = rng() % 2;
        const uint32_t size = rng() % 2 ? 0x3c : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 5 + 1);
            for (uint32_t i = 0; i < sizeof(gArea); i += 4) Put(gArea + i, Drawn(fill()));
            SetPool(element, block, blocks ? gArea + 0x3f0 : nullptr,
                    MakeFreeList(fill, freeCount, element < 4 ? 4 : element > 0x40 ? 0x40 : element));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](size); });
            b.push_back(Rec(P(result)));
            DumpPool(b);
            if (!freeCount && gBlockCount) { // the new block: its link and each element's link
                const uint8_t *const nb = static_cast<const uint8_t *>(gBlocks[0]);
                b.push_back(Rec(Word(nb)));
                for (uint32_t i = 0; i < block / element; ++i) b.push_back(Rec(Word(nb + 4 + i * element)));
            }
            for (uint32_t i = 0x200; i < 0x400; i += 4) b.push_back(Rec(Word(gArea + i)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(freeCount ? 0 : 1);
        if (!freeCount) paths.Hit(block / element == 1 ? 2 : 3);
        if (blocks && !freeCount) paths.Hit(4);
        if (element == 4 && !freeCount) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "pool alloc", seed)) return;
    }
    paths.Check(ctx, "pool alloc");
}

DIFF_TEST(EventKey_PoolFree, 0x9e1470)
{
    using Fn = void(__cdecl *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e1470), &cEventKey::PoolFree};
    Scope scope;
    static const char *const names[] = {"null", "onto an empty list", "onto a list"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 3;
        const unsigned freeCount = pick == 2 ? 1 + rng() % 4 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 5 + 2);
            for (uint32_t i = 0; i < sizeof(gArea); i += 4) Put(gArea + i, Drawn(fill()));
            SetPool(0x3c, 0x3c * 3, nullptr, MakeFreeList(fill, freeCount, 0x3c));
            Blob &b = out[side];
            Ended(b, [&] { fns[side](pick ? gArea + 0x40 : nullptr); });
            DumpPool(b);
            for (uint32_t i = 0; i < 0x400; i += 4) b.push_back(Rec(Word(gArea + i)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "pool free", seed)) return;
    }
    paths.Check(ctx, "pool free");
}

// ---- the face slots ----
// The case's key at gObj (vtables the copies, vbptr gVbt[vbt]: 0 real, 3 leading to fake 0), its face at gObj + 0x38.
void BeginKey(int side, std::mt19937 &fill, unsigned vbt, const std::string &name)
{
    StartSide();
    KeyTables(side);
    MakeVbt(0, kKeyVbt, 0);
    MakeVbt(3, kKeyVbt, 0, gObj, &gFakes[0]);
    LayKey(gObj, fill, vbt, name);
}
uint8_t *KeyFace() { return gObj + 0x38; }

DIFF_TEST(EventKey_QueryInterface, 0x9e15c0)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
    Scope scope;
    static const char *const names[] = {"iid 1", "iid 0x5b0aaa74", "iid event key", "other iid", "no out pointer",
                                        "alternate table"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {1, 0x5b0aaa74, 0x5b42776d, 0xbb427bfe, 0, 0x5b42776c};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t riid = pick < 5 ? iids[pick] : rng();
        const bool noOut = rng() % 5 == 0;
        const bool alt = rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 9);
            BeginKey(side, fill, alt ? 3 : 0, "q");
            Put(gArea, 0x5e5e5e5e);
            Blob &b = out[side];
            bool result = false;
            gProbe[0] = gArea; // the out word as AddRef finds it
            Ended(b, [&] {
                result = reinterpret_cast<Fn>(gVt[1][0])(KeyFace(), nullptr, riid,
                                                         noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result);
            b.push_back(Rec(Word(gArea)));
            DumpKey(b, gObj);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 4 : pick <= 2 ? pick : 3);
        if (alt) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "key query", seed)) return;
    }
    paths.Check(ctx, "key query");
}

// The reader's slots: 26 ReadTypeInfo (the record from the fake's words), 11 ReadFloat, 9 ReadInt32, 22 ReadString
// (the text given to the string's FromChar, slot 4), and for the list 10 ReadUint32 and 24 ReadObject.
uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return self->word[3];
}
uint32_t ReadString(Fake *self, unsigned, const uint32_t *a)
{
    Slot<void>(Ptr(a[0]), 4, static_cast<const char *>(Ptr(self->word[4])));
    return self->word[5];
}

DIFF_TEST(EventKey_Read, 0x9e1620)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"a record string", "no record string", "long name", "throws",
                                        "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const bool record = rng() % 3 != 0;
        const std::string name = DrawName(rng), oldName = DrawName(rng);
        const float time = SomeFloat(rng);
        const uint32_t value = rng(), result = rng(), typeId = rng(), count = rng() % 8;
        const uint32_t throwAt = rng() % 4 == 0 ? 1 + rng() % 4 : 0;
        const int failAt = rng() % 5 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            BeginKey(side, fill, 0, oldName);
            Fake &reader = gFakes[1], &string = gFakes[2];
            std::memcpy(gText, name.c_str(), name.size() + 1);
            reader.word[0] = record ? P(&string) : 0, reader.word[1] = typeId, reader.word[2] = count;
            reader.word[3] = 0x1234, reader.word[4] = P(gText),
                    reader.word[5] = result & 1; // GetGZStr's result is a bool
            reader.Set(26, "p", 0, &ReadInfo);
            reader.SetFloat(11, time);
            reader.Set(9, "", value);
            reader.Set(22, "p", 0, &ReadString);
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[1][3])(KeyFace(), nullptr, &reader);
            });
            b.push_back(got);
            DumpKey(b, gObj);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(record ? 0 : 1);
        if (name.size() > 15) paths.Hit(2);
        if (throwAt) paths.Hit(3);
        if (failAt && name.size() > 15) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "key read", seed)) return;
    }
    paths.Check(ctx, "key read");
}

// The type record and its string block (a new cRZString), for GetTypeInfo of both classes.
void DumpRecord(Blob &b, const uint8_t *record)
{
    b.push_back(Rec(Word(record))), b.push_back(Word(record + 4)), b.push_back(Word(record + 8));
    const uint32_t s = Word(record);
    if (s && Rec(s) != s)
        for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(i == 0 ? Rec(Word(Ptr(s))) : Word(Ptr(s + i)));
}

void TestTypeInfo(difftest::Context &ctx, bool list)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"built", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const int failAt = rng() % 3 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 2);
            BeginKey(side, fill, 0, "t");
            for (uint32_t i = 0; i < 0x10; i += 4) Put(gArea + i, Drawn(fill()));
            void *face = KeyFace();
            void *fn = gVt[1][4];
            if (list) {
                CopyVt(3, kListFaceVt, kListFaceSlots, side,
                       {{4, reinterpret_cast<void *>(&nGZSceneDBAnim::cEventKeyListAdapters::GetTypeInfo)}});
                fn = gVt[3][4];
                Put(gSrc + 0x18, 0), PutP(gSrc + 0x1c, gVt[3]); // the list's vtordisp and face
                face = gSrc + 0x1c;
            }
            Blob &b = out[side];
            void *got = nullptr;
            Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(fn)(face, nullptr, gArea);
            });
            b.push_back(Rec(P(got)));
            DumpRecord(b, gArea);
            Events(b);
            EndSide(b);
        }
        paths.Hit(failAt ? 1 : 0);
        if (!svcfx::Same(ctx, out[0], out[1], list ? "list type info" : "key type info", seed)) return;
    }
    paths.Check(ctx, list ? "list type info" : "key type info");
}
DIFF_TEST(EventKey_GetTypeInfo, 0x9e1790) { TestTypeInfo(ctx, false); }
DIFF_TEST(EventKeyList_GetTypeInfo, 0x9e2060) { TestTypeInfo(ctx, true); }

// The writer's slots: 28 WriteTypeInfo (the record logged: its string's text and count, the type id and version), 11
// WriteFloat, 9 WriteInt32, 24 WriteString (the string's text), and for the list 10 WriteUint32, 25 WriteObject.
uint32_t WriteInfo(Fake *self, unsigned, const uint32_t *a)
{
    const uint8_t *const record = static_cast<const uint8_t *>(Ptr(a[0]));
    const uint32_t s = Word(record);
    Ev(Rec(s)), Ev(Word(record + 4)), Ev(Word(record + 8));
    if (s) LogString(Ptr(s)), Ev(Word(static_cast<const uint8_t *>(Ptr(s)) + 0x1c));
    return self->word[0];
}
uint32_t WriteString(Fake *self, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return self->word[1];
}
// The case's changes to the key after a writer's call: a new time and value (Write must read them after the record).
inline std::mt19937 gMut;
inline uint32_t gMutRate = 0;
void MutateKey()
{
    if (!gMutRate || gMut() % gMutRate) return;
    Ev(evMutate);
    Put(gObj + 0xc, Drawn(Bits(SomeFloat(gMut)))), Put(gObj + 0x10, Drawn(gMut()));
}

DIFF_TEST(EventKey_Write, 0x9e1840)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"written", "long name", "throws", "record alloc fails", "fields changed"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed);
        const std::string name = DrawName(rng);
        const uint32_t throwAt = rng() % 4 == 0 ? 1 + rng() % 4 : 0;
        const int failAt = rng() % 6 == 0 ? 1 : 0;
        const uint32_t mutRate = rng() % 2 ? 1 + rng() % 2 : 0, mutSeed = rng();
        const uint32_t r0 = rng(), r1 = rng(), r2 = rng(), r3 = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 4);
            BeginKey(side, fill, 0, name);
            Fake &writer = gFakes[1];
            writer.word[0] = r0, writer.word[1] = r1;
            writer.Set(28, "p", 0, &WriteInfo);
            writer.Set(11, "d", r2);
            writer.Set(9, "d", r3);
            writer.Set(24, "p", 0, &WriteString);
            gThrowAt = throwAt;
            gMut.seed(mutSeed), gMutRate = mutRate, gMutate = &MutateKey;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[1][5])(KeyFace(), nullptr, &writer);
            });
            gMutate = nullptr;
            b.push_back(got);
            DumpKey(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(0);
        if (name.size() > 15) paths.Hit(1);
        if (throwAt) paths.Hit(2);
        if (failAt) paths.Hit(3);
        if (mutRate) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "key write", seed)) return;
    }
    paths.Check(ctx, "key write");
}

// ---- Clone (slot 6) and cEventKeyConst's slot 6: a pooled copy ----
void TestClone(difftest::Context &ctx, bool fromConst)
{
    using Fn = void *(__fastcall *)(void *, void *);
    Scope scope;
    static const char *const names[] = {"from the free list", "a new block", "long name", "GetName a fake",
                                        "GetName throws", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed * 2 + fromConst);
        const std::string name = DrawName(rng);
        const bool fake = !fromConst && rng() % 3 == 0;
        const uint32_t throwAt = fake && rng() % 3 == 0 ? 1 : 0;
        const int failAt = rng() % 4 == 0 ? 1 : 0;
        const uint16_t w4 = uint16_t(rng());
        const int16_t w6 = int16_t(rng());
        std::mt19937 pool(rng());
        unsigned freeCount = 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 6), poolDraw = pool;
            BeginKey(side, fill, fake ? 3 : 0, name);
            TextFake(gFakes[0], name, 0);
            Pool(poolDraw, freeCount);
            void *self = KeyFace();
            if (fromConst) {
                std::memcpy(gText + 0x200, name.c_str(), name.size() + 1);
                for (uint32_t i = 0; i < 0x20; i += 4) Put(gSrc + i, Drawn(fill()));
                PutP(gSrc, gVt[2]);
                std::memcpy(gSrc + 4, &w4, 2), std::memcpy(gSrc + 6, &w6, 2);
                const uint32_t text = P(gText + 0x200);
                std::memcpy(gSrc + 0xa, &text, 4);
                self = gSrc;
            }
            gThrowAt = throwAt;
            Blob &b = out[side];
            void *got = nullptr;
            Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(fromConst ? gVt[2][6] : gVt[1][6])(self, nullptr);
            });
            b.push_back(Rec(P(got)));
            if (got) DumpKey(b, static_cast<const uint8_t *>(got) - 0x38);
            DumpPool(b);
            DumpKey(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(freeCount ? 0 : 1);
        if (name.size() > 15) paths.Hit(2);
        if (fake) paths.Hit(3);
        if (throwAt) paths.Hit(4);
        if (failAt && name.size() > 15) paths.Hit(5);
        if (fromConst) paths.hits[3] = paths.hits[4] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], fromConst ? "const clone" : "key clone", seed)) return;
    }
    paths.Check(ctx, fromConst ? "const clone" : "key clone");
}
DIFF_TEST(EventKey_Clone, 0x9e14e0) { TestClone(ctx, false); }
DIFF_TEST(EventKeyConst_CloneKey, 0xa29160) { TestClone(ctx, true); }

// ---- the name: SetName (slot 9), SetProperty (10), GetName (13), GetProperty (14) and cEventKeyConst's 14 ----
uint32_t OutCopy(Fake *, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return 0;
}

void TestName(difftest::Context &ctx, int which)
{
    static const char *const what[] = {"key set name", "key set property", "key get name", "key get property",
                                       "const get property"};
    Scope scope;
    static const char *const names[] = {"short", "long", "null or absent", "throws", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 5 + uint32_t(which));
        const std::string name = DrawName(rng), text = DrawName(rng);
        std::string key = DrawKey(rng);
        if (rng() % 2 && name.find('=') != std::string::npos) key = name.substr(name.rfind('\n', name.find('=')) + 1,
                                                                                name.find('=') - name.rfind('\n', name.find('=')) - 1);
        const bool null = rng() % 5 == 0;
        const std::string value = DrawValue(rng);
        const uint32_t throwAt = (which == 3 || which == 4) && rng() % 4 == 0 ? 1 : 0;
        const int failAt = rng() % (which >= 3 ? 2 : 4) == 0 ? int(1 + rng() % 2) : 0;
        Blob out[2];
        unsigned news = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 8);
            BeginKey(side, fill, 0, name);
            std::memcpy(gText, text.c_str(), text.size() + 1);
            Fake &outFake = gFakes[1];
            outFake.Set(17, "p", 0, &OutCopy);
            if (which == 4) {
                for (uint32_t i = 0; i < 0x20; i += 4) Put(gSrc + i, Drawn(fill()));
                PutP(gSrc, gVt[2]);
                const uint32_t t = P(gText + 0x200);
                std::memcpy(gText + 0x200, name.c_str(), name.size() + 1);
                std::memcpy(gSrc + 0xa, &t, 4);
            }
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gFailAt = failAt;
                switch (which) {
                case 0:
                    reinterpret_cast<void(__fastcall *)(void *, void *, const char *)>(gVt[1][9])(
                        KeyFace(), nullptr, null ? nullptr : gText);
                    break;
                case 1:
                    reinterpret_cast<void(__fastcall *)(void *, void *, const char *, const char *)>(gVt[1][10])(
                        KeyFace(), nullptr, key.c_str(), null ? nullptr : value.c_str());
                    break;
                case 2:
                    got = P(reinterpret_cast<const char *(__fastcall *)(void *, void *)>(gVt[1][13])(KeyFace(), nullptr));
                    break;
                case 3:
                    reinterpret_cast<void(__fastcall *)(void *, void *, const char *, void *)>(gVt[1][14])(
                        KeyFace(), nullptr, key.c_str(), &outFake);
                    break;
                default:
                    reinterpret_cast<void(__fastcall *)(void *, void *, const char *, void *)>(gVt[2][14])(
                        gSrc, nullptr, key.c_str(), &outFake);
                    break;
                }
            });
            news = unsigned(gNews);
            b.push_back(Rec(got));
            DumpKey(b, gObj);
            Events(b);
            EndSide(b);
        }
        const bool longer = (which == 0 ? text : name).size() > 15 || news > 1;
        paths.Hit(longer ? 1 : 0);
        if (null || name.find(key + "=") == std::string::npos) paths.Hit(2);
        if (throwAt) paths.Hit(3);
        if (failAt && int(news) >= failAt) paths.Hit(4);
        if (which == 2) paths.hits[2] = paths.hits[3] = paths.hits[4] = 40;
        if (which <= 1) paths.hits[3] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], what[which], seed)) return;
    }
    paths.Check(ctx, what[which]);
}
DIFF_TEST(EventKey_SetName, 0x9e1710) { TestName(ctx, 0); }
DIFF_TEST(EventKey_SetProperty, 0x9e16e0) { TestName(ctx, 1); }
DIFF_TEST(EventKey_GetName, 0x9e1760) { TestName(ctx, 2); }
DIFF_TEST(EventKey_GetProperty, 0x9e1590) { TestName(ctx, 3); }
DIFF_TEST(EventKeyConst_GetProperty, 0xa291e0) { TestName(ctx, 4); }

// 0x9e1550: cEventKey::Create COM factory (pool-allocated cEventKey, returning its cIGZUnknown face).
DIFF_TEST(EventKey_Create, 0x9e1550)
{
    Scope scope;
    using CreateFn = cIGZUnknown *(__cdecl *)();
    for (int side = 0; side < 2; ++side) {
        StartSide();
        SetPool(cEventKey::kSize, 0x1e00, nullptr, nullptr);
        cIGZUnknown *const obj = side == 0 ? ctx.Original<CreateFn>(0x9e1550)() : cEventKey::Create();
        if (!obj) {
            ctx.Fail("Create returned null on side %d", side);
            return;
        }
        void *face = nullptr;
        if (!obj->QueryInterface(0x5b42776d, &face) || !face) {
            ctx.Fail("QueryInterface failed on side %d", side);
            return;
        }
        auto *const key = static_cast<nGZSceneDBAnim::cIEventKey *>(face);
        if (key->GetTime() != 0.0f || key->GetValue() != 0 || std::strcmp(key->GetName(), "") != 0) {
            ctx.Fail("initial state mismatch on side %d: time=%g val=%d name=%s", side, key->GetTime(),
                     key->GetValue(), key->GetName());
            return;
        }
        key->Release();
        Blob b;
        EndSide(b);
    }
    ++ctx.cases;
}

} // namespace
