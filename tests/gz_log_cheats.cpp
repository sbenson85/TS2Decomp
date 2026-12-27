// Differential tests for the log configuration's commands (src/gz/LogCheats.h, lane 261224g): the Execute, GetName and
// GetHelp slots of the 11 classes cGZLogParser::RegisterCommands (0xcaf620) makes, on commands that RegisterCommands of
// each side made, called through their own tables. The words of a command line are a real cArguments; the log service, the
// window service and the parser are recorders that answer from a script. Compared: every call with its arguments, the
// references of the reporters handed out, and what was thrown.
//
// 0xcad560 (logSettings) opens its file through cRZOFStream's constructor (0x1b4dd2), stood in on both sides by a recorder.
//
// Narrowings:
//   - 0xcad2c0 (logReporterProp) and 0xcace90 (logFile) push the answers of EvalBool as whole dwords (0xcad372: the upper
//     bytes are what the register held); the log service reads the low byte, which is all that is compared.
//   - The descriptions in the help texts are ours (DEVIATION(prose)); the originals return the game's own sentences (0xcac6e5,
//     0xcac6f5, 0xcac705, 0xcac715, 0xcac725, 0xcac735, 0xcac745, 0xcac755, 0xcac765, 0xcac775, 0xcac785). Compared: the
//     leading star, which hides the command from completion, the arguments, and that a description follows.
#include "command_parser.h"
#include "difftest.h"
#include "code_patch.h"
#include "ifaces/cIBaseParserStub.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/LogCheats.h"
#include "gz/cArguments.h"
#include "gz/cGZLogParser.h"
#include "rz/RZFileStreams.h"
#include "rz/cRZString.h"
#include "rz/nGZLogInterfaces.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using nGZCommandParser::cGZLogParser;
using nGZCommandParser::cGZLogParserState;
using nGZCommandParser::cICommand;

