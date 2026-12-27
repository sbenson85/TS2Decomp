#include "gz/MaterialPassCommands.h"
#include "sg/cMaterialParser.h"

#include "game/owned.h"
#include "gz/CommandParser.h" // EnumTable, ThrowUnless, cError
#include "gz/GraphicServices.h" // GetCurrentDeviceEnum
#include "gz/RenderStates.h"
#include "gz/cArguments.h"
#include "gz/cDeviceEnum.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesE.h" // GetMaterialParserCached
#include "rz/StaticGetters.h" // GZCOM
#include "sg/MaterialParserFunctions.h" // VertexUsageNames, LightTypeNames
#include "sg/cMaterialAttributes.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cShaderInit.h"
#include "sg/cTextureManager.h"

#include "game/vtable.h"

#include <cstring>

// The name tables the pass commands look their names up in (NameValueTable statics the image's start-up fills).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f69c0); // vertex element types
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f69e4); // render target kinds (the context's own surfaces)
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f69f0); // viewport modes
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a08); // fixed-function colour sources
TS2_OWNED_STATIC(float, 10f6b94)[4];                    // the clear colour a renderTarget starts with

namespace nGZSceneGraph {

namespace cp = nGZCommandParser;
namespace g4 = nGZGraphic4;

namespace {

nGZCommandParser::EnumTable &VertexElementTypeNames() { return ts2_rva_10f69c0; }
nGZCommandParser::EnumTable &RenderTargetKindNames() { return ts2_rva_10f69e4; }
nGZCommandParser::EnumTable &ViewportModeNames() { return ts2_rva_10f69f0; }
nGZCommandParser::EnumTable &ColorSourceNames() { return ts2_rva_10f6a08; }
const float (&DefaultClearColor())[4] { return ts2_rva_10f6b94; }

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

// The cached material parser's cIBaseParser face (the virtual base of its material face).
ParserFace CachedParserFace()
{
    nGZCommandParser::cIBaseParser *const face = static_cast<cIMaterialParser *>(GetMaterialParserCached());
    return ParserFace(ParserFace::Direct{}, face);
}

// The component classes the commands make (their interfaces in sg/SGShaderControllers.h).
constexpr uint32_t kFFDepthOffsetClass = 0xcd30a7c0;
constexpr uint32_t kApplyNonStandardLightStateClass = 0x4c168c03;
constexpr uint32_t kAttributeFFScaleModelToViewTransformClass = 0xab94424b;
constexpr uint32_t kApplyFFLightStatesClass = 0xec0819ae;
constexpr uint32_t kApplyRenderTargetClass = 0xec181829;
constexpr uint32_t kRenderTargetTextureClass = 0x2b96cc2b;

// The attribute group "@name" values are found in (cIMaterialAttributes' float values).
constexpr uint32_t kFloatAttributeGroup = 0xbb22dd17;

// cIDeviceEnum::HasProcessingCap's non-power-of-two texture caps: any size, and sizes with conditions.
constexpr uint32_t kCapNonPow2Textures = 9;
constexpr uint32_t kCapNonPow2Conditional = 10;

// The texture manager's flags for a render target texture the renderTarget command adds.
constexpr uint32_t kRenderTargetTextureFlags = 5;

// cIApplyRenderTarget's viewport modes: the target's own, and a render target texture's whole surface.
constexpr uint8_t kViewportTarget = 0;
constexpr uint8_t kViewportTexture = 2;

// The state of a shader that cannot be built yet: a texture it names is not created (the shader block retries it).
constexpr int32_t kBlockShaderNotReady = 6;

// renderTarget's defaults for a new texture's switches.
constexpr int32_t kDefaultFormatBits = 0x10;
constexpr uint32_t kDefaultColorSurfaces = 1;

} // namespace

// ---- the scale helper ------------------------------------------------------------------------------------------------

void __cdecl ParseIndexedFloat(cIndexedFloat *out, const char *text, cIMaterialAttributes *attributes)
{
    if (text[0] != '@') {
        const float value = CachedParserFace().EvalFloat(text);
        out->mIndex = -1;
        out->mValue = value;
        return;
    }
    if (!attributes) throw cp::cError("unknown attribute name");
    AttributeRef found;
    attributes->FindAttribute(&found, text + 1, kFloatAttributeGroup);
    if (!found.mName) throw cp::cError("unknown attribute name");
    out->mIndex = static_cast<int32_t>(found.mPosition);
}

// ---- components ------------------------------------------------------------------------------------------------------

void cFFDepthOffsetCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    const int32_t offset = ParserFace(State()).EvalInt(args->PositionalExactly(1)[0]);
    cRZAutoRefCount<cIFFDepthOffset> component;
    GetClassObject(kFFDepthOffsetClass, component);
    component->SetOffset(offset);
    AddToPass(State(), component.Get());
    args->CheckSwitchesUsed();
}

