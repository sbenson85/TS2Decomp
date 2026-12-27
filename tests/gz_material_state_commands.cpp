// Differential tests for the material script's state commands (lane 261128g; src/gz/MaterialStateCommands.cpp): the
// Execute bodies of the 22 child commands the default state and shader blocks build (cullmode .. textureMIPFilter; the
// filter and mip filter pairs share theirs), each run on the same world through the image's body and ours. Their other
// slots (both tables) are in gz_material_parser_commands.cpp (MaterialParserCommands_Slots). The world:
// tests/gz_material_commands.h.
//
// What the commands hand the shader is a render state built on their stack: the fakes of the shader's AddPassName /
// AddName (slots 11 / 12) and the texture fits log its bytes, the bytes the original leaves undefined masked (see
// Defined below).
#include "vt_pairs.h"
#include "gz_material_commands.h"

#include "gz/MaterialStateCommands.h"
#include "gz/TextureSamplerCapsDX.h" // FitTextureSamplerStates / FitCubeTextureSamplerStates, stood in

using namespace mattest;

namespace {

using ExecuteFn = void(__thiscall *)(void *, void *);

uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

// ---- the render states handed on ----------------------------------------------------------------------------------------

// Which switches of stencilOperation the case gives (bit 0 onFail, bit 1 onDepthTestFail): the original leaves a
// state's fail operations as its stack held them when their switch is absent (narrowed: compared only when given).
uint32_t gStencilGiven = 3;

// The bytes of a render state (by its id, byte 4) the original defines: the header (vtable, id, size; byte 5 is
// padding) and each state's fields, not their padding.
bool Defined(uint8_t id, uint32_t i)
{
    if (i < 8) return i != 5;
    switch (id) {
    case 4: case 5: case 6: case 0x13: case 0x15: case 0x1b: return i == 8; // one byte
    case 7: case 0x11: return i < 0xc;                                     // colorWrite's masks, alphaBlend
    case 0x12: case 0x14: case 0x1d: return i < 0xa;                       // two bytes
    case 0x16: return i == 8 || (i >= 0xc && i < 0x10);                    // stencil: enabled, write mask
    case 0x17: return i == 8 || (i >= 0xc && i < 0x14);                    // function, reference, mask
    case 0x18: return (i == 8 && (gStencilGiven & 1)) || (i == 9 && (gStencilGiven & 2)) || i == 0xa;
    case 8: return i < 0x24;                                               // fog
    case 0x1c: return i < 0xf;                                             // sampler, three addressing modes
    case 0x1e: return i < 0xe || (i >= 0x10 && i < 0x14);                  // sampler, min, mag, anisotropy
    case 0x1f: return i < 0xd || (i >= 0x10 && i < 0x14);                  // sampler, mip filter, bias
    default: return true;
    }
}

void ExtraState(const void *p)
{
    const auto *b = static_cast<const uint8_t *>(p);
    uint32_t size = b[6] | (b[7] << 8);
    ExtraWord(size);
    if (size > 0x40) size = 0x40;
    uint8_t copy[0x40];
    std::memcpy(copy, b, size);
    vtpair::ToGameWords(copy, size < 4 ? size : 4); // the state's table: ours or the game's
    for (uint32_t i = 0; i < size; ++i) gExtra.push_back(Defined(b[4], i) ? copy[i] : 0xeeu);
}

// The shader's slot 11 (AddPassName(pass, state)) and 12 (AddName(state)).
uint32_t __fastcall ShaderAddPassName(void *self, void *, uint32_t pass, const void *state)
{
    Record(self, 11, pass, Arg(state));
    ExtraState(state);
    return 0;
}
uint32_t __fastcall ShaderAddName(void *self, void *, const void *state)
{
    Record(self, 12, Arg(state));
    ExtraState(state);
    return 0;
}

// ---- the textures the sampler commands fit to -----------------------------------------------------------------------------

// cITexture: 3 Restore, 5 GetKind (4 2D, 6 cube, 7 render target), 6 IsCreated, 8 GetDeviceTexture(face).
struct FakeTexture {
    FakeVTable vt;
    FakeObject object;
    explicit FakeTexture(int id) : vt(id), object{vt.slots, {0, 0, 0}} { vt.Set<8>(1); }
    FakeTexture(const FakeTexture &) = delete;
    FakeTexture &operator=(const FakeTexture &) = delete;
};

// The shader's slot 25 (TextureOf(pass, sampler)): the queue's next texture (null past its end).
std::vector<void *> gTextures;
size_t gTextureIndex = 0;
void *__fastcall ShaderTextureOf(void *self, void *, uint32_t pass, uint32_t sampler)
{
    Record(self, 25, pass, sampler);
    return gTextureIndex < gTextures.size() ? gTextures[gTextureIndex++] : nullptr;
}

// The texture fits (__cdecl filter, mip, device texture), stood in on both sides: they log what they are given and
// change every field of both states (so which state is fitted, and whether it is a fresh copy, shows).
void StandFit(int id, uint8_t *filter, uint8_t *mip, uint32_t texture)
{
    difftest::NotCounted bookkeeping;
    gLog.push_back({id, 0, 0, {Arg(filter), Arg(mip), texture, 0}});
    ExtraState(filter);
    ExtraState(mip);
    filter[8] ^= 0x40;
    filter[0xc] += 1;
    filter[0xd] ^= 2;
    *reinterpret_cast<uint32_t *>(filter + 0x10) += 3;
    mip[8] ^= 0x20;
    mip[0xc] += 5;
    *reinterpret_cast<uint32_t *>(mip + 0x10) ^= 0x100;
}
void __cdecl StandFit2D(uint8_t *filter, uint8_t *mip, uint32_t texture) { StandFit(43, filter, mip, texture); }
void __cdecl StandFitCube(uint8_t *filter, uint8_t *mip, uint32_t texture) { StandFit(44, filter, mip, texture); }
struct FitStands {
    shape::CodePatch image2D{0x18cc40u, shape::CodeOf(&StandFit2D)};
    shape::CodePatch ours2D{shape::CodeOf(&nGZGraphic4::FitTextureSamplerStates), shape::CodeOf(&StandFit2D)};
    shape::CodePatch imageCube{0x18e320u, shape::CodeOf(&StandFitCube)};
    shape::CodePatch oursCube{shape::CodeOf(&nGZGraphic4::FitCubeTextureSamplerStates), shape::CodeOf(&StandFitCube)};
};

// ---- the parser face's evaluations ------------------------------------------------------------------------------------------

// Each of EvalBool (30), EvalFloat (31, as float bits), EvalInt (32), EvalUint (33) answers its sequence in turn.
std::vector<uint32_t> gSeq[4];
size_t gSeqIndex[4];
uint32_t Next(int k) { return gSeq[k].empty() ? 0 : gSeq[k][gSeqIndex[k]++ % gSeq[k].size()]; }
uint32_t __fastcall FaceEvalBool(void *self, void *, const char *text) { Record(self, 30, reinterpret_cast<uint32_t>(text)); return Next(0); }
float __fastcall FaceEvalFloat(void *self, void *, const char *text)
{
    Record(self, 31, reinterpret_cast<uint32_t>(text));
    const uint32_t bits = Next(1);
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
uint32_t __fastcall FaceEvalInt(void *self, void *, const char *text) { Record(self, 32, reinterpret_cast<uint32_t>(text)); return Next(2); }
uint32_t __fastcall FaceEvalUint(void *self, void *, const char *text) { Record(self, 33, reinterpret_cast<uint32_t>(text)); return Next(3); }

// EvalVector3 (35: out, text, least) writes gVector to out and answers out, or (gVectorElsewhere) another vector.
float gVector[3], gVectorOther[3];
bool gVectorElsewhere = false;
float *__fastcall FaceEvalVector3(void *self, void *, float *out, const char *text, uint32_t least)
{
    Record(self, 35, Arg(out), reinterpret_cast<uint32_t>(text), least);
    std::memcpy(out, gVector, sizeof(gVector));
    return gVectorElsewhere ? gVectorOther : out;
}

const uint32_t kBools[] = {0, 1, 0x80, 0x100, 0xffffff00u, 0x12345601u, 0xfe};
const uint32_t kInts[] = {0, 1, 0xff, 0x100, 0x1ff, 0xffffffffu, 0x7fffffffu, 0x80000000u, 2, 16};
const float kFloats[] = {0.0f, 1.0f, -0.0f, 0.5f, -3.25f, 1e30f, 1e-30f, 255.0f};

uint32_t Pick(std::mt19937 &gen, const uint32_t *values, size_t n) { return gen() % 5 == 0 ? gen() : values[gen() % n]; }

// ---- the argument list's switches with values ----------------------------------------------------------------------

// Slot 2 (TakeSwitchArguments(name, &count, least, most)) and 3 (TakeSwitchArgumentsExactly(name, n)): the switch's
// values (null when absent) and, for slot 2, its count; the name logged as its text.
struct SwitchCase {
    uint32_t hash;
    uint32_t count;
    const char *const *values;
};
std::vector<SwitchCase> gSwitchTable;
const SwitchCase *FindSwitch(const char *name)
{
    const uint32_t h = TextHash(name);
    for (const auto &s : gSwitchTable)
        if (s.hash == h) return &s;
    return nullptr;
}
const char *const *__fastcall ArgsSwitchValues(void *self, void *, const char *name, uint32_t *count, uint32_t least, uint32_t most)
{
    Record(self, 2, TextHash(name), Arg(count), least, most);
    const SwitchCase *s = FindSwitch(name);
    if (count) *count = s ? s->count : 0;
    return s ? s->values : nullptr;
}
const char *const *__fastcall ArgsSwitchValuesExactly(void *self, void *, const char *name, uint32_t n)
{
    Record(self, 3, TextHash(name), n);
    const SwitchCase *s = FindSwitch(name);
    return s ? s->values : nullptr;
}
// A switch given (or, a quarter of the time, not).
bool MaybeSwitch(std::mt19937 &gen, World &w, const char *name, uint32_t count = 1)
{
    if (gen() % 4 == 0) return false;
    gSwitchTable.push_back({TextHash(name), count, w.switchArgs});
    return true;
}

// ---- the name tables -----------------------------------------------------------------------------------------------

// The 16 tables the commands look their names up in (0x10f6a38 .. 0x10f6aec, unset in the harness's image), each with
// the same names (of increasing length: the table order) and its own values (0, 1 and a word past a byte among them).
// Put back after.
const char *const kHits[] = {"x", "17", "100%", "alpha", "set up", "ThE end", "gSampler"};
const char *const kMisses[] = {"", "3", "a\\b"};
struct StateEnumTables {
    difftest::Context &ctx;
    static constexpr int kCount = 16;
    uint8_t saved[kCount][sizeof(std::vector<cp::EnumEntry>)];
    static uint32_t Table(int k) { return 0x10f6a38u + 0xcu * uint32_t(k); }
    explicit StateEnumTables(difftest::Context &c) : ctx(c)
    {
        static const int32_t kValues[] = {0, 1, 2, 0x101, -1, 0x80, 3};
        for (int k = 0; k < kCount; ++k) {
            std::vector<cp::EnumEntry> entries;
            for (size_t i = 0; i < std::size(kHits); ++i) entries.push_back({kHits[i], kValues[(i + k) % std::size(kValues)]});
            std::memcpy(saved[k], ctx.image.At(Table(k)), sizeof(saved[k]));
            new (ctx.image.At(Table(k))) std::vector<cp::EnumEntry>(std::move(entries));
        }
    }
    ~StateEnumTables()
    {
        for (int k = 0; k < kCount; ++k) {
            using V = std::vector<cp::EnumEntry>;
            ctx.image.At<V>(Table(k))->~V();
            std::memcpy(ctx.image.At(Table(k)), saved[k], sizeof(saved[k]));
        }
    }
    StateEnumTables(const StateEnumTables &) = delete;
    StateEnumTables &operator=(const StateEnumTables &) = delete;
};

// ---- the common world ---------------------------------------------------------------------------------------------

// A pass component the framework builds (cIApplyForceDepthTestFailCondition: 14 SetCondition, 15 SetElse).
struct Component {
    FakeVTable vt{60};
    FakeObject object{vt.slots, {0, 0, 0}};
    Component()
    {
        vt.Set<14>(1);
        vt.Set<15>(1);
    }
};

// The block depths: the state blocks (3 default state, 4 shader) mostly; the edges 2 and 5, 0, 6 and any word.
int32_t StateBlock(std::mt19937 &gen)
{
    switch (gen() % 8) {
    case 0: return 2;
    case 1: return 5;
    case 2: return gen() % 2 ? 0 : (gen() % 2 ? 6 : int32_t(gen()));
    case 3: case 4: case 5: return 4;
    default: return 3;
    }
}

struct Case {
    World &w;
    std::mt19937 &gen;
    Component &component;
    FakeTexture (&textures)[6];
};

template <class C, class Setup> void StateExecuteTest(difftest::Context &ctx, uint32_t rva, int cases, Setup setup)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    Stands stands;
    FitStands fits;
    StateEnumTables tables(ctx);
    Component component;
    FakeTexture textures[6] = {FakeTexture(50), FakeTexture(51), FakeTexture(52), FakeTexture(53), FakeTexture(54), FakeTexture(55)};
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        *reinterpret_cast<void **>(w.cmd + 0xc) = w.state;
        w.SaneFields();
        w.PutObject(0x1fc, kShader, false); // narrowed: a state block always has its shader
        w.Put(0x1d0, uint32_t(StateBlock(gen)));
        w.Put(0x27c, gen() % 3 == 0 ? gen() : gen() % 4); // the pass index
        // The values: names of the tables mostly (a lookup of another name throws).
        for (auto &s : w.argv) s = gen() % 8 == 0 ? kMisses[gen() % std::size(kMisses)] : kHits[gen() % std::size(kHits)];
        for (auto &s : w.switchArgs) s = gen() % 8 == 0 ? kMisses[gen() % std::size(kMisses)] : kHits[gen() % std::size(kHits)];
        w.argsVt.slots[2] = reinterpret_cast<void *>(&ArgsSwitchValues);
        w.argsVt.slots[3] = reinterpret_cast<void *>(&ArgsSwitchValuesExactly);
        w.faceVt.slots[30] = reinterpret_cast<void *>(&FaceEvalBool);
        w.faceVt.slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
        w.faceVt.slots[32] = reinterpret_cast<void *>(&FaceEvalInt);
        w.faceVt.slots[33] = reinterpret_cast<void *>(&FaceEvalUint);
        w.faceVt.slots[35] = reinterpret_cast<void *>(&FaceEvalVector3);
        FakeVTable &shader = w.kindVt[kShader];
        shader.slots[11] = reinterpret_cast<void *>(&ShaderAddPassName);
        shader.slots[12] = reinterpret_cast<void *>(&ShaderAddName);
        shader.slots[25] = reinterpret_cast<void *>(&ShaderTextureOf);
        for (int k = 0; k < 4; ++k) {
            gSeq[k].clear();
            for (int n = 0; n < 6; ++n) {
                if (k == 0) gSeq[k].push_back(Pick(gen, kBools, std::size(kBools)));
                else if (k == 1) {
                    uint32_t bits;
                    const float f = kFloats[gen() % std::size(kFloats)];
                    std::memcpy(&bits, &f, 4);
                    gSeq[k].push_back(bits);
                } else gSeq[k].push_back(Pick(gen, kInts, std::size(kInts)));
            }
        }
        gSwitchTable.clear();
        gTextures.clear();
        gStencilGiven = 3;
        gClassObject = &component.object;
        gClassObjectResult = w.RandomResult();
        w.argsVt.ret[8] = 0;
        w.argsVt.ret[9] = 0;
        gPositionalCount = 1;
        Case c{w, gen, component, textures};
        setup(c);
        w.before = [] {
            for (auto &n : gSeqIndex) n = 0;
            gTextureIndex = 0;
        };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); });
    }
    gSwitchTable.clear();
    gTextures.clear();
    gClassObject = nullptr;
}

