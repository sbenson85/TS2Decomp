// Differential tests for the material script's shader commands (lane 261129c; src/gz/MaterialShaderCommands.cpp): the
// Execute bodies of the ten children that describe what a shader needs of the render context or hand it a component
// (validateRenderShaderContext, the six predicates, supportedRenderShaderContexts, sendNotifyString, renderClipSpaceRect),
// each run on the same world through the image's body and ours. Their other slots (both tables) are in
// gz_material_parser_commands.cpp (MaterialParserCommands_Slots). The world: tests/gz_material_commands.h.
//
// What the commands do is call the shader (ObjectIs, AddObject, SetObject00, AddPartB, SetRange), the framework's
// GetClassObject and the objects it hands out (the render shader context's slots 14 to 19, the notify component's 14);
// the fakes log each call with its arguments, and the order of the calls, the throws and their texts are compared.
// The vertex format expressions go through the real expression evaluator (the parser face's slot 23 is an empty table,
// so the texts are numbers only).
#include "gz_material_commands.h"

#include "gz/MaterialShaderCommands.h"

#include <array>
#include <deque>

using namespace mattest;

namespace {

using ExecuteFn = void(__thiscall *)(void *, void *);

uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

// TakeSwitch (slot 1) logging the name's text rather than its address: the original names the switch with the image's
// string, ours with its own literal.
uint32_t __fastcall ArgsTakeSwitchText(void *self, void *, const char *name)
{
    Record(self, 1, TextHash(name));
    for (const auto &s : gSwitches)
        if (s.first == name) return s.second;
    return 0;
}

// ---- the parser face -----------------------------------------------------------------------------------------------------

// Slot 23 (GetFunctions): the expression evaluator's table, an empty vector (a view of 12 bytes), cleared at each side's
// start.
alignas(8) uint8_t gTable[0x20];
void *__fastcall FaceGetFunctions(void *self, void *)
{
    Record(self, 23);
    return gTable;
}

// EvalBool (30) and EvalUint (33) answer their sequences in turn.
std::vector<uint32_t> gSeq[2];
size_t gSeqIndex[2];
uint32_t Next(int k) { return gSeq[k].empty() ? 0 : gSeq[k][gSeqIndex[k]++ % gSeq[k].size()]; }
uint32_t __fastcall FaceEvalBool(void *self, void *, const char *text) { Record(self, 30, reinterpret_cast<uint32_t>(text)); return Next(0); }
uint32_t __fastcall FaceEvalUint(void *self, void *, const char *text) { Record(self, 33, reinterpret_cast<uint32_t>(text)); return Next(1); }

// EvalVector2 (34: out, text, least) writes the next pair to out and answers out, or (gRangeElsewhere) another pair.
std::vector<std::array<float, 2>> gRanges;
size_t gRangeIndex;
float gRangeOther[2];
bool gRangeElsewhere = false;
float *__fastcall FaceEvalVector2(void *self, void *, float *out, const char *text, uint32_t least)
{
    Record(self, 34, Arg(out), reinterpret_cast<uint32_t>(text), least);
    const auto &r = gRanges[gRangeIndex++ % gRanges.size()];
    out[0] = r[0];
    out[1] = r[1];
    return gRangeElsewhere ? gRangeOther : out;
}

const uint32_t kBools[] = {0, 1, 0x80, 0x100, 0xffffff00u, 0x12345601u, 0xfe};
// The counts around the limits the commands check (0x10 viewer render types, 0x40 morph targets, 0x80 transforms).
const uint32_t kCounts[] = {0, 1, 2, 0xf, 0x10, 0x11, 0x3f, 0x40, 0x41, 0x7f, 0x80, 0x81, 0xff, 0x100, 0xffffffffu, 0x80000000u};

uint32_t Pick(std::mt19937 &gen, const uint32_t *values, size_t n) { return gen() % 6 == 0 ? gen() : values[gen() % n]; }

// ---- the argument list's switches ---------------------------------------------------------------------------------------

struct SwitchCase {
    uint32_t hash;
    uint32_t count;
    const char *const *values;
};
std::vector<SwitchCase> gSwitchTable;
std::deque<std::array<const char *, 8>> gPool;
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
// The values of a switch, in a pool that outlives the case.
const char *const *Values(std::initializer_list<const char *> texts)
{
    gPool.emplace_back();
    size_t i = 0;
    for (const char *t : texts) gPool.back()[i++] = t;
    return gPool.back().data();
}

// ---- the name tables -----------------------------------------------------------------------------------------------------

// The four tables the commands look their names up in (vertex usages 0x10f69b4, light types 0x10f69d8, requirements
// 0x10f6b4c, validator flags 0x10f6b58; unset in the harness's image), each with the same names (of increasing length:
// the table order) and its own values (0, 1 and words past a byte among them). Put back after.
const char *const kHits[] = {"x", "17", "100%", "alpha", "set up", "ThE end", "gSampler"};
const char *const kMisses[] = {"", "3", "a\\b"};
struct ShaderEnumTables {
    difftest::Context &ctx;
    static constexpr int kCount = 4;
    uint8_t saved[kCount][sizeof(std::vector<cp::EnumEntry>)];
    static uint32_t Table(int k)
    {
        static const uint32_t kRvas[kCount] = {0x10f69b4, 0x10f69d8, 0x10f6b4c, 0x10f6b58};
        return kRvas[k];
    }
    explicit ShaderEnumTables(difftest::Context &c) : ctx(c)
    {
        static const int32_t kValues[] = {0, 1, 2, 0x101, -1, 0x80, 3};
        for (int k = 0; k < kCount; ++k) {
            std::vector<cp::EnumEntry> entries;
            for (size_t i = 0; i < std::size(kHits); ++i) entries.push_back({kHits[i], kValues[(i + k) % std::size(kValues)]});
            std::memcpy(saved[k], ctx.image.At(Table(k)), sizeof(saved[k]));
            new (ctx.image.At(Table(k))) std::vector<cp::EnumEntry>(std::move(entries));
        }
    }
    ~ShaderEnumTables()
    {
        for (int k = 0; k < kCount; ++k) {
            using V = std::vector<cp::EnumEntry>;
            ctx.image.At<V>(Table(k))->~V();
            std::memcpy(ctx.image.At(Table(k)), saved[k], sizeof(saved[k]));
        }
    }
    ShaderEnumTables(const ShaderEnumTables &) = delete;
    ShaderEnumTables &operator=(const ShaderEnumTables &) = delete;
};

// ---- the common world ----------------------------------------------------------------------------------------------------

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

// The numbers the vertex run texts are: one or two elements (and the edges around them: none, three; lengths below,
// at and above 1, 255 and 256).
const char *const kRuns[] = {"1",    "2.5",   "1,2",   "3,0",    "0,-1", "1,1,1", "",       "0,0",    "0,255",
                             "0,256", "5,2.5", "0,0.5", "255,2", "300,1", "-1,2",  "2,-0",   "0,300",  "0,257",
                             "7,1",   "0,1",   "1,1.9", "250,10", "0,2",  "9,0.99",
                             // fractional and negative first elements with runs of two or more (each element index is the
                             // first plus the offset, truncated once, so truncating the first alone gives other bytes)
                             "-0.5,2", "-1.5,3", "2.75,4", "-0.5,2.5", "-2.5,4", "0.5,3", "254.5,3", "255.5,2", "-1.25,2"};
const char *const kBadRuns[] = {"", "1,1,1", "0,1,2,3", "1,2,3"};

// A name of a table mostly (a lookup of another name throws).
const char *Name(std::mt19937 &gen) { return gen() % 8 == 0 ? kMisses[gen() % std::size(kMisses)] : kHits[gen() % std::size(kHits)]; }

struct Case {
    World &w;
    std::mt19937 &gen;
};

// The context's slot 14 (AddVertexElement): its second and third arguments are bytes the image pushes as stack words
// whose upper bytes are whatever the register held, so only their low bytes are logged (narrowing: the original does not
// determine the rest).
uint32_t __fastcall ValidatorSlot14(void *self, void *, uint32_t a, uint32_t b, uint32_t c) { return Record(self, 14, a, b & 0xffu, c & 0xffu); }

template <class C, class Setup> void ShaderExecuteTest(difftest::Context &ctx, uint32_t rva, int cases, Setup setup)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    Stands stands;
    ShaderEnumTables tables(ctx);
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        *reinterpret_cast<void **>(w.cmd + 0xc) = w.state;
        w.SaneFields();
        w.PutObject(0x1fc, kShader, false); // narrowed: a state block always has its shader
        w.Put(0x1d0, uint32_t(StateBlock(gen)));
        w.Put(0x27c, gen() % 3 == 0 ? gen() : gen() % 4); // the pass index
        for (auto &s : w.argv) s = Name(gen);
        for (auto &s : w.switchArgs) s = Name(gen);
        w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsTakeSwitchText);
        w.argsVt.slots[2] = reinterpret_cast<void *>(&ArgsSwitchValues);
        w.argsVt.slots[3] = reinterpret_cast<void *>(&ArgsSwitchValuesExactly);
        w.faceVt.slots[23] = reinterpret_cast<void *>(&FaceGetFunctions);
        w.faceVt.slots[30] = reinterpret_cast<void *>(&FaceEvalBool);
        w.faceVt.slots[33] = reinterpret_cast<void *>(&FaceEvalUint);
        w.faceVt.slots[34] = reinterpret_cast<void *>(&FaceEvalVector2);
        FakeVTable &shader = w.kindVt[kShader];
        shader.Set<5>(2);  // SetObject00(pass, object)
        shader.Set<20>(3); // SetRange(type, first, second)
        shader.Set<10>(1); // AddObject(object)
        shader.ret[24] = w.RandomResult(); // ObjectIs(iid, out)
        // The render shader context (slots 14 to 19) and a component (the notify's slot 14).
        FakeVTable &validator = w.kindVt[kValidator];
        validator.slots[14] = reinterpret_cast<void *>(&ValidatorSlot14);
        validator.Set<15>(2);
        validator.Set<16>(2);
        validator.Set<17>(1);
        validator.Set<18>(1);
        validator.Set<19>(1);
        w.kindVt[kOther].Set<14>(1);
        gFoundOut = &w.objects[kValidator][0];
        gClassObject = &w.objects[kValidator][1];
        gClassObjectResult = w.RandomResult();
        for (int k = 0; k < 2; ++k) {
            gSeq[k].clear();
            for (int n = 0; n < 6; ++n) gSeq[k].push_back(k == 0 ? Pick(gen, kBools, std::size(kBools)) : Pick(gen, kCounts, std::size(kCounts)));
        }
        gRanges.clear();
        gRangeElsewhere = false;
        gSwitchTable.clear();
        gSwitches.clear();
        gPool.clear();
        w.argsVt.ret[7] = 0;
        w.argsVt.ret[8] = 0;
        gPositionalCount = 1;
        Case c{w, gen};
        setup(c);
        w.before = [] {
            for (auto &n : gSeqIndex) n = 0;
            gRangeIndex = 0;
            std::memset(gTable, 0, sizeof(gTable));
        };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); });
    }
    gSwitchTable.clear();
    gSwitches.clear();
    gPool.clear();
    gClassObject = nullptr;
    gFoundOut = nullptr;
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

