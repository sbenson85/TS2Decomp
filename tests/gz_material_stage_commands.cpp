// Differential tests for the material script's texture stage commands (lane 261129f; src/gz/MaterialStageCommands.cpp):
// the Execute bodies of the eight commands the pass block and the stage block build, the stage block's own slots
// (SetContext, Execute, EndBlock), the indexed value helpers (0xadc260, 0xadc340, 0xadc630) and textureBlend's argument
// parse (0xadc410), each run on the same world through the image's body and ours. The world:
// tests/gz_material_commands.h, plus the components, the cached parser and the name tables here.
//
// Narrowed (each a demand beyond what the game ensures, or an output the original does not determine):
// - the framework always hands out a component (a class the game registers at start-up);
// - a state block always has its shader;
// - the pad bytes of a render state (byte 5, transformType's 0xe..0xf, textureBlend's 0x15..0x17) are what the stack
//   held: not compared;
// - the arguments the commands pass as a uint16 or a bool (ffTextureMatrix's SetSource, SetSwizzle, SetInvert) are
//   compared in their low bits only (the upper bits of the register are not defined);
// - the values the components are handed by pointer are compared by content, not by address (a temporary's address is
//   not determined).
#include "vt_pairs.h"
#include "gz_material_commands.h"

#include "gz/MaterialStageCommands.h"
#include "sg/cMaterialAttributes.h"

#include <algorithm>
#include <initializer_list>

using namespace mattest;

