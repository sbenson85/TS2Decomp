// Differential tests for the material script's top-level commands as real classes (lane 261128e; src/gz/MaterialCommands.cpp,
// src/gz/CommandBase.cpp): the Execute bodies of flushMaterials, bindMaterials, enableSoftwareVertexPrograms,
// enableShaderProgramDebugging, defaultMaterial and material, and every slot of the nine classes
// cMaterialParser::Initialise builds, called through the game's vtable on an object built as the original Initialise built
// it (MakeChild: operator new, the base's constructor, the game vtable) and through ours on `new` of our class. Lane
// 261128g added the 22 render state commands (src/gz/MaterialStateCommands.cpp) to the slot test; their Execute bodies
// are tested in gz_material_state_commands.cpp. Lane 261129i added the last hook-shaped classes the blocks build (shader,
// pass, sampler, texture, and shaderSource, the one meta command: its slots 9 Open and 10 HandleLine called here too).
// The world: tests/gz_material_commands.h.
#include "gz/CommandLayout.h"
#include "gz_material_commands.h"
#include "slot_call.h"


#include "gz/CommandBase.h"
#include "gz/GraphicServices.h" // SetCurrentDeviceFlag, stood in
#include "gz/MaterialStateCommands.h"

using namespace mattest;

namespace {

using ExecuteFn = void(__thiscall *)(void *, void *);

// ---- what the commands reach besides the world ------------------------------------------------------------------------

// The string pool behind the state's default material cell (GetCachedObjectB, cell 0x10f9070): slot 5 opens a name
// (name, flags) to a value, 6 adds a reference, 7 drops one. Planted in the image's cell for the test's life.
struct Pool {
    difftest::Context &ctx;
    FakeVTable vt{40};
    FakeObject object{vt.slots, {0, 0, 0}};
    void *saved;
    explicit Pool(difftest::Context &c) : ctx(c)
    {
        vt.Set<5>(2);
        vt.Set<6>(1);
        vt.Set<7>(1);
        saved = *ctx.image.At<void *>(0x10f9070);
        *ctx.image.At<void *>(0x10f9070) = &object;
    }
    ~Pool() { *ctx.image.At<void *>(0x10f9070) = saved; }
    Pool(const Pool &) = delete;
    Pool &operator=(const Pool &) = delete;
};

// The device flag setter (0x18af30, ours: nGZGraphic4::SetCurrentDeviceFlag, tested in gz_graphic_services_oz.cpp), stood
// in on both sides: the image's body for the original, ours for our commands.
uint32_t gFlagResult = 0;
bool __cdecl StandSetDeviceFlag(uint32_t mask, uint32_t on)
{
    difftest::NotCounted bookkeeping;
    gLog.push_back({41, 0, 0, {mask, on, 0, 0}});
    return static_cast<bool>(gFlagResult & 1);
}
struct FlagStand {
    shape::CodePatch image{0x18af30u, shape::CodeOf(&StandSetDeviceFlag)};
    shape::CodePatch ours{shape::CodeOf(&nGZGraphic4::SetCurrentDeviceFlag), shape::CodeOf(&StandSetDeviceFlag)};
};

// A plain command's state (+0xc) is the material parser's state object.
void PlainState(World &w) { *reinterpret_cast<void **>(w.cmd + 0xc) = w.state; }

// Top level mostly; sometimes inside a block (throws), at the 0 / 1 edge.
uint32_t BlockDepth(std::mt19937 &gen) { return gen() % 4 == 0 ? (gen() % 3 == 0 ? gen() : gen() % 3) : 0; }
// One argument (the command's name) mostly; sometimes none or two (throws), at the 1 edge.
uint32_t ArgumentCount(std::mt19937 &gen) { return gen() % 4 == 0 ? (gen() % 2 ? 0 : 2 + gen() % 2) : 1; }

template <class C> void PlainExecuteTest(difftest::Context &ctx, uint32_t rva, int cases, void (*setup)(World &, std::mt19937 &) = nullptr)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    Stands stands;
    ProgramStands programs;
    FlagStand flags;
    Pool pool(ctx);
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        PlainState(w);
        w.SaneFields();
        w.Put(0x1d0, BlockDepth(gen));
        w.argsVt.ret[7] = ArgumentCount(gen);
        gFlagResult = gen();
        if (setup) setup(w, gen);
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); });
        gSwitches.clear();
    }
}

} // namespace

