// Differential tests for the shared cheats (src/ts/TSCheatCommon.cpp, lane 261222zf):
//   0xcaf930 RegisterCommonCheats, 0xcafe80 RegisterMetricsCheats and the commands they register: cCommandStub (0xcac210,
//   0xcaf370, 0xcac690, 0xcac5c0), run (0xcaee10, 0xcaf550, 0xcac890), help (0xcacc10, 0xcac640, 0xcaf390, 0xcac6b0) and gameVersion
//   (0xcac930, 0xcaf380, 0xcac6a0); cArgSpecTestCheat (0xcac8a0, 0xcaf350, 0xcac660), which only lives while it is
//   registered; and the GetName of the cheats left out (kCommonNames, kMetricsNames), whose answers the stubs carry.
// Each side registers with a fake parser, and the commands it hands over are called through their own vtables.
//
// Stood in on both sides, each logging its arguments: cRZStd's Report (0x1bfb92); the option spec's Define, Parse and Help
// (0xaf90e0, 0xafb500, 0xafa670: verified in tests/cheat_option_spec.cpp); cRZVersion's three queries and GetModulePath.
//
// Narrowings:
// - The help sentences of run, help and gameVersion are ours (DEVIATION(prose)): compared are whether there is one and its
//   leading star, which hides a cheat from the list.
// - +0x0c (the state) is not compared before SetContext, which every command gets before it runs: the original leaves it as
//   the block came.
// - help asks a command for its short text once, the original twice (a getter: the fakes do not log it).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "sided_object.h"

#include "app/ReportFinish.h"
#include "gz/GZCOM.h" // GetModulePath
#include "gz/cArguments.h"
#include "gz/cICommand.h"
#include "ifaces/cIBaseParserStub.h"
#include "rz/cRZStd.h"
#include "rz/cRZString.h"
#include "ts/CheatOptionSpec.h"
#include "ts/TSCheatCommon.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using nGZCommandParser::cIArguments;
using nGZCommandParser::cICommand;
using sided::CallSlot;
using sided::Game;

std::string gLog;

void Log(const char *format, ...)
{
    difftest::NotCounted bookkeeping;
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    gLog += text;
    gLog += '\n';
}

#define CHEAT_UNASKED [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

// A command of the parser's list: its name and its help texts by index.
struct FakeCommand : cICommand {
    std::string name;
    const char *help[3] = {};
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    void SetContext(nGZCommandParser::cIBaseParser *, void *) override { std::abort(); }
    void Execute(cIArguments *) override { std::abort(); }
    const char *GetName() override { return name.c_str(); }
    const char *GetHelp(uint32_t index) override { return help[index]; }
    bool ChecksSwitches() override { std::abort(); }
    uint32_t GetLevelOffset() override { std::abort(); }
};

struct FakeParser : ifaces::cIBaseParserStub<FakeParser> {
    std::vector<void *> registered;
    std::vector<FakeCommand> commands;
    CHEAT_UNASKED
    void RegisterCommand(void *command) override
    {
        difftest::NotCounted bookkeeping;
        registered.push_back(command);
    }
    void RunFile(const char *path, uint32_t flags) override { Log("run file %s %x", path, flags); }
    uint32_t CommandCount() override { return uint32_t(commands.size()); }
    void *CommandAt(uint32_t index) override { return static_cast<cICommand *>(&commands.at(index)); }
};

