// cTSCameraParserState and its commands (lane 261125j). See src/sg/cTSCameraParserState.h.
#include "sg/cTSCameraParserState.h"

#include "game/vtable.h"
#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/MaterialCommands.h" // ParserFace
#include "rz/Singleton_20ddfb.h" // ScopedRef, RZFramework
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "sg/cITSCameraControllerManager.h"
#include "ts/cTSCommonSystem.h"

#include <cstring>
#include <new>
#include <string>

namespace cp = nGZCommandParser;
using cp::cArguments;
using nGZSceneGraph::ParserFace;

namespace {

// The common system service (cITSCommonSystem), where Shutdown finds the camera controller manager.
constexpr uint32_t kCommonSystemService = 0x8af76dc8, kIidCommonSystem = 0x4af76d8c;
// The controllers ApplyDefinitions makes are asked for as cITSCameraGenericController.
constexpr uint32_t kIidGenericController = 0xcaf06982;

// The texts the commands throw.
constexpr char kWrongCount[] = "Wrong number of arguments";
constexpr char kUnknownType[] = "Unknown camera type";
constexpr char kMissingType[] = "Missing or invalid camera type specification";
constexpr char kZoomIndex[] = "Default zoom index is higher than the number of zoom indices";
constexpr char kFovCount[] = "Must have the same number of fovs as distances";
constexpr char kNearClipCount[] = "Must have the same number of near clips as distances";
constexpr char kFarClipCount[] = "Must have the same number of far clips as distances";
constexpr char kMinPitchCount[] = "Must have the same number of min pitches as distances";
constexpr char kMaxPitchCount[] = "Must have the same number of max pitches as distances";
constexpr char kOrientationIndex[] = "default orientation is not in the list of orientations";

constexpr float kDegreesToRadians = 0.017453292f;

// Each item of the quoted list `text` (split as a command line of its own) evaluated as a float and appended to `out`,
// after checking there are as many as `distances` holds (when it holds any).
void AppendList(cTSCameraFloatVector &out, const char *text, const cTSCameraFloatVector &distances, const char *countError,
                ParserFace parser)
{
    cArguments list;
    list.Parse(text, 0, 1);
    if (!distances.empty() && list.Count() != static_cast<int32_t>(distances.size())) throw cp::cError(countError);
    for (uint32_t i = 0; static_cast<int32_t>(i) < list.Count(); ++i) out.push_back(parser.EvalFloat(list.Argument(i)));
}

} // namespace

// ---- the state -------------------------------------------------------------------------------------------------------

cTSCameraParserState::cTSCameraParserState() : cState(kTypeId) {}

cIGZUnknown *__cdecl cTSCameraParserState::Create()
{
    cTSCameraParserState *const state = new (std::nothrow) cTSCameraParserState();
    return state ? static_cast<cITSCameraParserState *>(state) : nullptr;
}

bool cTSCameraParserState::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cITSCameraParserState::kIid) return cRZUnknown::QueryInterface(iid, out);
    cITSCameraParserState *const face = this;
    *out = face;
    face->AddRef();
    return true;
}

uint32_t cTSCameraParserState::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cTSCameraParserState::Release() { return cRZUnknown::Release(); }

void cTSCameraParserState::CreateDefaultController(void **out)
{
    GZCOM()->GetClassObject(kDefaultControllerClass, kDefaultControllerIid, out);
}

bool cTSCameraParserState::Init()
{
    RegisterCameraType("SmoothSims1", kDefaultControllerClass);
    RegisterCameraType("Neighborhood", kDefaultControllerClass);
    RegisterCameraType("Live", kDefaultControllerClass);
    RegisterCameraType("Build", kDefaultControllerClass);
    RegisterCameraType("Mouse", 0x8af06940);
    RegisterCameraType("Maya", 0xaafc73d2);
    RegisterCameraType("Animated", 0xcd374e0f);
    return true;
}