// ---- the plain commands' Execute ---------------------------------------------------------------------------------------

DIFF_TEST(FlushMaterialsCommand_Execute, 0xad3dc0)
{
    PlainExecuteTest<sg::cFlushMaterialsCommand>(ctx, 0xad3dc0, 120, [](World &w, std::mt19937 &gen) {
        // The default states (fake objects, some null) and the default material cell (set, or none: 0xffffffff).
        w.withDefaultStates = gen() % 5 != 0;
        w.defaultStates.clear();
        const size_t n = gen() % 4;
        for (size_t k = 0; k < n; ++k) w.defaultStates.push_back(w.Object(kDefaultState));
        w.defaultCapacity = n + gen() % 3;
        w.Put(0x1b8, gen() % 3 == 0 ? 0xffffffffu : (gen() % 4 == 0 ? 0xfffffffeu : gen()));
    });
}

DIFF_TEST(BindMaterialsCommand_Execute, 0xad1940)
{
    PlainExecuteTest<sg::cBindMaterialsCommand>(ctx, 0xad1940, 60);
}

DIFF_TEST(EnableSoftwareVertexProgramsCommand_Execute, 0xad2c80)
{
    PlainExecuteTest<sg::cEnableSoftwareVertexProgramsCommand>(ctx, 0xad2c80, 60);
}

DIFF_TEST(EnableShaderProgramDebuggingCommand_Execute, 0xad2bc0)
{
    PlainExecuteTest<sg::cEnableShaderProgramDebuggingCommand>(ctx, 0xad2bc0, 200, [](World &w, std::mt19937 &gen) {
        // No positional arguments mostly (the 0 edge); the switches: neither, one, both, with values that test the low
        // byte (0x100 is false as a bool return, 0x80 true).
        w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsTakeSwitch);
        w.argsVt.ret[8] = gen() % 4 == 0 ? (gen() % 2 ? 1 : gen()) : 0;
        static const uint32_t kValues[] = {1, 0x80, 0x100, 0xffffff00u, 0x12345601u};
        gSwitches.clear();
        const unsigned mask = gen() % 4;
        if (mask & 1) gSwitches.push_back({"vertex", kValues[gen() % std::size(kValues)]});
        if (mask & 2) gSwitches.push_back({"pixel", kValues[gen() % std::size(kValues)]});
        if (gen() % 5 == 0) gSwitches.push_back({"other", 1});
        w.state[0x272] = static_cast<uint8_t>(gen());
    });
}

DIFF_TEST(DefaultMaterialCommand_Execute, 0xad2760)
{
    // The pool's answers: a value, or none (0xffffffff); the cell's old value set or none.
    PlainExecuteTest<sg::cDefaultMaterialCommand>(ctx, 0xad2760, 120, [](World &w, std::mt19937 &gen) {
        auto *object = *GameAddress<FakeObject *>(0x10f9070);
        auto *poolVt = reinterpret_cast<FakeVTable *>(static_cast<char *>(object->vtable) - offsetof(FakeVTable, slots));
        poolVt->ret[5] = gen() % 3 == 0 ? 0xffffffffu : gen();
        poolVt->ret[6] = gen();
        poolVt->ret[7] = gen();
        w.Put(0x1b8, gen() % 3 == 0 ? 0xffffffffu : gen());
        w.argsVt.ret[11] = gen() % 8 == 0 ? reinterpret_cast<uint32_t>(w.argv + 3) : reinterpret_cast<uint32_t>(w.argv);
    });
}

// ---- material ----------------------------------------------------------------------------------------------------------

DIFF_TEST(MaterialCommand_Execute, 0xad4570)
{
    auto orig = ctx.Original<ExecuteFn>(0xad4570);
    Stands stands;
    std::mt19937 gen(0xad4570);
    for (int i = 0; i < 120; ++i) {
        World w(gen);
        w.AsBlock();
        w.SaneFields();
        w.Put(0x1d0, gen() % 5 == 0 ? (gen() % 2 ? gen() : gen() % 7) : 1 + gen() % 2); // 1 and 2 pass
        w.argsVt.ret[7] = ArgumentCount(gen);
        char what[64];
        std::snprintf(what, sizeof(what), "material Execute case %d", i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<sg::cMaterialCommand *>(w.cmd)->sg::cMaterialCommand::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); });
    }
}

