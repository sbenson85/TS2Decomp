// Differential tests for cTSCheatSystem (src/ts/cTSCheatSystem.h, src/hook/tables/cTSCheatSystem.cpp; lane 261224g):
//   0xcbe1c0 Create, 0xcbdfd0 the constructor, 0xcbe0d0 and 0xcbe160 the destructors, 0xcbe630 QueryInterface, 0xcbe240 Init,
//   0xcbe520 RunLine, and cITSCheatSystem's 0xcbe190 GetParser, 0xcbe690 AddCommand, 0xcbe6f0 RemoveCommandNamed, 0xcbe6d0
//   RemoveCommand, 0xcbe460 ExecuteCommand, 0xcbe250 GetMatchingCommands; the folded 0x960960 through our table.
//
// The systems are whole: the original's is built by the image and runs on the image's cBaseParser, ours by our constructor on
// our cBaseParser. Both are used through the same C++ interfaces, whose calls go through each object's own tables. The commands
// registered are the test's (LogCommand), which log what is asked of them. Stood in on both sides: cRZStd::Report (0x1bfb92).
//
// Narrowings:
//   - 0xcbe630 gives a null face to a system at address 0 (0xcbe64b), and 0xcbe190 a null parser (0xcbe196): there is none.
//   - 0xcbe460 runs no line with a '%' whose cheat throws: 0xb03fa0 (the parser's RunLine) uses the error naming the line as
//     a format string again, so the text reported is read from the stack (ORIGINAL-BUG, src/gz/cParserRun.cpp).
//   - 0xcbe1c0 checks the new object for null (0xcbe1f0); operator new throws instead.
#include "command_parser.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "gz_base_parser_form.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cArguments.h"
#include "gz/cICommand.h"
#include "gz/cIGZExceptionBase.h"
#include "rz/cRZStd.h"
#include "ts/cTSCheatSystem.h"

#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>
#include <string>
#include <vector>

using nGZCommandParser::cBaseParser;
using nGZCommandParser::cIArguments;
using nGZCommandParser::cIBaseParser;
using nGZCommandParser::cICommand;

#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_vftable=??_7cTSCheatSystem@@6BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_service_vftable=??_7cTSCheatSystem@@6BcIGZSystemService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_counted_vftable=??_7cTSCheatSystem@@6BcRZUnknownMT@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_cheats_vftable=??_7cTSCheatSystem@@6BcITSCheatSystem@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_unknown_vftable=??_7cTSCheatSystem@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_parser_vftable=??_7cTSCheatSystem@@6BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_vbtable=??_8cTSCheatSystem@@7BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_parser_vbtable=??_8cTSCheatSystem@@7BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCheatSystem_Destructor=??1cTSCheatSystem@@UAE@XZ")
extern "C" const uint8_t ts2_cTSCheatSystem_vftable, ts2_cTSCheatSystem_service_vftable, ts2_cTSCheatSystem_counted_vftable,
    ts2_cTSCheatSystem_cheats_vftable, ts2_cTSCheatSystem_unknown_vftable, ts2_cTSCheatSystem_parser_vftable,
    ts2_cTSCheatSystem_vbtable, ts2_cTSCheatSystem_parser_vbtable, ts2_cTSCheatSystem_Destructor;