// A count the argument list answers: the right one mostly, the edges around it and a word.
uint32_t CountNear(std::mt19937 &gen, uint32_t right)
{
    switch (gen() % 8) {
    case 0: return right + 1;
    case 1: return right - 1;
    case 2: return gen();
    default: return right;
    }
}

// A switch given (two times in three) with the values `make` builds.
template <class Make> void MaybeValues(Case &c, const char *name, uint32_t count, Make make)
{
    if (c.gen() % 3 == 0) return;
    gSwitchTable.push_back({TextHash(name), count, make()});
}

// The first numeric run text, a name and the like for the positional arguments of the vertexFormat predicate.
void RunPositionals(Case &c)
{
    c.w.argv[0] = Name(c.gen);
    c.w.argv[1] = kRuns[c.gen() % std::size(kRuns)];
    c.w.argv[2] = Name(c.gen);
}

} // namespace

// ---- validateRenderShaderContext --------------------------------------------------------------------------------------

DIFF_TEST(ValidateRenderShaderContextCommand_Execute, 0xad84f0)
{
    ShaderExecuteTest<sg::cValidateRenderShaderContextCommand>(ctx, 0xad84f0, 600, [](Case &c) {
        c.w.argsVt.ret[8] = c.gen() % 6 == 0 ? 1 + c.gen() % 2 : 0; // the positional count
        MaybeValues(c, "vertexFormat", 3, [&] {
            // One case in five fails both ways at once (a run that fails its check and a requirement not in the table):
            // which of the two throws first is part of the behaviour.
            if (c.gen() % 5 == 0)
                return Values({Name(c.gen), kBadRuns[c.gen() % std::size(kBadRuns)], kMisses[c.gen() % std::size(kMisses)]});
            return Values({Name(c.gen), kRuns[c.gen() % std::size(kRuns)], Name(c.gen)});
        });
        MaybeValues(c, "flag", 2, [&] { return Values({Name(c.gen), Name(c.gen)}); });
        MaybeValues(c, "numLights", 2, [&] { return Values({Name(c.gen), Name(c.gen)}); });
        MaybeValues(c, "numTransforms", 1, [&] { return Values({Name(c.gen)}); });
        MaybeValues(c, "numMorphTargets", 1, [&] { return Values({Name(c.gen)}); });
        MaybeValues(c, "viewerRenderType", 1, [&] { return Values({Name(c.gen)}); });
    });
}