void NoSetup(Case &) {}

// The samplers of the block (+0x284 count, +0x288 the registers): none (throws) at the edge, a few, up to the 16 the
// array holds (narrowed: the parser never sets more).
void Samplers(Case &c)
{
    const uint32_t n = c.gen() % 6 == 0 ? 0 : (c.gen() % 5 == 0 ? 16 : 1 + c.gen() % 4);
    c.w.Put(0x284, n);
    for (uint32_t i = 0; i < 16; ++i) c.w.Put(0x288 + 4 * i, c.gen() % 3 == 0 ? c.gen() : c.gen() % 16);
}

// The textures the samplers name: kinds 2D, cube, render target and others (a word past a byte among them); created or
// not (the low byte); one null sometimes.
void Textures(Case &c)
{
    static const uint32_t kKindsOf[] = {4, 6, 7, 5, 0, 0x104, 4, 6, 7};
    static const uint32_t kCreated[] = {1, 1, 1, 1, 0, 0x100, 0x80, 0xffffff00u};
    for (int t = 0; t < 6; ++t) {
        c.textures[t].vt.ret[5] = kKindsOf[c.gen() % std::size(kKindsOf)];
        c.textures[t].vt.ret[6] = c.gen() % 4 == 0 ? kCreated[c.gen() % std::size(kCreated)] : 1;
        c.textures[t].vt.ret[8] = 0xde7e0000u + uint32_t(t);
    }
    const uint32_t n = c.gen() % 10 == 0 ? c.gen() % 3 : 16;
    for (uint32_t i = 0; i < n; ++i) gTextures.push_back(c.gen() % 25 == 0 ? nullptr : &c.textures[c.gen() % 6].object);
}

