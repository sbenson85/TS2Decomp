#include "ts/TSCheatCommon.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "app/ReportFinish.h" // cRZVersion
#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZExceptionBase.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZWildcard.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZStd.h"
#include "sg/cTSSGSystemHelpers.h"
#include "ts/CheatOptionSpec.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSConfigurationManagerCommands.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

using nGZCommandParser::cIArguments;
using nGZCommandParser::cIBaseParser;
using nGZCommandParser::cICommand;

void cStatelessCheat::SetContext(cIBaseParser *parser, void *state)
{
    gzcmd::cCommand::SetContext(parser, state);
    mState = state;
}

cCommandStub::cCommandStub(const char *name) : mName(name) {}

namespace {

constexpr char kSourceFile[] = "C:\\dev\\sims2remaster\\DL\\TSCommon\\TSCommon\\source\\TSCheatCommon.cpp";
constexpr uint32_t kReportMode = 8;
constexpr int32_t kReportLevel = 4;

// run <absolutePath>
class cRunCheat : public cStatelessCheat { // the game's vtable 0xeb5f54
public:
    void Execute(cIArguments *args) override // 4: 0xcaee10
    {
        if (args->Count() == 2) mParser->RunFile(args->Argument(1), 0);
    }
    const char *GetName() override { return "run"; } // 5: 0xcaf550
    const char *GetHelp(uint32_t) override           // 6: 0xcac890
    {
        // DEVIATION(prose): 0xcac890 our wording; the leading star, which hides the cheat from the help, is the game's
        return "*[absolutePath] Runs each line of the file as a cheat.";
    }
};

// help [<nameOrPattern>] [-all] [-html]
class cHelpCheat : public cStatelessCheat { // the game's vtable 0xeb5fd0
public:
    void Execute(cIArguments *args) override;            // 4: 0xcacc10
    const char *GetName() override { return "help"; }    // 5: 0xcaf390
    const char *GetHelp(uint32_t index) override;        // 6: 0xcac6b0
    bool ChecksSwitches() override { return true; }      // 7: 0x144910 (folded)

private:
    std::vector<cICommand *> FindCommands(const char *pattern);
};

// Whether a help text is kept from the list: it starts with a star.
bool IsHidden(cICommand *command)
{
    const char *const help = command->GetHelp(0);
    return help && *help == '*';
}

// 0xcac640
bool ComesBefore(cICommand *a, cICommand *b) { return _stricmp(a->GetName(), b->GetName()) < 0; }

// The parser's commands the help shows: those whose name matches `pattern` (every one when it is null).
std::vector<cICommand *> cHelpCheat::FindCommands(const char *pattern)
{
    std::vector<cICommand *> commands;
    const int32_t count = static_cast<int32_t>(mParser->CommandCount());
    for (int32_t i = 0; i < count; ++i) {
        auto *const command = static_cast<cICommand *>(mParser->CommandAt(i));
        if (pattern && !RZWildcard::MatchCase(command->GetName(), pattern, false)) continue;
        if (!IsHidden(command)) commands.push_back(command);
    }
    return commands;
}

void cHelpCheat::Execute(cIArguments *args)
{
    uint32_t patternCount;
    const char *const *const patterns = args->Positional(&patternCount, 0, 1);
    std::vector<cICommand *> commands = FindCommands(patternCount > 0 ? patterns[0] : nullptr);
    if (commands.empty()) return;

    // Which help text: 0 the short one, 1 the long one, 2 the long one as HTML.
    uint32_t helpIndex = args->TakeSwitch("all") ? 1 : 0;
    if (commands.size() == 1) helpIndex = 1;
    if (args->TakeSwitch("html")) helpIndex = 2;

    std::sort(commands.begin(), commands.end(), &ComesBefore);
    for (cICommand *const command : commands) {
        const char *const help = command->GetHelp(helpIndex);
        cRZStd(kReportMode, kSourceFile, 0xdf)
            .Report("TSCheatSystem", kReportLevel, "%-20s: %s\n", command->GetName(), help ? help : "no description");
    }
}

const char *cHelpCheat::GetHelp(uint32_t index)
{
    // DEVIATION(prose): 0xcac6b0 our wording of both texts
    switch (index) {
    case 0: return "[wildcard] [-all]  Lists the cheats.";
    case 1:
        return "help [<nameOrPattern:string>]\n   Lists all cheats, those a pattern matches, or the one named. Options:\n"
               "   -all\n      Show their long descriptions.";
    default: return nullptr;
    }
}

class cGameVersionCheat : public cStatelessCheat { // the game's vtable 0xeb6164
public:
    void Execute(cIArguments *) override; // 4: 0xcac930
    const char *GetName() override { return "gameVersion"; } // 5: 0xcaf380
    const char *GetHelp(uint32_t) override                   // 6: 0xcac6a0
    {
        // DEVIATION(prose): 0xcac6a0 our wording; the leading star, which hides the cheat from the help, is the game's
        return "*Shows which version of the game this is.";
    }
};

void cGameVersionCheat::Execute(cIArguments *)
{
    appbase::cRZVersion version;
    cRZString debugVersion;
    cRZString fileVersion;
    cRZString description;
    version.GetDebugVersion(&debugVersion);
    version.GetFileVersion(&fileVersion);
    version.GetDescription(&description);
    const cRZString configuration("ReleaseSRT");
    cRZStd(kReportMode, kSourceFile, 0xfd)
        .Report("GameVersion", kReportLevel, "%s v%s [%s Configuration %s]\n", description.ToChar(), fileVersion.ToChar(),
                configuration.ToChar(), debugVersion.ToChar());
}

// ---- the cheats this build leaves out ----
//
// Each is made only for its name, which a cCommandStub then registers. What they did (their Execute, slot 4) is still in
// the game, but nothing can run it, so it is not written here.

class cAssertResponseCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "assertResponse"; } // 0xcaf360
};
class cPITextCvt : public cStatelessCheat {
public:
    const char *GetName() override { return "PITextCvt"; } // 0xcaf480
};
class cMetricsResetCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "metricsReset"; } // 0xcaf470
};
class cMetricsReportCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "metricsReport"; } // 0xcaf450
};
class cMetricsReportHtmlCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "metricsReportHtml"; } // 0xcaf460
};
class cPerfWinCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfWin"; } // 0xcaf540
};
class cPerfLogCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfLog"; } // 0xcaf4a0
};
class cPerfLogPeaksCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfLogPeaks"; } // 0xcaf4c0
};
class cPerfLogStatsCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfLogStats"; } // 0xcaf4d0
};
class cPerfCollectCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfCollect"; } // 0xcaf490
};
class cPerfResetCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfReset"; } // 0xcaf4e0
};
class cPerfScopeAutoDisableCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfScopeAutoDisable"; } // 0xcaf4f0
};
class cPerfLogLongFramesCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfLogLongFrames"; } // 0xcaf4b0
};
class cPerfScopeDisableCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfScopeDisable"; } // 0xcaf500
};
class cPerfScopeEnableCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfScopeEnable"; } // 0xcaf510
};
class cPerfScopeVTuneDisableCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfScopeVTuneDisable"; } // 0xcaf520
};
class cPerfScopeVTuneEnableCheat : public cStatelessCheat {
public:
    const char *GetName() override { return "perfScopeVTuneEnable"; } // 0xcaf530
};

