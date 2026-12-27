#pragma once
// The tests of what reads a particle command's arguments (src/gz/ParticleCommands.cpp, MetaParticleCommands.cpp,
// src/ts/cTSParticlesArguments.cpp and the helpers they share): lines of script drawn at random from a command's grammar and
// read by the real argument list (cArguments), run by the original and by ours on descriptions with the same contents. The
// parser is a fake that evaluates plain numbers and logs what it is asked; everything else is live on both sides.
//
// Compared: the whole state after the run, what the parser was asked in order, whether every switch was read, the result or
// the error thrown (type and text), and the heap blocks left behind.
//
// The arguments being real, the words a switch or a command gets are as many as it asks for (cArguments throws otherwise,
// 0xb0c650 and 0xb0cbb0), so what the originals would make of an impossible count is never asked. The parser's vector functions
// return the buffer they are given, as the game's do (0xb01740).
#include "command_parser.h" // before <windows.h> (NOMINMAX)

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "particle_descriptions.h"

#include "gz/CommandParser.h"
#include "gz/ParticleCommands.h"
#include "gz/cArguments.h"
#include "ifaces/cIBaseParserStub.h"
#include "rz/GameAllocator.h"

#include <windows.h>

#include <cstdlib>
#include <map>
#include <new>
#include <optional>
#include <string>
#include <vector>

namespace pscript {

namespace cp = nGZCommandParser;
using pdesc::Dump;

// ---- the parser ------------------------------------------------------------------------------------------------------------

struct Parser : ifaces::cIBaseParserStub<Parser> {
    Dump log;
    const void *openBlock = nullptr; // the block under test, which may open itself

    [[noreturn]] void Unasked(const char *, const char *slot) const
    {
        std::fprintf(stderr, "particle script: the parser's %s was called\n", slot);
        std::abort();
    }
    float EvalFloat(const char *text) override
    {
        Asked("EvalFloat", text);
        return std::strtof(text, nullptr);
    }
    int32_t EvalInt(const char *text) override
    {
        Asked("EvalInt", text);
        return std::strtol(text, nullptr, 0);
    }
    uint32_t EvalUint(const char *text) override
    {
        Asked("EvalUint", text);
        return std::strtoul(text, nullptr, 0);
    }
    float *EvalVector2(float *out, const char *text, uint32_t minimum) override { return Vector("EvalVector2", out, 2, text, minimum); }
    float *EvalVector3(float *out, const char *text, uint32_t minimum) override { return Vector("EvalVector3", out, 3, text, minimum); }
    float *EvalColorRGB(float *out, const char *text) override { return Vector("EvalColorRGB", out, 3, text, 0); }
    void PushOpenBlock(void *block) override
    {
        const difftest::NotCounted bookkeeping;
        log("PushOpenBlock", block == openBlock);
    }
    uint8_t IsCaseSensitive() override { return 1; }

