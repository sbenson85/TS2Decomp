// Differential tests for nGZSceneDBAnim::cIKChain (lane 261118n, row AN-3g): its constructor, destructors and factory,
// and the face's QueryInterface, Release, Read, Write, GetTypeInfo, SetRef, AddTarget and RemoveAt. The face's small
// slots: tests/sg_ik_chain_slots.cpp; the older AddRef and const proxy tests: tests/sg_ik_chain.cpp. Layouts:
// tests/sg_ik_fixture.h.
#include "sg_ik_fixture.h"
#include "simantics/cTSBehaviorTree.h"

namespace {

using namespace ikfx;

// ---- what a case changes after its chosen fake call (the fields the code reads again) ----
inline unsigned gMutCalls = 0, gMutAt = 0, gMutKind = 0;
inline uint8_t *gMutSelf = gChain; // the chain under test
constexpr unsigned kMoveVector = 100;
inline uint8_t *gMutSpare = nullptr; // kMoveVector: a copy of the targets' block
void MutateChain()
{
    if (++gMutCalls != gMutAt) return;
    Ev(evMutate);
    if (gMutKind == kMoveVector) { // the vector moved to the spare block (the same words; the old block is left)
        const uint32_t first = Word(gMutSelf + 0x134), last = Word(gMutSelf + 0x138), cap = Word(gMutSelf + 0x13c);
        PutP(gMutSelf + 0x134, gMutSpare), PutP(gMutSelf + 0x138, gMutSpare + (last - first)),
            PutP(gMutSelf + 0x13c, gMutSpare + (cap - first));
        return;
    }
    switch (gMutKind % 4) {
    case 0: // R set again (or cleared)
        PutP(gMutSelf + 0x10, Word(gMutSelf + 0x10) ? nullptr : static_cast<void *>(RefHolder()));
        break;
    case 1: { // the end moved back one (when two or more)
        const uint32_t first = Word(gMutSelf + 0x134), last = Word(gMutSelf + 0x138);
        if (first && last - first >= 8) Put(gMutSelf + 0x138, last - 4);
        break;
    }
    case 2: // W6, W7 and W9 changed
        Put(gMutSelf + 0x158, 0x13579bdfu), Put(gMutSelf + 0x15c, Word(gMutSelf + 0x15c) ? 0 : 1u),
            Put(gMutSelf + 0x164, 0x2468ace0u);
        break;
    case 3: { // names 1, 3 and 8 changed (the test's own blocks: never counted for a failing allocation, as this can run
              // inside a no-throw fake such as Release)
        const int news = gNews, failAt = gFailAt;
        gFailAt = 0;
        AssignText(gMutSelf + ChainName(0), "r_mut");
        AssignText(gMutSelf + ChainName(2), "l_abcdefghijklmnopq");
        AssignText(gMutSelf + ChainName(7), "x");
        gNews = news, gFailAt = failAt;
        break;
    }
    }
}
void ArmMutate(unsigned at, unsigned kind, uint8_t *self = gChain)
{
    gMutCalls = 0, gMutAt = at, gMutKind = kind, gMutSelf = self;
    gMutate = at ? &MutateChain : nullptr;
}

// ---- Construct ----
DIFF_TEST(IKChain_Construct, 0x9e7550)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e7550), reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKChain_Constructor))};
    Scope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (moved face)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? Drawn(rng() | 2) : 0;
        const int32_t shift = 4 * int32_t(rng() % 0x20) - 0x40;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            MakeVbt(1, kChainVbt, shift);
            std::mt19937 fill(seed * 7 + 3);
            for (uint32_t i = 0; i < sizeof(gChain); i += 4) Put(gChain + i, Drawn(fill()));
            PutP(gChain + 4, gVbt[pick == 3 || pick == 1 ? 1 : 0]);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](gChain, nullptr, flag); });
            b.push_back(Rec(P(result)));
            // A word still as laid compares raw (a drawn word can land on a live address, which differs by side and
            // run); a changed one as a record.
            std::mt19937 laid(seed * 7 + 3);
            for (uint32_t i = 0; i < sizeof(gChain); i += 4) {
                const uint32_t word = Word(gChain + i), was = laid();
                b.push_back(word == was ? word : Rec(IKVtWord(word)));
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "chain construct", seed)) return;
    }
    paths.Check(ctx, "chain construct");
}

