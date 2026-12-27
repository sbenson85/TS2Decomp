// The start-up's cheats (src/ts/TSCheatCommon.cpp, src/ts/cTSConfigurationManagerCommands.cpp; lane 261222zs):
//   0xcaf5f0 RegisterGameCheats, 0xcafe60 RegisterLogCheats, 0xcb92e0 RegisterGraphicsCheats and the command it makes,
//   cVSyncCheat (0xcb91b0, 0xcb91f0, 0xcb91a0); 0xcaef10 RunStartupCheats, 0xcaee40 RunCheatFile.
//
// Stood in on both sides, each logging its arguments: RegisterCommonCheats (0xcaf930), RegisterMetricsCheats (0xcafe80),
// RegisterMaterialSettingsProperties (0xb3bbd0), PrepareCheatGlobal (0xcb0690), cGZLogParser::RegisterCommands (0xcaf620),
// RegisterDeviceCapFunctions (0xcb9200), SetCurrentDeviceFlag (0x18af30), GetAppOptionText (0x1d0c00), cRZFile::PathExists
// (0x1c1242), cRZStd::Report (0x1bfb92).
//
// Narrowings (also in the functions' status rows):
//   - 0xcb91a0: the description of vsync is ours (DEVIATION(prose)); compared is how it starts, "[on|off]".
//   - 0xcaee40: an error's text without a '%': the original passes the text as the format (DEVIATION(ub-fix)); a text with one is
//     run on our side only.
//   - 0xcaf5f0 also calls 0x140fe0 (0xcaf60e), a folded function that does nothing; ours leaves the call out.
//   - 0xcb92e0 checks the new command for null (0xcb92f0); operator new throws instead.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sided_object.h"
#include "ts_services_fixture.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "gz/GraphicServices.h"
#include "gz/cArguments.h"
#include "gz/cICommand.h"
#include "gz/cIGZExceptionBase.h"
#include "ifaces/cIBaseParserStub.h"
#include "rz/cRZFile.h"
#include "rz/cRZStd.h"
#include "rz/cRZString.h"
#include "sg/cTSSGSystemHelpers.h"
#include "ts/TSCheatCommon.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSConfigurationManagerCommands.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

using nGZCommandParser::cIArguments;
using nGZCommandParser::cICommand;
using sided::CallSlot;
using sided::Game;
using svcfx::F;
using svcfx::Obj;
using RealParser = nGZCommandParser::cIBaseParser;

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

struct CheatError : cIGZExceptionBase {
    const char *mText;
    explicit CheatError(const char *text) : mText(text) {}
    const char *GetText() const override { return mText; }
};

struct FakeParser : ifaces::cIBaseParserStub<FakeParser> {
    std::vector<void *> registered;
    const char *error = nullptr; // thrown by RunFile
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    void RegisterCommand(void *command) override
    {
        difftest::NotCounted bookkeeping;
        Log("register");
        registered.push_back(command);
    }
    void RunFile(const char *path, uint32_t flags) override
    {
        Log("run file %s %x", path, flags);
        if (error != nullptr) throw CheatError(error);
    }
    bool EvalBool(const char *text) override
    {
        Log("evaluate %s", text);
        return std::strcmp(text, "on") == 0;
    }
};
FakeParser *gParser;
RealParser *Face(FakeParser &parser) { return reinterpret_cast<RealParser *>(static_cast<ifaces::cIBaseParser *>(&parser)); }
bool IsParser(const void *parser) { return parser == Face(*gParser); }

struct FakeArguments : cIArguments {
    const char *word = "on";
    void Parse(const char *, uint8_t, uint8_t) override { std::abort(); }
    bool TakeSwitch(const char *) override { std::abort(); }
    const char *const *TakeSwitchArguments(const char *, uint32_t *, uint32_t, uint32_t) override { std::abort(); }
    const char *const *TakeSwitchArgumentsExactly(const char *, uint32_t) override { std::abort(); }
    const char *Argument(uint32_t) override { std::abort(); }
    void GetAll(int32_t *, const char *const **) override { std::abort(); }
    int32_t ArgumentLength(uint32_t) override { std::abort(); }
    int32_t Count() override { std::abort(); }
    uint32_t PositionalCount() override { std::abort(); }
    int32_t SwitchCount() override { std::abort(); }
    const char *const *Positional(uint32_t *, uint32_t, uint32_t) override { std::abort(); }
    const char *const *PositionalExactly(uint32_t count) override
    {
        Log("exactly %u", count);
        return &word;
    }
    bool HasSwitch(const char *) override { std::abort(); }
    int32_t UnusedSwitchCount() override { std::abort(); }
    void GetUnusedSwitches(nGZCommandParser::NameVector *) override { std::abort(); }
    void CheckSwitchesUsed() override { Log("check switches"); }
};

