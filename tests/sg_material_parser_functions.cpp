// Differential tests for the material parser's fourteen expression functions as real classes (lane 261128e;
// src/sg/MaterialParserFunctions.cpp; the device queries' Evaluate tests first written by lane 261127h): every Evaluate
// body, the name lookup EnumTable::LookupToken (0xaf6e60), and every slot of the fourteen classes called through the
// game's vtables (an object laid out as the original Initialise's new left it: the two game vtables and a zero count) and
// through ours (`new` of our class).
//
// Every Evaluate case runs both sides from the same state on a function object (0xc random bytes, then mState, the
// parser state) and compares: the result buffer (all 0x14 bytes, pre-filled with the same random bytes, so a partial
// write before an error shows; ours is called so that the buffer is its hidden result pointer), the object, the state,
// the cursor's offset, what was thrown (RunGuarded: the cError's vtable word, message and type list) and the calls the
// fakes logged. Stood in for on both sides: the device getters (GetCurrentDeviceCached 0x18ae40, GetCurrentDeviceEnum
// 0x18b470: a fake device whose slot 18 answers a fake resource manager, slot 16 the case's free memory; a fake device
// enumeration whose slots 20 and 21 log the index and answer the case's word) and the vertex formats manager getter
// (GetVertexFormatsManagerCached 0x18dcf0: a fake manager whose slot 8 logs the id and answers a fake format or null; the
// format's slot 9 logs the usage and index and answers an element whose type is the case's next drawn type, slot 10 logs
// the usage and answers the case's index). The name tables (usages 0x10f69b4, light types 0x10f69d8, context flags
// 0x10f6b7c, boolean caps 0x10f6b70, integer caps 0x10f6b64) are planted for the test (the image's start-up builds them;
// the harness does not run it): each case a sorted table of names, values random. The state's context word (+0x1cc) and
// light nibbles (+0x1c4) are drawn, with planted boundary values.
//
// Narrowing (a demand beyond what the game ensures): the light type table's values are 1 to 15. A type 0 reads the nibble
// before it 2 GB past the context on both sides (ORIGINAL-BUG in the source), and the game's table starts at 1; a value
// past 15 reads past the eight-word nibble block into the state on both sides, which these values reach no differently.
//
// Allocation: the table names are our std::strings; the thrown cError formats its message through the game's operator
// new / delete, patched to the CRT's in the Evaluate tests as in gz_parser_functions.cpp. The slots test records deletes
// instead (shape::DeleteRecorder patches the image's delete).
#define NOMINMAX
#include "command_parser.h" // first: it defines NOMINMAX before windows.h
#include "code_patch.h"
#include "slot_call.h"
#include "gz/ExpressionEvaluator.h"
#include "gz/GraphicServices.h"
#include "sg/MaterialParserFunctions.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace cp = nGZCommandParser;
namespace sg = nGZSceneGraph;
using namespace cptest;

namespace {

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Allocators {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
};

void PushWord(uint32_t w) { gExtra.insert(gExtra.end(), reinterpret_cast<uint8_t *>(&w), reinterpret_cast<uint8_t *>(&w) + 4); }

// ---- the fakes --------------------------------------------------------------------------------------------------------

constexpr int kDeviceGetterId = 30, kEnumGetterId = 31, kResourcesId = 32, kEnumId = 33, kDeviceId = 34, kFormatsGetterId = 35,
              kFormatsId = 36, kFormatId = 37;

uint32_t gFreeMemory = 0, gCapAnswer = 0, gLimitAnswer = 0;
bool gNoFormat = false;
int32_t gMaxIndex = 0;
uint32_t gTypes[4] = {};
unsigned gTypeAt = 0;
uint32_t gElementFill = 0;
void *gResourcesVTable[24];
void *gResourcesObject = gResourcesVTable;
void *gDeviceVTable[24];
void *gDeviceObject = gDeviceVTable;
void *gEnumVTable[24];
void *gEnumObject = gEnumVTable;
void *gFormatsVTable[16];
void *gFormatsObject = gFormatsVTable;
void *gFormatVTable[24];
void *gFormatObject = gFormatVTable;

void Note(int id, int slot, const void *self, uint32_t a0, uint32_t a1 = 0)
{
    gLog.push_back({id, slot, reinterpret_cast<uint32_t>(self), {a0, a1, 0, 0}});
}

nGZGraphic4::cIDeviceDX *__cdecl StandDevice()
{
    difftest::NotCounted bookkeeping;
    Note(kDeviceGetterId, 0, nullptr, 0);
    return reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDeviceObject);
}