namespace {

using ExecuteFn = void(__thiscall *)(void *, void *);
using VoidFn = void(__thiscall *)(void *);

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

constexpr uint32_t kAnimColorScalarAlphaClass = 0x9cb89ab9;
constexpr uint32_t kApplyColorScalarRadianceClass = 0x0ba655e3;

struct Fakes {
    FakeVTable componentVt{60}, animVt{61}, radianceVt{62}, cachedFaceVt{66};
    FakeObject component{componentVt.slots, {0, 0, 0}};
    FakeObject anim{animVt.slots, {0, 0, 0}};
    FakeObject radiance{radianceVt.slots, {0, 0, 0}};
    // The cached material parser: its vbptr at +4 leads (third word) to its cIBaseParser face.
    alignas(4) uint8_t cachedParser[16] = {};
    alignas(4) uint8_t cachedFace[16] = {};
    int32_t cachedVbtable[4] = {};
    // The command's own parser face (+4): the state's face's slots at another address, so the log shows which of the two
    // a call goes through (in the game both are the one parser's face).
    alignas(8) uint8_t ownFace[16] = {};
    float color[4] = {}, colorOther[4] = {};
    bool colorElsewhere = false;
    float vectors[4][3] = {};
    // The switches' values (one row per switch given).
    const char *values[16][6] = {};
    size_t rows = 0;
    Fakes();
    Fakes(const Fakes &) = delete;
    Fakes &operator=(const Fakes &) = delete;
};
Fakes *gFakes = nullptr;

// The framework's slot 3 (GetClassObject(class, interface, out)): the animated alpha and radiance classes get their own
// fakes (their slot 14 differs), every other class the component fake.
uint32_t __fastcall StageGetClassObject(void *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    Record(self, 3, cls, iid, Arg(out));
    *out = cls == kAnimColorScalarAlphaClass ? &gFakes->anim : cls == kApplyColorScalarRadianceClass ? &gFakes->radiance : &gFakes->component;
    return gClassObjectResult;
}

// The components' slots: values handed by pointer logged by their bytes (the pointer only as null or not).
template <int S, size_t N> uint32_t __fastcall Ptr1(void *self, void *, const void *p)
{
    uint32_t r = Record(self, S, p != nullptr);
    ExtraBytes(p, N);
    return r;
}
template <int S, size_t N, size_t M> uint32_t __fastcall Ptr2(void *self, void *, const void *p, const void *q)
{
    uint32_t r = Record(self, S, p != nullptr, q != nullptr);
    ExtraBytes(p, N);
    ExtraBytes(q, M);
    return r;
}
template <int S> uint32_t __fastcall Low16(void *self, void *, uint32_t v) { return Record(self, S, v & 0xffff); }
template <int S> uint32_t __fastcall Low8(void *self, void *, uint32_t v) { return Record(self, S, v & 0xff); }
// cIAnimatedTextureMatrix 16 / 17: (rate, phase, from, to, wave).
template <int S> uint32_t __fastcall AnimWave(void *self, void *, uint32_t rate, uint32_t phase, const float *from, const float *to, uint32_t wave)
{
    uint32_t r = Record(self, S, rate, phase, from != nullptr, to != nullptr);
    ExtraBytes(from, 8);
    ExtraBytes(to, 8);
    ExtraWord(wave);
    return r;
}
// cIApplyColorScalarRadiance 14: (light type, index, rgb).
uint32_t __fastcall Radiance14(void *self, void *, uint32_t type, uint32_t index, const float *rgb)
{
    uint32_t r = Record(self, 14, type, index, rgb != nullptr);
    ExtraBytes(rgb, 12);
    return r;
}

// The parser faces' evaluations: EvalFloat (31, as float bits), EvalInt (32), EvalUint (33) answer their sequences in
// turn; EvalVector2 (34) and EvalVector3 (35) write the next vector; EvalColorRGBA (37) and EvalColorARGB (38) write the
// colour and answer out (or, colorElsewhere, another colour).
std::vector<uint32_t> gSeq[4];
size_t gSeqIndex[4];
size_t gVectorIndex = 0;
uint32_t Next(int k) { return gSeq[k].empty() ? 0 : gSeq[k][gSeqIndex[k]++ % gSeq[k].size()]; }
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
float *__fastcall FaceEvalVector2(void *self, void *, float *out, const char *text, uint32_t least)
{
    Record(self, 34, Arg(out), reinterpret_cast<uint32_t>(text), least);
    std::memcpy(out, gFakes->vectors[gVectorIndex++ % 4], 8);
    return out;
}
float *__fastcall FaceEvalVector3(void *self, void *, float *out, const char *text, uint32_t least)
{
    Record(self, 35, Arg(out), reinterpret_cast<uint32_t>(text), least);
    std::memcpy(out, gFakes->vectors[gVectorIndex++ % 4], 12);
    return out;
}
template <int S> float *__fastcall FaceEvalColor(void *self, void *, float *out, const char *text)
{
    Record(self, S, Arg(out), reinterpret_cast<uint32_t>(text));
    std::memcpy(out, gFakes->color, 16);
    return gFakes->colorElsewhere ? gFakes->colorOther : out;
}

// The argument list: slot 1 (TakeSwitch(name)) and slot 12 (HasSwitch(name)) answer a switch's planted word (0 when
// absent); slot 3 (TakeSwitchArgumentsExactly(name, n)) the switch's values (null when absent); names logged by their
// text.
struct SwitchCase {
    uint32_t hash;
    const char *const *values;
    uint32_t answer;
};
std::vector<SwitchCase> gSwitchTable;
const SwitchCase *FindSwitch(const char *name)
{
    const uint32_t h = TextHash(name);
    for (const auto &s : gSwitchTable)
        if (s.hash == h) return &s;
    return nullptr;
}
template <int S> uint32_t __fastcall ArgsSwitchAnswer(void *self, void *, const char *name)
{
    Record(self, S, TextHash(name));
    const SwitchCase *s = FindSwitch(name);
    return s ? s->answer : 0;
}
const char *const *__fastcall ArgsSwitchValuesExactly(void *self, void *, const char *name, uint32_t n)
{
    Record(self, 3, TextHash(name), n);
    const SwitchCase *s = FindSwitch(name);
    return s ? s->values : nullptr;
}

// The render states the shader is handed (slot 11 AddPassName(pass, state)): the header (not byte 5) and the fields,
// not the padding after them.
void ExtraState(const void *p)
{
    const auto *b = static_cast<const uint8_t *>(p);
    uint32_t size = b[6] | (b[7] << 8);
    ExtraWord(size);
    const uint32_t fields = b[4] == 0x10 ? 0xe : b[4] == 0x19 ? 0x15 : size;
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

// The material's attributes (the first word of m1dc): slot 12 (FindAttribute(out, name, group)) writes the next found
// attribute of the sequence (its name null when not found).
sg::AttributeRef gFound[2]{};
size_t gFoundIndex = 0;
sg::AttributeRef *__fastcall AttributesFind(void *self, void *, sg::AttributeRef *out, const char *name, uint32_t group)
{
    Record(self, 12, Arg(out), reinterpret_cast<uint32_t>(name), group);
    *out = gFound[gFoundIndex++ % 2];
    return out;
}

Fakes::Fakes()
{
    for (FakeVTable *vt : {&cachedFaceVt}) {
        vt->slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
        vt->slots[34] = reinterpret_cast<void *>(&FaceEvalVector2);
        vt->slots[35] = reinterpret_cast<void *>(&FaceEvalVector3);
        vt->slots[37] = reinterpret_cast<void *>(&FaceEvalColor<37>);
    }
    *reinterpret_cast<void **>(cachedFace) = cachedFaceVt.slots;
    cachedVbtable[2] = static_cast<int32_t>(cachedFace - (cachedParser + 4));
    *reinterpret_cast<int32_t **>(cachedParser + 4) = cachedVbtable;
}

void *__cdecl StandParser()
{
    gLog.push_back({72, 0, 0, {0, 0, 0, 0}});
    return gFakes->cachedParser;
}
struct StageStands {
    shape::StandIn parser{0xae8980u, &GetMaterialParserCached, &StandParser};
};

// ---- the name tables -----------------------------------------------------------------------------------------------

// The tables the commands look their names up in (waves 0x10f69cc, targets 0x10f69fc, coordinate sources 0x10f6a14,
// transform counts 0x10f6a20, projection 0x10f6a2c, blend arguments 0x10f6af8, argument modifiers 0x10f6b04, blend
// operations 0x10f6b10, and the light types 0x10f69d8; unset in the harness's image), each with the same names (of
// increasing length: the table order) and its own values (0, 1, the light type and output register edges 3 and 4, a
// modifier bit, a word past a byte and -1 among them). Put back after.
const char *const kHits[] = {"x", "17", "100%", "alpha", "set up", "ThE end", "gSampler"};
const char *const kMisses[] = {"", "3", "a\\b"};
constexpr uint32_t kTables[] = {0x10f69cc, 0x10f69fc, 0x10f6a14, 0x10f6a20, 0x10f6a2c, 0x10f6af8, 0x10f6b04, 0x10f6b10, 0x10f69d8};
struct StageEnumTables {
    difftest::Context &ctx;
    static constexpr int kCount = static_cast<int>(std::size(kTables));
    uint8_t saved[kCount][sizeof(std::vector<cp::EnumEntry>)];
    explicit StageEnumTables(difftest::Context &c) : ctx(c)
    {
        static const int32_t kValues[] = {0, 1, 3, 4, 0x20, 0x101, -1, 2, 0x80};
        for (int k = 0; k < kCount; ++k) {
            std::vector<cp::EnumEntry> entries;
            for (size_t i = 0; i < std::size(kHits); ++i) entries.push_back({kHits[i], kValues[(i + k) % std::size(kValues)]});
            std::memcpy(saved[k], ctx.image.At(kTables[k]), sizeof(saved[k]));
            new (ctx.image.At(kTables[k])) std::vector<cp::EnumEntry>(std::move(entries));
        }
    }
    ~StageEnumTables()
    {
        for (int k = 0; k < kCount; ++k) {
            using V = std::vector<cp::EnumEntry>;
            ctx.image.At<V>(kTables[k])->~V();
            std::memcpy(ctx.image.At(kTables[k]), saved[k], sizeof(saved[k]));
        }
    }
    StageEnumTables(const StageEnumTables &) = delete;
    StageEnumTables &operator=(const StageEnumTables &) = delete;
};

// ---- the common world ----------------------------------------------------------------------------------------------

const uint32_t kInts[] = {0, 1, 0xff, 0x100, 0x1ff, 0xffffffffu, 0x7fffffffu, 0x80000000u, 2, 16};
const float kFloats[] = {0.0f, 1.0f, -0.0f, 0.5f, -3.25f, 1e30f, 1e-30f, 255.0f, 2.5f, -1e10f};
// Colour channels around ColorChannelByte's edges (x256: below 0, 0, 255, 255.5, 256; near -384; huge either way) and
// its wrap: from -98304 down to just above -98305 the biased bits less 49152's land in 0x80000000..0x800000ff, where
// both clamp tests fire and the byte is 0xff (with the neighbours either side).
const float kChannels[] = {0.0f, -0.001953125f, -0.0019f, 0.99609375f, 0.998046875f, 0.998f, 1.0f, 0.5f, -384.0f, -383.99f,
                           -384.01f, 1e30f, -1e30f, -0.0f, 0.25f, 0.001953125f, -98304.0f, -98304.5f, -98304.99f,
                           -98305.0f, -98303.99f, 98304.0f};
const uint32_t kAnswers[] = {1, 1, 0x100, 0x80, 0xffffff00u, 0x12345601u};

uint32_t Pick(std::mt19937 &gen, const uint32_t *values, size_t n) { return gen() % 5 == 0 ? gen() : values[gen() % n]; }
template <size_t N> float PickFloat(std::mt19937 &gen, const float (&values)[N]) { return values[gen() % N]; }

// The block depths: the shader block mostly; its neighbours 3 and 5, 0 and any word.
int32_t StateBlock(std::mt19937 &gen)
{
    switch (gen() % 8) {
    case 0: return 3;
    case 1: return 5;
    case 2: return gen() % 2 ? 0 : int32_t(gen());
    default: return 4;
    }
}

struct Case {
    World &w;
    std::mt19937 &gen;
    Fakes &f;
};

// The value texts: a table's name (sometimes another); an expression (any word); an indexed value ("@name" or not).
const char *const kIndexed[] = {"@x", "@alpha", "@", "1.5", "x", "", "@ThE end", "-2"};
const char *Name(Case &c) { return c.gen() % 8 == 0 ? kMisses[c.gen() % std::size(kMisses)] : kHits[c.gen() % std::size(kHits)]; }
const char *Expr(Case &c) { return kWords[c.gen() % std::size(kWords)]; }
const char *Indexed(Case &c) { return kIndexed[c.gen() % std::size(kIndexed)]; }
using Pick_ = const char *(*)(Case &);

// A switch given (or, a quarter of the time, not) with its values (one picker per value) and the word slots 1 and 12
// answer for it.
bool MaybeSwitch(Case &c, const char *name, std::initializer_list<Pick_> pickers, bool always = false)
{
    if (!always && c.gen() % 4 == 0) return false;
    const char **row = c.f.values[c.f.rows++ % std::size(c.f.values)];
    size_t k = 0;
    for (Pick_ p : pickers) row[k++] = p(c);
    for (; k < 6; ++k) row[k] = Expr(c);
    gSwitchTable.push_back({TextHash(name), row, kAnswers[c.gen() % std::size(kAnswers)]});
    return true;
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

// The material's attributes at `offset`: an object or null; the two finds' answers (found or not).
void Attributes(Case &c, uint32_t offset)
{
    c.w.kindVt[kOther].slots[12] = reinterpret_cast<void *>(&AttributesFind);
    c.w.PutObject(offset, kOther);
    static const char kName[] = "found";
    for (auto &f : gFound) f = {c.gen() % 3 == 0 ? nullptr : kName, c.gen(), c.gen(), c.gen() % 3 == 0 ? c.gen() : c.gen() % 8};
}

// The texture stage cascade (+0x280): none (-1) sometimes, a small stage mostly, any word.
void Cascade(Case &c)
{
    const uint32_t r = c.gen() % 6;
    c.w.Put(0x280, r == 0 ? 0xffffffffu : r == 1 ? c.gen() : c.gen() % 8);
}

void RandomiseFakes(Case &c)
{
    Fakes &f = c.f;
    for (auto &v : f.color) v = PickFloat(c.gen, kChannels);
    for (auto &v : f.colorOther) v = PickFloat(c.gen, kChannels);
    f.colorElsewhere = c.gen() % 4 == 0;
    for (auto &v : f.vectors)
        for (auto &x : v) x = PickFloat(c.gen, kFloats);
    f.rows = 0;
    for (int k = 0; k < 4; ++k) {
        gSeq[k].clear();
        for (int n = 0; n < 6; ++n) {
            if (k == 1) gSeq[k].push_back(Bits(PickFloat(c.gen, kFloats)));
            else gSeq[k].push_back(Pick(c.gen, kInts, std::size(kInts)));
        }
    }
}

void ResetSequences()
{
    for (auto &n : gSeqIndex) n = 0;
    gVectorIndex = 0;
    gFoundIndex = 0;
}

// The common world of a command's Execute: the state at +0xc, the command's own parser face at +4 (the commands that
// evaluate an argument directly through it; Fakes::ownFace, apart from the state's), the shader, the block, the pass, the flags; the face's evaluations and the switches.
template <class C, class Setup> void StageExecuteTest(difftest::Context &ctx, uint32_t rva, int cases, Setup setup)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    Stands stands;
    StageStands stageStands;
    StageEnumTables tables(ctx);
    Fakes fakes;
    gFakes = &fakes;
    std::mt19937 gen(rva);
    static const uint32_t kFixed[] = {0, 1, 2, 0xff, 1, 1};
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        *reinterpret_cast<void **>(w.cmd + 0xc) = w.state;
        *reinterpret_cast<void **>(fakes.ownFace) = w.faceVt.slots;
        *reinterpret_cast<void **>(w.cmd + 4) = fakes.ownFace;
        w.SaneFields();
        w.PutObject(0x1fc, kShader, false); // narrowed: a state block always has its shader
        w.Put(0x1d0, uint32_t(StateBlock(gen)));
        w.Put(0x27c, gen() % 3 == 0 ? gen() : gen() % 4);                         // the pass index
        w.state[0x26d] = static_cast<uint8_t>(kFixed[gen() % std::size(kFixed)]); // a fixed-function pass?
        for (auto &s : w.argv) s = gen() % 8 == 0 ? kMisses[gen() % std::size(kMisses)] : kHits[gen() % std::size(kHits)];
        w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsSwitchAnswer<1>);
        w.argsVt.slots[3] = reinterpret_cast<void *>(&ArgsSwitchValuesExactly);
        w.argsVt.slots[12] = reinterpret_cast<void *>(&ArgsSwitchAnswer<12>);
        w.faceVt.slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
        w.faceVt.slots[32] = reinterpret_cast<void *>(&FaceEvalInt);
        w.faceVt.slots[33] = reinterpret_cast<void *>(&FaceEvalUint);
        w.faceVt.slots[34] = reinterpret_cast<void *>(&FaceEvalVector2);
        w.faceVt.slots[37] = reinterpret_cast<void *>(&FaceEvalColor<37>);
        w.faceVt.slots[38] = reinterpret_cast<void *>(&FaceEvalColor<38>);
        w.frameworkVt.slots[3] = reinterpret_cast<void *>(&StageGetClassObject);
        w.kindVt[kShader].slots[11] = reinterpret_cast<void *>(&ShaderAddPassName);
        gSwitchTable.clear();
        gClassObjectResult = w.RandomResult();
        w.argsVt.ret[7] = 0;
        w.argsVt.ret[8] = 0;
        gPositionalCount = 1;
        Case c{w, gen, fakes};
        RandomiseFakes(c);
        Cascade(c);
        Attributes(c, 0x1dc);
        setup(c);
        w.before = [] { ResetSequences(); };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); });
    }
    gSwitchTable.clear();
    gFakes = nullptr;
}

