#include "sg/cMaterialManager.h"
#include "sg/cTextureManager.h"
#include "sg/cMaterialParser.h"
#include "gz/MaterialCommands.h"

#include "gz/GraphicServices.h"
#include "gz/RenderStates.h" // the texture filter states
#include "gz/MaterialDefinitionCommands.h" // the block children that are ours
#include "gz/MaterialPassCommands.h"   // the block children that are ours
#include "gz/MaterialShaderCommands.h"
#include "gz/MaterialStageCommands.h"
#include "gz/MaterialStateCommands.h"
#include "gz/cArguments.h"
#include "gz/cIGZString.h"
#include "misc/UtilitiesE.h"   // GetCachedQueriedObject
#include "rz/StaticGetters.h"  // GZCOM
#include "rz/RZFileStreams.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h" // the texture generators

#include "game/original.h"
#include "game/vtable.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <new>
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cIMaterialManager.h"
#include "sg/SGShaderControllers.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cShader.h"
#include "sg/cShaderInit.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"
#include "gz/cShaderProgramsDX.h"
#include "gz/cTextureDX.h"
#include "gz/cVertexFormat.h"

// shaderProgram's name tables (NameValueTable statics the image's start-up fills; ours in standalone/owned_graphics.cpp).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b34); // targets: preprocessVertexProgram, vertexProgram, ...
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b40); // compile methods: addFragment, assemble, compile, link
// ThrowIfNullMaterial's message buffer.
TS2_OWNED_STATIC(char, 10f73c8)[0x800];

namespace nGZSceneGraph {

namespace cp = nGZCommandParser;
namespace g4 = nGZGraphic4;

namespace {

cp::EnumTable &ProgramTargetNames() { return ts2_rva_10f6b34; }
cp::EnumTable &ProgramMethodNames() { return ts2_rva_10f6b40; }
char (&ShaderErrorBuffer())[0x800] { return ts2_rva_10f73c8; } // ThrowIfNullMaterial's message buffer

// The framework object's slot 3: GetClassObject(class id, interface id, out).
void GetClassObject(uint32_t classId, uint32_t iid, UnknownRef &out)
{
    cIGZCOM *framework = GZCOM();
    void **slot = out.AsPPVoid();
    framework->GetClassObject(classId, iid, slot);
}

// 0x18ae40 (__cdecl, no arguments; gz/GraphicServices.h): the render device the shader code is checked against.
nGZGraphic4::cIDeviceDX *CurrentDevice() { return nGZGraphic4::GetCurrentDeviceCached(); }
// 0x18ddf0 / 0x18dcf0 (__cdecl, no arguments; not ours): the shader compiler service and the vertex format builder,
// each asked for once and cached in a global.
nGZGraphic4::cIShaderProgramsManager *ShaderCompiler()
{
    return static_cast<nGZGraphic4::cIShaderProgramsManager *>(static_cast<void *>(nGZGraphic4::GetShaderProgramsManagerCached()));
}
nGZGraphic4::cIVertexFormatsManager *VertexFormatBuilder()
{
    return static_cast<nGZGraphic4::cIVertexFormatsManager *>(static_cast<void *>(nGZGraphic4::GetVertexFormatsManagerCached()));
}
cShaderInit *Shader(const cMaterialParser *state) { return reinterpret_cast<cShaderInit *>(state->mShader.Get()); }
cIShaderObject *Object(const UnknownRef &ref) { return reinterpret_cast<cIShaderObject *>(ref.Get()); }
nGZGraphic4::cIShaderProgramDX **ProgramOut(UnknownRef &ref) { return reinterpret_cast<nGZGraphic4::cIShaderProgramDX **>(ref.AsPPVoid()); }
nGZGraphic4::cIShaderProgramInputs **InputsOut(UnknownRef &ref) { return reinterpret_cast<nGZGraphic4::cIShaderProgramInputs **>(ref.AsPPVoid()); }

// The shader interfaces (class 0x7c17ff25, interface 0x5c17ff18) a shader and a default state block build.
constexpr uint32_t kShaderClass = 0x7c17ff25;
constexpr uint32_t kShaderInterface = 0x5c17ff18;

} // namespace

// ---- the blocks' slot 3 ----------------------------------------------------------------------------------------------

void SetContextWithChildren(cp::cBlockCommandT *block, void *parser, void *stateInterface, const BlockChild *children,
                            size_t count)
{
    block->SetContextAdjusted(parser, stateInterface);
    for (size_t i = 0; i < count; ++i)
        reinterpret_cast<cp::cIBlockCommand *>(block)->AddCommand(static_cast<cp::cICommand *>(children[i]()));
}

// A failed new files null, as the original's does.
void cMaterialParserBlock::AddChildren(const BlockChild *children, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        AddCommand(static_cast<cp::cICommand *>(children[i]()));
}

void ThrowUnlessTopLevel(const cMaterialParser *state) { cp::ThrowUnless(state->mBlock == 0, "Must appear as a top level command"); }

void ThrowUnlessOneArgument(cp::cIArguments *args) { cp::ThrowUnless(args->Count() == 1, "Wrong number of arguments"); }

// ---- the top-level plain commands ------------------------------------------------------------------------------------

void cFlushMaterialsCommand::Execute(cp::cIArguments *args)
{
    ThrowUnlessTopLevel(State());
    ThrowUnlessOneArgument(args);
    // Every default state released; the vector keeps its storage.
    State()->mDefaultStates.clear();
    State()->mDefaultMaterial.cell.Reset(); // the default material
    GetCachedQueriedObject()->MarkAllStale();
    ShaderCompiler()->Reset();
}

const char *cFlushMaterialsCommand::GetName() { return "flushMaterials"; }

void cBindMaterialsCommand::Execute(cp::cIArguments *args)
{
    ThrowUnlessTopLevel(State());
    ThrowUnlessOneArgument(args);
    GetCachedQueriedObject()->LoadStale();
}

const char *cBindMaterialsCommand::GetName() { return "bindMaterials"; }

namespace {
// Device flags set through nGZGraphic4::SetCurrentDeviceFlag (0x18af30).
constexpr uint32_t kSoftwareVertexPrograms = 4;
constexpr uint32_t kDebugVertexPrograms = 2;
constexpr uint32_t kDebugPixelPrograms = 8;
} // namespace

void cEnableSoftwareVertexProgramsCommand::Execute(cp::cIArguments *args)
{
    ThrowUnlessTopLevel(State());
    ThrowUnlessOneArgument(args);
    nGZGraphic4::SetCurrentDeviceFlag(kSoftwareVertexPrograms, 1);
}

const char *cEnableSoftwareVertexProgramsCommand::GetName() { return "enableSoftwareVertexPrograms"; }

void cEnableShaderProgramDebuggingCommand::Execute(cp::cIArguments *args)
{
    ThrowUnlessTopLevel(State());
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    const bool vertex = args->TakeSwitch("vertex");
    const bool pixel = args->TakeSwitch("pixel");
    args->CheckSwitchesUsed();
    cp::ThrowUnless(vertex || pixel, "Must specify one or more switches");
    State()->mShaderProgramDebugging = 1;
    // With both switches, only the pixel flag is set.
    nGZGraphic4::SetCurrentDeviceFlag(pixel ? kDebugPixelPrograms : kDebugVertexPrograms, 1);
}

const char *cEnableShaderProgramDebuggingCommand::GetName() { return "enableShaderProgramDebugging"; }

void cDefaultMaterialCommand::Execute(cp::cIArguments *args)
{
    ThrowUnlessTopLevel(State());
    args->CheckSwitchesUsed();
    const char *const *name = args->PositionalExactly(1);
    ServiceCell cell;
    cell.Open(name[0], 1);
    struct Closer {
        ServiceCell &cell;
        ~Closer() { cell.Close(); }
    } closer{cell};
    State()->mDefaultMaterial.cell.Assign(&cell.mValue);
}

const char *cDefaultMaterialCommand::GetName() { return "defaultMaterial"; }

// ---- material --------------------------------------------------------------------------------------------------------

void cMaterialCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    static constexpr BlockChild kChildren[] = {
        &NewChild<cMaterialAttributesCommand>, // materialAttributes (replaces the game vtable 0xe7be44)
        &NewChild<cPreCreateCommand>,          // preCreate (replaces the game vtable 0xe7be88)
        &NewChild<cShaderCommand>,             // shader (replaces the game vtable 0xe7bf0c)
    };
    AddChildren(kChildren, std::size(kChildren));
}