void *__cdecl StandEnum()
{
    difftest::NotCounted bookkeeping;
    Note(kEnumGetterId, 0, nullptr, 0);
    return &gEnumObject;
}

void *__cdecl StandFormats()
{
    difftest::NotCounted bookkeeping;
    Note(kFormatsGetterId, 0, nullptr, 0);
    return &gFormatsObject;
}

void *__fastcall DeviceResourceManager(void *self, void *)
{
    difftest::NotCounted bookkeeping;
    Note(kDeviceId, 18, self, 0);
    return &gResourcesObject;
}

uint32_t __fastcall ResourcesFreeMemory(void *self, void *)
{
    difftest::NotCounted bookkeeping;
    Note(kResourcesId, 16, self, 0);
    return gFreeMemory;
}

uint32_t __fastcall EnumHasCap(void *self, void *, uint32_t index)
{
    difftest::NotCounted bookkeeping;
    Note(kEnumId, 20, self, index);
    return gCapAnswer;
}

uint32_t __fastcall EnumGetLimit(void *self, void *, uint32_t index)
{
    difftest::NotCounted bookkeeping;
    Note(kEnumId, 21, self, index);
    return gLimitAnswer;
}

void *__fastcall FormatsGetFormat(void *self, void *, uint32_t id)
{
    difftest::NotCounted bookkeeping;
    Note(kFormatsId, 8, self, id);
    return gNoFormat ? nullptr : &gFormatObject;
}

// FindElementAny: the element written whole (the usage and index asked for, the next drawn type, a filler stream and
// position), its address answered.
void *__fastcall FormatFindElementAny(void *self, void *, uint32_t *out, uint32_t usage, uint32_t index)
{
    difftest::NotCounted bookkeeping;
    Note(kFormatId, 9, self, usage, index & 0xff);
    out[0] = usage;
    out[1] = (index & 0xff) | (gElementFill & 0xffffff00u);
    out[2] = gTypes[gTypeAt++ % 4];
    out[3] = gElementFill;
    return out;
}

int32_t __fastcall FormatGetMaxIndex(void *self, void *, uint32_t usage)
{
    difftest::NotCounted bookkeeping;
    Note(kFormatId, 10, self, usage);
    return gMaxIndex;
}

struct Stands {
    shape::StandIn device{0x18ae40, &nGZGraphic4::GetCurrentDeviceCached, &StandDevice};
    shape::StandIn deviceEnum{0x18b470, &nGZGraphic4::GetCurrentDeviceEnum, &StandEnum};
    shape::StandIn formats{0x18dcf0, &nGZGraphic4::GetVertexFormatsManagerCached, &StandFormats};
    Stands()
    {
        for (auto &s : gDeviceVTable) s = nullptr;
        for (auto &s : gResourcesVTable) s = nullptr;
        for (auto &s : gEnumVTable) s = nullptr;
        for (auto &s : gFormatsVTable) s = nullptr;
        for (auto &s : gFormatVTable) s = nullptr;
        gDeviceVTable[18] = reinterpret_cast<void *>(&DeviceResourceManager);
        gResourcesVTable[16] = reinterpret_cast<void *>(&ResourcesFreeMemory);
        gEnumVTable[20] = reinterpret_cast<void *>(&EnumHasCap);
        gEnumVTable[21] = reinterpret_cast<void *>(&EnumGetLimit);
        gFormatsVTable[8] = reinterpret_cast<void *>(&FormatsGetFormat);
        gFormatVTable[9] = reinterpret_cast<void *>(&FormatFindElementAny);
        gFormatVTable[10] = reinterpret_cast<void *>(&FormatGetMaxIndex);
    }
};

// ---- the name tables --------------------------------------------------------------------------------------------------

// The table's order, written independently of the source (as command_parser_enum.cpp): by length, then from the last
// byte backwards as signed chars.
bool Before(const std::string &a, const std::string &b)
{
    if (a.size() != b.size()) return a.size() < b.size();
    for (size_t i = a.size(); i-- > 0;)
        if (a[i] != b[i]) return static_cast<signed char>(a[i]) < static_cast<signed char>(b[i]);
    return false;
}

const char *const kBooleanNames[] = {"hasFixedFunctionVPHW", "hasProgrammableVPHW", "hasUByte4VertexType", "hasCubeMapSupport"};
const char *const kIntegerNames[] = {"maxVertexProgramVersionMajorHW", "maxVertexProgramVersionMinorHW", "maxPixelProgramVersionMajor",
                                     "maxPixelProgramVersionMinor", "numSimultaneousRTs", "maxSimultaneousTextures"};