namespace {

// ---- the tables -------------------------------------------------------------------------------------------------------

template <class Cheat> const void *TableOf()
{
    static Cheat cheat;
    const void *table;
    std::memcpy(&table, &cheat, sizeof table);
    return table;
}
const vtpair::Entry kPairs[] = { // each with its GetName and GetHelp, which LogCheats_NamesAndHelp compares
    {"cLogFileCheat", 0xeb6fcc, &TableOf<cLogFileCheat>}, // 0xcaf3a0, 0xcac6e0
    {"cLogFilterCheat", 0xeb6be4, &TableOf<cLogFilterCheat>}, // 0xcaf3b0, 0xcac6f0
    {"cLogFilterLevelCheat", 0xeb6c88, &TableOf<cLogFilterLevelCheat>}, // 0xcaf3c0, 0xcac700
    {"cLogFormatterCheat", 0xeb6c34, &TableOf<cLogFormatterCheat>}, // 0xcaf3d0, 0xcac710
    {"cLogFormatterPresetCheat", 0xeb6e8c, &TableOf<cLogFormatterPresetCheat>}, // 0xcaf3e0, 0xcac720
    {"cLogPresetCheat", 0xeb6e1c, &TableOf<cLogPresetCheat>}, // 0xcaf3f0, 0xcac730
    {"cLogServiceLevelCheat", 0xeb6da4, &TableOf<cLogServiceLevelCheat>}, // 0xcaf420, 0xcac760
    {"cLogReporterLevelCheat", 0xeb6d10, &TableOf<cLogReporterLevelCheat>}, // 0xcaf400, 0xcac740
    {"cLogReporterPropCheat", 0xeb6f04, &TableOf<cLogReporterPropCheat>}, // 0xcaf410, 0xcac750
    {"cLogSettingsCheat", 0xeb7104, &TableOf<cLogSettingsCheat>}, // 0xcaf430, 0xcac770
    {"cLogWindowCheat", 0xeb709c, &TableOf<cLogWindowCheat>}, // 0xcaf440, 0xcac780
};
REGISTER_VT_PAIRS(kPairs);

// ---- the recorders ----------------------------------------------------------------------------------------------------

std::string gCallLog;
void Log(const char *format, ...)
{
    difftest::NotCounted bookkeeping;
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gCallLog += text;
    gCallLog += '\n';
}
[[noreturn]] void Unexpected(const char *slot)
{
    std::printf("log cheats: unexpected call of %s\n", slot);
    std::abort();
}

struct Script {
    bool hasReporter = false; // QueryOutput finds one
    bool handsOutAnyway = false; // and gives one with an answer of false
    bool hasWindows = true;
};
Script gScript;

// A reporter: only its references are used.
struct FakeReporter {
    void *const *table;
    const char *name;
};
uint32_t __fastcall ReporterAddRef(FakeReporter *self, void *) { Log("  AddRef %s", self->name); return 2; }
uint32_t __fastcall ReporterRelease(FakeReporter *self, void *) { Log("  Release %s", self->name); return 1; }
void *const kReporterTable[3] = {nullptr, reinterpret_cast<void *>(&ReporterAddRef), reinterpret_cast<void *>(&ReporterRelease)};
FakeReporter gExisting{kReporterTable, "existing"}, gWindow{kReporterTable, "window"};
const char *ReporterName(const void *reporter)
{
    return !reporter ? "none" : static_cast<const FakeReporter *>(reporter)->name;
}

struct FakeLogService final : nGZLog::cIService {
    bool QueryInterface(uint32_t, void **) override { Unexpected("QueryInterface"); }
    uint32_t AddRef() override { Unexpected("AddRef"); }
    uint32_t Release() override { Unexpected("Release"); }
    const char *LevelName(int32_t) override { Unexpected("LevelName"); }
    int32_t ParseLevelName(const char *text) override
    {
        Log("ParseLevelName '%s'", text);
        return std::strcmp(text, "all") == 0 ? 0 : std::strcmp(text, "warn") == 0 ? 0x18 : std::strcmp(text, "low") == 0 ? -2 : -1;
    }
    void AddAlias(const char *key, const char *value) override { Log("AddAlias '%s' '%s'", key, value); }
    void AddFormatter(const char *name) override { Log("AddFormatter '%s'", name); }
    void SetFormatterFormat(const char *name, uint32_t index, const char *format) override
    {
        Log("SetFormatterFormat '%s' %x '%s'", name, index, format);
    }
    void SetLevelLimit(uint32_t level) override { Log("SetLevelLimit %x", level); }
    uint8_t SetFilterGroupLevel(const char *pattern, const char *group, int32_t level) override
    {
        Log("SetFilterGroupLevel '%s' '%s' %x", pattern, group, level);
        return 1;
    }
    void AddFilter(const char *name) override { Log("AddFilter '%s'", name); }
    uint8_t AddOutput(const char *name, nGZLog::cIOutputBackEnd *output) override
    {
        Log("AddOutput '%s' %s", name, ReporterName(output));
        return 1;
    }
    uint8_t QueryOutput(const char *name, void **ppv) override
    {
        Log("QueryOutput '%s' into %s", name, ReporterName(*ppv));
        if (gScript.hasReporter || gScript.handsOutAnyway) *ppv = &gExisting;
        return gScript.hasReporter;
    }
    bool RemoveOutput(const char *name) override { Log("RemoveOutput '%s'", name); return true; }
    uint32_t ClearOutputs() override { Unexpected("ClearOutputs"); }
    void SetOutputEnabled(const char *name, uint32_t enabled) override { Log("SetOutputEnabled '%s' %u", name, enabled & 0xff); }
    void SetOutputFilter(const char *name, const char *filter) override { Log("SetOutputFilter '%s' '%s'", name, filter); }
    void SetOutputFormatter(const char *name, const char *formatter) override { Log("SetOutputFormatter '%s' '%s'", name, formatter); }
    void SetOutputFlushInterval(const char *name, uint32_t interval) override { Log("SetOutputFlushInterval '%s' %u", name, interval); }
    void SetOutputSynchronous(const char *name, uint32_t synchronous) override { Log("SetOutputSynchronous '%s' %u", name, synchronous & 0xff); }
    uint8_t SetOutputGroupLevel(const char *pattern, const char *group, int32_t level) override
    {
        Log("SetOutputGroupLevel '%s' '%s' %x", pattern, group, level);
        return 1;
    }
    uint8_t AddStreamOutput(const char *, cIGZOStream *) override { Unexpected("AddStreamOutput"); }
    uint8_t AddFileOutput(const char *name, const char *path, uint8_t append, uint8_t deferOpen) override
    {
        Log("AddFileOutput '%s' '%s' append %u, deferred %u", name, path, append, deferOpen);
        return 1;
    }
    void TimestampedName(cIGZString *name) override
    {
        auto *const text = static_cast<cRZString *>(name);
        Log("TimestampedName '%s'", text->mString.c_str());
        difftest::NotCounted bookkeeping;
        text->mString.insert(0, "2004_");
    }
    void WriteConfig(cIGZOStream *stream) override { Log("WriteConfig to %s", ReporterName(stream)); }
    void EnumerateNames(void *, nGZLog::NameCallback) override { Unexpected("EnumerateNames"); }
    void SetFrame(uint32_t) override { Unexpected("SetFrame"); }
    uint8_t Log(const char *, int32_t) override { Unexpected("Log"); }
    void Write(const char *, uint32_t, const char *, int32_t, const char *, va_list) override { Unexpected("Write"); }
    uint32_t FlushOutputs() override { Unexpected("FlushOutputs"); }

private:
    template <class... Args> static void Log(const char *format, Args... args) { ::Log(format, args...); }
};

struct FakeWindowService final : cILogWindowService {
    bool QueryInterface(uint32_t, void **) override { Unexpected("windows' QueryInterface"); }
    uint32_t AddRef() override { Unexpected("windows' AddRef"); }
    uint32_t Release() override { Unexpected("windows' Release"); }
    bool CreateLogWindow(const char *reporter, void **output) override
    {
        Log("CreateLogWindow '%s' into %s", reporter, ReporterName(*output));
        *output = &gWindow;
        return true;
    }
};

// The parser: takes the commands, and evaluates switches.
struct FakeParser final : ifaces::cIBaseParserStub<FakeParser> {
    [[noreturn]] void Unasked(const char *, const char *slot) const { Unexpected(slot); }
    void SetContextState(void *state) override { mState = state; }
    void RegisterCommand(void *command) override
    {
        auto *const added = static_cast<cICommand *>(command);
        added->AddRef();
        added->SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(this), mState);
        mCommands.push_back(added);
    }
    bool EvalBool(const char *text) override
    {
        Log("EvalBool '%s'", text);
        return std::strcmp(text, "true") == 0;
    }
    int32_t EvalInt(const char *text) override
    {
        Log("EvalInt '%s'", text);
        return std::atoi(text);
    }

