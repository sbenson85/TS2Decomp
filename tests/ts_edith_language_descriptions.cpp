// Differential tests for the names and descriptions of behaviour nodes (src/ts/cEdithLanguageFormattersL0.h and slots 4, 6
// and 7 of src/ts/cEdithLanguage.h): the text each appends, the strings it asks for and in which order, and that it leaves
// nothing allocated.
//
// The resource manager is the fake of tests/ts_string_fake.h: whether an entry of a string set exists and what it says
// depend on its key and the seed alone, so a wrong set, entry or group shows. Everything else is a recording fake.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// 0x4453f0: a parameter or local without a name is looked up in the string set numbered by the last argument (0x445746), so
//   in set 1 when that hides the owner. The game has no such set; the fake has none either, and the question is not compared.
// 0x4453f0: the original asks a behaviour for its semi-global source, and an object for its behaviour, twice (0x445571 and
//   0x44558b); both are plain getters, so their calls are not compared.
// 0x44a810: the original asks the node for its opcode at each use (0x44a836, 0x44a883, 0x44a8bb, 0x44aa8b), a plain getter
//   too; and the kinds of trees are 0 to 3, though 0x44a8cd would take another for none.
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "simantics/SimAnticsParams.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithLanguageFormattersL0.h"
#include "ts_services_fixture.h"
#include "ts_string_fake.h"

#include <cstring>
#include <iterator>
#include <optional>
#include <random>
#include <set>
#include <string>

using namespace svcfx;

namespace {

// ---- texts and string sets ----

uint32_t Mix(uint32_t a, uint32_t b)
{
    a = (a ^ b) * 0x9e3779b1u;
    return a ^ a >> 15;
}

std::string TextFor(uint32_t key)
{
    static const size_t lengths[] = {0, 1, 4, 5, 9, 14, 15, 16, 31, 60};
    std::mt19937 r(key);
    std::string s(lengths[r() % std::size(lengths)], ' ');
    for (char &c : s) c = r() % 12 ? static_cast<char>('a' + r() % 26) : '%';
    return s;
}

uint64_t gFound, gMissing;

struct Strings {
    tsfake::ManagerFixture manager;
    std::vector<tsfake::Ask> asks;

    explicit Strings(difftest::Context &ctx) : manager(ctx) { asks.reserve(64); }
    ~Strings() { tsfake::gRecording = false; }
    void Start(uint32_t seed)
    {
        manager.Reset(tsfake::Mode::Present);
        tsfake::gRecording = false; // the answerer below keeps what is compared
        asks.clear();
        tsfake::gAnswerer = [this, seed](const tsfake::Ask &ask, std::string &text) {
            if (ask.instance >> 16 == 1) return false; // no such set (the first narrowing)
            asks.push_back(ask);
            const uint32_t key = Mix(Mix(seed, ask.instance), ask.group);
            const bool found = key % 3 != 0;
            ++(found ? gFound : gMissing);
            if (found) text = TextFor(key);
            return found;
        };
    }
};

// What a call left behind.
struct Seen {
    std::string text;
    std::vector<tsfake::Ask> asks;
    Blob calls;
    long long blocks = 0; // allocated and not freed, `out` gone
    int resources = 0;    // likewise of the string resources

