#include "gz/EffectCommands.h"

#include "game/owned.h"
#include "gz/CommandParser.h"
#include "gz/cIBaseParser.h"
#include "ts/CountedRef.h"
#include "ts/cTSEffectCurve.h"
#include "ts/cTSEffectsParser.h"

#include <cstring>
#include <iterator>

namespace cp = nGZCommandParser;

// The names that commands take for a value.
TS2_OWNED_STATIC(cp::EnumTable, 10fd1e8); // decal's `texture -draw`
TS2_OWNED_STATIC(cp::EnumTable, 10fd268); // shake's `table`
TS2_OWNED_STATIC(cp::EnumTable, 10fd284); // water's `surface -style`
TS2_OWNED_STATIC(cp::EnumTable, 10fd2a0); // screen's `mode`

namespace {

cITSEffectsCollection *EffectsOf(const cTSEffectsParser *parser)
{
    return static_cast<cITSEffectsCollection *>(parser->mDescriptions.Get());
}

// The command's one word as a number.
float OneFloat(cp::cIBaseParser *parser, cp::cIArguments *args) { return parser->EvalFloat(args->PositionalExactly(1)[0]); }

// color255, colour255 and alpha255 (the command as the script wrote it) take values from 0 to 255.
bool TakesBytes(cp::cIArguments *args)
{
    const std::string command(args->Argument(0));
    return command.substr(command.size() - 3) == "255";
}

// `color first ...`: the colours replaced by the command's words.
void ParseColors(std::vector<fxdesc::Color> &colors, cp::cIBaseParser *parser, cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 1, 0x7fffffff);
    colors.clear();
    for (uint32_t i = 0; i < count; ++i) {
        float buffer[3];
        const float *const color = parser->EvalColorRGB(buffer, words[i]);
        colors.emplace_back(color[0], color[1], color[2]);
    }
    if (TakesBytes(args)) {
        constexpr float kScale = 1.0f / 255.0f;
        for (fxdesc::Color &color : colors) {
            color.r *= kScale;
            color.g *= kScale;
            color.b *= kScale;
        }
    }
}

// -vary: how much a curve's value varies, 0 to 1.
void ParseVary(float &vary, cp::cIBaseParser *parser, cp::cIArguments *args)
{
    if (const char *const *value = args->TakeSwitchArgumentsExactly("vary", 1)) vary = cp::EvalFloatInRange(parser, value[0], 0.0f, 1.0f);
}

} // namespace

// ==== the bases =============================================================================================================

bool FindBaseDescription(const cTSEffectsParser *parser, const char *const *words, uint32_t count, int32_t componentType,
                         fx::CountedRef<cITSComponentDescription> &base)
{
    if (static_cast<int32_t>(count) < 2) return false;

    if (std::strcmp(words[1], ":") != 0) throw cp::cError("Expecting '%s'", ":");
    if (count < 3) throw cp::cError("Expecting description name");
    cITSEffectsCollection *const effects = EffectsOf(parser);
    if (!effects) return false;
    if (!effects->GetDescription(words[2], componentType, base.Address())) throw cp::cError("Unknown description: %s", words[2]);
    return true;
}

template <class Component> cTSEffectsParser *cTSEffectsBlockCommandT<Component>::Parser() const
{
    return static_cast<cTSEffectsParser *>(mState);
}

template <class Component> void cTSEffectsBlockCommandT<Component>::SetContext(cp::cIBaseParser *parser, void *state)
{
    cBlockCommandT::SetContext(parser, state);
    mValue = &mDescription;
}

template <class Component>
const char *const *cTSEffectsBlockCommandT<Component>::TakeName(cp::cIArguments *args, uint32_t *count)
{
    const char *const *const words = args->Positional(count, 1, 3);
    mName = words[0];
    return words;
}

template <class Component> void cTSEffectsBlockCommandT<Component>::TakeBase(const char *const *words, uint32_t count)
{
    fx::CountedRef<cITSComponentDescription> base;
    if (FindBaseDescription(Parser(), words, count, Component::kComponentType, base))
        mDescription = static_cast<const Component *>(base.Get())->mDescription;
}

template <class Component> void cTSEffectsBlockCommandT<Component>::Begin(cp::cIArguments *args, uint32_t flags)
{
    uint32_t count;
    const char *const *const words = TakeName(args, &count);
    mDescription = Description();
    mDescription.mFlags |= flags;
    TakeBase(words, count);
}