// The positional count (slot 10 writes it): least to most mostly; the edges below and above, a negative word.
void PositionalCount(Case &c, int32_t least, int32_t most)
{
    switch (c.gen() % 8) {
    case 0: gPositionalCount = least - 1; break;
    case 1: gPositionalCount = most + 1; break;
    case 2: gPositionalCount = c.gen() % 2 ? -1 : int32_t(0x80000000u); break;
    default: gPositionalCount = least + int32_t(c.gen() % uint32_t(most - least + 1)); break;
    }
}

} // namespace

// ---- one name from a table --------------------------------------------------------------------------------------------

DIFF_TEST(CullModeCommand_Execute, 0xad26a0) { StateExecuteTest<sg::cCullModeCommand>(ctx, 0xad26a0, 150, &NoSetup); }
DIFF_TEST(FillModeCommand_Execute, 0xad3be0) { StateExecuteTest<sg::cFillModeCommand>(ctx, 0xad3be0, 150, &NoSetup); }
DIFF_TEST(ShadingCommand_Execute, 0xad63d0) { StateExecuteTest<sg::cShadingCommand>(ctx, 0xad63d0, 150, &NoSetup); }
DIFF_TEST(AlphaTestFunctionCommand_Execute, 0xad1790) { StateExecuteTest<sg::cAlphaTestFunctionCommand>(ctx, 0xad1790, 150, &NoSetup); }
DIFF_TEST(DepthTestFunctionCommand_Execute, 0xad2b00) { StateExecuteTest<sg::cDepthTestFunctionCommand>(ctx, 0xad2b00, 150, &NoSetup); }
DIFF_TEST(AddSpecularCommand_Execute, 0xad1450) { StateExecuteTest<sg::cAddSpecularCommand>(ctx, 0xad1450, 150, &NoSetup); }