// ---- the destructor and the deleting destructor (through the primary table; the object a heap block) ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const char *const test = deleting ? "chain deleting destructor" : "chain destruct";
    void *const destruct[2] = {ctx.Original<void *>(0x9e77e0), Addr(&nGZSceneDBAnim::cIKChainAdapters::Destruct)};
    Scope scope;
    static const char *const names[] = {"no targets", "targets", "a long name", "R set", "R set again", "end moved",
                                        "a target throws", "kept (0 or 2)", "deleted (1)", "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        ChainDraw d;
        d.Draw(rng, true);
        // Destruct loops RemoveAt(0) while the count is not 0, and RemoveAt calls slot 7 on each first target
        // without a null check: every live target must be a fake.
        for (unsigned i = 0; i < d.count; ++i)
            if (d.target[i] < 0) d.target[i] = int(rng() % kTargetFakes);
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? (rng() % 2 ? 0 : 2) : pick == 1 ? 1 + 2 * (rng() % 2) : rng();
        const unsigned staleVt = rng() % 10; // a name whose vtable word is not cRZString's (9: none)
        const unsigned mutAt = rng() % 3 == 0 ? 1 + rng() % 6 : 0, mutKind = rng() % 2;
        const uint32_t throwAt = rng() % 8 == 0 ? 1 + rng() % 3 : 0;
        bool anyLong = false;
        for (const std::string &n : d.names) anyLong |= n.size() > 15;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(cIKChain::kSize)); });
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            std::mt19937 fill(seed * 7 + 5);
            Building([&] {
                LayChain(self, fill, 0, d);
                if (staleVt < 9) Put(self + ChainName(staleVt), 0x5e5e5e5eu);
            });
            ArmMutate(mutAt, mutKind, self);
            gThrowAt = throwAt;
            gProbe[0] = self + 0x10, gProbe[1] = self + 0x138;
            if (seed % 4 == 0) gProbe[0] = self, gProbe[1] = self + kChainFace; // the vtable words the callees see
            gProbeMap = &IKVtWord; // our destructor's tables as the image's
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(gVt[0][0])(self, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(destruct[side])(self, nullptr);
            });
            gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr, gProbeMap = nullptr;
            if (!side) how0 = how;
            b.push_back(Rec(P(result)));
            if (how == 0) {
                for (uint32_t i = 0; i < 0x14; i += 4) b.push_back(Rec(IKVtWord(Word(self + i))));
                for (unsigned i = 0; i < 9; ++i) DumpStaleName(b, self + ChainName(i), d.names[i].size() > 15);
                for (uint32_t i = 0x134; i < cIKChain::kSize; i += 4) b.push_back(Rec(IKVtWord(Word(self + i))));
                b.push_back(Rec(Word(RefHolder()))), b.push_back(Rec(Word(RefHolder() + 4)));
                DumpRefs(b);
            } else {
                DumpChain(b, self);
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(d.count ? 1 : 0);
        if (anyLong) paths.Hit(2);
        if (d.ref) paths.Hit(3);
        if (mutAt && mutKind == 0) paths.Hit(4);
        if (mutAt && mutKind == 1 && d.count >= 2) paths.Hit(5);
        if (how0 == 1) paths.Hit(6);
        if (deleting) paths.Hit(7 + pick);
        else paths.hits[7] = paths.hits[8] = paths.hits[9] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}
DIFF_TEST(IKChain_Destruct, 0x9e77e0) { TestDestruct(ctx, false); }
DIFF_TEST(IKChain_DeletingDestructor, 0x9e7bd0) { TestDestruct(ctx, true); }

// ---- Create ----
DIFF_TEST(IKChain_Create, 0x9e7de0)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9e7de0), reinterpret_cast<Fn>(&cIKChain::Create)};
    Scope scope;
    static const char *const names[] = {"made", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const int failAt = seed % 3 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                result = fns[side]();
            });
            b.push_back(Rec(P(result)));
            if (how == 0 && gBlockCount)
                for (uint32_t i = 0; i < cIKChain::kSize; i += 4)
                    b.push_back(Rec(IKVtWord(Word(static_cast<uint8_t *>(gBlocks[0]) + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(failAt);
        if (!svcfx::Same(ctx, out[0], out[1], "chain create", seed)) return;
    }
    paths.Check(ctx, "chain create");
}

// ---- QueryInterface (its AddRef wrapped: the out word as it finds it) and Release (the primary slot 0 a stub) ----
DIFF_TEST(IKChain_FaceQueryInterface, 0x9e7f70)
{
    using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
    Scope scope;
    static const char *const names[] = {"iid 0x5b0aaa74", "iid 1", "iid 0x1d55b138", "iid 0xbb11a53e",
                                        "the type id",    "other iid", "no out pointer"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0x5b0aaa74, 1, 0x1d55b138, 0xbb11a53e, 0x7d55b13e};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t riid = pick < 5 ? iids[pick] : rng();
        const bool noOut = rng() % 6 == 0;
        ChainDraw d;
        d.Draw(rng);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 9);
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            Put(gArea, 0x5e5e5e5e);
            ChainWrap0<1>();
            gProbe[0] = gArea;
            Blob &b = out[side];
            bool result = false;
            Ended(b, [&] {
                result = ChainCall<bool>(0, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result);
            b.push_back(Rec(Word(gArea)));
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 6 : pick);
        if (!svcfx::Same(ctx, out[0], out[1], "chain query", seed)) return;
    }
    paths.Check(ctx, "chain query");
}

uint32_t __fastcall DeleteStub(void *self, void *, uint32_t flags)
{
    Ev(0x77830000u), Ev(Rec(P(self))), Ev(flags), Ev(Word(gChain + 8));
    return 0x1234;
}
DIFF_TEST(IKChain_Release, 0x9e82c0)
{
    Scope scope;
    static const char *const names[] = {"still held", "last (deleted)", "count 0 (wraps)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        ChainDraw d;
        d.Draw(rng);
        const unsigned pick = rng() % 3;
        d.refs = pick == 0 ? 2 + rng() % 4 + (rng() % 3 == 0 ? 0x7ffffffeu : 0) : pick == 1 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 8);
            ChainTables(side);
            gVt[0][0] = reinterpret_cast<void *>(&DeleteStub);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] { got = ChainCall(2); });
            b.push_back(got);
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "chain release", seed)) return;
    }
    paths.Check(ctx, "chain release");
}