template <uint32_t Rva> void __cdecl StandRegister(void *parser) { Log("%x parser %d", Rva, IsParser(parser)); }
void __cdecl StandPrepareGlobal() { Log("prepare the log parser"); }
void __fastcall StandLogCommands(nGZCommandParser::cGZLogParser *self, void *, RealParser *parser)
{
    Log("log commands of the global %d, parser %d", self == &appdebugger::CheatGlobal(), IsParser(parser));
}
void __cdecl StandDeviceCaps(RealParser *parser, nGZGraphic4::cIDeviceDX *device)
{
    Log("device capabilities, parser %d, device %d", IsParser(parser), device != nullptr);
}
bool __cdecl StandDeviceFlag(uint32_t mask, uint32_t on)
{
    Log("device flag %x = %u", mask, on & 0xff);
    return false;
}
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

std::string gPaths[2];
bool gPathGiven[2], gFileExists;
bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log("option %x %u %u %d, \"%s\"", id, a, b, mask, static_cast<cRZString *>(out)->ToChar());
    const int which = id == 0x4bd040bc;
    if (gPathGiven[which]) static_cast<cRZString *>(out)->mString = gPaths[which];
    return gPathGiven[which];
}
bool __cdecl StandPathExists(const cIGZString &path)
{
    Log("exists %s? %d", static_cast<const cRZString &>(path).ToChar(), gFileExists);
    return gFileExists;
}
void __cdecl StandRunCheatFile(const cRZString &path) { Log("cheat file %s", path.ToChar()); }

enum : unsigned { kFramework, kCheats };
uint32_t GetSystemService(Obj *, uint32_t *a)
{
    Log("service %x %x", a[0], a[1]);
    ++F(kCheats).refs;
    void *const given = &F(kCheats);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &given, sizeof given);
    return 1;
}

void CompareLogs(difftest::Context &ctx, const char *what, const std::string (&logs)[2])
{
    ++ctx.cases;
    if (logs[0].empty()) ctx.Fail("%s: nothing logged", what);
    if (logs[0] != logs[1]) ctx.Fail("%s: %.400s / %.400s", what, logs[0].c_str(), logs[1].c_str());
}

} // namespace

DIFF_TEST(StartupCheats_RegisterGameCheats, 0xcaf5f0)
{
    using Fn = void(__cdecl *)(RealParser *);
    const shape::StandIn common(0xcaf930, &RegisterCommonCheats, &StandRegister<0xcaf930>);
    const shape::StandIn metrics(0xcafe80, &RegisterMetricsCheats, &StandRegister<0xcafe80>);
    const shape::StandIn materials(0xb3bbd0, &nTSSG::RegisterMaterialSettingsProperties, &StandRegister<0xb3bbd0>);
    const shape::StandIn log(0xcafe60, &RegisterLogCheats, &StandRegister<0xcafe60>);
    const shape::StandIn graphics(0xcb92e0, &tsconfig::RegisterGraphicsCheats, &StandRegister<0xcb92e0>);
    std::string logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeParser parser;
        gParser = &parser;
        (side == 0 ? ctx.Original<Fn>(0xcaf5f0) : &RegisterGameCheats)(Face(parser));
        logs[side] = gLog;
    }
    CompareLogs(ctx, "RegisterGameCheats", logs);
}

DIFF_TEST(StartupCheats_RegisterLogCheats, 0xcafe60)
{
    using Fn = void(__cdecl *)(RealParser *);
    const shape::StandIn prepare(0xcb0690, &appdebugger::PrepareCheatGlobal, &StandPrepareGlobal);
    const shape::StandIn commands(0xcaf620, &nGZCommandParser::cGZLogParser::RegisterCommands, &StandLogCommands);
    std::string logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeParser parser;
        gParser = &parser;
        (side == 0 ? ctx.Original<Fn>(0xcafe60) : &RegisterLogCheats)(Face(parser));
        logs[side] = gLog;
    }
    CompareLogs(ctx, "RegisterLogCheats", logs);
}