namespace {

constexpr uint32_t kPrimary = 0xeb811c, kService = 0xeb8134, kCounted = 0xeb816c, kCheats = 0xeb8188, kUnknown = 0xeb81b0,
                   kParser = 0xeb81c0, kVbTable = 0xeb828c, kParserVbTable = 0xeb8298;
constexpr size_t kSize = sizeof(cTSCheatSystem);

const vtpair::Entry kPairs[] = {
    {"cTSCheatSystem", kPrimary, [] { return static_cast<const void *>(&ts2_cTSCheatSystem_vftable); }},
    {"cTSCheatSystem cIGZSystemService", kService, [] { return static_cast<const void *>(&ts2_cTSCheatSystem_service_vftable); }},
    {"cTSCheatSystem cRZUnknownMT", kCounted, [] { return static_cast<const void *>(&ts2_cTSCheatSystem_counted_vftable); }},
    {"cTSCheatSystem cITSCheatSystem", kCheats, [] { return static_cast<const void *>(&ts2_cTSCheatSystem_cheats_vftable); }},
    {"cTSCheatSystem cIGZUnknown", kUnknown, [] { return static_cast<const void *>(&ts2_cTSCheatSystem_unknown_vftable); }},
    {"cTSCheatSystem cIBaseParser", kParser, [] { return static_cast<const void *>(&ts2_cTSCheatSystem_parser_vftable); }},
    {"cTSCheatSystem vbtable", kVbTable, [] { return static_cast<const void *>(&ts2_cTSCheatSystem_vbtable); }},
    {"cTSCheatSystem cIBaseParser vbtable", kParserVbTable,
     [] { return static_cast<const void *>(&ts2_cTSCheatSystem_parser_vbtable); }},
};
REGISTER_VT_PAIRS(kPairs);

struct TableWord {
    size_t offset;
    uint32_t table;
};
constexpr TableWord kTables[] = {{0, kPrimary},      {0x1ac, kService}, {0x1b0, kCounted}, {0x1c8, kCheats},
                                 {0x1d0, kUnknown},  {0x1d8, kParser},  {8, kVbTable},     {0x1dc, kParserVbTable}};

std::string gLog;
void Log(const char *format, ...)
{
    difftest::NotCounted bookkeeping;
    char text[2048];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog += text;
    gLog += '\n';
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

int32_t __cdecl StandReport(cRZStd *self, const char *group, int32_t level, const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    Log("report %s(%u) mode %x, %s %d: %s", self->mFile, self->mLine, self->mFlags & 0xff, group, level, text);
    return 0;
}

struct StandIns {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::StandIn report{0x1bfb92, shape::OurVirtualBody<cRZStd>(&cRZStd::Report), &StandReport};
};

struct CheatError : cIGZExceptionBase {
    const char *mText;
    explicit CheatError(const char *text) : mText(text) {}
    const char *GetText() const override { return mText; }
};

// A cheat that logs its runs, and throws `error` when it has one. Counted, owned by the test.
class LogCommand : public cICommand {
public:
    const char *name = "";
    const char *help = nullptr;
    const char *error = nullptr;
    uint32_t references = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++references; }
    uint32_t Release() override { return --references; }
    void SetContext(cIBaseParser *, void *) override { Log("context of %s", name); }
    void Execute(cIArguments *args) override
    {
        uint32_t count = 0;
        const char *const *words = args->Positional(&count, 0, UINT32_MAX);
        Log("run %s, %u arguments", name, count);
        for (uint32_t i = 0; i < count; ++i) Log("  '%s'", words[i]);
        if (error) throw CheatError(error);
    }
    const char *GetName() override { return name; }
    const char *GetHelp(uint32_t index) override { Log("help %u of %s", index, name); return help; }
    bool ChecksSwitches() override { return false; }
    uint32_t GetLevelOffset() override { return 0; }
};

uint32_t Word(const void *object, size_t offset) { return vtpair::WordAt(object, offset); }

// The original's system or ours, by its service face, as its factory gives it.
cTSCheatSystem *NewSystem(difftest::Context &ctx, int side)
{
    cIGZSystemService *const service =
        side == 0 ? ctx.Original<cIGZSystemService *(__cdecl *)()>(0xcbe1c0)() : cTSCheatSystem::Create();
    return reinterpret_cast<cTSCheatSystem *>(reinterpret_cast<uint8_t *>(service) - 0x1ac);
}

// The object's words +0x1ac..+0x1e0 (what the class adds to the parser), the tables as the game's.
// The service part's tables of a destroyed system are cRZSystemService's, on ours the ones our base leaves.
std::string Tail(const void *object, int side = 0)
{
    static const std::array<uint32_t, 2> baseTables = [] {
        alignas(rz::cRZSystemService) uint8_t bytes[sizeof(rz::cRZSystemService)];
        auto *const service = ::new (bytes) rz::cRZSystemService(0, 0);
        const std::array<uint32_t, 2> words = {Word(bytes, 0), Word(bytes, 4)};
        service->~cRZSystemService();
        return words;
    }();
    static constexpr uint32_t kGameTables[] = {0xda3058, 0xda3090};
    std::string text;
    difftest::NotCounted bookkeeping;
    for (size_t offset = 0x1ac; offset < kSize; offset += 4) {
        char word[16];
        uint32_t value = Word(object, offset);
        if (offset == 0x1c4) value &= 0xff; // the service's running flag; its padding is never written
        for (size_t i = 0; i < std::size(kGameTables); ++i)
            if (side == 1 && value == baseTables[i]) value = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<void>(kGameTables[i])));
        std::snprintf(word, sizeof word, " %x", vtpair::ToGame(value));
        text += word;
    }
    return text;
}