struct FakeArguments : cIArguments {
    std::vector<const char *> words; // the command's name first
    std::vector<const char *> patterns;
    bool all = false, html = false;
    void Parse(const char *, uint8_t, uint8_t) override { std::abort(); }
    bool TakeSwitch(const char *name) override
    {
        Log("switch %s", name);
        return std::strcmp(name, "all") == 0 ? all : std::strcmp(name, "html") == 0 && html;
    }
    const char *const *TakeSwitchArguments(const char *, uint32_t *, uint32_t, uint32_t) override { std::abort(); }
    const char *const *TakeSwitchArgumentsExactly(const char *, uint32_t) override { std::abort(); }
    const char *Argument(uint32_t index) override { return words.at(index); }
    void GetAll(int32_t *, const char *const **) override { std::abort(); }
    int32_t ArgumentLength(uint32_t) override { std::abort(); }
    int32_t Count() override { return int32_t(words.size()); }
    uint32_t PositionalCount() override { std::abort(); }
    int32_t SwitchCount() override { std::abort(); }
    const char *const *Positional(uint32_t *count, uint32_t least, uint32_t most) override
    {
        Log("positional %u to %u", least, most);
        *count = uint32_t(patterns.size());
        return patterns.empty() ? nullptr : patterns.data();
    }
    const char *const *PositionalExactly(uint32_t) override { std::abort(); }
    bool HasSwitch(const char *) override { std::abort(); }
    int32_t UnusedSwitchCount() override { std::abort(); }
    void GetUnusedSwitches(nGZCommandParser::NameVector *) override { std::abort(); }
    void CheckSwitchesUsed() override { std::abort(); }
};

int32_t __cdecl StandReport(cRZStd *self, const char *group, int32_t level, const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    Log("report %s(%u) mode %x, %s %d: %s", self->mFile, self->mLine, self->mFlags & 0xff, group, level, text);
    return 0;
}

// ---- the option test cheat, while it lives ----

constexpr uint32_t kSpecOffset = 0x68, kArgSpecSize = 0xf8;
uint8_t *gArgSpec;       // the cheat
FakeArguments *gArgSpecArguments;
FakeParser *gArgSpecParser;

int32_t __cdecl StandDefine(CheatOptionSpec *spec, const char *description, ...)
{
    uint8_t *const cheat = gArgSpec = reinterpret_cast<uint8_t *>(spec) - kSpecOffset;
    Log("define %s", description);
    va_list args;
    va_start(args, description);
    bool table = false; // the word after an enumeration's name is its table
    for (int i = 0; i < 40; ++i) {
        const auto word = va_arg(args, uint32_t);
        const uint32_t offset = word - uint32_t(uintptr_t(cheat));
        if (offset < kArgSpecSize) {
            Log("  +%x", offset);
        } else if (word < 0x10000) {
            Log("  %u", word);
        } else if (table) {
            for (auto *entry = reinterpret_cast<const NameValueEntry *>(uintptr_t(word)); entry->name; ++entry)
                Log("  %s = %u", entry->name, entry->value);
            table = false;
        } else {
            const char *const text = reinterpret_cast<const char *>(uintptr_t(word));
            Log("  \"%s\"", text);
            table = text[0] == ':';
        }
    }
    va_end(args);

    // The options' variables as the cheat starts them.
    const auto wordAt = [&](uint32_t offset) { return vtpair::WordAt(cheat, offset); };
    Log("name %s, destination %s, flag %u, size %u, gamma %08x%08x", reinterpret_cast<std::string *>(cheat + 0x10)->c_str(),
        reinterpret_cast<const char *>(uintptr_t(wordAt(0x28))), cheat[0x2c], wordAt(0x30), wordAt(0x3c), wordAt(0x38));
    for (uint32_t offset = 0x40; offset <= 0x64; offset += 4) Log("  +%x %08x", offset, wordAt(offset));

    Log("help option %u", cheat[kSpecOffset + 0x6c]);

    // Nothing else can reach its slots.
    Log("name %s", CallSlot<const char *>(cheat, 5));
    Log("help %s", CallSlot<const char *>(cheat, 6, 2u));
    Log("checks %u, level %u", CallSlot<uint8_t>(cheat, 7), CallSlot<uint32_t>(cheat, 8));
    CallSlot<void>(cheat, 3, static_cast<ifaces::cIBaseParser *>(gArgSpecParser), reinterpret_cast<void *>(0x1234));
    Log("state %x", wordAt(0xc));
    {
        difftest::NotCounted bookkeeping;
        auto &rates = *reinterpret_cast<std::vector<int32_t> *>(cheat + 0x4c);
        rates.assign({5, 6, 7});
    }
    CallSlot<void>(cheat, 4, static_cast<cIArguments *>(gArgSpecArguments));
    return 0;
}
void __fastcall StandParse(CheatOptionSpec *spec, void *, cIArguments *args, void *parser)
{
    auto &rates = *reinterpret_cast<std::vector<int32_t> *>(gArgSpec + 0x4c);
    Log("parse %d %d %d, %zu rates of %zu", reinterpret_cast<uint8_t *>(spec) == gArgSpec + kSpecOffset,
        args == gArgSpecArguments, parser == static_cast<ifaces::cIBaseParser *>(gArgSpecParser), rates.size(), rates.capacity());
}
const char *__fastcall StandHelp(CheatOptionSpec *spec, void *, const char *name, uint32_t mode)
{
    Log("spec help %d %s %u", reinterpret_cast<uint8_t *>(spec) == gArgSpec + kSpecOffset, name, mode);
    return "the spec's help";
}

