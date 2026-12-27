#include "gz/MaterialStateCommands.h"
#include "sg/cMaterialParser.h"

#include "game/owned.h"
#include "gz/CommandParser.h" // EnumTable, ThrowUnless
#include "gz/MaterialCommandThrowers.h"
#include "gz/RenderStates.h"
#include "gz/TextureSamplerCapsDX.h"
#include "gz/cArguments.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/SGShaderControllers.h"
#include "sg/cShaderInit.h"
#include "sg/cTextureImage.h" // cITexture

#include "game/vtable.h"

#include <cstring>

// The name tables the commands look their names up in (NameValueTable statics the image's start-up fills).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a38); // cull modes
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a44); // fill modes
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a50); // shading modes
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a5c); // blend sources
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a68); // blend destinations
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a74); // blend operations
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a80); // alpha test functions
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a8c); // depth test functions
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6a98); // forced depth test fail conditions
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6aa4); // stencil functions
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6ab0); // stencil operations
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6abc); // fog modes
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6ac8); // texture addressing modes
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6ad4); // texture coordinate interpolation flags
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6ae0); // texture filters
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6aec); // mip filters

namespace nGZSceneGraph {

namespace cp = nGZCommandParser;
namespace g4 = nGZGraphic4;

namespace {

nGZCommandParser::EnumTable &CullModeNames() { return ts2_rva_10f6a38; }
nGZCommandParser::EnumTable &FillModeNames() { return ts2_rva_10f6a44; }
nGZCommandParser::EnumTable &ShadingNames() { return ts2_rva_10f6a50; }
nGZCommandParser::EnumTable &BlendSourceNames() { return ts2_rva_10f6a5c; }
nGZCommandParser::EnumTable &BlendDestNames() { return ts2_rva_10f6a68; }
nGZCommandParser::EnumTable &BlendOpNames() { return ts2_rva_10f6a74; }
nGZCommandParser::EnumTable &AlphaFunctionNames() { return ts2_rva_10f6a80; }
nGZCommandParser::EnumTable &DepthFunctionNames() { return ts2_rva_10f6a8c; }
nGZCommandParser::EnumTable &FailConditionNames() { return ts2_rva_10f6a98; }
nGZCommandParser::EnumTable &StencilFunctionNames() { return ts2_rva_10f6aa4; }
nGZCommandParser::EnumTable &StencilOpNames() { return ts2_rva_10f6ab0; }
nGZCommandParser::EnumTable &FogModeNames() { return ts2_rva_10f6abc; }
nGZCommandParser::EnumTable &AddressingNames() { return ts2_rva_10f6ac8; }
nGZCommandParser::EnumTable &InterpolationNames() { return ts2_rva_10f6ad4; }
nGZCommandParser::EnumTable &FilterNames() { return ts2_rva_10f6ae0; }
nGZCommandParser::EnumTable &MipFilterNames() { return ts2_rva_10f6aec; }

uint8_t Byte(int32_t value) { return static_cast<uint8_t>(value); }

// The framework object's slot 3: GetClassObject(class id, interface id, out).
void GetClassObject(uint32_t classId, uint32_t iid, UnknownRef &out)
{
    cIGZCOM *framework = GZCOM();
    void **slot = out.AsPPVoid();
    framework->GetClassObject(classId, iid, slot);
}

cShaderInit *Shader(const cMaterialParser *state) { return reinterpret_cast<cShaderInit *>(state->mShader.Get()); }

// The two shader components the pass commands build (class ids; their interfaces are below).
constexpr uint32_t kForceDepthTestFailConditionClass = 0xad081810;
constexpr uint32_t kForceDepthTestFailConditionIid = 0x4d0817c1;   // cIApplyForceDepthTestFailCondition
constexpr uint32_t kStencilForOverlappingReflectionsClass = 0x6df17b6f;
constexpr uint32_t kStencilForOverlappingReflectionsIid = 0x6df17b79; // cIApplyStencilStateForOverlappingReflections

// The kinds of nGZSceneGraph::cITexture (slot 5) the filter hints fit to.
constexpr uint32_t kTexture2D = 4;
constexpr uint32_t kTextureCube = 6;
constexpr uint32_t kRenderTargetTexture = 7;

// The state of a shader that cannot be built yet: a texture it names is not created (the shader block retries it).
constexpr int32_t kBlockShaderNotReady = 6;

// A filter and a mip filter state fitted to the texture's device texture by its kind (2D and render targets the 2D
// fit, cubes the cube fit, anything else left as it is).
void FitToTexture(cITexture *texture, g4::cTextureFilterState *filter, g4::cTextureMipFilterState *mip)
{
    const uint32_t kind = texture->GetKind();
    if (kind == kTexture2D || kind == kRenderTargetTexture)
        g4::FitTextureSamplerStates(filter, mip, texture->GetDeviceTexture(0));
    else if (kind == kTextureCube)
        g4::FitCubeTextureSamplerStates(filter, mip, texture->GetDeviceTexture(0));
}

// The texture of one of the block's samplers, restored; null (and the shader marked not ready) when its device texture
// is not created. Throws when no texture was set for the sampler.
cITexture *ReadyTexture(cMaterialParser *state, uint32_t sampler)
{
    void *texture = Shader(state)->TextureOf(state->mPassIndex, sampler);
    ThrowIfNullTexture(texture, "No texture has been set for the current sampler");
    cITexture *ready = static_cast<cITexture *>(texture);
    ready->Restore();
    if (!ready->IsCreated()) {
        state->mBlock = kBlockShaderNotReady;
        return nullptr;
    }
    return ready;
}

} // namespace

void cMaterialStateCommand::AddState(const void *state)
{
    cMaterialParser *fields = State();
    if (fields->mBlock == 3)
        Shader(fields)->AddName(state);
    else
        Shader(fields)->AddPassName(fields->mPassIndex, state);
}

// ---- one name from a table --------------------------------------------------------------------------------------------

void cCullModeCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(1);
    auto state = g4::cStateHeader::Make<g4::cCullModeState>(4);
    state.mMode = Byte(CullModeNames().Lookup(values[0]));
    AddState(&state);
}

