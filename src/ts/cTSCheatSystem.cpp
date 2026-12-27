#include "ts/cTSCheatSystem.h"

#include "gz/cICommand.h"
#include "gz/cIGZExceptionBase.h"
#include "rz/StringKeyParser.h" // rzstring::LowerCase
#include "rz/cRZStd.h"
#include "rz/cRZString.h"

using nGZCommandParser::cBaseParser;
using nGZCommandParser::cIBaseParser;
using nGZCommandParser::cICommand;

#pragma comment(linker, "/alternatename:_AN_cTSCheatSystem_Constructor=??0cTSCheatSystem@@QAE@XZ")

namespace {

constexpr char kSourceFile[] = "C:\\dev\\sims2remaster\\DL\\TSCommon\\TSCommon\\source\\TSCheatSystem.cpp";
constexpr uint32_t kReportMode = 8;
constexpr int32_t kErrorLevel = 2;

} // namespace

// 0xcbdfd0; the destructor 0xcbe0d0 has only the bases to destroy.
cTSCheatSystem::cTSCheatSystem() : rz::cRZSystemService(kClsid, kPriority) {}
cTSCheatSystem::~cTSCheatSystem() = default;

cIGZSystemService *__cdecl cTSCheatSystem::Create() { return new cTSCheatSystem; }

bool cTSCheatSystem::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIid) return rz::cRZSystemService::QueryInterface(iid, out);
    *out = static_cast<cITSCheatSystem *>(this);
    AddRef();
    return true;
}

uint32_t cTSCheatSystem::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSCheatSystem::Release() { return rz::cRZSystemService::Release(); }

bool cTSCheatSystem::Init() { return cBaseParser::Initialise(false); }
bool cTSCheatSystem::Shutdown() { return cBaseParser::Shutdown(); }

void cTSCheatSystem::RunLine(const char *text)
{
    cRZString line(text);
    uint32_t underscore = line.Find("_", 0, true);
    // ORIGINAL-BUG: where the first word ends is not looked up again as it gets shorter, so an argument that starts with
    // an underscore can lose it too: "a_b_c _d" runs as "abc d" (0xcbe590).
    const uint32_t wordEnd = line.Find(" ", 0, true);
    while (underscore != UINT32_MAX && underscore < wordEnd) {
        line.Replace(underscore, "", 1);
        underscore = line.Find("_", 0, true);
    }
    cBaseParser::RunLine(line.ToChar());
}

cIBaseParser *cTSCheatSystem::GetParser() { return this; }
void cTSCheatSystem::AddCommand(cICommand *command) { RegisterCommand(command); }
bool cTSCheatSystem::RemoveCommandNamed(const char *name) { return UnregisterCommand(name); }
bool cTSCheatSystem::RemoveCommand(cICommand *command) { return UnregisterCommandObject(command); }

bool cTSCheatSystem::ExecuteCommand(const char *line)
{
    try {
        RunLine(line);
    } catch (const cIGZExceptionBase &error) {
        cRZStd(kReportMode, kSourceFile, 0x44)
            .Report("TSCheatSystem", kErrorLevel, "ERROR IN CHEAT: %s\n with command %s\n", error.GetText(), line);
        return false;
    }
    return true;
}

bool cTSCheatSystem::GetMatchingCommands(const char *prefix, nGZCommandParser::NameVector *matches)
{
    if (!matches) return false;
    cRZString wanted(prefix);
    cRZString name;
    rzstring::LowerCase(wanted);
    const int32_t count = CommandCount();
    for (int32_t i = 0; i < count; ++i) {
        auto *const command = static_cast<cICommand *>(CommandAt(i));
        name = command->GetName();
        const char *const help = command->GetHelp(0);
        if (help && *help == '*') continue; // a leading star hides the cheat
        rzstring::LowerCase(name);
        if (name.StartsWith(wanted.ToChar(), wanted.Strlen(), true)) matches->push_back(command->GetName());
    }
    return true;
}