// ---- the predicates ----------------------------------------------------------------------------------------------------

DIFF_TEST(VertexFormatPredicateCommand_Execute, 0xad8840)
{
    ShaderExecuteTest<sg::cVertexFormatPredicateCommand>(ctx, 0xad8840, 600, [](Case &c) {
        RunPositionals(c);
        PositionalCount(c, 3, 3);
    });
}

DIFF_TEST(FlagPredicateCommand_Execute, 0xad3ca0)
{
    ShaderExecuteTest<sg::cFlagPredicateCommand>(ctx, 0xad3ca0, 300, [](Case &) {});
}

DIFF_TEST(NumLightsPredicateCommand_Execute, 0xad4780)
{
    ShaderExecuteTest<sg::cNumLightsPredicateCommand>(ctx, 0xad4780, 300, [](Case &) {});
}

DIFF_TEST(NumPoseTransformsPredicateCommand_Execute, 0xad49d0)
{
    ShaderExecuteTest<sg::cNumPoseTransformsPredicateCommand>(ctx, 0xad49d0, 400, [](Case &c) {
        if (c.gen() % 2) gSwitches.push_back({"upperBound", Pick(c.gen, kBools, std::size(kBools))});
    });
}

DIFF_TEST(NumMorphTargetsPredicateCommand_Execute, 0xad48a0)
{
    ShaderExecuteTest<sg::cNumMorphTargetsPredicateCommand>(ctx, 0xad48a0, 400, [](Case &c) {
        if (c.gen() % 2) gSwitches.push_back({"upperBound", Pick(c.gen, kBools, std::size(kBools))});
    });
}

