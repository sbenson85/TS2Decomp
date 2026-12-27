// Differential tests for the pass block's fixed-function commands (lane 261129d; src/gz/MaterialPassCommands.cpp): the
// Execute bodies of the eight child commands the pass block (and, for renderTarget and ffPerVertexColor, the default
// state block) builds, the scale helper ParseIndexedFloat (0xadc1a0) and the name lookup that does not throw
// (EnumTable::TryLookup, 0xaf6ec0), each run on the same world through the image's body and ours. The commands' other
// slots (both tables) are in gz_material_parser_commands.cpp (MaterialParserCommands_Slots). The world:
// tests/gz_material_commands.h, plus the components, render target textures, texture manager, device enum and cached
// parser here.
//
// Narrowed (each a demand beyond what the game ensures, or an output the original does not determine):
// - the framework always hands out a component (a class the game registers at start-up);
// - a texture handle made from a name the texture manager has (or was just given) has a texture (Get is not null);
// - a fixed-function pass always has its transform component (the pass block adds it): the shader's find (slot 23)
//   answers true with an object;
// - a state block always has its shader;
// - the pad bytes of a render state (byte 5, and those past the fields) and of an output vertex element (bytes 9..11)
//   are what the stack held: not compared;
// - the arguments the commands pass as a bool or a byte (SetUseItemTransform, SetRestore, SetViewportMode, the clear
//   switches' on flags) are compared in their low byte only (the upper bytes of the register are not defined).
#include "vt_pairs.h"
#include "gz_material_commands.h"

#include "gz/MaterialPassCommands.h"
#include "gz/cDeviceEnum.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cTextureManager.h"

#include <algorithm>

using namespace mattest;