// A test of CheatOptionSpec, with an option of every kind (0xf8 bytes, the game's vtable 0xeb69a4).
class cArgSpecTestCheat : public cStatelessCheat {
public:
    cArgSpecTestCheat(); // inlined in 0xcaf930

    void Execute(cIArguments *args) override // 4: 0xcac8a0
    {
        mRates.clear();
        mSpec.Parse(args, mParser);
    }
    const char *GetName() override { return "argSpecTest"; }                                    // 5: 0xcaf350
    const char *GetHelp(uint32_t index) override { return mSpec.Help(GetName(), index); }       // 6: 0xcac660

private:
    std::string mName = "name";       // +0x10
    const char *mDestination = "dst"; // +0x28
    // UNKNOWN: a flag no option sets (0xcaf930 clears it).
    bool mUnidentified2c = false;     // +0x2c
    int32_t mSize = 100;              // +0x30
    double mGamma = 0.0;              // +0x38
    float mLatitude = 0.0f;           // +0x40
    float mLongitude = 0.0f;          // +0x44
    int32_t mDay = 0;                 // +0x48
    std::vector<int32_t> mRates;      // +0x4c
    std::vector<const char *> mNames; // +0x58
    int32_t mColour = 3;              // +0x64
    CheatOptionSpec mSpec{true};      // +0x68
};
static_assert(sizeof(cArgSpecTestCheat) == 0xf8, "cArgSpecTestCheat size");