const char *const kUsageNames[] = {"position", "normal", "texcoord", "blendweights", "blendindices", "colour", "tangent"};
const char *const kLightNames[] = {"ambient", "directional", "point", "spot", "projected"};
const char *const kFlagNames[] = {"skinning", "fog", "lighting", "morphing", "shadow"};
const char *const kOtherNames[] = {"x", "abc", "Name1", "hasCubeMap", "numSimultaneousRT", "q9", "maxSimultaneousTexturesX", ""};

struct NameList {
    const char *const *names;
    size_t count;
};
constexpr NameList kBooleans{kBooleanNames, 4}, kIntegers{kIntegerNames, 6}, kUsages{kUsageNames, 7}, kLights{kLightNames, 5},
    kFlags{kFlagNames, 5};

std::string RandomName(std::mt19937 &g)
{
    static const char alphabet[] = "abZ09_x";
    std::string s;
    for (size_t i = 0, n = g() % 6; i < n; ++i) s += alphabet[g() % (sizeof(alphabet) - 1)];
    return s;
}

// A case's table: some of the list's names (all of them most of the time), some others, sorted; values random, or from
// `value` when given.
void FillTable(std::mt19937 &g, std::vector<cp::EnumEntry> &entries, NameList list, int32_t (*value)(std::mt19937 &) = nullptr)
{
    std::vector<std::string> names;
    for (size_t i = 0; i < list.count; ++i)
        if (g() % 5 != 0) names.push_back(list.names[i]);
    for (size_t i = 0, n = g() % 4; i < n; ++i) names.push_back(g() % 2 ? kOtherNames[g() % 8] : RandomName(g));
    if (!names.empty() && g() % 6 == 0) names.push_back(names[g() % names.size()]); // a repeated name
    std::stable_sort(names.begin(), names.end(), Before);
    entries.clear();
    for (auto &s : names) entries.push_back({s, value ? value(g) : static_cast<int32_t>(g() % 3 == 0 ? g() : g() % 12)});
}

int32_t LightValue(std::mt19937 &g) { return static_cast<int32_t>(1 + g() % 15); } // the narrowing (file comment)
int32_t FlagValue(std::mt19937 &g)
{
    switch (g() % 4) {
    case 0: return static_cast<int32_t>(g());
    case 1: return static_cast<int32_t>(32 + g() % 8); // taken modulo 32
    default: return static_cast<int32_t>(g() % 6);   // the four flag bits and past them
    }
}

// A table planted in the image's static for the test's life (the 12 bytes of the vector restored after).
struct PlantedTable {
    uint8_t *slot;
    uint8_t saved[sizeof(cp::EnumTable)];
    cp::EnumTable table;
    PlantedTable(difftest::Context &ctx, uint32_t rva) : slot(ctx.image.At<uint8_t>(rva)) { std::memcpy(saved, slot, sizeof(saved)); }
    void Publish() { std::memcpy(slot, &table, sizeof(saved)); }
    ~PlantedTable() { std::memcpy(slot, saved, sizeof(saved)); }
};

struct Tables {
    PlantedTable booleans, integers, usages, lights, flags;
    explicit Tables(difftest::Context &ctx)
        : booleans(ctx, 0x10f6b70), integers(ctx, 0x10f6b64), usages(ctx, 0x10f69b4), lights(ctx, 0x10f69d8), flags(ctx, 0x10f6b7c)
    {
    }
    void Fill(std::mt19937 &g)
    {
        FillTable(g, booleans.table.entries, kBooleans);
        FillTable(g, integers.table.entries, kIntegers);
        FillTable(g, usages.table.entries, kUsages);
        FillTable(g, lights.table.entries, kLights, &LightValue);
        FillTable(g, flags.table.entries, kFlags, &FlagValue);
        booleans.Publish(), integers.Publish(), usages.Publish(), lights.Publish(), flags.Publish();
    }
};

// ---- texts ------------------------------------------------------------------------------------------------------------

const char *const kBlanks[] = {"", " ", "\t", " \r\n ", "  "};

void Break(std::mt19937 &g, std::string &s)
{
    static const char kChars[] = "() ,\"x_9\xe9\t&";
    if (g() % 4 != 0) return;
    const size_t at = s.empty() ? 0 : g() % (s.size() + 1);
    const char c = kChars[g() % (sizeof(kChars) - 1)];
    switch (g() % 3) {
    case 0:
        if (at < s.size()) s[at] = c;
        break;
    case 1: s.insert(s.begin() + at, c); break;
    default:
        if (at < s.size()) s.erase(at, 1);
        break;
    }
}