namespace {

using ExecuteFn = void(__thiscall *)(void *, void *);

uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// ---- the objects the commands are handed ---------------------------------------------------------------------------

// The component classes (the framework's GetClassObject hands out the apply-render-target fake, the render target
// texture fake, or the component fake for every other class).
constexpr uint32_t kApplyRenderTargetClass = 0xec181829;
constexpr uint32_t kRenderTargetTextureClass = 0x2b96cc2b;

struct Fakes {
    FakeVTable componentVt{60}, applyVt{61}, textureVt{62}, enumVt{63}, managerVt{64}, targetVt{65}, cachedFaceVt{66};
    FakeObject component{componentVt.slots, {0, 0, 0}};
    FakeObject apply{applyVt.slots, {0, 0, 0}};
    FakeObject texture{textureVt.slots, {0, 0, 0}};
    FakeObject deviceEnum{enumVt.slots, {0, 0, 0}};
    FakeObject manager{managerVt.slots, {0, 0, 0}};
    FakeObject target{targetVt.slots, {0, 0, 0}};
    // The cached material parser: its vbptr at +4 leads (third word) to its cIBaseParser face.
    alignas(4) uint8_t cachedParser[16] = {};
    alignas(4) uint8_t cachedFace[16] = {};
    int32_t cachedVbtable[4] = {};
    uint32_t caps[2] = {}; // HasProcessingCap(9), (10)
    uint32_t undo = 0;     // TakeSwitch("undo")
    float color[4] = {}, colorOther[4] = {};
    bool colorElsewhere = false;
    float vectors[4][2] = {};
    uint32_t namedId = 0;
    Fakes();
    Fakes(const Fakes &) = delete;
    Fakes &operator=(const Fakes &) = delete;
};
Fakes *gFakes = nullptr;

// The framework's slot 3 (GetClassObject(class, interface, out)).
uint32_t __fastcall PassGetClassObject(void *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    Record(self, 3, cls, iid, Arg(out));
    *out = cls == kApplyRenderTargetClass ? &gFakes->apply : cls == kRenderTargetTextureClass ? &gFakes->texture : &gFakes->component;
    return gClassObjectResult;
}

// A component's slot 14 in its four shapes: a bool (low byte), a cIndexedFloat (logged), two words, one word.
uint32_t __fastcall ComponentBool(void *self, void *, uint32_t on) { return Record(self, 14, on & 0xff); }
uint32_t __fastcall ComponentScale(void *self, void *, const sg::cIndexedFloat *scale)
{
    uint32_t r = Record(self, 14, Arg(scale));
    ExtraBytes(scale, sizeof(*scale));
    return r;
}

// cIApplyRenderTarget: 14 SetTexture(name, index), 15 SetTarget(kind, index), 16 SetRestore(bool), 17
// SetViewportMode(byte), 18 SetClearColor(bool, colour), 19 SetClearDepth(bool, z, stencil).
uint32_t __fastcall ApplySetTexture(void *self, void *, const char *name, uint32_t index)
{
    uint32_t r = Record(self, 14, 0, index);
    ExtraText(name);
    return r;
}
template <int S> uint32_t __fastcall ApplyByte(void *self, void *, uint32_t value) { return Record(self, S, value & 0xff); }
uint32_t __fastcall ApplySetClearColor(void *self, void *, uint32_t on, const float *color)
{
    uint32_t r = Record(self, 18, on & 0xff, Arg(color));
    ExtraBytes(color, 16);
    return r;
}
uint32_t __fastcall ApplySetClearDepth(void *self, void *, uint32_t on, float z, uint32_t stencil)
{
    return Record(self, 19, on & 0xff, Bits(z), stencil);
}

// cIRenderTargetTexture: 0 QueryInterface (writes the target fake when it answers true), 6 IsCreated, 9 Create, 11
// CreateRelative.
uint32_t __fastcall TextureQuery(void *self, void *, uint32_t iid, void **out)
{
    uint32_t r = Record(self, 0, iid, Arg(out));
    if (r & 0xff) *out = &gFakes->target;
    return r;
}
template <int S, class Size>
uint32_t __fastcall TextureCreate(void *self, void *, Size x, Size y, int32_t format, int32_t alpha, int32_t stencil, uint32_t count,
                                  const float *clear, uint32_t flags)
{
    uint32_t xs, ys;
    std::memcpy(&xs, &x, 4);
    std::memcpy(&ys, &y, 4);
    uint32_t r = Record(self, S, xs, ys, static_cast<uint32_t>(format), static_cast<uint32_t>(alpha));
    ExtraWord(static_cast<uint32_t>(stencil));
    ExtraWord(count);
    ExtraWord(Arg(clear));
    ExtraBytes(clear, 16);
    ExtraWord(flags);
    return r;
}

// The device enum's slot 20 (HasProcessingCap(index)).
uint32_t __fastcall EnumHasCap(void *self, void *, uint32_t index)
{
    Record(self, 20, index);
    return index == 9 ? gFakes->caps[0] : index == 10 ? gFakes->caps[1] : 0xbad;
}

// The texture manager: 25 Has(name), 20 Add(texture, name, flags); the name logged as its text.
uint32_t __fastcall ManagerHas(void *self, void *, const char *name)
{
    uint32_t r = Record(self, 25);
    ExtraText(name);
    return r;
}
uint32_t __fastcall ManagerAdd(void *self, void *, uint32_t texture, const char *name, uint32_t flags)
{
    uint32_t r = Record(self, 20, texture, flags);
    ExtraText(name);
    return r;
}

// The parser faces' evaluations: each of EvalBool (30), EvalFloat (31, as float bits), EvalInt (32), EvalUint (33)
// answers its sequence in turn; EvalVector2 (34) writes the next vector; EvalColorRGBA (37) writes the colour and
// answers out (or, colorElsewhere, another colour).
std::vector<uint32_t> gSeq[4];
size_t gSeqIndex[4];
size_t gVectorIndex = 0;
uint32_t Next(int k) { return gSeq[k].empty() ? 0 : gSeq[k][gSeqIndex[k]++ % gSeq[k].size()]; }
uint32_t __fastcall FaceEvalBool(void *self, void *, const char *text) { Record(self, 30, reinterpret_cast<uint32_t>(text)); return Next(0); }
// A C++ exception shaped like a cError for RunGuarded's reader (vtable word, text inline, size, capacity): what the
// parser throws for an expression it cannot evaluate.
struct FakeEvalError {
    uint32_t vtable;
    char text[16];
    uint32_t size, capacity;
};
bool gEvalFloatThrows = false;

float __fastcall FaceEvalFloat(void *self, void *, const char *text)
{
    Record(self, 31, reinterpret_cast<uint32_t>(text));
    if (gEvalFloatThrows) throw FakeEvalError{0xe7a1, "bad expression", 14, 15};
    const uint32_t bits = Next(1);
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
uint32_t __fastcall FaceEvalInt(void *self, void *, const char *text) { Record(self, 32, reinterpret_cast<uint32_t>(text)); return Next(2); }
uint32_t __fastcall FaceEvalUint(void *self, void *, const char *text) { Record(self, 33, reinterpret_cast<uint32_t>(text)); return Next(3); }
float *__fastcall FaceEvalVector2(void *self, void *, float *out, const char *text, uint32_t least)
{
    Record(self, 34, Arg(out), reinterpret_cast<uint32_t>(text), least);
    std::memcpy(out, gFakes->vectors[gVectorIndex++ % 4], 8);
    return out;
}
float *__fastcall FaceEvalColor(void *self, void *, float *out, const char *text)
{
    Record(self, 37, Arg(out), reinterpret_cast<uint32_t>(text));
    std::memcpy(out, gFakes->color, 16);
    return gFakes->colorElsewhere ? gFakes->colorOther : out;
}

// The argument list: slot 1 (TakeSwitch(name)) answers `undo`; slot 3 (TakeSwitchArgumentsExactly(name, n)) the
// switch's values (null when absent); the names logged by their text.
struct SwitchCase {
    uint32_t hash;
    const char *const *values;
};
std::vector<SwitchCase> gSwitchTable;
uint32_t __fastcall ArgsTakeSwitch(void *self, void *, const char *name)
{
    Record(self, 1, TextHash(name));
    return gFakes->undo;
}
const char *const *__fastcall ArgsSwitchValuesExactly(void *self, void *, const char *name, uint32_t n)
{
    Record(self, 3, TextHash(name), n);
    const uint32_t h = TextHash(name);
    for (const auto &s : gSwitchTable)
        if (s.hash == h) return s.values;
    return nullptr;
}
// A switch given (or, a quarter of the time, not).
bool MaybeSwitch(std::mt19937 &gen, World &w, const char *name)
{
    if (gen() % 4 == 0) return false;
    gSwitchTable.push_back({TextHash(name), w.switchArgs});
    return true;
}

// The render states the shader is handed (slot 11 AddPassName(pass, state), 12 AddName(state)): the header (not byte 5)
// and the fields, not the padding after them.
void ExtraState(const void *p)
{
    const auto *b = static_cast<const uint8_t *>(p);
    uint32_t size = b[6] | (b[7] << 8);
    ExtraWord(size);
    const uint32_t fields = b[4] == 9 ? 0xb : b[4] == 0xd ? 0xd : size;
    uint8_t copy[0x40];
    const uint32_t count = size < 0x40 ? size : 0x40;
    std::memcpy(copy, b, count);
    vtpair::ToGameWords(copy, count < 4 ? count : 4); // the state's table: ours or the game's
    for (uint32_t i = 0; i < count; ++i) gExtra.push_back(i != 5 && i < fields ? copy[i] : 0xeeu);
}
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

Fakes::Fakes()
{
    componentVt.Set<14>(1);
    applyVt.slots[14] = reinterpret_cast<void *>(&ApplySetTexture);
    applyVt.Set<15>(2);
    applyVt.slots[16] = reinterpret_cast<void *>(&ApplyByte<16>);
    applyVt.slots[17] = reinterpret_cast<void *>(&ApplyByte<17>);
    applyVt.slots[18] = reinterpret_cast<void *>(&ApplySetClearColor);
    applyVt.slots[19] = reinterpret_cast<void *>(&ApplySetClearDepth);
    textureVt.slots[0] = reinterpret_cast<void *>(&TextureQuery);
    textureVt.slots[9] = reinterpret_cast<void *>(&TextureCreate<9, int32_t>);
    textureVt.slots[11] = reinterpret_cast<void *>(&TextureCreate<11, float>);
    enumVt.slots[20] = reinterpret_cast<void *>(&EnumHasCap);
    managerVt.slots[25] = reinterpret_cast<void *>(&ManagerHas);
    managerVt.slots[20] = reinterpret_cast<void *>(&ManagerAdd);
    cachedFaceVt.slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
    *reinterpret_cast<void **>(cachedFace) = cachedFaceVt.slots;
    cachedVbtable[2] = static_cast<int32_t>(cachedFace - (cachedParser + 4));
    *reinterpret_cast<int32_t **>(cachedParser + 4) = cachedVbtable;
}

// ---- the stand-ins ---------------------------------------------------------------------------------------------------

void *__cdecl StandEnum()
{
    gLog.push_back({70, 0, 0, {0, 0, 0, 0}});
    return &gFakes->deviceEnum;
}
void *__cdecl StandTexManager()
{
    gLog.push_back({71, 0, 0, {0, 0, 0, 0}});
    return &gFakes->manager;
}
void *__cdecl StandParser()
{
    gLog.push_back({72, 0, 0, {0, 0, 0, 0}});
    return gFakes->cachedParser;
}
// The texture handle (0xae8280 from a name, 0xae82b0 its destructor, 0xae8730 Get: the texture fake).
void *__fastcall StandHandleFromName(uint32_t *self, void *, const char *name)
{
    gLog.push_back({73, 0, Arg(self), {0, 0, 0, 0}});
    ExtraText(name);
    *self = gFakes->namedId;
    return self;
}
void __fastcall StandHandleRelease(uint32_t *self, void *)
{
    gLog.push_back({74, 0, Arg(self), {*self, 0, 0, 0}});
    *self = 0xdddddddd;
}
void *__fastcall StandHandleGet(uint32_t *self, void *)
{
    gLog.push_back({75, 0, Arg(self), {*self, 0, 0, 0}});
    return &gFakes->texture;
}
struct PassStands {
    shape::StandIn deviceEnum{0x18b470u, &nGZGraphic4::GetCurrentDeviceEnum, &StandEnum};
    shape::StandIn manager{0xae8750u, &sg::TextureManager, &StandTexManager};
    shape::StandIn fromName{0xae8280u, &sg::cTextureHandle::InitFromName, &StandHandleFromName};
    shape::StandIn release{0xae82b0u, &sg::cTextureHandle::Destroy, &StandHandleRelease};
    shape::StandIn get{0xae8730u, &sg::cTextureHandle::Get, &StandHandleGet};
    shape::StandIn parser{0xae8980u, &GetMaterialParserCached, &StandParser};
};

// ---- the name tables -----------------------------------------------------------------------------------------------

// The six tables the commands look their names up in (vertex usages 0x10f69b4, element types 0x10f69c0, light types
// 0x10f69d8, render target kinds 0x10f69e4, viewport modes 0x10f69f0, colour sources 0x10f6a08; unset in the
// harness's image), each with the same names (of increasing length: the table order) and its own values (0, 1 and a
// word past a byte among them). Put back after.
const char *const kHits[] = {"x", "17", "100%", "alpha", "set up", "ThE end", "gSampler"};
const char *const kMisses[] = {"", "3", "a\\b"};
constexpr uint32_t kTables[] = {0x10f69b4, 0x10f69c0, 0x10f69d8, 0x10f69e4, 0x10f69f0, 0x10f6a08};
struct PassEnumTables {
    difftest::Context &ctx;
    static constexpr int kCount = static_cast<int>(std::size(kTables));
    uint8_t saved[kCount][sizeof(std::vector<cp::EnumEntry>)];
    explicit PassEnumTables(difftest::Context &c) : ctx(c)
    {
        static const int32_t kValues[] = {0, 1, 2, 0x101, -1, 0x80, 3};
        for (int k = 0; k < kCount; ++k) {
            std::vector<cp::EnumEntry> entries;
            for (size_t i = 0; i < std::size(kHits); ++i) entries.push_back({kHits[i], kValues[(i + k) % std::size(kValues)]});
            std::memcpy(saved[k], ctx.image.At(kTables[k]), sizeof(saved[k]));
            new (ctx.image.At(kTables[k])) std::vector<cp::EnumEntry>(std::move(entries));
        }
    }
    ~PassEnumTables()
    {
        for (int k = 0; k < kCount; ++k) {
            using V = std::vector<cp::EnumEntry>;
            ctx.image.At<V>(kTables[k])->~V();
            std::memcpy(ctx.image.At(kTables[k]), saved[k], sizeof(saved[k]));
        }
    }
    PassEnumTables(const PassEnumTables &) = delete;
    PassEnumTables &operator=(const PassEnumTables &) = delete;
};

// ---- the common world ----------------------------------------------------------------------------------------------

const uint32_t kBools[] = {0, 1, 0x80, 0x100, 0xffffff00u, 0x12345601u, 0xfe};
const uint32_t kInts[] = {0, 1, 0xff, 0x100, 0x1ff, 0xffffffffu, 0x7fffffffu, 0x80000000u, 2, 16};
const float kFloats[] = {0.0f, 1.0f, -0.0f, 0.5f, -3.25f, 1e30f, 1e-30f, 255.0f};
const float kSizes[] = {640.0f, 512.75f, 0.5f, -3.5f, 0.0f, 1.0f, 2048.0f, 1e10f};

uint32_t Pick(std::mt19937 &gen, const uint32_t *values, size_t n) { return gen() % 5 == 0 ? gen() : values[gen() % n]; }
float PickFloat(std::mt19937 &gen, const float *values, size_t n) { return values[gen() % n]; }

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
    Fakes &f;
};

template <class C, class Setup> void PassExecuteTest(difftest::Context &ctx, uint32_t rva, int cases, Setup setup)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    Stands stands;
    PassStands passStands;
    PassEnumTables tables(ctx);
    Fakes fakes;
    gFakes = &fakes;
    std::mt19937 gen(rva);
    static const uint32_t kFixed[] = {0, 1, 2, 0xff, 1, 1};
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        *reinterpret_cast<void **>(w.cmd + 0xc) = w.state;
        w.SaneFields();
        w.PutObject(0x1fc, kShader, false); // narrowed: a state block always has its shader
        w.Put(0x1d0, uint32_t(StateBlock(gen)));
        w.Put(0x27c, gen() % 3 == 0 ? gen() : gen() % 4);              // the pass index
        w.state[0x26d] = static_cast<uint8_t>(kFixed[gen() % std::size(kFixed)]); // a fixed-function pass?
        // The values: names of the tables mostly (a lookup of another name throws).
        for (auto &s : w.argv) s = gen() % 8 == 0 ? kMisses[gen() % std::size(kMisses)] : kHits[gen() % std::size(kHits)];
        for (auto &s : w.switchArgs) s = gen() % 8 == 0 ? kMisses[gen() % std::size(kMisses)] : kHits[gen() % std::size(kHits)];
        w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsTakeSwitch);
        w.argsVt.slots[3] = reinterpret_cast<void *>(&ArgsSwitchValuesExactly);
        w.faceVt.slots[30] = reinterpret_cast<void *>(&FaceEvalBool);
        w.faceVt.slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
        w.faceVt.slots[32] = reinterpret_cast<void *>(&FaceEvalInt);
        w.faceVt.slots[33] = reinterpret_cast<void *>(&FaceEvalUint);
        w.faceVt.slots[34] = reinterpret_cast<void *>(&FaceEvalVector2);
        w.faceVt.slots[37] = reinterpret_cast<void *>(&FaceEvalColor);
        w.frameworkVt.slots[3] = reinterpret_cast<void *>(&PassGetClassObject);
        FakeVTable &shader = w.kindVt[kShader];
        shader.slots[11] = reinterpret_cast<void *>(&ShaderAddPassName);
        shader.slots[12] = reinterpret_cast<void *>(&ShaderAddName);
        for (int k = 0; k < 4; ++k) {
            gSeq[k].clear();
            for (int n = 0; n < 6; ++n) {
                if (k == 0) gSeq[k].push_back(Pick(gen, kBools, std::size(kBools)));
                else if (k == 1) gSeq[k].push_back(Bits(PickFloat(gen, kFloats, std::size(kFloats))));
                else gSeq[k].push_back(Pick(gen, kInts, std::size(kInts)));
            }
        }
        gSwitchTable.clear();
        gClassObjectResult = w.RandomResult();
        w.argsVt.ret[7] = 0;
        w.argsVt.ret[8] = 0;
        w.argsVt.ret[9] = 0;
        gPositionalCount = 1;
        fakes.componentVt.Set<14>(1);
        for (int s = 14; s < 20; ++s) fakes.applyVt.ret[s] = w.RandomResult();
        fakes.undo = Pick(gen, kBools, std::size(kBools));
        for (auto &c : fakes.caps) c = Pick(gen, kBools, std::size(kBools));
        for (auto &v : fakes.color) v = PickFloat(gen, kFloats, std::size(kFloats));
        for (auto &v : fakes.colorOther) v = PickFloat(gen, kFloats, std::size(kFloats));
        fakes.colorElsewhere = gen() % 4 == 0;
        for (auto &v : fakes.vectors) {
            v[0] = PickFloat(gen, kSizes, std::size(kSizes));
            v[1] = PickFloat(gen, kSizes, std::size(kSizes));
        }
        fakes.namedId = gen();
        Case c{w, gen, fakes};
        setup(c);
        w.before = [] {
            for (auto &n : gSeqIndex) n = 0;
            gVectorIndex = 0;
        };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); });
    }
    gSwitchTable.clear();
    gFoundOut = nullptr;
    gFakes = nullptr;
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