void cMaterialCommand::Execute(cp::cIArguments *args)
{
    ParserFace(State()).PushOpenBlock(this);
    cp::ThrowUnless(State()->mBlock == 1 || State()->mBlock == 2, "Syntax error -- unexpected command");
    ThrowUnlessOneArgument(args);
}

const char *cMaterialCommand::GetName() { return "material"; }

// ---- materialDefinition ----------------------------------------------------------------------------------------------

void cMaterialDefinitionCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    static constexpr BlockChild kChildren[] = {
        &NewChild<cSetDefinitionCommand>, // setDefinition (replaces the game vtable 0xe7a29c)
        &NewChild<cAddParamCommand>,      // addParam (replaces the game vtable 0xe7a2f8)
    };
    AddChildren(kChildren, std::size(kChildren));
}

void cMaterialDefinitionCommand::Execute(cp::cIArguments *args)
{
    ThrowUnlessTopLevel(State());
    args->CheckSwitchesUsed();
    const char *const *name = args->PositionalExactly(1);
    ParserFace(State()).PushOpenBlock(this);
    ParserFace(State()).PushNamespace(name[0]);
    // A new material definition (class 0x49596978, interface 0x49596972), named after the block.
    GetClassObject(0x49596978, 0x49596972, State()->mMaterialDefinition);
    reinterpret_cast<cIMaterialDefinition *>(State()->mMaterialDefinition.Get())->SetMaterialName(name[0]);
}

const char *cMaterialDefinitionCommand::GetName() { return "materialDefinition"; }

void cMaterialDefinitionCommand::EndBlock()
{
    ParserFace(State()).PopNamespace();
    if (State()->mMaterialDefinition) {
        // The material manager's slot 23 registers the definition (the second argument: replace an existing one).
        void *manager = GetCachedQueriedObject();
        As<ifaces::cIMaterialManager>(manager)->BuildEntry(State()->mMaterialDefinition.Get(), 1);
    }
    State()->mMaterialDefinition.Assign(nullptr);
}

// ---- sampler ---------------------------------------------------------------------------------------------------------

void cSamplerCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    static constexpr BlockChild kChildren[] = {
        &NewChild<cTextureCommand>, // texture (replaces the game vtable 0xe7a55c)
        &NewChild<cTextureAddressingCommand>, // textureAddressing (replaces the game vtable 0xe7b0b0)
        &NewChild<cTextureFilterHintCommand>, // textureFilterHint (replaces the game vtable 0xe7b134)
        &NewChild<cTextureFilterCommand>, // textureFilter (replaces the game vtable 0xe7b1a4)
        &NewChild<cTextureMipFilterHintCommand>, // textureMipFilterHint (replaces the game vtable 0xe7b1e0)
        &NewChild<cTextureMipFilterCommand>, // textureMipFilter (replaces the game vtable 0xe7b224)
    };
    AddChildren(kChildren, std::size(kChildren));
}

void cSamplerCommand::Execute(cp::cIArguments *args)
{
    ParserFace(State()).PushOpenBlock(this);
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    cp::ThrowUnless(State()->mInSampler == 0, "Nested sampler block");
    cp::ThrowUnless(State()->mHasPixelProgram != 0, "No pixel program defined");
    cp::ThrowUnless(State()->mTextureStageCascade == -1, "Cannot mix sampler definitions with texture stage state cascade");
    const char *const *name = args->PositionalExactly(1);
    State()->mInSampler = 1;
    // The pixel program's constant table names the samplers; a name it does not know is a sampler number.
    uint32_t found = 0, count = 0;
    const uint32_t *indices = nullptr;
    if (cIGZUnknown *program = State()->mPixelProgram.Get()) {
        const nGZGraphic4::cShaderSampler sampler =
            reinterpret_cast<nGZGraphic4::cIShaderProgramInputs *>(program)->FindSampler(name[0]);
        found = sampler.name != nullptr;
        count = sampler.count;
        indices = sampler.registers;
    }
    cMaterialParser *state = State();
    if (found) {
        state->mSamplerCount = count;
        std::memmove(State()->mSamplers, indices, count * sizeof(uint32_t));
    } else {
        state->mSamplerCount = 1;
        uint32_t sampler = ParserFace(State()).EvalUint(name[0]);
        State()->mSamplers[0] = sampler;
    }
    for (uint32_t i = 0; i < State()->mSamplerCount; ++i)
        cp::ThrowUnless(State()->mSamplers[i] < 16, "Bad sampler #");
}

const char *cSamplerCommand::GetName() { return "sampler"; }

void cSamplerCommand::EndBlock()
{
    State()->mInSampler = 0;
    State()->mSamplerCount = 0;
}

// ---- shaderSource ----------------------------------------------------------------------------------------------------

namespace {
// The original's vector<char> insert at the end (0x1be8b6, an STL instantiation: our STL's here).
void AppendText(std::vector<char> &source, const char *text, size_t length) { source.insert(source.end(), text, text + length); }
} // namespace

void cShaderSourceCommand::Execute(cp::cIArguments *args)
{
    // One argument: a line of source. None: the lines up to endShaderSource are the source (the block opens).
    uint32_t count;
    const char *const *line = args->Positional(&count, 0, 1);
    if (static_cast<int32_t>(count) <= 0) {
        ParserFace(State()).PushMetaBlock(this);
        args->CheckSwitchesUsed();
        return;
    }
    const char *text = line[0];
    AppendText(State()->mSource, text, std::strlen(text));
    State()->mSource.push_back('\n');
    args->CheckSwitchesUsed();
}

