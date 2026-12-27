#include "gz/MaterialStageCommands.h"
#include "sg/cMaterialParser.h"

#include "game/owned.h"
#include "gz/CommandParser.h" // EnumTable, ThrowUnless, cError
#include "gz/MaterialPassCommands.h" // ParseIndexedFloat
#include "gz/RenderStates.h"
#include "gz/cArguments.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesE.h" // GetMaterialParserCached
#include "rz/StaticGetters.h" // GZCOM
#include "sg/MaterialParserFunctions.h" // LightTypeNames
#include "sg/cMaterialAttributes.h"
#include "sg/cShaderInit.h"

#include "game/vtable.h"

#include <cstring>
#include <iterator>
#include <string>

// The name tables the stage commands look their names up in (NameValueTable statics the image's start-up fills).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f69cc); // animation waves
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f69fc); // animation targets (0: a fixed-function stage)
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a14); // fixed-function texture coordinate sources
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a20); // texture transform counts
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a2c); // texture transform projection
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6af8); // texture blend arguments
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b04); // texture blend argument modifiers
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b10); // texture blend operations

namespace nGZSceneGraph {

namespace cp = nGZCommandParser;
namespace g4 = nGZGraphic4;

namespace {

nGZCommandParser::EnumTable &WaveNames() { return ts2_rva_10f69cc; }
nGZCommandParser::EnumTable &TargetTypeNames() { return ts2_rva_10f69fc; }
nGZCommandParser::EnumTable &CoordsSourceNames() { return ts2_rva_10f6a14; }
nGZCommandParser::EnumTable &TransformCountNames() { return ts2_rva_10f6a20; }
nGZCommandParser::EnumTable &ProjectedNames() { return ts2_rva_10f6a2c; }
nGZCommandParser::EnumTable &TextureArgumentNames() { return ts2_rva_10f6af8; }
nGZCommandParser::EnumTable &ArgumentModifierNames() { return ts2_rva_10f6b04; }
nGZCommandParser::EnumTable &BlendOpNames() { return ts2_rva_10f6b10; }

uint8_t Byte(int32_t value) { return static_cast<uint8_t>(value); }

// The framework's GetClassObject(class id, I's interface id, out): a new component of the class.
template <class I> void GetClassObject(uint32_t classId, cRZAutoRefCount<I> &out)
{
    cIGZCOM *framework = GZCOM();
    framework->GetClassObject(classId, I::kIid, out.AsPPVoid());
}

cShaderInit *Shader(const cMaterialParser *state) { return reinterpret_cast<cShaderInit *>(state->mShader.Get()); }

// A component added to the block's pass (cShaderInit slot 9).
void AddToPass(const cMaterialParser *state, cIGZUnknown *component)
{
    Shader(state)->AddPartB(state->mPassIndex, reinterpret_cast<cIShaderObject *>(component));
}

// The material's attributes (the object a materialAttributes block made; null when the material has none).
cIMaterialAttributes *Attributes(const cMaterialParser *state)
{
    return reinterpret_cast<cIMaterialAttributes *>(state->mAttributes.Get());
}

// The cached material parser's cIBaseParser face (the virtual base of its material face).
ParserFace CachedParserFace()
{
    nGZCommandParser::cIBaseParser *const face = static_cast<cIMaterialParser *>(GetMaterialParserCached());
    return ParserFace(ParserFace::Direct{}, face);
}

// A colour channel as a byte of a packed colour: the value times 256, rounded to nearest (the float add of 49152, whose
// unit in the last place is 1/256, does the rounding), clamped to 0..255.
uint8_t ColorChannelByte(float value)
{
    const float biased = value + 49152.0f;
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof(bits));
    const uint32_t scaled = bits - 0x47400000u; // the bits of 49152.0f
    // Branch-free clamp: below zero drops to 0, above 255 sets every bit. The two tests are independent, so a value
    // around -98304 (the bits wrapping to just past 0x80000000) comes out 0xff.
    const uint32_t low = static_cast<int32_t>(scaled) < 0 ? 0u : scaled;
    const uint32_t high = static_cast<int32_t>(255u - scaled) < 0 ? 0xffu : 0u;
    return static_cast<uint8_t>(low | high);
}

// The component classes the commands make (their interfaces in sg/SGShaderControllers.h).
constexpr uint32_t kAnimColorScalarAlphaClass = 0x9cb89ab9;
constexpr uint32_t kApplyColorScalarRadianceClass = 0x0ba655e3;
constexpr uint32_t kAttributeColorScalarClass = 0x2a8b1e9b;
constexpr uint32_t kAttributeFFMaterialClass = 0x89ff754b;
constexpr uint32_t kAttributeFFTextureMatrixClass = 0x8aa6d94b;
constexpr uint32_t kAnimatedTiledTextureClass = 0x7ca91c19;
constexpr uint32_t kAnimatedTextureMatrixClass = 0x1c992c0e;

// The attribute groups "@name" values are found in (cIMaterialAttributes: the two-, three- and four-float values).
constexpr uint32_t kFloat2AttributeGroup = 0x9b5b3300;
constexpr uint32_t kFloat3AttributeGroup = 0x7b5b330c;
constexpr uint32_t kFloat4AttributeGroup = 0x5b5b331a;

// A colour attribute's alpha: three values after its colour (byte offsets of the drawn item's values).
constexpr int32_t kAlphaAfterColor = 0xc;

// The standard light types (LightTypeNames' first four values) lightRadiance accepts.
constexpr uint32_t kStandardLightTypes = 4;

// The fixed-function texture coordinate sources of ffTextureMatrix's switches (0: the geometry's own).
struct MatrixSource {
    const char *name;
    uint16_t value;
};
constexpr MatrixSource kMatrixSources[] = {
    {"cameraToGlobal", 1}, {"orientCameraToGlobal", 2}, {"orientToCamera", 3}, {"cameraToClip", 4},
    {"orientCameraToGeom", 5},
};

// ffTextureMatrix's default swizzle (one nibble per output component, x y z w: 0 1 2 3).
constexpr uint16_t kIdentitySwizzle = 0x123;

void ThrowUnlessStage(const cMaterialParser *state)
{
    cp::ThrowUnless(state->mTextureStageCascade != -1, "Bad texture stage #");
}

void ThrowUnlessFixedFunctionPass(const cMaterialParser *state)
{
    cp::ThrowUnless(state->mFixedFunctionPass, "Not in a fixed function pass section");
}

// The animation commands' target: -targetType names it; a fixed-function pass animates the stage's own matrix (target
// 0, the stage block's stage), any other pass a constant register (-targetRegister).
template <class I> void SetAnimationTarget(const cMaterialParser *state, cp::cIArguments *args, I *component)
{
    const char *const *type = args->TakeSwitchArgumentsExactly("targetType", 1);
    ThrowIfNullMaterial(type, "Must specify -targetType switch");
    const int32_t target = TargetTypeNames().Lookup(type[0]);
    if (state->mFixedFunctionPass) {
        cp::ThrowUnless(target == 0, "Must specify fixed function target in fixed function pass");
        ThrowUnlessStage(state);
        component->SetTarget(target, static_cast<uint32_t>(state->mTextureStageCascade));
    } else {
        const char *const *reg = args->TakeSwitchArgumentsExactly("targetRegister", 1);
        ThrowIfNullMaterial(reg, "Must use -targetRegister (reg) switch when destination is a constant register");
        component->SetTarget(target, static_cast<uint32_t>(ParserFace(state).EvalInt(reg[0])));
    }
}

// An animation switch's wave: the kind, the rate and the phase (its first three values).
struct Wave {
    int32_t kind;
    float rate;
    float phase;
};
Wave ParseWave(const cMaterialParser *state, const char *const *values)
{
    Wave wave;
    wave.kind = WaveNames().Lookup(values[0]);
    wave.rate = ParserFace(state).EvalFloat(values[1]);
    wave.phase = ParserFace(state).EvalFloat(values[2]);
    return wave;
}

} // namespace