// A count slot's answer (7 Count, 8 PositionalCount): `expected` mostly, else one off or any word.
uint32_t CountAnswer(Case &c, uint32_t expected)
{
    switch (c.gen() % 8) {
    case 0: return expected + 1;
    case 1: return expected ? expected - 1 : 2;
    case 2: return c.gen();
    default: return expected;
    }
}

// The material's attributes (the first word of m1dc, +0x1dc): an object whose slot 12 (FindAttribute(out, name, group))
// writes the found attribute (its name null when not found), or null.
sg::AttributeRef gFound{};
sg::AttributeRef *__fastcall AttributesFind(void *self, void *, sg::AttributeRef *out, const char *name, uint32_t group)
{
    Record(self, 12, Arg(out), reinterpret_cast<uint32_t>(name), group);
    *out = gFound;
    return out;
}
const char *const kScaleTexts[] = {"@x", "@alpha", "@", "1.5", "x", "", "@ThE end", "-2"};
void Attributes(Case &c, uint32_t offset)
{
    c.w.kindVt[kOther].slots[12] = reinterpret_cast<void *>(&AttributesFind);
    c.w.PutObject(offset, kOther);
    static const char kName[] = "found";
    gFound = {c.gen() % 4 == 0 ? nullptr : kName, c.gen(), c.gen(), c.gen() % 3 == 0 ? c.gen() : c.gen() % 8};
}

} // namespace