std::string PickName(std::mt19937 &g, NameList list)
{
    std::string name;
    switch (g() % 5) {
    case 0: name = kOtherNames[g() % 8]; break;
    case 1: name = RandomName(g); break;
    default: name = list.names[g() % list.count]; break;
    }
    if (!name.empty() && g() % 8 == 0) name.back() ^= 1; // a near miss
    return name;
}

const char *Blank(std::mt19937 &g) { return kBlanks[g() % 5]; }

// "(name)" with blanks, sometimes broken.
std::string NameCall(std::mt19937 &g, NameList list)
{
    std::string s = std::string(Blank(g)) + "(" + Blank(g) + PickName(g, list) + Blank(g) + ")" + (g() % 2 ? " + 1" : "");
    Break(g, s);
    return s;
}

// "(usage, index)": the index a number (in range, past a byte, negative, fractional), a pair or a parenthesised one.
std::string UsageIndexCall(std::mt19937 &g)
{
    static const char *const kIndexes[] = {"0", "1", "2", "3", "7", "1.75", "-1", "255", "256", "1,2", "(2)", "0.5"};
    std::string s = std::string(Blank(g)) + "(" + Blank(g) + PickName(g, kUsages) + Blank(g) + "," + Blank(g) + kIndexes[g() % 12] +
                    Blank(g) + ")" + (g() % 2 ? " * 2" : "");
    Break(g, s);
    return s;
}

std::string NoArguments(std::mt19937 &g)
{
    switch (g() % 4) {
    case 0: return "";
    case 1: return " + 1";
    case 2: return "()";
    default: return RandomName(g) + ")";
    }
}

uint32_t RandomWord(std::mt19937 &g)
{
    switch (g() % 5) {
    case 0: return 0;
    case 1: return g() & 0xffffff00u;
    case 2: return 0x80000000u | g();
    case 3: return g() % 0x1000;
    default: return g();
    }
}

enum class Text { None, Boolean, Integer, Light, Usage, UsageIndex, Flag };

std::string MakeText(std::mt19937 &g, Text kind)
{
    switch (kind) {
    case Text::Boolean: return NameCall(g, kBooleans);
    case Text::Integer: return NameCall(g, kIntegers);
    case Text::Light: return NameCall(g, kLights);
    case Text::Usage: return NameCall(g, kUsages);
    case Text::UsageIndex: return UsageIndexCall(g);
    case Text::Flag: return NameCall(g, kFlags);
    default: return NoArguments(g);
    }
}

// ---- the state ----------------------------------------------------------------------------------------------------------

constexpr size_t kStateSize = 0x400;

// The context word: random, or with the fields at their edges (all ones, zero, the format id 0 and 0x7f).
uint32_t ContextWord(std::mt19937 &g)
{
    switch (g() % 6) {
    case 0: return 0;
    case 1: return 0xffffffffu;
    case 2: return g() & ~0x7f0u; // format id 0
    case 3: return g() | 0x7f0u;  // format id 0x7f
    case 4: return g() & 0x0fffffffu;
    default: return g();
    }
}

// The light nibbles: running totals (each type's at least the one before it) or anything.
void LightNibbles(std::mt19937 &g, uint8_t *state)
{
    uint32_t words[8];
    if (g() % 3 == 0) {
        for (uint32_t &w : words) w = g();
    } else {
        uint32_t total = 0;
        for (int i = 0; i < 64; ++i) {
            total = std::min<uint32_t>(15, total + (g() % 3 == 0 ? g() % 4 : 0));
            if (i % 8 == 0) words[i / 8] = 0;
            words[i / 8] |= total << ((i % 8) * 4);
        }
    }
    std::memcpy(state + 0x1c4, words, sizeof(words));
}

struct Case {
    alignas(8) uint8_t state[kStateSize];
    void Draw(std::mt19937 &g)
    {
        for (auto &b : state) b = static_cast<uint8_t>(g());
        LightNibbles(g, state);
        const uint32_t word = ContextWord(g);
        std::memcpy(state + 0x1cc, &word, 4);
        gFreeMemory = RandomWord(g);
        gCapAnswer = RandomWord(g);
        gLimitAnswer = RandomWord(g);
        gNoFormat = g() % 5 == 0;
        static const int32_t kMax[] = {-1, 0, 1, 7, 0x7fffffff, int32_t(0x80000000)};
        gMaxIndex = g() % 3 == 0 ? static_cast<int32_t>(g()) : kMax[g() % 6];
        for (uint32_t &t : gTypes) t = g() % 6 == 0 ? g() : g() % 8; // 0-5 the element types, 6 none, 7 past them
        gTypeAt = 0;
        gElementFill = g();
    }
};