// ---- the indexed value helpers ---------------------------------------------------------------------------------------

namespace {
// The flat position of the attribute "@name" names in `group`; throws when the material has no such attribute.
uint32_t AttributePosition(const char *name, cIMaterialAttributes *attributes, uint32_t group)
{
    if (!attributes) throw cp::cError("unknown attribute name");
    AttributeRef found;
    attributes->FindAttribute(&found, name, group);
    if (!found.mName) throw cp::cError("unknown attribute name");
    return found.mPosition;
}
} // namespace

void __cdecl ParseIndexedFloat2(cIndexedFloat2 *out, const char *text, cIMaterialAttributes *attributes)
{
    if (text[0] == '@') {
        out->mIndex = static_cast<int32_t>(AttributePosition(text + 1, attributes, kFloat2AttributeGroup));
        return;
    }
    float value[2];
    CachedParserFace().EvalVector2(value, text, 1);
    out->mIndex = -1;
    out->mValue[0] = value[0];
    out->mValue[1] = value[1];
}

void __cdecl ParseIndexedFloat3(cIndexedFloat3 *out, const char *text, cIMaterialAttributes *attributes)
{
    if (text[0] == '@') {
        out->mIndex = static_cast<int32_t>(AttributePosition(text + 1, attributes, kFloat3AttributeGroup));
        return;
    }
    float value[3];
    CachedParserFace().EvalVector3(value, text, 1);
    out->mIndex = -1;
    out->mValue[0] = value[0];
    out->mValue[1] = value[1];
    out->mValue[2] = value[2];
}

