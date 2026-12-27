// Differential test of nTSSG::cSeasonManager (lane 261113i, scenegraph LT3b; src/sg/cSeasonManager.h).
//
//   SG_SeasonManagerLife  one manager's life on each side: built by the constructor 0x3358e0 on a block filled alike, or
//       by the factory 0x3362c0, then random calls through its vtables: entries added to its table (the original's
//       operator[] 0x335b40 on the game's side, the map's own on ours; long and short keys, enough to rehash) with their
//       flags set alike, Init (+8 slot 3), Shutdown (+8 slot 4, 0x337400), ApplySeasonToObject (+8 slot 6, 0x336130)
//       with or without an object, UpdateSeasonEffects (+8 slot 9, 0x337450) under each guard, the effects reset
//       0x336200 called directly, QueryInterface (0x3373b0, through +0 and through the +8 thunk 0x3373ef) with each
//       interface id and a null `out`, AddRef / Release / RefCount, SelectSeasonVariant (+8 slot 7, 0x336ad0, with its
//       helpers the bit test 0x336330 and the tag inserts 0x337380 / 0x337290: base names with and without season tags
//       and "lod90", the weather given or the globals', scripted seasons and snow, the scene graph's HasModel answering
//       drawn bytes; the result and the variant's text noted). After each call the object is noted: its words, each
//       table node in list order (its key's text and count, its flags) and the bucket array. At the end the manager is
//       deleted (the deleting destructor 0x335cc0 with the destructor 0x335b20, or the last Release), then the fakes'
//       counts and the heap.
//
//   SG_SeasonManagerApply  the same lives with ApplySeason's steps (+8 slot 5, 0x335e50, with 0x335ce0, 0x335740 and
//       0x336fc0): see the test.
//
//   SG_SeasonManagerMaterial  the same lives with slot 8's steps (+8 slot 8, 0x336360; lane 261115a): see the test.
//
// Base names and variants handed to slots 5 and 7 are noting strings (the game's string vtable, its reads and writes
// noted). Stood in on both sides: in the life test, slot 5 0x335e50 (the image's and our body): it notes `this`, the
// object, the name's text and the weather, and answers a drawn word (junk above the low byte); LoadFromObject 0x3f5b80
// (a drawn set of design modes); the option test 0xb39490
// (appinit::HasOptionBits; a drawn word, the low byte zero or not); the game's operator new / delete / free (to ours).
// Cells: the globals 0x10cc288 (null or a fake whose slot 33 is null or the weather fake: slots 17, 25, 27, 29, 31, 35
// answer drawn words, fresh on each call), the effects manager 0x10faf84 (null or the effects fake, slot 31 noted with
// the flag's low byte) and the common system 0x10faf64 (slot 4: the effects fake or null, for 0xb39000's fill).
#include "sgfx.h"
#include "sg_noting_string.h"

#include "code_patch.h"

#include "app/AppInit.h"
#include "rz/cRZString.h"
#include "sg/cLotImposterDesignModes.h"
#include "sg/cMaterialNameParts.h"
#include "sg/cSeasonManager.h"

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace nTSSG;
using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using notingstr::gGameString;
using notingstr::gNotingString;
using notingstr::NotingString;
using notingstr::SetUpStrings;
using A = cSeasonManagerAdapters;

struct At {
    unsigned slot;
    Slot s;
};
template <size_t N, size_t K> constexpr std::array<Slot, N> Table(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, Ret::Int, true, "AddRef", ""};
    t[2] = {0, Ret::Int, true, "Release", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}

// cITSGlobals: 33 the weather.
constexpr At kGlobalsAt[] = {{33, {0, Ret::Int, true, "GetWeather", ""}}};
constexpr auto kGlobalsSlots = Table<34>(kGlobalsAt);
constexpr drawfx::Iface kGlobals{"Globals", 34, kGlobalsSlots.data()};

// The weather: 17 the season, 25 / 27 / 29 / 31 / 35 weather kinds.
constexpr At kWeatherAt[] = {{17, {0, Ret::Int, true, "Season", ""}},  {25, {0, Ret::Int, true, "Kind25", ""}},
                             {27, {0, Ret::Int, true, "Kind27", ""}},  {29, {0, Ret::Int, true, "Kind29", ""}},
                             {31, {0, Ret::Int, true, "Kind31", ""}},  {35, {0, Ret::Int, true, "Overcast", ""}}};
constexpr auto kWeatherSlots = Table<36>(kWeatherAt);
constexpr drawfx::Iface kWeather{"Weather", 36, kWeatherSlots.data()};

// cITSEffectsManager: 31 SetDebugBit(bit, on) (the flag a byte).
constexpr At kEffectsAt[] = {{31, {2, Ret::Int, true, "SetDebugBit", "ub"}}};
constexpr auto kEffectsSlots = Table<32>(kEffectsAt);
constexpr drawfx::Iface kEffects{"EffectsManager", 32, kEffectsSlots.data()};

// The common system: 4 the effects manager.
constexpr At kCommonAt[] = {{4, {0, Ret::Int, true, "GetEffects", ""}}};
constexpr auto kCommonSlots = Table<5>(kCommonAt);
constexpr drawfx::Iface kCommon{"CommonSystem", 5, kCommonSlots.data()};

// The scene-graph system (cTSSGSystem, cell 0x10cc458): 22 HasModel(name, group pointer).
constexpr At kSystemAt[] = {{22, {2, Ret::Int, true, "HasModel", "su"}}};
constexpr auto kSystemSlots = Table<23>(kSystemAt);
constexpr drawfx::Iface kSystem{"SceneGraphSystem", 23, kSystemSlots.data()};

// An object's model face: 78 the model swap (name, 1), 79 / 80 the snow / season texture, 104 a design mode bound
// (material, subset, 1), 113 a byte for SelectSeasonVariant, 120 its model, 124 its model name.
constexpr At kObjectAt[] = {{78, {2, Ret::Int, true, "SwapModel", "su"}},  {79, {1, Ret::Int, true, "SnowTexture", "s"}},
                            {80, {1, Ret::Int, true, "SeasonTexture", "s"}}, {104, {3, Ret::Int, true, "BindMode", "ssu"}},
                            {113, {0, Ret::Int, true, "ApplyByte", ""}},     {120, {0, Ret::Int, true, "Model", ""}},
                            {124, {0, Ret::Int, true, "ModelName", ""}}};
constexpr auto kObjectSlots = Table<125>(kObjectAt);
constexpr drawfx::Iface kObject{"Object", 125, kObjectSlots.data()};

// The material manager (nGZSceneGraph::cIMaterialManager, GetCachedQueriedObject's cell 0x10f8fcc): 32 IsAvailable(name).
constexpr At kMaterialsAt[] = {{32, {1, Ret::Int, true, "IsAvailable", "s"}}};
constexpr auto kMaterialsSlots = Table<33>(kMaterialsAt);
constexpr drawfx::Iface kMaterials{"MaterialManager", 33, kMaterialsSlots.data()};

// The service object (cell 0x10c9378), for GetCachedQueriedObject with an empty cache: 5 the query (two ids, out), and
// the holder it hands back: 5 the object (the material manager or null).
constexpr At kServiceAt[] = {{5, {3, Ret::Int, true, "Query", "uua"}}};
constexpr auto kServiceSlots = Table<6>(kServiceAt);
constexpr drawfx::Iface kService{"Service", 6, kServiceSlots.data()};
constexpr At kHolderAt[] = {{5, {0, Ret::Int, true, "Object", ""}}};
constexpr auto kHolderSlots = Table<6>(kHolderAt);
constexpr drawfx::Iface kHolder{"Holder", 6, kHolderSlots.data()};