// ---- switches and values ----------------------------------------------------------------------------------------------

DIFF_TEST(ColorWriteEnableCommand_Execute, 0xad2490)
{
    // Each channel's switch: absent, or 0 to 8 values (narrowed: past 8 the original's unbounded loop writes over its
    // own loop bound; 5 to 8 only clear bits of a stack word it no longer reads).
    StateExecuteTest<sg::cColorWriteEnableCommand>(ctx, 0xad2490, 300, [](Case &c) {
        for (const char *name : {"red", "green", "blue", "alpha"}) {
            if (c.gen() % 3 == 0) continue;
            const uint32_t n = c.gen() % 6 == 0 ? 5 + c.gen() % 4 : c.gen() % 5;
            gSwitchTable.push_back({TextHash(name), n, c.w.argv});
        }
    });
}

DIFF_TEST(AlphaBlendCommand_Execute, 0xad1530)
{
    // Five names (colour source, destination, operation, alpha source, destination): the tables give 0, 1 and others,
    // so the source pairs and the operation's 1 meet their edges.
    StateExecuteTest<sg::cAlphaBlendCommand>(ctx, 0xad1530, 400, &NoSetup);
}

DIFF_TEST(AlphaTestCommand_Execute, 0xad16a0) { StateExecuteTest<sg::cAlphaTestCommand>(ctx, 0xad16a0, 150, &NoSetup); }

