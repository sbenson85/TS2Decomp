#include "gz/LightingCommands.h"

#include "gz/LightingColor.h"
#include "gz/cArguments.h"
#include "misc/HexParse.h"
#include "sg/cLightingParserState.h"

#include "game/owned.h"

#include <cmath>
#include <cstring>
#include <string.h> // _stricmp
#include <new>

namespace cp = nGZCommandParser;
using nGZSceneGraph::ParserFace;

// The help lines of the commands that have them, read from the image (the standalone build has its own wording).
TS2_OWNED_STATIC(const char, e84440)[]; // control, summary
TS2_OWNED_STATIC(const char, e84460)[]; // control, switches
TS2_OWNED_STATIC(const char, e8481c)[]; // fog
TS2_OWNED_STATIC(const char, e8487c)[]; // lightMap
TS2_OWNED_STATIC(const char, e84900)[]; // transitionTimes
TS2_OWNED_STATIC(const char, e8456c)[]; // unlitRoomColor, summary
TS2_OWNED_STATIC(const char, e84598)[]; // unlitRoomColor, arguments
// The light type and modifier type names (built by the start-up code).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fb00c);
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fb018);

cTSLightingParserState *cLightingStateCommand::State() const { return static_cast<cTSLightingParserState *>(mState); }
cTSLightingParserState *cLightingCommand::State() const { return static_cast<cTSLightingParserState *>(mState); }
LightingValues &cLightingCommand::Values() const { return State()->mCurrent.mValues; }

// ---- the lighting state ----------------------------------------------------------------------------------------------

namespace {
void Copy3(float *to, const float *from)
{
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
}
} // namespace

LightingValues::Light::Light()
{
    Copy3(color, ts2_rva_10fb040.rgb);
    intensity = 1.0f;
    direction[0] = 0.0f;
    direction[1] = 0.0f;
    direction[2] = 0.0f;
}

LightingValues::Modifier::Modifier() : a(1.0f), b(1.0f), c(1.0f), d(1.0f) {}

LightingValues::Diffusion::Diffusion()
{
    insideFloorAmbient = 0.0f;
    insideWallAmbient = 0.0f;
    Copy3(insideAmbientColor, ts2_rva_1079104.rgb);
    outsideFloorAmbient = 0.0f;
    outsideWallAmbient = 0.0f;
    Copy3(outsideAmbientColor, ts2_rva_10fb040.rgb);
    wallThreshold = 0.137f;
    floorThreshold = 0.137f;
}

LightingState::LightingState()
{
    LightingValues &v = mValues;
    v.mLightMap = 0;
    Copy3(v.mLightMapTint, ts2_rva_1079104.rgb);
    Copy3(v.mUnlitRoomColor, ts2_rva_10fb040.rgb);
    v.mUnlitRoomThreshold = 0.0f;
    Copy3(v.mSkylight, ts2_rva_10fb040.rgb);
    Copy3(v.mEnvironment, ts2_rva_1079104.rgb);
    Copy3(v.mParticles, ts2_rva_1079104.rgb);
    Copy3(v.mUIShade, ts2_rva_1079104.rgb);
    v.mProjectiveShadowStrength = 1.0f;
    Copy3(v.mFlatShade, ts2_rva_1079104.rgb);
    v.mFlatShadeSims = 1.0f;
    v.mFlatShadeObjects = 1.0f;
    v.mFlatShadeIndoors = 1.0f;
    v.mPortalSaturation = 1.0f;
    v.mObjectLightThreshold = 1000.0f;
    Copy3(v.mFogColor, ts2_rva_10fb040.rgb);
    v.mFogA = 0.0f;
    v.mFogB = 0.0f;
    v.mTransitionA = 2.0f;
    v.mTransitionB = 2.0f;
    v.mUnidentified208[0] = 0;
    v.mUnidentified208[1] = 0;
    v.mUnidentified208[2] = 0;
}

// The name from its characters and length (0x2cb200 copies size + 1 characters of a short name, not its whole buffer).
LightingState::LightingState(const LightingState &other)
    : mName(other.mName.mString.data(), static_cast<uint32_t>(other.mName.mString.size())), mValues(other.mValues)
{
}

LightingState &LightingState::operator=(const LightingState &other)
{
    // 0xb3d510 (lane 261110y): the name unless it is the same string, then the values.
    if (&mName.mString != &other.mName.mString) mName.mString.assign(other.mName.mString.data(), other.mName.mString.size());
    mValues = other.mValues;
    return *this;
}