// ---- the reader's and writer's scripts ----
inline std::string gScriptNames[9];
inline uint32_t gScriptWords[8];
inline unsigned gNameAt = 0, gWordAt = 0, gTargetReads = 0, gTargetWrites = 0, gTargetPick = 0;
inline int gScriptRef = 0; // 0 null, 1 the R holder

// ReadTypeInfo (slot 26): the record's string (word 0), type id and version.
uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return self->word[3];
}
// A counted reference (slot 24: tag, out): R's holder or null, as the out word was found.
uint32_t ReadRef(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const at = static_cast<uint8_t *>(Ptr(a[1]));
    Ev(Rec(Word(at)));
    PutP(at, gScriptRef ? static_cast<void *>(RefHolder()) : nullptr);
    return self->word[4];
}
// A string (slot 22): the string's text as it comes, then the next scripted name.
uint32_t ReadName(Fake *self, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    AssignText(Ptr(a[0]), gScriptNames[gNameAt++ % 9].c_str());
    return self->word[5];
}
uint32_t ReadWord(Fake *, unsigned, const uint32_t *) { return gScriptWords[gWordAt++ % 8]; }
// An object (slot 25: tag, out): the next target fake, counted for the caller; the 41st read throws (a count past what
// a case can hold stops there).
uint32_t ReadTarget(Fake *, unsigned, const uint32_t *a)
{
    if (++gTargetReads > 40) {
        Ev(evThrow);
        throw 7;
    }
    uint8_t *const at = static_cast<uint8_t *>(Ptr(a[1]));
    Ev(Rec(Word(at)));
    Fake *const target = TargetFake(gTargetReads * 5 + gTargetPick);
    ++target->refs;
    PutP(at, target);
    return 0;
}

// ---- Read ----
DIFF_TEST(IKChain_Read, 0x9e7fe0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"a record string", "no record string", "version 8 or more", "version below 8",
                                        "no targets",      "targets",          "count 2^31 or more", "R read",
                                        "R released",      "throws in the record", "throws later", "alloc fails",
                                        "a long name read", "mutated"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 rng(seed);
        ChainDraw d;
        d.Draw(rng);
        const bool record = rng() % 3 != 0;
        const unsigned vpick = rng() % 6;
        const uint32_t version = vpick < 2 ? 8 : vpick == 2 ? 7 : vpick == 3 ? 9 + rng() % 3 : vpick == 4 ? rng() % 7
                                                                                                         : DrawWord(rng);
        const uint32_t typeId = DrawWord(rng), infoResult = Drawn(rng()), refResult = Drawn(rng()), nameResult = Drawn(rng());
        const bool current = version >= 8;
        const int scriptRef = rng() % 3 != 0;
        std::string script[9];
        bool longName = false;
        for (std::string &n : script) n = DrawName(rng), longName |= n.size() > 15;
        uint32_t words[8];
        for (uint32_t &w : words) w = DrawWord(rng);
        const unsigned cpick = rng() % 6;
        const uint32_t count = cpick == 0 ? 0 : cpick < 4 ? 1 + rng() % 4 : cpick == 4 ? 5 + rng() % 10
                                                                                       : 0x80000000u + rng() % 3;
        words[current ? 6 : 4] = count;
        const uint32_t throwAt = rng() % 4 == 0 ? (rng() % 3 == 0 ? 1 : 1 + rng() % 30) : 0;
        const int failAt = rng() % 5 == 0 ? 1 + int(rng() % 6) : 0;
        const unsigned mutAt = rng() % 5 == 0 ? 1 + rng() % 24 : 0, mutKind = rng() % 4;
        const uint32_t targetPick = rng() % 6;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 1);
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            ChainWrap1<21>();
            Fake &reader = gFakes[0], &string = gFakes[1];
            reader.word[0] = record ? P(&string) : 0, reader.word[1] = typeId, reader.word[2] = version;
            reader.word[3] = infoResult, reader.word[4] = refResult, reader.word[5] = nameResult;
            reader.Set(26, "p", 0, &ReadInfo);
            reader.Set(24, "dp", 0, &ReadRef);
            reader.Set(22, "p", 0, &ReadName);
            reader.Set(10, "", 0, &ReadWord);
            reader.Set(25, "dp", 0, &ReadTarget);
            for (unsigned i = 0; i < 9; ++i) gScriptNames[i] = script[i];
            for (unsigned i = 0; i < 8; ++i) gScriptWords[i] = words[i];
            gNameAt = gWordAt = gTargetReads = 0, gScriptRef = scriptRef;
            gTargetPick = targetPick;
            ArmMutate(mutAt, mutKind);
            gThrowAt = throwAt;
            gProbe[0] = gChain + 0x10, gProbe[1] = gChain + 0x138;
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = ChainCall(3, static_cast<void *>(&reader));
            });
            gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
            if (!side) how0 = how;
            b.push_back(Rec(got));
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        paths.Hit(record ? 0 : 1);
        paths.Hit(current ? 2 : 3);
        if (how0 == 0) paths.Hit(count ? 5 : 4);
        if (count >= 0x80000000u) paths.Hit(6);
        if (scriptRef) paths.Hit(7);
        if (d.ref) paths.Hit(8);
        if (how0 == 1) paths.Hit(throwAt == 1 ? 9 : 10);
        if (how0 == 2) paths.Hit(11);
        if (longName) paths.Hit(12);
        if (mutAt) paths.Hit(13);
        if (!svcfx::Same(ctx, out[0], out[1], "chain read", seed)) return;
    }
    paths.Check(ctx, "chain read");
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
// An object (slot 27): the 41st throws (a count past what a case holds stops there).
uint32_t WriteTarget(Fake *self, unsigned, const uint32_t *)
{
    if (++gTargetWrites > 40) {
        Ev(evThrow);
        throw 7;
    }
    return self->word[2];
}
// A scripted slot 23 for the counts past the vector: target i's fake.
uint32_t __fastcall ScriptedTargetAt(void *, void *, uint32_t i)
{
    Ev(0x77840000u), Ev(i);
    return P(TargetFake(i));
}