struct Patches {
    shape::StandIn report{0x1bfb92, shape::OurVirtualBody<cRZStd>(&cRZStd::Report), &StandReport};
    shape::StandIn define{0xaf90e0, &CheatOptionSpec::Define, &StandDefine};
    shape::StandIn parse{0xafb500, &CheatOptionSpec::Parse, &StandParse};
    shape::StandIn help{0xafa670, &CheatOptionSpec::Help, &StandHelp};
};

void Register(int side, uint32_t rva, FakeParser &parser)
{
    auto *const face = reinterpret_cast<nGZCommandParser::cIBaseParser *>(static_cast<ifaces::cIBaseParser *>(&parser));
    if (side == 0) Game<void(__cdecl *)(void *)>(rva)(face);
    else (rva == 0xcaf930 ? RegisterCommonCheats : RegisterMetricsCheats)(face);
}

// A command's help text: ours words the three real cheats' differently.
void LogHelp(void *command, uint32_t index)
{
    const char *const name = CallSlot<const char *>(command, 5), *const help = CallSlot<const char *>(command, 6, index);
    const bool reworded =
        std::strcmp(name, "run") == 0 || std::strcmp(name, "help") == 0 || std::strcmp(name, "gameVersion") == 0;
    if (!help) Log("  help %u: none", index);
    else if (reworded) Log("  help %u: %s", index, *help == '*' ? "hidden" : *help ? "shown" : "empty");
    else Log("  help %u: %s", index, help);
}

// Every slot of a registered command, to the last Release. Execute only for a stub: the others have their own tests.
void Exercise(void *command, FakeParser &parser, FakeArguments &arguments)
{
    const char *const name = CallSlot<const char *>(command, 5);
    Log("command %s", name);
    Log("  count %u", vtpair::WordAt(command, 8));
    void *const state = &arguments;
    CallSlot<void>(command, 3, static_cast<ifaces::cIBaseParser *>(&parser), state);
    Log("  context %d %d", vtpair::WordAt(command, 4) == uint32_t(uintptr_t(static_cast<ifaces::cIBaseParser *>(&parser))),
        vtpair::WordAt(command, 0xc) == uint32_t(uintptr_t(state)));
    for (const uint32_t index : {0u, 1u, 2u, 3u, 0xffffffffu}) LogHelp(command, index);
    Log("  checks %u, level %u", CallSlot<uint8_t>(command, 7), CallSlot<uint32_t>(command, 8));
    if (std::strcmp(CallSlot<const char *>(command, 6, 0u), "*(unavailable)") == 0) CallSlot<void>(command, 4, &arguments);
    for (const uint32_t id : {0u, 1u, cICommand::kIid, cICommand::kIid + 1}) {
        void *out = nullptr;
        Log("  id %x: %u %d", id, CallSlot<uint8_t>(command, 0, id, &out), out == command);
    }
    while (vtpair::WordAt(command, 8) > 1) Log("  release %u", CallSlot<uint32_t>(command, 2));
    difftest::FreeRecorder frees;
    const uint32_t left = CallSlot<uint32_t>(command, 2);
    frees.Stop();
    size_t sizes[8];
    const size_t n = frees.SortedSizes(sizes, 8);
    Log("  release %u, %zu freed", left, frees.Count());
    for (size_t i = 0; i < n; ++i) Log("    %zu", sizes[i]);
}