// ---- the components ------------------------------------------------------------------------------------------------

DIFF_TEST(FFDepthOffsetCommand_Execute, 0xad2cd0)
{
    PassExecuteTest<sg::cFFDepthOffsetCommand>(ctx, 0xad2cd0, 200, [](Case &) {});
}

DIFF_TEST(NonStandardLightCommand_Execute, 0xad4680)
{
    PassExecuteTest<sg::cNonStandardLightCommand>(ctx, 0xad4680, 250, [](Case &c) { c.f.componentVt.Set<14>(2); });
}

DIFF_TEST(FFIdentityModelTransformCommand_Execute, 0xad2dc0)
{
    // One word (Count; the edges throw); the pass's transform component found (narrowed: the pass block added it).
    PassExecuteTest<sg::cFFIdentityModelTransformCommand>(ctx, 0xad2dc0, 250, [](Case &c) {
        c.w.argsVt.ret[7] = CountAnswer(c, 1);
        c.f.componentVt.slots[14] = reinterpret_cast<void *>(&ComponentBool);
        c.w.kindVt[kShader].ret[23] = (c.gen() & 0xffffff00u) | (1 + c.gen() % 255);
        gFoundOut = &c.f.component;
    });
}

DIFF_TEST(FFScaleModelTransformCommand_Execute, 0xad3520)
{
    // A number or "@attribute" (found, not found, no attributes at all).
    PassExecuteTest<sg::cFFScaleModelTransformCommand>(ctx, 0xad3520, 300, [](Case &c) {
        c.f.componentVt.slots[14] = reinterpret_cast<void *>(&ComponentScale);
        c.w.argv[0] = kScaleTexts[c.gen() % std::size(kScaleTexts)];
        Attributes(c, 0x1dc);
    });
}

