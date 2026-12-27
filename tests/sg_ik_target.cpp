// Differential tests for nGZSceneDBAnim::cIKTarget (lane 261118n, row AN-3f): its constructor, destructors, factory and
// type id, and the face's QueryInterface, Read, Write and GetTypeInfo (with the two const proxies' GetTypeInfo). The
// face's small slots and the proxies: tests/sg_ik_target_slots.cpp. Layouts: tests/sg_ik_fixture.h.
#include "sg_ik_fixture.h"

namespace {

using namespace ikfx;

// ---- Construct ----
DIFF_TEST(IKTarget_Construct, 0x9e8d30)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e8d30),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKTarget_Constructor))};
    Scope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (moved face)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? Drawn(rng() | 2) : 0;
        const int32_t shift = 4 * int32_t(rng() % 0x7c) - 0xe0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            TargetTables(side);
            MakeVbt(0, kTargetVbt, 0);
            MakeVbt(1, kTargetVbt, shift);
            std::mt19937 fill(seed * 7 + 3);
            for (uint32_t i = 0; i < sizeof(gTarget); i += 4) Put(gTarget + i, Drawn(fill()));
            PutP(gTarget + 4, gVbt[pick == 3 || pick == 1 ? 1 : 0]);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](gTarget, nullptr, flag); });
            b.push_back(Rec(P(result)));
            // A word still as laid compares raw (a drawn word can land on a live address, which differs by side and
            // run); a changed one as a record.
            std::mt19937 laid(seed * 7 + 3);
            for (uint32_t i = 0; i < sizeof(gTarget); i += 4) {
                const uint32_t word = Word(gTarget + i), was = laid();
                b.push_back(word == was ? word : Rec(IKVtWord(word)));
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "target construct", seed)) return;
    }
    paths.Check(ctx, "target construct");
}

// ---- the destructor and the deleting destructor (through the primary table; the object a heap block) ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const char *const test = deleting ? "target deleting destructor" : "target destruct";
    void *const destruct[2] = {ctx.Original<void *>(0x9e8ed0),
                                Addr(&nGZSceneDBAnim::cIKTargetAdapters::Destruct)};
    Scope scope;
    static const char *const names[] = {"short names", "a long name", "moved face", "owned", "kept (0 or 2)",
                                        "deleted (1)", "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        TargetDraw d;
        d.Draw(rng);
        const bool moved = rng() % 4 == 0;
        const int32_t shift = -4 - 4 * int32_t(rng() % 5); // the face over the CRCs, inside the block
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 2) : pick == 1 ? 1 + 2 * (rng() % 2) : rng();
        const unsigned staleVt = rng() % 8; // a name whose vtable word is not cRZString's (6, 7: none)
        bool anyLong = false;
        for (const std::string &n : d.names) anyLong |= n.size() > 15;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(cIKTarget::kSize)); });
            TargetTables(side);
            MakeVbt(0, kTargetVbt, 0);
            MakeVbt(1, kTargetVbt, shift);
            std::mt19937 fill(seed * 7 + 5);
            Building([&] {
                LayTarget(self, fill, moved ? 1 : 0, d);
                if (staleVt < 6) Put(self + kNameAt[staleVt], 0x5e5e5e5eu);
            });
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(gVt[0][0])(self, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(destruct[side])(self, nullptr);
            });
            b.push_back(Rec(P(result)));
            for (uint32_t i = 0; i < 0x14; i += 4) b.push_back(Rec(IKVtWord(Word(self + i))));
            for (unsigned i = 0; i < 6; ++i) DumpStaleName(b, self + kNameAt[i], d.names[i].size() > 15);
            for (uint32_t i = 0xd4; i < cIKTarget::kSize; i += 4) b.push_back(Rec(IKVtWord(Word(self + i))));
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(anyLong ? 1 : 0);
        if (moved) paths.Hit(2);
        if (d.owner >= 0) paths.Hit(3);
        if (deleting) paths.Hit(4 + pick);
        else paths.hits[4] = paths.hits[5] = paths.hits[6] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}
DIFF_TEST(IKTarget_Destruct, 0x9e8ed0) { TestDestruct(ctx, false); }
DIFF_TEST(IKTarget_DeletingDestructor, 0x9e9100) { TestDestruct(ctx, true); }