    cp::cIBaseParser *Face() { return reinterpret_cast<cp::cIBaseParser *>(static_cast<ifaces::cIBaseParser *>(this)); }

private:
    void Asked(const char *slot, const char *text)
    {
        const difftest::NotCounted bookkeeping;
        log(slot, std::string(text));
    }
    // The components by comma or blank; those left out are 0.
    float *Vector(const char *slot, float *out, int size, const char *text, uint32_t minimum)
    {
        Asked(slot, text);
        {
            const difftest::NotCounted bookkeeping;
            log(slot, minimum);
        }
        for (int i = 0; i < size; ++i) {
            char *end;
            out[i] = std::strtof(text, &end);
            text = end + std::strspn(end, ", ");
        }
        return out;
    }
};

// ---- lines of script -------------------------------------------------------------------------------------------------------

// A switch, or a command's own words: the kind of each value (Word), `?` after one that may be left out and `*` after one that
// may come up to four times.
struct Switch {
    const char *name;
    const char *values = "";
};
struct Grammar {
    const char *command;
    const char *values = "";
    std::vector<Switch> switches;
};

inline std::string Number(std::mt19937 &gen)
{
    static const char *const kTexts[] = {"0.5",    "-2",   "0",    "1",    "-0.0", "7.25", "1e-7", "9e-7", "2e-6", "0.25",
                                         "255",    "2.5e-3", "4",  "-3.5", "100",  "0.75", "0.02", "16",   "3e10"};
    return kTexts[gen() % std::size(kTexts)];
}
inline std::string Fraction(std::mt19937 &gen)
{
    static const char *const kTexts[] = {"0", "0.25", "0.5", "0.75", "1", "0.999", "1e-3"};
    return gen() % 12 ? kTexts[gen() % std::size(kTexts)] : Number(gen);
}
template <class Component> std::string Group(std::mt19937 &gen, int size, Component component)
{
    if (gen() % 10 == 0) return "(0, 0, 0)";
    std::string text = "(";
    for (int i = 0; i < size; ++i) text += (i ? ", " : "") + component(gen);
    return text + ")";
}
inline std::string Word(std::mt19937 &gen, char kind)
{
    static const char *const kIntegers[] = {"0", "1", "2", "3", "4", "8", "16", "64", "128", "255", "257", "-5"};
    static const char *const kWords[] = {"smoke", "\"x y\"", "a_much_longer_name_than_fifteen", "\"\"", "light"};
    static const char *const kEnum[] = {"a", "bb", "ccc", "dddd"};
    switch (kind) {
    case 'f': return Number(gen);
    case 'u': return Fraction(gen);
    case 'n': return kIntegers[gen() % std::size(kIntegers)];
    case 'v': return Group(gen, 3, &Number);
    case 'w': return Group(gen, 2, &Number);
    case 'c': return Group(gen, 3, &Fraction);
    case 'd': // a number, or a vector of 1 to 3
        return gen() % 2 ? Number(gen) : Group(gen, 1 + gen() % 6 % 3, &Number);
    case ':':
    case ';': return std::string(1, kind);
    case 'e': return gen() % 12 ? kEnum[gen() % std::size(kEnum)] : "nope";
    default: return kWords[gen() % std::size(kWords)];
    }
}
inline std::string Words(std::mt19937 &gen, const char *values)
{
    std::string text;
    for (const char *kind = values; *kind; ++kind) {
        uint32_t count = 1;
        if (kind[1] == '?') count = gen() % 2;
        else if (kind[1] == '*') count = gen() % 5;
        else if (gen() % 40 == 0) count = 0; // occasionally drop a required word to test lower bounds
        for (uint32_t i = 0; i < count; ++i) text += " " + Word(gen, *kind);
        if (kind[1] == '?' || kind[1] == '*') ++kind;
    }
    if (gen() % 40 == 0) text += " 1"; // one too many, most often
    return text;
}

struct Line {
    std::string text;
    std::vector<const char *> switches;
    bool Has(const char *name) const
    {
        for (const char *const s : switches)
            if (std::strcmp(s, name) == 0) return true;
        return false;
    }
};
// Without switches, with one, or with some or all of them.
inline Line DrawLine(std::mt19937 &gen, const Grammar &grammar)
{
    Line line;
    line.text = grammar.command + Words(gen, grammar.values);
    const uint32_t density = gen() % 5;
    const size_t only = grammar.switches.empty() ? 0 : gen() % grammar.switches.size();
    for (size_t i = 0; i < grammar.switches.size(); ++i) {
        if (density < 2 ? i != only || gen() % 16 == 0 : gen() % 5 >= density) continue;
        const Switch &s = grammar.switches[i];
        line.switches.push_back(s.name);
        line.text += std::string(" -") + s.name + Words(gen, s.values);
    }
    return line;
}

// ---- cases -----------------------------------------------------------------------------------------------------------------

// The states under test: their contents drawn, and listed.
inline void Prepare(cTSParticlesDescription &d, std::mt19937 &gen)
{
    pdesc::Fill(d, gen);
    d.mRotateCount = gen() % 2; // (of two turns; a third is ParticleCommand_RotateLimit's)
    if (gen() % 2) d.mFlags &= ~(ParticleFlags::kShape | ParticleFlags::kMaterial);
}
inline void Prepare(cTSMetaParticlesDescription &d, std::mt19937 &gen) { pdesc::Fill(d, gen); }
inline void Prepare(cParticlesState &state, std::mt19937 &gen) { Prepare(state.mDescription, gen); }
inline void Prepare(cMetaParticlesState &state, std::mt19937 &gen)
{
    static const float kScales[] = {1.0f, 0.5f, 3.0f};
    Prepare(state.mDescription, gen);
    state.mTime = static_cast<float>(gen() % 5) * 0.75f;
    state.mTimeScale = kScales[gen() % std::size(kScales)];
    state.mWalkIndex = gen() % 3; // (of two walks: a third writes over the members after them)
    if (gen() % 3 == 0) { // a tractor from the origin
        cTSMetaParticlesDescription &d = state.mDescription;
        d.mSourceMin = d.mSourceMax = {0.0f, 0.0f, 0.0f};
        if (!d.mPath.mPoints.empty()) d.mPath.mPoints.back().mPosition = {0.0f, 0.0f, 0.0f};
    }
}
inline void Prepare(cTSEffectCurve &curve, std::mt19937 &gen) { pdesc::Filler{gen}("", curve); }
inline void Prepare(cTSParticleAttractor &attractor, std::mt19937 &gen) { pdesc::Filler{gen}("", attractor); }
inline void Prepare(cTSParticleCollider &collider, std::mt19937 &gen) { pdesc::Filler{gen}("", collider); }

// A `path` block's state, with its path begun (most of the time) and some values in it.
struct PathState : cPathState {
    PathState() : cPathState(0x1234) {}
};
struct PathWords { // cTSParticlePathBuilder's members
    std::vector<fxdesc::Vector3> positions;
    std::vector<float> speeds;
    std::vector<fxdesc::Vector3> velocities;
    std::vector<float> times;
    bool ended;
};
static_assert(sizeof(PathWords) == sizeof(cTSParticlePathBuilder));
inline PathWords &WordsOf(cTSParticlePathBuilder &path) { return reinterpret_cast<PathWords &>(path); }
inline const PathWords &WordsOf(const cTSParticlePathBuilder &path) { return reinterpret_cast<const PathWords &>(path); }
inline void Prepare(cTSParticlePathBuilder &path, std::mt19937 &gen)
{
    PathWords &words = WordsOf(path);
    pdesc::Filler fill{gen};
    fill("", words.positions);
    if (gen() % 3 == 0) fill("", words.speeds);
    if (gen() % 3 == 0) fill("", words.velocities);
    fill("", words.times);
    words.ended = gen() % 6 == 0;
}
inline void Prepare(PathState &state, std::mt19937 &gen) { Prepare(state.mPath, gen); }

inline void List(Dump &dump, const cTSParticlesDescription &d) { pdesc::EachMember(d, dump); }
inline void List(Dump &dump, const cTSMetaParticlesDescription &d) { pdesc::EachMember(d, dump); }
inline void List(Dump &dump, const cParticlesState &state) { List(dump, state.mDescription); }
inline void List(Dump &dump, const cMetaParticlesState &state)
{
    List(dump, state.mDescription);
    dump("mTime", state.mTime);
    dump("mTimeScale", state.mTimeScale);
    dump("mWalkIndex", state.mWalkIndex);
}
inline void List(Dump &dump, const cTSParticlePathBuilder &path)
{
    const PathWords &words = WordsOf(path);
    dump("positions", words.positions);
    dump("speeds", words.speeds);
    dump("velocities", words.velocities);
    dump("times", words.times);
    dump("ended", words.ended);
}
inline void List(Dump &dump, const PathState &state)
{
    dump("mId", state.mId);
    List(dump, state.mPath);
}
inline void List(Dump &dump, const cTSEffectCurve &curve) { dump("curve", curve); }
inline void List(Dump &dump, const cTSParticleAttractor &attractor) { dump("attractor", attractor); }
inline void List(Dump &dump, const cTSParticleCollider &collider) { dump("collider", collider); }

// `run`, and how it ended.
template <class Run> bool Guarded(Dump &dump, Run run)
{
    try {
        run();
        return true;
    } catch (const cp::cError &error) {
        const difftest::NotCounted bookkeeping;
        dump("threw cError", std::string(error.mMessage));
    } catch (const cTSCurveError &error) {
        const difftest::NotCounted bookkeeping;
        dump("threw cTSCurveError", std::string(error.GetText()));
    }
    return false;
}

// The RZ allocator the argument list's vectors are on, stood in for by the process heap.
struct ArgumentHeap {
    static void *__cdecl Malloc(uint32_t bytes) { return HeapAlloc(GetProcessHeap(), 0, bytes ? bytes : 1); }
    static void __cdecl Free(void *block)
    {
        if (block) HeapFree(GetProcessHeap(), 0, block);
    }
    shape::StandIn allocate{0x1be3b0, &RZMemory::Malloc, &Malloc};
    shape::StandIn release{0x1be3a1, &RZMemory::Free, &Free};
};

struct Options {
    uint32_t seeds = 400;
    void (*amend)(Line &) = nullptr; // for lines that would lead both sides astray
};

// `run(ours, state, parser, args)` on `State`s with the same contents, for lines of `grammar`. Every switch must have been in a
// line that worked.
template <class State, class Run>
void Cases(difftest::Context &ctx, const Grammar &grammar, Run run, const Options &options = {})
{
    const ArgumentHeap heap;
    std::map<std::string, uint32_t> worked;
    uint32_t threw = 0;
    for (const uint32_t seed : fuzz::Seeds(options.seeds)) {
        std::mt19937 gen(seed * 2654435761u + static_cast<uint32_t>(std::strlen(grammar.command)));
        Line line = DrawLine(gen, grammar);
        if (options.amend) options.amend(line);
        const uint32_t contents = gen();
        Dump sides[2];
        bool finished = false;
        for (int ours = 0; ours < 2; ++ours) {
            Dump &dump = sides[ours];
            dump.mLastPlaneSet = std::strcmp(grammar.command, "collide") != 0 || line.Has("basis") || line.Has("rect");
            Parser parser;
            cp::cArguments args;
            args.Parse(line.text.c_str(), 1, 1);
            const difftest::AllocationCounter counter;
            {
                std::optional<State> state(std::in_place);
                std::mt19937 drawn(contents);
                Prepare(*state, drawn);
                if constexpr (requires { state->OpenBlock(); }) parser.openBlock = state->OpenBlock();
                finished = Guarded(dump, [&] {
                    if constexpr (std::is_void_v<decltype(run(false, *state, parser.Face(), &args))>) {
                        run(ours != 0, *state, parser.Face(), &args);
                    } else {
                        const auto result = run(ours != 0, *state, parser.Face(), &args);
                        const difftest::NotCounted bookkeeping;
                        dump("result", result);
                    }
                });
                if (!finished) dump.mLastPlaneSet = true; // nothing was added
                const difftest::NotCounted bookkeeping;
                List(dump, *state);
            }
            const auto blocks = counter.Blocks();
            dump("heap blocks left", static_cast<int32_t>(blocks));
            if (blocks) ctx.Fail("seed %u, %s: '%s' leaves %lld heap blocks", seed, ours ? "ours" : "the original", line.text.c_str(), blocks);
            for (const auto &[name, word] : parser.log.Words()) dump.Add(name.c_str(), word);
            dump("switches not read", args.UnusedSwitchCount());
        }
        ++ctx.cases;
        if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty())
            ctx.Fail("seed %u: '%s': %s", seed, line.text.c_str(), difference.c_str());
        if (!finished) ++threw;
        else
            for (const char *const name : line.switches) ++worked[name];
    }
    for (const Switch &s : grammar.switches) fuzz::RequireOccurred(ctx, s.name, worked[s.name]);
}

// A command of a block: the original's Execute (slot 4) at `rva` on an object of our class, and ours.
template <class C, class State> void CommandCases(difftest::Context &ctx, uint32_t rva, const Grammar &grammar, const Options &options = {})
{
    const auto original = ctx.Original<void(__thiscall *)(void *, void *)>(rva);
    Cases<State>(
        ctx, grammar,
        [original, name = grammar.command](bool ours, State &state, cp::cIBaseParser *parser, cp::cIArguments *args) {
            C command(name);
            command.SetContext(parser, &state);
            if (ours) command.Execute(args);
            else original(&command, args);
        },
        options);
}

} // namespace pscript