void __cdecl ParseIndexedColor(cIndexedFloat3 *color, cIndexedFloat *alpha, const char *text,
                               cIMaterialAttributes *attributes)
{
    if (text[0] == '@') {
        if (!attributes) throw cp::cError("unknown attribute name");
        AttributeRef found;
        attributes->FindAttribute(&found, text + 1, kFloat4AttributeGroup);
        if (found.mName) {
            color->mIndex = static_cast<int32_t>(found.mPosition);
            alpha->mIndex = static_cast<int32_t>(found.mPosition) + kAlphaAfterColor;
            return;
        }
        // A three-float attribute is a colour with a plain alpha of 1.
        attributes->FindAttribute(&found, text + 1, kFloat3AttributeGroup);
        if (!found.mName) throw cp::cError("unknown attribute name");
        color->mIndex = static_cast<int32_t>(found.mPosition);
        alpha->mIndex = -1;
        alpha->mValue = 1.0f;
        return;
    }
    float rgba[4];
    CachedParserFace().EvalColorRGBA(rgba, text);
    color->mIndex = -1;
    color->mValue[0] = rgba[0];
    color->mValue[1] = rgba[1];
    color->mValue[2] = rgba[2];
    alpha->mIndex = -1;
    alpha->mValue = rgba[3];
}

// ---- colorScalar -----------------------------------------------------------------------------------------------------

void cColorScalarCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    if (args->HasSwitch("animAlpha")) {
        // An animated alpha (and optionally a fixed colour, packed as a D3DCOLOR).
        cRZAutoRefCount<cIAnimColorScalarAlpha> component;
        GetClassObject(kAnimColorScalarAlphaClass, component);
        const char *const *a = args->TakeSwitchArgumentsExactly("animAlpha", 4);
        const Wave wave = ParseWave(State(), a);
        float range[2];
        ParserFace(State()).EvalVector2(range, a[3], 2);
        component->SetAnimation(wave.rate, wave.phase, range[0], range[1], wave.kind);
        uint32_t count = 0;
        const char *const *values = args->Positional(&count, 0, 1);
        if (count == 1) {
            float argb[4];
            const float *c = ParserFace(State()).EvalColorARGB(argb, values[0]);
            const uint32_t packed = static_cast<uint32_t>(ColorChannelByte(c[0])) << 24 |
                                    static_cast<uint32_t>(ColorChannelByte(c[1])) << 16 |
                                    static_cast<uint32_t>(ColorChannelByte(c[2])) << 8 | ColorChannelByte(c[3]);
            component->SetColor(&packed);
        }
        AddToPass(State(), component.Get());
    } else if (args->HasSwitch("lightRadiance")) {
        // A standard light's radiance at a constant register, scaled by a colour.
        cp::ThrowUnless(args->PositionalCount() == 0, "Syntax error");
        const char *const *a = args->TakeSwitchArgumentsExactly("lightRadiance", 3);
        const int32_t type = LightTypeNames().Lookup(a[0]);
        cp::ThrowUnless(static_cast<uint32_t>(type) < kStandardLightTypes, "Requires a standard light type");
        cRZAutoRefCount<cIApplyColorScalarRadiance> component;
        GetClassObject(kApplyColorScalarRadianceClass, component);
        float argb[4];
        const float *c = ParserFace(State()).EvalColorARGB(argb, a[2]);
        const float rgb[3] = {c[1], c[2], c[3]};
        const uint32_t index = ParserFace(State()).EvalUint(a[1]);
        component->SetLightRadiance(type, index, rgb);
        AddToPass(State(), component.Get());
    } else {
        // A colour and alpha, each a value or a material attribute.
        cRZAutoRefCount<cIAttributeColorScalar> component;
        GetClassObject(kAttributeColorScalarClass, component);
        uint32_t count = 0;
        const char *const *values = args->Positional(&count, 1, 2);
        cIndexedFloat3 color{-1, {0.0f, 0.0f, 0.0f}};
        cIndexedFloat alpha{-1, 0.0f};
        ParseIndexedColor(&color, &alpha, values[0], Attributes(State()));
        component->SetColor(&color, &alpha);
        if (count == 2) {
            ParseIndexedFloat(&alpha, values[1], Attributes(State()));
            component->SetAlpha(&alpha);
        }
        ParserFace face(ParserFace::Direct{}, mParser);
        if (const char *const *v = args->TakeSwitchArgumentsExactly("applyShapeColor", 1))
            component->SetColorEvent(face.EvalInt(v[0]));
        if (const char *const *v = args->TakeSwitchArgumentsExactly("applyTextureLightColor", 2)) {
            const int32_t index = face.EvalInt(v[1]);
            const int32_t position = face.EvalInt(v[0]);
            component->SetModulator(static_cast<uint32_t>(position), index);
        }
        AddToPass(State(), component.Get());
    }
    args->CheckSwitchesUsed();
}