const char *cShaderSourceCommand::GetName() { return "shaderSource"; }

void cShaderSourceCommand::Open(const char *rest)
{
    uint32_t length;
    if (cp::NextToken(&length, rest) == nullptr) ParserFace(State()).PushMetaBlock(this);
}

bool cShaderSourceCommand::HandleLine(cIGZString *line, uint32_t active)
{
    // The game keeps these two lengths in globals (0x1070050 / 0x1070054) set once at start-up.
    constexpr uint32_t endLength = sizeof("endShaderSource") - 1;
    constexpr uint32_t commandLength = sizeof("__parseCommand") - 1;
    uint32_t length;
    const char *word = cp::NextToken(&length, line->ToChar());
    if (word && length == endLength && std::strncmp(word, "endShaderSource", endLength) == 0) {
        ParserFace(State()).PopMetaBlock();
        return false;
    }
    if (!static_cast<uint8_t>(active)) return false; // only the low byte is read
    if (word && length == commandLength && std::strncmp(word, "__parseCommand", commandLength) == 0) {
        // The rest of the line runs as a command line.
        line->FromChar(word + commandLength);
        return true;
    }
    ParserFace(State()).ExpandVariables(line, false);
    const char *data = line->Data();
    uint32_t size = line->Strlen();
    AppendText(State()->mSource, data, size);
    State()->mSource.push_back('\n');
    return false;
}

// ---- shader ----------------------------------------------------------------------------------------------------------

void cShaderCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    static constexpr BlockChild kChildren[] = {
        &NewChild<cPassCommand>, // pass (replaces the game vtable 0xe7bc84)
        &NewChild<cValidateRenderShaderContextCommand>, // validateRenderShaderContext (replaces the game vtable 0xe7b7e8)
        &NewChild<cVertexFormatPredicateCommand>, // vertexFormatPred (replaces the game vtable 0xe7b914)
        &NewChild<cNumLightsPredicateCommand>, // numLightsPred (replaces the game vtable 0xe7b98c)
        &NewChild<cFlagPredicateCommand>, // flagPred (replaces the game vtable 0xe7b954)
        &NewChild<cNumPoseTransformsPredicateCommand>, // numPoseTransformsPred (replaces the game vtable 0xe7b9c8)
        &NewChild<cNumMorphTargetsPredicateCommand>, // numMorphTargetsPred (replaces the game vtable 0xe7ba18)
        &NewChild<cViewerRenderTypePredicateCommand>, // viewerRenderTypePred (replaces the game vtable 0xe7ba58)
        &NewChild<cSupportedRenderShaderContextsCommand>, // supportedRenderShaderContexts (replaces the game vtable 0xe7ba9c)
        &NewChild<cSendNotifyStringCommand>, // sendNotifyString (replaces the game vtable 0xe7a4e0)
    };
    AddChildren(kChildren, std::size(kChildren));
}

namespace {
// What a shader block starts and ends with: no pass, no sampler, no texture stage cascade.
void ResetShaderState(const cShaderCommand *command, bool inShader)
{
    command->State()->mInShader = inShader;
    command->State()->mInPass = 0;
    command->State()->mInStage = 0;
    command->State()->mInSampler = 0;
    command->State()->mPassIndex = -1;
    command->State()->mTextureStageCascade = -1;
    command->State()->mSamplerCount = 0;
}
} // namespace

void cShaderCommand::Execute(cp::cIArguments *args)
{
    ParserFace(State()).PushOpenBlock(this);
    int32_t block = State()->mBlock;
    if (block != 2 && block != 6) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    cp::ThrowUnless(State()->mInShader == 0, "Nested shader block");
    int32_t layer = 0;
    State()->mBlock = 4;
    ResetShaderState(this, true);
    if (const char *const *value = args->TakeSwitchArgumentsExactly("layer", 1))
        layer = ParserFace(State()).EvalInt(value[0]);
    bool ignoreDefault = args->TakeSwitch("ignoreDefaultState");
    cMaterialParser *state = State();
    uint32_t renderType = (state->mRenderShaderContextData.w[2] >> 11) & 0xf;
    cIGZUnknown *defaultState;
    if (!ignoreDefault && renderType < state->mDefaultStates.size() &&
        (defaultState = state->mDefaultStates[renderType].Get()) != nullptr) {
        // The default state of this viewer render type gives a copy of its shader (its slot 3).
        void **out = state->mShader.AsPPVoid();
        reinterpret_cast<cShaderInit *>(defaultState)->Clone(kShaderInterface, out);
    } else {
        GetClassObject(kShaderClass, kShaderInterface, State()->mShader);
    }
    Shader(State())->SetAttribute(layer); // the layer
    args->CheckSwitchesUsed();
}

const char *cShaderCommand::GetName() { return "shader"; }

void cShaderCommand::EndBlock()
{
    switch (State()->mBlock) {
    case 4: {
        // A shader (class 0xebfb3834, interface 0xfc17e651: an nGZSceneGraph::cShader, vtable 0xe758dc) is built from
        // the block's shader description and checked against the render shader context: valid shaders are kept (block
        // 5), others are not (block 6). Its slot 8 (0xaa5030, ret 0x14) takes five arguments: the device (0x18ae40, no
        // arguments), the description's slot 21 (cShaderInit 0x142840: its +8 data, no arguments, ret 0), the context,
        // the context data's address and the +0x268 byte. The original reads the three fields before the two calls.
        UnknownRef validator; // receiver: nGZSceneGraph::cShader
        GetClassObject(0xebfb3834, 0xfc17e651, validator);
        cMaterialParser *state = State();
        const bool report = state->mVerboseValidation != 0;
        const ShaderKey *const contextData = &state->mRenderShaderContextData;
        const ShaderBufferTable *const context = state->mRenderShaderContext;
        ShaderInitData *const shaderData = Shader(state)->GetData();
        nGZGraphic4::cIDeviceDX *const device = CurrentDevice();
        bool valid = reinterpret_cast<cShader *>(validator.Get())
                         ->Build(device, shaderData, context, contextData, report);
        if (valid) {
            State()->mValidShader = validator;
            State()->mBlock = 5;
        } else {
            State()->mBlock = 6;
        }
    }
        [[fallthrough]];
    case 1:
    case 5:
    case 6:
        State()->mShader.Assign(nullptr);
        ResetShaderState(this, false);
        break;
    default:
        break;
    }
}

// ---- defaultState ----------------------------------------------------------------------------------------------------

void cDefaultStateCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    static constexpr BlockChild kChildren[] = {
        &NewChild<cRenderTargetCommand>, // renderTarget (replaces the game vtable 0xe7a37c)
        &NewChild<cFFPerVertexColorCommand>, // ffPerVertexColor (replaces the game vtable 0xe7a93c)
        &NewChild<cCullModeCommand>, // cullMode (replaces the game vtable 0xe7aba8)
        &NewChild<cFillModeCommand>, // fillMode (replaces the game vtable 0xe7abe0)
        &NewChild<cShadingCommand>, // shading (replaces the game vtable 0xe7ac18)
        &NewChild<cColorWriteEnableCommand>, // colorWriteEnable (replaces the game vtable 0xe7ac4c)
        &NewChild<cAlphaBlendCommand>, // alphaBlend (replaces the game vtable 0xe7aca0)
        &NewChild<cAlphaTestCommand>, // alphaTest (replaces the game vtable 0xe7ace8)
        &NewChild<cAlphaTestFunctionCommand>, // alphaTestFunction (replaces the game vtable 0xe7ad20)
        &NewChild<cDepthTestCommand>, // depthTest (replaces the game vtable 0xe7ad60)
        &NewChild<cDepthTestFunctionCommand>, // depthTestFunction (replaces the game vtable 0xe7adac)
        &NewChild<cStencilCommand>, // stencil (replaces the game vtable 0xe7aee0)
        &NewChild<cStencilFunctionCommand>, // stencilFunction (replaces the game vtable 0xe7af18)
        &NewChild<cStencilOperationCommand>, // stencilOperation (replaces the game vtable 0xe7af68)
        &NewChild<cMaterialFogCommand>, // fog (replaces the game vtable 0xe7afc8)
        &NewChild<cAddSpecularCommand>, // addSpecular (replaces the game vtable 0xe7b078)
        &NewChild<cTextureAddressingCommand>, // textureAddressing (replaces the game vtable 0xe7b0b0)
        &NewChild<cTexCoordInterpolationCommand>, // texCoordInterpolation (replaces the game vtable 0xe7b0f0)
        &NewChild<cValidateRenderShaderContextCommand>, // validateRenderShaderContext (replaces the game vtable 0xe7b7e8)
    };
    AddChildren(kChildren, std::size(kChildren));
}

void cDefaultStateCommand::Execute(cp::cIArguments *args)
{
    ThrowUnlessTopLevel(State());
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(1);
    uint32_t renderType = ParserFace(State()).EvalUint(a[0]);
    cp::ThrowUnless(renderType < 16, "Viewer render type out of range");
    ParserFace(State()).PushOpenBlock(this);
    State()->mBlock = 3;
    GetClassObject(kShaderClass, kShaderInterface, State()->mShader);
    // The default states grow to hold this render type (never shrink); the block's shader is stored there.
    std::vector<UnknownRef> &defaults = State()->mDefaultStates;
    if (defaults.size() < renderType + 1) defaults.resize(renderType + 1);
    State()->mDefaultStates[renderType] = State()->mShader;
    // Every sampler, in order.
    State()->mSamplerCount = 16;
    for (uint32_t i = 0; i < 16; ++i) State()->mSamplers[i] = i;
}

const char *cDefaultStateCommand::GetName() { return "defaultState"; }

void cDefaultStateCommand::EndBlock()
{
    if (State()->mBlock == 6) {
        // The shader did not validate: its fallback state (interface 0x2d2f66a8: the shader's own, slot 24, or a new
        // one, class 0x2d2f66ad, given to the shader's slot 10) gets slot 19 with 0x10.
        UnknownRef fallback;
        bool found = Shader(State())->ObjectIs(0x2d2f66a8, fallback.AsPPVoid());
        if (!found) {
            GetClassObject(0x2d2f66ad, 0x2d2f66a8, fallback);
            Shader(State())->AddObject(Object(fallback));
        }
        reinterpret_cast<cIValidateRenderShaderContext *>(fallback.Get())->SetViewerRenderType(0x10);
    }
    State()->mBlock = 0;
    State()->mShader.Assign(nullptr);
    State()->mSamplerCount = 0;
}

// ---- pass ------------------------------------------------------------------------------------------------------------

void cPassCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    static constexpr BlockChild kChildren[] = {
        &NewChild<cOutputVertexFormatCommand>, // outVertexFormat (replaces the game vtable 0xe7b2b4)
        &NewChild<cStageCommand>, // stage (replaces the game vtable 0xe7bb68)
        &NewChild<cSamplerCommand>, // sampler (replaces the game vtable 0xe7bbbc)
        &NewChild<cCullModeCommand>, // cullMode (replaces the game vtable 0xe7aba8)
        &NewChild<cFillModeCommand>, // fillMode (replaces the game vtable 0xe7abe0)
        &NewChild<cShadingCommand>, // shading (replaces the game vtable 0xe7ac18)
        &NewChild<cColorWriteEnableCommand>, // colorWriteEnable (replaces the game vtable 0xe7ac4c)
        &NewChild<cFFIdentityModelTransformCommand>, // ffIdentityModelTransform (replaces the game vtable 0xe7a828)
        &NewChild<cFFScaleModelTransformCommand>, // ffScaleModelTransform (replaces the game vtable 0xe7a898)
        &NewChild<cFFLightingCommand>, // ffLighting (replaces the game vtable 0xe7a8dc)
        &NewChild<cNonStandardLightCommand>, // nonStandardLight (replaces the game vtable 0xe7a650)
        &NewChild<cRenderTargetCommand>, // renderTarget (replaces the game vtable 0xe7a37c)
        &NewChild<cFFPerVertexColorCommand>, // ffPerVertexColor (replaces the game vtable 0xe7a93c)
        &NewChild<cAlphaBlendCommand>, // alphaBlend (replaces the game vtable 0xe7aca0)
        &NewChild<cAlphaTestCommand>, // alphaTest (replaces the game vtable 0xe7ace8)
        &NewChild<cAlphaTestFunctionCommand>, // alphaTestFunction (replaces the game vtable 0xe7ad20)
        &NewChild<cDepthTestCommand>, // depthTest (replaces the game vtable 0xe7ad60)
        &NewChild<cDepthTestFunctionCommand>, // depthTestFunction (replaces the game vtable 0xe7adac)
        &NewChild<cForceDepthTestFailConditionCommand>, // forceDepthTestFailCondition (replaces the game vtable 0xe7adec)
        &NewChild<cApplyStencilStateForOverlappingReflectionsCommand>, // applyStencilStateForOverlappingReflections (replaces the game vtable 0xe7ae88)
        &NewChild<cStencilCommand>, // stencil (replaces the game vtable 0xe7aee0)
        &NewChild<cStencilFunctionCommand>, // stencilFunction (replaces the game vtable 0xe7af18)
        &NewChild<cStencilOperationCommand>, // stencilOperation (replaces the game vtable 0xe7af68)
        &NewChild<cMaterialFogCommand>, // fog (replaces the game vtable 0xe7afc8)
        &NewChild<cColorScalarCommand>, // colorScalar (replaces the game vtable 0xe7aff8)
        &NewChild<cAddSpecularCommand>, // addSpecular (replaces the game vtable 0xe7b078)
        &NewChild<cTexCoordInterpolationCommand>, // texCoordInterpolation (replaces the game vtable 0xe7b0f0)
        &NewChild<cFFMaterialCoefCommand>, // ffMatCoef (replaces the game vtable 0xe7a9dc)
        &NewChild<cRenderClipSpaceRectCommand>, // renderClipSpaceRect (replaces the game vtable 0xe7a4a0)
        &NewChild<cTextureMatrixAnimationCommand>, // textureMatrixAnimation (replaces the game vtable 0xe7a7bc)
        &NewChild<cTextureTileAnimationCommand>, // textureTileAnimation (replaces the game vtable 0xe7a690)
        &NewChild<cFFDepthOffsetCommand>, // ffDepthOffset (replaces the game vtable 0xe7a520)
    };
    AddChildren(kChildren, std::size(kChildren));
}