    bool operator==(const Seen &o) const
    {
        return text == o.text && asks == o.asks && calls == o.calls && blocks == o.blocks && resources == o.resources;
    }
};

// Runs `call(out)` for one side, on a text of `initial`.
template <class Call> Seen Observe(Strings &strings, uint32_t seed, const std::string &initial, Call call)
{
    Seen seen;
    seen.text.reserve(1000);
    strings.Start(seed);
    gEv.clear();
    {
        difftest::AllocationCounter counter;
        {
            cRZString out(initial.c_str());
            call(&out);
            difftest::NotCounted bookkeeping;
            seen.text = out.ToChar();
        }
        counter.Stop();
        seen.blocks = counter.Blocks();
    }
    seen.asks = strings.asks;
    seen.calls = gEv;
    seen.resources = tsfake::gResourcesCreated - tsfake::gResourcesReleased;
    return seen;
}

bool Same(difftest::Context &ctx, const Seen &original, const Seen &ours, uint32_t seed)
{
    ++ctx.cases;
    if (original == ours) return true;
    size_t at = 0;
    while (at < original.calls.size() && at < ours.calls.size() && original.calls[at] == ours.calls[at]) ++at;
    ctx.Fail("seed %u: original \"%s\", ours \"%s\"; asks %zu/%zu%s, calls %zu/%zu (same up to %zu), blocks %lld/%lld, resources %d/%d",
             seed, original.text.c_str(), ours.text.c_str(), original.asks.size(), ours.asks.size(),
             original.asks == ours.asks ? "" : " (different)", original.calls.size(), ours.calls.size(), at, original.blocks,
             ours.blocks, original.resources, ours.resources);
    return false;
}

// A value of 16 bits as operands hold them: mostly small, sometimes at an edge or anything.
uint16_t Value(std::mt19937 &r)
{
    static const uint16_t edges[] = {0x7ffe, 0x7fff, 0x8000, 0xfffe, 0xffff};
    switch (r() % 6) {
    case 0: return edges[r() % std::size(edges)];
    case 1: return static_cast<uint16_t>(r());
    default: return static_cast<uint16_t>(r() % 8);
    }
}

XPrimParam RandomParam(std::mt19937 &r)
{
    XPrimParam param;
    for (uint8_t &byte : param.mData) byte = static_cast<uint8_t>(r());
    return param;
}

std::string InitialText(std::mt19937 &r) { return r() % 3 ? TextFor(r()) : ""; }

// ---- the describers ----

using Describer = void(__stdcall *)(const XPrimParam *, cITSObjectSelector *, cIGZString *);
using TreeDescriber = void(__stdcall *)(const XPrimParam *, cITSObjectSelector *, cIGZString *, uint32_t);
using FlagsDescriber = void(__stdcall *)(const XPrimParam *, cIGZString *);

void CallDescriber(Describer f, const XPrimParam *param, cIGZString *out) { f(param, reinterpret_cast<cITSObjectSelector *>(&F(1)), out); }
void CallDescriber(TreeDescriber f, const XPrimParam *param, cIGZString *out)
{
    f(param, reinterpret_cast<cITSObjectSelector *>(&F(1)), out, 0x1005);
}
void CallDescriber(FlagsDescriber f, const XPrimParam *param, cIGZString *out) { f(param, out); }

// Compares a describer on random operands, which `shape(param, rng)` makes likelier to mean something. At least `texts`
// different descriptions must come of it.
template <class Fn, class Shape> void CompareDescriber(difftest::Context &ctx, uint32_t rva, Fn ours, size_t texts, Shape shape)
{
    Strings strings(ctx);
    ResetAll();
    std::set<std::string> different;
    bool warm = false;
    for (const uint32_t seed : fuzz::Seeds(1500)) {
        std::mt19937 r(seed * 2654435761u + rva);
        XPrimParam param = RandomParam(r);
        shape(param, r);
        const XPrimParam before = param;
        const std::string initial = InitialText(r);
        const auto run = [&](Fn f) { return Observe(strings, seed, initial, [&](cIGZString *out) { CallDescriber(f, &param, out); }); };
        if (!warm) run(ctx.Original<Fn>(rva)), run(ours), warm = true; // what a first call allocates for good
        const Seen original = run(ctx.Original<Fn>(rva));
        if (!Same(ctx, original, run(ours), seed)) return;
        if (std::memcmp(before.mData, param.mData, sizeof param.mData)) return ctx.Fail("seed %u: the operands were written", seed);
        if (original.blocks || original.resources) return ctx.Fail("seed %u: the original leaks", seed);
        different.insert(original.text.substr(initial.size() < original.text.size() ? initial.size() : 0));
    }
    fuzz::RequireOccurred(ctx, "a description unlike the others", different.size(), texts);
}

const auto kAnyOperands = [](XPrimParam &, std::mt19937 &) {};
const auto kValueAt4 = [](XPrimParam &param, std::mt19937 &r) { param.Word(4) = Value(r); };

} // namespace