    void *mState = nullptr;
    std::vector<cICommand *> mCommands;
};

// The commands one side registers, on a state of its own.
struct Commands {
    Commands(difftest::Context &ctx, int side, const char *directory)
    {
        state.mLogService = &service;
        state.mWindowService = gScript.hasWindows ? &windows : nullptr;
        state.mName = directory;
        cGZLogParser *const log = reinterpret_cast<cGZLogParser *>(raw);
        log->mParser = nullptr;
        log->mState = &state;
        auto *const face = reinterpret_cast<nGZCommandParser::cIBaseParser *>(&parser);
        if (side == 0) ctx.Original<void(__thiscall *)(cGZLogParser *, void *)>(0xcaf620)(log, face);
        else log->RegisterCommands(face);
    }
    ~Commands()
    {
        for (cICommand *command : parser.mCommands) command->Release();
    }
    cICommand *Find(const char *name) const
    {
        for (cICommand *command : parser.mCommands)
            if (std::strcmp(command->GetName(), name) == 0) return command;
        return nullptr;
    }

    FakeLogService service;
    FakeWindowService windows;
    FakeParser parser;
    cGZLogParserState state;
    alignas(4) uint8_t raw[sizeof(cGZLogParser)];
};

// The file of logSettings.
void *__fastcall StandOpenFile(FakeReporter *self, void *, const cIGZString *path, uint8_t binary, uint32_t order, uint8_t autoFlush, uint8_t append)
{
    Log("open '%s' %u %u %u %u", static_cast<const cRZString *>(path)->mString.c_str(), binary, order, autoFlush, append);
    *self = {kReporterTable, "file"};
    return self;
}

const char *const kDirectories[] = {"", "logs\\", "C:\\Users\\somebody with a long name\\Documents\\EA Games\\The Sims 2\\Logs\\"};