// The GetName of each cheat a function registers, itself or as a stub, in that order. None reads its object.
constexpr uint32_t kCommonNames[] = {0xcaf550, 0xcaf390, 0xcaf380, 0xcaf360, 0xcaf350, 0xcaf480};
constexpr uint32_t kMetricsNames[] = {0xcaf470, 0xcaf450, 0xcaf460, 0xcaf540, 0xcaf4a0, 0xcaf4c0, 0xcaf4d0, 0xcaf490,
                                      0xcaf4e0, 0xcaf4f0, 0xcaf4b0, 0xcaf500, 0xcaf510, 0xcaf520, 0xcaf530};

template <size_t N> void CompareRegistration(difftest::Context &ctx, uint32_t rva, const uint32_t (&names)[N])
{
    Patches patches;
    std::string logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeParser parser;
        FakeArguments arguments;
        gArgSpecParser = &parser;
        gArgSpecArguments = &arguments;
        difftest::AllocationCounter heap;
        Register(side, rva, parser);
        Log("%lld blocks, %lld bytes", heap.Blocks(), heap.Bytes());
        heap.Stop();
        if (parser.registered.size() != N) {
            ctx.Fail("side %d: %zu commands", side, parser.registered.size());
            return;
        }
        for (size_t i = 0; i < N; ++i) {
            const char *const name = Game<const char *(__thiscall *)(void *)>(names[i])(nullptr);
            const char *const registered = CallSlot<const char *>(parser.registered[i], 5);
            if (std::strcmp(name, registered) != 0) ctx.Fail("side %d, command %zu: %s for %s", side, i, registered, name);
        }
        for (void *const command : parser.registered) Exercise(command, parser, arguments);
        logs[side] = gLog;
    }
    ++ctx.cases;
    if (logs[0] == logs[1]) return;
    size_t at = 0, line = 0;
    while (logs[0][at] == logs[1][at]) {
        if (logs[0][at] == '\n') line = at + 1;
        ++at;
    }
    ctx.Fail("original: %.200s", logs[0].substr(line, 200).c_str());
    ctx.Fail("ours: %.200s", logs[1].substr(line, 200).c_str());
}

// One of the commands 0xcaf930 registers, in its parser's context, for a scope.
struct RealCheat {
    void *command = nullptr;
    std::vector<void *> all;
    RealCheat(int side, const char *name, FakeParser &parser, FakeArguments &arguments)
    {
        gArgSpecParser = &parser;
        gArgSpecArguments = &arguments;
        Register(side, 0xcaf930, parser);
        all.swap(parser.registered);
        for (void *const each : all) {
            CallSlot<uint32_t>(each, 1);
            if (std::strcmp(CallSlot<const char *>(each, 5), name) == 0) command = each;
        }
        CallSlot<void>(command, 3, static_cast<ifaces::cIBaseParser *>(&parser), static_cast<void *>(nullptr));
        gLog.clear();
    }
    ~RealCheat()
    {
        for (void *const each : all) CallSlot<uint32_t>(each, 2);
    }
    void Execute(FakeArguments &arguments) { CallSlot<void>(command, 4, static_cast<cIArguments *>(&arguments)); }
};

void Answer(cRZString *out, const char *text) { out->FromChar(text); }
uint32_t __cdecl StandModulePath(cIGZString *out)
{
    Log("module path");
    out->FromChar("C:\\Games\\The Sims 2\\TSBin\\Sims2EP9.exe");
    return 1;
}
std::string gVersionTexts[3];
uint8_t __fastcall StandDebugVersion(void *, void *, cRZString *out)
{
    Log("debug version");
    Answer(out, gVersionTexts[0].c_str());
    return 1;
}
uint8_t __fastcall StandFileVersion(void *, void *, cRZString *out)
{
    Log("file version");
    Answer(out, gVersionTexts[1].c_str());
    return 1;
}
uint8_t __fastcall StandDescription(void *, void *, cRZString *out)
{
    Log("description");
    Answer(out, gVersionTexts[2].c_str());
    return 1;
}

} // namespace

