// Differential tests for cTSCameraParserState, nTSSG::cCameraParserState and the camera configuration's commands (lane 261125j;
// src/sg/cTSCameraParserState.h, src/hook/tables/cTSCameraParserState.cpp).
//
// The commands run as tests/sg_light_rig_parser.cpp runs the light rig's: on a world built twice from one seed (a state made by
// our constructor with random types and definitions, a command of junk with the game's vtable, its parser a logging fake face
// that evaluates the texts as the parser's expressions would, and a fake argument list). Compared: the calls the command made
// (logged), what it threw, the frees, the state's definitions and types and the command's bytes.
//
// The state itself is compared as a whole object: the original's factories (0xb44df0, 0x357fd0) make the image's object and ours
// make ours; one random sequence of operations runs through each one's face (and primary slot 6), with logging fakes for the
// parser, the manager and its controllers, the director and the framework's common system service. Compared after each
// operation: the calls made, the results, the object's words and its types and definitions; at the end the final Release's frees.
#define NOMINMAX
#include "code_patch.h"
#include "command_parser.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "hook/hooks.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/cTSCameraParserState.h"

#include <malloc.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>

namespace cp = nGZCommandParser;
using State = cTSCameraParserState;
using Def = cTSCameraParserState::Def;
using Type = cTSCameraParserState::Type;

namespace {

// ---- shared helpers --------------------------------------------------------------------------------------------------------

// New memory is filled with a pattern, so that words nobody writes are the same on both sides.
void *__cdecl GameNew(size_t n)
{
    void *p = ::operator new(n);
    std::memset(p, 0xa5, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Allocators {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    svcfx::AllocatorScope service; // the float vectors and the parameter maps
};

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

std::string Hex(uint32_t v)
{
    char b[16];
    std::snprintf(b, sizeof(b), "%x", v);
    return b;
}

void Junk(std::mt19937 &g, void *p, size_t n)
{
    auto *b = static_cast<uint8_t *>(p);
    for (size_t i = 0; i < n; ++i) b[i] = static_cast<uint8_t>(g());
}

struct Log : std::string { // never shrinks or regrows between runs: the sides' heap traffic must not depend on earlier logs
    Log() { reserve(1 << 22); }
};
Log gLog;
const uint8_t *gObj = nullptr; // the state of the side running: pointers into it are logged as offsets

uint32_t ImageBase() { return P(GameAddress<void>(0)); }
bool InImage(uint32_t p) { return p - ImageBase() < 0x1800000u; }
// A vtable pair's table of ours is written as the game's (tests/vt_pairs.h).
std::string WordText(uint32_t w) { w = vtpair::ToGame(w); return InImage(w) ? "i" + Hex(w - ImageBase()) : Hex(w); }
std::string Text64(const char *t) { return t ? "'" + std::string(t).substr(0, 64) + "'" : std::string("null"); }

template <class R, class... A> R CallSlot(void *object, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void *const *const *>(object))[slot])(object, args...);
}

// The texts names, numbers and lists are drawn from: empty, the camera types in two cases, a name past the inline buffer, a
// long one; numbers in and out of range, negative, fractional, not a number; quoted lists of 0..4 items, with extra blanks.
const std::string &LongText()
{
    static const std::string s = [] {
        std::string t(300, 'x');
        for (size_t i = 0; i < t.size(); ++i) t[i] = static_cast<char>('a' + i % 23);
        return t;
    }();
    return s;
}
const char *const kNames[] = {"", "Live", "live", "Mouse", "SmoothSims1", "Animated", "Maya", "NoClass", "Build ",
                              "a camera name longer than the inline buffer"};
const char *NameText(uint32_t i)
{
    i %= 11;
    return i < 10 ? kNames[i] : LongText().c_str();
}
const char *const kNumbers[] = {"0", "1", "2", "3", "4", "-1", "2.5", "45", "-30", "1e3", "0.1", "abc", ""};
const char *const kLists[] = {"", "5", "1 2", "10 20 30", "1 2 3 4", "90 180 270 0", "  7  8  ", "\"1 2\" 3", "x y z", "0.5 -1 2e2"};
const char *ArgText(std::mt19937 &g)
{
    const uint32_t r = g() % 20;
    if (r < 8) return kNumbers[g() % (sizeof(kNumbers) / sizeof(kNumbers[0]))];
    if (r < 15) return kLists[g() % (sizeof(kLists) / sizeof(kLists[0]))];
    return NameText(g());
}

// The classes the types and definitions name: the camera classes (which the director makes), 0 and unknown ones.
const uint32_t kClasses[] = {0, 0x0af75334, 0x8af06940, 0x6bf32563, 0xab12b1c0, 0x4ca13936, 0x12345678};
uint32_t ClassId(std::mt19937 &g) { return g() % 8 == 7 ? static_cast<uint32_t>(g()) : kClasses[g() % 7]; }

void FillFloats(cTSCameraFloatVector &v, std::mt19937 &g)
{
    static const float kValues[] = {0.0f, 1.0f, -1.5f, 1000.0f, 0.25f, 30.0f};
    const size_t n = g() % 5;
    if (g() % 3 == 0) v.reserve(n + g() % 3);
    for (size_t i = 0; i < n; ++i) v.push_back(kValues[g() % 6]);
}

void FillDef(Def &d, std::mt19937 &g)
{
    d.mName.value.mString = NameText(g());
    d.mClassId = ClassId(g);
    FillFloats(d.mDistances, g);
    FillFloats(d.mNearClips, g);
    FillFloats(d.mFarClips, g);
    FillFloats(d.mFovs, g);
    FillFloats(d.mMinPitches, g);
    FillFloats(d.mMaxPitches, g);
    d.mZoomIndex = static_cast<int32_t>(g() % 5);
    FillFloats(d.mOrientations, g);
    d.mOrientationIndex = static_cast<int32_t>(g());
    d.mSmoothing = static_cast<int32_t>(g());
    d.mMoveSmoothing = static_cast<int32_t>(g() % 9);
    d.mSlope = static_cast<float>(g() % 100) / 4.0f;
    d.mWheel = -static_cast<float>(g() % 100) / 8.0f;
    FillFloats(d.mConstrain, g);
    for (size_t i = g() % 4; i > 0; --i) d.mParams[g() % 2 ? static_cast<uint32_t>(g()) : g() % 4] = g();
}

void FillTypes(State *o, std::mt19937 &g)
{
    const size_t n = g() % 6;
    if (g() % 2) o->mTypes.reserve(n + g() % 3);
    for (size_t i = 0; i < n; ++i) o->mTypes.push_back(Type{cp::FileString(std::string(NameText(g()))), ClassId(g)});
}

void AddDef(State *o, std::mt19937 &g)
{
    o->mDefs.emplace_back();
    FillDef(o->mDefs.back(), g);
}

void DescribeText(std::string &s, const std::string &t)
{
    s += " text " + std::to_string(t.size()) + "/" + std::to_string(t.capacity()) + ":";
    for (size_t i = 0; i <= t.size() && i < 80; ++i) s += " " + Hex(static_cast<uint8_t>(t.data()[i]));
    if (t.size() >= 80) s += " ... '" + t + "'";
}

void DescribeFileString(std::string &s, const cp::FileString &f)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(&f);
    s += " [" + WordText(w[0]);
    DescribeText(s, f.value.mString);
    s += " count " + Hex(w[7]) + "]";
}