DIFF_TEST(EdithDescribe_GenericSimCall, 0x43f7b0) { CompareDescriber(ctx, 0x43f7b0, &edith::DescribeGenericSimCall, 200, kValueAt4); }
DIFF_TEST(EdithDescribe_GosubAction, 0x43f970) { CompareDescriber(ctx, 0x43f970, &edith::DescribeGosubAction, 200, kValueAt4); }
DIFF_TEST(EdithDescribe_TurnTowards, 0x448590) { CompareDescriber(ctx, 0x448590, &edith::DescribeTurnTowards, 200, kValueAt4); }
DIFF_TEST(EdithDescribe_KillObject, 0x4400c0) { CompareDescriber(ctx, 0x4400c0, &edith::DescribeKillObject, 200, kValueAt4); }
DIFF_TEST(EdithDescribe_CallFunctionalTree, 0x43b130) { CompareDescriber(ctx, 0x43b130, &edith::DescribeCallFunctionalTree, 200, kValueAt4); }
DIFF_TEST(EdithDescribe_Tutorial, 0x448780) { CompareDescriber(ctx, 0x448780, &edith::DescribeTutorial, 200, kAnyOperands); }
DIFF_TEST(EdithDescribe_GotoRelative, 0x43fb30) { CompareDescriber(ctx, 0x43fb30, &edith::DescribeGotoRelative, 200, kAnyOperands); }
DIFF_TEST(EdithDescribe_TokenFlags, 0x4412a0) { CompareDescriber(ctx, 0x4412a0, &edith::DescribeTokenFlags, 12, kAnyOperands); }

DIFF_TEST(EdithDescribe_Update, 0x449100)
{
    CompareDescriber(ctx, 0x449100, &edith::DescribeUpdate, 200,
                     [](XPrimParam &param, std::mt19937 &r) { param.Word(4) = Value(r), param.Word(6) = Value(r); });
}

DIFF_TEST(EdithDescribe_Find5WorstMotives, 0x43e7f0)
{
    CompareDescriber(ctx, 0x43e7f0, &edith::DescribeFind5WorstMotives, 200,
                     [](XPrimParam &param, std::mt19937 &r) { param.Word(8) = Value(r), param.Word(0xa) = Value(r); });
}

DIFF_TEST(EdithDescribe_Snap, 0x4477d0)
{
    CompareDescriber(ctx, 0x4477d0, &edith::DescribeSnap, 200, [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        param.Word(6) = Value(r); // 0 to 5 among others: 0, 3 and 4 name a slot
        param.Word(0xe) = static_cast<uint16_t>(r() % 3);
    });
}

DIFF_TEST(EdithDescribe_UserEvent, 0x4493b0)
{
    CompareDescriber(ctx, 0x4493b0, &edith::DescribeUserEvent, 100, [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        if (r() % 4) param.Byte(7) = static_cast<uint8_t>(r() % 5); // 1 to 3 have names
    });
}

DIFF_TEST(EdithDescribe_Loco, 0x4402c0)
{
    CompareDescriber(ctx, 0x4402c0, &edith::DescribeLoco, 100, kValueAt4);
}

// 0x43eab0: no motives, each one alone, and several.
DIFF_TEST(EdithDescribe_FindBestAction, 0x43eab0)
{
    CompareDescriber(ctx, 0x43eab0, &edith::DescribeFindBestAction, 300, [](XPrimParam &param, std::mt19937 &r) {
        switch (r() % 4) {
        case 0: param.Word(4) = 0; break;
        case 1: param.Word(4) = static_cast<uint16_t>(1u << r() % 16); break;
        }
    });
}

