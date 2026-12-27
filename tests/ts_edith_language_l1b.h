#pragma once
// Fixture for the differential tests of the node describers that name variables (src/ts/cEdithLanguageFormattersL1B.h): a
// language of the game's and one of ours, the object the node is in with everything a describer asks, and the comparison of
// what each side writes, asks for and leaves allocated.
// fakes: cITSObjectSelector, cITSBehavior, cITSObjectFileRef, cITSGlobals, GscObjectDefTable, cITSSimSystem, cITSTreeProperties
//
// The resource manager is the fake of tests/ts_string_fake.h: whether an entry of a string set exists and what it says depend
// on its key and the seed alone, so a wrong set, entry, group or type shows.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md) for all of them:
// - The original asks an object for its behaviour and its semi-global file, those for their groups, and the globals for the
//   table of definitions at each use, sometimes for nothing (0x43a83f, then 0x43a850); all are plain getters, so their calls
//   are not compared.
// - The game's naming of a variable (0x4453f0) looks one without a name up in set 1 when the owner is left out, as the test of
//   that function says. There is no such set, and the question is not compared.
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "simantics/SimAnticsParams.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithLanguageFormattersL1B.h"
#include "ts_services_fixture.h"
#include "ts_string_fake.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace edithl1b {

using namespace svcfx;

inline uint32_t Mix(uint32_t a, uint32_t b)
{
    a = (a ^ b) * 0x9e3779b1u;
    return a ^ a >> 15;
}

inline std::string TextFor(uint32_t key)
{
    static const size_t lengths[] = {0, 1, 4, 5, 14, 15, 16, 31, 32, 60};
    std::mt19937 r(key);
    std::string s(lengths[r() % std::size(lengths)], ' ');
    for (char &c : s) c = r() % 12 ? static_cast<char>('a' + r() % 26) : '%';
    return s;
}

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

// The parts of the object's world, by fake.
enum Part : unsigned {
    kObject = 1,
    kBehavior,
    kSemiGlobals,
    kGlobals,
    kDefinitions,
    kDefinition,
    kGlobalObjects,
    kSimSystem,
    kProperties, // of any tree: names of variables, and what a call reads
    kTree,       // the one the node is in
    kPersistSystem,
};
constexpr Part kCounted[] = {kProperties, kTree, kBehavior}; // whose reference counts end Seen::calls

// What one seed's world answers.
struct World {
    uint32_t seed = 0;
    bool hasSemiGlobals = false, hasDefinition = false, hasProperties = false, hasTree = false, isNameless = false;
    uint32_t privateGroup = 0, semiGlobalGroup = 0, globalGroup = 0;
    uint32_t parameterCount = 0, parameterFlags = 0;
    int16_t treeVersion = 0;
    std::string definitionName;
    uint16_t ignoredSet = 0; // a set nobody has, whose asks are not compared (0: none)
};
inline World gWorld;

// A plain getter's answer, value[I] of the fake; the call is not compared (see the narrowings).
template <unsigned I, unsigned Arguments = 0> uint32_t Getter(Obj *self, uint32_t *)
{
    difftest::NotCounted bookkeeping;
    gEv.resize(gEv.size() - 4 - Arguments); // the event, the fake, the slot, how many arguments, those
    return self->value[I];
}

inline void SetText(uint32_t string, const std::string &text)
{
    if (!text.empty()) reinterpret_cast<cIGZString *>(uintptr_t(string))->FromChar(text.c_str());
}

// A value of 16 bits as operands hold them: mostly small, sometimes at an edge or anything.
inline uint16_t Value(std::mt19937 &r)
{
    static const uint16_t edges[] = {0x7ffe, 0x7fff, 0x8000, 0xfffe, 0xffff};
    switch (r() % 6) {
    case 0: return edges[r() % std::size(edges)];
    case 1: return static_cast<uint16_t>(r());
    default: return static_cast<uint16_t>(r() % 8);
    }
}