// The textures lists (comma-separated texture arguments; the edges none and four) and single texture arguments (a
// ":modifier" or not; a colon at the ends, two colons).
// Both names unknown ("3:a\\b", "a\\b:3": which lookup throws first shows in the message); the result register's
// values 2 ("100%") and 3 ("gSampler") either side of the two that pass.
const char *const kArgTexts[] = {"x", "17", "alpha", "x:17", "alpha:gSampler", "x:", ":x", "x:17:alpha", "3", "ThE end:x",
                                 "a\\b:x", "x:3", "100%:set up", "3:a\\b", "a\\b:3", "100%", "gSampler", "ThE end", "set up"};
// The blend argument lists (blank-separated words, as cArguments splits them; commas are part of a word): one to three
// names with or without a modifier, four, none, misses among them.
const char *const kLists[] = {"x", "x,17", "alpha:x,17,x", "x,17,alpha,x", "", "x:17,3", "17 , alpha", "x,,17",
                              "gSampler:x", "x 17", "alpha:x\t17 gSampler", "17 x:alpha", "x 17 alpha x", "100% 3",
                              "gSampler:17 x:x alpha", "  x  ", "ThE end"};
const char *ArgText(Case &c) { return kArgTexts[c.gen() % std::size(kArgTexts)]; }
const char *List(Case &c) { return kLists[c.gen() % std::size(kLists)]; }