DIFF_TEST(DepthTestCommand_Execute, 0xad29f0)
{
    StateExecuteTest<sg::cDepthTestCommand>(ctx, 0xad29f0, 200, [](Case &c) { MaybeSwitch(c.gen, c.w, "enableDepthWrite"); });
}

DIFF_TEST(StencilCommand_Execute, 0xad6540)
{
    StateExecuteTest<sg::cStencilCommand>(ctx, 0xad6540, 200, [](Case &c) { MaybeSwitch(c.gen, c.w, "writeMask"); });
}

DIFF_TEST(StencilFunctionCommand_Execute, 0xad6650)
{
    StateExecuteTest<sg::cStencilFunctionCommand>(ctx, 0xad6650, 250, [](Case &c) {
        MaybeSwitch(c.gen, c.w, "refValue");
        MaybeSwitch(c.gen, c.w, "mask");
    });
}

DIFF_TEST(StencilOperationCommand_Execute, 0xad6780)
{
    // No positional arguments (the 0 edge; one or any word throws); each operation's switch given or not.
    StateExecuteTest<sg::cStencilOperationCommand>(ctx, 0xad6780, 300, [](Case &c) {
        c.w.argsVt.ret[8] = c.gen() % 6 == 0 ? (c.gen() % 2 ? 1 : c.gen()) : 0;
        gStencilGiven = 0;
        if (MaybeSwitch(c.gen, c.w, "onFail")) gStencilGiven |= 1;
        if (MaybeSwitch(c.gen, c.w, "onDepthTestFail")) gStencilGiven |= 2;
        MaybeSwitch(c.gen, c.w, "onPass");
    });
}