constexpr uint32_t kGlobalsCell = 0x10cc288, kEffectsCell = 0x10faf84, kCommonCell = 0x10faf64, kSystemCell = 0x10cc458;
constexpr uint32_t kMaterialsCell = 0x10f8fcc, kServiceCell = 0x10c9378;
constexpr uint32_t kSize = cSeasonManager::kSize;
constexpr unsigned kMaxEntries = 40;

const char *const kNames[] = {"",
                              "a",
                              "tree_oak",
                              "tree_oak_lod90",
                              "Bush-Rose",
                              "exactly15chars_",
                              "sixteen_chars_xx",
                              "a fairly long texture base name past the small buffer",
                              "TREE_OAK",
                              "Hedge_LOD90", // the lod90 find is case-insensitive
                              "flower_spring",
                              "x",
                              "y",
                              "z",
                              "grass",
                              "hedge",
                              "pine",
                              "maple",
                              "birch",
                              "palm",
                              "cactus",
                              "shrub_01",
                              "shrub_02",
                              "shrub_03",
                              "shrub_04",
                              "rock",
                              "lod90",
                              "_lod90",
                              "willow",
                              "elm",
                              "fern"};

const uint32_t kKinds[] = {0, 1, 2, 3, 4, 0xffffffffu, 0x101, 0x80000001u, 1, 2, 3};

// Material names for slot 8: valid ones (two to five parts, with and without season tags "SWXnn" in either case, which
// StripLods erases from parts 0 and 1, and "lod90", which it keeps), ones whose base is only season tags (StripLods
// empties it: the key is empty and the season tags become the base), and invalid ones.
const char *const kMaterialNames[] = {"",
                                      "single",
                                      "wood_floor",
                                      "wood_a_floor",
                                      "woodSWX04_floor",
                                      "wood_swx01_floor",
                                      "woodSWX02_aSWX05_floor",
                                      "SWX05_floor",
                                      "swx03_x_floor",
                                      "SWX01_floor_rest",
                                      "SWX06swx02_floor",
                                      "wood_lod90_floor",
                                      "wood_a_floor_rest",
                                      "wood_a_floor_rest_more",
                                      "_floor",
                                      "wood__floor",
                                      "wood_",
                                      "a fairly long material base name past the buffer_q_kind",
                                      "tree_oak",
                                      "Bush_Rose",
                                      "wood_lod90",
                                      "w_floor_SWX03",
                                      "wood_floor"};
// Table keys slot 8 makes of those (the parts joined after StripLods), for Add.
const char *const kMaterialKeys[] = {"", "wood_floor", "wood_a_floor", "wood_floor_rest", "tree_oak", "Bush_Rose",
                                     "wood_lod90", "wood_a_floor_rest", "x_floor", "wood_lod90_floor"};

enum Path : unsigned {
    kViaFactory,
    kViaConstructor,
    kAddNew,
    kAddFound,
    kShutdownEmpty,
    kShutdownFull,
    kApplyObject,
    kApplyNoObject,
    kUpdateOff,
    kUpdateNoGlobals,
    kUpdateNoWeather,
    kUpdateNoEffects,
    kUpdateFilled,
    kUpdateFull,
    kClearNoEffects,
    kClearEffects,
    kQueryNull,
    kQueryFound,
    kQueryOther,
    kDeleteRelease,
    kDeleteSlot3,
    kSelectFromGlobals,
    kSelectNoWeather,
    kSelectTagErased,
    kSelectLod,
    kSnow20Off,
    kSnow20On,
    kSnow20Found,
    kSnow20Missing,
    kSnow10Off,
    kSnow10On,
    kSnow10Found,
    kSnow10Missing,
    kSeasonFound,
    kSeasonMissing,
    kSeasonKnownOn,
    kSeasonKnownOff,
    kSeasonHigh,
    kApplyFirst, // SG_SeasonManagerApply's paths from here
    kApNoObject = kApplyFirst,
    kApNoWeather,
    kApFromGlobals,
    kApNoModel,
    kApEmptyName,
    kApSame,
    kApChanged,
    kModesEmpty,
    kModesUnnamed,
    kModesBound,
    kSwxKnownOff,
    kSwxKnownOn,
    kSwxFound,
    kSwxMissing,
    kSnowTexture,
    kSeasonTexture,
    kSwappedSkip,
    kApViaObject,
    kSwxDirectFound,
    kSwxDirectErased,
    kMaterialFirst, // SG_SeasonManagerMaterial's paths from here
    kMatNoWeather = kMaterialFirst,
    kMatFromGlobals,
    kMatInvalid,
    kMatEmptyBase,
    kMatNoManager,
    kMatViaService,
    kMatSnow20Off,
    kMatSnow20On,
    kMatSnow20Found,
    kMatSnow20Missing,
    kMatSnow10Off,
    kMatSnow10On,
    kMatSnow10Found,
    kMatSnow10Missing,
    kMatSeasonFound,
    kMatSeasonMissing,
    kMatSeasonKnownOn,
    kMatSeasonKnownOff,
    kMatSeasonHigh,
    kPathCount
};
const char *const kPathNames[kPathCount] = {"factory",       "constructor",      "add new",        "add found",
                                            "shutdown empty", "shutdown full",   "apply object",   "apply no object",
                                            "update off",    "update no globals", "update no weather", "update no effects",
                                            "update filled", "update full",      "clear none",     "clear effects",
                                            "query null",    "query found",      "query other",    "delete release",
                                            "delete slot 3", "select weather from globals", "select no weather",
                                            "select tag erased", "select lod90 key", "snow 0x20 known off",
                                            "snow 0x20 known on", "snow 0x20 found", "snow 0x20 missing",
                                            "snow 0x10 known off", "snow 0x10 known on", "snow 0x10 found",
                                            "snow 0x10 missing", "season found", "season missing", "season known on",
                                            "season known off", "season 16 or more", "apply no object",
                                            "apply no weather", "apply weather from globals", "apply no model",
                                            "apply empty name", "apply same model", "apply model swapped", "modes empty",
                                            "modes unnamed", "modes bound", "swx00 known off", "swx00 known on",
                                            "swx00 found", "swx00 missing", "snow texture", "season texture",
                                            "texture skipped after a swap", "apply through slot 6",
                                            "swx00 direct found", "swx00 direct erased", "material no weather",
                                            "material weather from globals", "material invalid name",
                                            "material base emptied by StripLods", "material no manager",
                                            "material manager through the service", "material snow 0x20 known off",
                                            "material snow 0x20 known on", "material snow 0x20 found",
                                            "material snow 0x20 missing", "material snow 0x10 known off",
                                            "material snow 0x10 known on", "material snow 0x10 found",
                                            "material snow 0x10 missing", "material season found",
                                            "material season missing", "material season known on",
                                            "material season known off", "material season 16 or more"};
unsigned gPaths[kPathCount];
bool gCounting;
void Hit(Path p)
{
    if (gCounting) ++gPaths[p];
}

struct World {
    Fake globals, weather, effects, common, object, system, materials, service, holder;
    uint32_t lcg;
    uint32_t Next() { return lcg = lcg * 1664525u + 1013904223u, lcg >> 8; }
};
World gw;

