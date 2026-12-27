#pragma once
// The world the describers of behaviour nodes with operands (src/ts/cEdithLanguageFormattersL1A.h) are compared in: an object
// with its trees and files, the table of object types, the want simulator, and a language of each side.
// fakes: cITSObjectSelector, cITSBehavior, cITSObjectFileRef, GscObjectDefTable, cITSWantSimulator, cITSWantDefinition, cITSSimSystem
//
// The resource manager is the fake of tests/ts_string_fake.h: whether an entry of a string set exists and what it says
// depend on its key and the seed alone, so a wrong set, entry, group, type or flag shows.
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "simantics/SimAnticsParams.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithLanguageFormattersL1A.h"
#include "ts_services_fixture.h"
#include "ts_string_fake.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace edithfx {

using namespace svcfx;

inline uint32_t Mix(uint32_t a, uint32_t b)
{
    a = (a ^ b) * 0x9e3779b1u;
    return a ^ a >> 15;
}

inline std::string TextFor(uint32_t key)
{
    static const size_t lengths[] = {0, 1, 4, 5, 9, 14, 15, 16, 31, 60};
    std::mt19937 r(key);
    std::string s(lengths[r() % std::size(lengths)], ' ');
    for (char &c : s) c = r() % 12 ? static_cast<char>('a' + r() % 26) : '%';
    return s;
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

// Takes back the event of the call being answered: a plain getter, which the original may call again at each use.
inline void Unlogged(unsigned arguments = 0) { gEv.resize(gEv.size() - 4 - arguments); }

template <unsigned I> uint32_t Getter(Obj *self, uint32_t *) { return Unlogged(), self->value[I]; }

inline void SetText(uint32_t string, const std::string &text)
{
    if (!text.empty()) reinterpret_cast<cIGZString *>(uintptr_t(string))->FromChar(text.c_str());
}

// The fakes. The object is one whose address has a low half that is no string set's (see AnimateSim).
inline Obj &Object() { return (P(&F(1)) & 0xffff) < 0x200 ? F(15) : F(1); }
inline Obj &Behavior() { return F(2); }
inline Obj &SemiGlobals() { return F(3); } // the file of the object's semi-globals
inline Obj &Source() { return F(4); }      // the object's own file
inline Obj &App() { return F(5); }
inline Obj &Types() { return F(6); }   // the table of object types
inline Obj &Globals_() { return F(7); } // the file of the global objects
inline Obj &Type() { return F(8); }
inline Obj &Wants() { return F(9); }
inline Obj &Want() { return F(10); }
inline Obj &System() { return F(11); } // which hands out the names of a tree's variables, and a table of constants
inline Obj &Variables() { return F(12); }
inline Obj &Constants() { return F(13); }
inline Obj &Constant() { return F(14); }

// What a case is about, besides the operands.
struct Scene {
    uint32_t seed = 0;
    std::string initial; // the text to append to
    uint32_t treeId = 0;
    bool hasObject = true, hasBehavior = true, hasSemiGlobals = true;
    bool typeKnown = true, wantKnown = true;
    uint32_t wantType = 0;
    uint32_t groups[8] = {};
    std::string treeName, typeName, wantName, variableName, tableName;
    bool resourceFound = true, constantFound = true;
    uint32_t constantValue = 0;

    Scene(uint32_t itsSeed, std::mt19937 &r) : seed(itsSeed)
    {
        initial = r() % 3 ? TextFor(r()) : "";
        treeId = r() & 0xffff;
        hasSemiGlobals = r() % 3 != 0;
        typeKnown = r() % 3 != 0, wantKnown = r() % 6 != 0;
        wantType = r() % 7;
        for (uint32_t &group : groups) group = r() | 1;
        treeName = TextFor(r()), typeName = TextFor(r()), wantName = TextFor(r());
        variableName = TextFor(r()), tableName = TextFor(r());
        resourceFound = r() % 4 != 0, constantFound = r() % 3 != 0;
        constantValue = r();
    }
};

inline const Scene *gScene;

inline uint32_t FindResource(Obj *, uint32_t *args)
{
    Ev(args[2] & 0xffff); // the id: GetObjectResource takes 16 bits of it
    Obj &made = args[1] == 0x54505250 ? Variables() : Constants();
    if (gScene->resourceFound) *reinterpret_cast<uint32_t *>(uintptr_t(args[4])) = P(&made), ++made.refs;
    return fuzz::DirtyBool(gScene->resourceFound, args[2] & 0xffff);
}

// The table is asked for the same type again at each use of it (0x441703 and 0x441717): once is what is compared.
inline uint32_t FindType(Obj *, uint32_t *)
{
    constexpr size_t kEvent = 5;
    if (gEv.size() >= 2 * kEvent && std::equal(gEv.end() - kEvent, gEv.end(), gEv.end() - 2 * kEvent)) gEv.resize(gEv.size() - kEvent);
    return gScene->typeKnown ? P(&Type()) : 0;
}

inline void BuildFakes(const Scene &scene)
{
    static cRZString wantName, constantName;
    gScene = &scene;
    wantName.FromChar(scene.wantName.c_str());
    constantName.FromChar(scene.tableName.c_str());
    ResetAll();
    const auto file = [](Obj &fake, uint32_t group) {
        fake.value[0] = group;
        fake.Set(1, "", 0, [](Obj *self, uint32_t *) { return Unlogged(), uint32_t(++self->refs); });
        fake.Set(2, "", 0, [](Obj *self, uint32_t *) { return Unlogged(), uint32_t(--self->refs); });
        fake.Set(11, "", 0, &Getter<0>);
    };
    file(SemiGlobals(), scene.groups[0]);
    file(Source(), scene.groups[1]);
    file(Globals_(), scene.groups[2]);

    Obj &object = Object();
    object.value[0] = scene.hasBehavior ? P(&Behavior()) : 0;
    object.value[1] = scene.groups[3];
    object.value[2] = P(&Source());
    object.value[3] = scene.groups[4];
    object.value[4] = scene.hasSemiGlobals ? P(&SemiGlobals()) : 0;
    object.Set(18, "", 0, &Getter<0>);
    object.Set(66, "", 0, &Getter<1>);
    object.Set(67, "", 0, &Getter<2>);
    object.Set(69, "", 0, &Getter<3>);
    object.Set(70, "", 0, &Getter<4>);

    Behavior().value[0] = scene.groups[5];
    Behavior().value[1] = scene.hasSemiGlobals ? P(&SemiGlobals()) : 0;
    Behavior().Set(11, "", 0, &Getter<0>);
    Behavior().Set(15, "", 0, &Getter<1>);
    Behavior().Set(34, "dp", 0, [](Obj *, uint32_t *args) { return SetText(args[1], gScene->treeName), 0u; });

    App().value[0] = P(&Wants());
    App().value[1] = P(&Types());
    App().Set(4, "", 0, &Getter<0>);
    App().Set(24, "", 0, &Getter<1>);
    Types().value[0] = P(&Globals_());
    Types().Set(6, "", 0, &Getter<0>);
    Types().Set(14, "d", 0, &FindType);
    Type().value[0] = P(scene.typeName.c_str());
    Type().Set(7, "p", 0, [](Obj *, uint32_t *args) { return SetText(args[0], gScene->typeName), 1u; });
    Type().Set(8, "", 0, &Getter<0>);
    Wants().Set(23, "d", scene.wantKnown ? P(&Want()) : 0);
    Want().value[0] = P(&wantName);
    Want().value[1] = scene.wantType;
    Want().Set(4, "", 0, &Getter<0>);
    Want().Set(16, "", 0, &Getter<1>);

    System().Set(71, "pdxdp", 0, &FindResource);
    Variables().Set(17, "dxp", 0, [](Obj *, uint32_t *args) {
        Ev(args[1] & 0xffff); // the index is 16 bits
        return SetText(args[2], gScene->variableName), 0u;
    });
    Constants().Set(8, "p", 0, [](Obj *, uint32_t *args) { return SetText(args[0], gScene->tableName), 0u; });
    Constants().Set(18, "d", scene.constantFound ? P(&Constant()) : 0);
    Constant().Set(9, "", &constantName);
    Constant().Set(13, "", scene.constantValue); // 16 bits are the answer
}

// What a call left behind.
struct Seen {
    std::string text;
    std::vector<tsfake::Ask> asks;
    Blob calls;
    long long blocks = 0; // allocated and not freed, `out` gone
    int resources = 0;    // likewise of the string resources and what the fakes counted

    bool operator==(const Seen &o) const
    {
        return text == o.text && asks == o.asks && calls == o.calls && blocks == o.blocks && resources == o.resources;
    }
};

struct World {
    using OriginalDescriber = void(__thiscall *)(void *, const XPrimParam *, void *, cIGZString *, uint32_t);

    difftest::Context &ctx;
    AllocatorScope allocator;
    tsfake::ManagerFixture manager;
    Globals globals;
    std::vector<tsfake::Ask> asks;
    void *original;
    cEdithLanguage *ours;

    explicit World(difftest::Context &itsContext) : ctx(itsContext), manager(itsContext)
    {
        asks.reserve(256);
        ResetAll();
        original = ctx.Original<void *(__cdecl *)()>(0x449d30)();
        ours = cEdithLanguage::Create();
    }
    ~World()
    {
        tsfake::gRecording = false;
        for (void *const language : {original, static_cast<void *>(ours)}) {
            using Delete = void *(__thiscall *)(void *, uint32_t);
            reinterpret_cast<Delete>((*static_cast<void ***>(language))[18])(language, 1);
        }
    }

    // `ignoredSet` is one the object has no strings in, and not compared.
    Seen Run(const Scene &scene, XPrimParam param, uint32_t rva, edith::OperandDescriber *describe, uint32_t ignoredSet)
    {
        Seen seen;
        seen.text.reserve(4000);
        BuildFakes(scene);
        globals.Set(kAppCell, &App());
        globals.Set(0x10cc290, &System());
        globals.Set(0x10da958, nullptr); // DescribeOperand is tested with described objects in ts_edith_language_descriptions.cpp
        globals.Set(0x10da954, nullptr);
        manager.Reset(tsfake::Mode::Present);
        tsfake::gRecording = false; // the answerer below keeps what is compared
        asks.clear();
        tsfake::gAnswerer = [&](const tsfake::Ask &ask, std::string &text) {
            if (ask.instance >> 16 == ignoredSet) return false;
            asks.push_back(ask);
            const uint32_t key = Mix(Mix(Mix(scene.seed, ask.instance), ask.group), ask.type);
            const bool found = key % 3 != 0;
            if (found) text = TextFor(key);
            return found;
        };
        const XPrimParam before = param;
        void *const object = scene.hasObject ? &Object() : nullptr;
        gEv.clear();
        {
            difftest::AllocationCounter counter;
            {
                cRZString out(scene.initial.c_str());
                if (rva) ctx.Original<OriginalDescriber>(rva)(original, &param, object, &out, scene.treeId);
                else describe(*ours, &param, static_cast<cITSObjectSelector *>(object), &out, scene.treeId);
                difftest::NotCounted bookkeeping;
                seen.text = out.ToChar();
            }
            counter.Stop();
            seen.blocks = counter.Blocks();
        }
        seen.asks = asks;
        seen.calls = gEv;
        seen.resources = tsfake::gResourcesCreated - tsfake::gResourcesReleased;
        for (unsigned i = 0; i < kFakes; ++i) seen.resources += F(i).refs - 1000;
        if (std::memcmp(before.mData, param.mData, sizeof param.mData)) ctx.Fail("seed %u: the operands were written", scene.seed);
        return seen;
    }
};

// A phrase of some descriptions, and how many of the cases must have it.
struct Phrase {
    const char *text;
    uint64_t least = 20;
};

// Compares a describer on random operands. The bytes at `owners` say whose data a variable is; `shape(param, scene, rng)`
// makes the case likelier to mean something.
template <class Shape>
void CompareDescriber(difftest::Context &ctx, uint32_t rva, edith::OperandDescriber *ours, unsigned cases,
                      std::initializer_list<uint32_t> owners, std::initializer_list<Phrase> phrases, Shape shape, uint32_t ignoredSet = ~0u)
{
    World world(ctx);
    std::vector<uint64_t> seenPhrases(phrases.size());
    std::set<std::string> different;
    bool warm = false;
    for (const uint32_t seed : fuzz::Seeds(cases)) {
        std::mt19937 r(seed * 2654435761u + rva);
        Scene scene(seed, r);
        XPrimParam param;
        for (uint8_t &byte : param.mData) byte = static_cast<uint8_t>(r());
        for (const uint32_t offset : owners) {
            static const uint8_t special[] = {7, 9, 0x19, 0x1a, 0x2f};
            if (r() % 3 == 0) param.Byte(offset) = special[r() % std::size(special)];
            else if (r() % 6) param.Byte(offset) = static_cast<uint8_t>(r() % 0x34);
        }
        shape(param, scene, r);
        if (!warm) world.Run(scene, param, rva, nullptr, ignoredSet), world.Run(scene, param, 0, ours, ignoredSet), warm = true; // first allocations
        const Seen original = world.Run(scene, param, rva, nullptr, ignoredSet);
        const Seen mine = world.Run(scene, param, 0, ours, ignoredSet);
        ++ctx.cases;
        if (!(original == mine)) {
            size_t at = 0;
            while (at < original.calls.size() && at < mine.calls.size() && original.calls[at] == mine.calls[at]) ++at;
            return ctx.Fail("seed %u: original \"%s\", ours \"%s\"; asks %zu/%zu%s, calls %zu/%zu (same up to %zu), blocks %lld/%lld, held %d/%d",
                            seed, original.text.c_str(), mine.text.c_str(), original.asks.size(), mine.asks.size(),
                            original.asks == mine.asks ? "" : " (different)", original.calls.size(), mine.calls.size(), at,
                            original.blocks, mine.blocks, original.resources, mine.resources);
        }
        if (original.blocks || original.resources) return ctx.Fail("seed %u: the original leaks", seed);
        different.insert(original.text);
        size_t i = 0;
        for (const Phrase &phrase : phrases) seenPhrases[i++] += original.text.find(phrase.text) != std::string::npos;
    }
    fuzz::RequireOccurred(ctx, "a description unlike the others", different.size(), cases / 2);
    size_t i = 0;
    for (const Phrase &phrase : phrases) fuzz::RequireOccurred(ctx, phrase.text, seenPhrases[i++], phrase.least);
}

const auto kAnyScene = [](XPrimParam &, Scene &, std::mt19937 &) {};

} // namespace edithfx