template <class Component> void cTSEffectsBlockCommandT<Component>::BeginKeepingValues(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = TakeName(args, &count);
    TakeBase(words, count);
}

template <class Component> void cTSEffectsBlockCommandT<Component>::EndBlock()
{
    if (!Parser()->mDescriptions.Get()) return;
    auto *const component = new Component;
    component->mDescription = mDescription;
    EffectsOf(Parser())->AddDescription(mName.c_str(), component);
}

cTSEffectsParser *cTSEffectsGroupCommand::Parser() const { return static_cast<cTSEffectsParser *>(mState); }

void cTSEffectsGroupCommand::AddNamedEffect(cp::cIArguments *args, int32_t componentType)
{
    Parser()->AddGroupEffect(args, args->PositionalExactly(1)[0], componentType, false);
}

// ==== camera and shake ======================================================================================================

void __cdecl RegisterCameraEffectBlocks(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cShakeEffectCommand));
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cCameraEffectCommand));
}

void __cdecl RegisterCameraGroupCommands(cp::cIBlockCommand *block)
{
    block->AddCommand(new cGroupShakeCommand("shakeEffect"));
    block->AddCommand(new cGroupCameraCommand("cameraEffect"));
}

void cCameraEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSEffectsBlockCommandT::SetContext(parser, state);
    AddCommand(new cCameraControlCommand("control"));
    AddCommand(new cCameraLifeCommand("life"));
    AddCommand(new cCameraHeadingCommand("heading"));
    AddCommand(new cCameraPitchCommand("pitch"));
    AddCommand(new cCameraRollCommand("roll"));
    AddCommand(new cCameraFOVCommand("fov"));
    AddCommand(new cCameraNearClipCommand("nearClip"));
    AddCommand(new cCameraFarClipCommand("farClip"));
    AddCommand(new cCameraOrbitCommand("orbit"));
}

void cCameraEffectCommand::Execute(cp::cIArguments *args)
{
    Begin(args, CameraFlags::kSlave);
    mParser->PushOpenBlock(this);
}

void cShakeEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSEffectsBlockCommandT::SetContext(parser, state);
    AddCommand(new cShakeLengthCommand("length"));
    AddCommand(new cShakeAmplitudeCommand("amplitude"));
    AddCommand(new cShakeFrequencyCommand("frequency"));
    AddCommand(new cShakeAspectCommand("shakeAspect"));
    AddCommand(new cShakeBaseTableCommand("table"));
}

void cShakeEffectCommand::Execute(cp::cIArguments *args)
{
    Begin(args);
    mParser->PushOpenBlock(this);
}

void __cdecl ParseCameraControl(cp::cIArguments *args, cp::cIBaseParser *parser, cTSCameraDescription *description)
{
    uint32_t &flags = description->mFlags;
    if (args->TakeSwitch("slave")) flags |= CameraFlags::kSlave;
    if (args->TakeSwitch("suspendController")) flags |= CameraFlags::kSuspendController;
    if (args->TakeSwitch("noRestoreController")) flags |= CameraFlags::kNoRestoreController;
    if (args->TakeSwitch("moveCamera")) flags |= CameraFlags::kMoveCamera;
    if (args->TakeSwitch("orientCamera")) flags |= CameraFlags::kOrientCamera;
    if (args->TakeSwitch("orientCameraZPole")) flags |= CameraFlags::kOrientCameraZPole;
    if (args->TakeSwitch("moveController")) flags |= CameraFlags::kMoveController;
    if (args->TakeSwitch("orientController")) flags |= CameraFlags::kOrientController;
    if (const char *const *radius = args->TakeSwitchArgumentsExactly("attachRadius", 1))
        description->mAttachRadius = parser->EvalFloat(radius[0]);
    if (const char *const *zoom = args->TakeSwitchArgumentsExactly("zoom", 1)) {
        description->mZoom = static_cast<uint8_t>(parser->EvalInt(zoom[0]));
        flags |= CameraFlags::kZoom;
    }
    if (const char *const *rotate = args->TakeSwitchArgumentsExactly("rotate", 1)) {
        description->mRotate = static_cast<uint8_t>(parser->EvalInt(rotate[0]));
        flags |= CameraFlags::kRotate;
    }
    if (const char *const *select = args->TakeSwitchArgumentsExactly("select", 1)) {
        flags |= CameraFlags::kSelect;
        description->mSelect = select[0];
    }
    if (args->TakeSwitch("snapshot")) flags |= CameraFlags::kSnapshot;
    if (args->TakeSwitch("postSnapshot")) flags |= CameraFlags::kPostSnapshot;
    if (args->TakeSwitch("noStop")) flags |= CameraFlags::kNoStop;
}

void cCameraControlCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    mDescription->mFlags &= ~CameraFlags::kSlave; // the block's default; the switches may set it again
    ParseCameraControl(args, mParser, mDescription);
}

void cCameraLifeCommand::Execute(cp::cIArguments *args) { mDescription->mLife = OneFloat(mParser, args); }

void cCameraHeadingCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mHeading, args, mParser, 0);
    mDescription->mFlags |= CameraFlags::kRotation;
}

void cCameraPitchCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mPitch, args, mParser, 0);
    mDescription->mFlags |= CameraFlags::kRotation;
}

void cCameraRollCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mRoll, args, mParser, 0);
    mDescription->mFlags |= CameraFlags::kRotation;
}

void cCameraFOVCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mFov, args, mParser, 0);
    mDescription->mFlags |= CameraFlags::kLens;
}

void cCameraNearClipCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mNearClip, args, mParser, 0);
    mDescription->mFlags |= CameraFlags::kLens;
}

void cCameraFarClipCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mFarClip, args, mParser, 0);
    mDescription->mFlags |= CameraFlags::kLens;
}

void cCameraOrbitCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mOrbit, args, mParser, 0);
    mDescription->mFlags |= CameraFlags::kOrbit;
}

void cShakeLengthCommand::Execute(cp::cIArguments *args)
{
    cTSCameraDescription &shake = *mDescription;
    shake.mLife = OneFloat(mParser, args);
    if (const char *const *fade = args->TakeSwitchArgumentsExactly("fade", 1)) shake.mFade = mParser->EvalFloat(fade[0]);
    if (shake.mFade > shake.mLife) shake.mFade = shake.mLife; // the fade is at most the length
}

void cShakeAmplitudeCommand::Execute(cp::cIArguments *args) { ParseEffectCurve(&mDescription->mAmplitude, args, mParser, 0); }

void cShakeFrequencyCommand::Execute(cp::cIArguments *args) { ParseEffectCurve(&mDescription->mFrequency, args, mParser, 0); }

void cShakeAspectCommand::Execute(cp::cIArguments *args) { mDescription->mShakeAspect = OneFloat(mParser, args); }

void cShakeBaseTableCommand::Execute(cp::cIArguments *args)
{
    mDescription->mTable = ts2_rva_10fd268.Lookup(args->PositionalExactly(1)[0]);
}

void cGroupShakeCommand::Execute(cp::cIArguments *args) { AddNamedEffect(args, cTSCameraComponentDescription::kComponentType); }

void cGroupCameraCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 0, 1);
    if (static_cast<int32_t>(count) > 0) {
        Parser()->AddGroupEffect(args, words[0], cTSCameraComponentDescription::kComponentType, false);
        return;
    }
    const fx::CountedRef<cTSCameraComponentDescription> component(new cTSCameraComponentDescription);
    ParseCameraControl(args, mParser, &component->mDescription);
    component->mDescription.mFlags |= CameraFlags::kNoStop;
    Parser()->AddGroupObject(args, component.Get(), true);
}

// ==== water =================================================================================================================

void __cdecl RegisterWaterEffectBlock(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cWaterEffectCommand));
}

void __cdecl RegisterWaterGroupCommand(cp::cIBlockCommand *block) { block->AddCommand(new cGroupWaterCommand("waterEffect")); }

void cWaterEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSEffectsBlockCommandT::SetContext(parser, state);
    AddCommand(new cWaterDropCommand("drop"));
    AddCommand(new cWaterDropCommand("control"));
    AddCommand(new cWaterSurfaceCommand("surface"));
}

void cWaterEffectCommand::Execute(cp::cIArguments *args)
{
    Begin(args);
    mParser->PushOpenBlock(this);
}

void cWaterDropCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    // ORIGINAL-BUG: both switches are read without testing that they were given; without one, the original reads
    // through null.
    mDescription->mSplashSize = mParser->EvalFloat(args->TakeSwitchArgumentsExactly("size", 1)[0]);
    mDescription->mSplashStrength = mParser->EvalFloat(args->TakeSwitchArgumentsExactly("depth", 1)[0]);
}