// ---- Evaluate ---------------------------------------------------------------------------------------------------------

template <class C> void EvaluateTest(difftest::Context &ctx, uint32_t rva, const char *name, Text kind, int cases)
{
    Allocators allocators;
    Stands stands;
    Tables tables(ctx);
    auto orig = ctx.Original<gzexpr::Value *(__thiscall *)(void *, gzexpr::Value *, const char **, void *)>(rva);
    std::mt19937 g(rva);
    static Case c;
    alignas(8) uint8_t object[0x10];
    alignas(8) uint8_t evaluator[16] = {};
    for (int i = 0; i < cases; ++i) {
        tables.Fill(g);
        c.Draw(g);
        for (auto &b : object) b = static_cast<uint8_t>(g());
        void *const state = c.state;
        std::memcpy(object + 0xc, &state, 4);
        const std::string input = MakeText(g, kind);
        alignas(8) uint8_t out[sizeof(gzexpr::Value)];
        for (auto &b : out) b = static_cast<uint8_t>(g());
        const char *cursor = input.c_str();
        auto run = [&](bool original) {
            cursor = input.c_str();
            gTypeAt = 0;
            Outcome o = RunGuarded([&] {
                if (original) {
                    gzexpr::Value *r = orig(object, reinterpret_cast<gzexpr::Value *>(out), &cursor, evaluator);
                    return reinterpret_cast<uint32_t>(r) - reinterpret_cast<uint32_t>(out);
                }
                // The buffer is the call's hidden result pointer (the prvalue initialises it in place).
                ::new (static_cast<void *>(out)) gzexpr::Value(reinterpret_cast<C *>(object)->C::Evaluate(&cursor, evaluator));
                return 0u;
            });
            PushWord(static_cast<uint32_t>(cursor - input.c_str()));
            return o;
        };
        char what[160];
        std::snprintf(what, sizeof(what), "%s case %d text '%s'", name, i, Printable(input).c_str());
        Differential(ctx, what, {{out, sizeof(out)}, {object, sizeof(object)}, {c.state, kStateSize}}, [&] { return run(true); },
                     [&] { return run(false); });
    }
}

} // namespace

DIFF_TEST(cQueryAvailableVideoMemoryFunction_Evaluate, 0xacf4c0)
{
    EvaluateTest<sg::cQueryAvailableVideoMemoryFunction>(ctx, 0xacf4c0, "queryAvailableMemory", Text::None, 400);
}

DIFF_TEST(cQueryBooleanDeviceCapFunction_Evaluate, 0xacf530)
{
    EvaluateTest<sg::cQueryBooleanDeviceCapFunction>(ctx, 0xacf530, "queryBooleanGraphicsDeviceCap", Text::Boolean, 1500);
}

DIFF_TEST(cQueryIntegerDeviceCapFunction_Evaluate, 0xacf5d0)
{
    EvaluateTest<sg::cQueryIntegerDeviceCapFunction>(ctx, 0xacf5d0, "queryIntegerGraphicsDeviceCap", Text::Integer, 1500);
}

DIFF_TEST(cRSCNumLightsOfTypeFunction_Evaluate, 0xacfab0)
{
    EvaluateTest<sg::cRSCNumLightsOfTypeFunction>(ctx, 0xacfab0, "numLightsOfType", Text::Light, 1500);
}

DIFF_TEST(cRSCShapeHasBlendFunction_Evaluate, 0xacfc20)
{
    EvaluateTest<sg::cRSCShapeHasBlendFunction>(ctx, 0xacfc20, "shapeHasBlend", Text::None, 300);
}

DIFF_TEST(cRSCHasVertexFormatElementFunction_Evaluate, 0xacf730)
{
    EvaluateTest<sg::cRSCHasVertexFormatElementFunction>(ctx, 0xacf730, "hasVertexFormat", Text::UsageIndex, 2000);
}

DIFF_TEST(cRSCMaxBonesPerVertexFunction_Evaluate, 0xacf9e0)
{
    EvaluateTest<sg::cRSCMaxBonesPerVertexFunction>(ctx, 0xacf9e0, "maxBonesPerVertex", Text::None, 800);
}

DIFF_TEST(cRSCVertexFormatElementRangeFunction_Evaluate, 0xacfc70)
{
    EvaluateTest<sg::cRSCVertexFormatElementRangeFunction>(ctx, 0xacfc70, "vertexFormatRange", Text::Usage, 1500);
}