std::string OneLine(std::string log)
{
    for (char &c : log)
        if (c == '\n') c = ';';
    return log;
}

void Compare(difftest::Context &ctx, const char *what, const std::string (&got)[2])
{
    ++ctx.cases;
    if (got[0] == got[1]) return;
    size_t from = 0; // the start of the first line that differs
    for (size_t i = 0; i < got[0].size() && i < got[1].size() && got[0][i] == got[1][i]; ++i)
        if (got[0][i] == '\n') from = i + 1;
    const auto line = [&](int side) { return got[side].substr(from, got[side].find('\n', from) - from); };
    ctx.Fail("%s: original '%s', ours '%s'", what, line(0).c_str(), line(1).c_str());
}

// Runs `script` on a new system of each side, which it may use through any face, and compares the logs. The system is
// deleted afterwards, its commands released.
template <class Script> std::string RunBoth(difftest::Context &ctx, const char *what, Script script, bool initialise = true)
{
    std::string got[2];
    for (int side = 0; side < 2; ++side) {
        StandIns standIns;
        cTSCheatSystem *const system = NewSystem(ctx, side);
        static_cast<cITSCheatSystem *>(system)->AddRef();
        gLog.clear();
        if (initialise) Log("init %d", static_cast<cIGZSystemService *>(system)->Init());
        script(system);
        Log("references %u", static_cast<cITSCheatSystem *>(system)->Release());
        got[side] = gLog;
    }
    Compare(ctx, what, got);
    return got[0];
}

template <class F> void LogOutcome(const char *what, F f)
{
    const cptest::Outcome outcome = cptest::RunGuarded(f);
    Log("%s: %u%s%s", what, outcome.ret & 0xff, outcome.threw ? " threw " : "", outcome.detail.c_str());
}

} // namespace

// On the same junk, as the most derived class and as a base (the caller's virtual base tables, which it leaves alone).
DIFF_TEST(CheatSystem_Construct, 0xcbdfd0)
{
    StandIns standIns;
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn constructors[] = {ctx.Original<Fn>(0xcbdfd0), reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cTSCheatSystem_Constructor))};
    std::mt19937 g(0xcbdfd0);
    for (int round = 0; round < 12; ++round) {
        const uint32_t mostDerived = round % 3;
        alignas(16) uint8_t objects[2][kSize + 16];
        for (uint8_t &byte : objects[0]) byte = static_cast<uint8_t>(g());
        if (!mostDerived)
            for (const TableWord &word : {kTables[6], kTables[7]}) {
                const uint32_t table = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<void>(word.table)));
                std::memcpy(objects[0] + word.offset, &table, 4);
            }
        std::memcpy(objects[1], objects[0], sizeof objects[0]);
        std::vector<uint8_t> forms[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t *const object = objects[side];
            ++ctx.cases;
            if (constructors[side](object, mostDerived) != object) ctx.Fail("round %d side %d: returned another object", round, side);
            for (const TableWord &word : kTables) {
                const bool callers = !mostDerived && (word.table == kVbTable || word.table == kParserVbTable);
                if (!vtpair::IsTableOf(Word(object, word.offset), side == 0 || callers ? vtpair::Side::Original : vtpair::Side::Ours, word.table))
                    ctx.Fail("round %d side %d: the word at %zx is not its side's table %x", round, side, word.offset, word.table);
            }
            forms[side] = parserform::ParserForm(object, sizeof objects[0], true);
            parserform::TearDownParser(*reinterpret_cast<cBaseParser *>(object));
        }
        if (forms[0] != forms[1])
            ctx.Fail("round %d: the objects differ from byte %lx", round, parserform::FirstDiff(forms[0], forms[1]));
    }
}