DIFF_TEST(MaterialFogCommand_Execute, 0xad3ea0)
{
    // Eight values: three bools, a mode's name, a colour (EvalVector3's answer: its out-parameter or another vector),
    // three floats.
    StateExecuteTest<sg::cMaterialFogCommand>(ctx, 0xad3ea0, 200, [](Case &c) {
        for (auto &f : gVector) f = kFloats[c.gen() % std::size(kFloats)];
        for (auto &f : gVectorOther) f = kFloats[c.gen() % std::size(kFloats)] + 7.0f;
        gVectorElsewhere = c.gen() % 4 == 0;
    });
}

DIFF_TEST(TexCoordInterpolationCommand_Execute, 0xad6a50)
{
    // One to five values (the count's edges and a negative word too).
    StateExecuteTest<sg::cTexCoordInterpolationCommand>(ctx, 0xad6a50, 300, [](Case &c) { PositionalCount(c, 1, 5); });
}

// ---- the pass components ----------------------------------------------------------------------------------------------

DIFF_TEST(ForceDepthTestFailConditionCommand_Execute, 0xad4060)
{
    // One positional argument and one switch (the counts' edges throw); the else switch given or not.
    StateExecuteTest<sg::cForceDepthTestFailConditionCommand>(ctx, 0xad4060, 250, [](Case &c) {
        c.w.argsVt.ret[8] = c.gen() % 6 == 0 ? (c.gen() % 2 ? 0 : 2) : 1;
        c.w.argsVt.ret[9] = c.gen() % 6 == 0 ? (c.gen() % 2 ? 0 : 2) : 1;
        MaybeSwitch(c.gen, c.w, "else");
    });
}

DIFF_TEST(ApplyStencilStateForOverlappingReflectionsCommand_Execute, 0xad1850)
{
    // No arguments (one of either throws); only a shader block (4) builds it.
    StateExecuteTest<sg::cApplyStencilStateForOverlappingReflectionsCommand>(ctx, 0xad1850, 200, [](Case &c) {
        c.w.argsVt.ret[8] = c.gen() % 6 == 0 ? 1 : 0;
        c.w.argsVt.ret[9] = c.gen() % 6 == 0 ? (c.gen() % 2 ? 1 : c.gen()) : 0;
    });
}

// ---- the sampler commands ---------------------------------------------------------------------------------------------

DIFF_TEST(TextureAddressingCommand_Execute, 0xad6b80)
{
    StateExecuteTest<sg::cTextureAddressingCommand>(ctx, 0xad6b80, 300, [](Case &c) {
        Samplers(c);
        PositionalCount(c, 1, 3);
    });
}