// ffTextureMatrix's -order values: none, one to four of w x y z, five, the neighbours v and {, high characters.
const char *const kOrders[] = {"", "x", "wxyz", "zyxw", "xyzwx", "v", "{", "xy{", "wv", "\xf7", "z\xfb", "yw", "zzz", "xyzw"};
const char *Order(Case &c) { return kOrders[c.gen() % std::size(kOrders)]; }

} // namespace

// ---- colorScalar -----------------------------------------------------------------------------------------------------

DIFF_TEST(ColorScalarCommand_Execute, 0xad1f10)
{
    // One of the three forms (by HasSwitch, each answer word with the low byte clear or set), the colour channels at the
    // packing's edges, the plain form's values indexed or not; every switch given or not.
    StageExecuteTest<sg::cColorScalarCommand>(ctx, 0xad1f10, 900, [](Case &c) {
        FakeVTable &anim = c.f.animVt, &radiance = c.f.radianceVt, &attr = c.f.componentVt;
        anim.slots[14] = reinterpret_cast<void *>(&Ptr1<14, 4>);
        SetArity<15>(anim, 5);
        radiance.slots[14] = reinterpret_cast<void *>(&Radiance14);
        attr.slots[14] = reinterpret_cast<void *>(&Ptr2<14, 16, 8>);
        attr.slots[15] = reinterpret_cast<void *>(&Ptr1<15, 8>);
        attr.Set<16>(1);
        attr.Set<17>(2);
        switch (c.gen() % 3) {
        case 0: MaybeSwitch(c, "animAlpha", {Name, Expr, Expr, Expr}, true); break;
        case 1: MaybeSwitch(c, "lightRadiance", {Name, Expr, Expr}, true); break;
        default: break;
        }
        if (c.gen() % 4 == 0) MaybeSwitch(c, "lightRadiance", {Name, Expr, Expr});
        MaybeSwitch(c, "applyShapeColor", {Expr});
        MaybeSwitch(c, "applyTextureLightColor", {Expr, Expr});
        c.w.argv[0] = Indexed(c);
        c.w.argv[1] = Indexed(c);
        PositionalCount(c, c.gen() % 2 ? 0 : 1, c.gen() % 2 ? 1 : 2);
        c.w.argsVt.ret[8] = CountAnswer(c, 0);
        // A share of plain forms with a literal colour (its alpha non-zero) then a found '@' alpha: SetAlpha gets the
        // attribute's index with the colour's alpha left in the value.
        if (c.gen() % 4 == 0) {
            gSwitchTable.clear();
            c.w.Put(0x1d0, 4u);
            c.w.argv[0] = "1.5";
            c.w.argv[1] = "@x";
            gPositionalCount = 2;
            c.f.color[3] = c.gen() % 2 ? 0.5f : -98304.5f;
            static const char kName[] = "found";
            for (auto &f : gFound) f.mName = kName;
        }
    });
}