// A variable packed at `offset`: mostly of an owner there is.
inline void PutVariable(XPrimParam &param, uint32_t offset, std::mt19937 &r)
{
    if (r() % 8) param.Byte(offset) = static_cast<uint8_t>(r() % 0x38);
    const uint16_t index = Value(r);
    std::memcpy(&param.Byte(offset + 1), &index, sizeof index);
}

class Fixture {
public:
    explicit Fixture(difftest::Context &ctx) : mContext(ctx), mManager(ctx)
    {
        mAsks.reserve(64);
        ResetAll();
        mLanguages[0] = ctx.Original<void *(__cdecl *)()>(0x449d30)();
        mLanguages[1] = cEdithLanguage::Create();
    }
    ~Fixture()
    {
        for (void *const language : mLanguages)
            reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>((*static_cast<void ***>(language))[18])(language, 1);
    }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;

    static World Draw(uint32_t seed, std::mt19937 &r)
    {
        World world;
        world.seed = seed;
        world.hasSemiGlobals = r() % 4 != 0;
        world.hasDefinition = r() % 3 != 0;
        world.hasProperties = r() % 4 != 0;
        world.hasTree = r() % 8 != 0;
        world.isNameless = r() % 4 == 0;
        world.privateGroup = r() | 1, world.semiGlobalGroup = r() | 1, world.globalGroup = r() | 1;
        world.parameterCount = r() % 11;
        world.parameterFlags = r() % 3 ? r() : 0xffff;
        static const int16_t versions[] = {-0x8000, -0x7ffe, -0x7ffd, -0x7ffc, 0, 0x7fff};
        world.treeVersion = versions[r() % std::size(versions)];
        world.definitionName = TextFor(r());
        return world;
    }

    // Runs `call(language, out)` on `side` (0: the game's) in gWorld, on a text of `initial`.
    template <class Call> Seen Observe(int side, const std::string &initial, Call call)
    {
        PlaceWorld();
        Seen seen;
        seen.text.reserve(4000);
        mAsks.clear();
        gEv.clear();
        {
            difftest::AllocationCounter counter;
            {
                cRZString out(initial.c_str());
                call(mLanguages[side], &out);
                difftest::NotCounted bookkeeping;
                seen.text = out.ToChar();
            }
            counter.Stop();
            seen.blocks = counter.Blocks();
        }
        seen.asks = mAsks;
        seen.calls = gEv;
        for (const Part part : kCounted) seen.calls.push_back(uint32_t(F(part).refs));
        seen.resources = tsfake::gResourcesCreated - tsfake::gResourcesReleased;
        return seen;
    }