// ---- Create and TypeId ----
DIFF_TEST(IKTarget_Create, 0x9e9180)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9e9180), reinterpret_cast<Fn>(&cIKTarget::Create)};
    Scope scope;
    static const char *const names[] = {"made", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const int failAt = seed % 3 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                result = fns[side]();
            });
            b.push_back(Rec(P(result)));
            if (how == 0 && gBlockCount)
                for (uint32_t i = 0; i < cIKTarget::kSize; i += 4)
                    b.push_back(Rec(IKVtWord(Word(static_cast<uint8_t *>(gBlocks[0]) + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(failAt);
        if (!svcfx::Same(ctx, out[0], out[1], "target create", seed)) return;
    }
    paths.Check(ctx, "target create");
}

DIFF_TEST(IKTarget_TypeId, 0x9e91c0)
{
    using Fn = uint32_t(__cdecl *)();
    const uint32_t a = ctx.Original<Fn>(0x9e91c0)(), b = cIKTarget::TypeId();
    if (a != b) ctx.Fail("target type id: %#x original, %#x ours", a, b);
}

// ---- the face's QueryInterface (its AddRef wrapped: the out word as it finds it) ----
DIFF_TEST(IKTarget_QueryInterface, 0x9e91e0)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
    Scope scope;
    static const char *const names[] = {"iid 0xbb11a53e", "iid 1", "iid 0x5b0aaa74", "iid 0xeb2a8dfb", "the proxy's id",
                                        "other iid", "no out pointer"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0xbb11a53e, 1, 0x5b0aaa74, 0xeb2a8dfb, 0xeb2a8e03};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t riid = pick < 5 ? iids[pick] : rng();
        const bool noOut = rng() % 6 == 0;
        TargetDraw d;
        d.Draw(rng);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            std::mt19937 fill(seed * 7 + 9);
            TargetTables(side);
            MakeVbt(0, kTargetVbt, 0);
            Building([&] { LayTarget(gTarget, fill, 0, d); });
            Put(gArea, 0x5e5e5e5e);
            Wrap0<1>();
            gProbe[0] = gArea;
            Blob &b = out[side];
            bool result = false;
            Ended(b, [&] {
                result = reinterpret_cast<Fn>(gVt[1][0])(gTarget + kFace, nullptr, riid,
                                                         noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result);
            b.push_back(Rec(Word(gArea)));
            DumpTarget(b, gTarget);
            Events(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 6 : pick);
        if (!svcfx::Same(ctx, out[0], out[1], "target query", seed)) return;
    }
    paths.Check(ctx, "target query");
}

// ---- the reader's and writer's scripts ----
inline std::string gScriptNames[5];
inline uint32_t gScriptWords[7];
inline unsigned gNameAt = 0, gWordAt = 0, gMutCalls = 0, gMutAt = 0;

// ReadTypeInfo (slot 26): the record's string (word 0), type id and version.
uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return self->word[3];
}
// A string (slot 22): the string's text as it comes, then the next scripted name.
uint32_t ReadName(Fake *self, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    AssignText(Ptr(a[0]), gScriptNames[gNameAt++ % 5].c_str());
    return self->word[4];
}
// A word (slots 9 and 10): the next scripted word.
uint32_t ReadWord(Fake *, unsigned, const uint32_t *) { return gScriptWords[gWordAt++ % 7]; }

// After the chosen fake call: the fields the code reads again changed (the flag, the name, C3 and C6).
void MutateTarget()
{
    if (++gMutCalls != gMutAt) return;
    Ev(evMutate);
    Put(gTarget + 0x10, 0x5a5a5a5au);
    AssignText(gTarget + 0x14, "r_mut");
    AssignText(gTarget + 0x74, "l_x");
    Put(gTarget + 0xdc, 0x13579bdfu), Put(gTarget + 0xe8, 0x2468ace0u);
}

// ---- Read ----
DIFF_TEST(IKTarget_Read, 0x9e9250)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"a record string", "no record string", "throws in the record",
                                        "throws later",    "alloc fails",      "a long name read",
                                        "mutated"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        TargetDraw d;
        d.Draw(rng);
        const bool record = rng() % 3 != 0;
        const uint32_t typeId = DrawWord(rng), version = rng() % 4 ? rng() % 4 : DrawWord(rng), infoResult = Drawn(rng());
        const uint32_t nameResult = Drawn(rng());
        std::string script[5];
        bool longName = false;
        for (std::string &n : script) n = DrawName(rng), longName |= n.size() > 15;
        uint32_t words[7];
        for (uint32_t &w : words) w = DrawWord(rng);
        const uint32_t throwAt = rng() % 4 == 0 ? (rng() % 3 == 0 ? 1 : 1 + rng() % 13) : 0;
        const int failAt = rng() % 5 == 0 ? 1 + int(rng() % 4) : 0;
        const unsigned mutAt = rng() % 5 == 0 ? 1 + rng() % 16 : 0;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            std::mt19937 fill(seed * 7 + 1);
            TargetTables(side);
            MakeVbt(0, kTargetVbt, 0);
            Building([&] { LayTarget(gTarget, fill, 0, d); });
            Fake &reader = gFakes[0], &string = gFakes[1];
            reader.word[0] = record ? P(&string) : 0, reader.word[1] = typeId, reader.word[2] = version;
            reader.word[3] = infoResult, reader.word[4] = nameResult;
            reader.Set(26, "p", 0, &ReadInfo);
            reader.Set(9, "", 0, &ReadWord);
            reader.Set(10, "", 0, &ReadWord);
            reader.Set(22, "p", 0, &ReadName);
            for (unsigned i = 0; i < 5; ++i) gScriptNames[i] = script[i];
            for (unsigned i = 0; i < 7; ++i) gScriptWords[i] = words[i];
            gNameAt = gWordAt = gMutCalls = 0, gMutAt = mutAt;
            if (mutAt) gMutate = &MutateTarget;
            gThrowAt = throwAt;
            ProbeData(0, gTarget + 0x10), ProbeData(1, gTarget + 0xe8);
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[1][3])(gTarget + kFace, nullptr, &reader);
            });
            gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
            if (!side) how0 = how;
            b.push_back(Rec(got));
            DumpTarget(b, gTarget);
            Events(b);
            EndSide(b);
        }
        paths.Hit(record ? 0 : 1);
        if (how0 == 1) paths.Hit(throwAt == 1 ? 2 : 3);
        if (how0 == 2) paths.Hit(4);
        if (longName) paths.Hit(5);
        if (mutAt) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "target read", seed)) return;
    }
    paths.Check(ctx, "target read");
}