LightingState::~LightingState() {}

// ---- lightingState ---------------------------------------------------------------------------------------------------

void cLightingStateCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cBlockCommandT::SetContext(parser, state);
    AddCommand(new cDiffusionParamCommand);
    AddCommand(new cLightCommand);
    AddCommand(new cLightingModifiersCommand);
    AddCommand(new cControlCommand);
    AddCommand(new cUnlitRoomColorCommand);
    AddCommand(new cUIShadeCommand);
    AddCommand(new cProjectiveShadowStrengthCommand);
    AddCommand(new cFlatShadeCommand);
    AddCommand(new cPortalSaturationCommand);
    AddCommand(new cObjectLightThresholdCommand);
    AddCommand(new cSkylightShadeCommand);
    AddCommand(new cEnvironmentShadeCommand);
    AddCommand(new cParticleShadeCommand);
    AddCommand(new cFogCommand);
    AddCommand(new cLightMapCommand);
    AddCommand(new cTransitionTimesCommand);
}

void cLightingStateCommand::Execute(cp::cIArguments *args)
{
    mReplacing = 1;
    uint32_t count;
    const char *const *argv = args->Positional(&count, 1, 3);
    ParserFace(State()).PushOpenBlock(this);
    ParserFace(State()).PushNamespace(argv[0]);
    if (!State()->FindState(argv[0], &State()->mCurrent, &mIndex)) {
        // A new state: the defaults (0xb3cfb0), and the block's end adds it.
        const LightingState defaults;
        State()->mCurrent = defaults;
        mReplacing = 0;
    }
    if (static_cast<int32_t>(count) >= 2) {
        // `name : base`: the state starts from the base. ORIGINAL-BUG: the base's index replaces the one found for
        // the name, so a block that names an existing state and a base overwrites the base at its end.
        if (std::strcmp(argv[1], ":") != 0) throw cp::cError("expecting ':'");
        if (count != 3) throw cp::cError("no base description name given");
        if (!State()->FindState(argv[2], &State()->mCurrent, &mIndex))
            throw cp::cError("base description '%s' doesn't exist", argv[2]);
    }
    std::string &name = State()->mCurrent.mName.mString;
    name.assign(argv[0], std::strlen(argv[0]));
}

const char *cLightingStateCommand::GetName() { return "lightingState"; }

void cLightingStateCommand::EndBlock()
{
    ParserFace(State()).PopNamespace();
    cTSLightingParserState *state = State();
    if (mReplacing)
        state->mStates[mIndex] = state->mCurrent;
    else
        state->mStates.push_back(state->mCurrent);
}

// ---- the lightingState block's commands ------------------------------------------------------------------------------

namespace {

void Scale3(float *v, float scale)
{
    v[0] = scale * v[0];
    v[1] = scale * v[1];
    v[2] = scale * v[2];
}

// `name color [scale]` (environment, particles, skylight, UIShade, unlitRoomColor): the colour (face slot 39, copied
// from the pointer it returns), scaled by the second word when there is one.
void ColorAndScale(const cLightingCommand *command, cp::cIArguments *args, float *color)
{
    uint32_t count;
    const char *const *argv = args->Positional(&count, 1, 2);
    float rgb[3];
    Copy3(color, command->Face().EvalColorRGB(rgb, argv[0]));
    if (static_cast<int32_t>(count) > 1) Scale3(color, command->Face().EvalFloat(argv[1]));
}

// A switch with one word, evaluated as a float into `value` when it is given.
void FloatSwitch(const cLightingCommand *command, cp::cIArguments *args, const char *name, float &value)
{
    if (const char *const *a = args->TakeSwitchArgumentsExactly(name, 1)) value = command->Face().EvalFloat(a[0]);
}

} // namespace

void cControlCommand::Execute(cp::cIArguments *args)
{
    static constexpr struct {
        const char *name;
        size_t bit;
    } kSwitches[] = {{"debugPortals", 11}, {"edith", 12}, {"optimize", 13}};
    for (const auto &s : kSwitches)
        if (const char *const *a = args->TakeSwitchArgumentsExactly(s.name, 1)) {
            const bool on = Face().EvalBool(a[0]);
            Values().mEnabled.set(s.bit, on);
        }
}