const char *cFFDepthOffsetCommand::GetName() { return "ffDepthOffset"; }

void cNonStandardLightCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    cRZAutoRefCount<cIApplyNonStandardLightState> component;
    GetClassObject(kApplyNonStandardLightStateClass, component);
    const char *const *values = args->PositionalExactly(2);
    const uint32_t value = ParserFace(State()).EvalUint(values[1]);
    const int32_t type = LightTypeNames().Lookup(values[0]);
    component->SetLightState(type, value);
    AddToPass(State(), component.Get());
}

const char *cNonStandardLightCommand::GetName() { return "nonStandardLight"; }

void cFFIdentityModelTransformCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->Count() == 1, "Wrong number of arguments");
    cp::ThrowUnless(State()->mFixedFunctionPass, "Not in a fixed function pass section");
    // The transform component the pass block added to a fixed-function pass. The original does not check for null (a
    // fixed-function pass always has one).
    cRZAutoRefCount<cIFFApplyTransforms> transforms;
    Shader(State())->PartBIs(State()->mPassIndex, cIFFApplyTransforms::kIid, transforms.AsPPVoid());
    transforms->SetUseItemTransform(false);
}

const char *cFFIdentityModelTransformCommand::GetName() { return "ffIdentityModelTransform"; }

void cFFScaleModelTransformCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(State()->mFixedFunctionPass, "Not in a fixed function pass section");
    cRZAutoRefCount<cIAttributeFFScaleModelToViewTransform> component;
    GetClassObject(kAttributeFFScaleModelToViewTransformClass, component);
    const char *const *values = args->PositionalExactly(1);
    cIndexedFloat scale{-1, 0.0f};
    // The material's attributes (the object a materialAttributes block made).
    cIMaterialAttributes *attributes = reinterpret_cast<cIMaterialAttributes *>(State()->mAttributes.Get());
    ParseIndexedFloat(&scale, values[0], attributes);
    component->SetScale(&scale);
    AddToPass(State(), component.Get());
    args->CheckSwitchesUsed();
}

const char *cFFScaleModelTransformCommand::GetName() { return "ffScaleModelTransform"; }

// ---- render states ---------------------------------------------------------------------------------------------------

void cFFLightingCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    auto state = g4::cStateHeader::Make<g4::cFFLightingState>(9);
    state.mEnabled = 1;
    state.mLocalViewer = 1;
    state.mNormalizeNormals = 0;
    if (const char *const *v = args->TakeSwitchArgumentsExactly("enable", 1)) state.mEnabled = ParserFace(State()).EvalBool(v[0]);
    if (const char *const *v = args->TakeSwitchArgumentsExactly("localViewer", 1))
        state.mLocalViewer = ParserFace(State()).EvalBool(v[0]);
    if (const char *const *v = args->TakeSwitchArgumentsExactly("normalizeNormals", 1))
        state.mNormalizeNormals = ParserFace(State()).EvalBool(v[0]);
    Shader(State())->AddPassName(State()->mPassIndex, &state);
    if (state.mEnabled) {
        // Lit fixed-function passes also apply the lights.
        cp::ThrowUnless(State()->mFixedFunctionPass, "Not in a fixed function pass section");
        cRZAutoRefCount<cIApplyFFLightStates> lights;
        GetClassObject(kApplyFFLightStatesClass, lights);
        AddToPass(State(), lights.Get());
    }
    args->CheckSwitchesUsed();
}