namespace {
// What a pass starts and ends with: no programs, no sampler, no texture stage cascade.
void ResetPassState(cMaterialParser *state)
{
    state->mInStage = 0;
    state->mInSampler = 0;
    state->mFixedFunctionPass = 0;
    state->mHasPreprocessProgram = 0;
    state->mHasVertexProgram = 0;
    state->mHasPixelProgram = 0;
    state->mTextureStageCascade = -1;
    state->mSamplerCount = 0;
}
} // namespace

void cPassCommand::Execute(cp::cIArguments *args)
{
    ParserFace(State()).PushOpenBlock(this);
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    cp::ThrowUnless(State()->mInPass == 0, "Nested pass block");
    State()->mPixelProgram.Assign(nullptr);
    State()->mInPass = 1;
    ResetPassState(State());
    State()->mOutputVertexFormat.clear();
    ++State()->mPassIndex;
    if (args->TakeSwitch("fixedFunction")) {
        State()->mFixedFunctionPass = 1;
        // The pass's fixed-function state (class 0xca0ca1d9, interface 0xca0ca1d4) goes to the shader's slot 9; slot 14
        // (the vertex program) is cleared.
        UnknownRef fixedFunction;
        GetClassObject(0xca0ca1d9, 0xca0ca1d4, fixedFunction);
        Shader(State())->AddPartB(State()->mPassIndex, Object(fixedFunction));
        Shader(State())->SetObject24(State()->mPassIndex, nullptr);
    }
    if (args->TakeSwitch("useGeomVertexDataState")) Shader(State())->SetByteC4(State()->mPassIndex, 1);
    if (args->TakeSwitch("modifiedEachFrameHint")) Shader(State())->SetByteC5(State()->mPassIndex, 1);
    if (args->TakeSwitch("renderEachFrame")) Shader(State())->SetByteC6(State()->mPassIndex, 1);
    if (args->TakeSwitch("renderAlways")) Shader(State())->SetByteC6(State()->mPassIndex, 1); // the same slot as renderEachFrame
    if (args->TakeSwitch("clipAlways")) Shader(State())->SetByteC7(State()->mPassIndex, 1);
    args->CheckSwitchesUsed();
}

const char *cPassCommand::GetName() { return "pass"; }

void cPassCommand::EndBlock()
{
    if (State()->mBlock == 4) {
        cMaterialParser *state = State();
        cp::ThrowUnless(state->mFixedFunctionPass != 0 || state->mHasVertexProgram != 0, "Missing vertex program");
        state = State();
        cp::ThrowUnless(state->mHasPreprocessProgram != 0 || state->mOutputVertexFormat.empty(), "Missing preprocess vertex program");
        state = State();
        cp::ThrowUnless(state->mHasPreprocessProgram == 0 || !state->mOutputVertexFormat.empty(), "Missing output vertex format");
        state = State();
        cp::ThrowUnless(state->mHasPixelProgram == 0 || state->mTextureStageCascade == -1, "Cannot use texture stage state cascade with a pixel program");
        if (!State()->mOutputVertexFormat.empty()) {
            // The output vertex format: started (slot 3), each element added (slot 4), then built (slot 5) and given to
            // the shader's slot 7 for this pass. The builder is asked for again for every call.
            UnknownRef format;
            VertexFormatBuilder()->BeginFormat();
            for (const OutputVertexElement *e = State()->mOutputVertexFormat.data();
                 e != State()->mOutputVertexFormat.data() + State()->mOutputVertexFormat.size(); ++e) {
                VertexFormatBuilder()->AddElement(0, e->a, e->b, static_cast<uint8_t>(e->c));
            }
            nGZGraphic4::cIVertexFormatsManager *builder = VertexFormatBuilder();
            builder->EndFormat(reinterpret_cast<nGZGraphic4::cIVertexFormat **>(format.AsPPVoid()));
            Shader(State())->SetObject20(State()->mPassIndex, Object(format));
        }
    }
    State()->mPixelProgram.Assign(nullptr);
    State()->mInPass = 0;
    ResetPassState(State());
}

// ---- shaderProgram ---------------------------------------------------------------------------------------------------

namespace {
// The program constants the engine binds by name (the image's table at 0xe78f18): a constant whose name and shape match
// an entry is bound to that entry's source (the binding-source names: geomToCamera 0 ... clipToGeom 11).
constexpr AutoBoundConstant kAutoBoundConstants[] = {
    {"export_gGeomToCameraMatrix", 2, 3, 2, 0, 4, 3, 0, 1, 0},
    {"export_gCameraToGeomMatrix", 2, 3, 2, 0, 4, 3, 0, 1, 1},
    {"export_gGlobalToCameraMatrix", 2, 3, 2, 0, 4, 3, 0, 1, 2},
    {"export_gCameraToGlobalMatrix", 2, 3, 2, 0, 4, 3, 0, 1, 3},
    {"export_gClipToCameraMatrix", 2, 3, 2, 0, 4, 4, 0, 1, 6},
    {"export_gCameraToClipMatrix", 2, 3, 2, 0, 4, 4, 0, 1, 7},
    {"export_gClipToViewTargetMatrix", 2, 3, 2, 0, 4, 4, 0, 1, 8},
    {"export_gGeomToClipMatrix", 2, 3, 2, 0, 4, 4, 0, 1, 9},
    {"export_gClipToGeomMatrix", 2, 3, 2, 0, 4, 4, 0, 1, 11},
};
constexpr uint32_t kAutoBoundCount = static_cast<uint32_t>(std::size(kAutoBoundConstants));
} // namespace

void cShaderProgramCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    static constexpr BlockChild kChildren[] = {
        &NewChild<cShaderSourceCommand>,            // shaderSource (replaces the game vtable 0xe7b2f0)
        &NewChild<cShaderFragmentCommand>,              // shaderFragment (replaces the game vtable 0xe7b334)
        &NewChild<cBindShaderProgramConstantsCommand>, // bindShaderProgramConstants (replaces the game vtable 0xe7b384)
    };
    AddChildren(kChildren, std::size(kChildren));
    // Room for 4 KB of source.
    State()->mSource.reserve(0x1000);
}