void cDiffusionParamCommand::Execute(cp::cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    LightingValues::Diffusion &d = Values().mDiffusion;
    float rgb[3];
    if (_stricmp(argv[0], "insideFloorAmbient") == 0) d.insideFloorAmbient = Face().EvalFloat(argv[1]);
    else if (_stricmp(argv[0], "insideWallAmbient") == 0) d.insideWallAmbient = Face().EvalFloat(argv[1]);
    else if (_stricmp(argv[0], "insideAmbientColor") == 0) Copy3(d.insideAmbientColor, Face().EvalVector3(rgb, argv[1], 1));
    else if (_stricmp(argv[0], "outsideFloorAmbient") == 0) d.outsideFloorAmbient = Face().EvalFloat(argv[1]);
    else if (_stricmp(argv[0], "outsideWallAmbient") == 0) d.outsideWallAmbient = Face().EvalFloat(argv[1]);
    else if (_stricmp(argv[0], "outsideAmbientColor") == 0) Copy3(d.outsideAmbientColor, Face().EvalVector3(rgb, argv[1], 1));
    else if (_stricmp(argv[0], "floorThreshold") == 0) d.floorThreshold = Face().EvalFloat(argv[1]);
    else if (_stricmp(argv[0], "wallThreshold") == 0) d.wallThreshold = Face().EvalFloat(argv[1]);
    else throw cp::cError("unknown diffusion parameter: '%s'\n", argv[0]);
}

void cEnvironmentShadeCommand::Execute(cp::cIArguments *args)
{
    ColorAndScale(this, args, Values().mEnvironment);
    Values().mEnabled.set(9);
}

void cFlatShadeCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *argv = args->Positional(&count, 0, 2);
    if (static_cast<int32_t>(count) > 0) {
        float rgb[3];
        Copy3(Values().mFlatShade, Face().EvalColorRGB(rgb, argv[0]));
        if (static_cast<int32_t>(count) > 1) Scale3(Values().mFlatShade, Face().EvalFloat(argv[1]));
    }
    FloatSwitch(this, args, "sims", Values().mFlatShadeSims);
    FloatSwitch(this, args, "objects", Values().mFlatShadeObjects);
    FloatSwitch(this, args, "indoors", Values().mFlatShadeIndoors);
}

void cFogCommand::Execute(cp::cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(3);
    float rgb[3];
    Copy3(Values().mFogColor, Face().EvalColorRGB(rgb, argv[0]));
    Values().mFogA = Face().EvalFloat(argv[1]);
    Values().mFogB = Face().EvalFloat(argv[2]);
    Values().mEnabled.set(8);
}

void cLightCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *argv = args->Positional(&count, 3, 4);
    const uint32_t type = static_cast<uint32_t>(ts2_rva_10fb00c.Lookup(argv[0]));
    float vector[3], direction[3], color[3];
    Copy3(direction, Face().EvalVector3(vector, argv[1], 1));
    // Normalised: the squares summed in floats, the root taken in double.
    const float squares = direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2];
    const float inverse = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(squares)));
    direction[0] = direction[0] * inverse;
    direction[1] = direction[1] * inverse;
    direction[2] = direction[2] * inverse;
    Copy3(color, Face().EvalVector3(vector, argv[2], 1));
    const float intensity = count == 4 ? Face().EvalFloat(argv[3]) : 1.0f;
    // The name table gives only the seven lights' types; the type is not checked again before it indexes them.
    LightingValues::Light *lights = Values().mLights;
    Copy3(lights[type].color, color);
    lights[type].intensity = intensity;
    Copy3(lights[type].direction, direction);
    Values().mEnabled.set(type);
}

void cLightMapCommand::Execute(cp::cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(1);
    Values().mLightMap = hexparse::ParseHex32(argv[0]);
    Copy3(Values().mLightMapTint, ts2_rva_1079104.rgb); // (1, 1, 1)
    if (const char *const *a = args->TakeSwitchArgumentsExactly("strength", 1))
        Scale3(Values().mLightMapTint, Face().EvalFloat(a[0]));
    if (const char *const *a = args->TakeSwitchArgumentsExactly("tint", 1)) {
        float rgb[3], tint[3];
        Copy3(tint, Face().EvalColorRGB(rgb, a[0]));
        float *t = Values().mLightMapTint;
        t[0] = tint[0] * t[0];
        t[1] = tint[1] * t[1];
        t[2] = tint[2] * t[2];
    }
}

void cLightingModifiersCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *argv = args->Positional(&count, 3, 5);
    const int32_t type = ts2_rva_10fb018.Lookup(argv[0]);
    LightingValues::Modifier *modifiers = Values().mModifiers; // the name table gives only the six types
    modifiers[type].a = Face().EvalFloat(argv[1]);
    modifiers[type].c = Face().EvalFloat(argv[2]);
    if (static_cast<int32_t>(count) > 3) modifiers[type].b = Face().EvalFloat(argv[3]);
    if (static_cast<int32_t>(count) > 4) modifiers[type].d = Face().EvalFloat(argv[4]);
    args->CheckSwitchesUsed();
}

void cObjectLightThresholdCommand::Execute(cp::cIArguments *args)
{
    Values().mObjectLightThreshold = Face().EvalFloat(args->PositionalExactly(1)[0]);
}

void cParticleShadeCommand::Execute(cp::cIArguments *args)
{
    ColorAndScale(this, args, Values().mParticles);
    Values().mEnabled.set(10);
}

void cPortalSaturationCommand::Execute(cp::cIArguments *args)
{
    Values().mPortalSaturation = Face().EvalFloat(args->PositionalExactly(1)[0]);
}

void cProjectiveShadowStrengthCommand::Execute(cp::cIArguments *args)
{
    Values().mProjectiveShadowStrength = Face().EvalFloat(args->PositionalExactly(1)[0]);
}

void cSkylightShadeCommand::Execute(cp::cIArguments *args)
{
    ColorAndScale(this, args, Values().mSkylight);
    Values().mEnabled.set(7);
}

void cTransitionTimesCommand::Execute(cp::cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    // ORIGINAL-BUG: both times are the first word's; the second word is never read.
    Values().mTransitionA = Face().EvalFloat(argv[0]);
    Values().mTransitionB = Face().EvalFloat(argv[0]);
}

void cUIShadeCommand::Execute(cp::cIArguments *args) { ColorAndScale(this, args, Values().mUIShade); }

void cUnlitRoomColorCommand::Execute(cp::cIArguments *args)
{
    ColorAndScale(this, args, Values().mUnlitRoomColor);
    FloatSwitch(this, args, "threshold", Values().mUnlitRoomThreshold);
}

const char *cControlCommand::GetName() { return "control"; }
const char *cDiffusionParamCommand::GetName() { return "diffParam"; }
const char *cEnvironmentShadeCommand::GetName() { return "environment"; }
const char *cFlatShadeCommand::GetName() { return "flatShade"; }
const char *cFogCommand::GetName() { return "fog"; }
const char *cLightCommand::GetName() { return "light"; }
const char *cLightMapCommand::GetName() { return "lightMap"; }
const char *cLightingModifiersCommand::GetName() { return "modifiers"; }
const char *cObjectLightThresholdCommand::GetName() { return "objectLightThreshold"; }
const char *cParticleShadeCommand::GetName() { return "particles"; }
const char *cPortalSaturationCommand::GetName() { return "portalSaturation"; }
const char *cProjectiveShadowStrengthCommand::GetName() { return "projectiveShadowStrength"; }
const char *cSkylightShadeCommand::GetName() { return "skylight"; }
const char *cTransitionTimesCommand::GetName() { return "transitionTimes"; }
const char *cUIShadeCommand::GetName() { return "UIShade"; }
const char *cUnlitRoomColorCommand::GetName() { return "unlitRoomColor"; }

// The help lines (slot 6) of the five commands that have them (lane 261110y); the others keep cCommand's.
const char *cControlCommand::GetHelp(uint32_t index)
{
    if (index == 0) return ts2_rva_e84440;
    if (index == 1) return ts2_rva_e84460;
    return nullptr;
}
const char *cFogCommand::GetHelp(uint32_t) { return ts2_rva_e8481c; }
const char *cLightMapCommand::GetHelp(uint32_t) { return ts2_rva_e8487c; }
const char *cTransitionTimesCommand::GetHelp(uint32_t) { return ts2_rva_e84900; }
const char *cUnlitRoomColorCommand::GetHelp(uint32_t index)
{
    if (index == 0) return ts2_rva_e8456c;
    if (index == 1) return ts2_rva_e84598;
    return nullptr;
}