// 0x445f60: F(1) is the object, F(2) its behaviour with the global trees' file F(3) and its own F(4); F(5) is the framework,
// which makes the sound info F(6).
DIFF_TEST(EdithDescribe_PlaySound, 0x445f60)
{
    static bool made, known;
    static std::string soundName;
    AllocatorScope allocator;
    Strings strings(ctx);
    Globals globals;
    gFrameworkIndex = 5;
    uint64_t named[2] = {}, unnamed = 0, unmade = 0, sampled = 0;
    bool warm = false;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        std::mt19937 r(seed * 2654435761u + 17);
        XPrimParam param = RandomParam(r);
        static const uint16_t sounds[] = {0, 1, 9999, 10000, 10001, 0x7fff, 0x8000, 0xffff};
        if (r() % 4) param.Word(4) = sounds[r() % std::size(sounds)];
        static const uint16_t rates[] = {0, 1, 255, 256, 257, 512, 0xffff};
        if (r() % 4) param.Word(6) = rates[r() % std::size(rates)];
        if (r() % 3 == 0) param.Byte(9) = 0;
        made = r() % 8 != 0, known = r() % 3 != 0;
        soundName = TextFor(r());
        const std::string initial = InitialText(r);
        const auto run = [&](Describer describe) {
            ResetAll();
            F(1).Set(18, "", &F(2));
            F(2).Set(14, "", &F(3));
            F(2).Set(16, "", &F(4));
            F(5).Set(3, "ddp", 0, [](Obj *, uint32_t *args) {
                if (made) *reinterpret_cast<uint32_t *>(uintptr_t(args[2])) = P(&F(6)), ++F(6).refs;
                return fuzz::DirtyBool(made, args[0]);
            });
            F(6).Set(3, "pd", 0, [](Obj *, uint32_t *args) { return fuzz::DirtyBool(known, args[1]); });
            F(6).Set(5, "p", 0, [](Obj *, uint32_t *args) {
                reinterpret_cast<cIGZString *>(uintptr_t(args[0]))->FromChar(soundName.c_str());
                return 1u;
            });
            Seen seen = Observe(strings, seed, initial, [&](cIGZString *out) { CallDescriber(describe, &param, out); });
            seen.calls.push_back(uint32_t(F(6).refs));
            return seen;
        };
        const Describer original = ctx.Original<Describer>(0x445f60);
        if (!warm) run(original), run(&edith::DescribePlaySound), warm = true;
        const Seen expected = run(original);
        if (!Same(ctx, expected, run(&edith::DescribePlaySound), seed)) return;
        if (expected.calls.back() != 1000 || expected.blocks) return ctx.Fail("seed %u: the original leaks", seed);
        if (!made) ++unmade;
        else if (known) ++named[static_cast<int16_t>(param.Word(4)) >= 10000];
        else ++unnamed;
        sampled += expected.text.find("sampled") != std::string::npos;
    }
    fuzz::RequireOccurred(ctx, "a sound of the object's with a name", named[0], 100);
    fuzz::RequireOccurred(ctx, "a global sound with a name", named[1], 100);
    fuzz::RequireOccurred(ctx, "a sound without a name", unnamed, 100);
    fuzz::RequireOccurred(ctx, "no sound info", unmade, 100);
    fuzz::RequireOccurred(ctx, "a sample rate", sampled, 100);
}