// ---- ffMaterialCoef --------------------------------------------------------------------------------------------------

DIFF_TEST(FFMaterialCoefCommand_Execute, 0xad3030)
{
    StageExecuteTest<sg::cFFMaterialCoefCommand>(ctx, 0xad3030, 600, [](Case &c) {
        FakeVTable &vt = c.f.componentVt;
        vt.slots[14] = reinterpret_cast<void *>(&Ptr2<14, 16, 8>);
        vt.slots[15] = reinterpret_cast<void *>(&Ptr1<15, 8>);
        vt.slots[16] = reinterpret_cast<void *>(&Ptr2<16, 16, 8>);
        vt.slots[17] = reinterpret_cast<void *>(&Ptr1<17, 8>);
        vt.slots[18] = reinterpret_cast<void *>(&Ptr2<18, 16, 8>);
        vt.slots[19] = reinterpret_cast<void *>(&Ptr1<19, 8>);
        vt.slots[20] = reinterpret_cast<void *>(&Ptr2<20, 16, 8>);
        vt.slots[21] = reinterpret_cast<void *>(&Ptr1<21, 8>);
        vt.slots[22] = reinterpret_cast<void *>(&Ptr1<22, 8>);
        vt.Set<23>(1);
        c.w.argsVt.ret[8] = CountAnswer(c, 0);
        for (const char *name : {"amb", "ambAlpha", "diff", "diffAlpha", "spec", "specAlpha", "emit", "emitAlpha", "specPow"})
            MaybeSwitch(c, name, {Indexed});
        MaybeSwitch(c, "applyShapeColor", {Expr});
    });
}