DIFF_TEST(IKChain_Write, 0x9e8a50)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"written", "no targets", "targets", "count 2^31 or more", "no R",
                                        "R",       "throws in the record", "throws later", "record alloc fails",
                                        "mutated", "a long name"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        ChainDraw d;
        d.Draw(rng);
        const bool scripted = rng() % 6 == 0;
        const uint32_t scriptedCount = rng() % 2 ? 0x80000000u + rng() % 3 : 50 + rng() % 9;
        const uint32_t throwAt = rng() % 4 == 0 ? (rng() % 3 == 0 ? 1 : 1 + rng() % 30) : 0;
        const int failAt = rng() % 6 == 0 ? 1 : 0;
        const unsigned mutAt = rng() % 5 == 0 ? 1 + rng() % 30 : 0, mutKind = rng() % 4;
        const uint32_t r0 = rng(), r1 = rng(), r2 = rng(), r10 = DrawWord(rng), r25 = rng();
        bool longName = false;
        for (const std::string &n : d.names) longName |= n.size() > 15;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 4);
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            ChainWrap1<4>();
            ChainWrap0<45>(), ChainWrap0<37>(), ChainWrap0<38>(), ChainWrap0<41>(), ChainWrap0<42>();
            ChainWrap0<43>(), ChainWrap0<44>();
            if (scripted) {
                gChainCount = scriptedCount;
                gChainVt[47] = reinterpret_cast<void *>(&ScriptedCount);
                gChainVt[23] = reinterpret_cast<void *>(&ScriptedTargetAt);
            } else {
                ChainWrap0<47>(), ChainWrap1<23>();
            }
            Fake &writer = gFakes[0];
            writer.word[0] = r0, writer.word[1] = r1, writer.word[2] = r2;
            writer.Set(28, "p", 0, &WriteInfo);
            writer.Set(25, "p", r25);
            writer.Set(24, "p", 0, &WriteName);
            writer.Set(10, "d", r10);
            writer.Set(27, "p", 0, &WriteTarget);
            gTargetWrites = 0;
            ArmMutate(mutAt, mutKind);
            gThrowAt = throwAt;
            gProbe[0] = gChain + 0x10, gProbe[1] = gChain + 0x138;
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = ChainCall(5, static_cast<void *>(&writer));
            });
            gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
            if (!side) how0 = how;
            b.push_back(got);
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        if (how0 == 0) paths.Hit(0), paths.Hit(d.count ? 2 : 1);
        if (scripted && scriptedCount >= 0x80000000u) paths.Hit(3);
        paths.Hit(d.ref ? 5 : 4);
        if (how0 == 1) paths.Hit(throwAt == 1 ? 6 : 7);
        if (how0 == 2) paths.Hit(8);
        if (mutAt) paths.Hit(9);
        if (longName) paths.Hit(10);
        if (!svcfx::Same(ctx, out[0], out[1], "chain write", seed)) return;
    }
    paths.Check(ctx, "chain write");
}

// ---- GetTypeInfo (slot 4): allocations failed one at a time ----
DIFF_TEST(IKChain_GetTypeInfo, 0x9e8880)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    Scope scope;
    static const char *const names[] = {"built", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed * 3 + 1);
        const int failAt = rng() % 3 ? 0 : 1;
        ChainDraw d;
        d.Draw(rng);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 2);
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            uint8_t *const record = gArea + 0x300;
            for (uint32_t i = 0; i < 0x10; i += 4) Put(record + i, Drawn(fill()));
            Blob &b = out[side];
            void *result = nullptr;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                result = ChainCall<void *>(4, static_cast<void *>(record));
            });
            b.push_back(Rec(P(result)));
            for (uint32_t i = 0; i < 0x10; i += 4) b.push_back(Rec(Word(record + i)));
            if (how == 0) {
                const uint8_t *const s = static_cast<const uint8_t *>(Ptr(Word(record)));
                DumpName(b, s);
                LogString(s);
            }
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        paths.Hit(failAt);
        if (!svcfx::Same(ctx, out[0], out[1], "chain type info", seed)) return;
    }
    paths.Check(ctx, "chain type info");
}