const char *cColorScalarCommand::GetName() { return "colorScalar"; }

// ---- ffMaterialCoef --------------------------------------------------------------------------------------------------

void cFFMaterialCoefCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    ThrowUnlessFixedFunctionPass(State());
    cRZAutoRefCount<cIAttributeFFMaterial> component;
    GetClassObject(kAttributeFFMaterialClass, component);
    // One colour and alpha serve every switch (a colour switch writes both, an alpha switch the alpha).
    cIndexedFloat3 color{-1, {0.0f, 0.0f, 0.0f}};
    cIndexedFloat alpha{-1, 0.0f};
    cIMaterialAttributes *const attributes = Attributes(State());
    // "amb" goes to slot 14 and "diff" to slot 16: the component's first colour becomes cFFMaterial's +8, which the
    // device sends as D3DMATERIAL9's Ambient (scaled by 4), its second +0x18, the Diffuse.
    if (const char *const *v = args->TakeSwitchArgumentsExactly("amb", 1)) {
        ParseIndexedColor(&color, &alpha, v[0], attributes);
        component->SetAmbient(&color, &alpha);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("ambAlpha", 1)) {
        ParseIndexedFloat(&alpha, v[0], attributes);
        component->SetAmbientAlpha(&alpha);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("diff", 1)) {
        ParseIndexedColor(&color, &alpha, v[0], attributes);
        component->SetDiffuse(&color, &alpha);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("diffAlpha", 1)) {
        ParseIndexedFloat(&alpha, v[0], attributes);
        component->SetDiffuseAlpha(&alpha);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("spec", 1)) {
        ParseIndexedColor(&color, &alpha, v[0], attributes);
        component->SetSpecular(&color, &alpha);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("specAlpha", 1)) {
        ParseIndexedFloat(&alpha, v[0], attributes);
        component->SetSpecularAlpha(&alpha);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("emit", 1)) {
        ParseIndexedColor(&color, &alpha, v[0], attributes);
        component->SetEmissive(&color, &alpha);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("emitAlpha", 1)) {
        ParseIndexedFloat(&alpha, v[0], attributes);
        component->SetEmissiveAlpha(&alpha);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("specPow", 1)) {
        cIndexedFloat power{-1, 0.0f};
        ParseIndexedFloat(&power, v[0], attributes);
        component->SetPower(&power);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("applyShapeColor", 1))
        component->SetColorEvent(ParserFace(ParserFace::Direct{}, mParser).EvalInt(v[0]));
    AddToPass(State(), component.Get());
    args->CheckSwitchesUsed();
}

