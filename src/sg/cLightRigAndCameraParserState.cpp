// nTSSG::cLightRigAndCameraParserState and its commands (lane 261109d). See cLightRigAndCameraParserState.h.
#include "sg/cLightRigAndCameraParserState.h"

#include "gz/cArguments.h"
#include "gz/cBaseParser.h"
#include "sg/cLightRigManager.h"

#include <cstring>
#include <utility>

namespace cp = nGZCommandParser;

// The compiler's constructor and destructor, and AddRig, for the hook table (a member pointer of a class with virtual bases
// carries no plain address).
#pragma comment(linker, "/alternatename:_AN_cLightRigAndCameraParserState_Constructor=??0cLightRigAndCameraParserState@nTSSG@@QAE@PAVcLightRigManager@1@@Z")
#pragma comment(linker, "/alternatename:_AN_cLightRigAndCameraParserState_Destructor=??1cLightRigAndCameraParserState@nTSSG@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cLightRigAndCameraParserState_AddRig=?AddRig@cLightRigAndCameraParserState@nTSSG@@QAE_NXZ")

namespace nTSSG {

namespace {

// The commands' errors.
constexpr char kWrongCount[] = "Wrong number of arguments";
constexpr char kNameSet[] = "Lightrig name already set";
constexpr char kAddFailed[] = "Failed to add light rig";
constexpr char kNoName[] = "No lightrig name";

void Assign(std::string &to, const char *text) { to.assign(text, std::strlen(text)); }

} // namespace

// ---- the state -------------------------------------------------------------------------------------------------------

cLightRigAndCameraParserState::cLightRigAndCameraParserState(cLightRigManager *manager) : mManager(manager) {}

cLightRigAndCameraParserState::~cLightRigAndCameraParserState() = default;

bool cLightRigAndCameraParserState::Initialise(uint8_t caseSensitive)
{
    cBaseParser::Initialise(caseSensitive); // the result is not looked at
    SetVersionRange(1, 1);
    // ORIGINAL-BUG: a command that RegisterCommand throws on (the table cannot grow) is leaked, as in the original.
    RegisterCommand(new cLightRigCommand);
    RegisterCommand(new cLightRigResNameCommand);
    RegisterCommand(new cRootTagCommand);
    RegisterCommand(new cAnimNameCommand);
    RegisterCommand(new cAutoRigCommand);
    return true;
}

void cLightRigAndCameraParserState::ResetBlocks()
{
    cBaseParser::ResetBlocks();
    mRigName.clear();
    mResourceName.clear();
    mRootTag.clear();
    mAnimations.clear();
    mAutoRig = false;
    mAutoRigName.clear();
}

bool cLightRigAndCameraParserState::AddRig()
{
    LightRig &rig = mManager->mRigs[mRigName];
    rig.mResourceName.value.mString = mResourceName;
    rig.mRootTag.value.mString = mRootTag;
    rig.mAnimations = mAnimations;
    rig.mLoaded = false;
    rig.mRootMissing = false;
    rig.mAutoRig = mAutoRig;
    rig.mAutoRigName.value.mString = mAutoRigName;
    return true;
}

// ---- the commands --------------------------------------------------------------------------------------------------------

void cLightRigCommand::Execute(cp::cIArguments *args)
{
    if (args->Count() != 2) throw cp::cError(kWrongCount);
    cLightRigAndCameraParserState *const state = State();
    if (state->mRigName.size() != 0) throw cp::cError(kNameSet);
    state->PushOpenBlock(this);
    State()->PushNamespace(args->Argument(1));
    Assign(State()->mRigName, args->Argument(1));
    State()->mResourceName.clear();
    State()->mRootTag.clear();
    State()->mAnimations.clear();
    State()->mAutoRig = false;
    State()->mAutoRigName.clear();
}

const char *cLightRigCommand::GetName() { return "lightrig"; }

void cLightRigCommand::EndBlock()
{
    State()->PopNamespace();
    const bool added = State()->mRigName.size() != 0 ? State()->AddRig() : false;
    State()->mRigName.clear();
    if (!added) throw cp::cError(kAddFailed);
}

void cLightRigResNameCommand::Execute(cp::cIArguments *args)
{
    if (args->Count() != 2) throw cp::cError(kWrongCount);
    if (State()->mRigName.size() == 0) throw cp::cError(kNoName);
    Assign(State()->mResourceName, args->Argument(1));
}

const char *cLightRigResNameCommand::GetName() { return "resource"; }

void cRootTagCommand::Execute(cp::cIArguments *args)
{
    if (args->Count() != 2) throw cp::cError(kWrongCount);
    if (State()->mRigName.size() == 0) throw cp::cError(kNoName);
    Assign(State()->mRootTag, args->Argument(1));
}

const char *cRootTagCommand::GetName() { return "root"; }

void cAnimNameCommand::Execute(cp::cIArguments *args)
{
    if (args->Count() != 3) throw cp::cError(kWrongCount);
    if (State()->mRigName.size() == 0) throw cp::cError(kNoName);
    std::string key(args->Argument(1));
    std::string &name = State()->mAnimations[std::move(key)]; // the key moved into a new node (kept, and freed after, when found)
    Assign(name, args->Argument(2));
}

const char *cAnimNameCommand::GetName() { return "anim"; }

void cAutoRigCommand::Execute(cp::cIArguments *args)
{
    if (State()->mRigName.size() == 0) throw cp::cError(kNoName);
    uint32_t count;
    const char *const *const argv = args->Positional(&count, 0, 1);
    State()->mAutoRig = true;
    if (count == 1) Assign(State()->mAutoRigName, argv[0]);
}

const char *cAutoRigCommand::GetName() { return "autoRig"; }

} // namespace nTSSG