// ---- SetRef (slot 20; its eax not compared: the original leaves the caller's there when R is unchanged) ----
DIFF_TEST(IKChain_SetRef, 0x9e85a0)
{
    Scope scope;
    static const char *const names[] = {"same", "set from null", "cleared", "replaced"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        ChainDraw d;
        d.Draw(rng);
        const unsigned pick = rng() % 4;
        if (pick == 1) d.ref = false;
        if (pick == 2 || pick == 3) d.ref = true;
        // The new R: the same as now, the holder, null, or a second holder (gArea + 0x390, leading to fake 10).
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 7);
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            uint8_t *const second = gArea + 0x390;
            Put(second, Drawn(fill())), PutP(second + 4, gVbt[3]);
            MakeVbt(3, kChainVbt, 0, second, &gFakes[10]);
            void *const now = d.ref ? static_cast<void *>(RefHolder()) : nullptr;
            void *const next = pick == 0 ? now : pick == 1 ? static_cast<void *>(RefHolder())
                                             : pick == 2 ? nullptr : static_cast<void *>(second);
            gProbe[0] = gChain + 0x10;
            Blob &b = out[side];
            Ended(b, [&] { ChainCall<void>(20, next); });
            gProbe[0] = nullptr;
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "chain set ref", seed)) return;
    }
    paths.Check(ctx, "chain set ref");
}

// ---- AddTarget (slot 21): the fast path, growth (the library's), allocation failures, a throwing slot 1 ----
DIFF_TEST(IKChain_AddTarget, 0x9e7c00)
{
    Scope scope;
    static const char *const names[] = {"room", "grows from empty", "grows", "alloc fails", "many (at capacity)",
                                        "the target added again"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        ChainDraw d;
        d.Draw(rng);
        if (rng() % 3 == 0) d.room = 0;
        if (rng() % 5 == 0) d.count = 0, d.room = 0;
        const unsigned which = rng() % kTargetFakes;
        const int failAt = d.room == 0 && rng() % 4 == 0 ? 1 : 0;
        const bool again = d.count && rng() % 4 == 0;
        Blob out[2];
        int how0 = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 10);
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            void *const target = again ? Ptr(Word(Ptr(Word(gChain + 0x134)))) : static_cast<void *>(TargetFake(which));
            gProbe[0] = gChain + 0x138, gProbe[1] = gChain + 0x13c;
            Blob &b = out[side];
            uint32_t got = 0;
            const int how = Ended(b, [&] {
                gFailAt = failAt;
                got = ChainCall(21, target);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) how0 = how;
            b.push_back(Rec(got));
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        if (how0 == 2) paths.Hit(3);
        else if (d.room) paths.Hit(0);
        else paths.Hit(d.count ? 2 : 1);
        if (d.count >= 5 && d.room == 0) paths.Hit(4);
        if (again) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "chain add target", seed)) return;
    }
    paths.Check(ctx, "chain add target");
}

// ---- RemoveAt (slot 22): first, middle, last, nulls and repeats around it, the end moved by a callee ----
DIFF_TEST(IKChain_RemoveAt, 0x9e82f0)
{
    Scope scope;
    static const char *const names[] = {"the only one", "the first", "a middle one", "the last", "a null last",
                                        "equal neighbours", "end moved", "R or words changed", "vector moved",
                                        "elements probed"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        ChainDraw d;
        d.Draw(rng, true);
        if (d.count == 0) d.count = 1 + rng() % 6;
        const unsigned pick = rng() % 3;
        uint32_t index = pick == 0 ? 0 : pick == 1 ? d.count - 1 : rng() % d.count;
        const unsigned mutAt = rng() % 3 == 0 ? 1 + rng() % 8 : 0, mutKind = rng() % 3;
        // RemoveAt reads the end once, after slot 7 (call 1), and shifts until it meets it (!=): the end moved back
        // there with the last one removed runs past the block in the original. Undefined; such cases remove another.
        if (mutAt == 1 && mutKind == 1 && d.count >= 2 && index == d.count - 1) index = rng() % (d.count - 1);
        if (d.target[index] < 0) d.target[index] = int(rng() % kTargetFakes);
        if (rng() % 4 == 0 && d.count >= 2) d.target[index + 1 < d.count ? index + 1 : index - 1] = d.target[index];
        const bool moved = seed % 5 == 0;      // slot 7's callee moves the vector: the base and the end are read after
        const bool elements = seed % 5 == 1;   // what the shift's AddRef and Release see of the elements
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::mt19937 fill(seed * 7 + 11);
            ChainTables(side);
            MakeVbt(0, kChainVbt, 0);
            Building([&] { LayChain(gChain, fill, 0, d); });
            ArmMutate(mutAt, mutKind);
            gProbe[0] = gChain + 0x134, gProbe[1] = gChain + 0x138;
            uint8_t *const block = static_cast<uint8_t *>(Ptr(Word(gChain + 0x134)));
            if (moved) {
                const uint32_t bytes = Word(gChain + 0x13c) - Word(gChain + 0x134);
                Building([&] { gMutSpare = static_cast<uint8_t *>(NewStub(bytes)); });
                std::memcpy(gMutSpare, block, bytes);
                ArmMutate(1, kMoveVector);
            } else if (elements) {
                gProbe[0] = block + 4 * index;
                if (index + 1 < d.count) gProbe[1] = block + 4 * (index + 1);
            }
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] { got = ChainCall(22, index); });
            gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
            // With a null last element (the drawn one, or one a callee nulled) the image returns the end pointer left
            // in eax, which no caller reads and ours does not reproduce (it returns 0). Release's answers are small
            // counts, so a pointer-sized word is that case and is compared as 0.
            b.push_back(Rec(got >= 0x10000u ? 0u : got));
            DumpChain(b, gChain);
            Events(b);
            EndSide(b);
        }
        if (d.count == 1) paths.Hit(0);
        else paths.Hit(index == 0 ? 1 : index == d.count - 1 ? 3 : 2);
        if (d.target[d.count - 1] < 0) paths.Hit(4);
        for (unsigned i = index; i + 1 < d.count; ++i)
            if (d.target[i] == d.target[i + 1]) {
                paths.Hit(5);
                break;
            }
        if (!moved && mutAt && mutKind == 1) paths.Hit(6);
        if (!moved && mutAt && mutKind != 1) paths.Hit(7);
        if (moved) paths.Hit(8);
        if (elements && index + 1 < d.count) paths.Hit(9);
        if (!svcfx::Same(ctx, out[0], out[1], "chain remove at", seed)) return;
    }
    paths.Check(ctx, "chain remove at");
}