// Runs one command line on the commands of each side; returns the original's log.
std::string RunLine(difftest::Context &ctx, const char *line)
{
    std::string logs;
    for (const char *const directory : kDirectories) {
        std::string log[2];
        for (int side = 0; side < 2; ++side) {
            Commands commands(ctx, side, directory);
            nGZCommandParser::cArguments words;
            words.Parse(line, true, false);
            const std::string name(line, std::strcspn(line, " "));
            cICommand *const command = commands.Find(name.c_str());
            if (!command) {
                ctx.Fail("side %d has no command '%s'", side, name.c_str());
                return {};
            }
            gCallLog.clear();
            const cptest::Outcome outcome = cptest::RunGuarded([&] { command->Execute(&words); });
            Log(outcome.threw ? "threw %s" : "done%s", outcome.detail.c_str());
            Log("%d switches unused", words.UnusedSwitchCount());
            log[side] = gCallLog;
        }
        ++ctx.cases;
        if (log[0] != log[1]) {
            size_t from = 0; // the start of the first line that differs
            for (size_t i = 0; i < log[0].size() && i < log[1].size() && log[0][i] == log[1][i]; ++i)
                if (log[0][i] == '\n') from = i + 1;
            const auto differing = [&](int side) { return log[side].substr(from, log[side].find('\n', from) - from); };
            ctx.Fail("%s (in '%s'): original '%s', ours '%s'", line, directory, differing(0).c_str(), differing(1).c_str());
        }
        logs += log[0];
    }
    return logs;
}

void RunLines(difftest::Context &ctx, std::initializer_list<const char *> lines, std::initializer_list<const char *> expected)
{
    const svcfx::AllocatorScope allocator; // the words of the command lines
    std::string all;
    for (const char *const line : lines) all += RunLine(ctx, line);
    for (const char *const text : expected)
        if (all.find(text) == std::string::npos) ctx.Fail("the original never logged %s", text);
}

} // namespace

namespace {
// A help text up to its description: the star, the arguments and the dash.
std::string Syntax(const std::string &help)
{
    const size_t dash = help.find("- ");
    return dash == std::string::npos ? help : help.substr(0, dash + 2);
}
} // namespace

// The commands made: order, tables, and what each says of itself through its table.
DIFF_TEST(LogCheats_NamesAndHelp, 0xcaf3a0)
{
    gScript = {};
    const Commands original(ctx, 0, ""), ours(ctx, 1, "");
    const auto &a = original.parser.mCommands, &b = ours.parser.mCommands;
    if (a.size() != 11 || b.size() != 11) {
        ctx.Fail("%zu and %zu commands, expected 11", a.size(), b.size());
        return;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        ++ctx.cases;
        if (!vtpair::Same(vtpair::WordAt(a[i]), vtpair::WordAt(b[i]))) ctx.Fail("command %zu: another class (%s)", i, a[i]->GetName());
        if (std::strcmp(a[i]->GetName(), b[i]->GetName()) != 0) ctx.Fail("command %zu: named %s and %s", i, a[i]->GetName(), b[i]->GetName());
        for (const uint32_t index : {0u, 1u}) {
            const std::string theirs = a[i]->GetHelp(index), our = b[i]->GetHelp(index);
            if (Syntax(theirs) != Syntax(our)) ctx.Fail("command %zu: help '%s' and '%s'", i, theirs.c_str(), our.c_str());
            if (our.size() <= Syntax(our).size()) ctx.Fail("command %zu: no description in '%s'", i, our.c_str());
        }
        if (a[i]->ChecksSwitches() != b[i]->ChecksSwitches() || a[i]->GetLevelOffset() != b[i]->GetLevelOffset())
            ctx.Fail("command %zu: slots 7 and 8 differ", i);
    }
}

DIFF_TEST(LogCheats_File, 0xcace90)
{
    for (const Script &script : {Script{}, Script{true}, Script{false, true}}) {
        gScript = script;
        RunLines(ctx,
                 {"logFile rep out.txt", "logFile rep out.txt -append true -openOnFirstEntry false", "logFile rep out.txt -append false -openOnFirstEntry true",
                  "logFile rep out.txt -timestamp true", "logFile rep out.txt -timestamp false -append true -openOnFirstEntry true",
                  "logFile rep \"C:\\a\\out.txt\"", "logFile rep \"C:\\a\\out.txt\" -timestamp true", "logFile rep \"\\\\server\\out.txt\"",
                  "logFile rep \"C:\\a\\..\\out.txt\"", "logFile rep \"a name that is too long for the string's own buffer.txt\"",
                  "logFile rep \"\"", "logFile rep out.txt -timestampFilename true", "logFile rep", "logFile rep out.txt more"},
                 script.hasReporter ? std::initializer_list<const char *>{"Release existing", "threw"}
                                    : std::initializer_list<const char *>{"append 1, deferred 0", "append 0, deferred 1", "'logs\\2004_out.txt'", "'C:\\a\\out.txt'", "threw"});
    }
}