// ---- Write ----
// WriteTypeInfo (slot 28): the record and its string as the writer sees them.
uint32_t WriteInfo(Fake *self, unsigned, const uint32_t *a)
{
    const uint8_t *const record = static_cast<const uint8_t *>(Ptr(a[0]));
    const uint32_t s = Word(record);
    Ev(Rec(s)), Ev(Word(record + 4)), Ev(Word(record + 8));
    if (s) LogString(Ptr(s)), Ev(Word(static_cast<const uint8_t *>(Ptr(s)) + 0x1c));
    return self->word[0];
}
// A string (slot 24): its text.
uint32_t WriteName(Fake *self, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return self->word[1];
}

DIFF_TEST(IKTarget_Write, 0x9e9670)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"written", "throws in the record", "throws later", "record alloc fails",
                                        "mutated", "a long name"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed);
        TargetDraw d;
        d.Draw(rng);
        const uint32_t throwAt = rng() % 4 == 0 ? (rng() % 3 == 0 ? 1 : 1 + rng() % 13) : 0;
        const int failAt = rng() % 6 == 0 ? 1 : 0;
        const unsigned mutAt = rng() % 5 == 0 ? 1 + rng() % 24 : 0;
        const uint32_t r0 = Drawn(rng()), r1 = Drawn(rng()), r9 = Drawn(rng()), r10 = DrawWord(rng);
        bool longName = false;
        for (const std::string &n : d.names) longName |= n.size() > 15;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            std::mt19937 fill(seed * 7 + 4);
            TargetTables(side);
            MakeVbt(0, kTargetVbt, 0);
            Building([&] { LayTarget(gTarget, fill, 0, d); });
            Wrap1<4>();
            Wrap0<22>(), Wrap0<23>(), Wrap0<24>(), Wrap0<25>(), Wrap0<26>(), Wrap0<27>();
            Fake &writer = gFakes[0];
            writer.word[0] = r0, writer.word[1] = r1;
            writer.Set(28, "p", 0, &WriteInfo);
            writer.Set(9, "d", r9);
            writer.Set(10, "d", r10);
            writer.Set(24, "p", 0, &WriteName);
            gMutCalls = 0, gMutAt = mutAt;
            if (mutAt) gMutate = &MutateTarget;
            gThrowAt = throwAt;
            ProbeData(0, gTarget + 0x10);
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = reinterpret_cast<Fn>(gVt[1][5])(gTarget + kFace, nullptr, &writer);
            });
            gProbe[0] = nullptr, gMutate = nullptr;
            if (!side) how0 = how;
            b.push_back(got);
            DumpTarget(b, gTarget);
            Events(b);
            EndSide(b);
        }
        if (how0 == 0) paths.Hit(0);
        if (how0 == 1) paths.Hit(throwAt == 1 ? 1 : 2);
        if (how0 == 2) paths.Hit(3);
        if (mutAt) paths.Hit(4);
        if (longName) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "target write", seed)) return;
    }
    paths.Check(ctx, "target write");
}