bool cTSCameraParserState::Shutdown()
{
    ScopedRef common{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kCommonSystemService, kIidCommonSystem, &common.mObject);
    // ORIGINAL-BUG: 0xb4541d uses the common system without a null check.
    auto *const manager = reinterpret_cast<cITSCameraControllerManager *>(
        static_cast<cITSCommonSystem *>(common.mObject)->GetCameraControllerManager());
    common.ReleaseObject();
    if (!manager) return true;
    for (uint32_t i = 0; static_cast<int32_t>(i) < static_cast<int32_t>(manager->GetControllerCount()); ++i) {
        cITSCameraGenericController *const controller = manager->GetController(i);
        if (!controller) continue;
        controller->AddRef();
        controller->Shutdown();
        controller->Release();
    }
    return true;
}

void cTSCameraParserState::ClearDefinitions() { mDefs.clear(); }

void cTSCameraParserState::ApplyDefinitions(cITSCameraControllerManager *manager)
{
    const int32_t count = static_cast<int32_t>(mDefs.size());
    for (int32_t i = 0; i < count; ++i) {
        Def &def = mDefs[i];
        cITSCameraGenericController *controller = nullptr;
        const int32_t index = manager->FindController(def.mName.Face()->ToChar());
        if (index < 0) {
            void *made = nullptr;
            GZCOM()->GetClassObject(def.mClassId, kIidGenericController, &made);
            controller = static_cast<cITSCameraGenericController *>(made); // the director's reference
            if (controller) {
                controller->Init();
                controller->SetName(def.mName.Face()->ToChar());
                manager->AddController(controller);
            }
        } else {
            controller = manager->GetController(static_cast<uint32_t>(index));
            if (controller) controller->AddRef();
        }
        if (!controller) continue;
        controller->CopyParams(&def);
        controller->Update(0, nullptr);
        controller->Release();
    }
}

void cTSCameraParserState::RegisterCameraType(const char *name, uint32_t classId)
{
    for (size_t i = 0; i < mTypes.size(); ++i) {
        if (mTypes[i].mName.value.mString == std::string(name)) {
            mTypes[i].mClassId = classId;
            return;
        }
    }
    mTypes.push_back(Type{nGZCommandParser::FileString(std::string(name)), classId});
}

void cTSCameraParserState::RegisterCommands(nGZCommandParser::cIBaseParser *parser)
{
    parser->SetContextState(static_cast<cp::cState *>(this));
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cDefCameraCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cOrientationCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cZoomCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cFOVCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cClipCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cPitchCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cSmoothingCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cSlopeCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cWheelCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cConstrainCommand());
    parser->RegisterCommand(new (std::nothrow) nTSCameraParser::cSetParamCommand());
}

const cTSCameraParserState::Type *cTSCameraParserState::FindType(const char *name) const
{
    const size_t length = std::strlen(name);
    for (const Type &type : mTypes) {
        const std::string &text = type.mName.value.mString;
        if (text.size() == length && std::memcmp(text.data(), name, length) == 0) return &type;
    }
    return nullptr;
}

// ---- nTSSG::cCameraParserState ---------------------------------------------------------------------------------------

namespace nTSSG {

cIGZUnknown *__cdecl cCameraParserState::Create()
{
    cCameraParserState *const state = new (std::nothrow) cCameraParserState();
    return state ? static_cast<cITSCameraParserState *>(state) : nullptr;
}

bool cCameraParserState::Init()
{
    if (!cTSCameraParserState::Init()) return false;
    RegisterCameraType("Live", 0x6bf32563);
    RegisterCameraType("Neighborhood", 0xab12b1c0);
    RegisterCameraType("First", 0x4ca13936);
    RegisterCameraType("CameraMan", 0x2ca27124);
    RegisterCameraType("CreateASim", 0xacb755e0);
    RegisterCameraType("Build", 0xccecb6cc);
    return true;
}

} // namespace nTSSG

// ---- the commands ----------------------------------------------------------------------------------------------------