DIFF_TEST(CheatSystem_Create, 0xcbe1c0)
{
    std::string got[2];
    for (int side = 0; side < 2; ++side) {
        StandIns standIns;
        gLog.clear();
        gLog.reserve(0x10000);
        difftest::AllocationCounter heap;
        cTSCheatSystem *const system = NewSystem(ctx, side);
        cIGZSystemService *const service = system;
        Log("%x %d %d %d", service->GetServiceID(), service->GetServicePriority(), service->GetServiceTickPriority(),
            service->IsServiceRunning());
        Log("%s", Tail(system).c_str());
        service->AddRef();
        Log("references %u", service->Release());
        heap.Stop();
        Log("blocks left %d", static_cast<int>(heap.Blocks()));
        got[side] = gLog;
    }
    Compare(ctx, "Create", got);
}

// The two destructors, on systems whose tables and vtordisps were overwritten: the parser's destructor (0xafe1b0, stood in
// for) finds the ones the class's own destructor stored.
namespace {
using DestructFn = void(__thiscall *)(void *);
int gSide;
void __fastcall LogBaseDestructor(cBaseParser *parser, void *)
{
    Log("the parser's destructor, table %x:%s", vtpair::ToGame(Word(parser, 0)), Tail(parser, gSide).c_str());
    parserform::TearDownParser(*parser); // before the object's block goes
}
} // namespace

DIFF_TEST(CheatSystem_Destruct, 0xcbe0d0)
{
    for (int kind = 0; kind < 3; ++kind) { // the complete object's, the deleting one with flags 0 and 1
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            StandIns standIns;
            gSide = side;
            const shape::StandIn base(0xafe1b0u, &nGZCommandParser::AN_cBaseParser_Destructor, &LogBaseDestructor);
            auto *const system = NewSystem(ctx, side);
            auto *const bytes = reinterpret_cast<uint8_t *>(system);
            for (const TableWord &word : kTables)
                if (word.table != kVbTable && word.table != kParserVbTable) std::memset(bytes + word.offset, 0x5a, 4);
            for (const size_t vtordisp : {0x1ccu, 0x1d4u}) std::memset(bytes + vtordisp, 0x5a, 4);
            gLog.clear();
            void *const deleting = side == 0 ? GameAddress<void *>(kPrimary)[0] : vtpair::OurTable(kPrimary)[0]; // 0xcbe160
            difftest::FreeRecorder recorder;
            if (kind == 0)
                (side == 0 ? ctx.Original<DestructFn>(0xcbe0d0) : reinterpret_cast<DestructFn>(const_cast<uint8_t *>(&ts2_cTSCheatSystem_Destructor)))(system);
            else if (reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(deleting)(system, kind - 1) != system)
                Log("returned another object");
            recorder.Stop();
            const bool freed = recorder.Freed(system);
            Log("object freed %d", freed);
            if (!freed) Log("left:%s", Tail(system, side).c_str());
            if (!freed) ::operator delete(system);
            got[side] = gLog;
        }
        Compare(ctx, kind == 0 ? "destructor" : "deleting destructor", got);
    }
}

// Every face answers every id alike, and shares the service's count.
DIFF_TEST(CheatSystem_QueryInterface, 0xcbe630)
{
    const std::string log = RunBoth(ctx, "QueryInterface", [](cTSCheatSystem *system) {
        cIGZUnknown *const faces[] = {static_cast<cIGZSystemService *>(system), static_cast<rz::cRZUnknownMT *>(system),
                                      static_cast<cITSCheatSystem *>(system), static_cast<cIGZUnknown *>(static_cast<cIBaseParser *>(system))};
        for (cIGZUnknown *const face : faces) {
            Log("face %td", reinterpret_cast<uint8_t *>(face) - reinterpret_cast<uint8_t *>(system));
            for (const uint32_t iid : {cITSCheatSystem::kIid, cITSCheatSystem::kIid + 1, cIGZSystemService::kIID, 1u, cIBaseParser::kIID,
                                       cITSCheatSystem::kClsid, 0u}) {
                void *out = nullptr;
                const bool found = face->QueryInterface(iid, &out);
                Log("%x: %d, at %td", iid, found, out ? static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(system) : -1);
            }
            Log("references %u", face->AddRef());
            Log("references %u", face->Release());
        }
        for (int i = 0; i < 12; ++i) Log("references %u", static_cast<cITSCheatSystem *>(system)->Release());
    });
    if (log.find("4a490e00: 1, at 456") == std::string::npos) ctx.Fail("the cheat face: %s", OneLine(log).c_str());
}