DIFF_TEST(cRSCHasDeformationsFunction_Evaluate, 0xacf670)
{
    EvaluateTest<sg::cRSCHasDeformationsFunction>(ctx, 0xacf670, "hasDeformations", Text::None, 800);
}

DIFF_TEST(cRSCNumTransformsFunction_Evaluate, 0xacfbd0)
{
    // Also numPoseTransforms (the same body; ours run separately below).
    EvaluateTest<sg::cRSCNumTransformsFunction>(ctx, 0xacfbd0, "numTransforms", Text::None, 300);
    EvaluateTest<sg::cRSCNumPoseTransformsFunction>(ctx, 0xacfbd0, "numPoseTransforms", Text::None, 300);
}

DIFF_TEST(cRSCNumMorphTargetsFunction_Evaluate, 0xacfb80)
{
    EvaluateTest<sg::cRSCNumMorphTargetsFunction>(ctx, 0xacfb80, "numMorphTargets", Text::None, 300);
}

DIFF_TEST(cRSCViewerRenderTypeFunction_Evaluate, 0xacfd40)
{
    EvaluateTest<sg::cRSCViewerRenderTypeFunction>(ctx, 0xacfd40, "viewerRenderType", Text::None, 300);
}

DIFF_TEST(cRSCIsEnabledFunction_Evaluate, 0xacf840)
{
    EvaluateTest<sg::cRSCIsEnabledFunction>(ctx, 0xacf840, "isEnabled", Text::Flag, 1500);
}

// LookupToken on its own: a table as above (either list), the token a prefix of a longer text (the name, then more
// characters: the message's %s runs on past the name), its length 0 to the whole text.
DIFF_TEST(CommandParser_EnumTable_LookupToken, 0xaf6e60)
{
    Allocators allocators;
    auto orig = ctx.Original<int32_t(__thiscall *)(const cp::EnumTable *, const char *, uint32_t)>(0xaf6e60);
    std::mt19937 g(0xaf6e60);
    for (int i = 0; i < 2000; ++i) {
        cp::EnumTable table;
        const bool booleans = g() % 2 != 0;
        FillTable(g, table.entries, booleans ? kBooleans : kIntegers);
        std::string name = g() % 4 == 0 ? RandomName(g) : (booleans ? kBooleanNames[g() % 4] : kIntegerNames[g() % 6]);
        if (!name.empty() && g() % 8 == 0) name.back() ^= 1;
        const std::string text = name + (g() % 2 ? ") + x" : (g() % 2 ? "" : "Tail"));
        uint32_t length = static_cast<uint32_t>(name.size());
        if (g() % 6 == 0) length = static_cast<uint32_t>(g() % (text.size() + 1));
        char what[160];
        std::snprintf(what, sizeof(what), "LookupToken case %d '%s' length %u", i, Printable(text).c_str(), length);
        Differential(
            ctx, what, {}, [&] { return RunGuarded([&] { return orig(&table, text.c_str(), length); }); },
            [&] { return RunGuarded([&] { return table.LookupToken(text.c_str(), length); }); });
    }
}

// ---- every slot of the fourteen classes, both tables ------------------------------------------------------------------