uint32_t WeatherKind(Fake &, const uint32_t *) { return kKinds[gw.Next() % std::size(kKinds)]; }

// SelectSeasonVariant's weather: plain (the kinds above), narrow (seasons 0-3 mostly, some 16 or more) or snowy
// (winter, slot 31 == 1, slot 29 mostly 2, each now and then something else). The answers are kept for the counters.
enum class Script { kPlain, kNarrow, kSnow } gScript;
std::vector<std::pair<unsigned, uint32_t>> gWeatherAnswers;
uint32_t Scripted(unsigned slot, uint32_t snowy)
{
    static const uint32_t kNarrowKinds[] = {0, 1, 2, 3, 3, 1, 2, 0, 0x10, 0x23, 0xffffffffu, 0x13};
    static const uint32_t kSnow29[] = {2, 2, 2, 1, 0, 3};
    uint32_t r;
    if (gScript == Script::kPlain) r = kKinds[gw.Next() % std::size(kKinds)];
    else if (gScript == Script::kSnow && gw.Next() % 8 != 0) r = slot == 29 ? kSnow29[gw.Next() % std::size(kSnow29)] : snowy;
    else r = kNarrowKinds[gw.Next() % std::size(kNarrowKinds)];
    if (gScript != Script::kPlain) {
        difftest::NotCounted bookkeeping; // the first side would grow the vector, the second reuse it
        gWeatherAnswers.emplace_back(slot, r);
    }
    return r;
}
uint32_t Weather17(Fake &, const uint32_t *) { return Scripted(17, 3); }
uint32_t Weather29(Fake &, const uint32_t *) { return Scripted(29, 2); }
uint32_t Weather31(Fake &, const uint32_t *) { return Scripted(31, 1); }

// The scene graph's HasModel: a drawn answer (junk above the byte; the byte 0, 1 or 2).
std::vector<bool> gModelAnswers;
uint32_t HasModel(Fake &, const uint32_t *)
{
    const uint32_t r = gw.Next();
    {
        difftest::NotCounted bookkeeping;
        gModelAnswers.push_back(r % 3 != 0);
    }
    return (r << 8) | (r % 3);
}
// The material manager's IsAvailable: a drawn answer as HasModel's.
std::vector<bool> gMaterialAnswers;
uint32_t IsAvailable(Fake &, const uint32_t *)
{
    const uint32_t r = gw.Next();
    {
        difftest::NotCounted bookkeeping;
        gMaterialAnswers.push_back(r % 3 != 0);
    }
    return (r << 8) | (r % 3);
}
// The service's query hands back the holder, counted, and answers a drawn byte (GetCachedQueriedObject ignores it).
uint32_t ServiceQuery(Fake &, const uint32_t *args)
{
    *reinterpret_cast<void **>(uintptr_t(args[2])) = &gw.holder;
    ++gw.holder.refs;
    return gw.Next();
}

// The object's model name: the step's queued answers first (an Apply step queues the current model's name and the one
// the design modes are bound for), then drawn names.
unsigned gNameCalls = 2;
std::string gNameQueue[2];
uint32_t ModelName(Fake &, const uint32_t *)
{
    if (gNameCalls < 2) return drawfx::P(gNameQueue[gNameCalls++].c_str());
    return drawfx::P(kNames[gw.Next() % std::size(kNames)]);
}

// The object's other answers, kept for the counters: its model (zero now and then), the byte for slot 7 (junk above
// it), the swap's answer (a byte 0 / 1, junk above it), and how often each texture slot and the swap ran.
uint32_t gModelWord, gApplyByte, gSwaps, gSwapAnswer, gSnowTextures, gSeasonTextures;
uint32_t ObjectModel(Fake &, const uint32_t *)
{
    static const uint32_t kWords[] = {1, 0x100, 0x10000, 0x80000000u, 0xffffffffu, 0x5a5a5a5au};
    const uint32_t r = gw.Next();
    return gModelWord = r % 8 == 0 ? 0u : kWords[(r >> 3) % std::size(kWords)];
}
uint32_t ApplyByte(Fake &, const uint32_t *)
{
    const uint32_t r = gw.Next();
    return gApplyByte = (r << 8) | (r % 4 == 0 ? 0u : (r >> 2) % 255 + 1);
}
uint32_t SwapModel(Fake &, const uint32_t *)
{
    const uint32_t r = gw.Next();
    ++gSwaps;
    gSwapAnswer = r % 4 != 0;
    return (r << 8) | gSwapAnswer;
}
uint32_t SnowTexture(Fake &, const uint32_t *) { return ++gSnowTextures, gw.Next(); }
uint32_t SeasonTexture(Fake &, const uint32_t *) { return ++gSeasonTextures, gw.Next(); }

// cDesignModes::LoadFromObject (0x3f5b80 and ours, both sides): notes the object and that the set came in empty, then
// fills it: a tag, a name and 0-5 modes (subset -> material, with "lod90" and '_' for RewriteForLod), and answers a
// drawn byte (ApplySeason ignores it).
unsigned gLoadedModes;
uint32_t __fastcall StandLoad(cDesignModes *self, void *, void *object)
{
    // Some with a level-of-detail tag (SWX and two characters), which RewriteForLod replaces by the model name's.
    static const char *const kSubsets[] = {"trunk", "leaves_lod90", "bark",      "leaf_lod50",       "Branch",
                                           "a_b_c", "trunk",        "barkSWX01", "leavesswx02_lod90"};
    static const char *const kMaterials[] = {"mat_wood",     "leaf_spring_lod90", "bark_01_a",
                                             "x_y_z",        "lod90_mat",         "plain",
                                             "a fairly long material name_with_parts", "matSWX01_x_y", "bark_Swx03_a"};
    drawfx::Note("load modes", {drawfx::Ptr(object), uint32_t(self->mModes.size()), uint32_t(self->mName.mString.size())});
    const uint32_t r = gw.Next();
    self->mTag.mString = kNames[r % std::size(kNames)];
    self->mName.mString = kNames[(r >> 5) % std::size(kNames)];
    const unsigned n = r % 4 == 0 ? 0u : 1 + (r >> 10) % 5;
    for (unsigned i = 0; i < n; ++i) {
        cMapString key;
        key.mString = kSubsets[gw.Next() % std::size(kSubsets)];
        self->mModes[key].mString = kMaterials[gw.Next() % std::size(kMaterials)];
    }
    gLoadedModes = static_cast<unsigned>(self->mModes.size());
    return gw.Next();
}

// 0x335e50 stood in (thiscall on the +8 face): notes its arguments and the name's text, answers a drawn word.
uint32_t __fastcall StandApply(void *self, void *, void *object, cIGZString *name, void *weather)
{
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = "apply";
        c.words = {drawfx::Ptr(self), drawfx::Ptr(object), drawfx::Ptr(weather)};
        drawfx::detail::GzText(c, drawfx::P(name));
        drawfx::gLog.push_back(std::move(c));
    }
    const uint32_t r = gw.Next();
    return (r << 8) ^ (r % 3 == 0 ? 0u : r % 3);
}
uint32_t gOption;
uint32_t __cdecl StandOption(uint32_t bits)
{
    drawfx::Note("option", bits);
    return gOption;
}
// cRZString::Sprintf (0x1ad6f7 and ours) on both sides: the image's formatting reaches CRT state the harness has not
// initialised (its first use allocates). The format and the text are noted.
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[256];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = "sprintf";
        c.text = std::string(fmt) + " -> " + text;
        drawfx::gLog.push_back(std::move(c));
    }
    self->mString = text;
    return self;
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameFree(void *p) { ::operator delete(p); }