// Init makes a parser that takes names in any case; Shutdown (0xcbe6c0) through the service's face and the parser's. The service's
// other slots are the base's.
DIFF_TEST(CheatSystem_InitShutdown, 0xcbe240)
{
    for (const bool throughParser : {false, true}) {
        const std::string log = RunBoth(ctx, "Init", [&](cTSCheatSystem *system) {
            cIGZSystemService *const service = system;
            cIBaseParser *const parser = static_cast<cITSCheatSystem *>(system)->GetParser();
            LogCommand command;
            command.name = "Cheat";
            const auto state = [&] {
                // Before Init nothing has set the case flag.
                const bool initialised = parser->IsInitialised();
                Log("initialised %d, by case %d, commands %u, has %d", initialised, initialised ? parser->IsCaseSensitive() & 0xff : -1,
                    parser->CommandCount(), parser->HasCommand("cHEAT"));
            };
            Log("parser at %td", reinterpret_cast<uint8_t *>(parser) - reinterpret_cast<uint8_t *>(system));
            state();
            Log("init %d", service->Init());
            state();
            Log("init again %d", service->Init());
            static_cast<cITSCheatSystem *>(system)->AddCommand(&command);
            state();
            for (int i = 0; i < 2; ++i) {
                Log("shutdown %d", throughParser ? parser->Shutdown() : service->Shutdown());
                state();
                Log("command's references %u", command.references);
            }
            service->SetServiceRunning(true);
            Log("running %d, tick %d %d", service->IsServiceRunning(), service->OnTick(3), service->OnIdle(4));
        }, false);
        if (log.find("initialised 1, by case 0, commands 37, has 1") == std::string::npos) ctx.Fail("no initialised parser: %s", OneLine(log).c_str());
    }
}

// Commands added and removed, by name (any case; unknown, empty) and by object (one that isn't registered too).
DIFF_TEST(CheatSystem_Commands, 0xcbe690)
{
    const std::string log = RunBoth(ctx, "commands", [](cTSCheatSystem *system) {
        cITSCheatSystem *const cheats = system;
        cIBaseParser *const parser = cheats->GetParser();
        LogCommand commands[4];
        const char *const names[] = {"moveObjects", "boolProp", "autonomy", "stranger"};
        for (int i = 0; i < 4; ++i) commands[i].name = names[i];
        const auto state = [&] {
            std::string text = "commands " + std::to_string(parser->CommandCount());
            for (const LogCommand &command : commands)
                text += std::string(" ") + command.name + (parser->HasCommand(command.name) ? " in" : " out") + " " + std::to_string(command.references);
            Log("%s", text.c_str());
        };
        for (int i = 0; i < 3; ++i) {
            LogOutcome("add", [&] { cheats->AddCommand(&commands[i]); });
            state();
        }
        LogOutcome("add twice", [&] { cheats->AddCommand(&commands[0]); });
        state();
        for (const char *const name : {"nothing", "", "BOOLPROP", "boolProp"}) {
            LogOutcome(name, [&] { return cheats->RemoveCommandNamed(name); });
            state();
        }
        for (LogCommand *const command : {&commands[3], &commands[2], &commands[2]}) {
            LogOutcome(command->name, [&] { return cheats->RemoveCommand(command); });
            state();
        }
        cheats->RemoveCommandNamed(commands[0].name);
        state();
    });
    if (log.find("BOOLPROP: 1") == std::string::npos || log.find("autonomy: 1") == std::string::npos || log.find("autonomy: 0") == std::string::npos)
        ctx.Fail("not every answer was given: %s", OneLine(log).c_str());
}