const char *cFFMaterialCoefCommand::GetName() { return "ffMatCoef"; }

// ---- ffTextureMatrix -------------------------------------------------------------------------------------------------

void cFFTextureMatrixCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    ThrowUnlessFixedFunctionPass(State());
    ThrowUnlessStage(State());
    cRZAutoRefCount<cIAttributeFFTextureMatrix> component;
    GetClassObject(kAttributeFFTextureMatrixClass, component);
    component->SetStage(static_cast<uint32_t>(State()->mTextureStageCascade));

    // The coordinates the matrix applies to: the first source switch given (the rest stay unused).
    uint16_t source = 0;
    for (const MatrixSource &s : kMatrixSources) {
        if (args->TakeSwitch(s.name)) {
            source = s.value;
            break;
        }
    }
    component->SetSource(source);

    if (const char *const *v = args->TakeSwitchArgumentsExactly("order", 1)) {
        // Up to four of w x y z: the source component of each output component, first in the top nibble.
        const char *order = v[0];
        const int32_t length = static_cast<int32_t>(std::strlen(order));
        cp::ThrowUnless(length != 0, "Must specify at least one component");
        cp::ThrowUnless(length <= 4, "Too many reordering components");
        uint16_t swizzle = kIdentitySwizzle;
        uint32_t mask = 0xf000;
        int32_t shift = 12;
        for (int32_t i = 0; i < length; ++i) {
            const signed char ch = static_cast<signed char>(order[i]);
            // ORIGINAL-BUG: the message's %c is given the text's address, not the offending character.
            cp::ThrowUnless(static_cast<uint32_t>(ch - 'w') <= 3, "Illegal component '%c'", order);
            swizzle = static_cast<uint16_t>((~mask & swizzle) | ((ch & 3) << shift));
            mask >>= 4;
            shift -= 4;
        }
        component->SetSwizzle(swizzle);
    }
    if (args->TakeSwitch("invert")) component->SetInvert(true);

    cIMaterialAttributes *const attributes = Attributes(State());
    if (const char *const *v = args->TakeSwitchArgumentsExactly("origin", 1)) {
        cIndexedFloat2 center{-1, {0.0f, 0.0f}};
        ParseIndexedFloat2(&center, v[0], attributes);
        component->SetCenter(&center);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("trans", 1)) {
        cIndexedFloat2 offset{-1, {0.0f, 0.0f}};
        ParseIndexedFloat2(&offset, v[0], attributes);
        component->SetTranslation(&offset);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("rot", 1)) {
        // A turn about the z axis.
        cIndexedFloat angle{-1, 0.0f};
        ParseIndexedFloat(&angle, v[0], attributes);
        const cIndexedFloat3 axis{-1, {0.0f, 0.0f, 1.0f}};
        component->SetAxisRotation(&angle, &axis);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("rot3", 2)) {
        cIndexedFloat angle{-1, 0.0f};
        ParseIndexedFloat(&angle, v[0], attributes);
        cIndexedFloat3 axis{-1, {0.0f, 0.0f, 0.0f}};
        ParseIndexedFloat3(&axis, v[1], attributes);
        component->SetAxisRotation(&angle, &axis);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("scale", 1)) {
        cIndexedFloat scale{-1, 0.0f};
        ParseIndexedFloat(&scale, v[0], attributes);
        component->SetScale(&scale);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("scalev", 1)) {
        cIndexedFloat2 scale{-1, {0.0f, 0.0f}};
        ParseIndexedFloat2(&scale, v[0], attributes);
        component->SetScaleUV(&scale);
    }
    AddToPass(State(), component.Get());
    args->CheckSwitchesUsed();
}

const char *cFFTextureMatrixCommand::GetName() { return "ffTextureMatrix"; }

// ---- texture stage states --------------------------------------------------------------------------------------------

void cFFTextureCoordsSourceCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    ThrowUnlessFixedFunctionPass(State());
    ThrowUnlessStage(State());
    const char *const *values = args->PositionalExactly(1);
    auto state = g4::cStateHeader::Make<g4::cFFTextureCoordsSourceState>(0xe);
    state.mStage = static_cast<uint32_t>(State()->mTextureStageCascade);
    state.mSource = static_cast<uint32_t>(CoordsSourceNames().Lookup(values[0]));
    Shader(State())->AddPassName(State()->mPassIndex, &state);
}