// ---- the render states ---------------------------------------------------------------------------------------------

DIFF_TEST(FFLightingCommand_Execute, 0xad2e80)
{
    PassExecuteTest<sg::cFFLightingCommand>(ctx, 0xad2e80, 300, [](Case &c) {
        c.w.argsVt.ret[8] = CountAnswer(c, 0);
        MaybeSwitch(c.gen, c.w, "enable");
        MaybeSwitch(c.gen, c.w, "localViewer");
        MaybeSwitch(c.gen, c.w, "normalizeNormals");
    });
}

DIFF_TEST(FFPerVertexColorCommand_Execute, 0xad3380)
{
    PassExecuteTest<sg::cFFPerVertexColorCommand>(ctx, 0xad3380, 300, [](Case &c) {
        c.w.argsVt.ret[8] = CountAnswer(c, 0);
        for (const char *name : {"enable", "amb", "diff", "spec", "emit"}) MaybeSwitch(c.gen, c.w, name);
    });
}

// ---- the output vertex format --------------------------------------------------------------------------------------

DIFF_TEST(OutputVertexFormatCommand_Execute, 0xad4b00)
{
    // Two or three values (the edges and a negative word too); the list empty, with room, or full (it grows).
    PassExecuteTest<sg::cOutputVertexFormatCommand>(ctx, 0xad4b00, 300, [](Case &c) {
        PositionalCount(c, 2, 3);
        World &w = c.w;
        w.withFormat = true;
        const size_t n = w.gen() % 3 == 0 ? 0 : w.gen() % 6;
        for (size_t k = 0; k < n; ++k) {
            sg::OutputVertexElement e{};
            e.a = w.gen();
            e.b = w.gen() % 16;
            e.c = static_cast<uint8_t>(w.gen());
            w.format.push_back(e);
        }
        w.formatCapacity = n + w.gen() % 3;
        // The elements' pad bytes (9..11) are the stack's: not compared.
        w.after = [&w] {
            auto *b = *reinterpret_cast<uint8_t **>(w.state + 0x25c), *e = *reinterpret_cast<uint8_t **>(w.state + 0x260);
            for (uint8_t *p = b; p < e; p += sizeof(sg::OutputVertexElement)) std::memset(p + 9, 0, 3);
        };
    });
}