namespace {
const char *const kLines[] = {
    "moveobjects on", "move_objects on", "_move_ob__jects_ on off", "MOVE_OBJECTS On_Off a_b", "move_objects _on _off", "moveobjects _on",
    "m_o_v_eobjects ___on", "move_objects", "moveobjects_", "_", "", " ", " move_objects on", "unknown_cheat 1", "unknown", "move_objects \"a_b c\"",
    "boolprop %s %d", "move_objects a sentence of an argument that is longer than any short string's own buffer",
};

void AddCheats(cITSCheatSystem *cheats, LogCommand (&commands)[2], const char *error)
{
    commands[0].name = "moveObjects";
    commands[1].name = "boolProp";
    for (LogCommand &command : commands) {
        command.error = error;
        cheats->AddCommand(&command);
    }
}
} // namespace

// Lines run through the parser's face: what a cheat or the parser throws goes to the caller.
DIFF_TEST(CheatSystem_RunLine, 0xcbe520)
{
    const svcfx::AllocatorScope allocator; // the words of a command line
    for (const char *const line : kLines)
        RunBoth(ctx, line, [&](cTSCheatSystem *system) {
            LogCommand commands[2];
            AddCheats(system, commands, nullptr);
            cIBaseParser *const parser = static_cast<cITSCheatSystem *>(system)->GetParser();
            LogOutcome("run", [&] { parser->RunLine(line); });
            for (LogCommand &command : commands) static_cast<cITSCheatSystem *>(system)->RemoveCommand(&command);
        });
    // The frees are the same for a line that needs its own block, which shrinks in place.
    const std::string log = RunBoth(ctx, "an argument's underscore", [](cTSCheatSystem *system) {
        LogCommand commands[2];
        AddCheats(system, commands, nullptr);
        static_cast<cITSCheatSystem *>(system)->GetParser()->RunLine("m_o_v_eobjects __on");
        for (LogCommand &command : commands) static_cast<cITSCheatSystem *>(system)->RemoveCommand(&command);
    });
    if (log.find("'on'") == std::string::npos) ctx.Fail("the original kept the argument's underscores: %s", OneLine(log).c_str());
}

// The same lines through the console's slot, with and without cheats that throw: false and a report for anything thrown.
DIFF_TEST(CheatSystem_ExecuteCommand, 0xcbe460)
{
    const svcfx::AllocatorScope allocator; // the words of a command line
    int reports = 0;
    for (const char *const error : {static_cast<const char *>(nullptr), "", "it failed"})
        for (const char *const line : kLines) {
            if (error && std::strchr(line, '%')) continue; // the narrowing above
            const std::string log = RunBoth(ctx, line, [&](cTSCheatSystem *system) {
                cITSCheatSystem *const cheats = system;
                LogCommand commands[2];
                AddCheats(cheats, commands, error);
                Log("run %d", cheats->ExecuteCommand(line));
                Log("run %d", cheats->ExecuteCommand(line));
                for (LogCommand &command : commands) cheats->RemoveCommand(&command);
            });
            reports += log.find("report C:") != std::string::npos;
        }
    if (reports < 20) ctx.Fail("only %d scripts reported an error", reports);
}

// The names a prefix has, in the order of the parser's commands: any case, the cheats whose help starts with a star left
// out, the prefix longer than a name, and lists that have room, are full, or aren't there.
DIFF_TEST(CheatSystem_GetMatchingCommands, 0xcbe250)
{
    const svcfx::AllocatorScope allocator; // the list
    static const struct { const char *name, *help; } kCheatsHelp[] = {
        {"moveObjects", "[on|off]"}, {"MoveLot", nullptr}, {"moveSecret", "*hidden"}, {"move", ""}, {"boolProp", "a * inside"},
        {"aVeryLongNameThatNeedsAStringBlockOfItsOwn", " *"}, {"aVeryLongNameThatNeedsAStringBlock", "**"}, {"m", "x"},
    };
    for (const size_t room : {0, 1, 3, 20}) {
        const std::string log = RunBoth(ctx, "matches", [&](cTSCheatSystem *system) {
            cITSCheatSystem *const cheats = system;
            LogCommand commands[std::size(kCheatsHelp)];
            for (size_t i = 0; i < std::size(commands); ++i) {
                commands[i].name = kCheatsHelp[i].name;
                commands[i].help = kCheatsHelp[i].help;
                cheats->AddCommand(&commands[i]);
            }
            for (const char *const prefix : {"", "m", "MOVE", "move", "moveo", "moveObjects", "moveObjectsNow", "averylongnamethatneedsastringblock",
                                             "z", "bool", "oolProp"}) {
                nGZCommandParser::NameVector matches;
                matches.reserve(room);
                matches.push_back("before");
                Log("'%s': %d", prefix, cheats->GetMatchingCommands(prefix, &matches));
                for (const char *const match : matches) {
                    bool own = false;
                    for (const LogCommand &command : commands) own |= match == command.name;
                    Log("  %s %d", match, own);
                }
            }
            Log("no list: %d", cheats->GetMatchingCommands("m", nullptr));
            for (LogCommand &command : commands) cheats->RemoveCommand(&command);
            nGZCommandParser::NameVector none;
            Log("no commands: %d, %zu", cheats->GetMatchingCommands("", &none), none.size());
        });
        if (log.find("  MoveLot 1") == std::string::npos || log.find("  moveSecret") != std::string::npos)
            ctx.Fail("the original's matches: %s", OneLine(log).c_str());
    }
}