DIFF_TEST(TextureFilterHintCommand_Execute, 0xad7870)
{
    // Also textureFilter's Execute (the same body). Two or three values (the anisotropy); each sampler's texture.
    StateExecuteTest<sg::cTextureFilterHintCommand>(ctx, 0xad7870, 400, [](Case &c) {
        Samplers(c);
        PositionalCount(c, 2, 3);
        Textures(c);
    });
}

DIFF_TEST(TextureMipFilterHintCommand_Execute, 0xad7fa0)
{
    // Also textureMIPFilter's Execute (the same body). One or two values (the bias); each sampler's texture.
    StateExecuteTest<sg::cTextureMipFilterHintCommand>(ctx, 0xad7fa0, 400, [](Case &c) {
        Samplers(c);
        PositionalCount(c, 1, 2);
        Textures(c);
    });
}

namespace {

// The GetName slots (5): the image's body and ours on a zeroed object (neither reads it), the text compared with each
// other and with the expected name. Ours returns its own literal, so the address is not compared (nothing reads it).
// MaterialParserCommands_Slots also calls them through both tables.
template <class C> void StateNameTest(difftest::Context &ctx, uint32_t rva, const char *expected)
{
    auto orig = ctx.Original<const char *(__thiscall *)(void *)>(rva);
    alignas(4) uint8_t object[0x20] = {};
    const char *a = orig(object);
    const char *b = reinterpret_cast<C *>(object)->C::GetName();
    ++ctx.cases;
    if (!a || !b || std::strcmp(a, expected) != 0 || std::strcmp(b, expected) != 0)
        ctx.Fail("GetName %08x: '%s' vs '%s' (expected '%s')", rva, a ? a : "(null)", b ? b : "(null)", expected);
}

} // namespace

DIFF_TEST(StateCommands_Names, 0xad95c0)
{
    StateNameTest<sg::cCullModeCommand>(ctx, 0xad95c0, "cullmode");
    StateNameTest<sg::cFillModeCommand>(ctx, 0xad96b0, "fillmode");
    StateNameTest<sg::cShadingCommand>(ctx, 0xad9910, "shading");
    StateNameTest<sg::cColorWriteEnableCommand>(ctx, 0xad95b0, "colorWriteEnable");
    StateNameTest<sg::cAlphaBlendCommand>(ctx, 0xad9540, "alphaBlend");
    StateNameTest<sg::cAlphaTestCommand>(ctx, 0xad9550, "alphaTest");
    StateNameTest<sg::cAlphaTestFunctionCommand>(ctx, 0xad9560, "alphaTestFunction");
    StateNameTest<sg::cDepthTestCommand>(ctx, 0xad95f0, "depthTest");
    StateNameTest<sg::cDepthTestFunctionCommand>(ctx, 0xad9600, "depthTestFunction");
    StateNameTest<sg::cForceDepthTestFailConditionCommand>(ctx, 0xad96f0, "forceDepthTestFailCondition");
    StateNameTest<sg::cApplyStencilStateForOverlappingReflectionsCommand>(ctx, 0xad9570,
                                                                          "applyStencilStateForOverlappingReflections");
    StateNameTest<sg::cStencilCommand>(ctx, 0xad9930, "stencil");
    StateNameTest<sg::cStencilFunctionCommand>(ctx, 0xad9940, "stencilFunction");
    StateNameTest<sg::cStencilOperationCommand>(ctx, 0xad9950, "stencilOperation");
    StateNameTest<sg::cAddSpecularCommand>(ctx, 0xad9530, "addSpecular");
    StateNameTest<sg::cTextureAddressingCommand>(ctx, 0xad9980, "textureAddressing");
    StateNameTest<sg::cTexCoordInterpolationCommand>(ctx, 0xad9970, "texCoordInterpolation");
    StateNameTest<sg::cTextureFilterHintCommand>(ctx, 0xad99c0, "textureFilterHint");
    StateNameTest<sg::cTextureFilterCommand>(ctx, 0xad99b0, "textureFilter");
    StateNameTest<sg::cTextureMipFilterHintCommand>(ctx, 0xad99f0, "textureMIPFilterHint");
    StateNameTest<sg::cTextureMipFilterCommand>(ctx, 0xad99e0, "textureMIPFilter");
}