namespace nTSCameraParser {

namespace {
// The state a command was given (its cState is 8 bytes in), or null.
cTSCameraParserState *StateOf(void *state)
{
    return state ? static_cast<cTSCameraParserState *>(static_cast<cp::cState *>(state)) : nullptr;
}
} // namespace

void cDefCameraCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    gzcmd::cBlockCommand::SetContext(parser, state);
    mState = StateOf(state);
    AddCommand(new (std::nothrow) cTypeCommand());
}

void cDefCameraCommand::Execute(cp::cIArguments *args)
{
    uint32_t count = 0;
    const char *const *const argv = args->Positional(&count, 1, 2);
    // ORIGINAL-BUG: 0xb442f0 leaves the new definition's default zoom index (+0x6c) and +0x7c..+0x8c (default orientation,
    // the smoothing counts, slope, wheel) as its stack had them; ours are zero (tests: CameraParser_DefUninitialised).
    cTSCameraParserState::Def def;
    def.mName.value.mString.assign(argv[0]);
    cTSCameraParserState *const state = State();
    if (static_cast<int32_t>(count) < 2) {
        ParserFace(ParserFace::Direct{}, mParser).PushOpenBlock(this); // `type` names the class before `end`
    } else {
        const cTSCameraParserState::Type *const type = state->FindType(argv[1]);
        if (!type || type->mClassId == 0) throw cp::cError(kUnknownType);
        def.mClassId = type->mClassId;
    }
    state->mDefs.push_back(def);
}

const char *cDefCameraCommand::GetName() { return "camera"; }

void cDefCameraCommand::EndBlock()
{
    cTSCameraParserState *const state = State();
    if (state->mDefs.back().mClassId != 0) return;
    state->mDefs.pop_back();
    throw cp::cError(kMissingType);
}

void cCameraCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    gzcmd::cCommand::SetContext(parser, state);
    mState = StateOf(state);
}

void cTypeCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    const char *const *const argv = args->PositionalExactly(1);
    const cTSCameraParserState::Type *const type = State()->FindType(argv[0]);
    def.mClassId = type ? type->mClassId : 0;
}
const char *cTypeCommand::GetName() { return "type"; }

void cZoomCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    uint32_t count = 0;
    const char *const *const argv = args->Positional(&count, 2, 7);
    ParserFace parser(ParserFace::Direct{}, mParser);
    const uint32_t index = parser.EvalUint(argv[0]);
    cArguments list;
    list.Parse(argv[1], 0, 1);
    const uint32_t levels = static_cast<uint32_t>(list.Count());
    if (index >= levels) throw cp::cError(kZoomIndex);
    def.mZoomIndex = static_cast<int32_t>(index);
    for (uint32_t i = 0; i < levels; ++i) def.mDistances.push_back(parser.EvalFloat(list.Argument(i)));
}
const char *cZoomCommand::GetName() { return "zoom"; }

void cFOVCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    const char *const *const argv = args->PositionalExactly(1);
    ParserFace parser(ParserFace::Direct{}, mParser);
    cArguments list;
    list.Parse(argv[0], 0, 1);
    if (!def.mDistances.empty() && list.Count() != static_cast<int32_t>(def.mDistances.size()))
        throw cp::cError(kFovCount);
    for (uint32_t i = 0; static_cast<int32_t>(i) < list.Count(); ++i)
        def.mFovs.push_back(parser.EvalFloat(list.Argument(i)) * kDegreesToRadians);
}
const char *cFOVCommand::GetName() { return "fov"; }

void cClipCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    const char *const *const argv = args->PositionalExactly(2);
    const ParserFace parser(ParserFace::Direct{}, mParser);
    AppendList(def.mNearClips, argv[0], def.mDistances, kNearClipCount, parser);
    AppendList(def.mFarClips, argv[1], def.mDistances, kFarClipCount, parser);
}
const char *cClipCommand::GetName() { return "clip"; }

void cPitchCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    const char *const *const argv = args->PositionalExactly(2);
    const ParserFace parser(ParserFace::Direct{}, mParser);
    AppendList(def.mMinPitches, argv[0], def.mDistances, kMinPitchCount, parser);
    AppendList(def.mMaxPitches, argv[1], def.mDistances, kMaxPitchCount, parser);
}
const char *cPitchCommand::GetName() { return "pitch"; }

void cOrientationCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    if (args->Count() != 3) throw cp::cError(kWrongCount);
    ParserFace parser(ParserFace::Direct{}, mParser);
    cArguments list;
    list.Parse(args->Argument(2), 0, 1);
    const uint32_t headings = static_cast<uint32_t>(list.Count());
    const uint32_t index = parser.EvalUint(args->Argument(1));
    if (index >= headings) throw cp::cError(kOrientationIndex);
    def.mOrientationIndex = static_cast<int32_t>(index);
    for (uint32_t i = 0; i < headings; ++i)
        def.mOrientations.push_back(parser.EvalFloat(list.Argument(i)) * kDegreesToRadians);
}
const char *cOrientationCommand::GetName() { return "orientation"; }

void cSmoothingCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    if (args->Count() != 3) throw cp::cError(kWrongCount);
    ParserFace parser(ParserFace::Direct{}, mParser);
    def.mSmoothing = static_cast<int32_t>(parser.EvalUint(args->Argument(1)));
    def.mMoveSmoothing = static_cast<int32_t>(parser.EvalUint(args->Argument(2)));
}
const char *cSmoothingCommand::GetName() { return "smoothing"; }

void cSlopeCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    if (args->Count() != 2) throw cp::cError(kWrongCount);
    def.mSlope = ParserFace(ParserFace::Direct{}, mParser).EvalFloat(args->Argument(1));
}
const char *cSlopeCommand::GetName() { return "slope"; }

void cWheelCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    if (args->Count() != 2) throw cp::cError(kWrongCount);
    def.mWheel = ParserFace(ParserFace::Direct{}, mParser).EvalFloat(args->Argument(1));
}
const char *cWheelCommand::GetName() { return "wheel"; }

void cConstrainCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    if (args->Count() != 5) throw cp::cError(kWrongCount);
    ParserFace parser(ParserFace::Direct{}, mParser);
    def.mConstrain.resize(4);
    for (uint32_t i = 0; i < 4; ++i) def.mConstrain[i] = parser.EvalFloat(args->Argument(i + 1));
}
const char *cConstrainCommand::GetName() { return "constrain"; }

void cSetParamCommand::Execute(cp::cIArguments *args)
{
    cTSCameraParserState::Def &def = State()->Current();
    const char *const *const argv = args->PositionalExactly(2);
    const uint32_t key = StringKeyParser::Crc32(argv[0], 1);
    const float value = ParserFace(ParserFace::Direct{}, mParser).EvalFloat(argv[1]);
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    def.mParams[key] = bits;
}
const char *cSetParamCommand::GetName() { return "setparam"; }

} // namespace nTSCameraParser

void __fastcall cTSCameraParserStateAdapters::DefSetContext(nTSCameraParser::cDefCameraCommand *self, void *,
                                                            cp::cIBaseParser *parser, void *state)
{
    [[msvc::forceinline_calls]] self->cDefCameraCommand::SetContext(parser, state);
}
void __fastcall cTSCameraParserStateAdapters::DefExecute(nTSCameraParser::cDefCameraCommand *self, void *,
                                                         cp::cIArguments *args)
{
    [[msvc::forceinline_calls]] self->cDefCameraCommand::Execute(args);
}
const char *__fastcall cTSCameraParserStateAdapters::DefGetName(nTSCameraParser::cDefCameraCommand *self, void *)
{
    [[msvc::forceinline_calls]] return self->cDefCameraCommand::GetName();
}
void __fastcall cTSCameraParserStateAdapters::DefEndBlock(nTSCameraParser::cDefCameraCommand *self, void *)
{
    [[msvc::forceinline_calls]] self->cDefCameraCommand::EndBlock();
}
void __fastcall cTSCameraParserStateAdapters::CmdSetContext(nTSCameraParser::cCameraCommand *self, void *,
                                                            cp::cIBaseParser *parser, void *state)
{
    [[msvc::forceinline_calls]] self->cCameraCommand::SetContext(parser, state);
}