// ---- every slot of the nine classes, both tables -----------------------------------------------------------------------

namespace {

using slotcall::Slot;

struct CommandCase {
    const char *name;
    uint32_t gameVt;
    bool block;
    void *(*make)();
    const char *children[4]; // names a block's FindCommand is asked for (null ends)
    bool meta = false;       // a meta command (cMetaCommandT, 0xc bytes: the state at +8; slots 9 Open, 10 HandleLine)
};

template <class C> void *Make() { return new C; }

const CommandCase kCommands[] = {
    {"flushMaterials", 0xe7a13c, false, &Make<sg::cFlushMaterialsCommand>, {}},
    {"bindMaterials", 0xe7a19c, false, &Make<sg::cBindMaterialsCommand>, {}},
    {"enableSoftwareVertexPrograms", 0xe7a1d8, false, &Make<sg::cEnableSoftwareVertexProgramsCommand>, {}},
    {"enableShaderProgramDebugging", 0xe7a224, false, &Make<sg::cEnableShaderProgramDebuggingCommand>, {}},
    {"defaultMaterial", 0xe7bff4, false, &Make<sg::cDefaultMaterialCommand>, {}},
    {"material", 0xe7bf74, true, &Make<sg::cMaterialCommand>, {"materialAttributes", "preCreate", "shader", "SHADER"}},
    {"materialDefinition", 0xe7a330, true, &Make<sg::cMaterialDefinitionCommand>, {"setDefinition", "addParam", "AddParam", "material"}},
    {"defaultState", 0xe7bfac, true, &Make<sg::cDefaultStateCommand>, {"renderTarget", "cullMode", "fog", "validateRenderShaderContext"}},
    {"shaderProgram", 0xe7b4e0, true, &Make<sg::cShaderProgramCommand>, {"shaderSource", "ShaderSource", "shaderFragment", "bindConstants"}},
    // The render state commands (lane 261128g, src/gz/MaterialStateCommands.cpp).
    {"cullMode", 0xe7aba8, false, &Make<sg::cCullModeCommand>, {}},
    {"fillMode", 0xe7abe0, false, &Make<sg::cFillModeCommand>, {}},
    {"shading", 0xe7ac18, false, &Make<sg::cShadingCommand>, {}},
    {"colorWriteEnable", 0xe7ac4c, false, &Make<sg::cColorWriteEnableCommand>, {}},
    {"alphaBlend", 0xe7aca0, false, &Make<sg::cAlphaBlendCommand>, {}},
    {"alphaTest", 0xe7ace8, false, &Make<sg::cAlphaTestCommand>, {}},
    {"alphaTestFunction", 0xe7ad20, false, &Make<sg::cAlphaTestFunctionCommand>, {}},
    {"depthTest", 0xe7ad60, false, &Make<sg::cDepthTestCommand>, {}},
    {"depthTestFunction", 0xe7adac, false, &Make<sg::cDepthTestFunctionCommand>, {}},
    {"forceDepthTestFailCondition", 0xe7adec, false, &Make<sg::cForceDepthTestFailConditionCommand>, {}},
    {"applyStencilStateForOverlappingReflections", 0xe7ae88, false, &Make<sg::cApplyStencilStateForOverlappingReflectionsCommand>, {}},
    {"stencil", 0xe7aee0, false, &Make<sg::cStencilCommand>, {}},
    {"stencilFunction", 0xe7af18, false, &Make<sg::cStencilFunctionCommand>, {}},
    {"stencilOperation", 0xe7af68, false, &Make<sg::cStencilOperationCommand>, {}},
    {"fog", 0xe7afc8, false, &Make<sg::cMaterialFogCommand>, {}},
    {"addSpecular", 0xe7b078, false, &Make<sg::cAddSpecularCommand>, {}},
    {"textureAddressing", 0xe7b0b0, false, &Make<sg::cTextureAddressingCommand>, {}},
    {"texCoordInterpolation", 0xe7b0f0, false, &Make<sg::cTexCoordInterpolationCommand>, {}},
    {"textureFilterHint", 0xe7b134, false, &Make<sg::cTextureFilterHintCommand>, {}},
    {"textureFilter", 0xe7b1a4, false, &Make<sg::cTextureFilterCommand>, {}},
    {"textureMIPFilterHint", 0xe7b1e0, false, &Make<sg::cTextureMipFilterHintCommand>, {}},
    {"textureMIPFilter", 0xe7b224, false, &Make<sg::cTextureMipFilterCommand>, {}},
    // The pass block's fixed-function commands (lane 261129d, src/gz/MaterialPassCommands.cpp).
    {"ffDepthOffset", 0xe7a520, false, &Make<sg::cFFDepthOffsetCommand>, {}},
    {"nonStandardLight", 0xe7a650, false, &Make<sg::cNonStandardLightCommand>, {}},
    {"ffIdentityModelTransform", 0xe7a828, false, &Make<sg::cFFIdentityModelTransformCommand>, {}},
    {"ffScaleModelTransform", 0xe7a898, false, &Make<sg::cFFScaleModelTransformCommand>, {}},
    {"ffLighting", 0xe7a8dc, false, &Make<sg::cFFLightingCommand>, {}},
    {"ffPerVertexColor", 0xe7a93c, false, &Make<sg::cFFPerVertexColorCommand>, {}},
    {"outVertexFormat", 0xe7b2b4, false, &Make<sg::cOutputVertexFormatCommand>, {}},
    {"renderTarget", 0xe7a37c, false, &Make<sg::cRenderTargetCommand>, {}},
    // The shader commands (lane 261129c, src/gz/MaterialShaderCommands.cpp).
    {"validateRenderShaderContext", 0xe7b7e8, false, &Make<sg::cValidateRenderShaderContextCommand>, {}},
    {"vertexFormatPred", 0xe7b914, false, &Make<sg::cVertexFormatPredicateCommand>, {}},
    {"flagPred", 0xe7b954, false, &Make<sg::cFlagPredicateCommand>, {}},
    {"numLightsPred", 0xe7b98c, false, &Make<sg::cNumLightsPredicateCommand>, {}},
    {"numPoseTransformsPred", 0xe7b9c8, false, &Make<sg::cNumPoseTransformsPredicateCommand>, {}},
    {"numMorphTargetsPred", 0xe7ba18, false, &Make<sg::cNumMorphTargetsPredicateCommand>, {}},
    {"viewerRenderTypePred", 0xe7ba58, false, &Make<sg::cViewerRenderTypePredicateCommand>, {}},
    {"supportedRenderShaderContexts", 0xe7ba9c, false, &Make<sg::cSupportedRenderShaderContextsCommand>, {}},
    {"sendNotifyString", 0xe7a4e0, false, &Make<sg::cSendNotifyStringCommand>, {}},
    {"renderClipSpaceRect", 0xe7a4a0, false, &Make<sg::cRenderClipSpaceRectCommand>, {}},
    // The definition, attribute and program commands (lane 261129e, src/gz/MaterialDefinitionCommands.cpp).
    {"setDefinition", 0xe7a29c, false, &Make<sg::cSetDefinitionCommand>, {}},
    {"addParam", 0xe7a2f8, false, &Make<sg::cAddParamCommand>, {}},
    {"attribute", 0xe7bd90, false, &Make<sg::cMaterialAttributeCommand>, {}},
    {"attributes", 0xe7be44, true, &Make<sg::cMaterialAttributesCommand>, {"attribute", "ATTRIBUTE", "attributes", "x"}},
    {"preCreate", 0xe7be88, true, &Make<sg::cPreCreateCommand>, {}},
    {"shaderFragment", 0xe7b334, false, &Make<sg::cShaderFragmentCommand>, {}},
    {"bindConstants", 0xe7b384, false, &Make<sg::cBindShaderProgramConstantsCommand>, {}},
    // The texture stage commands (lane 261129f, src/gz/MaterialStageCommands.cpp).
    {"colorScalar", 0xe7aff8, false, &Make<sg::cColorScalarCommand>, {}},
    {"ffMatCoef", 0xe7a9dc, false, &Make<sg::cFFMaterialCoefCommand>, {}},
    {"ffTextureMatrix", 0xe7aa5c, false, &Make<sg::cFFTextureMatrixCommand>, {}},
    {"textureBlend", 0xe7b264, false, &Make<sg::cTextureBlendCommand>, {}},
    {"ffTextureCoordsSource", 0xe7a998, false, &Make<sg::cFFTextureCoordsSourceCommand>, {}},
    {"textureTransformType", 0xe7ab64, false, &Make<sg::cTextureTransformTypeCommand>, {}},
    {"textureTileAnimation", 0xe7a690, false, &Make<sg::cTextureTileAnimationCommand>, {}},
    {"textureMatrixAnimation", 0xe7a7bc, false, &Make<sg::cTextureMatrixAnimationCommand>, {}},
    {"stage", 0xe7bb68, true, &Make<sg::cStageCommand>, {"textureBlend", "TextureBlend", "texture", "ffMatCoef"}},
    // The blocks' last hook-shaped children (lane 261129i, src/gz/MaterialCommands.cpp).
    {"shader", 0xe7bf0c, true, &Make<sg::cShaderCommand>, {"pass", "PASS", "flagPred", "sendNotifyString"}},
    {"pass", 0xe7bc84, true, &Make<sg::cPassCommand>, {"stage", "sampler", "SAMPLER", "ffDepthOffset"}},
    {"sampler", 0xe7bbbc, true, &Make<sg::cSamplerCommand>, {"texture", "TEXTURE", "textureFilter", "textureMIPFilter"}},
    {"texture", 0xe7a55c, false, &Make<sg::cTextureCommand>, {}},
    {"shaderSource", 0xe7b2f0, false, &Make<sg::cShaderSourceCommand>, {}, true},
};

// A word of a side's log: the object under test as an offset tag, the world's parts as tags, anything else as it is.
struct Normal {
    uint32_t object = 0;
    World *w = nullptr;
    uint32_t operator()(uint32_t v) const
    {
        if (v - object < 0x44) return 0x0b1e0000u + (v - object);
        if (v - reinterpret_cast<uint32_t>(w->state) < kStateSize) return 0x57a70000u + (v - reinterpret_cast<uint32_t>(w->state));
        if (v == reinterpret_cast<uint32_t>(w->parser)) return 0x9a500000u;
        if (v == reinterpret_cast<uint32_t>(w->args)) return 0xa9650000u;
        return v;
    }
};

void PushText(std::vector<uint32_t> &b, const char *s)
{
    if (!s) {
        b.push_back(0xdead0000u);
        return;
    }
    const size_t n = std::strlen(s);
    b.push_back(0x7e470000u | uint32_t(n));
    for (size_t i = 0; i < n; ++i) b.push_back(static_cast<uint8_t>(s[i]));
}

// The original's side: a command built by the game's base constructor, with the class's own game vtable stored.
void *GameCommand(uint32_t vtable, bool meta, bool block)
{
    const auto build = [vtable](auto *memory) -> void * {
        auto *const command = memory->Construct();
        command->mVTable = GameAddress(vtable);
        return command;
    };
    if (meta) return build(static_cast<cp::cMetaCommand *>(::operator new(sizeof(cp::cMetaCommandT))));
    if (block) return build(static_cast<cp::cBlockCommandBase *>(::operator new(sizeof(cp::cBlockCommandT))));
    return build(static_cast<cp::cCommand *>(::operator new(sizeof(cp::cCommandT))));
}

// One side: every slot of `object` in a fixed order, everything it answers and leaves into `b`.
void RunSlots(std::vector<uint32_t> &b, World &w, const CommandCase &c, void *object, std::mt19937 &gen, shape::DeleteRecorder &deletes)
{
    Normal norm{reinterpret_cast<uint32_t>(object), &w};
    auto word = [&](uint32_t offset) { return *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(object) + offset); };
    gLog.clear();
    gLog.reserve(256);
    slotcall::gStackSkew = 0;
    // 0 QueryInterface: cICommand, cIBlockCommand, the unknown id 1, others; the out-parameter preset, or null.
    static const uint32_t kIids[] = {1, 0xaada39c7u, 0xcada39cdu, 0xcae872f1u, 0, 0x12345678u, 0xaada39c6u};
    for (uint32_t iid : kIids) {
        uint32_t out = 0x5e5e5e5eu;
        const bool none = gen() % 5 == 0;
        b.push_back(Slot(object, 0, iid, none ? nullptr : &out) & 0xff);
        b.push_back(norm(out));
    }
    // 1 AddRef, 2 Release (not the last reference).
    b.push_back(Slot(object, 1));
    b.push_back(Slot(object, 1));
    b.push_back(Slot(object, 2));
    // 3 SetContext: the parser kept, the state (the face less 4); a block's value and case flag.
    Slot(object, 3, w.parser, w.state + 4);
    for (uint32_t offset = 4; offset < (c.meta ? 0xcu : 0x10u); offset += 4) b.push_back(norm(word(offset)));
    if (c.block) {
        auto *block = static_cast<cp::cBlockCommandBase *>(object);
        b.push_back(block->mCommands.size);
        b.push_back(block->mCommands.bucketCount);
        b.push_back(word(0x3c) & 0xff);
        b.push_back(norm(word(0x40)));
    }
    // 5 GetName, 6 GetHelp, 7, 8.
    PushText(b, reinterpret_cast<const char *>(Slot(object, 5)));
    for (uint32_t i = 0; i < 3; ++i) b.push_back(Slot(object, 6, i));
    b.push_back(Slot(object, 7) & 0xff);
    b.push_back(Slot(object, 8));
    if (c.block) {
        // 11 FindCommand (name, length) over the children's names (some in another case) and a name past 0x80 bytes.
        for (const char *name : c.children) {
            if (!name) break;
            void *found = reinterpret_cast<void *>(Slot(object, 11, name, uint32_t(std::strlen(name))));
            PushText(b, found ? reinterpret_cast<const char *>(Slot(found, 5)) : nullptr);
        }
        const std::string longName(0x90, 'q');
        b.push_back(Slot(object, 11, longName.c_str(), uint32_t(longName.size())) != 0);
        // 10 AddCommand: a setDefinition command filed (it gets the block's parser and value).
        void *child = GameCommand(0xe7a29c, false, false); // as the game's block makes its children
        Slot(object, 10, child);
        auto *block = static_cast<cp::cBlockCommandBase *>(object);
        b.push_back(block->mCommands.size);
        b.push_back(norm(*reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(child) + 4)));
        b.push_back(*reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(child) + 8));
        b.push_back(norm(*reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(child) + 0xc)));
        void *again = reinterpret_cast<void *>(Slot(object, 11, "setDefinition", 13u));
        b.push_back(again == child);
        // 9 EndBlock.
        Slot(object, 9);
    }
    if (c.meta) {
        // 9 Open (rest): words after the name (nothing opens) or none (the meta block opens).
        for (const char *rest : {"  more", "", " \t"}) Slot(object, 9, rest);
        // 10 HandleLine (line, active): the end line (the block closes), a command line inactive (the flag's low byte
        // is 0) and active (the line is rewritten). Not a source line: that appends to the state's heap string.
        const struct {
            const char *text;
            uint32_t active;
        } lines[] = {{"endShaderSource", 1}, {"__parseCommand y", 0x100}, {"  __parseCommand y", 0x80}, {"endShaderSourceX", 0}};
        for (const auto &l : lines) {
            w.lineVt.ret[5] = reinterpret_cast<uint32_t>(l.text);
            b.push_back(Slot(object, 10, w.line, l.active) & 0xff);
        }
        gPositionalCount = 0; // Execute below: no line, the meta block opens
    }
    // 4 Execute: inside a block (depth 7), every command throws before touching more than the face.
    w.Put(0x1d0, 7);
    const Outcome o = RunGuarded([&] { Slot(object, 4, w.args); });
    b.push_back(o.threw);
    for (char ch : o.detail) b.push_back(static_cast<uint8_t>(ch));
    for (const Event &e : gLog) {
        b.push_back(uint32_t(e.object));
        b.push_back(uint32_t(e.slot));
        b.push_back(norm(e.self));
        for (uint32_t a : e.args) b.push_back(norm(a));
    }
    b.push_back(uint32_t(slotcall::gStackSkew));
    // The last references released: the deleting destructor (slot 9 / 12) and what the object owned.
    uint32_t counts[16] = {};
    int n = 0;
    // A block's own blocks, read before the release, so each freed block is named by its role and the order of the
    // destructor's frees is compared: the table's sentinel (+0x14), its bucket storage (+0x1c) and the name pool's
    // sentinel (+0x30).
    void *roles[3] = {};
    if (c.block) {
        const auto *bytes = static_cast<const uint8_t *>(object);
        std::memcpy(&roles[0], bytes + 0x14, 4);
        std::memcpy(&roles[1], bytes + 0x1c, 4);
        std::memcpy(&roles[2], bytes + 0x30, 4);
    }
    deletes.Begin();
    for (; n < 16; ++n)
        if ((counts[n] = Slot(object, 2)) == 0) break;
    deletes.End();
    for (int i = 0; i <= n && i < 16; ++i) b.push_back(counts[i]);
    b.push_back(uint32_t(deletes.Count()));
    const uint32_t size = c.block ? 0x44u : c.meta ? 0xcu : 0x10u;
    for (int i = 0; i < deletes.Count(); ++i) {
        const auto &d = deletes.At(i);
        if (d.block == object) {
            // The size passed to delete: the image's unsized delete or ours sized (the image's sized delete
            // 0x824624 ignores it, so nothing the game does depends on it).
            b.push_back(0x5e1f0000u | (d.size == 0 || d.size == size ? 1u : d.size));
        } else {
            uint32_t role = 0x0e1e0000u;
            for (uint32_t k = 0; k < 3; ++k)
                if (roles[k] && d.block == roles[k]) role += k + 1;
            b.push_back(role);
        }
    }
    deletes.Release();
}

} // namespace