const char *cFFTextureCoordsSourceCommand::GetName() { return "ffTextureCoordsSource"; }

void cTextureTransformTypeCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    ThrowUnlessStage(State());
    uint32_t count = 0;
    const char *const *values = args->Positional(&count, 1, 2);
    auto state = g4::cStateHeader::Make<g4::cFFTextureTransformTypeState>(0x10);
    state.mStage = static_cast<uint32_t>(State()->mTextureStageCascade);
    // The count only applies to a fixed-function pass (a vertex program transforms the coordinates itself).
    state.mCount = State()->mFixedFunctionPass ? Byte(TransformCountNames().Lookup(values[0])) : 0;
    if (static_cast<int32_t>(count) > 1) state.mProjected = Byte(ProjectedNames().Lookup(values[1]));
    Shader(State())->AddPassName(State()->mPassIndex, &state);
}

const char *cTextureTransformTypeCommand::GetName() { return "textureTransformType"; }

uint8_t cTextureBlendCommand::ParseTextureArgument(const char *text)
{
    const char *colon = std::strchr(text, ':');
    if (!colon) return Byte(TextureArgumentNames().Lookup(text));
    const int32_t argument = TextureArgumentNames().Lookup(std::string(text, colon - text).c_str());
    return Byte(ArgumentModifierNames().Lookup(colon + 1) | argument);
}

void cTextureBlendCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    ThrowUnlessStage(State());
    // +0x15..+0x17 are padding the original leaves unset.
    auto state = g4::cStateHeader::Make<g4::cTextureBlendState>(0x19);
    state.mStage = static_cast<uint32_t>(State()->mTextureStageCascade);
    uint32_t count = 0;
    const char *const *values = args->Positional(&count, 4, 5);

    // Each operation's arguments: a blank-separated list of one to three texture arguments, in the order 1, 2, 0
    // (consecutive bytes from argument 1).
    cp::cArguments list;
    const auto parseArguments = [&](const char *text, uint8_t &arg1, uint8_t &arg2, uint8_t &arg0) {
        list.Parse(text, 0, 1);
        cp::ThrowUnless(list.Count() >= 1 && list.Count() <= 3, "Syntax error");
        cp::cIArguments *face = &list;
        arg1 = ParseTextureArgument(face->Argument(0));
        if (list.Count() > 1) arg2 = ParseTextureArgument(face->Argument(1));
        if (list.Count() > 2) arg0 = ParseTextureArgument(face->Argument(2));
    };
    state.mColorOp = Byte(BlendOpNames().Lookup(values[0]));
    parseArguments(values[1], state.mColorArg1, state.mColorArg2, state.mColorArg0);
    state.mAlphaOp = Byte(BlendOpNames().Lookup(values[2]));
    parseArguments(values[3], state.mAlphaArg1, state.mAlphaArg2, state.mAlphaArg0);
    if (count == 5) {
        // The result register: current (0) or temp (1).
        const uint8_t result = ParseTextureArgument(values[4]);
        state.mResultArg = result;
        cp::ThrowUnless(result == 0 || result == 1, "Bad output register");
    }
    Shader(State())->AddPassName(State()->mPassIndex, &state);
}

const char *cTextureBlendCommand::GetName() { return "textureBlend"; }

// ---- texture animations ----------------------------------------------------------------------------------------------

void cTextureTileAnimationCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cRZAutoRefCount<cIAnimatedTiledTexture> component;
    GetClassObject(kAnimatedTiledTextureClass, component);
    SetAnimationTarget(State(), args, component.Get());
    component->SetRate(ParserFace(State()).EvalFloat(args->PositionalExactly(1)[0]));
    if (const char *const *v = args->TakeSwitchArgumentsExactly("tiles", 1)) {
        float tiles[2];
        ParserFace(State()).EvalVector2(tiles, v[0], 2);
        component->SetTiles(static_cast<int32_t>(tiles[0]), static_cast<int32_t>(tiles[1]));
    }
    AddToPass(State(), component.Get());
    args->CheckSwitchesUsed();
}

const char *cTextureTileAnimationCommand::GetName() { return "textureTileAnimation"; }

void cTextureMatrixAnimationCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    cRZAutoRefCount<cIAnimatedTextureMatrix> component;
    GetClassObject(kAnimatedTextureMatrixClass, component);
    SetAnimationTarget(State(), args, component.Get());
    if (const char *const *v = args->TakeSwitchArgumentsExactly("arot", 4)) {
        const Wave wave = ParseWave(State(), v);
        float turns[2];
        ParserFace(State()).EvalVector2(turns, v[3], 2);
        component->SetRotation(wave.rate, wave.phase, turns[0], turns[1], wave.kind);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("atrans", 5)) {
        const Wave wave = ParseWave(State(), v);
        float from[2], to[2];
        ParserFace(State()).EvalVector2(from, v[3], 2);
        ParserFace(State()).EvalVector2(to, v[4], 2);
        component->SetTranslation(wave.rate, wave.phase, from, to, wave.kind);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("ascale", 4)) {
        // A uniform scale: each end used for both axes.
        const Wave wave = ParseWave(State(), v);
        float range[2];
        ParserFace(State()).EvalVector2(range, v[3], 2);
        const float from[2] = {range[0], range[0]};
        const float to[2] = {range[1], range[1]};
        component->SetScale(wave.rate, wave.phase, from, to, wave.kind);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("ascalev", 5)) {
        const Wave wave = ParseWave(State(), v);
        float from[2], to[2];
        ParserFace(State()).EvalVector2(from, v[3], 2);
        ParserFace(State()).EvalVector2(to, v[4], 2);
        component->SetScale(wave.rate, wave.phase, from, to, wave.kind);
    }
    if (const char *const *v = args->TakeSwitchArgumentsExactly("aorigin", 1)) {
        float center[2];
        ParserFace(State()).EvalVector2(center, v[0], 2);
        component->SetCenter(center);
    }
    AddToPass(State(), component.Get());
    args->CheckSwitchesUsed();
}

const char *cTextureMatrixAnimationCommand::GetName() { return "textureMatrixAnimation"; }

// ---- stage -----------------------------------------------------------------------------------------------------------

void cStageCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    static constexpr BlockChild kChildren[] = {
        &NewChild<cTextureCommand>, // texture (replaces the game vtable 0xe7a55c)
        &NewChild<cFFTextureCoordsSourceCommand>, // ffTextureCoordsSource (replaces the game vtable 0xe7a998)
        &NewChild<cTextureAddressingCommand>, // textureAddressing (replaces the game vtable 0xe7b0b0)
        &NewChild<cTextureFilterHintCommand>, // textureFilterHint (replaces the game vtable 0xe7b134)
        &NewChild<cTextureFilterCommand>, // textureFilter (replaces the game vtable 0xe7b1a4)
        &NewChild<cTextureMipFilterHintCommand>, // textureMIPFilterHint (replaces the game vtable 0xe7b1e0)
        &NewChild<cTextureMipFilterCommand>, // textureMIPFilter (replaces the game vtable 0xe7b224)
        &NewChild<cFFTextureMatrixCommand>, // ffTextureMatrix (replaces the game vtable 0xe7aa5c)
        &NewChild<cTextureTransformTypeCommand>, // textureTransformType (replaces the game vtable 0xe7ab64)
        &NewChild<cTextureBlendCommand>, // textureBlend (replaces the game vtable 0xe7b264)
    };
    AddChildren(kChildren, std::size(kChildren));
}

void cStageCommand::Execute(cp::cIArguments *args)
{
    ParserFace(State()).PushOpenBlock(this);
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->Count() == 1, "Wrong number of arguments");
    cp::ThrowUnless(State()->mInStage == 0, "Nested stage block");
    cp::ThrowUnless(State()->mHasPixelProgram == 0, "Cannot use texture stage state cascade with a pixel program");
    State()->mInStage = 1;
    // The next stage of the cascade, and the block's one sampler.
    ++State()->mTextureStageCascade;
    State()->mSamplerCount = 1;
    State()->mSamplers[0] = static_cast<uint32_t>(State()->mTextureStageCascade);
}

const char *cStageCommand::GetName() { return "stage"; }

void cStageCommand::EndBlock()
{
    State()->mInStage = 0;
    State()->mSamplerCount = 0;
}

} // namespace nGZSceneGraph