DIFF_TEST(CheatCommon_RegisterCommon, 0xcaf930) { CompareRegistration(ctx, 0xcaf930, kCommonNames); }

DIFF_TEST(CheatCommon_RegisterMetrics, 0xcafe80) { CompareRegistration(ctx, 0xcafe80, kMetricsNames); }

DIFF_TEST(CheatCommon_Run, 0xcaee10)
{
    Patches patches;
    for (size_t words = 0; words <= 4; ++words) {
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            FakeParser parser;
            FakeArguments arguments;
            RealCheat cheat(side, "run", parser, arguments);
            static const char *const kWords[] = {"run", "C:\\cheats.txt", "more", "words"};
            arguments.words.assign(kWords, kWords + words);
            cheat.Execute(arguments);
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("%zu words: %s / %s", words, logs[0].c_str(), logs[1].c_str());
        if ((words == 2) != !logs[0].empty()) ctx.Fail("%zu words: the original %s", words, logs[0].c_str());
    }
}

DIFF_TEST(CheatCommon_Help, 0xcacc10)
{
    Patches patches;
    static const char *const kShort[] = {nullptr, "", "*", "*hidden", "Shown.", "Shown too, * inside"};
    static const char *const kLong[] = {nullptr, "", "*starred", "A long text\n   on two lines."};
    static const char *const kPatterns[] = {"*", "a*", "A?", "b", "*C*", "nothing*", "", "ab"};
    for (uint32_t seed = 1; seed <= 500; ++seed) {
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            FakeParser parser;
            FakeArguments arguments;
            RealCheat cheat(side, "help", parser, arguments);
            // Few names, so that some are equal but for the case; past 32 commands the sort takes another way.
            parser.commands.resize(rng() % 4 ? rng() % 6 : rng() % 80);
            for (FakeCommand &command : parser.commands) {
                for (uint32_t length = 1 + rng() % 3; length; --length) command.name += "abcABC_"[rng() % 7];
                command.help[0] = kShort[rng() % 6];
                command.help[1] = kLong[rng() % 4];
                command.help[2] = rng() % 3 ? "<b>html</b>" : nullptr;
            }
            if (rng() % 2) arguments.patterns.push_back(kPatterns[rng() % 8]);
            arguments.all = rng() % 2 != 0;
            arguments.html = rng() % 3 == 0;
            difftest::AllocationCounter heap;
            cheat.Execute(arguments);
            if (heap.Blocks() != 0) ctx.Fail("seed %u, side %d: %lld blocks left", seed, side, heap.Blocks());
            heap.Stop();
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("seed %u: %.200s / %.200s", seed, logs[0].c_str(), logs[1].c_str());
    }
}

DIFF_TEST(CheatCommon_GameVersion, 0xcac930)
{
    Patches patches;
    using appbase::cRZVersion;
    const shape::StandIn modulePath(0x1b139f, &GetModulePath, &StandModulePath);
    const shape::StandIn debugVersion(0x1c9a4a, &cRZVersion::GetDebugVersion, &StandDebugVersion);
    const shape::StandIn fileVersion(0x1c9b6d, &cRZVersion::GetFileVersion, &StandFileVersion);
    const shape::StandIn descriptionText(0x1c9ad1, &cRZVersion::GetDescription, &StandDescription);
    static const char *const kTexts[] = {"", "1.18.0.187", "a description longer than a string's own buffer"};
    for (int texts = 0; texts < 27; ++texts) {
        gVersionTexts[0] = kTexts[texts % 3], gVersionTexts[1] = kTexts[texts / 3 % 3], gVersionTexts[2] = kTexts[texts / 9];
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            FakeParser parser;
            FakeArguments arguments;
            RealCheat cheat(side, "gameVersion", parser, arguments);
            difftest::AllocationCounter heap;
            cheat.Execute(arguments);
            if (heap.Blocks() != 0) ctx.Fail("side %d: %lld blocks left", side, heap.Blocks());
            heap.Stop();
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("%s / %s", logs[0].c_str(), logs[1].c_str());
    }
}