// ---- ffTextureMatrix -------------------------------------------------------------------------------------------------

DIFF_TEST(FFTextureMatrixCommand_Execute, 0xad3710)
{
    StageExecuteTest<sg::cFFTextureMatrixCommand>(ctx, 0xad3710, 900, [](Case &c) {
        FakeVTable &vt = c.f.componentVt;
        vt.Set<14>(1);
        vt.slots[15] = reinterpret_cast<void *>(&Low16<15>);
        vt.slots[16] = reinterpret_cast<void *>(&Low16<16>);
        vt.slots[18] = reinterpret_cast<void *>(&Ptr2<18, 8, 16>);
        vt.slots[19] = reinterpret_cast<void *>(&Ptr1<19, 8>);
        vt.slots[20] = reinterpret_cast<void *>(&Ptr1<20, 12>);
        vt.slots[21] = reinterpret_cast<void *>(&Ptr1<21, 12>);
        vt.slots[22] = reinterpret_cast<void *>(&Ptr1<22, 12>);
        vt.slots[23] = reinterpret_cast<void *>(&Low8<23>);
        c.w.argsVt.ret[8] = CountAnswer(c, 0);
        // The sources: none, one, or several (the first in the list wins).
        for (const char *name : {"cameraToGlobal", "orientCameraToGlobal", "orientToCamera", "cameraToClip", "orientCameraToGeom"})
            if (c.gen() % 4 == 0) MaybeSwitch(c, name, {}, true);
        MaybeSwitch(c, "order", {Order});
        MaybeSwitch(c, "invert", {});
        for (const char *name : {"origin", "trans", "rot", "scale", "scalev"}) MaybeSwitch(c, name, {Indexed});
        MaybeSwitch(c, "rot3", {Indexed, Indexed});
    });
}

// ---- the texture stage states ----------------------------------------------------------------------------------------

namespace {
// Argument lists every word of which is a known name (one to three of them, a modifier among them), so that half the
// cases get past both lists to the result register: the drawn kLists mostly throw first.
const char *const kGoodLists[] = {"x", "17", "alpha x", "x 17 alpha", "gSampler 100% 17", "100% x", "x:17 alpha"};
const char *GoodOrAnyList(Case &c) { return c.gen() % 2 ? kGoodLists[c.gen() % std::size(kGoodLists)] : List(c); }
} // namespace

DIFF_TEST(TextureBlendCommand_Execute, 0xad6cd0)
{
    // Four or five values (and the edges): operations by name, one to three arguments each (and the edges), the result
    // register (0 and 1 pass; the other values throw).
    ProcessHeapRedirect heap;
    StageExecuteTest<sg::cTextureBlendCommand>(ctx, 0xad6cd0, 900, [](Case &c) {
        PositionalCount(c, 4, 5);
        c.w.argv[0] = Name(c);
        c.w.argv[1] = GoodOrAnyList(c);
        c.w.argv[2] = Name(c);
        c.w.argv[3] = GoodOrAnyList(c);
        c.w.argv[4] = c.gen() % 2 ? kHits[c.gen() % std::size(kHits)] : ArgText(c);
    });
}

DIFF_TEST(FFTextureCoordsSourceCommand_Execute, 0xad3630)
{
    StageExecuteTest<sg::cFFTextureCoordsSourceCommand>(ctx, 0xad3630, 300, [](Case &c) { c.w.argv[0] = Name(c); });
}

DIFF_TEST(TextureTransformTypeCommand_Execute, 0xad83f0)
{
    StageExecuteTest<sg::cTextureTransformTypeCommand>(ctx, 0xad83f0, 400, [](Case &c) {
        PositionalCount(c, 1, 2);
        c.w.argv[0] = Name(c);
        c.w.argv[1] = Name(c);
    });
}

// ---- the texture animations ------------------------------------------------------------------------------------------

DIFF_TEST(TextureTileAnimationCommand_Execute, 0xad81f0)
{
    // -targetType (or not; the target 0 or another), -targetRegister, -tiles (the floats cut to ints, the edges too).
    StageExecuteTest<sg::cTextureTileAnimationCommand>(ctx, 0xad81f0, 600, [](Case &c) {
        FakeVTable &vt = c.f.componentVt;
        vt.Set<14>(2);
        vt.Set<15>(2);
        vt.Set<16>(1);
        MaybeSwitch(c, "targetType", {Name}, c.gen() % 8 != 0);
        MaybeSwitch(c, "targetRegister", {Expr});
        MaybeSwitch(c, "tiles", {Expr});
        c.w.argv[0] = Expr(c);
    });
}