void DescribeFloats(std::string &s, const char *name, const cTSCameraFloatVector &v)
{
    s += std::string(" ") + name + " " + std::to_string(v.size()) + "/" + std::to_string(v.capacity()) + ":";
    for (float f : v) {
        uint32_t bits;
        std::memcpy(&bits, &f, 4);
        s += " " + Hex(bits);
    }
}

// `mask`: the words the camera command leaves as its stack had them (the new definition's +0x6c and +0x7c..+0x8c).
void DescribeDef(std::string &s, const Def &d, bool mask)
{
    DescribeFileString(s, d.mName);
    s += " class " + Hex(d.mClassId);
    DescribeFloats(s, "distances", d.mDistances);
    DescribeFloats(s, "near", d.mNearClips);
    DescribeFloats(s, "far", d.mFarClips);
    DescribeFloats(s, "fov", d.mFovs);
    DescribeFloats(s, "minpitch", d.mMinPitches);
    DescribeFloats(s, "maxpitch", d.mMaxPitches);
    DescribeFloats(s, "orientations", d.mOrientations);
    DescribeFloats(s, "constrain", d.mConstrain);
    if (!mask) {
        const uint32_t *w = reinterpret_cast<const uint32_t *>(&d);
        s += " words " + Hex(w[0x6c / 4]) + " " + Hex(w[0x7c / 4]) + " " + Hex(w[0x80 / 4]) + " " + Hex(w[0x84 / 4]) + " " +
             Hex(w[0x88 / 4]) + " " + Hex(w[0x8c / 4]);
    }
    s += " params " + std::to_string(d.mParams.size()) + ":";
    for (const auto &kv : d.mParams) s += " " + Hex(kv.first) + "=" + Hex(kv.second);
}

// The types and definitions (their numbers, capacities and contents). `maskFrom`: definitions from this index on are masked.
std::string DescribeMembers(const State *o, size_t maskFrom = SIZE_MAX)
{
    std::string s = "types " + std::to_string(o->mTypes.size()) + "/" + std::to_string(o->mTypes.capacity());
    for (const Type &t : o->mTypes) {
        s += "\n ";
        DescribeFileString(s, t.mName);
        s += " class " + Hex(t.mClassId);
    }
    s += "\ndefs " + std::to_string(o->mDefs.size()) + "/" + std::to_string(o->mDefs.capacity());
    for (size_t i = 0; i < o->mDefs.size(); ++i) {
        s += "\n ";
        DescribeDef(s, o->mDefs[i], i >= maskFrom);
    }
    return s;
}

std::string FreedSizes(const difftest::FreeRecorder &frees)
{
    size_t sizes[512];
    const size_t n = frees.SortedSizes(sizes, 512);
    std::string s = "frees " + std::to_string(frees.Count()) + (frees.Overflowed() ? " overflow" : "") + ":";
    for (size_t i = 0; i < n; ++i) s += " " + std::to_string(sizes[i]);
    return s;
}

// The first line where two multi-line texts differ, and the text up to there (the head of each side's line).
std::string Diff(const std::string &a, const std::string &b)
{
    size_t i = 0, line = 0, start = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) {
        if (a[i] == '\n') {
            ++line;
            start = i + 1;
        }
        ++i;
    }
    auto lineAt = [&](const std::string &t) {
        size_t e = t.find('\n', start);
        std::string l = t.substr(start, e == std::string::npos ? std::string::npos : e - start);
        return l.size() > 400 ? l.substr(0, 400) + "..." : l;
    };
    size_t col = i - start;
    auto cut = [&](std::string l) { return col > 60 ? "..." + l.substr(std::min(col - 60, l.size())) : l; };
    return "line " + std::to_string(line) + " col " + std::to_string(col) + "\n  A: " + cut(lineAt(a)) + "\n  B: " + cut(lineAt(b));
}

// ---- the commands' fakes ---------------------------------------------------------------------------------------------------

// The argument list: slot 4 Argument(i) (ret 4), 7 Count, 10 Positional(count *, least, most) (ret 0xc), 11 PositionalExactly(n)
// (ret 4). Logged.
struct FakeArgs {
    void **vt;
    const char *argv[6];
    uint32_t count;    // what Count says
    uint32_t posCount; // what Positional stores
};
const char *__fastcall ArgsArgument(FakeArgs *self, void *, uint32_t i)
{
    gLog += "argument " + Hex(i) + "\n";
    return i < 6 ? self->argv[i] : "?";
}
uint32_t __fastcall ArgsCount(FakeArgs *self, void *)
{
    gLog += "count\n";
    return self->count;
}
const char *const *__fastcall ArgsPositional(FakeArgs *self, void *, uint32_t *count, uint32_t least, uint32_t most)
{
    gLog += "positional " + Hex(least) + " " + Hex(most) + " out " + (count ? "set" : "null") + "\n";
    if (count) *count = self->posCount;
    return self->argv + 1;
}
const char *const *__fastcall ArgsPositionalExactly(FakeArgs *self, void *, uint32_t n)
{
    gLog += "exactly " + Hex(n) + "\n";
    return self->argv + 1;
}
void *gArgsVt[12] = {nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void *>(&ArgsArgument), nullptr, nullptr,
                     reinterpret_cast<void *>(&ArgsCount), nullptr, nullptr, reinterpret_cast<void *>(&ArgsPositional),
                     reinterpret_cast<void *>(&ArgsPositionalExactly)};

// The parser face the commands hold: slot 16 PushOpenBlock(block), 31 EvalFloat, 32 EvalInt and 33 EvalUint (the parser's
// expressions: here the text read as a number, 0 when it is none, as the parser's evaluator gives a plain number), 43 the
// parser's case flag. Logged.
struct FaceObject {
    void **vt;
};
const uint8_t *gCommand = nullptr;
uint32_t gCaseFlag = 0;
std::string FaceText(const void *face);
void __fastcall FacePushOpenBlock(void *face, void *, void *block)
{
    gLog += "open block on " + FaceText(face) + " block " + (block == gCommand ? std::string("command") : Hex(P(block))) + "\n";
}
float __fastcall FaceEvalFloat(void *face, void *, const char *text)
{
    gLog += "float on " + FaceText(face) + " " + Text64(text) + "\n";
    return std::strtof(text, nullptr);
}
uint32_t __fastcall FaceEvalInt(void *face, void *, const char *text)
{
    gLog += "int on " + FaceText(face) + " " + Text64(text) + "\n";
    return static_cast<uint32_t>(std::strtol(text, nullptr, 10));
}
uint32_t __fastcall FaceEvalUint(void *face, void *, const char *text)
{
    gLog += "uint on " + FaceText(face) + " " + Text64(text) + "\n";
    return static_cast<uint32_t>(std::strtol(text, nullptr, 10));
}
uint32_t __fastcall FaceCaseFlag(void *face, void *)
{
    gLog += "case flag on " + FaceText(face) + "\n";
    return gCaseFlag;
}
struct FakeFace {
    void *slots[51] = {};
    FakeFace()
    {
        slots[16] = reinterpret_cast<void *>(&FacePushOpenBlock);
        slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
        slots[32] = reinterpret_cast<void *>(&FaceEvalInt);
        slots[33] = reinterpret_cast<void *>(&FaceEvalUint);
        slots[43] = reinterpret_cast<void *>(&FaceCaseFlag);
    }
};
FakeFace gFace;
FaceObject gFaceObject{gFace.slots};
std::string FaceText(const void *face) { return face == &gFaceObject ? std::string("face") : Hex(P(face)); }