struct Stands {
    shape::StandIn load{0x3f5b80u, &cDesignModes::LoadFromObject, &StandLoad};
    shape::StandIn option{0xb39490u, &appinit::HasOptionBits, &StandOption};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameFree{0x82540fu, shape::CodeOf(&GameFree)};
    shape::StandIn sprintf{0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
};

void Build(uint32_t seed, drawfx::Cells &cells)
{
    gw.lcg = seed * 2654435761u + 7;
    gw.globals.Reset<kGlobals>(770);
    gw.weather.Reset<kWeather>(771);
    for (unsigned s : {25u, 27u, 35u}) gw.weather.On(s, &WeatherKind);
    gw.weather.On(17, &Weather17);
    gw.weather.On(29, &Weather29);
    gw.weather.On(31, &Weather31);
    gScript = Script::kPlain;
    gw.effects.Reset<kEffects>(772);
    gw.common.Reset<kCommon>(773);
    gw.object.Reset<kObject>(774);
    gw.object.On(124, &ModelName);
    gw.object.On(120, &ObjectModel);
    gw.object.On(113, &ApplyByte);
    gw.object.On(78, &SwapModel);
    gw.object.On(79, &SnowTexture);
    gw.object.On(80, &SeasonTexture);
    gNameCalls = 2;
    gw.system.Reset<kSystem>(775);
    gw.system.On(22, &HasModel);
    gw.materials.Reset<kMaterials>(776);
    gw.materials.On(32, &IsAvailable);
    gw.service.Reset<kService>(777);
    gw.service.On(5, &ServiceQuery);
    gw.holder.Reset<kHolder>(778);
    cells.Set(kMaterialsCell, &gw.materials);
    cells.Set(kServiceCell, 0u); // set by the material steps that empty the material cache
    cells.Set(kGlobalsCell, &gw.globals);
    cells.Set(kEffectsCell, &gw.effects);
    cells.Set(kCommonCell, &gw.common);
    cells.Set(kSystemCell, &gw.system);
}

void NoteFakes()
{
    difftest::NotCounted bookkeeping;
    drawfx::Note("fake refs", {uint32_t(gw.globals.refs), uint32_t(gw.weather.refs), uint32_t(gw.effects.refs),
                               uint32_t(gw.common.refs), uint32_t(gw.object.refs), uint32_t(gw.system.refs),
                               uint32_t(gw.materials.refs), uint32_t(gw.service.refs), uint32_t(gw.holder.refs)});
    drawfx::Note("cells", {drawfx::Ptr(*GameAddress<void *>(kGlobalsCell)), drawfx::Ptr(*GameAddress<void *>(kEffectsCell)),
                           drawfx::Ptr(*GameAddress<void *>(kCommonCell)), drawfx::Ptr(*GameAddress<void *>(kSystemCell)),
                           drawfx::Ptr(*GameAddress<void *>(kMaterialsCell))});
}

// ---- the object ----

uint32_t W(const void *o, uint32_t at) { return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(o) + at); }
uint8_t *Face(void *o) { return static_cast<uint8_t *>(o) + 8; }
const uint8_t *At8(uint32_t p) { return reinterpret_cast<const uint8_t *>(uintptr_t(p)); }

// The object's words, then each node in list order (the node, its key's text and count, its flags), then the buckets.
void NoteObject(const void *o)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = "object";
    drawfx::Words(c.words, o, kSize / 4, "-u-uauaaauu");
    drawfx::gLog.push_back(std::move(c));
    const uint32_t head = W(o, 0x10);
    uint32_t node = W(At8(head), 0);
    for (uint32_t i = 0; i < W(o, 0x14) && node != head; ++i) {
        drawfx::Call n;
        n.note = "node";
        n.words.push_back(drawfx::Ptr(node));
        drawfx::Words(n.words, At8(node), 2, "a");
        const auto *key = reinterpret_cast<const cRZString *>(At8(node) + 8);
        n.text = key->mString;
        n.words.push_back(uint32_t(key->mString.size()));
        n.words.push_back(W(At8(node), 0x24));
        n.words.push_back(W(At8(node), 0x28));
        drawfx::gLog.push_back(std::move(n));
        node = W(At8(node), 0);
    }
    drawfx::Call b;
    b.note = "buckets";
    const uint32_t first = W(o, 0x18), last = W(o, 0x1c);
    if (first != 0 && last >= first && last - first <= 0x1000) drawfx::Words(b.words, At8(first), (last - first) / 4, "a");
    drawfx::gLog.push_back(std::move(b));
}

template <unsigned kSlot, class R, class... Args> R Virtual(void *self, Args... args)
{
    using F = R(__thiscall *)(void *, Args...);
    return (*reinterpret_cast<F *const *>(self))[kSlot](self, args...);
}
template <unsigned kSlot, class R = uint32_t, class... Args> R Slot8(void *o, Args... args)
{
    return Virtual<kSlot, R>(Face(o), args...);
}
template <unsigned kSlot, class R = uint32_t, class... Args> R Slot0(void *o, Args... args)
{
    return Virtual<kSlot, R>(o, args...);
}

void QueryInterface(void *o, std::mt19937 &rng)
{
    static const uint32_t kIids[] = {1u, cISeasonManager::kIid, cSeasonManager::kClassId, 0x49d02f0bu, 0u};
    const uint32_t iid = kIids[rng() % std::size(kIids)];
    void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
    void **const where = rng() % 6 == 0 ? nullptr : &out;
    const bool viaFace = rng() % 2 != 0;
    const bool found = (viaFace ? Slot8<0, uint8_t>(o, iid, where) : Slot0<0, uint8_t>(o, iid, where)) != 0;
    drawfx::Note("query", {iid, uint32_t(viaFace), uint32_t(found), found && where ? drawfx::Ptr(out) : drawfx::P(out), W(o, 4)});
    Hit(where == nullptr ? kQueryNull : iid == cISeasonManager::kIid ? kQueryFound : kQueryOther);
    if (found) Slot0<2>(o);
}

// The cells and fakes UpdateSeasonEffects and the effects reset read, drawn.
void DrawEffects(std::mt19937 &rng)
{
    *GameAddress<void *>(kEffectsCell) = rng() % 4 ? static_cast<void *>(&gw.effects) : nullptr;
    gw.common.Returns(4, rng() % 2 ? static_cast<void *>(&gw.effects) : nullptr);
}

// The table key SelectSeasonVariant and SelectSwx00Variant make of a name: its first "SWX" (any case) and the four
// characters after it erased.
std::string KeyOf(const std::string &text)
{
    nGZLog::LogString k(text.c_str());
    const int32_t at = k.Find("SWX", 0, false);
    if (at >= 0) k.AsInterface()->Erase(static_cast<uint32_t>(at), 5);
    return k.mString;
}

bool gApplyTest;    // SG_SeasonManagerApply: the steps are Add, Apply, slot 6 and Select
bool gMaterialTest; // SG_SeasonManagerMaterial: the steps are Add (material keys), Shutdown and slot 8
difftest::AllocationCounter *gHeap; // the life's counter (each slot 8 call's balance is read from it)