// The game's callers ask a cTSString, which is all a SetString holds, through this body (shared with other classes' flags).
DIFF_TEST(EdithSetString_IsLoaded, 0x1d12a0)
{
    using IsLoaded = bool(__thiscall *)(const edith::SetString *);
    Strings strings(ctx);
    gFound = gMissing = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        std::mt19937 r(seed * 2654435761u + 1);
        strings.Start(seed);
        const uint64_t foundBefore = gFound;
        const edith::SetString name(edith::kPrimitives, Value(r));
        ++ctx.cases;
        const bool original = ctx.Original<IsLoaded>(0x1d12a0)(&name);
        if (original != name.IsLoaded() || original != (gFound != foundBefore)) return ctx.Fail("seed %u: original %d", seed, original);
    }
    fuzz::RequireOccurred(ctx, "a string found", gFound, 50);
    fuzz::RequireOccurred(ctx, "no string", gMissing, 30);
}

// ---- through a language ----

namespace {

struct Languages {
    difftest::Context &ctx;
    AllocatorScope allocator;
    void *language[2];

    explicit Languages(difftest::Context &itsContext) : ctx(itsContext)
    {
        ResetAll();
        language[0] = ctx.Original<void *(__cdecl *)()>(0x449d30)();
        language[1] = cEdithLanguage::Create();
    }
    ~Languages()
    {
        for (int side = 0; side < 2; ++side) CallSlot<void *>(side, 18, 1u);
    }
    template <class R, class... A> R CallSlot(int side, unsigned slot, A... args)
    {
        void *const object = language[side];
        return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(object))[slot])(object, args...);
    }
};

// A plain getter's answer, value[I] of the fake; the call is not compared (see the narrowings).
template <unsigned I> uint32_t Getter(Obj *self, uint32_t *)
{
    difftest::NotCounted bookkeeping;
    gEv.resize(gEv.size() - 4); // the event, the fake, the slot, no arguments
    return self->value[I];
}

void SetText(uint32_t string, const std::string &text)
{
    if (!text.empty()) reinterpret_cast<cIGZString *>(uintptr_t(string))->FromChar(text.c_str());
}

constexpr uint32_t kSimSystemCell = 0x10cc290;

} // namespace

// Slots 4 and 7: the text replaced by the entry's, or by a word for none.
DIFF_TEST(EdithLanguage_Names, 0x44aca0) // and 0x44abf0
{
    Strings strings(ctx);
    Languages languages(ctx);
    gFound = gMissing = 0;
    bool warm = false;
    for (const uint32_t seed : fuzz::Seeds(1000)) {
        std::mt19937 r(seed * 2654435761u + 4);
        const std::string initial = InitialText(r);
        const uint32_t value = Value(r) | (r() % 2 ? r() << 16 : 0);
        for (const unsigned slot : {4u, 7u}) {
            const auto run = [&](int side) {
                return Observe(strings, seed, initial, [&](cIGZString *out) { languages.CallSlot<void>(side, slot, value, out); });
            };
            if (!warm) run(0), run(1);
            const Seen original = run(0);
            if (!Same(ctx, original, run(1), seed)) return;
            if (original.blocks || original.resources) return ctx.Fail("seed %u: the original leaks", seed);
        }
        warm = true;
    }
    fuzz::RequireOccurred(ctx, "a name", gFound, 300);
    fuzz::RequireOccurred(ctx, "no name", gMissing, 300);
}