    bool Same(const Seen &original, const Seen &ours)
    {
        ++mContext.cases;
        const uint32_t seed = gWorld.seed;
        if (!(original == ours)) {
            size_t at = 0;
            while (at < original.calls.size() && at < ours.calls.size() && original.calls[at] == ours.calls[at]) ++at;
            mContext.Fail("seed %u: original \"%s\", ours \"%s\"; asks %zu/%zu%s, calls %zu/%zu (same up to %zu), blocks "
                          "%lld/%lld, resources %d/%d",
                          seed, original.text.c_str(), ours.text.c_str(), original.asks.size(), ours.asks.size(),
                          original.asks == ours.asks ? "" : " (different)", original.calls.size(), ours.calls.size(), at,
                          original.blocks, ours.blocks, original.resources, ours.resources);
            return false;
        }
        if (original.blocks || original.resources) {
            mContext.Fail("seed %u: the original leaks", seed);
            return false;
        }
        return true;
    }

private:
    void PlaceWorld()
    {
        ResetAll();
        mManager.Reset(tsfake::Mode::Present);
        tsfake::gRecording = false; // the answerer below keeps what is compared
        tsfake::gAnswerer = [this](const tsfake::Ask &ask, std::string &text) {
            const uint16_t set = static_cast<uint16_t>(ask.instance >> 16);
            if (set == 1 || (gWorld.ignoredSet && set == gWorld.ignoredSet)) return false;
            mAsks.push_back(ask);
            const uint32_t key = Mix(Mix(Mix(gWorld.seed, ask.instance), ask.group), ask.type);
            if (set == 0 || key % 3 == 0) return false; // the game has no set 0
            text = TextFor(key);
            return true;
        };

        Obj &object = F(kObject), &behavior = F(kBehavior), &semiGlobals = F(kSemiGlobals);
        object.value[0] = P(&behavior);
        object.value[1] = gWorld.hasSemiGlobals ? P(&semiGlobals) : 0;
        object.Set(18, "", 0, &Getter<0>);
        object.Set(70, "", 0, &Getter<1>);
        object.Set(73, "", 0, &Getter<2>); // 0x43b340 looks up a definition by it, for nothing
        behavior.value[0] = gWorld.privateGroup;
        behavior.value[1] = object.value[1];
        behavior.Set(11, "", 0, &Getter<0>);
        behavior.Set(15, "", 0, &Getter<1>);
        behavior.Set(23, "d", gWorld.hasTree ? P(&F(kTree)) : 0);
        behavior.Set(34, "dp", 0, [](Obj *, uint32_t *args) { return SetText(args[1], TextFor(Mix(gWorld.seed, args[0]))), 0u; });
        semiGlobals.value[0] = gWorld.semiGlobalGroup;
        semiGlobals.Set(11, "", 0, &Getter<0>);

        Obj &globals = F(kGlobals), &definitions = F(kDefinitions);
        globals.value[0] = P(&definitions);
        globals.Set(24, "", 0, &Getter<0>);
        definitions.value[0] = P(&F(kGlobalObjects));
        definitions.Set(6, "", 0, &Getter<0>);
        definitions.Set(14, "d", gWorld.hasDefinition ? P(&F(kDefinition)) : 0);
        definitions.Set(19, "d", 0, &Getter<1, 1>);
        F(kGlobalObjects).value[0] = gWorld.globalGroup;
        F(kGlobalObjects).Set(11, "", 0, &Getter<0>);
        F(kDefinition).value[0] = P(gWorld.definitionName.c_str());
        F(kDefinition).Set(8, "", 0, &Getter<0>); // asked twice, for the length first

        F(kSimSystem).Set(71, "pdxdp", 0, [](Obj *, uint32_t *args) {
            Ev(args[2] & 0xffff); // the id: GetObjectResource takes 16 bits of it
            const bool found = args[1] == 0x54505250 && gWorld.hasProperties; // there are no tables of constants
            if (found) *reinterpret_cast<uint32_t *>(uintptr_t(args[4])) = P(&F(kProperties)), ++F(kProperties).refs;
            return fuzz::DirtyBool(found, args[2] & 0xffff);
        });
        Obj &properties = F(kProperties);
        properties.Set(16, "d", gWorld.parameterCount);
        properties.Set(17, "dxp", 0, [](Obj *, uint32_t *args) {
            Ev(args[1] & 0xffff); // the index is 16 bits
            return SetText(args[2], TextFor(Mix(gWorld.seed, args[0] << 16 | (args[1] & 0xffff)))), 0u;
        });
        properties.Set(20, "x", 0, [](Obj *, uint32_t *args) {
            Ev(args[0] & 0xffff); // likewise
            return fuzz::DirtyBool(gWorld.parameterFlags >> (args[0] & 0x1f) & 1, args[0]);
        });
        properties.Set(22, "", 0, [](Obj *, uint32_t *) { return fuzz::DirtyBool(gWorld.isNameless, gWorld.seed); });
        F(kTree).value[0] = gWorld.seed << 16 | static_cast<uint16_t>(gWorld.treeVersion); // 16 bits are the answer
        F(kTree).Set(6, "", 0, &Getter<0>); // 0x447ac0 asks at each parameter

        mCells.Set(0x10cc288, &globals);
        mCells.Set(0x10cc290, &F(kSimSystem));
        mCells.Set(0x10faf6c, &F(kPersistSystem));
        mCells.Set(0x10da958, nullptr); // no described objects: variables are those of the node's object
        mCells.Set(0x10da954, nullptr);
    }