struct Run {
    difftest::Context &ctx;
    bool original;
    void *o;

    void Add(std::mt19937 &rng)
    {
        nGZLog::LogString key(gMaterialTest ? kMaterialKeys[rng() % std::size(kMaterialKeys)]
                                            : kNames[rng() % std::size(kNames)]);
        const uint32_t before = W(o, 0x14);
        SeasonFlags *flags;
        if (original)
            flags = ctx.Original<SeasonFlags *(__thiscall *)(void *, const cRZString *)>(0x335b40)(static_cast<uint8_t *>(o) + 0xc, &key);
        else
            flags = &static_cast<cSeasonManager *>(o)->mVariants[key];
        Hit(W(o, 0x14) != before ? kAddNew : kAddFound);
        drawfx::Note("added", {drawfx::Ptr(flags), uint32_t(flags->on), uint32_t(flags->known)});
        const uint32_t r = rng();
        flags->on = uint16_t(r), flags->known = uint16_t(r >> 16);
    }

    void Update(std::mt19937 &rng)
    {
        const uint32_t r = rng();
        gOption = (r & 0xffffff00u) | (r % 5 == 0 ? 0u : (r >> 8) % 255 + 1);
        void *const globals = rng() % 8 ? static_cast<void *>(&gw.globals) : nullptr;
        *GameAddress<void *>(kGlobalsCell) = globals;
        const bool weather = rng() % 8 != 0;
        gw.globals.Returns(33, weather ? static_cast<void *>(&gw.weather) : nullptr);
        DrawEffects(rng);
        const bool effects = *GameAddress<void *>(kEffectsCell) != nullptr;
        const bool filled = !effects && gw.common.ret[4] != 0;
        Slot8<9, void>(o);
        Hit((gOption & 0xff) == 0 ? kUpdateOff
            : globals == nullptr  ? kUpdateNoGlobals
            : !weather            ? kUpdateNoWeather
            : filled              ? kUpdateFilled
            : !effects            ? kUpdateNoEffects
                                  : kUpdateFull);
    }

    void ApplyStep(std::mt19937 &rng)
    {
        const unsigned what = rng() % 16;
        if (what < 3) {
            const unsigned n = 1 + rng() % 4;
            for (unsigned i = 0; i < n && W(o, 0x14) < kMaxEntries; ++i) Add(rng);
        } else if (what < 13) {
            Apply(rng);
        } else if (what == 13) {
            // Slot 6 with its own slot 5 (ours on our side): drawn model names, the weather given.
            gScript = Script::kSnow;
            Hit(kApViaObject);
            drawfx::Note("applied", Slot8<6, uint8_t>(o, static_cast<void *>(&gw.object), static_cast<void *>(&gw.weather)));
            gScript = Script::kPlain;
        } else if (what == 14) {
            Select(rng);
        } else {
            Swx00(rng);
        }
    }

    // SelectSwx00Variant 0x336fc0 called directly (thiscall on the manager), since ApplySeason reads `out` only on a
    // true answer: a name as Apply's, `out` a noting string holding a drawn name. The answer and out's text are noted
    // (the table after the step).
    void Swx00(std::mt19937 &rng)
    {
        static const char *const kTags[] = {"SWX01", "SWX00", "swx05", "SWX"};
        std::string text = kNames[rng() % std::size(kNames)];
        if (rng() % 2) text.insert(rng() % (text.size() + 1), kTags[rng() % std::size(kTags)]);
        NotingString name(text.c_str());
        NotingString out(kNames[rng() % std::size(kNames)]);
        SeasonFlags before{0, 0};
        {
            difftest::NotCounted bookkeeping;
            gModelAnswers.clear();
            before = FindFlags(KeyOf(text));
        }
        gScript = Script::kSnow;
        uint8_t result;
        if (original)
            result = ctx.Original<uint8_t(__thiscall *)(void *, cIGZString *, cIGZString *)>(0x336fc0)(o, name.I(), out.I());
        else
            result = static_cast<cSeasonManager *>(o)->SelectSwx00Variant(name.I(), out.I());
        gScript = Script::kPlain;
        {
            difftest::NotCounted bookkeeping;
            drawfx::Call c;
            c.note = "swx00";
            c.words = {uint32_t(result), uint32_t(out.s.mString.size()), uint32_t(gModelAnswers.size())};
            c.text = out.s.mString;
            drawfx::gLog.push_back(std::move(c));
            if ((before.known & 0x40) == 0) Hit(result != 0 ? kSwxDirectFound : kSwxDirectErased);
        }
    }