namespace {

using slotcall::Slot;

struct FunctionCase {
    const char *name;
    uint32_t gameVt; // the cFunction table; the face's is 0x10 past it
    Text text;
    void *(*make)();
};

template <class C> void *Make() { return new C; }

// The 6-byte GetHelp (face slot 4) and GetName (face slot 5) bodies the slots test reaches through each game table:
// integer cap 0xad1300; boolean cap 0xad12f0; memory 0xad12e0 / 0xad97a0; lights 0xad1350 / 0xad9810;
// blend 0xad1380 / 0xad9850; hasVertexFormat 0xad1320 / 0xad97e0; bones 0xad1340 / 0xad9800;
// vertexFormatRange 0xad1390 / 0xad9860; deformations 0xad1310 / 0xad97d0; transforms 0xad1370 / 0xad9840;
// pose transforms GetName 0xad9830 (its own slot; the rest is inherited); morph targets 0xad1360 / 0xad9820;
// render type 0xad13a0 / 0xad9870; isEnabled 0xad1330 / 0xad97f0. The two caps' GetName (0xad97b0, 0xad97c0) are
// shared with the effects copies and stay the game's.
const FunctionCase kFunctions[] = {
    {"queryIntegerGraphicsDeviceCap", 0xe7c030, Text::Integer, &Make<sg::cQueryIntegerDeviceCapFunction>},
    {"queryBooleanGraphicsDeviceCap", 0xe7c12c, Text::Boolean, &Make<sg::cQueryBooleanDeviceCapFunction>},
    {"queryAvailableMemory", 0xe7c0c8, Text::None, &Make<sg::cQueryAvailableVideoMemoryFunction>},
    {"numLightsOfType", 0xe7c1c0, Text::Light, &Make<sg::cRSCNumLightsOfTypeFunction>},
    {"shapeHasBlend", 0xe7c254, Text::None, &Make<sg::cRSCShapeHasBlendFunction>},
    {"hasVertexFormat", 0xe7c2bc, Text::UsageIndex, &Make<sg::cRSCHasVertexFormatElementFunction>},
    {"maxBonesPerVertex", 0xe7c32c, Text::None, &Make<sg::cRSCMaxBonesPerVertexFunction>},
    {"vertexFormatRange", 0xe7c3d0, Text::Usage, &Make<sg::cRSCVertexFormatElementRangeFunction>},
    {"hasDeformations", 0xe7c444, Text::None, &Make<sg::cRSCHasDeformationsFunction>},
    {"numTransforms", 0xe7c4c4, Text::None, &Make<sg::cRSCNumTransformsFunction>},
    {"numPoseTransforms", 0xe7c52c, Text::None, &Make<sg::cRSCNumPoseTransformsFunction>},
    {"numMorphTargets", 0xe7c570, Text::None, &Make<sg::cRSCNumMorphTargetsFunction>},
    {"viewerRenderType", 0xe7c5d8, Text::None, &Make<sg::cRSCViewerRenderTypeFunction>},
    {"isEnabled", 0xe7c634, Text::Flag, &Make<sg::cRSCIsEnabledFunction>},
};

// The object as the original Initialise's new left it: the two game vtables (the base constructor 0xaf7840's zero count;
// mState not written).
void *MakeGame(difftest::Context &ctx, uint32_t vt)
{
    auto *p = static_cast<uint32_t *>(::operator new(0x10));
    p[0] = reinterpret_cast<uint32_t>(ctx.image.At<uint8_t>(vt));
    p[1] = reinterpret_cast<uint32_t>(ctx.image.At<uint8_t>(vt + 0x10));
    p[2] = 0;
    p[3] = 0x5e5e5e5eu;
    return p;
}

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

struct Normal {
    uint32_t object, state, parser;
    uint32_t vtable, faceVtable; // the side's own two tables (the game's on the original's object, ours on ours)
    uint32_t operator()(uint32_t v) const
    {
        if (v == vtable) return 0x7ab10000u;
        if (v == faceVtable) return 0x7ab10010u;
        if (v - object < 0x10) return 0x0b1e0000u + (v - object);
        if (v - state < kStateSize) return 0x57a70000u + (v - state);
        if (v == parser) return 0x9a500000u;
        return v;
    }
};

// One side: every slot of the object in a fixed order, everything it answers and leaves into `b`.
void RunSlots(std::vector<uint32_t> &b, const FunctionCase &f, void *object, uint8_t *state, void *parser, const std::string &text,
              std::mt19937 &gen, shape::DeleteRecorder &deletes)
{
    auto word = [&](uint32_t offset) { return *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(object) + offset); };
    Normal norm{reinterpret_cast<uint32_t>(object), reinterpret_cast<uint32_t>(state), reinterpret_cast<uint32_t>(parser), word(0), word(4)};
    void *const face = static_cast<uint8_t *>(object) + 4;
    gLog.clear();
    gLog.reserve(64);
    slotcall::gStackSkew = 0;
    b.push_back(word(8));
    // Face 0 QueryInterface: the face's id, the unknown id 1, others; the out-parameter preset, or null.
    static const uint32_t kIids[] = {1, gzexpr::cIExpressionFunction::kIid, 0, 0x12345678u, 0xcc1d5da1u, 0xcc1d5da0u ^ 0x80000000u};
    for (uint32_t iid : kIids) {
        uint32_t out = 0x5e5e5e5eu;
        const bool none = gen() % 5 == 0;
        b.push_back(Slot(face, 0, iid, none ? nullptr : &out) & 0xff);
        b.push_back(norm(out));
        b.push_back(word(8));
    }
    // Face 1 AddRef, 2 Release (not the last reference).
    b.push_back(Slot(face, 1));
    b.push_back(Slot(face, 1));
    b.push_back(Slot(face, 2));
    // Face 3 SetContext: first with no state (kept null, not 4 below null), then the parser state (the face it gets
    // less 4) kept for Evaluate.
    Slot(face, 3, parser, nullptr);
    for (uint32_t offset = 0; offset < 0x10; offset += 4) b.push_back(norm(word(offset)));
    Slot(face, 3, parser, state + 4);
    for (uint32_t offset = 0; offset < 0x10; offset += 4) b.push_back(norm(word(offset)));
    // Face 4 GetFunction, 5 GetName, 6; the function's 2 GetHelp.
    b.push_back(norm(Slot(face, 4)));
    PushText(b, reinterpret_cast<const char *>(Slot(face, 5)));
    for (uint32_t i = 0; i < 3; ++i) b.push_back(Slot(face, 6, i * 0x40000001u));
    const char *const help = reinterpret_cast<const char *>(Slot(object, 2));
    b.push_back(help && help[0]); // a sentence of our own (DEVIATION(prose)); that there is one
    // The function's 0 Evaluate (hidden result, cursor, parser).
    uint32_t value[6];
    for (uint32_t &v : value) v = 0x5e5e5e5eu;
    const char *cursor = text.c_str();
    gTypeAt = 0;
    const Outcome o = RunGuarded([&] { return uint32_t(Slot(object, 0, value, &cursor, parser) == reinterpret_cast<uint32_t>(value)); });
    b.push_back(o.threw);
    b.push_back(o.ret);
    for (char ch : o.detail) b.push_back(static_cast<uint8_t>(ch));
    for (uint32_t v : value) b.push_back(v);
    b.push_back(uint32_t(cursor - text.c_str()));
    for (const Event &e : gLog) {
        b.push_back(uint32_t(e.object));
        b.push_back(uint32_t(e.slot));
        b.push_back(norm(e.self));
        for (uint32_t a : e.args) b.push_back(norm(a));
    }
    b.push_back(uint32_t(slotcall::gStackSkew));
    // The last references released: the deleting destructor (the function's slot 1).
    uint32_t counts[8] = {};
    int n = 0;
    deletes.Begin();
    for (; n < 8; ++n)
        if ((counts[n] = Slot(face, 2)) == 0) break;
    deletes.End();
    for (int i = 0; i <= n && i < 8; ++i) b.push_back(counts[i]);
    b.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        const auto &d = deletes.At(i);
        // The size passed to delete: the image's unsized delete or ours sized (the image's sized delete 0x824624 ignores
        // it, so nothing the game does depends on it).
        b.push_back(d.block == object ? 0x5e1f0000u | (d.size == 0 || d.size == 0x10 ? 1u : d.size) : 0u);
    }
    deletes.Release();
}

} // namespace