// One side's world: the state (made by our constructor; its types and definitions random, at least one definition), the
// command and the arguments.
struct World {
    State *o = nullptr;
    alignas(16) uint8_t command[0x48];
    FakeArgs args{};
    size_t defsBefore = 0;

    // `block`: the camera command (0x48 bytes, the state at +0x40), else a plain one (the state at +0xc); `argc` the arguments
    // the command takes (with its name).
    World(uint32_t seed, uint32_t vtable, bool block, uint32_t argc)
    {
        std::mt19937 g(seed);
        o = new State();
        FillTypes(o, g);
        // ORIGINAL-BUG narrowing: every command uses the last definition, undefined with none (the game's files open a camera
        // before any other command); so the world always has one.
        const size_t defs = 1 + g() % 3;
        if (g() % 2) o->mDefs.reserve(defs + g() % 2);
        for (size_t i = 0; i < defs; ++i) AddDef(o, g);
        defsBefore = o->mDefs.size();
        Junk(g, command, sizeof(command));
        *reinterpret_cast<const void **>(command) = GameAddress<void>(vtable);
        *reinterpret_cast<FaceObject **>(command + 4) = &gFaceObject;
        *reinterpret_cast<State **>(command + (block ? 0x40 : 0xc)) = o;
        args.vt = gArgsVt;
        args.argv[0] = "cmd";
        for (uint32_t i = 1; i < 6; ++i) args.argv[i] = ArgText(g);
        // The count asked for: mostly the arguments given, sometimes any other.
        args.count = g() % 4 == 0 ? g() % 7 : argc;
        args.posCount = g() % 4 == 0 ? g() % 4 : argc - 1;
        gCaseFlag = g() & 1;
    }
    ~World() { delete o; }
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    std::string Describe(bool maskNew)
    {
        std::string s = DescribeMembers(o, maskNew ? defsBefore : SIZE_MAX) + "\ncommand";
        // The command's state pointer (each side's own object) as a name; the rest of its bytes as they are.
        for (size_t i = 0; i < sizeof(command); i += 4) {
            uint32_t word;
            std::memcpy(&word, command + i, 4);
            s += " " + (word == P(o) ? std::string("state") : word == P(&gFaceObject) ? std::string("face") : Hex(word));
        }
        return s;
    }
};

// Runs a command slot on two worlds from one seed (the original's slot, then ours) and compares what they did.
template <class RunOriginal, class RunOurs>
void RunCommand(difftest::Context &ctx, const char *name, uint32_t seed, uint32_t vtable, bool block, uint32_t argc, int rounds,
                bool maskNew, RunOriginal runOriginal, RunOurs runOurs, int &threwCount)
{
    Allocators allocators;
    std::mt19937 g(seed);
    for (int round = 0; round < rounds; ++round) {
        const uint32_t worldSeed = g();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            World w(worldSeed, vtable, block, argc);
            gObj = reinterpret_cast<const uint8_t *>(w.o);
            gCommand = w.command;
            gLog.clear();
            cptest::Outcome outcome;
            {
                difftest::FreeRecorder frees;
                outcome = side == 0 ? cptest::RunGuarded([&] { return runOriginal(w); }) : cptest::RunGuarded([&] { return runOurs(w); });
                frees.Stop();
                got[side] = gLog + "-> " + Hex(outcome.ret) + (outcome.threw ? " threw " + outcome.detail : std::string()) + "\n" +
                            FreedSizes(frees) + "\n" + w.Describe(maskNew);
            }
            if (side == 0 && outcome.threw) ++threwCount;
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("%s %x round %d: %s", name, seed, round, Diff(got[0], got[1]).c_str());
    }
}

template <class Command>
void RunExecute(difftest::Context &ctx, uint32_t rva, bool block, uint32_t argc, int expectThrows, bool maskNew = false)
{
    using Fn = void(__thiscall *)(void *, void *);
    auto orig = ctx.Original<Fn>(rva);
    int threw = 0;
    RunCommand(ctx, "Execute", rva, Command::kVTable, block, argc, 300, maskNew, [&](World &w) { orig(w.command, &w.args); },
               [&](World &w) { reinterpret_cast<Command *>(w.command)->Command::Execute(reinterpret_cast<cp::cIArguments *>(&w.args)); }, threw);
    ++ctx.cases;
    if (threw < expectThrows || threw > 280) ctx.Fail("%x: the original threw in %d of 300 rounds", rva, threw);
}

} // namespace

// cDefCameraCommand slot 4 (0xb442f0): the positional words (1..2), a new definition named by the first, its class from the
// type the second names (a throw when it is unknown or has no class) or, without one, the block opened. The new definition's
// +0x6c and +0x7c..+0x8c are the original's stack (CameraParser_DefUninitialised) and masked here; ours are zero.
DIFF_TEST(CameraParser_DefExecute, 0xb442f0)
{
    RunExecute<nTSCameraParser::cDefCameraCommand>(ctx, 0xb442f0, true, 3, 20, true);
}
// cTypeCommand slot 4 (0xb444be0): exactly 1; the last definition's class from the type named (0 when there is none).
DIFF_TEST(CameraParser_TypeExecute, 0xb44be0) { RunExecute<nTSCameraParser::cTypeCommand>(ctx, 0xb44be0, false, 2, 0); }
// cZoomCommand slot 4 (0xb44ce0): 2..7 positional; the default index (an error when not below the list's length) and the
// distances appended.
DIFF_TEST(CameraParser_ZoomExecute, 0xb44ce0) { RunExecute<nTSCameraParser::cZoomCommand>(ctx, 0xb44ce0, false, 3, 20); }
// cFOVCommand slot 4 (0xb44560): exactly 1; the list (as many as the distances, when there are any), in radians.
DIFF_TEST(CameraParser_FovExecute, 0xb44560) { RunExecute<nTSCameraParser::cFOVCommand>(ctx, 0xb44560, false, 2, 20); }
// cClipCommand slot 4 (0xb43fd0): exactly 2; the near list then the far list (each checked against the distances).
DIFF_TEST(CameraParser_ClipExecute, 0xb43fd0) { RunExecute<nTSCameraParser::cClipCommand>(ctx, 0xb43fd0, false, 3, 20); }
// cPitchCommand slot 4 (0xb447f0): exactly 2; the minimum list then the maximum list.
DIFF_TEST(CameraParser_PitchExecute, 0xb447f0) { RunExecute<nTSCameraParser::cPitchCommand>(ctx, 0xb447f0, false, 3, 20); }
// cOrientationCommand slot 4 (0xb44680): the count (3), the list, the default index (an error when not below its length), the
// headings appended in radians.
DIFF_TEST(CameraParser_OrientationExecute, 0xb44680)
{
    RunExecute<nTSCameraParser::cOrientationCommand>(ctx, 0xb44680, false, 3, 20);
}
// cSmoothingCommand slot 4 (0xb44b50): the count (3), the two smoothing counts.
DIFF_TEST(CameraParser_SmoothingExecute, 0xb44b50) { RunExecute<nTSCameraParser::cSmoothingCommand>(ctx, 0xb44b50, false, 3, 20); }
// cSlopeCommand slot 4 (0xb44ae0): the count (2), the slope.
DIFF_TEST(CameraParser_SlopeExecute, 0xb44ae0) { RunExecute<nTSCameraParser::cSlopeCommand>(ctx, 0xb44ae0, false, 2, 20); }
// cWheelCommand slot 4 (0xb44c70): the count (2), the wheel scale.
DIFF_TEST(CameraParser_WheelExecute, 0xb44c70) { RunExecute<nTSCameraParser::cWheelCommand>(ctx, 0xb44c70, false, 2, 20); }
// cConstrainCommand slot 4 (0xb441b0): the count (5), the four values (the list made four long).
DIFF_TEST(CameraParser_ConstrainExecute, 0xb441b0) { RunExecute<nTSCameraParser::cConstrainCommand>(ctx, 0xb441b0, false, 5, 20); }
// cSetParamCommand slot 4 (0xb449d0): exactly 2; the value under the crc32 of the lowercased name.
DIFF_TEST(CameraParser_SetParamExecute, 0xb449d0) { RunExecute<nTSCameraParser::cSetParamCommand>(ctx, 0xb449d0, false, 3, 0); }