// ---- RefPtrVector::Destroy (0x14c060, group cTSBehaviorTree), as the chain's destructor frees its targets: each
// delete's block and size compared (its own test in tests/simantics_behavior_tree.cpp sees only that the storage is
// freed), with storage of 0x1000 bytes and more aligned as the original's allocator lays it out ----
DIFF_TEST(IKChain_TargetVectorDestroy, 0x14c060)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x14c060), reinterpret_cast<Fn>(Addr(&RefPtrVector::Destroy))};
    Scope scope;
    static const char *const names[] = {"no storage", "no elements", "small", "just under 0x1000 bytes",
                                        "0x1000 bytes and more"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 5;
        const uint32_t cap = pick == 0 ? 0 : pick == 1 ? 1 + rng() % 4 : pick == 2 ? 1 + rng() % 40 : pick == 3 ? 0x3ff
                                                                                    : rng() % 3 ? 0x400 + rng() % 0x100 : 0x400;
        const uint32_t count = pick < 2 ? 0 : rng() % (cap + 1);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            void **first = nullptr;
            Building([&] {
                if (!cap) return;
                if (cap * 4 >= 0x1000) {
                    uint8_t *const raw = static_cast<uint8_t *>(NewStub(cap * 4 + 0x23));
                    first = reinterpret_cast<void **>((reinterpret_cast<uintptr_t>(raw) + 0x23) & ~uintptr_t(0x1f));
                    first[-1] = raw;
                } else {
                    first = static_cast<void **>(NewStub(cap * 4));
                }
            });
            std::mt19937 fill(seed * 3 + 1);
            for (uint32_t i = 0; i < count; ++i)
                first[i] = fill() % 5 == 0 ? nullptr : static_cast<void *>(TargetFake(fill()));
            void *v[3] = {first, first ? first + count : nullptr, first ? first + cap : nullptr};
            Blob &b = out[side];
            Ended(b, [&] { fns[side](v, nullptr); });
            for (void *w : v) b.push_back(Rec(P(w)));
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "target vector destroy", seed)) return;
    }
    paths.Check(ctx, "target vector destroy");
}

// ---- the slots test (lane 261123n, real C++ inheritance): every slot of both tables the object carries, called
// through the object's own vtables on an object each side builds itself in a heap block: the original side with the
// image's constructor 0x9e7550 (the image's tables: its vtordisp thunks and bodies run), ours with our compiler's
// constructor (the hook row's entry; our tables: our compiler's thunks and our overrides run). The face slots the other
// tests reach only through copies of the table (with our bodies at their slots), the vtordisp thunks of every face slot
// (GetOwner's body, folded with an unrelated class's, only here as ours), and the primary slot 0 (the deleting
// destructor) are called here as the game calls them. slotaudit lists no slot of the class's own (both faces are new,
// their interface slots pure); every slot of both tables is called anyway.
//
// Per trial a script (the same on both sides): AddRef first (the count from 0 to 1), then drawn face slots 0..50
// (Release only while the count stays above 1; RemoveTargetAt and GetTargetAt only below the count, otherwise the count
// is asked; the owner set is null or fake 2, whose slot 6 answers a drawn word; R set null or the R holder (its face
// fake 3); targets added are fakes 4..9 with scripted slots 7, 15, 28 and 29; Read and Write with the scripted reader
// and writer above (Read's version 8 or 7, its target count 0..3); FindTagged, AnyTargetAccepts and HasFlag with a value
// the chain holds, one bit off, or drawn). The end: Releases until the object is deleted, or primary slot 0 called
// directly with flag 1 (deleted) or 0 (kept, then dumped). Compared after each call: how it ended, eax (al for the
// bools; not SetRef's, which the original leaves as the caller's when R is unchanged: IKChain_SetRef; nor SetName8's for a name over 15 characters, which is what freeing its local
// leaves: IKChain_FaceSetName8), the out words,
// the object's words (our tables recorded as the image's: IKVtWord), the targets, the fakes' counts, and at the end the
// events. Fixture buffers start each side cleared (StartChain, then the areas zeroed).
uint32_t CallChain(void *self, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(self, slot, args, a);
}