// Slot 6: F(1) is the behaviour, F(2) the node, F(3) the simulation service.
DIFF_TEST(EdithLanguage_DescribePrimitive, 0x44a810)
{
    static uint16_t opcode;
    static uint32_t kind;
    static std::string treeName;
    static XPrimParam operands;
    Strings strings(ctx);
    Languages languages(ctx);
    Globals globals;
    uint64_t kinds[4] = {}, scripts[8] = {}, expressions = 0, noSystem = 0;
    bool warm = false;
    for (const uint32_t seed : fuzz::Seeds(2000)) {
        std::mt19937 r(seed * 2654435761u + 6);
        static const uint16_t opcodes[] = {2, 0x7e, 0x7e, 0x7e, 0, 1, 3, 0x7d, 0x7f, 0x102, 0x100, 0x2000, 0x8002};
        opcode = r() % 4 ? opcodes[r() % std::size(opcodes)] : static_cast<uint16_t>(r());
        kind = r() % 2 ? 0 : r() % 4;
        treeName = TextFor(r());
        operands = RandomParam(r);
        const bool system = r() % 10 != 0;
        const std::string initial = InitialText(r);
        const auto run = [&](int side) {
            ResetAll();
            F(1).Set(34, "dp", 0, [](Obj *, uint32_t *args) { return SetText(args[1], treeName), 0u; });
            F(2).value[0] = r() << 16 | opcode; // 16 bits are the answer
            F(2).Set(3, "", 0, &Getter<0>);
            F(2).Set(15, "p", 0, [](Obj *, uint32_t *args) {
                std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), &operands, sizeof operands);
                return args[0];
            });
            F(3).Set(61, "d", 0, [](Obj *, uint32_t *args) { return args[0] << 16 | kind; }); // likewise
            globals.Set(kSimSystemCell, system ? &F(3) : nullptr);
            return Observe(strings, seed, initial, [&](cIGZString *out) {
                languages.CallSlot<void>(side, 6, static_cast<void *>(&F(1)), 0x1234u, static_cast<void *>(&F(2)), out);
            });
        };
        if (!warm) run(0), run(1), warm = true;
        const Seen original = run(0);
        if (!Same(ctx, original, run(1), seed)) return;
        if (original.blocks || original.resources) return ctx.Fail("seed %u: the original leaks", seed);
        if (opcode == 2) ++expressions;
        else if (!system) ++noSystem;
        else if (opcode == 0x7e && !kind) ++scripts[operands.Byte(8) >> 1 & 3];
        else ++kinds[kind];
    }
    fuzz::RequireOccurred(ctx, "an expression", expressions, 50);
    fuzz::RequireOccurred(ctx, "no simulation service", noSystem, 50);
    for (const uint64_t count : kinds) fuzz::RequireOccurred(ctx, "a primitive, and a tree of each kind", count, 50);
    for (const unsigned scope : {0u, 1u, 2u, 3u}) fuzz::RequireOccurred(ctx, "a script of each scope", scripts[scope], 20);
}