// cDefCameraCommand slot 9 (0xb44fd0): nothing when the last definition has a class; else it is dropped and the error thrown.
DIFF_TEST(CameraParser_DefEndBlock, 0xb44fd0)
{
    using Fn = void(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0xb44fd0);
    int threw = 0;
    RunCommand(ctx, "EndBlock", 0xb44fd0, nTSCameraParser::cDefCameraCommand::kVTable, true, 0, 300, false,
               [&](World &w) { orig(w.command); },
               [&](World &w) { reinterpret_cast<nTSCameraParser::cDefCameraCommand *>(w.command)->nTSCameraParser::cDefCameraCommand::EndBlock(); }, threw);
    ++ctx.cases;
    if (threw < 20 || threw > 280) ctx.Fail("the original threw in %d of 300 rounds", threw);
}

namespace {

// The camera command run by the original twice on the same world with its stack filled with two patterns first: the new
// definition's words that differ are the ones it never writes.
__declspec(noinline) void FillStack(uint8_t value)
{
    volatile uint8_t buffer[0x3000];
    for (size_t i = 0; i < sizeof(buffer); ++i) buffer[i] = value;
}

} // namespace

// The camera command (0xb442f0) leaves the new definition's default zoom index (+0x6c) and +0x7c..+0x8c (default orientation,
// the smoothing counts, slope and wheel) as its stack had them (ORIGINAL-BUG, see cDefCameraCommand::Execute): shown by running
// it on two stacks filled with different patterns. Ours writes zeros.
DIFF_TEST(CameraParser_DefUninitialised, 0xb442f1)
{
    using Fn = void(__thiscall *)(void *, void *);
    auto orig = ctx.Original<Fn>(0xb442f0);
    Allocators allocators;
    uint32_t words[3][6] = {};
    for (int run = 0; run < 3; ++run) {
        World w(7, nTSCameraParser::cDefCameraCommand::kVTable, true, 3);
        w.o->mTypes.clear();
        w.o->mTypes.push_back(Type{cp::FileString(std::string("Live")), 0x0af75334});
        w.args.argv[1] = "cam";
        w.args.argv[2] = "Live";
        w.args.posCount = 2;
        gObj = reinterpret_cast<const uint8_t *>(w.o);
        gCommand = w.command;
        gLog.clear();
        const size_t before = w.o->mDefs.size();
        if (run < 2) {
            FillStack(run == 0 ? 0x11 : 0xee);
            orig(w.command, &w.args);
        } else {
            reinterpret_cast<nTSCameraParser::cDefCameraCommand *>(w.command)
                ->cDefCameraCommand::Execute(reinterpret_cast<cp::cIArguments *>(&w.args));
        }
        ++ctx.cases;
        if (w.o->mDefs.size() != before + 1) {
            ctx.Fail("run %d: no definition added", run);
            continue;
        }
        const uint32_t *d = reinterpret_cast<const uint32_t *>(&w.o->mDefs.back());
        const uint32_t offsets[6] = {0x6c, 0x7c, 0x80, 0x84, 0x88, 0x8c};
        for (int i = 0; i < 6; ++i) words[run][i] = d[offsets[i] / 4];
    }
    for (int i = 0; i < 6; ++i) {
        ++ctx.cases;
        if (words[0][i] == words[1][i]) ctx.Fail("word %d is the same on both stacks (%x)", i, words[0][i]);
        ++ctx.cases;
        if (words[2][i] != 0) ctx.Fail("ours: word %d is %x", i, words[2][i]);
    }
}

// The plain commands' slot 3 (0xb45010, ret 8): the parser stored, then the state 8 bytes back (null stays null; the planted
// values 8 and 4 wrap as the original's arithmetic does).
DIFF_TEST(CameraParser_CommandSetContext, 0xb45010)
{
    using Fn = void(__thiscall *)(void *, void *, void *);
    auto orig = ctx.Original<Fn>(0xb45010);
    std::mt19937 g(0xb45010);
    const uint32_t kStates[] = {0, 8, 4, 0xffffffff, 0x10};
    for (int round = 0; round < 200; ++round) {
        alignas(16) uint8_t command[2][16];
        Junk(g, command[0], 16);
        std::memcpy(command[1], command[0], 16);
        *reinterpret_cast<const void **>(command[0]) = GameAddress<void>(nTSCameraParser::cZoomCommand::kVTable);
        *reinterpret_cast<const void **>(command[1]) = GameAddress<void>(nTSCameraParser::cZoomCommand::kVTable);
        void *const parser = reinterpret_cast<void *>(static_cast<uintptr_t>(g()));
        const uint32_t state = round < 5 ? kStates[round] : static_cast<uint32_t>(g());
        orig(command[0], parser, reinterpret_cast<void *>(static_cast<uintptr_t>(state)));
        reinterpret_cast<nTSCameraParser::cCameraCommand *>(command[1])
            ->cCameraCommand::SetContext(reinterpret_cast<cp::cIBaseParser *>(parser),
                                         reinterpret_cast<cp::cState *>(static_cast<uintptr_t>(state)));
        ++ctx.cases;
        if (std::memcmp(command[0], command[1], 16) != 0)
            ctx.Fail("round %d (state %x): %x %x %x / %x %x %x", round, state, reinterpret_cast<uint32_t *>(command[0])[1],
                     reinterpret_cast<uint32_t *>(command[0])[3], reinterpret_cast<uint32_t *>(command[0])[2],
                     reinterpret_cast<uint32_t *>(command[1])[1], reinterpret_cast<uint32_t *>(command[1])[3],
                     reinterpret_cast<uint32_t *>(command[1])[2]);
    }
}