    difftest::Context &mContext;
    AllocatorScope mAllocator;
    tsfake::ManagerFixture mManager;
    Globals mCells;
    std::vector<tsfake::Ask> mAsks;
    void *mLanguages[2];
};

inline XPrimParam RandomParam(std::mt19937 &r)
{
    XPrimParam param;
    for (uint8_t &byte : param.mData) byte = static_cast<uint8_t>(r());
    return param;
}

using Describer = void(__thiscall *)(void *language, const XPrimParam *, void *object, cIGZString *out, uint32_t treeId);

// How often each scenario came up.
class Scenarios {
public:
    void Note(const char *name, bool occurred)
    {
        const auto found = std::find_if(mCounts.begin(), mCounts.end(), [&](const Count &c) { return !std::strcmp(c.name, name); });
        Count &count = found == mCounts.end() ? mCounts.emplace_back(Count{name, 0}) : *found;
        count.occurred += occurred;
    }
    void Require(difftest::Context &ctx, uint64_t atLeast) const
    {
        for (const Count &count : mCounts) fuzz::RequireOccurred(ctx, count.name, count.occurred, atLeast);
    }

private:
    struct Count {
        const char *name;
        uint64_t occurred;
    };
    std::vector<Count> mCounts;
};

struct Options {
    uint32_t seeds = 2000;
    uint64_t atLeast = 10; // times each of the words must come up
    void (*prepare)(World &world, const XPrimParam &param) = nullptr; // fits the world to the operands
    void (*adjust)(Seen &seen) = nullptr;                             // changes what is compared, on both sides alike
};

// Compares a describer on random operands, which `shape` makes likelier to mean something. Each of `words` must come up in
// the original's descriptions.
inline void CompareDescriber(difftest::Context &ctx, uint32_t rva, void *replacement, void (*shape)(XPrimParam &, std::mt19937 &),
                             std::initializer_list<const char *> words, Options options = {})
{
    Fixture fixture(ctx);
    Scenarios scenarios;
    const Describer sides[] = {ctx.Original<Describer>(rva), reinterpret_cast<Describer>(replacement)};
    bool warm = false;
    for (const uint32_t seed : fuzz::Seeds(options.seeds)) {
        std::mt19937 r(seed * 2654435761u + rva);
        XPrimParam param = RandomParam(r);
        shape(param, r);
        const XPrimParam before = param;
        const std::string initial = r() % 3 ? TextFor(r()) : "";
        const uint32_t treeId = r() & 0xffff;
        gWorld = Fixture::Draw(seed, r);
        if (options.prepare) options.prepare(gWorld, param);
        const auto run = [&](int side) {
            Seen seen = fixture.Observe(side, initial, [&](void *language, cIGZString *out) {
                sides[side](language, &param, &F(kObject), out, treeId);
            });
            if (options.adjust) options.adjust(seen);
            return seen;
        };
        if (!warm) run(0), run(1), warm = true; // what a first call allocates for good
        const Seen original = run(0);
        if (!fixture.Same(original, run(1))) return;
        if (std::memcmp(before.mData, param.mData, sizeof param.mData)) return ctx.Fail("seed %u: the operands were written", seed);
        for (const char *const word : words) scenarios.Note(word, original.text.find(word) != std::string::npos);
    }
    scenarios.Require(ctx, options.atLeast);
}

template <edith::NodeDescriber &Describe> void *Replacement()
{
    return reinterpret_cast<void *>(&edith::DescriberAdapters::Call<Describe>);
}

} // namespace edithl1b