DIFF_TEST(TextureMatrixAnimationCommand_Execute, 0xad7ac0)
{
    StageExecuteTest<sg::cTextureMatrixAnimationCommand>(ctx, 0xad7ac0, 800, [](Case &c) {
        FakeVTable &vt = c.f.componentVt;
        vt.Set<14>(2);
        SetArity<15>(vt, 5);
        vt.slots[16] = reinterpret_cast<void *>(&AnimWave<16>);
        vt.slots[17] = reinterpret_cast<void *>(&AnimWave<17>);
        vt.slots[18] = reinterpret_cast<void *>(&Ptr1<18, 8>);
        c.w.argsVt.ret[8] = CountAnswer(c, 0);
        MaybeSwitch(c, "targetType", {Name}, c.gen() % 8 != 0);
        MaybeSwitch(c, "targetRegister", {Expr});
        MaybeSwitch(c, "arot", {Name, Expr, Expr, Expr});
        MaybeSwitch(c, "atrans", {Name, Expr, Expr, Expr, Expr});
        MaybeSwitch(c, "ascale", {Name, Expr, Expr, Expr});
        MaybeSwitch(c, "ascalev", {Name, Expr, Expr, Expr, Expr});
        MaybeSwitch(c, "aorigin", {Expr});
    });
}

// ---- the stage block -------------------------------------------------------------------------------------------------

DIFF_TEST(StageCommand_SetContext, 0xadbf10)
{
    // The children: the game's texture command and ours (CmdAddCommand logs each as the game vtable it replaces).
    auto orig = ctx.Original<void(__thiscall *)(void *, void *, void *)>(0xadbf10);
    Stands stands;
    std::mt19937 gen(0xadbf10);
    for (int i = 0; i < 30; ++i) {
        World w(gen);
        w.AsBlock();
        void *iface = i % 5 == 4 ? nullptr : w.state + 4; // the state as its interface (null stays null)
        char what[64];
        std::snprintf(what, sizeof(what), "stage SetContext case %d", i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.parser, iface); },
            [&] { reinterpret_cast<sg::cStageCommand *>(w.cmd)->sg::cStageCommand::SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(w.parser), iface); });
    }
}

DIFF_TEST(StageCommand_Execute, 0xad6490)
{
    auto orig = ctx.Original<ExecuteFn>(0xad6490);
    Stands stands;
    std::mt19937 gen(0xad6490);
    for (int i = 0; i < 300; ++i) {
        World w(gen);
        w.AsBlock();
        w.SaneFields();
        w.Put(0x1d0, uint32_t(StateBlock(gen)));
        static const uint8_t kFlags[] = {0, 0, 0, 1, 0x80, 0xff};
        w.state[0x26b] = kFlags[gen() % std::size(kFlags)]; // a stage block open already
        w.state[0x270] = kFlags[gen() % std::size(kFlags)]; // a pixel program
        const uint32_t r = gen() % 5;
        w.Put(0x280, r == 0 ? 0xffffffffu : r == 1 ? gen() : gen() % 8);
        Fakes fakes;
        Case c{w, gen, fakes};
        w.argsVt.ret[7] = CountAnswer(c, 1);
        char what[64];
        std::snprintf(what, sizeof(what), "stage Execute case %d", i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<sg::cStageCommand *>(w.cmd)->sg::cStageCommand::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); });
    }
}

DIFF_TEST(StageCommand_EndBlock, 0xada9b0)
{
    auto orig = ctx.Original<VoidFn>(0xada9b0);
    std::mt19937 gen(0xada9b0);
    for (int i = 0; i < 20; ++i) {
        World w(gen);
        w.AsBlock();
        char what[64];
        std::snprintf(what, sizeof(what), "stage EndBlock case %d", i);
        Compare(ctx, w, what, [&] { orig(w.cmd); }, [&] { reinterpret_cast<sg::cStageCommand *>(w.cmd)->sg::cStageCommand::EndBlock(); });
    }
}

// ---- the helpers -----------------------------------------------------------------------------------------------------

namespace {

// An indexed value helper on a world: the out values in the state block (holding what they held), the attributes at
// +0x300 (an object or null; each find's answer), the text indexed or not, the cached parser's values.
template <class Run> void HelperTest(difftest::Context &ctx, uint32_t rva, const char *name, int cases, Run run)
{
    Stands stands;
    StageStands stageStands;
    Fakes fakes;
    gFakes = &fakes;
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        Case c{w, gen, fakes};
        RandomiseFakes(c);
        Attributes(c, 0x300);
        auto *attributes = *reinterpret_cast<sg::cIMaterialAttributes **>(w.state + 0x300);
        const char *text = Indexed(c);
        w.before = [] { ResetSequences(); };
        char what[64];
        std::snprintf(what, sizeof(what), "%s case %d", name, i);
        run(w, text, attributes, what);
    }
    gFakes = nullptr;
}

} // namespace

DIFF_TEST(ParseIndexedFloat2, 0xadc260)
{
    using Fn = void(__cdecl *)(sg::cIndexedFloat2 *, const char *, sg::cIMaterialAttributes *);
    auto orig = ctx.Original<Fn>(0xadc260);
    HelperTest(ctx, 0xadc260, "ParseIndexedFloat2", 300, [&](World &w, const char *text, sg::cIMaterialAttributes *a, const char *what) {
        auto *out = reinterpret_cast<sg::cIndexedFloat2 *>(w.state + 0x310);
        Compare(ctx, w, what, [&] { orig(out, text, a); }, [&] { sg::ParseIndexedFloat2(out, text, a); });
    });
}