// cDefCameraCommand slot 3 (0xb45040, ret 8): cBlockCommand's (the parser, the value, the parser's case flag), the state 8
// bytes back, and a `type` command made and added to the block (given the block's parser and value). Run on a block made by
// cBlockCommandBase's constructor with the game's vtable; compared: the block's words, the `type` command found in it and its
// words, the calls made and the frees.
DIFF_TEST(CameraParser_DefSetContext, 0xb45040)
{
    using Fn = void(__thiscall *)(void *, void *, void *);
    auto orig = ctx.Original<Fn>(0xb45040);
    Allocators allocators;
    std::mt19937 g(0xb45040);
    for (int round = 0; round < 100; ++round) {
        const uint32_t seed = g();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r(seed);
            State *const o = new State();
            gObj = reinterpret_cast<const uint8_t *>(o);
            gCaseFlag = r() & 1;
            const bool nullState = r() % 4 == 0;
            cp::cState *const state = nullState ? nullptr : static_cast<cp::cState *>(o);
            void *const memory = ::operator new(0x48);
            Junk(r, memory, 0x48);
            auto *const block = static_cast<cp::cBlockCommandBase *>(memory);
            block->Construct();
            *static_cast<const void **>(memory) = GameAddress<void>(nTSCameraParser::cDefCameraCommand::kVTable);
            gLog.clear();
            {
                difftest::FreeRecorder frees;
                if (side == 0)
                    orig(memory, &gFaceObject, state);
                else
                    reinterpret_cast<nTSCameraParser::cDefCameraCommand *>(memory)
                        ->cDefCameraCommand::SetContext(reinterpret_cast<cp::cIBaseParser *>(&gFaceObject), state);
                frees.Stop();
                std::string &s = got[side];
                s = gLog + FreedSizes(frees) + "\nblock";
                const uint32_t *w = static_cast<const uint32_t *>(memory);
                auto name = [&](uint32_t word) {
                    return word == P(o) ? std::string("state") : word == P(o) + 8 ? std::string("cstate")
                           : word == P(&gFaceObject)                            ? std::string("face")
                                                                                : WordText(word);
                };
                for (int i = 0; i < 4; ++i) s += " " + name(w[i]);
                s += " flag " + Hex(block->mFlag) + " +0x40 " + name(w[0x10]);
                const uint32_t *type = static_cast<const uint32_t *>(block->FindCommand("type", 4));
                if (type) {
                    s += "\ntype size " + std::to_string(_msize(const_cast<uint32_t *>(type)));
                    for (int i = 0; i < 4; ++i) s += " " + name(type[i]);
                } else {
                    s += "\nno type";
                }
            }
            block->Destruct();
            ::operator delete(memory);
            delete o;
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d: %s", round, Diff(got[0], got[1]).c_str());
    }
}

// The commands' slot 5 (GetName, 0xb44f30..0xb44f70): compare string content and expected text.
// Narrowing (docs/verification.md): the original returns pointers into image .rdata, while ours returns C++ string
// literals; no caller compares command names by pointer (cBlockCommand hashes/compares characters).
DIFF_TEST(CameraParser_Names, 0xb44f30)
{
    using Fn = const char *(__thiscall *)(void *);
    using namespace nTSCameraParser;
    struct Name {
        uint32_t rva;
        const char *(*ours)(void *);
        const char *text;
    };
    const Name names[] = {
        {0xb44f30, [](void *c) { return static_cast<cDefCameraCommand *>(c)->cDefCameraCommand::GetName(); }, "camera"},
        {0xb44fa0, [](void *c) { return static_cast<cTypeCommand *>(c)->cTypeCommand::GetName(); }, "type"},
        {0xb44fc0, [](void *c) { return static_cast<cZoomCommand *>(c)->cZoomCommand::GetName(); }, "zoom"},
        {0xb44f40, [](void *c) { return static_cast<cFOVCommand *>(c)->cFOVCommand::GetName(); }, "fov"},
        {0xb44f10, [](void *c) { return static_cast<cClipCommand *>(c)->cClipCommand::GetName(); }, "clip"},
        {0xb44f60, [](void *c) { return static_cast<cPitchCommand *>(c)->cPitchCommand::GetName(); }, "pitch"},
        {0xb44f50, [](void *c) { return static_cast<cOrientationCommand *>(c)->cOrientationCommand::GetName(); }, "orientation"},
        {0xb44f90, [](void *c) { return static_cast<cSmoothingCommand *>(c)->cSmoothingCommand::GetName(); }, "smoothing"},
        {0xb44f80, [](void *c) { return static_cast<cSlopeCommand *>(c)->cSlopeCommand::GetName(); }, "slope"},
        {0xb44fb0, [](void *c) { return static_cast<cWheelCommand *>(c)->cWheelCommand::GetName(); }, "wheel"},
        {0xb44f20, [](void *c) { return static_cast<cConstrainCommand *>(c)->cConstrainCommand::GetName(); }, "constrain"},
        {0xb44f70, [](void *c) { return static_cast<cSetParamCommand *>(c)->cSetParamCommand::GetName(); }, "setparam"},
    };
    alignas(16) uint8_t command[0x48];
    std::mt19937 g(0xb44f30);
    for (const Name &n : names) {
        for (int round = 0; round < 4; ++round) {
            Junk(g, command, sizeof(command));
            const char *a = ctx.Original<Fn>(n.rva)(command);
            const char *b = n.ours(command);
            ++ctx.cases;
            if (std::strcmp(a, b) != 0 || std::strcmp(a, n.text) != 0) ctx.Fail("%x: '%s' (%p) / '%s' (%p)", n.rva, a, a, b, b);
        }
    }
}

// ---- the state as a whole object -------------------------------------------------------------------------------------------