// ---- GetTypeInfo: the target face's (slot 4), the target proxy's and the chain proxy's (slot 4): allocations failed
// one at a time ----
enum Kind { kTargetInfo, kTargetProxyInfo, kChainProxyInfo };
void TestTypeInfo(difftest::Context &ctx, Kind kind)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    static const char *const tests[] = {"target type info", "target proxy type info", "chain proxy type info"};
    const char *const test = tests[kind];
    Scope scope;
    static const char *const names[] = {"built", "first alloc fails", "second alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed * 3 + kind);
        const int failAt = rng() % 3 ? 0 : 1 + int(rng() % (kind == kTargetInfo ? 1 : 2));
        TargetDraw d;
        d.Draw(rng);
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            std::mt19937 fill(seed * 7 + 2);
            void *self = gTarget + kFace;
            if (kind == kTargetInfo) {
                TargetTables(side);
                MakeVbt(0, kTargetVbt, 0);
                Building([&] { LayTarget(gTarget, fill, 0, d); });
            } else {
                for (uint32_t i = 0; i < 0x40; i += 4) Put(gTarget + i, Drawn(fill()));
                if (kind == kTargetProxyInfo) ClassVt<cIKTargetConstProxy>(1, kTargetProxyVt, 30, side);
                else ClassVt<cIKChainConstProxy>(1, kChainProxyVt, 32, side);
                PutP(gTarget, gVt[1]);
                self = gTarget;
            }
            uint8_t *const record = gArea + 0x300;
            for (uint32_t i = 0; i < 0x10; i += 4) Put(record + i, Drawn(fill()));
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                result = reinterpret_cast<Fn>(gVt[1][4])(self, nullptr, record);
            });
            if (!side) how0 = how;
            b.push_back(Rec(P(result)));
            for (uint32_t i = 0; i < 0x10; i += 4) b.push_back(Rec(Word(record + i)));
            if (how == 0) {
                const uint8_t *const s = static_cast<const uint8_t *>(Ptr(Word(record)));
                DumpName(b, s);
                LogString(s);
            }
            if (kind == kTargetInfo) DumpTarget(b, gTarget);
            else
                for (uint32_t i = 0; i < 0x40; i += 4) b.push_back(Rec(Word(gTarget + i)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(how0 == 0 ? 0 : failAt);
        if (kind == kTargetInfo) paths.hits[2] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}
DIFF_TEST(IKTarget_GetTypeInfo, 0x9e9540) { TestTypeInfo(ctx, kTargetInfo); }
DIFF_TEST(IKTargetConstProxy_GetTypeInfo, 0xa32ed0) { TestTypeInfo(ctx, kTargetProxyInfo); }
DIFF_TEST(IKChainConstProxy_GetTypeInfo, 0xa33210) { TestTypeInfo(ctx, kChainProxyInfo); }

// ---- the slots test (lane 261123n, real C++ inheritance): every slot of both tables the object carries, called
// through the object's own vtables on an object each side builds itself in a heap block: the original side with the
// image's constructor 0x9e8d30 (the image's tables: its vtordisp thunks and bodies run), ours with our compiler's
// constructor (the hook row's entry; our tables: our compiler's thunks and our overrides run). The face slots the other
// tests reach only as the image's shared bodies (AddRef, Release, the getters of names 4..6 and of the six CRCs), the
// vtordisp thunks of every face slot, and the primary slot 0 (the deleting destructor) are called here as the game calls
// them. slotaudit lists no slot of the class's own (both faces are new, their interface slots pure); every slot of both
// tables is called anyway.
//
// Per trial a script (the same on both sides): AddRef first (the count from 0 to 1), then drawn face slots 0..29 (Release
// only while the count stays above 1; the owner set is null or a fake whose slot 6 answers a drawn word; Read and Write
// with the scripted reader and writer above; Matches and Accepts with a value one of the object's CRC words at the call,
// one bit off one, or drawn). The end: Releases until the object is deleted, or primary slot 0 called directly with flag
// 1 (deleted) or 0 (kept, then dumped). Compared after each call: how it ended, eax (al for the bools), the out words,
// the object's words (our tables recorded as the image's: IKVtWord), the fakes' counts, and at the end the events.
// Fixture buffers start each side cleared (StartIK, then the areas zeroed).
uint32_t CallTarget(void *self, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(self, slot, args, a);
}

DIFF_TEST(IKTarget_Slots, 0x9e8d30)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(0x9e8d30),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKTarget_Constructor))};
    Scope scope;
    static const char *const names[] = {
        "QueryInterface", "AddRef",  "Release (kept)", "Read",     "GetTypeInfo", "Write",    "GetOwnerInfo",
        "SetOwner",       "SetFlag", "SetName",        "SetName3", "SetName4",    "SetName5", "SetName6",
        "GetOwner",       "GetFlag", "GetName",        "GetSwappedName", "GetName3", "GetName4", "GetName5",
        "GetName6",       "GetCrc1", "GetCrc2",        "GetCrc3",  "GetCrc4",     "GetCrc5",  "GetCrc6",
        "Matches",        "Accepts", "own iid",        "no out pointer", "owner set", "long name", "matched",
        "accepted",       "deleted by Release", "slot 0 (1)", "slot 0 (0)"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0xbb11a53e, 1, 0x5b0aaa74, 0xeb2a8dfb, 0xeb2a8e03};
    static const uint32_t tags[] = {0x9b5b3506u, 0xfb5b3383u, 0xe9c7f1a6u};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed * 5 + 11);
        struct Step {
            unsigned op;
            uint32_t a, b, c;
            bool flag;
            std::string text, script[5];
            uint32_t words[7];
        } steps[40];
        const unsigned count = 6 + rng() % 34;
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            s.op = i == 0 ? 1 : rng() % kFaceSlots;
            s.a = rng(), s.b = DrawWord(rng), s.c = rng(), s.flag = rng() % 6 == 0;
            s.text = DrawName(rng);
            for (std::string &n : s.script) n = DrawName(rng);
            for (uint32_t &w : s.words) w = DrawWord(rng);
            if (s.op == 0) s.a = rng() % 6 ? iids[rng() % std::size(iids)] : rng();
            if (s.op == 28) s.c = rng() % 4 ? tags[rng() % 3] : DrawWord(rng);
        }
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartIK();
            std::memset(gTarget, 0, sizeof(gTarget)), std::memset(gArea, 0, sizeof(gArea));
            std::memset(gText, 0, sizeof(gText));
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(cIKTarget::kSize)); });
            std::mt19937 fill(seed * 7 + 13);
            for (uint32_t i = 0; i < cIKTarget::kSize; i += 4) Put(self + i, Drawn(fill()));
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](self, nullptr, 1); });
            DumpTarget(b, self);
            void *const face = self + kFace;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                unsigned op = s.op;
                if (op == 2 && Word(self + 8) < 2) op = 1;
                b.push_back(0x5100u | op);
                Fake &io = gFakes[0], &string = gFakes[1], &owner = gFakes[2];
                owner.Set(6, "", s.c);
                if (op == 3) {
                    io.word[0] = s.flag ? 0 : P(&string), io.word[1] = s.b, io.word[2] = s.a % 4;
                    io.word[3] = s.c, io.word[4] = s.a ^ 0x55;
                    io.Set(26, "p", 0, &ReadInfo), io.Set(9, "", 0, &ReadWord), io.Set(10, "", 0, &ReadWord);
                    io.Set(22, "p", 0, &ReadName);
                    for (unsigned n = 0; n < 5; ++n) gScriptNames[n] = s.script[n];
                    for (unsigned n = 0; n < 7; ++n) gScriptWords[n] = s.words[n];
                    gNameAt = gWordAt = 0;
                }
                if (op == 5) {
                    io.word[0] = s.a, io.word[1] = s.c;
                    io.Set(28, "p", 0, &WriteInfo), io.Set(9, "d", s.b), io.Set(10, "d", s.c ^ 1);
                    io.Set(24, "p", 0, &WriteName);
                }
                const char *const text = PutText(gText, sizeof(gText), s.text, 0);
                const uint32_t crcAt = Word(self + 0xd4 + 4 * (s.a % 6));
                const uint32_t value = s.b % 4 < 2 ? crcAt : s.b % 4 == 2 ? crcAt ^ (1u << (s.a % 32)) : s.c;
                Put(gArea + 0x1f0, 0x5a5a5a5a);
                for (uint32_t at = 0x1e0; at < 0x1f0; at += 4) Put(gArea + at, 0x5a5a5a5a);
                uint32_t r = 0;
                Ended(b, [&] {
                    switch (op) {
                    case 0: r = CallTarget(face, 0, 2, s.a, s.flag ? 0 : P(gArea + 0x1f0)) & 0xff; break;
                    case 1: case 2: case 6: case 14: case 15: r = CallTarget(face, op, 0); break;
                    case 3: case 5: r = CallTarget(face, op, 1, P(&io)); break;
                    case 4: r = CallTarget(face, 4, 1, P(gArea + 0x1e0)); break;
                    case 7: r = CallTarget(face, 7, 1, s.flag ? 0 : P(&owner)); break;
                    case 8: r = CallTarget(face, 8, 1, s.b); break;
                    case 28: r = CallTarget(face, 28, 2, value, s.c) & 0xff; break;
                    case 29: r = CallTarget(face, 29, 1, value) & 0xff; break;
                    default:
                        if (op >= 9 && op <= 13) r = CallTarget(face, op, 1, P(text));
                        else r = CallTarget(face, op, 0); // 16..27
                        break;
                    }
                });
                b.push_back(Rec(r));
                if (op >= 16 && op <= 21) LogText(static_cast<const char *>(Ptr(r)));
                if (op == 0) b.push_back(Rec(Word(gArea + 0x1f0)));
                if (op == 4) {
                    for (uint32_t at = 0x1e0; at < 0x1ec; at += 4) b.push_back(Rec(Word(gArea + at)));
                    DumpName(b, static_cast<const uint8_t *>(Ptr(Word(gArea + 0x1e0))));
                }
                DumpTarget(b, self);
                DumpRefs(b);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == 0 && (s.a == 0xeb2a8dfb || s.a == 0xbb11a53e)) paths.Hit(30);
                    if (op == 0 && s.flag) paths.Hit(31);
                    if (op == 7 && !s.flag) paths.Hit(32);
                    if (op >= 9 && op <= 13 && s.text.size() > 15) paths.Hit(33);
                    if (op == 28 && r) paths.Hit(34);
                    if (op == 29 && r) paths.Hit(35);
                }
            }
            if (end == 0) {
                Ended(b, [&] {
                    while (Word(self + 8) > 1) b.push_back(CallTarget(face, 2, 0));
                    b.push_back(CallTarget(face, 2, 0));
                });
            } else {
                bool wasLong[6];
                for (unsigned n = 0; n < 6; ++n) wasLong[n] = Word(self + kNameAt[n] + 0x18) > 15;
                uint32_t r = 0;
                Ended(b, [&] { r = CallTarget(self, 0, 1, end == 1 ? 1 : 0); });
                b.push_back(Rec(r));
                if (end == 2) { // kept: the destroyed object's words (a long name's buffer freed: not read)
                    for (uint32_t at = 0; at < 0x14; at += 4) b.push_back(Rec(IKVtWord(Word(self + at))));
                    for (unsigned n = 0; n < 6; ++n) DumpStaleName(b, self + kNameAt[n], wasLong[n]);
                    for (uint32_t at = 0xd4; at < cIKTarget::kSize; at += 4) b.push_back(Rec(IKVtWord(Word(self + at))));
                }
            }
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(36 + end);
        if (!svcfx::Same(ctx, out[0], out[1], "target slots", seed)) return;
    }
    paths.Check(ctx, "target slots");
}

} // namespace