DIFF_TEST(LogCheats_Filter, 0xcad100)
{
    gScript = {};
    RunLines(ctx, {"logFilter f", "logFilter \"\"", "logFilter", "logFilter a b"}, {"AddFilter 'f'", "threw"});
}
DIFF_TEST(LogCheats_FilterLevel, 0xcad120)
{
    gScript = {};
    RunLines(ctx, {"logFilterLevel f g all", "logFilterLevel f g warn", "logFilterLevel f g low", "logFilterLevel f g nothing", "logFilterLevel f g"},
             {"SetFilterGroupLevel 'f' 'g' 18", "unknown log level nothing"});
}
DIFF_TEST(LogCheats_Formatter, 0xcad190)
{
    gScript = {};
    RunLines(ctx, {"logFormatter f", "logFormatter", "logFormatter a b"}, {"AddFormatter 'f'", "threw"});
}
DIFF_TEST(LogCheats_FormatterPreset, 0xcad1b0)
{
    gScript = {};
    RunLines(ctx, {"logFormatterPreset f p all", "logFormatterPreset f p warn", "logFormatterPreset f p low", "logFormatterPreset f p nothing", "logFormatterPreset f"},
             {"SetFormatterFormat 'f' 18 'p'", "unknown log level nothing"});
}
DIFF_TEST(LogCheats_Preset, 0xcad220)
{
    gScript = {};
    RunLines(ctx, {"logPreset p \"%t %m\"", "logPreset p", "logPreset a b c"}, {"AddAlias 'p' '%t %m'", "threw"});
}
DIFF_TEST(LogCheats_ServiceLevel, 0xcad500)
{
    gScript = {};
    RunLines(ctx, {"logServiceLevel all", "logServiceLevel warn", "logServiceLevel low", "logServiceLevel nothing", "logServiceLevel"},
             {"SetLevelLimit 18", "unknown log level nothing"});
}
DIFF_TEST(LogCheats_ReporterLevel, 0xcad250)
{
    gScript = {};
    RunLines(ctx, {"logReporterLevel r g all", "logReporterLevel r g warn", "logReporterLevel r g low", "logReporterLevel r g nothing", "logReporterLevel r g"},
             {"SetOutputGroupLevel 'r' 'g' 18", "unknown log level nothing"});
}

DIFF_TEST(LogCheats_ReporterProp, 0xcad2c0)
{
    gScript = {};
    RunLines(ctx,
             {"logReporterProp r", "logReporterProp r -enabled true", "logReporterProp r -enabled false", "logReporterProp r -filter f",
              "logReporterProp r -formatter f", "logReporterProp r -flush 12", "logReporterProp r -flush -1", "logReporterProp r -synch true",
              "logReporterProp r -synch false", "logReporterProp r -synch true -flush 3 -formatter x -filter y -enabled true",
              "logReporterProp r -synch false -flush 3 -formatter x -filter y -enabled false",
              "logReporterProp \"a reporter with a name of more than fifteen characters\" -enabled true -filter f", "logReporterProp",
              "logReporterProp r -filter", "logReporterProp r -other 1"},
             {"SetOutputEnabled 'r' 1", "SetOutputEnabled 'r' 0", "SetOutputFlushInterval 'r' 12", "SetOutputSynchronous 'r' 1", "threw"});
}

DIFF_TEST(LogCheats_Settings, 0xcad560)
{
    const shape::StandIn open(0x1b4dd2, const_cast<uint8_t *>(&cRZOFStream_ConstructorFromString), &StandOpenFile);
    gScript = {};
    RunLines(ctx,
             {"logSettings out.txt", "logSettings \"C:\\a\\out.txt\"", "logSettings \"a name that is too long for the string's own buffer.txt\"",
              "logSettings", "logSettings a b"},
             {"open 'logs\\out.txt' 0 0 0 0", "open 'C:\\a\\out.txt'", "AddRef file", "WriteConfig to file", "Release file", "threw"});
}

DIFF_TEST(LogCheats_Window, 0xcad740)
{
    for (const Script &script : {Script{}, Script{true}, Script{false, true}, Script{true, false, false}}) {
        gScript = script;
        RunLines(ctx, {"logWindow w", "logWindow", "logWindow a b"},
                 script.hasWindows ? std::initializer_list<const char *>{"CreateLogWindow 'w' into none", "AddOutput 'w' window", "Release window", "threw"}
                                   : std::initializer_list<const char *>{"done", "threw"});
    }
}