DIFF_TEST(StartupCheats_VSync, 0xcb92e0)
{
    using Fn = void(__cdecl *)(RealParser *);
    const shape::StandIn caps(0xcb9200, &tsconfig::RegisterDeviceCapFunctions, &StandDeviceCaps);
    const shape::StandIn flag(0x18af30, &nGZGraphic4::SetCurrentDeviceFlag, &StandDeviceFlag);
    constexpr char kUsage[] = "[on|off]";
    std::string logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeParser parser;
        FakeArguments arguments;
        gParser = &parser;
        difftest::AllocationCounter heap;
        (side == 0 ? ctx.Original<Fn>(0xcb92e0) : &tsconfig::RegisterGraphicsCheats)(Face(parser));
        Log("%lld blocks, %lld bytes", heap.Blocks(), heap.Bytes());
        heap.Stop();
        if (parser.registered.size() != 1) {
            ctx.Fail("side %d: %zu commands", side, parser.registered.size());
            return;
        }
        void *const command = parser.registered[0];
        Log("parser %x, count %x", vtpair::WordAt(command, 4), vtpair::WordAt(command, 8));
        CallSlot<uint32_t>(command, 1);
        CallSlot<void>(command, 3, Face(parser), static_cast<void *>(nullptr));
        Log("parser %d, slot 11 %d", vtpair::WordAt(command, 4) == uint32_t(uintptr_t(Face(parser))),
            IsParser(CallSlot<void *>(command, 11)));
        Log("name %s, checks %u, level %u", CallSlot<const char *>(command, 5), CallSlot<uint8_t>(command, 7),
            CallSlot<uint32_t>(command, 8));
        const char *const description = CallSlot<const char *>(command, 10);
        Log("described %d, help %d", std::strncmp(description, kUsage, sizeof kUsage - 1) == 0,
            CallSlot<const char *>(command, 6, 0u) == description);
        for (const char *word : {"on", "off", "maybe"}) {
            arguments.word = word;
            CallSlot<void>(command, 4, static_cast<cIArguments *>(&arguments));
        }
        for (const uint32_t id : {0u, 1u, 0xaada39c7u}) {
            void *out = nullptr;
            Log("id %x: %u %d", id, CallSlot<uint8_t>(command, 0, id, &out), out == command);
        }
        while (vtpair::WordAt(command, 8) > 1) CallSlot<uint32_t>(command, 2);
        difftest::FreeRecorder frees;
        const uint32_t left = CallSlot<uint32_t>(command, 2);
        frees.Stop();
        size_t size = 0;
        frees.SortedSizes(&size, 1);
        Log("released %u, %zu freed of %zu", left, frees.Count(), size);
        logs[side] = gLog;
    }
    CompareLogs(ctx, "vsync", logs);
}

DIFF_TEST(StartupCheats_RunStartupCheats, 0xcaef10)
{
    using Fn = void(__cdecl *)();
    const shape::StandIn text(0x1d0c00, &appinit::GetAppOptionText, &StandOptionText);
    const shape::StandIn run(0xcaee40, &RunCheatFile, &StandRunCheatFile);
    gPaths[0] = "C:\\a path that is too long for the string's own buffer\\globalStartup.cheat";
    gPaths[1] = "user.cheat";
    for (int given = 0; given < 4; ++given) {
        gPathGiven[0] = (given & 1) != 0;
        gPathGiven[1] = (given & 2) != 0;
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            (side == 0 ? ctx.Original<Fn>(0xcaef10) : &RunStartupCheats)();
            logs[side] = gLog;
        }
        CompareLogs(ctx, "RunStartupCheats", logs);
    }
}

DIFF_TEST(StartupCheats_RunCheatFile, 0xcaee40)
{
    using Fn = void(__cdecl *)(const cRZString &);
    svcfx::Globals globals;
    globals.Set(0x10c9378, &F(kFramework));
    const shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
    const shape::StandIn report(0x1bfb92, shape::OurVirtualBody<cRZStd>(&cRZStd::Report), &StandReport);
    const auto run = [&](int side, const char *path, const char *error) {
        gLog.clear();
        svcfx::ResetAll();
        FakeParser parser;
        parser.error = error;
        gParser = &parser;
        F(kFramework).Set(5, "ddp", 0, &GetSystemService);
        F(kCheats).Set(3, "", static_cast<const void *>(Face(parser)));
        const cRZString text(path);
        (side == 0 ? ctx.Original<Fn>(0xcaee40) : &RunCheatFile)(text);
        Log("references %d", F(kCheats).refs);
        return gLog;
    };
    for (const char *path : {"a.cheat", "C:\\a path that is too long for the string's own buffer\\a.cheat", ""}) {
        for (const char *error : {static_cast<const char *>(nullptr), "", "Unknown command"}) {
            for (const bool there : {false, true}) {
                gFileExists = there;
                const std::string logs[2] = {run(0, path, error), run(1, path, error)};
                CompareLogs(ctx, "RunCheatFile", logs);
                if ((logs[0].find("report ") != std::string::npos) != (there && error != nullptr))
                    ctx.Fail("the report: %s", logs[0].c_str());
            }
        }
    }
    gFileExists = true;
    ++ctx.cases;
    const std::string ours = run(1, "a.cheat", "100%s sure");
    if (ours.find("100%s sure\n") == std::string::npos) ctx.Fail("a text with a %%: %s", ours.c_str());
}