const char *cCullModeCommand::GetName() { return "cullmode"; }

void cFillModeCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(1);
    auto state = g4::cStateHeader::Make<g4::cFillModeState>(5);
    state.mMode = Byte(FillModeNames().Lookup(values[0]));
    AddState(&state);
}

const char *cFillModeCommand::GetName() { return "fillmode"; }

void cShadingCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(1);
    auto state = g4::cStateHeader::Make<g4::cShadingState>(6);
    state.mMode = Byte(ShadingNames().Lookup(values[0]));
    AddState(&state);
}

const char *cShadingCommand::GetName() { return "shading"; }

void cAlphaTestFunctionCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(1);
    auto state = g4::cStateHeader::Make<g4::cAlphaTestFunction>(0x13);
    state.mFunction = Byte(AlphaFunctionNames().Lookup(values[0]));
    AddState(&state);
}

const char *cAlphaTestFunctionCommand::GetName() { return "alphaTestFunction"; }

void cDepthTestFunctionCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(1);
    auto state = g4::cStateHeader::Make<g4::cDepthTestFunction>(0x15);
    state.mFunction = Byte(DepthFunctionNames().Lookup(values[0]));
    AddState(&state);
}

const char *cDepthTestFunctionCommand::GetName() { return "depthTestFunction"; }

// ---- switches and values ----------------------------------------------------------------------------------------------

void cColorWriteEnableCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    auto state = g4::cStateHeader::Make<g4::cColorWriteEnableState>(7);
    // One byte per render target, every channel on.
    uint8_t masks[4] = {0x0f, 0x0f, 0x0f, 0x0f};
    struct Channel {
        const char *name;
        uint8_t keepWhenOff; // the byte's other channels
    };
    static constexpr Channel kChannels[] = {{"red", 0xfe}, {"green", 0xfd}, {"blue", 0xfb}, {"alpha", 0xf7}};
    for (const Channel &channel : kChannels) {
        uint32_t count = 0;
        const char *const *values = args->TakeSwitchArguments(channel.name, &count, 0, 0x7fffffff);
        for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
            const bool on = ParserFace(State()).EvalBool(values[i]);
            // Values past the fourth are evaluated and dropped (the original writes them past its four masks; not
            // reproduced).
            if (i < 4) masks[i] &= on ? 0x0f : channel.keepWhenOff;
        }
    }
    std::memcpy(state.mMasks.target, masks, sizeof(masks));
    args->CheckSwitchesUsed();
    AddState(&state);
}

const char *cColorWriteEnableCommand::GetName() { return "colorWriteEnable"; }

void cAlphaBlendCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(5);
    auto state = g4::cStateHeader::Make<g4::cAlphaBlendState>(0x11);
    state.mEnabled = 1;
    state.mSource = 1;
    state.mDest = 0;
    state.mOperation = 0;
    const int32_t colorSource = BlendSourceNames().Lookup(values[0]);
    const int32_t colorDest = BlendDestNames().Lookup(values[1]);
    const int32_t operation = BlendOpNames().Lookup(values[2]);
    const int32_t alphaSource = BlendSourceNames().Lookup(values[3]);
    const int32_t alphaDest = BlendDestNames().Lookup(values[4]);
    cp::ThrowUnless(colorSource != alphaSource, "Syntax error");
    state.mSource = Byte(colorSource == 0 ? colorDest : alphaDest);
    state.mDest = Byte(alphaSource == 1 ? alphaDest : colorDest);
    state.mOperation = Byte(operation);
    if (state.mOperation == 1 && colorSource == 1) state.mOperation = 2;
    AddState(&state);
}

const char *cAlphaBlendCommand::GetName() { return "alphaBlend"; }

void cAlphaTestCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(2);
    auto state = g4::cStateHeader::Make<g4::cAlphaTestState>(0x12);
    state.mEnabled = ParserFace(State()).EvalBool(values[0]);
    state.mReference = Byte(ParserFace(State()).EvalInt(values[1]));
    AddState(&state);
}

const char *cAlphaTestCommand::GetName() { return "alphaTest"; }

void cDepthTestCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    auto state = g4::cStateHeader::Make<g4::cDepthTestState>(0x14);
    state.mTestEnabled = 1;
    state.mWriteEnabled = 1;
    const char *const *values = args->PositionalExactly(1);
    state.mTestEnabled = ParserFace(State()).EvalBool(values[0]);
    if (const char *const *write = args->TakeSwitchArgumentsExactly("enableDepthWrite", 1))
        state.mWriteEnabled = ParserFace(State()).EvalBool(write[0]);
    args->CheckSwitchesUsed();
    AddState(&state);
}

const char *cDepthTestCommand::GetName() { return "depthTest"; }

void cStencilCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    auto state = g4::cStateHeader::Make<g4::cStencilState>(0x16);
    state.mEnabled = ParserFace(State()).EvalBool(args->PositionalExactly(1)[0]);
    state.mWriteMask = 0xffffffff;
    if (const char *const *mask = args->TakeSwitchArgumentsExactly("writeMask", 1))
        state.mWriteMask = ParserFace(State()).EvalUint(mask[0]);
    args->CheckSwitchesUsed();
    AddState(&state);
}

const char *cStencilCommand::GetName() { return "stencil"; }

void cStencilFunctionCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    auto state = g4::cStateHeader::Make<g4::cStencilFunctionState>(0x17);
    state.mFunction = 7;
    state.mReference = 0;
    state.mMask = 0xffffffff;
    state.mFunction = Byte(StencilFunctionNames().Lookup(args->PositionalExactly(1)[0]));
    if (const char *const *reference = args->TakeSwitchArgumentsExactly("refValue", 1))
        state.mReference = ParserFace(State()).EvalUint(reference[0]);
    if (const char *const *mask = args->TakeSwitchArgumentsExactly("mask", 1))
        state.mMask = ParserFace(State()).EvalUint(mask[0]);
    args->CheckSwitchesUsed();
    AddState(&state);
}

const char *cStencilFunctionCommand::GetName() { return "stencilFunction"; }

void cStencilOperationCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    auto state = g4::cStateHeader::Make<g4::cStencilOperationState>(0x18);
    // All three default to 0 (the original leaves the two failure operations uninitialised; not reproduced).
    state.mFailOp = 0;
    state.mDepthFailOp = 0;
    state.mPassOp = 0;
    if (const char *const *op = args->TakeSwitchArgumentsExactly("onFail", 1))
        state.mFailOp = Byte(StencilOpNames().Lookup(op[0]));
    if (const char *const *op = args->TakeSwitchArgumentsExactly("onDepthTestFail", 1))
        state.mDepthFailOp = Byte(StencilOpNames().Lookup(op[0]));
    if (const char *const *op = args->TakeSwitchArgumentsExactly("onPass", 1))
        state.mPassOp = Byte(StencilOpNames().Lookup(op[0]));
    args->CheckSwitchesUsed();
    AddState(&state);
}

const char *cStencilOperationCommand::GetName() { return "stencilOperation"; }

void cMaterialFogCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(8);
    auto state = g4::cStateHeader::Make<g4::cFogState>(8);
    state.mEnabled = 0;
    state.mRangeFog = 1;
    state.mTableFog = 0;
    state.mMode = 0;
    state.mColor = {0.0f, 0.0f, 0.0f}; // a zeroed static of the image (0x10f6ba4, never written)
    state.mStart = 0.0f;
    state.mEnd = 1.0f;
    state.mDensity = 2.0f;
    ParserFace face(State());
    state.mEnabled = face.EvalBool(values[0]);
    state.mRangeFog = face.EvalBool(values[1]);
    state.mTableFog = face.EvalBool(values[2]);
    state.mMode = Byte(FogModeNames().Lookup(values[3]));
    g4::Float3 color;
    state.mColor = *reinterpret_cast<const g4::Float3 *>(face.EvalVector3(&color.x, values[4], 1));
    state.mStart = face.EvalFloat(values[5]);
    state.mEnd = face.EvalFloat(values[6]);
    state.mDensity = face.EvalFloat(values[7]);
    AddState(&state);
}

const char *cMaterialFogCommand::GetName() { return "fog"; }

void cAddSpecularCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(1);
    auto state = g4::cStateHeader::Make<g4::cSpecularAddState>(0x1b);
    state.mEnabled = ParserFace(State()).EvalBool(values[0]);
    AddState(&state);
}

const char *cAddSpecularCommand::GetName() { return "addSpecular"; }

void cTexCoordInterpolationCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    uint32_t count = 0;
    const char *const *values = args->Positional(&count, 1, 5);
    auto state = g4::cStateHeader::Make<g4::cTexCoordInterpolationState>(0x1d);
    state.mTexCoordSet = 0;
    state.mInterpolation = 0;
    state.mTexCoordSet = Byte(static_cast<int32_t>(ParserFace(State()).EvalUint(values[0])));
    const int32_t n = static_cast<int32_t>(count);
    if (n > 1) state.mInterpolation = Byte(InterpolationNames().Lookup(values[1]));
    if (n > 2) state.mInterpolation |= Byte(InterpolationNames().Lookup(values[2]));
    if (n > 3) state.mInterpolation |= Byte(InterpolationNames().Lookup(values[3]));
    if (n > 4) state.mInterpolation |= Byte(InterpolationNames().Lookup(values[4]));
    AddState(&state);
}

const char *cTexCoordInterpolationCommand::GetName() { return "texCoordInterpolation"; }

// ---- the pass components ----------------------------------------------------------------------------------------------

void cForceDepthTestFailConditionCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->PositionalCount() == 1, "Wrong number of non-switch arguments");
    cp::ThrowUnless(args->SwitchCount() == 1, "Wrong number of switch arguments");
    UnknownRef component;
    GetClassObject(kForceDepthTestFailConditionClass, kForceDepthTestFailConditionIid, component);
    const char *const *values = args->PositionalExactly(1);
    // cIApplyForceDepthTestFailCondition slot 14: the condition (SetCondition, stored at +0x10).
    auto *condition = reinterpret_cast<cIApplyForceDepthTestFailCondition *>(component.Get());
    condition->SetCondition(FailConditionNames().Lookup(values[0]));
    if (const char *const *otherwise = args->TakeSwitchArgumentsExactly("else", 1)) {
        // Slot 15: the depth function otherwise (SetElse, stored at +0x14).
        condition->SetElse(DepthFunctionNames().Lookup(otherwise[0]));
    }
    args->CheckSwitchesUsed();
    Shader(State())->AddPartB(State()->mPassIndex, reinterpret_cast<cIShaderObject *>(component.Get()));
}

const char *cForceDepthTestFailConditionCommand::GetName() { return "forceDepthTestFailCondition"; }

void cApplyStencilStateForOverlappingReflectionsCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of non-switch arguments");
    cp::ThrowUnless(args->SwitchCount() == 0, "Wrong number of switch arguments");
    UnknownRef component;
    GetClassObject(kStencilForOverlappingReflectionsClass, kStencilForOverlappingReflectionsIid, component);
    args->CheckSwitchesUsed();
    Shader(State())->AddPartB(State()->mPassIndex, reinterpret_cast<cIShaderObject *>(component.Get()));
}

const char *cApplyStencilStateForOverlappingReflectionsCommand::GetName()
{
    return "applyStencilStateForOverlappingReflections";
}

// ---- the sampler commands ---------------------------------------------------------------------------------------------

void cTextureAddressingCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    cp::ThrowUnless(State()->mSamplerCount != 0, "Bad sampler reg");
    uint32_t count = 0;
    const char *const *values = args->Positional(&count, 1, 3);
    auto state = g4::cStateHeader::Make<g4::cTextureAddressingState>(0x1c);
    state.mSampler = 0;
    state.mAddressU = 0;
    state.mAddressV = 0;
    state.mAddressW = 0;
    state.mAddressU = Byte(AddressingNames().Lookup(values[0]));
    if (static_cast<int32_t>(count) > 1) state.mAddressV = Byte(AddressingNames().Lookup(values[1]));
    if (static_cast<int32_t>(count) > 2) state.mAddressW = Byte(AddressingNames().Lookup(values[2]));
    for (uint32_t i = 0; i < State()->mSamplerCount; ++i) {
        state.mSampler = State()->mSamplers[i];
        AddState(&state);
    }
}

const char *cTextureAddressingCommand::GetName() { return "textureAddressing"; }

void cTextureFilterHintCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    cp::ThrowUnless(State()->mSamplerCount != 0, "Bad sampler reg");
    uint32_t count = 0;
    const char *const *values = args->Positional(&count, 2, 3);
    auto filter = g4::cStateHeader::Make<g4::cTextureFilterState>(0x1e);
    filter.mSampler = 0;
    filter.mMinFilter = 0;
    filter.mMagFilter = 0;
    filter.mMaxAnisotropy = 1;
    filter.mMinFilter = Byte(FilterNames().Lookup(values[0]));
    filter.mMagFilter = Byte(FilterNames().Lookup(values[1]));
    if (static_cast<int32_t>(count) > 2)
        filter.mMaxAnisotropy = static_cast<uint32_t>(ParserFace(State()).EvalInt(values[2]));
    for (uint32_t i = 0; i < State()->mSamplerCount; ++i) {
        cITexture *texture = ReadyTexture(State(), State()->mSamplers[i]);
        if (!texture) return;
        // Each sampler's filter fitted from the line's values (the mip filter state the fit also adjusts is dropped).
        auto mip = g4::cStateHeader::Make<g4::cTextureMipFilterState>(0x1f);
        mip.mSampler = 0;
        mip.mMipFilter = 0;
        mip.mLodBias = 0.0f;
        g4::cTextureFilterState fitted = filter;
        FitToTexture(texture, &fitted, &mip);
        fitted.mSampler = State()->mSamplers[i];
        // Always a name of the pass: the command runs only inside a shader block.
        Shader(State())->AddPassName(State()->mPassIndex, &fitted);
    }
}

const char *cTextureFilterHintCommand::GetName() { return "textureFilterHint"; }

const char *cTextureFilterCommand::GetName() { return "textureFilter"; }

void cTextureMipFilterHintCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    cp::ThrowUnless(State()->mSamplerCount != 0, "Bad sampler reg");
    uint32_t count = 0;
    const char *const *values = args->Positional(&count, 1, 2);
    const uint8_t mipFilter = Byte(MipFilterNames().Lookup(values[0]));
    float bias = 0.0f;
    if (static_cast<int32_t>(count) > 1) bias = ParserFace(State()).EvalFloat(values[1]);
    for (uint32_t i = 0; i < State()->mSamplerCount; ++i) {
        cITexture *texture = ReadyTexture(State(), State()->mSamplers[i]);
        if (!texture) return;
        auto mip = g4::cStateHeader::Make<g4::cTextureMipFilterState>(0x1f);
        mip.mSampler = 0;
        mip.mMipFilter = mipFilter;
        mip.mLodBias = bias;
        // The fit also adjusts a default filter state, which is dropped.
        auto filter = g4::cStateHeader::Make<g4::cTextureFilterState>(0x1e);
        filter.mSampler = 0;
        filter.mMinFilter = 0;
        filter.mMagFilter = 0;
        filter.mMaxAnisotropy = 1;
        FitToTexture(texture, &filter, &mip);
        // ORIGINAL-BUG: the block's sampler never reaches mip (the original stores it into the dropped filter state), so
        // every mip filter state is handed to the pass for sampler 0, whichever sampler the block names.
        Shader(State())->AddPassName(State()->mPassIndex, &mip);
    }
}

const char *cTextureMipFilterHintCommand::GetName() { return "textureMIPFilterHint"; }

const char *cTextureMipFilterCommand::GetName() { return "textureMIPFilter"; }

} // namespace nGZSceneGraph