DIFF_TEST(MaterialParserFunctions_Slots, 0xaf7c60)
{
    // Also, through the game's vtables and ours: the base's 0x148fb0, 0xaf7d80, 0x24c860, 0x142700, 0x12e40, 0x247a80; each
    // class's GetName (0xad97a0-0xad9870), GetHelp (0xad12e0-0xad13a0) and Evaluate through slot 0.
    Stands stands;
    Tables tables(ctx);
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)}; // the cError's message and the IsEnabled copy
    shape::DeleteRecorder deletes;
    static Case c;
    alignas(8) uint8_t evaluator[16] = {};
    for (const FunctionCase &f : kFunctions) {
        for (uint32_t seed = 1; seed <= 24; ++seed) {
            std::mt19937 gen(seed * 131 + f.gameVt);
            tables.Fill(gen);
            c.Draw(gen);
            const std::string text = MakeText(gen, f.text);
            std::vector<uint8_t> state(c.state, c.state + kStateSize);
            const uint32_t typesAt = gTypeAt;
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                std::memcpy(c.state, state.data(), kStateSize);
                gTypeAt = typesAt;
                std::mt19937 sideGen(seed);
                void *object = side == 0 ? MakeGame(ctx, f.gameVt) : f.make();
                RunSlots(r[side], f, object, c.state, evaluator, text, sideGen, deletes);
                for (size_t i = 0; i < kStateSize; ++i) r[side].push_back(c.state[i]);
            }
            ++ctx.cases;
            if (r[0] != r[1]) {
                size_t i = 0;
                while (i < r[0].size() && i < r[1].size() && r[0][i] == r[1][i]) ++i;
                ctx.Fail("%s seed %u: word %u differs (original %08x, ours %08x; sizes %u / %u)", f.name, seed, unsigned(i),
                         i < r[0].size() ? r[0][i] : 0u, i < r[1].size() ? r[1][i] : 0u, unsigned(r[0].size()), unsigned(r[1].size()));
                break;
            }
        }
    }
}