// ---- render targets ------------------------------------------------------------------------------------------------

DIFF_TEST(RenderTargetCommand_Execute, 0xad5180)
{
    // A name of the kinds table (one of the context's surfaces) or another (a render target texture: the manager has it
    // or not; -ratio, -fixed, both or neither; the caps; created or not); every switch given or not.
    PassExecuteTest<sg::cRenderTargetCommand>(ctx, 0xad5180, 800, [](Case &c) {
        static const uint32_t kAnswers[] = {1, 0, 0x100, 0x80, 0xffffff00u, 1, 1};
        auto answer = [&] { return kAnswers[c.gen() % std::size(kAnswers)]; };
        c.f.managerVt.ret[25] = answer();
        c.f.textureVt.ret[0] = answer();
        c.f.targetVt.ret[6] = answer();
        for (const char *name : {"clearColor", "surfaceIndex", "setViewport"}) MaybeSwitch(c.gen, c.w, name);
        MaybeSwitch(c.gen, c.w, "clearDepthStencil");
        // -ratio and -fixed: one of them mostly.
        switch (c.gen() % 6) {
        case 0: break;
        case 1: MaybeSwitch(c.gen, c.w, "ratio"); MaybeSwitch(c.gen, c.w, "fixed"); break;
        case 2: case 3: gSwitchTable.push_back({TextHash("ratio"), c.w.switchArgs}); break;
        default: gSwitchTable.push_back({TextHash("fixed"), c.w.switchArgs}); break;
        }
        for (const char *name : {"bppHint", "alphaBitsHint", "reqStencilBits", "numColorSurfaces", "allocateDepthBuffer"})
            MaybeSwitch(c.gen, c.w, name);
    });
}