DIFF_TEST(ParseIndexedFloat3, 0xadc340)
{
    using Fn = void(__cdecl *)(sg::cIndexedFloat3 *, const char *, sg::cIMaterialAttributes *);
    auto orig = ctx.Original<Fn>(0xadc340);
    HelperTest(ctx, 0xadc340, "ParseIndexedFloat3", 300, [&](World &w, const char *text, sg::cIMaterialAttributes *a, const char *what) {
        auto *out = reinterpret_cast<sg::cIndexedFloat3 *>(w.state + 0x310);
        Compare(ctx, w, what, [&] { orig(out, text, a); }, [&] { sg::ParseIndexedFloat3(out, text, a); });
    });
}

DIFF_TEST(ParseIndexedColor, 0xadc630)
{
    using Fn = void(__cdecl *)(sg::cIndexedFloat3 *, sg::cIndexedFloat *, const char *, sg::cIMaterialAttributes *);
    auto orig = ctx.Original<Fn>(0xadc630);
    HelperTest(ctx, 0xadc630, "ParseIndexedColor", 500, [&](World &w, const char *text, sg::cIMaterialAttributes *a, const char *what) {
        auto *color = reinterpret_cast<sg::cIndexedFloat3 *>(w.state + 0x310);
        auto *alpha = reinterpret_cast<sg::cIndexedFloat *>(w.state + 0x320);
        Compare(ctx, w, what, [&] { orig(color, alpha, text, a); }, [&] { sg::ParseIndexedColor(color, alpha, text, a); });
    });
}

DIFF_TEST(TextureBlendCommand_ParseTextureArgument, 0xadc410)
{
    // A texture argument with a modifier or not (each name of the tables or another, the colon's edges); the command is
    // not read.
    using Fn = uint32_t(__thiscall *)(void *, const char *);
    auto orig = ctx.Original<Fn>(0xadc410);
    StageEnumTables tables(ctx);
    std::mt19937 gen(0xadc410);
    const char *const kMore[] = {"x:x", "17:ThE end", "gSampler:3", ":", "", "set up:a\\b", "100%:alpha"};
    for (int i = 0; i < 600; ++i) {
        alignas(4) uint8_t object[0x10];
        for (auto &b : object) b = static_cast<uint8_t>(gen());
        const char *text = gen() % 3 == 0 ? kMore[gen() % std::size(kMore)] : kArgTexts[gen() % std::size(kArgTexts)];
        Differential(
            ctx, "ParseTextureArgument", {{object, sizeof(object)}},
            [&] { return RunGuarded([&] { return orig(object, text) & 0xff; }); },
            [&] { return RunGuarded([&] { return static_cast<uint32_t>(reinterpret_cast<sg::cTextureBlendCommand *>(object)->ParseTextureArgument(text)); }); });
    }
}

// ---- the names -------------------------------------------------------------------------------------------------------

namespace {

// The GetName slots (5): the image's body and ours on a zeroed object (neither reads it), the text compared with each
// other and with the expected name.
template <class C> void StageNameTest(difftest::Context &ctx, uint32_t rva, const char *expected)
{
    auto orig = ctx.Original<const char *(__thiscall *)(void *)>(rva);
    alignas(4) uint8_t object[0x50] = {};
    const char *a = orig(object);
    const char *b = reinterpret_cast<C *>(object)->C::GetName();
    ++ctx.cases;
    if (!a || !b || std::strcmp(a, expected) != 0 || std::strcmp(b, expected) != 0)
        ctx.Fail("GetName %08x: '%s' vs '%s' (expected '%s')", rva, a ? a : "(null)", b ? b : "(null)", expected);
}

} // namespace

DIFF_TEST(StageCommands_Names, 0xad95a0)
{
    StageNameTest<sg::cColorScalarCommand>(ctx, 0xad95a0, "colorScalar");
    StageNameTest<sg::cFFMaterialCoefCommand>(ctx, 0xad9660, "ffMatCoef");
    StageNameTest<sg::cFFTextureMatrixCommand>(ctx, 0xad96a0, "ffTextureMatrix");
    StageNameTest<sg::cTextureBlendCommand>(ctx, 0xad9990, "textureBlend");
    StageNameTest<sg::cFFTextureCoordsSourceCommand>(ctx, 0xad9690, "ffTextureCoordsSource");
    StageNameTest<sg::cTextureTransformTypeCommand>(ctx, 0xad9a10, "textureTransformType");
    StageNameTest<sg::cTextureTileAnimationCommand>(ctx, 0xad9a00, "textureTileAnimation");
    StageNameTest<sg::cTextureMatrixAnimationCommand>(ctx, 0xad99d0, "textureMatrixAnimation");
    // The folded 0xad9920 (cStageIDCommand's slot 5 too): a name check only, not hooked.
    StageNameTest<sg::cStageCommand>(ctx, 0xad9920, "stage");
}