    // ApplySeason (+8 slot 5): a name from the table's names (a season tag put in now and then, empty a tenth of the
    // time) on a noting string; the object the fake (null a twelfth of the time); the weather as Select's. The object's
    // current model name is queued: the key, the key in capitals, the key with a season tag, or a drawn name; then the
    // name the design modes are bound for (empty a quarter of the time). The result is noted (the table after the step).
    void Apply(std::mt19937 &rng)
    {
        static const char *const kTags[] = {"SWX01", "SWX00", "SWX05", "swx02", "SWX", "SWX04"};
        static const char *const kBound[] = {"tree_oak_lod90", "TREE_lod50", "bush", "maple_lod90_x", "pine_a_b",
                                             "a fairly long model name past the small buffer_lod90",
                                             "tree_oakSWX01_lod90", "bushswx02", "pine_SWX01_a"};
        std::string text = rng() % 10 == 0 ? std::string() : std::string(kNames[rng() % std::size(kNames)]);
        if (!text.empty() && rng() % 2 != 0) text.insert(rng() % (text.size() + 1), kTags[rng() % std::size(kTags)]);
        NotingString name(text.c_str());
        void *const object = rng() % 12 == 0 ? nullptr : static_cast<void *>(&gw.object);
        *GameAddress<void *>(kGlobalsCell) = &gw.globals;
        const unsigned w = rng() % 10;
        void *const weather = w == 0 ? nullptr : static_cast<void *>(&gw.weather);
        gw.globals.Returns(33, w == 0 && rng() % 3 == 0 ? nullptr : static_cast<void *>(&gw.weather));
        const bool hasWeather = weather != nullptr || gw.globals.ret[33] != 0;
        gScript = rng() % 3 == 0 ? Script::kNarrow : Script::kSnow;
        const unsigned current = rng() % 6;
        const unsigned digit = rng() % 4;
        const bool unnamed = rng() % 4 == 0;
        const unsigned bound = rng() % std::size(kBound);
        const unsigned drawn = rng() % std::size(kNames);
        std::string key;
        SeasonFlags before{0, 0};
        {
            difftest::NotCounted bookkeeping;
            gWeatherAnswers.clear();
            gModelAnswers.clear();
            key = KeyOf(text);
            before = FindFlags(key);
            std::string upper = key;
            for (char &ch : upper) ch = static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - 32 : ch);
            gNameQueue[0] = current == 0   ? key
                            : current == 1 ? upper
                            : current == 2 ? key + "SWX0" + static_cast<char>('1' + digit)
                            : current == 3 ? key + "swx00"
                                           : std::string(kNames[drawn]);
            gNameQueue[1] = unnamed ? std::string() : std::string(kBound[bound]);
            gNameCalls = 0;
            gModelWord = 0xdead, gApplyByte = 0, gSwaps = 0, gSwapAnswer = 0, gSnowTextures = 0, gSeasonTextures = 0;
            gLoadedModes = 0;
        }
        const uint8_t result = Slot8<5, uint8_t>(o, object, name.I(), weather);
        gScript = Script::kPlain;
        drawfx::Note("apply season", {uint32_t(result), gNameCalls, gSwaps, gSnowTextures, gSeasonTextures});
        gNameCalls = 2;
        {
            difftest::NotCounted bookkeeping;
            const SeasonFlags after = FindFlags(key);
            if (object == nullptr) Hit(kApNoObject);
            else if (!hasWeather) Hit(kApNoWeather);
            else if (weather == nullptr) Hit(kApFromGlobals);
            const bool reached = object != nullptr && hasWeather;
            if (reached && gModelWord == 0) Hit(kApNoModel);
            if (reached && gModelWord != 0 && text.empty()) Hit(kApEmptyName);
            if (reached && gModelWord != 0 && !text.empty()) {
                Classify(before, (gApplyByte & 0xff) != 0);
                if (gSwaps == 0) Hit(kApSame);
                else Hit(kApChanged);
                if (gSwaps != 0) Hit(gLoadedModes == 0 ? kModesEmpty : unnamed ? kModesUnnamed : kModesBound);
                const bool known = (before.known & 0x40) != 0;
                const bool has = (after.on & 0x40) != 0;
                Hit(known ? ((before.on & 0x40) != 0 ? kSwxKnownOn : kSwxKnownOff) : has ? kSwxFound : kSwxMissing);
                if (gSnowTextures != 0) Hit(kSnowTexture);
                if (gSeasonTextures != 0) Hit(kSeasonTexture);
                if (has && gSnowTextures == 0 && gSeasonTextures == 0) Hit(kSwappedSkip);
            }
        }
    }

    void Step(std::mt19937 &rng)
    {
        if (gMaterialTest) MaterialStep(rng);
        else if (gApplyTest) ApplyStep(rng);
        else LifeStep(rng);
    }

    void MaterialStep(std::mt19937 &rng)
    {
        const unsigned what = rng() % 16;
        if (what < 3) {
            const unsigned n = 1 + rng() % 4;
            for (unsigned i = 0; i < n && W(o, 0x14) < kMaxEntries; ++i) Add(rng);
        } else if (what == 3) {
            drawfx::Note("shutdown", Slot8<4, uint8_t>(o));
        } else {
            Material(rng);
        }
    }

    // SelectMaterialVariant (+8 slot 8): a material name on a noting string, `out` a noting string holding a drawn
    // name; the weather as Select's; the material manager in its cell, or (a quarter of the time) the cell empty and the
    // service's holder answering the manager or null. The result, out's text, the answers, the cache cell, the holder's
    // count and the call's heap balance are noted (the table after the step).
    void Material(std::mt19937 &rng)
    {
        const char *const text = kMaterialNames[rng() % std::size(kMaterialNames)];
        NotingString name(text);
        NotingString out(kNames[rng() % std::size(kNames)]);
        *GameAddress<void *>(kGlobalsCell) = &gw.globals;
        const unsigned w = rng() % 10;
        void *const weather = w == 0 ? nullptr : static_cast<void *>(&gw.weather);
        gw.globals.Returns(33, w == 0 && rng() % 3 == 0 ? nullptr : static_cast<void *>(&gw.weather));
        const bool globalsWeather = gw.globals.ret[33] != 0;
        gScript = rng() % 3 == 0 ? Script::kNarrow : Script::kSnow;
        const unsigned m = rng() % 8;
        const bool noManager = m == 0;
        *GameAddress<void *>(kMaterialsCell) = m < 2 ? nullptr : static_cast<void *>(&gw.materials);
        *GameAddress<void *>(kServiceCell) = m < 2 ? static_cast<void *>(&gw.service) : nullptr;
        gw.holder.Returns(5, noManager ? nullptr : static_cast<void *>(&gw.materials));
        SeasonFlags before{0, 0};
        bool valid = false, emptied = false;
        {
            difftest::NotCounted bookkeeping;
            gWeatherAnswers.clear();
            gMaterialAnswers.clear();
            MaterialNameLocal parts(text);
            valid = parts->IsValid();
            if (valid) {
                parts->StripLods();
                emptied = !parts->IsValid();
                StringLocal key([&](cRZString *raw) { parts->Join(raw); }, 0);
                before = FindFlags(key.s.mString);
            }
        }
        const long long blocks = gHeap->Blocks(), bytes = gHeap->Bytes();
        const uint8_t result = Slot8<8, uint8_t>(o, name.I(), out.I(), weather);
        const long long blocksAfter = gHeap->Blocks(), bytesAfter = gHeap->Bytes();
        gScript = Script::kPlain;
        {
            difftest::NotCounted bookkeeping;
            drawfx::Call c;
            c.note = "material";
            c.words = {uint32_t(result), uint32_t(out.s.mString.size()), uint32_t(gWeatherAnswers.size()),
                       uint32_t(gMaterialAnswers.size()), uint32_t(blocksAfter - blocks), uint32_t(bytesAfter - bytes),
                       drawfx::Ptr(*GameAddress<void *>(kMaterialsCell)), uint32_t(gw.holder.refs)};
            c.text = out.s.mString;
            drawfx::gLog.push_back(std::move(c));
            const bool hasWeather = weather != nullptr || globalsWeather;
            if (weather == nullptr) Hit(globalsWeather ? kMatFromGlobals : kMatNoWeather);
            if (hasWeather && !valid) Hit(kMatInvalid);
            if (hasWeather && valid) {
                if (emptied) Hit(kMatEmptyBase);
                const bool looked = ClassifyMaterial(before, noManager);
                if (looked && noManager) Hit(kMatNoManager);
                if (looked && m == 1) Hit(kMatViaService);
            }
        }
        *GameAddress<void *>(kServiceCell) = nullptr;
    }

    // Slot 8's path, from the flags before and the manager's answers in order (none without a manager); true when the
    // manager was asked (or would have been).
    static bool ClassifyMaterial(SeasonFlags f, bool noManager)
    {
        size_t a = 0, m = 0;
        bool looked = false;
        auto answer = [&]() { return a < gWeatherAnswers.size() ? gWeatherAnswers[a++].second : 0xdeadu; };
        auto available = [&]() {
            looked = true;
            return !noManager && m < gMaterialAnswers.size() && gMaterialAnswers[m++];
        };
        auto snow = [&](uint16_t bit, Path off, Path on, Path found, Path missing) {
            const bool known = (f.known & bit) != 0;
            const bool exists = known ? (f.on & bit) != 0 : available();
            Hit(known ? (exists ? on : off) : (exists ? found : missing));
            f.known = uint16_t(f.known | bit);
            f.on = uint16_t(exists ? f.on | bit : f.on & ~bit);
            return exists;
        };
        const uint32_t season = answer();
        bool chosen = false;
        if (season == 3 && answer() == 1 && answer() != 0) {
            if (answer() == 2) chosen = snow(0x20, kMatSnow20Off, kMatSnow20On, kMatSnow20Found, kMatSnow20Missing);
            if (!chosen) chosen = snow(0x10, kMatSnow10Off, kMatSnow10On, kMatSnow10Found, kMatSnow10Missing);
        }
        const uint16_t bit = uint16_t(1u << (season & 0x1f));
        if (!chosen) {
            if (bit == 0) {
                Hit(kMatSeasonHigh);
                looked = true;
            } else {
                Hit((f.known & bit) == 0 ? (available() ? kMatSeasonFound : kMatSeasonMissing)
                    : (f.on & bit) != 0  ? kMatSeasonKnownOn
                                         : kMatSeasonKnownOff);
            }
        }
        return looked;
    }

    void LifeStep(std::mt19937 &rng)
    {
        const unsigned what = rng() % 24;
        if (what < 6) {
            const unsigned n = 1 + rng() % 4;
            for (unsigned i = 0; i < n && W(o, 0x14) < kMaxEntries; ++i) Add(rng);
        } else if (what < 8) {
            Hit(W(o, 0x14) == 0 ? kShutdownEmpty : kShutdownFull);
            drawfx::Note("shutdown", Slot8<4, uint8_t>(o));
        } else if (what == 8) {
            drawfx::Note("init", Slot8<3, uint8_t>(o));
        } else if (what < 11) {
            const bool withObject = rng() % 4 != 0;
            void *const weather = rng() % 2 ? static_cast<void *>(&gw.weather) : nullptr;
            Hit(withObject ? kApplyObject : kApplyNoObject);
            drawfx::Note("applied", Slot8<6, uint8_t>(o, withObject ? static_cast<void *>(&gw.object) : nullptr, weather));
        } else if (what < 15) {
            Update(rng);
        } else if (what == 15) {
            DrawEffects(rng);
            const bool effects = *GameAddress<void *>(kEffectsCell) != nullptr || gw.common.ret[4] != 0;
            Hit(effects ? kClearEffects : kClearNoEffects);
            if (original) ctx.Original<void(__cdecl *)()>(0x336200)();
            else cSeasonManager::ClearSeasonEffects();
        } else if (what < 19) {
            QueryInterface(o, rng);
        } else if (what == 19) {
            drawfx::Note("addref, release, count", {Slot0<1>(o), Slot0<2>(o), Slot0<5>(o)});
        } else {
            Select(rng);
        }
    }

    // A table entry's flags by its key's text (absent: zero, as operator[] makes it).
    SeasonFlags FindFlags(const std::string &text) const
    {
        SeasonFlags found{0, 0};
        const uint32_t head = W(o, 0x10);
        uint32_t node = W(At8(head), 0);
        for (uint32_t i = 0; i < W(o, 0x14) && node != head; ++i) {
            if (reinterpret_cast<const cRZString *>(At8(node) + 8)->mString == text)
                found = *reinterpret_cast<const SeasonFlags *>(At8(node) + 0x28);
            node = W(At8(node), 0);
        }
        return found;
    }

    // SelectSeasonVariant (+8 slot 7): a base name from the table's names, now and then with a season tag put in at a
    // drawn place; the variant a string holding a drawn name; the weather the fake, or null (the globals' then: the
    // fake or null); the apply byte zero or not with junk above it. The result and the variant's text are noted (the
    // table after the step).
    void Select(std::mt19937 &rng)
    {
        static const char *const kTags[] = {"SWX01", "SWX02", "SWX03", "SWX04", "SWX05", "SWX06",
                                            "swx05", "SWX",   "SWX0",  "Swx1",  "sWx03xx"};
        std::string text = kNames[rng() % std::size(kNames)];
        if (rng() % 2) text.insert(rng() % (text.size() + 1), kTags[rng() % std::size(kTags)]);
        NotingString base(text.c_str());
        NotingString variant(kNames[rng() % std::size(kNames)]);
        *GameAddress<void *>(kGlobalsCell) = &gw.globals;
        const unsigned w = rng() % 10;
        void *const weather = w == 0 ? nullptr : static_cast<void *>(&gw.weather);
        gw.globals.Returns(33, w == 0 && rng() % 3 == 0 ? nullptr : static_cast<void *>(&gw.weather));
        const bool globalsWeather = gw.globals.ret[33] != 0;
        gScript = rng() % 3 == 0 ? Script::kNarrow : Script::kSnow;
        const uint32_t r = rng();
        const uint32_t apply = (r & 0xffffff00u) | (r % 5 == 0 ? 0u : (r >> 8) % 255 + 1);
        std::string key;
        SeasonFlags before{0, 0};
        {
            difftest::NotCounted bookkeeping;
            gWeatherAnswers.clear();
            gModelAnswers.clear();
            key = KeyOf(text);
            before = FindFlags(key);
            if (key != text) Hit(kSelectTagErased);
            if (nGZLog::LogString(key.c_str()).Find("lod90", 0, false) >= 0) Hit(kSelectLod);
        }
        const uint8_t result = Slot8<7, uint8_t>(o, base.I(), variant.I(), weather, apply);
        gScript = Script::kPlain;
        {
            difftest::NotCounted bookkeeping;
            drawfx::Call c;
            c.note = "selected";
            c.words = {uint32_t(result), uint32_t(variant.s.mString.size()), uint32_t(gWeatherAnswers.size()),
                       uint32_t(gModelAnswers.size())};
            c.text = variant.s.mString;
            drawfx::gLog.push_back(std::move(c));
            if (weather == nullptr) Hit(globalsWeather ? kSelectFromGlobals : kSelectNoWeather);
            if (weather != nullptr || globalsWeather) Classify(before, (apply & 0xff) != 0);
        }
        // The bit test through its hook's entry (slot 8, the image's, calls it there): drawn flags, a mask word of one
        // bit, none or several with junk above it.
        const SeasonFlags probe{uint16_t(rng()), uint16_t(rng())};
        const uint32_t m = rng();
        const uint32_t mask = (m & 0xffff0000u) | (m % 4 == 0 ? m & 0xffffu : m % 4 == 1 ? 0u : 1u << (m >> 4) % 16);
        int state;
        if (original) state = ctx.Original<int(__thiscall *)(const SeasonFlags *, uint32_t)>(0x336330)(&probe, mask);
        else state = reinterpret_cast<int(__fastcall *)(const SeasonFlags *, void *, uint32_t)>(&A::TestSeason)(&probe, nullptr, mask);
        drawfx::Note("bit test", {uint32_t(probe.on), uint32_t(probe.known), mask, uint32_t(state)});
    }

    // The path the call took, from the flags before and the fakes' answers in order.
    static void Classify(SeasonFlags f, bool apply)
    {
        size_t a = 0, m = 0;
        auto answer = [&]() { return a < gWeatherAnswers.size() ? gWeatherAnswers[a++].second : 0xdeadu; };
        auto model = [&]() { return m < gModelAnswers.size() && gModelAnswers[m++]; };
        // One snow try: true when it chose the variant.
        auto snow = [&](uint16_t bit, Path off, Path on, Path found, Path missing) {
            const bool known = (f.known & bit) != 0;
            const bool exists = known ? (f.on & bit) != 0 : model();
            Hit(known ? (exists ? on : off) : (exists ? found : missing));
            f.known = uint16_t(f.known | bit);
            f.on = uint16_t(exists ? f.on | bit : f.on & ~bit);
            return exists;
        };
        const uint32_t season = answer();
        bool chosen = false;
        if (apply && season == 3 && answer() == 1 && answer() != 0) {
            if (answer() == 2) chosen = snow(0x20, kSnow20Off, kSnow20On, kSnow20Found, kSnow20Missing);
            if (!chosen) chosen = snow(0x10, kSnow10Off, kSnow10On, kSnow10Found, kSnow10Missing);
        }
        const uint16_t bit = uint16_t(1u << (season & 0x1f));
        if (!chosen)
            Hit(bit == 0                 ? kSeasonHigh
                : (f.known & bit) == 0   ? (model() ? kSeasonFound : kSeasonMissing)
                : (f.on & bit) != 0      ? kSeasonKnownOn
                                         : kSeasonKnownOff);
    }
};