void cShaderProgramCommand::ResetSource()
{
    std::vector<char> &source = State()->mSource;
    source.clear();
    if (source.capacity() > 0x1000) {
        // A buffer grown past 4 KB is given back (an empty vector moved in) and a 4 KB one taken.
        source = std::vector<char>();
        source.reserve(0x1000);
    }
}

namespace {

// path + the resource's name + suffix (the original builds it through std::operator+(string&&, const char *), 0x37ad40).
std::string ResourcePath(const char *path, cMaterialParser *state, const char *suffix, size_t suffixLength)
{
    std::string text(path);
    text += state->mResourceName.cell.GetText();
    text.append(suffix, suffixLength);
    return text;
}
} // namespace

void cShaderProgramCommand::Execute(cp::cIArguments *args)
{
    ParserFace(State()).PushOpenBlock(this);
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    State()->mProgramTarget = 1;
    if (const char *const *target = args->TakeSwitchArgumentsExactly("target", 1))
        State()->mProgramTarget = ProgramTargetNames().Lookup(target[0]);
    if (args->TakeSwitch("preprocess")) State()->mProgramTarget = 0;
    int32_t block = State()->mBlock;
    if (block == 0)
        cp::ThrowUnless(State()->mProgramTarget == 3, "Expecting fragments target");
    else if (block != 4)
        return;
    cMaterialParser *state = State();
    switch (state->mProgramTarget) {
    case 0:
        cp::ThrowUnless(state->mInPass != 0, "Outside a pass block");
        cp::ThrowUnless(State()->mHasPreprocessProgram == 0, "Multiple preprocess vertex programs");
        State()->mCompileMethod = 1;
        break;
    case 1:
        cp::ThrowUnless(state->mInPass != 0, "Outside a pass block");
        cp::ThrowUnless(State()->mHasVertexProgram == 0, "Multiple vertex programs");
        cp::ThrowUnless(State()->mFixedFunctionPass == 0, "In a fixed function pass section");
        State()->mCompileMethod = 1;
        break;
    case 2:
        cp::ThrowUnless(state->mInPass != 0, "Outside a pass block");
        cp::ThrowUnless(State()->mHasPixelProgram == 0, "Multiple pixel programs");
        cp::ThrowUnless(State()->mFixedFunctionPass == 0, "In a fixed function pass section");
        cp::ThrowUnless(State()->mTextureStageCascade == -1, "Cannot use texture stage state cascade with a pixel program");
        State()->mPixelProgram.Assign(nullptr);
        State()->mCompileMethod = 1;
        break;
    case 3:
        state->mCompileMethod = 0;
        break;
    default:
        break;
    }
    if (const char *const *method = args->TakeSwitchArgumentsExactly("method", 1))
        State()->mCompileMethod = ProgramMethodNames().Lookup(method[0]);
    state = State();
    cp::ThrowUnless(!(state->mProgramTarget == 3 && state->mCompileMethod != 0), "Illegal compile method for chosen target");
    State()->mCompileVersion.clear();
    if (State()->mCompileMethod == 2) {
        // A compile from source needs the profile version: "vs_" / "ps_" and the version given.
        const char *const *version = args->TakeSwitchArgumentsExactly("version", 1);
        ThrowIfNullMaterial(version, "Missing version for compile");
        State()->mCompileVersion.assign(State()->mProgramTarget == 2 ? "ps_" : "vs_");
        const char *text = version[0];
        State()->mCompileVersion.append(text, std::strlen(text));
    }
    State()->mOptimize = !args->TakeSwitch("noOpt");
    State()->mDumpSourcePath.clear();
    if (const char *const *path = args->TakeSwitchArgumentsExactly("dumpSource", 1))
        State()->mDumpSourcePath = ResourcePath(path[0], State(), ".source", 7);
    State()->mDisassemblyPath.clear();
    if (const char *const *path = args->TakeSwitchArgumentsExactly("disassemble", 1))
        State()->mDisassemblyPath = ResourcePath(path[0], State(), ".shaderAsm", 10);
    args->CheckSwitchesUsed();
    if (State()->mCompileMethod == 3) ShaderCompiler()->BeginLink();
    ResetSource();
}

const char *cShaderProgramCommand::GetName() { return "shaderProgram"; }

namespace {
// The source and the listing go to text files (cRZOFStream on the path, the four other arguments 0).
void DumpSource(const char *path, const char *text)
{
    cRZOFStream file(path, 0, 0, 0, 0);
    cIGZOStream &out = file; // the write goes through the stream's interface
    cp::ThrowUnless(out.SetRZCharStr(text) != 0, "Failed to dump shader program source");
}
} // namespace