void cWaterSurfaceCommand::Execute(cp::cIArguments *args)
{
    constexpr int16_t kNormalStyle = 2;
    // The switches of cTSWaterDescription::mParams.
    static constexpr const char *kParams[] = {"speed", "damp", "largeWave", "stopResidual", "dropScale"};

    const char *const *const words = args->PositionalExactly(2);
    mDescription->mFlags |= WaterFlags::kSurface;
    mDescription->mCols = static_cast<uint8_t>(mParser->EvalUint(words[0]));
    mDescription->mRows = static_cast<uint8_t>(mParser->EvalUint(words[1]));
    const char *const *const style = args->TakeSwitchArgumentsExactly("style", 1);
    mDescription->mMode = style ? static_cast<int16_t>(ts2_rva_10fd284.Lookup(style[0])) : kNormalStyle;
    for (size_t i = 0; i < std::size(kParams); ++i)
        if (const char *const *value = args->TakeSwitchArgumentsExactly(kParams[i], 1))
            mDescription->mParams[i] = mParser->EvalFloat(value[0]);
}

void cGroupWaterCommand::Execute(cp::cIArguments *args) { AddNamedEffect(args, cTSWaterComponentDescription::kComponentType); }

// ==== screen ================================================================================================================

void __cdecl RegisterScreenEffectBlock(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cScreenEffectCommand));
}

void __cdecl RegisterScreenGroupCommand(cp::cIBlockCommand *block) { block->AddCommand(new cGroupScreenCommand("screenEffect")); }

void cScreenEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSEffectsBlockCommandT::SetContext(parser, state);
    AddCommand(new cScreenModeCommand("mode"));
    AddCommand(new cScreenStrengthCommand("strength"));
    AddCommand(new cScreenLengthCommand("length"));
    AddCommand(new cScreenColorCommand("color"));
    AddCommand(new cScreenColorCommand("color255"));
    AddCommand(new cScreenColorCommand("colour"));
    AddCommand(new cScreenColorCommand("colour255"));
    AddCommand(new cScreenTextureCommand("texture"));
}

void cScreenEffectCommand::Execute(cp::cIArguments *args)
{
    Begin(args);
    Parser()->PushOpenBlock(this);
}

void cScreenEffectCommand::EndBlock()
{
    if (mDescription.mColors.empty()) mDescription.mColors.emplace_back(1.0f, 1.0f, 1.0f);
    cTSEffectsBlockCommandT::EndBlock();
    mName.clear();
}

void cScreenModeCommand::Execute(cp::cIArguments *args)
{
    mDescription->mMode = ts2_rva_10fd2a0.Lookup(args->PositionalExactly(1)[0]);
}

void cScreenStrengthCommand::Execute(cp::cIArguments *args) { ParseEffectCurve(&mDescription->mStrength, args, mParser, 0); }

void cScreenLengthCommand::Execute(cp::cIArguments *args)
{
    mDescription->mLength = OneFloat(mParser, args);
    if (const char *const *delay = args->TakeSwitchArgumentsExactly("delay", 1)) mDescription->mDelay = mParser->EvalFloat(delay[0]);
    if (args->TakeSwitch("loop")) mDescription->mFlags |= ScreenFlags::kLoop;
    if (args->TakeSwitch("sustain")) mDescription->mFlags |= ScreenFlags::kSustain;
}

void cScreenColorCommand::Execute(cp::cIArguments *args) { ParseColors(mDescription->mColors, mParser, args); }

void cScreenTextureCommand::Execute(cp::cIArguments *args) { mDescription->mTexture = args->PositionalExactly(1)[0]; }

void cGroupScreenCommand::Execute(cp::cIArguments *args) { AddNamedEffect(args, cTSScreenComponentDescription::kComponentType); }

// ==== model =================================================================================================================

void __cdecl RegisterModelEffectBlock(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cModelEffectCommand));
}

void __cdecl RegisterModelGroupCommand(cp::cIBlockCommand *block) { block->AddCommand(new cGroupModelCommand("modelEffect")); }

void cModelEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSEffectsBlockCommandT::SetContext(parser, state);
    AddCommand(new cModelNameCommand("name"));
}

void cModelEffectCommand::Execute(cp::cIArguments *args)
{
    // ORIGINAL-BUG: a block without a base starts from what the `model` block before it left, not from the defaults
    // (0xbf2ba0; nor does its end, 0xbf2d60, put them back): the size, colour and alpha of that block's base stay.
    BeginKeepingValues(args);
    mParser->PushOpenBlock(this);
}

void cModelEffectCommand::EndBlock()
{
    cTSEffectsBlockCommandT::EndBlock();
    mName.clear();
}

void cModelNameCommand::Execute(cp::cIArguments *args) { mDescription->mName = args->PositionalExactly(1)[0]; }

void cGroupModelCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 0, 1);
    if (count != 0) {
        Parser()->AddGroupEffect(args, words[0], cTSModelComponentDescription::kComponentType, false);
        return;
    }
    const fx::CountedRef<cTSModelComponentDescription> component(new cTSModelComponentDescription);
    cTSModelDescription &model = component->mDescription;
    const char *const *const name = args->TakeSwitchArgumentsExactly("name", 1);
    if (!name) throw cp::cError("Need at least -name for anonymous modelEffect");
    model.mName = name[0];
    if (const char *const *size = args->TakeSwitchArgumentsExactly("size", 1)) model.mSize = mParser->EvalFloat(size[0]);
    if (const char *const *text = args->TakeSwitchArgumentsExactly("color", 1)) {
        float buffer[3];
        const float *const color = mParser->EvalColorRGB(buffer, text[0]);
        model.mColor = {color[0], color[1], color[2]};
    }
    if (const char *const *alpha = args->TakeSwitchArgumentsExactly("alpha", 1)) model.mAlpha = mParser->EvalFloat(alpha[0]);
    Parser()->AddGroupObject(args, component.Get(), false);
}

// ==== sequence ==============================================================================================================

void __cdecl RegisterSequenceEffectBlock(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cSequenceEffectCommand));
}

void __cdecl RegisterSequenceGroupCommand(cp::cIBlockCommand *block)
{
    block->AddCommand(new cGroupSequenceCommand("sequenceEffect"));
}

void cSequenceEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSEffectsBlockCommandT::SetContext(parser, state);
    AddCommand(new cSequenceWaitCommand("wait"));
    AddCommand(new cSequencePlayCommand("play"));
}

void cSequenceEffectCommand::Execute(cp::cIArguments *args)
{
    BeginKeepingValues(args); // the defaults: EndBlock puts them back
    uint32_t &flags = mDescription.mFlags;
    if (args->TakeSwitch("loop")) flags |= SequenceFlags::kLoop;
    if (args->TakeSwitch("noOverlap")) flags |= SequenceFlags::kNoOverlap;
    if (args->TakeSwitch("hardStop")) flags |= SequenceFlags::kNoOverlap;
    if (args->TakeSwitch("hardStart")) flags |= SequenceFlags::kHardStart;
    if (args->TakeSwitch("noStop")) flags |= SequenceFlags::kNoStop;
    if (args->TakeSwitch("overlap")) flags |= SequenceFlags::kNoStop;
    Parser()->PushOpenBlock(this);
}

void cSequenceEffectCommand::EndBlock()
{
    cTSEffectsBlockCommandT::EndBlock();
    mName.clear();
    mDescription = cTSSequenceDescription();
}

void cSequencePlayCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 1, 3);
    cTSSequenceEntry entry;
    entry.mName = words[0];
    if (static_cast<int32_t>(count) > 1) {
        const float shortest = mParser->EvalFloat(words[1]);
        entry.mPosition = {shortest, count > 2 ? mParser->EvalFloat(words[2]) : shortest};
    } else {
        entry.mPosition = {-1.0f, -1.0f}; // no time given
    }
    mDescription->mEntries.push_back(entry);
}

void cSequenceWaitCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 1, 2);
    cTSSequenceEntry entry; // without an effect
    const float shortest = mParser->EvalFloat(words[0]);
    entry.mPosition = {shortest, static_cast<int32_t>(count) > 1 ? mParser->EvalFloat(words[1]) : shortest};
    mDescription->mEntries.push_back(entry);
}

void cGroupSequenceCommand::Execute(cp::cIArguments *args) { AddNamedEffect(args, cTSSequenceComponentDescription::kComponentType); }

// ==== light =================================================================================================================

void __cdecl RegisterLightEffectBlock(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cLightEffectCommand));
}

void __cdecl RegisterLightGroupCommand(cp::cIBlockCommand *block) { block->AddCommand(new cGroupLightCommand("lightEffect")); }

void cLightEffectCommand::Execute(cp::cIArguments *args)
{
    // ORIGINAL-BUG: as `model`, a block without a base starts from what the `light` block before it left (0xbf8fe0, 0xbf9160),
    // which is that block's base, if it had one.
    BeginKeepingValues(args);
    mParser->PushOpenBlock(this);
}

void cLightEffectCommand::EndBlock()
{
    cTSEffectsBlockCommandT::EndBlock();
    mName.clear();
}

void cGroupLightCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 0, 1);
    if (count != 0) {
        Parser()->AddGroupEffect(args, words[0], cTSLightComponentDescription::kComponentType, false);
        return;
    }
    const fx::CountedRef<cTSLightComponentDescription> component(new cTSLightComponentDescription);
    Parser()->AddGroupObject(args, component.Get(), false);
}

// ==== decal =================================================================================================================

void __cdecl RegisterDecalEffectBlock(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cDecalEffectCommand));
}

void __cdecl RegisterDecalGroupCommand(cp::cIBlockCommand *block) { block->AddCommand(new cGroupDecalCommand("decalEffect")); }

void cDecalEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSEffectsBlockCommandT::SetContext(parser, state);
    AddCommand(new cDecalColorCommand("color"));
    AddCommand(new cDecalColorCommand("color255"));
    AddCommand(new cDecalColorCommand("colour"));
    AddCommand(new cDecalColorCommand("colour255"));
    AddCommand(new cDecalAlphaCommand("alpha"));
    AddCommand(new cDecalAlphaCommand("alpha255"));
    AddCommand(new cDecalSizeCommand("size"));
    AddCommand(new cDecalAspectCommand("aspect"));
    AddCommand(new cDecalRotateCommand("rotate"));
    AddCommand(new cDecalLifeCommand("life"));
    AddCommand(new cDecalTextureCommand("texture"));
}

void cDecalEffectCommand::Execute(cp::cIArguments *args)
{
    Begin(args);
    mParser->PushOpenBlock(this);
}

void cDecalColorCommand::Execute(cp::cIArguments *args) { ParseColors(mDescription->mColors, mParser, args); }

void cDecalAlphaCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mAlpha, args, mParser, 0);
    ParseVary(mDescription->mAlphaVary, mParser, args);
    if (TakesBytes(args)) mDescription->mAlpha.Divide(255.0f);
}

void cDecalSizeCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mSize, args, mParser, 0);
    ParseVary(mDescription->mSizeVary, mParser, args);
    if (args->TakeSwitch("terrainScale")) mDescription->mFlags |= DecalFlags::kTerrainScale;
}

void cDecalAspectCommand::Execute(cp::cIArguments *args) { ParseEffectCurve(&mDescription->mAspect, args, mParser, 0); }

void cDecalRotateCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurve(&mDescription->mRotate, args, mParser, 0);
    ParseVary(mDescription->mRotateVary, mParser, args);
}

void cDecalLifeCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 0, 0x7fffffff);
    cTSDecalDescription &decal = *mDescription;
    if (static_cast<int32_t>(count) > 0) decal.mLife = mParser->EvalFloat(words[0]);
    if (args->TakeSwitch("static")) {
        decal.mFlags |= DecalFlags::kStatic;
        decal.mLifeMode = DecalLife::kLoop;
    }
    if (args->TakeSwitch("loop")) decal.mLifeMode = DecalLife::kLoop;
    if (args->TakeSwitch("single")) decal.mLifeMode = DecalLife::kSingle;
    if (args->TakeSwitch("sustain")) decal.mLifeMode = DecalLife::kSustain;
}

void cDecalTextureCommand::Execute(cp::cIArguments *args)
{
    cTSDecalDescription &decal = *mDescription;
    if (decal.mTexture.empty()) decal.mTexture = args->PositionalExactly(1)[0];
    else args->PositionalExactly(0); // the base's stays
    if (const char *const *draw = args->TakeSwitchArgumentsExactly("draw", 1))
        decal.mDraw = static_cast<uint8_t>(ts2_rva_10fd1e8.Lookup(draw[0]));
    if (args->TakeSwitch("light")) decal.mFlags |= DecalFlags::kLight;
    if (args->TakeSwitch("water")) decal.mFlags |= DecalFlags::kWater;
    if (args->TakeSwitch("ring")) decal.mFlags |= DecalFlags::kRing;
    if (const char *const *repeat = args->TakeSwitchArgumentsExactly("repeat", 1)) {
        decal.mFlags |= DecalFlags::kRepeat;
        decal.mRepeat = mParser->EvalFloat(repeat[0]);
    }
    if (const char *const *text = args->TakeSwitchArgumentsExactly("offset", 1)) {
        float buffer[2];
        const float *const offset = mParser->EvalVector2(buffer, text[0], 1);
        decal.mOffset = {offset[0], offset[1]};
    }
}

void cGroupDecalCommand::Execute(cp::cIArguments *args) { AddNamedEffect(args, cTSDecalComponentDescription::kComponentType); }