namespace {

// A camera controller as the manager and the director hand them out: its cITSCameraGenericController face at +0 (19 slots), a
// vbptr at +4 whose first virtual base is its cIAbstractBehavior (the cIGZUnknown slots).
struct FakeController;
struct FakeBehavior {
    void **vt;
    FakeController *owner;
};
struct FakeController {
    void **vt;
    const int32_t *vbptr;
    int32_t vbtable[2];
    FakeBehavior base;
    int id;
    int refs;
};
std::string ControllerText(const void *p);
std::string DefText(const void *p);

bool __fastcall CtlInit(FakeController *c, void *)
{
    gLog += "init c" + std::to_string(c->id) + "\n";
    return true;
}
bool __fastcall CtlShutdown(FakeController *c, void *)
{
    gLog += "shutdown c" + std::to_string(c->id) + "\n";
    return true;
}
void __fastcall CtlSetName(FakeController *c, void *, const char *name)
{
    gLog += "set name c" + std::to_string(c->id) + " " + Text64(name) + "\n";
}
void __fastcall CtlCopyParams(FakeController *c, void *, const void *source)
{
    gLog += "copy params c" + std::to_string(c->id) + " from " + DefText(source) + "\n";
}
void __fastcall CtlUpdate(FakeController *c, void *, uint32_t ms, void *viewer)
{
    gLog += "update c" + std::to_string(c->id) + " " + Hex(ms) + " " + Hex(P(viewer)) + "\n";
}
uint32_t __fastcall BehaviorAddRef(FakeBehavior *b, void *)
{
    gLog += "addref c" + std::to_string(b->owner->id) + "\n";
    return static_cast<uint32_t>(++b->owner->refs);
}
uint32_t __fastcall BehaviorRelease(FakeBehavior *b, void *)
{
    gLog += "release c" + std::to_string(b->owner->id) + "\n";
    return static_cast<uint32_t>(--b->owner->refs);
}
void *gControllerVt[19] = {reinterpret_cast<void *>(&CtlInit), reinterpret_cast<void *>(&CtlShutdown), nullptr,
                           reinterpret_cast<void *>(&CtlSetName), reinterpret_cast<void *>(&CtlCopyParams), nullptr, nullptr, nullptr,
                           nullptr, reinterpret_cast<void *>(&CtlUpdate)};
void *gBehaviorVt[15] = {nullptr, reinterpret_cast<void *>(&BehaviorAddRef), reinterpret_cast<void *>(&BehaviorRelease)};

constexpr int kControllers = 12; // 0..5 the manager's, 6..11 the director's
FakeController gControllers[kControllers];
int gNextMade = 6;

void MakeControllers()
{
    for (int i = 0; i < kControllers; ++i) {
        FakeController &c = gControllers[i];
        c.vt = gControllerVt;
        c.vbptr = c.vbtable;
        c.vbtable[0] = -4;
        c.vbtable[1] = static_cast<int32_t>(P(&c.base) - P(&c.vbptr));
        c.base.vt = gBehaviorVt;
        c.base.owner = &c;
        c.id = i;
        c.refs = 1;
    }
    gNextMade = 6;
}
std::string ControllerText(const void *p)
{
    for (const FakeController &c : gControllers)
        if (p == &c) return "c" + std::to_string(c.id);
    return p ? Hex(P(p)) : std::string("null");
}

// The manager (cITSCameraControllerManager): slot 22 AddController, 34 GetControllerCount, 35 FindController (case-blind; -1
// when none), 36 GetController (null out of range, and for the indices in nullMask: both Shutdown and ApplyDefinitions
// skip a null controller). Logged.
struct FakeManager {
    void **vt;
    uint32_t count;
    const char *names[6];
    uint32_t nullMask;
};
FakeManager gManager;
void __fastcall ManagerAdd(FakeManager *, void *, void *controller) { gLog += "add controller " + ControllerText(controller) + "\n"; }
uint32_t __fastcall ManagerCount(FakeManager *m, void *)
{
    gLog += "controller count\n";
    return m->count;
}
int32_t __fastcall ManagerFind(FakeManager *m, void *, const char *name)
{
    gLog += "find controller " + Text64(name) + "\n";
    for (uint32_t i = 0; i < m->count; ++i)
        if (_stricmp(m->names[i], name) == 0) return static_cast<int32_t>(i);
    return -1;
}
void *__fastcall ManagerGet(FakeManager *m, void *, uint32_t index)
{
    gLog += "get controller " + Hex(index) + "\n";
    return index < m->count && !(m->nullMask >> index & 1) ? &gControllers[index] : nullptr;
}
void *gManagerVt[40] = {};

// The common system service: slot 1 AddRef, 2 Release, 3 GetCameraControllerManager.
struct FakeCommon {
    void **vt;
    FakeManager *manager;
    int refs;
};
FakeCommon gCommon;
uint32_t __fastcall CommonAddRef(FakeCommon *c, void *)
{
    gLog += "addref common\n";
    return static_cast<uint32_t>(++c->refs);
}
uint32_t __fastcall CommonRelease(FakeCommon *c, void *)
{
    gLog += "release common\n";
    return static_cast<uint32_t>(--c->refs);
}
void *__fastcall CommonManager(FakeCommon *c, void *)
{
    gLog += "get manager\n";
    return c->manager;
}
void *gCommonVt[4] = {nullptr, reinterpret_cast<void *>(&CommonAddRef), reinterpret_cast<void *>(&CommonRelease),
                      reinterpret_cast<void *>(&CommonManager)};

// The framework (game global 0x10c9378): slot 5 GetSystemService, which hands out the common system (counted).
struct FakeObject {
    void **vt;
};
uint32_t __fastcall FrameworkGetService(FakeObject *, void *, uint32_t id, uint32_t iid, void **out)
{
    gLog += "get service " + Hex(id) + " " + Hex(iid) + "\n";
    ++gCommon.refs;
    *out = &gCommon;
    return 1;
}
void *gFrameworkVt[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void *>(&FrameworkGetService)};
FakeObject gFramework{gFrameworkVt};

// The director (GZCOM stood in): slot 3 GetClassObject, a fresh controller for the camera classes it
// knows (the out word untouched otherwise, as the director leaves it).
uint32_t __fastcall DirectorGetClass(FakeObject *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    gLog += "get class " + Hex(clsid) + " " + Hex(iid) + "\n";
    bool known = false;
    for (uint32_t c : kClasses) known = known || (c != 0 && c != 0x12345678 && c == clsid);
    if (!known || gNextMade >= kControllers) return 0;
    *out = &gControllers[gNextMade++];
    return 1;
}
void *gDirectorVt[4] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&DirectorGetClass)};
FakeObject gDirector{gDirectorVt};
void *StandDirector() { return &gDirector; }

// The parser RegisterCommands is given (cIBaseParser): slot 3 SetContextState, 4 RegisterCommand (the command's constructed
// words and size logged, then it is freed).
void __fastcall ParserSetState(FakeObject *, void *, void *state)
{
    gLog += "context state +" + Hex(P(state) - P(gObj)) + "\n";
}
void __fastcall ParserRegister(FakeObject *, void *, void *command)
{
    gLog += "register";
    if (command) {
        const uint32_t *w = static_cast<const uint32_t *>(command);
        const size_t size = _msize(command);
        gLog += " vtable " + WordText(w[0]) + " parser " + Hex(w[1]) + " count " + Hex(w[2]) + " size " + std::to_string(size);
        if (size >= 0x44) {
            gLog += " value " + Hex(w[3]);
            static_cast<cp::cBlockCommandBase *>(command)->Destruct();
        }
        ::operator delete(command);
    } else {
        gLog += " null";
    }
    gLog += "\n";
}
void *gParserVt[5] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&ParserSetState), reinterpret_cast<void *>(&ParserRegister)};
FakeObject gParser{gParserVt};

const State *gState = nullptr; // the object running (its definitions name the CopyParams sources)
std::string DefText(const void *p)
{
    if (gState && !gState->mDefs.empty()) {
        const uint32_t off = P(p) - P(gState->mDefs.data());
        if (off < gState->mDefs.size() * sizeof(Def)) return "def " + std::to_string(off / sizeof(Def)) + " +" + Hex(off % sizeof(Def));
    }
    return Hex(P(p));
}

struct StateScope {
    Allocators allocators;
    shape::StandIn director{0x1ae18d, &GZCOM, &StandDirector};
    void *const framework = *GameAddress<void *>(0x10c9378);
    StateScope()
    {
        gManagerVt[22] = reinterpret_cast<void *>(&ManagerAdd);
        gManagerVt[34] = reinterpret_cast<void *>(&ManagerCount);
        gManagerVt[35] = reinterpret_cast<void *>(&ManagerFind);
        gManagerVt[36] = reinterpret_cast<void *>(&ManagerGet);
        gManager.vt = gManagerVt;
        gCommon.vt = gCommonVt;
        *GameAddress<void *>(0x10c9378) = &gFramework;
    }
    ~StateScope() { *GameAddress<void *>(0x10c9378) = framework; }
    StateScope(const StateScope &) = delete;
    StateScope &operator=(const StateScope &) = delete;
};