namespace {
// The code a table's entry reaches past its adjustments of `this` (sub ecx, [ecx-4]; sub or add ecx, n) and jumps.
const uint8_t *Follow(const void *entry)
{
    const auto *code = static_cast<const uint8_t *>(entry);
    if (code[0] == 0x2b && code[1] == 0x49 && code[2] == 0xfc) code += 3;
    if (code[0] == 0x83 && (code[1] == 0xe9 || code[1] == 0xc1)) code += 3;
    else if (code[0] == 0x81 && (code[1] == 0xe9 || code[1] == 0xc1)) code += 6;
    for (int hops = 0; hops < 4 && code[0] == 0xe9; ++hops) {
        int32_t distance;
        std::memcpy(&distance, code + 1, 4);
        code += 5 + distance;
    }
    return code;
}
} // namespace

// What the class doesn't override reaches cBaseParser's bodies, in the original's tables and in ours; the virtual base
// tables are the original's.
DIFF_TEST(CheatSystem_Tables, 0xeb81c0)
{
    for (const auto &[table, words] : {std::pair{kVbTable, 3}, std::pair{kParserVbTable, 2}}) {
        ++ctx.cases;
        if (std::memcmp(GameAddress<void>(table), vtpair::OurTable(table), 4 * words) != 0) ctx.Fail("the virtual base table %x differs", table);
    }
    const struct { uint32_t table, base; size_t first, count; } kInherited[] = {
        {kPrimary, cBaseParser::kVTable, 1, 5}, {kParser, cBaseParser::kParserVTable, 0, 51}};
    for (const auto &face : kInherited)
        for (size_t slot = face.first; slot < face.count; ++slot) {
            if (face.table == kParser && (slot == 1 || slot == 15)) continue; // Shutdown (the service's too) and RunLine
            ++ctx.cases;
            void *const *const tables[2][2] = {{GameAddress<void *>(face.table), GameAddress<void *>(face.base)},
                                               {vtpair::OurTable(face.table), vtpair::OurTable(face.base)}};
            for (const auto &side : tables)
                if (Follow(side[0][slot]) != Follow(side[1][slot])) ctx.Fail("table %x slot %zu isn't cBaseParser's", face.table, slot);
        }
}

// cBaseParser's slot 2, a body the linker shares between classes: through both sides' primary tables.
DIFF_TEST(CheatSystem_SetDefinitionLevel, 0x960960)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    const Fn ours = reinterpret_cast<Fn>(vtpair::OurTable(kPrimary)[2]);
    ++ctx.cases;
    if (GameAddress<uint8_t *>(kPrimary)[2] != ctx.image.At<uint8_t>(0x960960)) ctx.Fail("the original's slot is another function");
    std::mt19937 g(0x960960);
    for (int round = 0; round < 32; ++round) {
        uint8_t objects[2][kSize];
        for (uint8_t &byte : objects[0]) byte = static_cast<uint8_t>(g());
        std::memcpy(objects[1], objects[0], kSize);
        const uint32_t level = g();
        ctx.Original<Fn>(0x960960)(objects[0], level);
        ours(objects[1], level);
        ++ctx.cases;
        if (std::memcmp(objects[0], objects[1], kSize) != 0) ctx.Fail("round %d: the objects differ", round);
    }
}
