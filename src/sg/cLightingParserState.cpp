// cTSLightingParserState and nTSSG::cLightingParserState (lanes 261110v, 261110y, 261202a; scenegraph LG3g, LG7f). See
// sg/cLightingParserState.h.
#include "sg/cLightingParserState.h"

#include "app/AppInit.h"
#include "gz/cArguments.h"
#include "sg/LightAttributeCommands.h"
#include "sg/cLightSettings.h"

#include <cstring>
#include <new>

namespace cp = nGZCommandParser;

// The compiler's constructor and destructor of cTSLightingParserState, for the hook tables (a member pointer of a class
// with virtual bases carries no plain address).
#pragma comment(linker, "/alternatename:_AN_cTSLightingParserState_Constructor=??0cTSLightingParserState@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSLightingParserState_Destructor=??1cTSLightingParserState@@UAE@XZ")

// ---- the room settings entries ---------------------------------------------------------------------------------------

LightingSettingsEntry *LightingSettingsEntry::CopyConstruct(const LightingSettingsEntry &other)
{
    return ::new (this) LightingSettingsEntry(other);
}

// ---- cTSLightingParserState ------------------------------------------------------------------------------------------

cTSLightingParserState::cTSLightingParserState() = default;

cTSLightingParserState::~cTSLightingParserState() = default;

bool cTSLightingParserState::FindState(const char *name, LightingState *out, uint32_t *index)
{
    const uint32_t count = static_cast<uint32_t>(mStates.size());
    for (uint32_t i = 0; i < count; ++i) {
        const std::string &stateName = mStates[i].mName.mString;
        const size_t length = std::strlen(name);
        if (length == stateName.size() && std::memcmp(name, stateName.data(), length) == 0) {
            *out = mStates[i];
            *index = i;
            return true;
        }
    }
    return false;
}

bool cTSLightingParserState::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIID) return cBaseParser::QueryInterface(iid, out);
    *out = this;
    AddRef();
    return true;
}

bool cTSLightingParserState::Initialise(uint8_t caseSensitive)
{
    cBaseParser::Initialise(caseSensitive); // the result is not looked at
    SetVersionRange(4, 10);
    // ORIGINAL-BUG: 0xb3eea0 a command that RegisterCommand throws on (the table cannot grow) is leaked, as here.
    RegisterCommand(new cLightingStateCommand);
    RegisterCommand(new nTSSG::cTimeOfDayCommand);
    return true;
}

bool cTSLightingParserState::Shutdown() { return cBaseParser::Shutdown(); }

void cTSLightingParserState::Reset()
{
    cBaseParser::Reset();
    mStates.clear();
    mRoomSettings.clear();
    mTimesOfDay.clear();
    const LightingSettingsEntry defaults;
    mRoomSettings.push_back(defaults);
}

void cTSLightingParserState::ResetBlocks() { cBaseParser::ResetBlocks(); }

namespace nTSSG {

// ---- the timeOfDay command -------------------------------------------------------------------------------------------

void cTimeOfDayCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const argv = args->Positional(&count, 2, 3);
    LightingTimeOfDay entry;
    entry.mName.assign(argv[0], std::strlen(argv[0]));
    entry.mTime = mParser->EvalFloat(argv[1]);
    entry.mValue = count == 3 ? mParser->EvalFloat(argv[2]) : 0.0f;
    State()->mTimesOfDay.push_back(entry);
}

const char *cTimeOfDayCommand::GetName() { return "timeOfDay"; }
const char *cTimeOfDayCommand::GetHelp(uint32_t) { return "timeOfDay <state:string> <time:float> [<transitionTime:float>]"; }

// ---- nTSSG::cLightingParserState -------------------------------------------------------------------------------------

cLightingParserState::cLightingParserState() = default;
cLightingParserState::~cLightingParserState() noexcept = default;

bool cLightingParserState::Initialise(uint8_t caseSensitive)
{
    if (!cTSLightingParserState::Initialise(caseSensitive)) return false;
    mSettings.Assign(new cLightSettings());
    mSettings->Init();
    // ORIGINAL-BUG: 0x2da270 a command that RegisterCommand throws on (the table cannot grow) is leaked, as here.
    RegisterCommand(new cLightAttribOverrideCommand);
    RegisterCommand(new cLightAttributesCommand);
    return true;
}

bool cLightingParserState::Shutdown()
{
    if (mSettings) mSettings->Shutdown();
    mSettings.Assign(nullptr);
    return cBaseParser::Shutdown();
}

void cLightingParserState::RestartViaReset()
{
    cBaseParser::RestartViaReset();
    RunAppLightingOption(this);
}

void cLightingParserState::RunAppLightingOption(cp::cIBaseParser *parser)
{
    cRZString text;
    if (appinit::GetAppOptionText(0x2bcfce83, &text, 1, 0, -1)) parser->RunExpandedText("USER_DATA", text.mString.c_str());
}

void cLightingParserState::Reset()
{
    cTSLightingParserState::Reset();
    if (mSettings) mSettings->Clear();
}

} // namespace nTSSG