const char *cFFLightingCommand::GetName() { return "ffLighting"; }

void cFFPerVertexColorCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    cp::ThrowUnless(State()->mBlock == 3 || State()->mFixedFunctionPass, "Not in a fixed function pass section");
    auto state = g4::cStateHeader::Make<g4::cFFPerVertexColorState>(0xd);
    state.mEnabled = 1;
    state.mAmbientSource = 0;
    state.mDiffuseSource = 1;
    state.mSpecularSource = 2;
    state.mEmissiveSource = 0;
    if (const char *const *v = args->TakeSwitchArgumentsExactly("enable", 1)) state.mEnabled = ParserFace(State()).EvalBool(v[0]);
    if (const char *const *v = args->TakeSwitchArgumentsExactly("amb", 1)) state.mAmbientSource = Byte(ColorSourceNames().Lookup(v[0]));
    if (const char *const *v = args->TakeSwitchArgumentsExactly("diff", 1)) state.mDiffuseSource = Byte(ColorSourceNames().Lookup(v[0]));
    if (const char *const *v = args->TakeSwitchArgumentsExactly("spec", 1)) state.mSpecularSource = Byte(ColorSourceNames().Lookup(v[0]));
    if (const char *const *v = args->TakeSwitchArgumentsExactly("emit", 1)) state.mEmissiveSource = Byte(ColorSourceNames().Lookup(v[0]));
    AddState(&state);
    args->CheckSwitchesUsed();
}

const char *cFFPerVertexColorCommand::GetName() { return "ffPerVertexColor"; }

// ---- the output vertex format ----------------------------------------------------------------------------------------

void cOutputVertexFormatCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    uint32_t count = 0;
    const char *const *values = args->Positional(&count, 2, 3);
    OutputVertexElement element;
    element.a = static_cast<uint32_t>(VertexElementTypeNames().Lookup(values[0]));
    element.b = static_cast<uint32_t>(VertexUsageNames().Lookup(values[1]));
    element.c = count == 3 ? Byte(ParserFace(State()).EvalInt(values[2])) : 0;
    State()->mOutputVertexFormat.push_back(element);
}

const char *cOutputVertexFormatCommand::GetName() { return "outVertexFormat"; }

// ---- render targets --------------------------------------------------------------------------------------------------

void cRenderTargetCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    cRZAutoRefCount<cIApplyRenderTarget> apply;
    GetClassObject(kApplyRenderTargetClass, apply);
    const char *const name = args->PositionalExactly(1)[0];

    float clear[4];
    std::memcpy(clear, DefaultClearColor(), sizeof(clear));
    const char *const *clearColor = args->TakeSwitchArgumentsExactly("clearColor", 1);
    if (clearColor) {
        float parsed[4];
        std::memcpy(clear, ParserFace(State()).EvalColorRGBA(parsed, clearColor[0]), sizeof(clear));
    }
    apply->SetClearColor(clearColor != nullptr, clear);
    if (const char *const *v = args->TakeSwitchArgumentsExactly("clearDepthStencil", 2)) {
        const float depth = ParserFace(State()).EvalFloat(v[0]);
        apply->SetClearDepth(true, depth, static_cast<uint32_t>(ParserFace(State()).EvalInt(v[1])));
    } else {
        apply->SetClearDepth(false, 0.0f, 0);
    }
    uint32_t surface = 0;
    if (const char *const *v = args->TakeSwitchArgumentsExactly("surfaceIndex", 1))
        surface = static_cast<uint32_t>(ParserFace(State()).EvalInt(v[0]));

    int32_t kind = 0;
    if (RenderTargetKindNames().TryLookup(name, &kind)) {
        // One of the context's own surfaces.
        apply->SetTarget(static_cast<uint32_t>(kind), surface);
        apply->SetViewportMode(kViewportTarget);
    } else {
        // A render target texture, made the first time a material names it.
        const char *const *ratio = args->TakeSwitchArgumentsExactly("ratio", 1);
        const char *const *fixed = args->TakeSwitchArgumentsExactly("fixed", 1);
        const char *const *bppHint = args->TakeSwitchArgumentsExactly("bppHint", 1);
        const char *const *alphaBitsHint = args->TakeSwitchArgumentsExactly("alphaBitsHint", 1);
        const char *const *reqStencilBits = args->TakeSwitchArgumentsExactly("reqStencilBits", 1);
        const char *const *numColorSurfaces = args->TakeSwitchArgumentsExactly("numColorSurfaces", 1);
        const char *const *allocateDepthBuffer = args->TakeSwitchArgumentsExactly("allocateDepthBuffer", 1);
        if (!TextureManager()->Has(name)) {
            cp::ThrowUnless(ratio || fixed, "Missing -ratio/-fixed switch");
            cp::ThrowUnless(!ratio || !fixed, "Conflicting -ratio/-fixed switches");
            ParserFace face(State());
            const int32_t formatBits = bppHint ? static_cast<int32_t>(face.EvalUint(bppHint[0])) : kDefaultFormatBits;
            const int32_t alphaBits = alphaBitsHint ? static_cast<int32_t>(face.EvalUint(alphaBitsHint[0])) : 0;
            const int32_t stencilBits = reqStencilBits ? static_cast<int32_t>(face.EvalUint(reqStencilBits[0])) : 0;
            const uint32_t colorSurfaces = numColorSurfaces ? face.EvalUint(numColorSurfaces[0]) : kDefaultColorSurfaces;
            const bool depth = allocateDepthBuffer ? face.EvalBool(allocateDepthBuffer[0]) : true;
            const uint32_t flags = depth ? cRenderTargetTexture::kFlagDepth : 0;
            cRZAutoRefCount<cIRenderTargetTexture> texture;
            GetClassObject(kRenderTargetTextureClass, texture);
            float size[2];
            if (!ratio) {
                ParserFace(State()).EvalVector2(size, fixed[0], 2);
                texture->Create(static_cast<int32_t>(size[0]), static_cast<int32_t>(size[1]), formatBits, alphaBits,
                                stencilBits, colorSurfaces, clear, flags);
            } else {
                // A size of the display's needs textures of any size.
                const bool anySize =
                    static_cast<g4::cIDeviceEnum *>(g4::GetCurrentDeviceEnum())->HasProcessingCap(kCapNonPow2Textures);
                const bool conditional =
                    static_cast<g4::cIDeviceEnum *>(g4::GetCurrentDeviceEnum())->HasProcessingCap(kCapNonPow2Conditional);
                if (!anySize && !conditional) {
                    State()->mBlock = kBlockShaderNotReady;
                    return;
                }
                ParserFace(State()).EvalVector2(size, ratio[0], 2);
                texture->CreateRelative(size[0], size[1], formatBits, alphaBits, stencilBits, colorSurfaces, clear, flags);
            }
            TextureManager()->Add(texture.Get(), name, kRenderTargetTextureFlags);
        }
        cTextureHandle handle(name);
        cIGZUnknown *found = handle.Get();
        cRZAutoRefCount<cIRenderTargetTexture> target;
        if (!found->QueryInterface(cIRenderTargetTexture::kIid, target.AsPPVoid()) || !target->IsCreated()) {
            State()->mBlock = kBlockShaderNotReady;
            return;
        }
        apply->SetTexture(name, surface);
        apply->SetViewportMode(kViewportTexture);
    }

    if (const char *const *v = args->TakeSwitchArgumentsExactly("setViewport", 1))
        apply->SetViewportMode(Byte(ViewportModeNames().Lookup(v[0])));
    if (args->TakeSwitch("undo")) apply->SetRestore(true);
    args->CheckSwitchesUsed();
    if (State()->mBlock == 3)
        Shader(State())->AddObject(reinterpret_cast<cIShaderObject *>(apply.Get()));
    else
        AddToPass(State(), apply.Get());
}

const char *cRenderTargetCommand::GetName() { return "renderTarget"; }

} // namespace nGZSceneGraph