// The face is at +0x2c in both objects (the class's vbtable {-0xc, 0x20} and nTSSG's).
constexpr uint32_t kFaceOffset = 0x2c;

std::string DescribeObject(const uint8_t *base)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(base);
    const int32_t *vb = reinterpret_cast<const int32_t *>(static_cast<uintptr_t>(w[3]));
    std::string s = "refs " + Hex(w[1]) + " tag " + Hex(w[2]) + " vbtable " + Hex(static_cast<uint32_t>(vb[0])) + " " +
                    Hex(static_cast<uint32_t>(vb[1])) + " vtordisp " + Hex(w[10]) + "\n";
    return s + DescribeMembers(reinterpret_cast<const State *>(base));
}

std::string PointerText(const void *p, const uint8_t *base)
{
    if (!p) return "null";
    if (p == base + kFaceOffset) return "face";
    if (p == base) return "base";
    return ControllerText(p);
}

// One side: the object made by `create`, then the operations drawn from `seed`, each followed by the object's description.
std::string RunState(cIGZUnknown *(*create)(), uint32_t seed)
{
    std::mt19937 g(seed);
    MakeControllers();
    gManager.count = g() % 7;
    for (uint32_t i = 0; i < 6; ++i) gManager.names[i] = NameText(g());
    gManager.nullMask = g() % 3 == 0 ? g() & 0x3f : 0;
    gCommon.refs = 1;
    gCommon.manager = g() % 5 == 0 ? nullptr : &gManager;
    std::string s;
    void *const face = create();
    if (!face) return "no object";
    uint8_t *const base = static_cast<uint8_t *>(face) - kFaceOffset;
    gObj = base;
    gState = reinterpret_cast<const State *>(base);
    auto *const state = reinterpret_cast<State *>(base);
    s += "made: " + DescribeObject(base) + "\n";
    // The factory's object is uncounted (the director counts it): held here, as the director's caller holds it.
    s += "held " + Hex(CallSlot<uint32_t>(face, 1)) + "\n";
    const int ops = 4 + static_cast<int>(g() % 16);
    for (int op = 0; op < ops; ++op) {
        gLog.clear();
        const uint32_t which = op == 0 && g() % 2 ? 0 : g() % 11;
        std::string what;
        cptest::Outcome outcome = cptest::RunGuarded([&]() -> uint32_t {
            switch (which) {
            case 0: what = "init"; return CallSlot<bool>(face, 3) ? 1u : 0u;
            case 1: {
                const char *name = NameText(g());
                const uint32_t id = ClassId(g);
                what = "register type " + Text64(name) + " " + Hex(id);
                CallSlot<void>(face, 7, name, id);
                return 0;
            }
            case 2: what = "clear"; CallSlot<void>(face, 5); return 0;
            case 3:
            case 4: what = "add def"; AddDef(state, g); return 0;
            case 5: what = "apply"; CallSlot<void>(face, 6, static_cast<void *>(&gManager)); return 0;
            case 6: what = "shutdown"; return CallSlot<bool>(face, 4) ? 1u : 0u;
            case 7: what = "register commands"; CallSlot<void>(face, 8, static_cast<void *>(&gParser)); return 0;
            case 8: {
                static const uint32_t kIids[] = {cITSCameraParserState::kIid, 1, 0, 0x8b131546, 0xffffffff};
                const uint32_t iid = kIids[g() % 5];
                const bool nullOut = g() % 6 == 0;
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                what = "query " + Hex(iid) + (nullOut ? " null" : "");
                const uint32_t r = CallSlot<bool>(face, 0, iid, nullOut ? static_cast<void **>(nullptr) : &out) ? 1u : 0u;
                gLog += "out " + (out == reinterpret_cast<void *>(0x5a5a5a5a) ? std::string("untouched") : PointerText(out, base)) + "\n";
                if (r && out) gLog += "release " + Hex(CallSlot<uint32_t>(out, 2)) + "\n";
                return r;
            }
            case 9: {
                what = "addref";
                gLog += "addref " + Hex(CallSlot<uint32_t>(face, 1)) + "\n";
                return CallSlot<uint32_t>(face, 2);
            }
            default: {
                what = "default controller";
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                CallSlot<void>(base, 6, &out);
                gLog += "out " + (out == reinterpret_cast<void *>(0x5a5a5a5a) ? std::string("untouched") : PointerText(out, base)) + "\n";
                return 0;
            }
            }
        });
        s += what + ":\n" + gLog + "-> " + Hex(outcome.ret) + (outcome.threw ? " threw " + outcome.detail : std::string()) + "\n" +
             DescribeObject(base) + "\n";
        if (outcome.threw) break;
    }
    gLog.clear();
    {
        difftest::FreeRecorder frees;
        const uint32_t left = CallSlot<uint32_t>(face, 2);
        frees.Stop();
        s += "release -> " + Hex(left) + " " + FreedSizes(frees) + "\n";
    }
    gObj = nullptr;
    gState = nullptr;
    return s;
}

void CheckState(difftest::Context &ctx, uint32_t factory, cIGZUnknown *(*ours)(), uint32_t seed)
{
    using Fn = cIGZUnknown *(__cdecl *)();
    const Fn original = ctx.Original<Fn>(factory);
    StateScope scope;
    std::mt19937 g(seed);
    for (int round = 0; round < 400; ++round) {
        const uint32_t s = g();
        const std::string a = RunState(original, s);
        const std::string b = RunState(ours, s);
        ++ctx.cases;
        if (a != b) ctx.Fail("%x round %d: %s", factory, round, Diff(a, b).c_str());
    }
}

} // namespace

// cTSCameraParserState made by the original's factory 0xb44df0 (its constructor 0xb43540; QueryInterface 0xb450c0, Init
// 0xb44e60, Shutdown 0xb453d0, ClearDefinitions 0xb43f80, ApplyDefinitions 0xb43dd0, RegisterCameraType 0xb43bb0,
// RegisterCommands 0xb45110, primary slot 6 0xb43fb0, the deleting destructor 0xb43b70) and by ours, run through the same
// operations. Narrowing: the framework always has the common system service (0xb4541d uses it unchecked; ORIGINAL-BUG).
DIFF_TEST(CameraParser_State, 0xb44df0) { CheckState(ctx, 0xb44df0, &cTSCameraParserState::Create, 0xb44df0); }

// nTSSG::cCameraParserState (factory 0x357fd0: its constructor 0x357e40, Init 0x358050, the deleting destructor 0x357f80), the
// same way.
DIFF_TEST(CameraParser_SimsState, 0x357fd0) { CheckState(ctx, 0x357fd0, &nTSSG::cCameraParserState::Create, 0x357fd0); }