cArgSpecTestCheat::cArgSpecTestCheat()
{
    static const NameValueEntry kColours[] = {{"red", 0}, {"green", 1}, {"blue", 2}, {nullptr, 0}};
    // Where each value goes, and for a ^ the bit that tells it was given.
    mSpec.Define("Brief description",
                 "<name:string> [<dst:cstr>^]", &mName, &mDestination, 0, "Full description",
                 ":colourType", kColours,
                 "-size^ %d", 1, &mSize, "Set image/window size",
                 "-gamma <gamma:double>^", &mGamma, 2, "Set gamma correction (default: 1.0)",
                 "-latlong <latitude:float> <long:float> [<int>^ [<int>^ <int>]]", &mLatitude, &mLongitude, nullptr, 3,
                 nullptr, 4, nullptr, "Set latitude and longitude",
                 "-day <day:int>", &mDay, "Set julian day [1..365]",
                 "-rate <rate:int> ...\t", &mRates, "Set rate curve",
                 "-rate2 <rates:int[]>", &mRates, "Set rate curve 2",
                 "-names <day:cstring> ...", &mNames, "List names",
                 "-colour <clr:colourType>", &mColour, "Set colour",
                 nullptr);
}

// Registers a stub under the name of the cheat it stands in for.
template <class Cheat> void RegisterStub(cIBaseParser *parser)
{
    parser->RegisterCommand(new cCommandStub(Cheat().GetName()));
}

} // namespace

__declspec(noinline) void __cdecl RegisterCommonCheats(cIBaseParser *parser)
{
    parser->RegisterCommand(new cRunCheat);
    parser->RegisterCommand(new cHelpCheat);
    parser->RegisterCommand(new cGameVersionCheat);
    RegisterStub<cAssertResponseCheat>(parser);
    RegisterStub<cArgSpecTestCheat>(parser);
    RegisterStub<cPITextCvt>(parser);
}

__declspec(noinline) void __cdecl RegisterMetricsCheats(cIBaseParser *parser)
{
    RegisterStub<cMetricsResetCheat>(parser);
    RegisterStub<cMetricsReportCheat>(parser);
    RegisterStub<cMetricsReportHtmlCheat>(parser);
    RegisterStub<cPerfWinCheat>(parser);
    RegisterStub<cPerfLogCheat>(parser);
    RegisterStub<cPerfLogPeaksCheat>(parser);
    RegisterStub<cPerfLogStatsCheat>(parser);
    RegisterStub<cPerfCollectCheat>(parser);
    RegisterStub<cPerfResetCheat>(parser);
    RegisterStub<cPerfScopeAutoDisableCheat>(parser);
    RegisterStub<cPerfLogLongFramesCheat>(parser);
    RegisterStub<cPerfScopeDisableCheat>(parser);
    RegisterStub<cPerfScopeEnableCheat>(parser);
    RegisterStub<cPerfScopeVTuneDisableCheat>(parser);
    RegisterStub<cPerfScopeVTuneEnableCheat>(parser);
}

__declspec(noinline) void __cdecl RegisterLogCheats(cIBaseParser *parser)
{
    appdebugger::PrepareCheatGlobal();
    appdebugger::CheatGlobal().RegisterCommands(parser);
}

__declspec(noinline) void __cdecl RegisterGameCheats(cIBaseParser *parser)
{
    RegisterCommonCheats(parser);
    RegisterMetricsCheats(parser);
    nTSSG::RegisterMaterialSettingsProperties(parser);
    RegisterLogCheats(parser);
    tsconfig::RegisterGraphicsCheats(parser);
}

// ---- the cheat files run at start-up ----

__declspec(noinline) void __cdecl RunCheatFile(const cRZString &path)
{
    constexpr int32_t kErrorLevel = 2;

    if (!cRZFile::PathExists(path)) return;
    cRZAutoRefCount<cITSCheatSystem> cheats;
    QueryServiceInto<cITSCheatSystem::kClsid, cITSCheatSystem::kIid>(cheats.AsPPVoid());
    try {
        cheats->GetParser()->RunFile(path.ToChar(), 0);
    } catch (const cIGZExceptionBase &error) {
        // DEVIATION(ub-fix): 0xcaee40 passes the error's text as the format.
        cRZStd(kReportMode, kSourceFile, 0x3f2).Report("TSCheatSystem", kErrorLevel, "%s", error.GetText());
    }
}

__declspec(noinline) void __cdecl RunStartupCheats()
{
    // The game's globalStartup.cheat, then the user's userStartup.cheat.
    for (const uint32_t option : {0x8bd04049u, 0x4bd040bcu}) {
        cRZString path;
        appinit::GetAppOptionText(option, &path, 1, 0, -1);
        RunCheatFile(path);
    }
}