void RunLife(difftest::Context &ctx, uint32_t seed, bool original, std::mt19937 &rng)
{
    gCounting = original;
    difftest::AllocationCounter counter;
    gHeap = &counter;
    void *o;
    if (seed % 4 == 0) {
        void *const face = original ? ctx.Original<void *(__cdecl *)()>(0x3362c0)() : static_cast<void *>(A::Create());
        o = static_cast<uint8_t *>(face) - 8;
        Hit(kViaFactory);
    } else {
        o = ::operator new(kSize);
        for (uint32_t i = 0; i < kSize; ++i) static_cast<uint8_t *>(o)[i] = uint8_t(rng());
        void *made;
        if (original) made = ctx.Original<void *(__thiscall *)(void *)>(0x3358e0)(o);
        else made = A::Construct(static_cast<cSeasonManager *>(o), nullptr);
        drawfx::Note("constructed", uint32_t(made == o));
        Hit(kViaConstructor);
    }
    drawfx::Note("made", drawfx::Ptr(o));
    Run run{ctx, original, o};
    NoteObject(o);
    Slot0<1>(o);
    const unsigned steps = 4 + rng() % 40;
    for (unsigned i = 0; i < steps; ++i) {
        sgfx::MarkStep(ctx, "step");
        run.Step(rng);
        NoteObject(o);
    }
    // A full table for the destructor now and then.
    if (rng() % 3 == 0)
        for (unsigned i = 0; i < 12 && W(o, 0x14) < kMaxEntries; ++i) run.Add(rng);
    NoteObject(o);
    sgfx::MarkStep(ctx, "delete");
    if (rng() % 2) {
        Hit(kDeleteRelease);
        drawfx::Note("released", Slot0<2>(o));
    } else {
        Hit(kDeleteSlot3);
        void *const result = Slot0<3, void *>(o, 1u);
        drawfx::Note("deleted", uint32_t(result == o));
    }
    NoteFakes();
    counter.Stop();
    gHeap = nullptr;
    drawfx::Note("heap", {uint32_t(counter.Blocks()), uint32_t(counter.Bytes())});
}

} // namespace