// Our objects' vtables (the primary's 7 slots and the face's 9) are our own code, and the factories' hooks are ours. The
// game's face tables hold the adjustor thunks the State tests run on the original's side (ours are the compiler's): checked
// here so the pairing of each thunk with its slot is stated. The destructor bodies (0xb43860, 0x357e90) run inside the
// deleting destructors the State tests end with.
DIFF_TEST(CameraParser_Slots, 0xb43540)
{
    struct FaceTable {
        uint32_t vtable;
        uint32_t thunks[9];
    };
    const FaceTable tables[] = {
        {cTSCameraParserState::kFaceVTable,
         {0x3580fe, 0x357fb0, 0x358111, 0xb44e55, 0x35811c, 0x357fbb, 0x357fa8, 0x357fa0, 0x358109}},
        {0xdba454, {0x3580fe, 0x357fb0, 0x358111, 0x358046, 0x35811c, 0x357fbb, 0x357fa8, 0x357fa0, 0x358109}},
    };
    for (const FaceTable &t : tables) {
        const uint32_t *const game = GameAddress<uint32_t>(t.vtable);
        for (unsigned i = 0; i < 9; ++i, ++ctx.cases)
            if (game[i] - ImageBase() != t.thunks[i])
                ctx.Fail("game face table %x slot %u is %x, not %x", t.vtable, i, game[i] - ImageBase(), t.thunks[i]);
    }
    Allocators allocators;
    cIGZUnknown *(*const creates[])() = {&cTSCameraParserState::Create, &nTSSG::cCameraParserState::Create};
    for (auto create : creates) {
        void *const face = create();
        uint8_t *const base = static_cast<uint8_t *>(face) - kFaceOffset;
        const auto *const primary = *reinterpret_cast<void *const *const *>(base);
        const auto *const faceTable = *static_cast<void *const *const *>(face);
        for (unsigned i = 0; i < 7; ++i, ++ctx.cases)
            if (InImage(P(primary[i]))) ctx.Fail("primary slot %u is the image's", i);
        for (unsigned i = 0; i < 9; ++i, ++ctx.cases)
            if (InImage(P(faceTable[i]))) ctx.Fail("face slot %u is the image's", i);
        CallSlot<uint32_t>(face, 1);
        CallSlot<uint32_t>(face, 2);
    }
}

// The frees through the allocator service (slot 4 of the cached service 0x10c95d4, the one FreeViaAllocatorService 0x1bf84e
// calls: the float vectors' and the parameter map's blocks), in order, while alive, each with the count of the heap's frees
// (`heap`) before it so both kinds go into one sequence. The heap's FreeRecorder never sees these.
struct ServiceFrees {
    struct Entry {
        const void *block;
        size_t heapBefore;
    };
    static inline std::vector<Entry> *gLogged = nullptr;
    static inline const difftest::FreeRecorder *gHeap = nullptr;
    static inline void *gNext = nullptr;
    void **table;
    void *saved;
    std::vector<Entry> logged;
    explicit ServiceFrees(const difftest::FreeRecorder &heap)
        : table(*static_cast<void ***>(*GameAddress<void *>(0x10c95d4))), saved(table[4])
    {
        logged.reserve(64);
        gLogged = &logged;
        gHeap = &heap;
        gNext = saved;
        table[4] = reinterpret_cast<void *>(&Free);
    }
    ~ServiceFrees()
    {
        table[4] = saved;
        gLogged = nullptr;
        gHeap = nullptr;
    }
    ServiceFrees(const ServiceFrees &) = delete;
    ServiceFrees &operator=(const ServiceFrees &) = delete;
    static void __fastcall Free(void *self, void *, void *mem)
    {
        if (gLogged && gLogged->size() < gLogged->capacity()) gLogged->push_back({mem, gHeap->Count()});
        reinterpret_cast<void(__thiscall *)(void *, void *)>(gNext)(self, mem);
    }
};

// 0xb438f0, a definition's implicit destructor (lane 261126n): random definitions (FillDef: a name inline, past the inline
// buffer or long; 0..4 floats per list, some with spare capacity; 0..3 parameters), each side's built from the same seed
// in a buffer filled differently per side (0xa5 / 0x5a, cleared at each side's start). Compared: the frees in order, the
// heap's (the name's block) and the allocator service's (the eight lists' blocks by member, the map's nodes and head as
// "node"), both in one sequence; and what was not freed.
DIFF_TEST(CameraParser_DefDestroy, 0xb438f0)
{
    Allocators allocators;
    int serviceFrees = 0;
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xb438f0);
    std::mt19937 g(0xb438f0);
    int heapNames = 0, withParams = 0;
    for (int round = 0; round < 300; ++round) {
        const uint32_t seed = g();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t buffer[sizeof(Def)];
            std::memset(buffer, side == 0 ? 0xa5 : 0x5a, sizeof(buffer));
            Def *const d = new (buffer) Def;
            std::mt19937 fill(seed);
            FillDef(*d, fill);
            const void *blocks[9] = {};
            static const char *const kMembers[9] = {"name", "distances", "near", "far", "fov",
                                                    "minpitch", "maxpitch", "orientations", "constrain"};
            if (d->mName.value.mString.capacity() > 15) blocks[0] = d->mName.value.mString.data();
            const cTSCameraFloatVector *const lists[8] = {&d->mDistances, &d->mNearClips, &d->mFarClips, &d->mFovs,
                                                          &d->mMinPitches, &d->mMaxPitches, &d->mOrientations, &d->mConstrain};
            for (int i = 0; i < 8; ++i) blocks[i + 1] = lists[i]->data();
            if (side == 0) {
                if (blocks[0]) ++heapNames;
                if (!d->mParams.empty()) ++withParams;
            }
            std::string &s = got[side];
            {
                difftest::FreeRecorder frees;
                ServiceFrees service(frees);
                if (side == 0) orig(d);
                else cTSCameraParserStateAdapters::DestroyDef(d, nullptr);
                frees.Stop();
                const std::vector<ServiceFrees::Entry> served = service.logged;
                if (side == 0) serviceFrees += static_cast<int>(served.size());
                s = "frees " + std::to_string(frees.Count()) + (frees.Overflowed() ? " overflow" : "") + " service " +
                    std::to_string(served.size()) + (served.size() == service.logged.capacity() ? " full" : "") + ":";
                // A block is named once: a later free at its address is of a block given out again there.
                auto label = [&](const void *p, const std::string &other) {
                    for (int k = 0; k < 9; ++k)
                        if (blocks[k] && p == blocks[k]) {
                            blocks[k] = nullptr;
                            return std::string(" ") + kMembers[k];
                        }
                    return " " + other;
                };
                size_t next = 0;
                for (size_t i = 0; i <= frees.Count(); ++i) {
                    for (; next < served.size() && served[next].heapBefore == i; ++next) s += label(served[next].block, "node");
                    if (i < frees.Count()) s += label(frees.Pointer(i), "heap " + std::to_string(frees.Size(i)));
                }
            }
            for (int k = 0; k < 9; ++k)
                if (blocks[k]) s += std::string(" kept ") + kMembers[k];
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (seed %x): %s", round, seed, Diff(got[0], got[1]).c_str());
    }
    ++ctx.cases;
    if (heapNames < 30 || withParams < 100 || serviceFrees < 1500)
        ctx.Fail("too few heap names (%d), definitions with parameters (%d) or service frees (%d)", heapNames, withParams, serviceFrees);
}