// 0x4453f0: F(1) is the behaviour given; F(2) and F(3) the described objects with the behaviours F(4) and F(5); F(6) to F(8)
// the behaviours' semi-global files; F(9) the simulation service, which hands out F(10), the names of the tree's variables,
// and F(11), a table of constants, of which F(12) is one.
DIFF_TEST(EdithLanguage_DescribeOperand, 0x4453f0)
{
    using Describe = void(__thiscall *)(void *, void *, uint32_t, uint32_t, cIGZString *, uint32_t, uint32_t);
    static bool answers, given, inTable;
    static std::string variableName, tableName;
    static cRZString constantName;
    Strings strings(ctx);
    Languages languages(ctx);
    Globals globals;
    uint64_t owners[0x34] = {}, variables[2] = {}, constants[2][2] = {}, hidden = 0;
    bool warm = false;
    for (const uint32_t seed : fuzz::Seeds(12000)) {
        std::mt19937 r(seed * 2654435761u + 45);
        static const uint16_t special[] = {9, 0x19, 0x1a, 0x2f};
        const uint16_t owner = r() % 4 == 0 ? special[r() % std::size(special)] : static_cast<uint16_t>(r() % 0x38 - 2);
        const uint32_t ownerWord = r() % 2 ? r() << 16 | owner : owner; // some callers push the word after it too
        const uint32_t index = (r() % 2 ? r() << 16 : 0) | (r() % 3 ? Value(r) : r() & 0xffff);
        const uint32_t treeId = r() & 0xffff;
        const uint32_t hideOwner = r() % 2;
        answers = r() % 4 != 0, given = answers || r() % 2, inTable = r() % 3 != 0;
        variableName = TextFor(r()), tableName = TextFor(r());
        constantName.FromChar(TextFor(r()).c_str());
        const uint32_t constantValue = r();
        const bool described[2] = {r() % 2 != 0, r() % 2 != 0};
        uint32_t groups[6];
        for (uint32_t &group : groups) group = r() % 8 ? r() | 1 : 0;
        const uint32_t sources = r();
        const std::string initial = InitialText(r);
        const auto run = [&](int side) {
            ResetAll();
            static const unsigned behaviors[] = {1, 4, 5};
            for (unsigned i = 0; i < 3; ++i) {
                Obj &behavior = F(behaviors[i]), &source = F(6 + i);
                behavior.value[0] = groups[i];
                behavior.value[1] = sources >> i * 2 & 3 ? P(&source) : 0;
                behavior.Set(11, "", 0, &Getter<0>);
                behavior.Set(15, "", 0, &Getter<1>);
                source.value[0] = groups[3 + i];
                source.Set(11, "", 0, &Getter<0>);
            }
            for (unsigned i = 0; i < 2; ++i) {
                F(2 + i).value[0] = P(&F(4 + i));
                F(2 + i).Set(18, "", 0, &Getter<0>);
            }
            F(9).Set(71, "pdxdp", 0, [](Obj *, uint32_t *args) {
                Ev(args[2] & 0xffff); // the id: GetObjectResource takes 16 bits of it
                Obj &made = args[1] == 0x54505250 ? F(10) : F(11);
                if (given) *reinterpret_cast<uint32_t *>(uintptr_t(args[4])) = P(&made), ++made.refs;
                return fuzz::DirtyBool(answers, args[2] & 0xffff);
            });
            F(10).Set(17, "dxp", 0, [](Obj *, uint32_t *args) {
                Ev(args[1] & 0xffff); // the index is 16 bits
                return SetText(args[2], variableName), 0u;
            });
            F(11).Set(8, "p", 0, [](Obj *, uint32_t *args) { return SetText(args[0], tableName), 0u; });
            F(11).Set(18, "d", inTable ? P(&F(12)) : 0);
            F(12).Set(9, "", &constantName);
            F(12).Set(13, "", constantValue); // 16 bits are the answer
            globals.Set(kSimSystemCell, &F(9));
            globals.Set(0x10da958, described[0] ? &F(2) : nullptr);
            globals.Set(0x10da954, described[1] ? &F(3) : nullptr);
            Seen seen = Observe(strings, seed, initial, [&](cIGZString *out) {
                const auto describe = side ? reinterpret_cast<Describe>(shape::CodeOf(&cEdithLanguage::DescribeOperand)) : ctx.Original<Describe>(0x4453f0);
                describe(languages.language[side], &F(1), ownerWord, index, out, treeId, hideOwner);
            });
            seen.calls.push_back(uint32_t(F(10).refs));
            seen.calls.push_back(uint32_t(F(11).refs));
            return seen;
        };
        if (!warm) run(0), run(1), warm = true;
        const Seen original = run(0);
        if (!Same(ctx, original, run(1), seed)) return;
        if (original.blocks || original.resources) return ctx.Fail("seed %u: the original leaks", seed);
        if (owner < std::size(owners)) ++owners[owner];
        if (owner == 9 || owner == 0x19) ++variables[given && !variableName.empty()];
        if ((owner == 0x1a || owner == 0x2f) && original.calls.size() > 2) ++constants[owner == 0x2f][answers];
        hidden += hideOwner;
    }
    for (const uint64_t count : owners) fuzz::RequireOccurred(ctx, "each data owner", count, 50);
    for (const uint64_t count : variables) fuzz::RequireOccurred(ctx, "a variable of the tree's with a name, and without", count, 100);
    for (const auto &kind : constants)
        for (const uint64_t count : kind) fuzz::RequireOccurred(ctx, "a constant of a table, and of none", count, 100);
    fuzz::RequireOccurred(ctx, "the owner left out", hidden, 1000);
}