DIFF_TEST(ViewerRenderTypePredicateCommand_Execute, 0xad8a00)
{
    ShaderExecuteTest<sg::cViewerRenderTypePredicateCommand>(ctx, 0xad8a00, 500, [](Case &c) { PositionalCount(c, 1, 2); });
}

// ---- supportedRenderShaderContexts -------------------------------------------------------------------------------------

DIFF_TEST(SupportedRenderShaderContextsCommand_Execute, 0xad68b0)
{
    ShaderExecuteTest<sg::cSupportedRenderShaderContextsCommand>(ctx, 0xad68b0, 700, [](Case &c) {
        c.w.argsVt.ret[8] = c.gen() % 8 == 0 ? 1 + c.gen() % 2 : 0;
        if (c.gen() % 3) {
            // The pairs (type name, range): 0 to 7 values (odd counts throw).
            const uint32_t n = c.gen() % 5 == 0 ? c.gen() % 8 : 2 * (c.gen() % 4);
            gPool.emplace_back();
            for (uint32_t i = 0; i < n; ++i) gPool.back()[i] = i % 2 ? kHits[c.gen() % std::size(kHits)] : Name(c.gen);
            gSwitchTable.push_back({TextHash("lightCounts"), n, gPool.back().data()});
        }
        if (c.gen() % 3 == 0) gSwitches.push_back({"allLights", Pick(c.gen, kBools, std::size(kBools))});
        // The ranges the evaluator answers: ordered, equal, reversed, negative, fractions, the byte and past it.
        static const std::array<float, 2> kPairs[] = {{1, 1},   {2, 1},    {0, 0},   {-1, 2},  {0, 5},    {3, 255},
                                                      {0, 255.5f}, {-0.0f, 0}, {0.5f, 1.5f}, {-0.5f, 0}, {0, 1}, {4, 4.5f}};
        const size_t m = 1 + c.gen() % 4;
        for (size_t i = 0; i < m; ++i) gRanges.push_back(kPairs[c.gen() % std::size(kPairs)]);
        gRangeElsewhere = c.gen() % 5 == 0;
        gRangeOther[0] = 2;
        gRangeOther[1] = 9;
    });
}