// Verifies: the constructor 0x3358e0, the factory 0x3362c0, the destructor 0x335b20 and deleting destructor 0x335cc0,
// QueryInterface 0x3373b0, Shutdown 0x337400, ApplySeasonToObject 0x336130, UpdateSeasonEffects 0x337450, the
// effects reset 0x336200, SelectSeasonVariant 0x336ad0, the bit test 0x336330 and the tag inserts 0x337380 / 0x337290.
DIFF_TEST(SG_SeasonManagerLife, 0x337450)
{
    Stands stands;
    SetUpStrings(ctx);
    // Slot 5 stood in on both sides: the image's 0x335e50 and our body (the +8 face's slot 5).
    cSeasonManager probe;
    shape::StandIn apply{0x335e50u,
                         shape::VirtualMemberCode(&cISeasonManager::ApplySeason,
                                                  *reinterpret_cast<void *const *const *>(static_cast<cISeasonManager *>(&probe))),
                         &StandApply};
    gApplyTest = false;
    std::memset(gPaths, 0, sizeof gPaths);
    uint32_t current = 0;
    sgfx::CheckSides(
        ctx, "season manager", 3000,
        [&](uint32_t seed, drawfx::Cells &cells) {
            current = seed;
            Build(seed, cells);
        },
        [&](bool original, std::mt19937 &rng) {
            RunLife(ctx, current, original, rng);
            ++ctx.cases;
        });
    gCounting = false;
    for (unsigned p = 0; p < kApplyFirst; ++p)
        if (gPaths[p] < 40) ctx.Fail("path '%s' reached only %u times", kPathNames[p], gPaths[p]);
}

// SG_SeasonManagerApply: the same lives with ApplySeason's steps (src/sg/cSeasonManager.h; nothing stood in for slot 5).
// The object fake answers its model (zero now and then), the byte slot 7 gets, the model swap (a byte 0 / 1, junk above
// it) and two queued model names; LoadFromObject 0x3f5b80 is stood in on both sides (a drawn set of modes); the copy
// 0x335740, SetName 0x3f6440, RewriteForLod 0x3f5550 and the destructor 0x335a60 run as each side's (the image's on the
// original side). Each object call (the swap's name, the textures, each bound mode's material and subset) is noted in
// order, the name's reads and the strings handed to slot 7 by their noting vtable, then the object, the table and the
// heap as in the life test.
// Verifies: ApplySeason 0x335e50, the design modes' application 0x335ce0 and copy 0x335740, SelectSwx00Variant 0x336fc0.
DIFF_TEST(SG_SeasonManagerApply, 0x335e50)
{
    Stands stands;
    SetUpStrings(ctx);
    gApplyTest = true;
    std::memset(gPaths, 0, sizeof gPaths);
    uint32_t current = 0;
    sgfx::CheckSides(
        ctx, "season manager apply", 3000,
        [&](uint32_t seed, drawfx::Cells &cells) {
            current = seed;
            Build(seed, cells);
        },
        [&](bool original, std::mt19937 &rng) {
            RunLife(ctx, current, original, rng);
            ++ctx.cases;
        });
    gCounting = false;
    gApplyTest = false;
    for (unsigned p = kApplyFirst; p < kMaterialFirst; ++p)
        if (gPaths[p] < 40) ctx.Fail("path '%s' reached only %u times", kPathNames[p], gPaths[p]);
}

// SG_SeasonManagerMaterial: the same lives with slot 8's steps (SelectMaterialVariant 0x336360): table entries added
// under the keys slot 8 makes, Shutdown now and then, and slot 8 on material names (valid, invalid, with season tags,
// a base of only season tags) with the weather given or the globals', scripted seasons and snow, the material manager in its cell or
// fetched through the service (the manager or null). Each name read, each write to `out` (its slot 16), the manager's
// IsAvailable and its name, the season tag's Sprintf are noted in order; then the result, out's text, the call's heap
// balance, the cache cell and the holder's count, the object and the table as in the life test. The name parts'
// members (0x3ac2a0 .. 0x3ac900) run as each side's.
// Verifies: SelectMaterialVariant 0x336360.
DIFF_TEST(SG_SeasonManagerMaterial, 0x336360)
{
    Stands stands;
    SetUpStrings(ctx);
    gMaterialTest = true;
    std::memset(gPaths, 0, sizeof gPaths);
    uint32_t current = 0;
    sgfx::CheckSides(
        ctx, "season manager material", 3000,
        [&](uint32_t seed, drawfx::Cells &cells) {
            current = seed;
            Build(seed, cells);
        },
        [&](bool original, std::mt19937 &rng) {
            RunLife(ctx, current, original, rng);
            ++ctx.cases;
        });
    gCounting = false;
    gMaterialTest = false;
    for (unsigned p = kMaterialFirst; p < kPathCount; ++p)
        if (gPaths[p] < 40) ctx.Fail("path '%s' reached only %u times", kPathNames[p], gPaths[p]);
}