DIFF_TEST(MaterialParserCommands_Slots, 0xaf7c30)
{
    // Also, through the game's vtables and ours: 0x145260, 0x1d0be0, 0x24c810, 0x12e40, 0x147480, 0x6c6b0, 0x247a60 (the
    // plain commands' base), 0xaf7c00, 0x313300, 0x2c3c40, 0x140fe0, 0xaf7cd0, 0xaf7a90, 0x2c2160 (the blocks' base),
    // GetName 0xad96d0, 0xad9580, 0xad9620, 0xad9610, 0xad95d0, 0xad9710, 0xad9720, 0xad95e0, 0xad9870 and SetContext
    // 0xadb060, 0xadb160, 0xadab40, 0xadbdf0; Execute through slot 4. Lane 261129i: the meta base 0xaf7ca0, 0x148fb0,
    // 0x153f70, 0x1b9a50, 0x24c860, 0xacfdc0; GetName 0xad98d0, 0xad9780, 0xad98a0, 0xad99a0, 0xad9900, SetContext
    // 0xadbb60, 0xadb220, 0xadb9b0, EndBlock 0xad9e00, 0xad9bc0, 0xad9de0, Open 0xad8b30, HandleLine 0xad9400.
    Stands stands;
    ProgramStands programs;
    LineGlobals lineGlobals(ctx); // shaderSource's Open and HandleLine
    shape::DeleteRecorder deletes;
    for (const CommandCase &c : kCommands) {
        for (uint32_t seed = 1; seed <= 12; ++seed) {
            std::mt19937 gen(seed * 131 + c.gameVt);
            World w(gen);
            w.SaneFields();
            // The definition and attribute lines read the definition and the attributes object before they look at the
            // depth: present, and the same objects for both sides.
            w.PutObject(0x1d8, kDefinition, false);
            w.PutObject(0x1dc, kOther, false);
            w.PutObject(0x1fc, kShader, false);
            w.parserVt.ret[43] = seed % 3 == 0 ? 0x100u : (seed % 3 == 1 ? 1u : 0x80u); // the case flag's low byte
            std::vector<uint8_t> state(w.state, w.state + kStateSize);
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                std::memcpy(w.state, state.data(), kStateSize);
                std::mt19937 sideGen(seed);
                void *object = side == 0 ? GameCommand(c.gameVt, c.meta, c.block) : c.make();
                RunSlots(r[side], w, c, object, sideGen, deletes);
            }
            ++ctx.cases;
            if (r[0] != r[1]) {
                size_t i = 0;
                while (i < r[0].size() && i < r[1].size() && r[0][i] == r[1][i]) ++i;
                ctx.Fail("%s seed %u: word %u differs (original %08x, ours %08x; sizes %u / %u)", c.name, seed, unsigned(i),
                         i < r[0].size() ? r[0][i] : 0u, i < r[1].size() ? r[1][i] : 0u, unsigned(r[0].size()), unsigned(r[1].size()));
                break;
            }
        }
    }
}