// ---- the components ----------------------------------------------------------------------------------------------------

DIFF_TEST(SendNotifyStringCommand_Execute, 0xad5930)
{
    ShaderExecuteTest<sg::cSendNotifyStringCommand>(ctx, 0xad5930, 300, [](Case &c) { gClassObject = &c.w.objects[kOther][0]; });
}

DIFF_TEST(RenderClipSpaceRectCommand_Execute, 0xad50b0)
{
    ShaderExecuteTest<sg::cRenderClipSpaceRectCommand>(ctx, 0xad50b0, 300, [](Case &c) {
        gClassObject = &c.w.objects[kOther][0];
        c.w.argsVt.ret[7] = CountNear(c.gen, 1);
    });
}

// ---- the names ---------------------------------------------------------------------------------------------------------

namespace {

// The GetName slots (5): the image's body and ours on a zeroed object (neither reads it), the text compared with each
// other and with the expected name. MaterialParserCommands_Slots also calls them through both tables.
template <class C> void ShaderNameTest(difftest::Context &ctx, uint32_t rva, const char *expected)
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

DIFF_TEST(ShaderCommands_Names, 0xad9a20)
{
    ShaderNameTest<sg::cValidateRenderShaderContextCommand>(ctx, 0xad9a20, "validateRenderShaderContext");
    ShaderNameTest<sg::cVertexFormatPredicateCommand>(ctx, 0xad9a30, "vertexFormatPred");
    ShaderNameTest<sg::cFlagPredicateCommand>(ctx, 0xad96c0, "flagPred");
    ShaderNameTest<sg::cNumLightsPredicateCommand>(ctx, 0xad9740, "numLightsPred");
    ShaderNameTest<sg::cNumPoseTransformsPredicateCommand>(ctx, 0xad9760, "numPoseTransformsPred");
    ShaderNameTest<sg::cNumMorphTargetsPredicateCommand>(ctx, 0xad9750, "numMorphTargetsPred");
    ShaderNameTest<sg::cViewerRenderTypePredicateCommand>(ctx, 0xad9a40, "viewerRenderTypePred");
    ShaderNameTest<sg::cSupportedRenderShaderContextsCommand>(ctx, 0xad9960, "supportedRenderShaderContexts");
    ShaderNameTest<sg::cSendNotifyStringCommand>(ctx, 0xad98b0, "sendNotifyString");
    ShaderNameTest<sg::cRenderClipSpaceRectCommand>(ctx, 0xad9880, "renderClipSpaceRect");
}