void cShaderProgramCommand::EndBlock()
{
    int32_t block = State()->mBlock;
    if (block != 0 && block != 4) return;
    cMaterialParser *state = State();
    // The compile flags: 4 for a preprocess program, 2 from +0x272, 1 to optimize.
    const uint32_t flags = (state->mProgramTarget == 0 ? 4u : 0u) | (state->mShaderProgramDebugging != 0 ? 2u : 0u) | (state->mOptimize != 0 ? 1u : 0u);
    int32_t result = 1; // 0: compiled; 1: errors; 2: failed otherwise
    cRZString errors;
    UnknownRef program, constants;
    switch (state->mCompileMethod) {
    case 0: {
        // Preprocess only (slot 6: text, size, errors, flags).
        cp::ThrowUnless(!state->mSource.empty(), "No program text");
        nGZGraphic4::cIShaderProgramsManager *compiler = ShaderCompiler();
        std::vector<char> &source = State()->mSource;
        result = compiler->AddFragments(source.data(), static_cast<uint32_t>(source.size()), errors.AsInterface(), flags);
        break;
    }
    case 1: {
        // Assemble (slot 3: device, text, size, program, errors, flags).
        cp::ThrowUnless(!state->mSource.empty(), "No program text");
        nGZGraphic4::cIShaderProgramsManager *compiler = ShaderCompiler();
        const char *text = State()->mSource.data();
        auto *programOut = ProgramOut(program);
        uint32_t size = static_cast<uint32_t>(State()->mSource.size());
        nGZGraphic4::cIDeviceDX *device = CurrentDevice();
        result = compiler->AssembleProgram(device, text, size, programOut, errors.AsInterface(), flags);
        break;
    }
    case 2: {
        // Compile (slot 4: device, entry point, profile, text, size, program, constants, errors, flags).
        cp::ThrowUnless(!state->mSource.empty(), "No program text");
        const char *entry = State()->mProgramTarget == 2 ? "PixelMain" : "VertexMain";
        nGZGraphic4::cIShaderProgramsManager *compiler = ShaderCompiler();
        cMaterialParser *now = State();
        const char *text = now->mSource.data();
        uint32_t size = static_cast<uint32_t>(now->mSource.size());
        const char *profile = now->mCompileVersion.c_str();
        auto *constantsOut = InputsOut(constants);
        auto *programOut = ProgramOut(program);
        nGZGraphic4::cIDeviceDX *device = CurrentDevice();
        result = compiler->CompileProgram(device, entry, profile, text, size, programOut, constantsOut, errors.AsInterface(), flags);
        break;
    }
    case 3: {
        // Link the fragments (slot 9: device, program, constants, errors, flags): no source allowed.
        cp::ThrowUnless(state->mSource.empty(), "Cannot mix fragment linking with shader source");
        nGZGraphic4::cIShaderProgramsManager *compiler = ShaderCompiler();
        auto *constantsOut = InputsOut(constants);
        auto *programOut = ProgramOut(program);
        nGZGraphic4::cIDeviceDX *device = CurrentDevice();
        result = compiler->LinkProgram(device, programOut, constantsOut, errors.AsInterface(), flags);
        break;
    }
    default:
        break;
    }
    // The source is terminated, then dumped when asked for (to the .error file when there were errors), and a compiled
    // program disassembled when asked for.
    State()->mSource.push_back('\0');
    state = State();
    const char *text = state->mSource.data();
    if (!state->mDumpSourcePath.empty() && !state->mSource.empty()) {
        if (result == 1) {
            std::string path(state->mDumpSourcePath);
            path.append(".error", 6);
            DumpSource(path.c_str(), text);
        } else {
            DumpSource(state->mDumpSourcePath.c_str(), text);
        }
    }
    if (result == 0 && !State()->mDisassemblyPath.empty()) {
        cRZString listing;
        bool ok = ShaderCompiler()->Disassemble(listing.AsInterface(), program.Get());
        cp::ThrowUnless(ok, "Failed to disassemble shader program source");
        cRZOFStream file(State()->mDisassemblyPath.c_str(), 0, 0, 0, 0);
        // The result is tested as a byte (al).
        cp::ThrowUnless(static_cast<uint8_t>(file.SetGZStr(listing.AsInterface())) != 0, "Failed to write out shader program disassembly");
    }
    State()->mCompileVersion.clear();
    State()->mDumpSourcePath.clear();
    State()->mDisassemblyPath.clear();
    if (result == 2 || result == 1) {
        ResetSource();
        State()->mBlock = 6;
        return;
    }
    ResetSource();
    state = State();
    // The program goes to the shader's slot for its target, for this pass.
    switch (state->mProgramTarget) {
    case 0:
        Shader(state)->SetObject1c(state->mPassIndex, Object(program));
        State()->mHasPreprocessProgram = 1;
        break;
    case 1:
        Shader(state)->SetObject24(state->mPassIndex, Object(program));
        State()->mHasVertexProgram = 1;
        break;
    case 2:
        Shader(state)->SetObject28(state->mPassIndex, Object(program));
        State()->mPixelProgram = constants;
        State()->mHasPixelProgram = 1;
        break;
    default:
        break;
    }
    if (!constants) return;
    // The program's constants that the engine knows by name (kAutoBoundConstants, matched by name and shape) are bound
    // to its values through the pass's constant binder; an "export_" constant the table does not know is an error.
    UnknownRef binder;
    const uint32_t count = reinterpret_cast<nGZGraphic4::cIShaderProgramInputs *>(constants.Get())->GetConstantCount();
    for (uint32_t i = 0; i < count; ++i) {
        const nGZGraphic4::cShaderConstant desc =
            reinterpret_cast<nGZGraphic4::cIShaderProgramInputs *>(constants.Get())->GetConstant(i);
        uint32_t index = 0;
        for (; index < kAutoBoundCount; ++index) {
            const AutoBoundConstant &entry = kAutoBoundConstants[index];
            if (std::strcmp(desc.name, entry.name) == 0 && desc.registerSet == entry.registerSet &&
                desc.type == entry.type && desc.shape == entry.shape && desc.vectorColumns == entry.vectorColumns &&
                desc.matrixRows == entry.matrixRows && desc.matrixColumns == entry.matrixColumns && desc.elements == entry.elements)
                break;
        }
        if (index < kAutoBoundCount) {
            if (!binder) {
                // The pass's binder: the shader's own (slot 22 for a preprocess program, 23 otherwise), or a new one
                // (class 0xaa60fff1) given to the shader (slot 8 / 9).
                state = State();
                if (state->mProgramTarget == 0) {
                    if (!Shader(state)->PartAIs(state->mPassIndex, 0x8a60ffeb, binder.AsPPVoid())) {
                        GetClassObject(0xaa60fff1, 0x8a60ffeb, binder);
                        Shader(State())->AddPartA(State()->mPassIndex, Object(binder));
                    }
                } else {
                    if (!Shader(state)->PartBIs(state->mPassIndex, 0x8a60ffeb, binder.AsPPVoid())) {
                        GetClassObject(0xaa60fff1, 0x8a60ffeb, binder);
                        Shader(State())->AddPartB(State()->mPassIndex, Object(binder));
                    }
                }
            }
            ConstantBinding binding{};
            binding.source = static_cast<uint8_t>(kAutoBoundConstants[index].source);
            binding.stage = State()->mProgramTarget == 2 ? 3 : 0;
            binding.kind = 4;
            binding.registerIndex = desc.registerIndex;
            binding.registerCount = desc.registerCount;
            binding.minusOne = -1;
            reinterpret_cast<cIApplyShaderProgramConstants *>(binder.Get())->AddConstant(&binding);
        }
        if (std::strncmp(desc.name, "export_", 7) == 0)
            cp::ThrowUnless(index != kAutoBoundCount, "Could not auto-bind variable definition '%s' to a constant register", desc.name);
    }
}

// ---- the throw helper ------------------------------------------------------------------------------------------------

void __cdecl ThrowIfNullMaterial(const void *p, const char *fmt, ...)
{
    if (p) return;
    constexpr int kBufferSize = sizeof(ShaderErrorBuffer());
    char *const message = ShaderErrorBuffer(); // its own 2 KB buffer
    va_list ap;
    va_start(ap, fmt);
    // ORIGINAL-BUG: as nGZCommandParser::ThrowUnless, a message of 2048 characters or more is not terminated in the
    // buffer. The original also formats the text again as the cError's format string; ours keeps the text.
    _vsnprintf(message, kBufferSize, fmt, ap);
    va_end(ap);
    throw cp::cError("%.*s", static_cast<int>(strnlen(message, kBufferSize - 1)), message);
}

// ---- texture ---------------------------------------------------------------------------------------------------------

namespace {
struct Vec2 {
    float x, y;
};
struct Vec3 {
    float x, y, z;
};

// The texture manager (0xae8750, sg/cTextureManager.h): asked for once and cached in a global.
cITextureManager *Manager() { return static_cast<cITextureManager *>(static_cast<void *>(nGZSceneGraph::TextureManager())); }

// The generators' sizes and counts: the float truncated to 64 bits (the original's _ftol3), the low word kept (1e10
// gives 0x540be400, not the 32-bit conversion's 0x80000000). The falloff's power is the 32-bit conversion.
int32_t Truncate(float f) { return static_cast<int32_t>(static_cast<int64_t>(f)); }
} // namespace

void cTextureCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    const char *name = args->PositionalExactly(1)[0];
    // A texture of a material in a resource group (other than 0x1c0532fa) is named within the group (0xae7340, not
    // ours: the resolved name written to the string).
    cRZString resolved;
    uint32_t group = State()->mDefinitionGroup;
    if (group != 0 && group != 0x1c0532fa) {
        nGZSceneGraph::ResolveResourceName(resolved.AsInterface(), name, group, nullptr);
        name = resolved.ToChar();
    }
    const char *const *noise = args->TakeSwitchArgumentsExactly("noise", 3);
    const char *const *rampH = args->TakeSwitchArgumentsExactly("rampH", 3);
    const char *const *rampV = args->TakeSwitchArgumentsExactly("rampV", 3);
    const char *const *mipTest = args->TakeSwitchArgumentsExactly("mipTest", 1);
    const char *const *normalCube = args->TakeSwitchArgumentsExactly("normalizationCubeMap", 1);
    const char *const *falloffCube = args->TakeSwitchArgumentsExactly("alphaFalloffCubeMap", 4);
    const char *const *colorBuffer = args->TakeSwitchArgumentsExactly("colorBufferIndex", 1);
    int32_t colorBufferIndex = 0;
    if (colorBuffer) colorBufferIndex = ParserFace(State()).EvalInt(colorBuffer[0]);
    args->CheckSwitchesUsed();
    cp::ThrowUnless(args->SwitchCount() <= 1, "Conflicting switches");
    cp::ThrowUnless(State()->mSamplerCount != 0, "Bad sampler reg");
    // With every viewer render type bit set (0x7800), a texture whose first level is a render target is named after
    // its size ("texDensity_%d_%d").
    cRZString sized;
    int32_t width = 0, height = 0;
    if ((State()->mRenderShaderContextData.w[2] & 0x7800) == 0x7800) {
        uint32_t id = Manager()->FindOrLoad(name);
        nGZSceneGraph::cTextureHandle handle(id);
        cITexture *texture;
        nGZGraphic4::cITextureBase *level;
        if (handle.mId != nGZSceneGraph::cTextureHandle::kNone && (texture = static_cast<cITexture *>(handle.Get())) != nullptr && texture->GetKind() == 4 &&
            (level = texture->GetDeviceTexture(0)) != nullptr && level->IsCreated()) {
            width = level->GetWidth(0);
            height = level->GetHeight(0);
            sized.Sprintf("texDensity_%d_%d", width, height);
            name = sized.ToChar();
        }
    }
    // A texture the manager does not have yet is made when the line asks for a generated one (the generators in
    // SGUtilitiesTexture.cpp each write the new texture over the counted pointer), and added.
    // ORIGINAL-BUG: a generator overwrites *out without releasing what it held, so when a line asks for more than one
    // generated texture (or a sized density one and another), every texture but the last leaks a reference.
    if (!Manager()->Has(name)) {
        UnknownRef image;
        if (width > 0 && height > 0)
            MakeDensityTexture(width, height, 240.0f, 60.0f, image.AsPPVoid());
        ParserFace face(State());
        if (noise) {
            Vec2 cells, scale;
            face.EvalVector2(&cells.x, noise[0], 2);
            float octaves = face.EvalFloat(noise[1]);
            face.EvalVector2(&scale.x, noise[2], 2);
            void **out = image.AsPPVoid();
            MakeNoiseTexture(Truncate(cells.x), Truncate(cells.y), Truncate(octaves), scale.x, scale.y, out);
        }
        if (rampH) {
            Vec2 size;
            Vec3 from, to;
            face.EvalVector2(&size.x, rampH[0], 2);
            face.EvalVector3(&from.x, rampH[1], 3);
            face.EvalVector3(&to.x, rampH[2], 3);
            void **out = image.AsPPVoid();
            MakeRampHTexture(Truncate(size.x), Truncate(size.y), &from.x, &to.x, out);
        }
        if (rampV) {
            Vec2 size;
            Vec3 from, to;
            face.EvalVector2(&size.x, rampV[0], 2);
            face.EvalVector3(&from.x, rampV[1], 3);
            face.EvalVector3(&to.x, rampV[2], 3);
            void **out = image.AsPPVoid();
            MakeRampVTexture(Truncate(size.x), Truncate(size.y), &from.x, &to.x, out);
        }
        if (mipTest) {
            Vec2 size;
            face.EvalVector2(&size.x, mipTest[0], 2);
            void **out = image.AsPPVoid();
            MakeMipTestTexture(Truncate(size.x), Truncate(size.y), out);
        }
        if (normalCube) {
            uint32_t size = face.EvalUint(normalCube[0]);
            void **out = image.AsPPVoid();
            MakeNormalCubeTexture(size, out);
        }
        if (falloffCube) {
            uint32_t size = face.EvalUint(falloffCube[0]);
            Vec3 color;
            Vec2 range;
            face.EvalVector3(&color.x, falloffCube[1], 3);
            face.EvalVector2(&range.x, falloffCube[2], 2);
            float power = face.EvalFloat(falloffCube[3]);
            void **out = image.AsPPVoid();
            MakeFalloffCubeTexture(size, &range.x, &color.x, static_cast<int32_t>(power), out);
        }
        if (image)
            Manager()->Add(image.Get(), name, 1);
    }
    // The texture with its default filter and mip filter states, registered with the manager (slot 27); each sampler
    // of the block gets the states and the texture (the shader's slots 11 and 13), once (slot 25: already given one?).
    nGZSceneGraph::cTextureHandle bound(name);
    // The states are built on the stack (0x14 bytes each). The original leaves their pad bytes as its stack held them;
    // Make<T> zeroes them (nothing reads the pad).
    auto filter = g4::cStateHeader::Make<g4::cTextureFilterState>(0x1e);
    filter.mSampler = 0;
    filter.mMinFilter = 0;
    filter.mMagFilter = 0;
    filter.mMaxAnisotropy = 1;
    auto mip = g4::cStateHeader::Make<g4::cTextureMipFilterState>(0x1f);
    mip.mSampler = 0;
    mip.mMipFilter = 0;
    mip.mLodBias = 0.0f;
    Manager()->SamplerStates(&filter, &mip, static_cast<cIGZUnknown *>(bound.Get()));
    for (uint32_t i = 0; i < State()->mSamplerCount; ++i) {
        cMaterialParser *state = State();
        uint32_t sampler = state->mSamplers[i];
        void *const taken = Shader(state)->TextureOf(state->mPassIndex, sampler);
        cp::ThrowUnless(taken == nullptr, "A texture was already set for this sampler");
        filter.mSampler = sampler;
        Shader(State())->AddPassName(State()->mPassIndex, &filter);
        mip.mSampler = sampler;
        Shader(State())->AddPassName(State()->mPassIndex, &mip);
        Shader(State())->SetTexture(State()->mPassIndex, sampler, name, colorBufferIndex);
    }
}

const char *cTextureCommand::GetName() { return "texture"; }

} // namespace nGZSceneGraph