// ---- the scale helper and the lookup -------------------------------------------------------------------------------

DIFF_TEST(ParseIndexedFloat, 0xadc1a0)
{
    using Fn = void(__cdecl *)(sg::cIndexedFloat *, const char *, sg::cIMaterialAttributes *);
    auto orig = ctx.Original<Fn>(0xadc1a0);
    Stands stands;
    PassStands passStands;
    Fakes fakes;
    gFakes = &fakes;
    std::mt19937 gen(0xadc1a0);
    for (int i = 0; i < 400; ++i) {
        World w(gen);
        Case c{w, gen, fakes};
        Attributes(c, 0x300);
        auto *out = reinterpret_cast<sg::cIndexedFloat *>(w.state + 0x310);
        auto *attributes = *reinterpret_cast<sg::cIMaterialAttributes **>(w.state + 0x300);
        const char *text = kScaleTexts[gen() % std::size(kScaleTexts)];
        gSeq[1].clear();
        for (int n = 0; n < 4; ++n) gSeq[1].push_back(gen() % 5 == 0 ? gen() : Bits(PickFloat(gen, kFloats, std::size(kFloats))));
        w.before = [] { gSeqIndex[1] = 0; };
        // Sometimes the expression does not evaluate: the parser throws and the out value keeps what it held.
        gEvalFloatThrows = gen() % 5 == 0;
        char what[64];
        std::snprintf(what, sizeof(what), "ParseIndexedFloat case %d", i);
        Compare(ctx, w, what, [&] { orig(out, text, attributes); }, [&] { sg::ParseIndexedFloat(out, text, attributes); });
    }
    gEvalFloatThrows = false;
    gFakes = nullptr;
}