DIFF_TEST(IKChain_Slots, 0x9e7550)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(0x9e7550),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cIKChain_Constructor))};
    Scope scope;
    static const char *const names[] = {
        "QueryInterface", "AddRef", "Release (kept)", "Read", "GetTypeInfo", "Write", "GetOwnerInfo", "SetOwner",
        "SetName", "SetName3", "SetName5", "SetName7", "SetName8", "SetName9", "SetNameCrc", "SetSwappedNameCrc",
        "SetName3Crc", "SetName5Crc", "SetSwappedName3Crc", "SetSwappedName5Crc", "SetRef", "AddTarget",
        "RemoveTargetAt", "GetTargetAt", "GetTargetAt (const)", "GetOwner", "GetName", "GetSwappedName", "GetName3",
        "GetSwappedName3", "GetName5", "GetSwappedName5", "GetName7", "GetName8", "GetName9", "Crc 35", "Crc 36",
        "Crc 37", "Crc 38", "Crc 39", "Crc 40", "Crc 41", "Crc 42", "Crc 43", "Crc 44", "GetRef", "IndexOfTarget",
        "GetTargetCount", "FindTagged", "AnyTargetAccepts", "HasFlag",
        // 51..
        "own iid", "no out pointer", "owner set", "long name", "found", "accepted", "flag", "index found",
        "read targets", "R set", "deleted by Release", "slot 0 (1)", "slot 0 (0)"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0x1d55b138, 0xbb11a53e, 1, 0x5b0aaa74, 0x1d55b139};
    static const uint32_t tags[] = {0xfb5b3383u, 0xe9c7f1adu};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed * 5 + 17);
        struct Step {
            unsigned op;
            uint32_t a, b, c;
            bool flag;
            std::string text, script[9];
            uint32_t words[8];
        } steps[48];
        const unsigned count = 8 + rng() % 40;
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            // AddRef first; AddTarget drawn more often so the target slots see targets.
            s.op = i == 0 ? 1 : rng() % 5 == 0 ? 21 : rng() % kChainSlots;
            s.a = rng(), s.b = DrawWord(rng), s.c = rng(), s.flag = rng() % 4 == 0;
            s.text = DrawName(rng);
            for (std::string &n : s.script) n = DrawName(rng);
            for (uint32_t &w : s.words) w = DrawWord(rng);
            if (s.op == 0) s.a = rng() % 6 ? iids[rng() % std::size(iids)] : rng();
        }
        TargetScript script;
        script.Draw(rng);
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartChain();
            std::memset(gChain, 0, sizeof(gChain)), std::memset(gArea, 0, sizeof(gArea));
            std::memset(gText, 0, sizeof(gText));
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(cIKChain::kSize)); });
            std::mt19937 fill(seed * 7 + 19);
            for (uint32_t i = 0; i < cIKChain::kSize; i += 4) Put(self + i, Drawn(fill()));
            Put(RefHolder(), Drawn(fill())), PutP(RefHolder() + 4, gVbt[2]);
            MakeVbt(2, kChainVbt, 0, RefHolder(), &gFakes[3]);
            script.Apply();
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](self, nullptr, 1); });
            DumpChain(b, self);
            void *const face = self + kChainFace;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                unsigned op = s.op;
                const uint32_t targets = (Word(self + 0x138) - Word(self + 0x134)) / 4;
                if (op == 2 && Word(self + 8) < 2) op = 1;
                if ((op == 22 || op == 23 || op == 24) && targets == 0) op = 47;
                b.push_back(0x5200u | op);
                Fake &io = gFakes[0], &string = gFakes[1], &owner = gFakes[2];
                owner.Set(6, "", s.c);
                const bool current = s.a % 3 != 0;
                if (op == 3) {
                    io.word[0] = s.flag ? 0 : P(&string), io.word[1] = s.b, io.word[2] = current ? 8 : 7;
                    io.word[3] = s.c, io.word[4] = s.a ^ 0x55, io.word[5] = s.c ^ 0xaa;
                    io.Set(26, "p", 0, &ReadInfo), io.Set(24, "dp", 0, &ReadRef), io.Set(22, "p", 0, &ReadName);
                    io.Set(10, "", 0, &ReadWord), io.Set(25, "dp", 0, &ReadTarget);
                    for (unsigned n = 0; n < 9; ++n) gScriptNames[n] = s.script[n];
                    for (unsigned n = 0; n < 8; ++n) gScriptWords[n] = s.words[n];
                    gScriptWords[current ? 6 : 4] = s.c % 4;
                    gNameAt = gWordAt = gTargetReads = 0, gScriptRef = s.b % 2, gTargetPick = s.a % 6;
                }
                if (op == 5) {
                    io.word[0] = s.a, io.word[1] = s.c, io.word[2] = s.b;
                    io.Set(28, "p", 0, &WriteInfo), io.Set(25, "p", s.c ^ 1), io.Set(24, "p", 0, &WriteName);
                    io.Set(10, "d", s.b ^ 3), io.Set(27, "p", 0, &WriteTarget);
                    gTargetWrites = 0;
                }
                const char *const text = PutText(gText, sizeof(gText), s.text, 0);
                const uint32_t wordAt = Word(self + 0x140 + 4 * (s.a % 10));
                const uint32_t value = s.b % 4 < 2 ? wordAt : s.b % 4 == 2 ? wordAt ^ (1u << (s.a % 32)) : s.c;
                const uint32_t index = targets ? s.a % targets : 0;
                Put(gArea + 0x1f0, 0x5a5a5a5a);
                for (uint32_t at = 0x1e0; at < 0x1f0; at += 4) Put(gArea + at, 0x5a5a5a5a);
                uint32_t r = 0;
                Ended(b, [&] {
                    switch (op) {
                    case 0: r = CallChain(face, 0, 2, s.a, s.flag ? 0 : P(gArea + 0x1f0)) & 0xff; break;
                    case 3: case 5: r = CallChain(face, op, 1, P(&io)); break;
                    case 4: r = CallChain(face, 4, 1, P(gArea + 0x1e0)); break;
                    case 7: r = CallChain(face, 7, 1, s.flag ? 0 : P(&owner)); break;
                    case 20: CallChain(face, 20, 1, s.flag ? 0 : P(RefHolder())); break;
                    case 21: r = CallChain(face, 21, 1, P(TargetFake(s.a))); break;
                    case 22: case 23: case 24: r = CallChain(face, op, 1, index); break;
                    case 46: r = CallChain(face, 46, 1, s.flag ? s.c : P(TargetFake(s.a))); break;
                    case 48: r = CallChain(face, 48, 2, value, s.b % 3 ? tags[s.c % 2] : s.c) & 0xff; break;
                    case 49: r = CallChain(face, 49, 1, value) & 0xff; break;
                    case 50: r = CallChain(face, 50, 1, s.flag ? s.c : s.b % 3) & 0xff; break;
                    default:
                        if (op >= 8 && op <= 13) r = CallChain(face, op, 1, P(text));
                        else if (op >= 14 && op <= 19) r = CallChain(face, op, 1, s.b);
                        else r = CallChain(face, op, 0); // 1, 2, 6, 25..45, 47
                        break;
                    }
                });
                // Slot 12's word: the original's swapped-name CRC register is only the result for a short name (as
                // IKChain_FaceSetName8).
                // Slots 14..19 return what the string's FromChar left in eax (undefined, no caller reads it).
                if (op >= 14 && op <= 19) r = 0;
                if (op != 12 || s.text.size() <= 15) b.push_back(Rec(r));
                if (op >= 26 && op <= 34) LogText(static_cast<const char *>(Ptr(r)));
                if (op == 0) b.push_back(Rec(Word(gArea + 0x1f0)));
                if (op == 4) {
                    for (uint32_t at = 0x1e0; at < 0x1ec; at += 4) b.push_back(Rec(Word(gArea + at)));
                    DumpName(b, static_cast<const uint8_t *>(Ptr(Word(gArea + 0x1e0))));
                }
                DumpChain(b, self);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == 0 && (s.a == 0x1d55b138 || s.a == 0xbb11a53e)) paths.Hit(51);
                    if (op == 0 && s.flag) paths.Hit(52);
                    if (op == 7 && !s.flag) paths.Hit(53);
                    if (op >= 8 && op <= 13 && s.text.size() > 15) paths.Hit(54);
                    if (op == 48 && r) paths.Hit(55);
                    if (op == 49 && r) paths.Hit(56);
                    if (op == 50 && r) paths.Hit(57);
                    if (op == 46 && r != 0xffffffffu) paths.Hit(58);
                    if (op == 3 && s.c % 4) paths.Hit(59);
                    if (op == 20 && !s.flag) paths.Hit(60);
                }
            }
            if (end == 0) {
                Ended(b, [&] {
                    while (Word(self + 8) > 1) b.push_back(CallChain(face, 2, 0));
                    b.push_back(CallChain(face, 2, 0));
                });
            } else {
                bool wasLong[9];
                for (unsigned n = 0; n < 9; ++n) wasLong[n] = Word(self + ChainName(n) + 0x18) > 15;
                uint32_t r = 0;
                Ended(b, [&] { r = CallChain(self, 0, 1, end == 1 ? 1 : 0); });
                b.push_back(Rec(r));
                if (end == 2) { // kept: the destroyed object's words (a long name's buffer freed: not read)
                    for (uint32_t at = 0; at < 0x14; at += 4) b.push_back(Rec(IKVtWord(Word(self + at))));
                    for (unsigned n = 0; n < 9; ++n) DumpStaleName(b, self + ChainName(n), wasLong[n]);
                    for (uint32_t at = 0x134; at < cIKChain::kSize; at += 4) b.push_back(Rec(IKVtWord(Word(self + at))));
                }
            }
            b.push_back(Rec(Word(RefHolder()))), b.push_back(Rec(Word(RefHolder() + 4)));
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(61 + end);
        if (!svcfx::Same(ctx, out[0], out[1], "chain slots", seed)) return;
    }
    paths.Check(ctx, "chain slots");
}

} // namespace