DIFF_TEST(CommandParser_EnumTable_TryLookup, 0xaf6ec0)
{
    // A table of some of the names (in the table's order) and their values; a name of it or another (a near miss among
    // them). The value lands in a word that held something else (kept when the name is not found).
    using Fn = uint32_t(__thiscall *)(const cp::EnumTable *, const char *, int32_t *);
    auto orig = ctx.Original<Fn>(0xaf6ec0);
    const char *const kNear[] = {"y", "18", "100", "alphb", "Set up", "ThE en", "gSampleR", "xx", "alpha "};
    std::mt19937 gen(0xaf6ec0);
    for (int i = 0; i < 1500; ++i) {
        cp::EnumTable table;
        for (const char *name : kHits)
            if (gen() % 3 != 0) table.entries.push_back({name, static_cast<int32_t>(gen() % 4 == 0 ? gen() : gen() % 8)});
        const char *key = gen() % 2 ? kHits[gen() % std::size(kHits)]
                                    : (gen() % 2 ? kNear[gen() % std::size(kNear)] : kMisses[gen() % std::size(kMisses)]);
        int32_t out = static_cast<int32_t>(gen());
        Differential(
            ctx, "EnumTable::TryLookup", {{&out, sizeof(out)}},
            [&] { return RunGuarded([&] { return orig(&table, key, &out) & 0xff; }); },
            [&] { return RunGuarded([&] { return static_cast<uint32_t>(table.TryLookup(key, &out)); }); });
    }
}

// ---- the names -----------------------------------------------------------------------------------------------------

namespace {

// The GetName slots (5): the image's body and ours on a zeroed object (neither reads it), the text compared with each
// other and with the expected name. MaterialParserCommands_Slots also calls them through both tables.
template <class C> void PassNameTest(difftest::Context &ctx, uint32_t rva, const char *expected)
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

DIFF_TEST(PassCommands_Names, 0xad9630)
{
    PassNameTest<sg::cFFDepthOffsetCommand>(ctx, 0xad9630, "ffDepthOffset");
    PassNameTest<sg::cNonStandardLightCommand>(ctx, 0xad9730, "nonStandardLight");
    PassNameTest<sg::cFFIdentityModelTransformCommand>(ctx, 0xad9640, "ffIdentityModelTransform");
    PassNameTest<sg::cFFScaleModelTransformCommand>(ctx, 0xad9680, "ffScaleModelTransform");
    PassNameTest<sg::cFFLightingCommand>(ctx, 0xad9650, "ffLighting");
    PassNameTest<sg::cFFPerVertexColorCommand>(ctx, 0xad9670, "ffPerVertexColor");
    PassNameTest<sg::cOutputVertexFormatCommand>(ctx, 0xad9770, "outVertexFormat");
    PassNameTest<sg::cRenderTargetCommand>(ctx, 0xad9890, "renderTarget");
}
