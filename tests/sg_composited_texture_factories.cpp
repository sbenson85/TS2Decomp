// Differential tests for rows LT3b4 (lane 261115f) and LT3b5 (lane 261115g): the composited-texture factories and
// their helpers (src/sg/CompositedTextureFactories.h). Each original at its RVA against ours on recording fakes
// (tests/ts_services_fixture.h). BuildMaterialCompositeTextures 0xbad8f0 and BuildCompositeMaterialTextures 0xbab290
// have their own comments at their tests.
//
// BuildCompositeMaterialName 0xbaad60: real cRZStrings (the game's vtable) as names and suffixes; the out string's
// words, text, size and capacity and the call's block balance are compared.
// ResolveMaterialTextureNames 0xbacc80: the material (fake 1) answers FindProperty (slot 23) from a drawn table and
// GetResourceConst (slot 8) with the resource (fake 2), whose CopyKeyTo (slot 22) writes a drawn key into the caller's
// 16 bytes and answers either them or a key elsewhere. ResolveResourceName 0xae7340 is stood in on both sides (logs
// its four arguments, the text and the group).
// TextureImageExists 0xbae8c0: the framework (cell 0x10c9378, fake 0) hands out the resource manager (fake 3, counted);
// its TestForKey (slot 15) logs the key's four words and answers a scripted word (only al counts). ParseKey 0xae6e60
// is stood in on both sides (logs the out's words before, the text, the preset and the extension; writes scripted
// words, the group sometimes the fallback 0x1c0532fa).
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "shape.h"
#include "stack_out.h"
#include "ts_services_fixture.h"

#include "gz/GraphicServices.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/StringKeyParser.h"
#include "sg/CompositedTextureFactories.h"
#include "sg/cBumpMapCompositedTextureUpdateStrategy.h"
#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"
#include "sg/cTextureManager.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace comptexfac_test {

using namespace svcfx;

enum : uint32_t { evParse = 0x7d00, evResolve, evProperty, evText, evBalance };
enum : unsigned { fFramework = 0, fMaterial = 1, fResource = 2, fManager = 3 };
constexpr uint32_t kOutTag = 0x7b000000, kStringsTag = 0x7a000000;
constexpr uint32_t kFallbackGroup = 0x1c0532fa;

void LogText(const char *text)
{
    const size_t length = std::strlen(text);
    Ev(evText), Ev(uint32_t(length));
    for (size_t i = 0; i < length; ++i) Ev(uint8_t(text[i]));
}

// Texts of names, suffixes and property values: empty, short, exactly 15 (the in-place limit), long.
const char *const kTexts[] = {"",          "a",       "skin",           "body_top_00123", "hair_long_brown",
                              "upper_body_coat_winter_lod0", "#0x1c0532fa!x", "x@5",     "UPPER",
                              "face-01_overlay_with_a_name_past_thirty"};
constexpr unsigned kTextCount = sizeof(kTexts) / sizeof(kTexts[0]);

// A pool of real cRZStrings (the game's vtable), built once, outside every side's counters.
struct StringPool {
    cRZString strings[kTextCount];
    StringPool()
    {
        for (unsigned k = 0; k < kTextCount; ++k) {
            strings[k].mVTable = cRZString::VTable();
            ::new (&strings[k].mString) std::string(kTexts[k]);
            strings[k].mRefCount = 7;
        }
    }
    ~StringPool()
    {
        for (cRZString &s : strings) s.mString.~basic_string();
    }
    StringPool(const StringPool &) = delete;
    StringPool &operator=(const StringPool &) = delete;
};

void DumpString(Blob &b, const cRZString &s)
{
    b.push_back(vtpair::IsTable(s.mVTable, cRZString::kVTable));
    b.push_back(s.mRefCount);
    b.push_back(uint32_t(s.mString.size()));
    b.push_back(uint32_t(s.mString.capacity()));
    for (char c : s.mString) b.push_back(uint8_t(c));
}

uint32_t DrawIndex(std::mt19937 &gen)
{
    static const uint32_t kIndices[] = {0, 1, 9, 10, 99, 100, 0xfe, 0xff, 0x100, 0x7fffffff, 0x80000000, 0xffffffff};
    if (gen() % 4 == 0) return gen();
    return kIndices[gen() % (sizeof(kIndices) / sizeof(kIndices[0]))];
}

// ---- the ordered allocation log: every block the code allocates, in order, by size; every free by the number of
// the block freed (blocks from before the call by kOldBlock). Kept in a fixed array: nothing allocates in a callback.
constexpr uint32_t kAllocTag = 0xa110c000u, kFreeTag = 0xf4ee0000u, kResizeTag = 0x4e510000u, kOldBlock = 0xffffu;
constexpr unsigned kMaxHeapEvents = 4096;
struct HeapEvent {
    uint32_t tag, word;
    uintptr_t at;
};
HeapEvent gHeapLog[kMaxHeapEvents];
unsigned gHeapCount;
bool gHeapOverflow, gHeapOn;

void HeapRecord(uint32_t tag, uint32_t word, void *p)
{
    if (!gHeapOn) return;
    if (gHeapCount == kMaxHeapEvents) return void(gHeapOverflow = true);
    gHeapLog[gHeapCount++] = {tag, word, uintptr_t(p)};
}
// The number of the newest allocation at p (the log's own index among allocations), or kOldBlock.
uint32_t HeapBlockAt(void *p)
{
    for (unsigned k = gHeapCount; k-- > 0;)
        if (gHeapLog[k].tag == kAllocTag && gHeapLog[k].at == uintptr_t(p)) {
            uint32_t number = 0;
            for (unsigned j = 0; j < k; ++j) number += gHeapLog[j].tag == kAllocTag;
            return number;
        }
    return kOldBlock;
}
void HeapLogAllocated(void *p, size_t bytes)
{
    normwords::HeapAllocated(p, bytes);
    HeapRecord(kAllocTag, uint32_t(bytes), p);
}
void HeapLogResized(void *p, size_t bytes)
{
    normwords::HeapResized(p, bytes);
    if (gHeapOn) HeapRecord(kResizeTag | HeapBlockAt(p), uint32_t(bytes), p);
}
void HeapLogFreed(void *p)
{
    if (gHeapOn) HeapRecord(kFreeTag, HeapBlockAt(p), p);
    normwords::HeapFreed(p);
}
const difftest::HeapWatcher gHeapLogWatcher{&HeapLogAllocated, &HeapLogResized, &HeapLogFreed};

// After ResetAll: the log empty and watching; StopHeapLog ends it before the outcome is gathered.
void StartHeapLog()
{
    difftest::WatchHeap(&gHeapLogWatcher);
    gHeapCount = 0, gHeapOverflow = false, gHeapOn = true;
}
void StopHeapLog() { gHeapOn = false; }
void DumpHeapLog(Blob &b)
{
    b.push_back(0x4ea9106u);
    b.push_back(gHeapCount);
    b.push_back(gHeapOverflow);
    for (unsigned k = 0; k < gHeapCount; ++k) b.push_back(gHeapLog[k].tag), b.push_back(gHeapLog[k].word);
}

} // namespace comptexfac_test

using namespace comptexfac_test;

// SG_CompositeMaterialName (0xbaad60, __cdecl, hidden return (out, names, suffixes, indices)): 0-5 names from the pool,
// 0-6 suffixes (a quarter null) and 0-6 indices (below, at and above 0xff, and the sign bit), so each list runs out
// before, with or after the names. The out is raw memory filled with drawn bytes; compared: the returned pointer, the
// string's words and text, and the call's block balance.
DIFF_TEST(SG_CompositeMaterialName, 0xbaad60)
{
    using Fn = cRZString *(__cdecl *)(cRZString *, const std::vector<cIGZString *> *, const std::vector<cIGZString *> *,
                                     const std::vector<uint32_t> *);
    const auto original = ctx.Original<Fn>(0xbaad60);
    StringPool pool;
    alignas(4) static unsigned char outStore[sizeof(cRZString)];
    // Paths: no names; a name with an index under 0xff; one with an index at or above; a null suffix; a suffix; lists
    // shorter than the names.
    unsigned paths[6] = {};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbaad60);
        std::vector<cIGZString *> names, suffixes;
        std::vector<uint32_t> indices;
        const unsigned nameCount = gen() % 6, suffixCount = gen() % 7, indexCount = gen() % 7;
        for (unsigned i = 0; i < nameCount; ++i) names.push_back(pool.strings[gen() % kTextCount].AsInterface());
        for (unsigned i = 0; i < suffixCount; ++i)
            suffixes.push_back(gen() % 4 == 0 ? nullptr : pool.strings[gen() % kTextCount].AsInterface());
        for (unsigned i = 0; i < indexCount; ++i) indices.push_back(DrawIndex(gen));
        uint32_t fill[sizeof(cRZString) / 4];
        for (uint32_t &w : fill) w = gen();
        paths[0] += nameCount == 0;
        for (unsigned i = 0; i < nameCount && i < indexCount; ++i) paths[indices[i] < 0xff ? 1 : 2] += 1;
        for (unsigned i = 0; i < nameCount && i < suffixCount; ++i) paths[suffixes[i] ? 4 : 3] += 1;
        paths[5] += nameCount > suffixCount || nameCount > indexCount;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(outStore, fill, sizeof fill);
            auto *const out = reinterpret_cast<cRZString *>(outStore);
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter counter;
            cRZString *const result = side ? nTSSG::BuildCompositeMaterialName(out, &names, &suffixes, &indices)
                                           : original(out, &names, &suffixes, &indices);
            counter.Stop();
            Blob &b = outcome[side];
            b.push_back(result == out);
            b.push_back(uint32_t(counter.Blocks()));
            DumpString(b, *out);
            out->mString.~basic_string();
        }
        if (!Same(ctx, outcome[0], outcome[1], "composite name", seed)) return;
    }
    for (unsigned k = 0; k < 6; ++k)
        if (paths[k] < 20) ctx.Fail("path %u hit %u times", k, paths[k]);
}

namespace comptexfac_test {

// ---- ResolveMaterialTextureNames' world ----
struct MaterialWorld {
    uint8_t present[3];     // which of the three properties the material has
    uint8_t value[3];       // their texts (kTexts)
    uint32_t key[3][4];     // the key CopyKeyTo writes, per call
    uint8_t elsewhere[3];   // CopyKeyTo answers a key of its own instead of the caller's
    uint8_t resolved[3];    // ResolveResourceName's answer (al; it always says true in the game)
};
MaterialWorld gM;
unsigned gProperty, gCopy, gResolve;
uint32_t gOtherKey[4];

uint32_t FindProperty(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(a[0]);
    Ev(evProperty), LogText(name);
    const unsigned k = gProperty++ % 3;
    return gM.present[k] ? P(kTexts[gM.value[k]]) : 0;
}
uint32_t CopyKeyTo(Obj *, uint32_t *a)
{
    auto *const out = reinterpret_cast<uint32_t *>(a[0]);
    const unsigned k = gCopy++ % 3;
    if (gM.elsewhere[k]) {
        for (unsigned i = 0; i < 4; ++i) gOtherKey[i] = gM.key[k][i] ^ 0x5a5a0000u;
        return P(gOtherKey);
    }
    std::memcpy(out, gM.key[k], 16);
    difftest::FillOut(out, 16);
    return P(out);
}
bool __cdecl StandResolve(cIGZString *out, const char *text, uint32_t group, const char *groupName)
{
    Ev(evResolve), Ev(Norm(P(out))), LogText(text), Ev(group), Ev(Norm(P(groupName)));
    return gM.resolved[gResolve++ % 3] != 0;
}

} // namespace comptexfac_test

// SG_MaterialTextureNames (0xbacc80, __cdecl (material, base, specMask, normalMap)): each property present or not, its
// value from the pool; CopyKeyTo writes the caller's 16 bytes or answers a key of its own (the group is read through
// the answer). Compared: the event log (the property names asked, the key calls, the resolves with the out each went
// to and its group) and the fakes' counts.
DIFF_TEST(SG_MaterialTextureNames, 0xbacc80)
{
    using Fn = void(__cdecl *)(void *, cRZString *, cRZString *, cRZString *);
    const auto original = ctx.Original<Fn>(0xbacc80);
    shape::StandIn resolve{0xae7340, &nGZSceneGraph::ResolveResourceName, &StandResolve};
    static cRZString outs[3];
    gEv.reserve(1 << 14);
    unsigned paths[3] = {};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbacc80);
        MaterialWorld w;
        for (unsigned k = 0; k < 3; ++k) {
            w.present[k] = gen() % 3 != 0;
            w.value[k] = uint8_t(gen() % kTextCount);
            for (uint32_t &word : w.key[k]) word = gen();
            if (gen() % 4 == 0) w.key[k][1] = kFallbackGroup;
            w.elsewhere[k] = gen() % 4 == 0;
            w.resolved[k] = gen() % 2;
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            gM = w;
            gProperty = gCopy = gResolve = 0;
            AddRange(outs, sizeof outs, kOutTag);
            F(fMaterial).Set(23, "x", 0, &FindProperty);
            F(fMaterial).Set(8, "", &F(fResource));
            F(fResource).Set(22, "p", 0, &CopyKeyTo);
            ctx.Mark(side ? "ours" : "original");
            if (side)
                nTSSG::ResolveMaterialTextureNames(reinterpret_cast<nGZSceneGraph::cIMaterialDefinition *>(&F(fMaterial)),
                                                   &outs[0], &outs[1], &outs[2]);
            else
                original(&F(fMaterial), &outs[0], &outs[1], &outs[2]);
            outcome[side] = gEv;
            CaptureFakes(outcome[side]);
        }
        for (unsigned k = 0; k < 3; ++k) paths[0] += w.present[k], paths[1] += !w.present[k], paths[2] += w.elsewhere[k] && w.present[k];
        if (!Same(ctx, outcome[0], outcome[1], "texture names", seed)) return;
    }
    for (unsigned k = 0; k < 3; ++k)
        if (paths[k] < 20) ctx.Fail("path %u hit %u times", k, paths[k]);
}

namespace comptexfac_test {

// ---- TextureImageExists' world ----
constexpr unsigned kScript = 4;
struct ImageWorld {
    uint32_t parseId;        // the group ParseKey writes
    uint32_t parseWords[3];
    uint8_t parseResult;
    uint32_t answers[kScript]; // TestForKey's words (only al counts)
};
ImageWorld gI;
unsigned gTests;

uint32_t Query(Obj *, uint32_t *a)
{
    *reinterpret_cast<void **>(a[2]) = &F(fManager);
    ++F(fManager).refs;
    return 1;
}
uint32_t TestForKey(Obj *, uint32_t *a)
{
    const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
    for (unsigned k = 0; k < 4; ++k) Ev(key[k]);
    return gI.answers[gTests++ % kScript];
}
bool __cdecl StandParse(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    Ev(evParse), Ev(Norm(P(out)));
    Ev(out->value), Ev(out->id), Ev(out->hash24), Ev(out->crc32);
    LogText(key);
    Ev(preset), Ev(Norm(P(ext)));
    out->value = gI.parseWords[0];
    out->id = gI.parseId;
    out->hash24 = gI.parseWords[1];
    out->crc32 = gI.parseWords[2];
    return gI.parseResult != 0;
}

} // namespace comptexfac_test

// SG_TextureImageExists (0xbae8c0, __cdecl (name), al): a name from the pool (with "_txtr" past 15 characters or not);
// ParseKey's group drawn as the fallback group or another, TestForKey's answers with junk above al. Compared: the
// result's al, the event log (the parse, the service request, each key tested, the manager's release), the fakes'
// counts and the call's block balance.
// ORIGINAL-BUG (0xbae99c): the manager is used unchecked, so every world hands one out.
DIFF_TEST(SG_TextureImageExists, 0xbae8c0)
{
    using Fn = uint8_t(__cdecl *)(const char *);
    const auto original = ctx.Original<Fn>(0xbae8c0);
    Globals globals;
    globals.Set(0x10c9378, &F(fFramework));
    shape::StandIn parse{0xae6e60, &StringKeyParser::ParseKey, &StandParse};
    gEv.reserve(1 << 14);
    // Paths: found at once; the fallback retry; failing in the fallback group already.
    unsigned paths[3] = {};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbae8c0);
        ImageWorld w;
        w.parseId = gen() % 3 == 0 ? kFallbackGroup : (gen() % 2 ? gen() : kFallbackGroup + 1);
        for (uint32_t &word : w.parseWords) word = gen();
        w.parseResult = gen() % 2;
        for (uint32_t &a : w.answers) a = (gen() & 0xffffff00u) | (gen() % 2 ? 1u + gen() % 0xff : 0u);
        const char *const name = kTexts[gen() % kTextCount];
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            gI = w;
            gTests = 0;
            F(fFramework).Set(5, "ddp", 0, &Query);
            F(fManager).Set(15, "p", 0, &TestForKey);
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter counter;
            const uint8_t result = side ?nTSSG::TextureImageExists(name) : original(name);
            counter.Stop();
            outcome[side] = gEv;
            outcome[side].push_back(evBalance);
            outcome[side].push_back(uint32_t(counter.Blocks()));
            outcome[side].push_back(result);
            outcome[side].push_back(gTests);
            CaptureFakes(outcome[side]);
            if (side == 1) {
                const bool first = (w.answers[0] & 0xff) != 0;
                paths[0] += first;
                paths[1] += !first && w.parseId != kFallbackGroup;
                paths[2] += !first && w.parseId == kFallbackGroup;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "image exists", seed)) return;
    }
    for (unsigned k = 0; k < 3; ++k)
        if (paths[k] < 20) ctx.Fail("path %u hit %u times", k, paths[k]);
}

namespace comptexfac_test {

// ---- BuildMaterialCompositeTextures' world ----
enum : uint32_t { evExists = 0x7d10, evStrategy, evName, evInfo, evHas };
enum : unsigned { fMatMgr = 4, fCom = 5, fTexA = 6, fTexB = 7, fTexMgr = 8 };

// The property names the game's cells point at (the test points them at its own texts).
const char kCountName[] = "numTexturesToComposite", kBaseName[] = "compositeBaseTextureName",
           kBumpName[] = "compositeBumpTextureName", kFormatName[] = "diffuseCompositeTextureFormat",
           kAlphaName[] = "outputDiffuseCompositeTextureAlpha";
const char *const kCountTexts[] = {"0", "1", "2", "3", "4", "-1", "abc", "2x"};
const char *const kFormats[] = {"RGBA", "rgba", "DXT1", "RGB"};
const char *const kAmounts[] = {"0", "1", "128", "255", "256", "-5", "999", "abc", "77"};
const char *const kTypes[] = {"SimSkin", "simSKIN", "Standard", "SimSkinX"};
constexpr unsigned kLayers = 5;

struct CompositeWorld {
    uint32_t salt;                      // the hash salt of the scripted answers (Has, TextureImageExists)
    uint8_t noMaterial, type;           // type: kTypes index, 4 = none
    int32_t index;                      // the material handle's index
    uint8_t base, bump, count, format, alpha; // property values (0xff: absent)
    uint8_t layerTexture[kLayers], layerMask[kLayers], layerAmount[kLayers], layerBump[kLayers];
    uint32_t key[4];                    // the resource key CopyKeyTo writes
    uint32_t textureIds[6];             // FindOrLoad / Add answers
};
CompositeWorld gC;
unsigned gIds, gClassObjects;
const void *gOurDiffuseVTable, *gOurBumpVTable;
const char *gDefault;
unsigned gHits[8];
bool gCount;

uint32_t Hash(const char *text)
{
    uint32_t h = 2166136261u ^ gC.salt;
    for (const char *p = text; *p; ++p) h = (h ^ uint8_t(*p)) * 16777619u;
    return h ^ (h >> 15);
}

const char *Value(uint8_t k, const char *const *table, unsigned count) { return k == 0xff ? nullptr : table[k % count]; }

int LayerOf(const char *name, const char *prefix)
{
    const size_t n = std::strlen(prefix);
    if (std::strncmp(name, prefix, n) != 0 || name[n] < '0' || name[n] > '9') return -1;
    const int layer = std::atoi(name + n);
    return layer < int(kLayers) ? layer : -1;
}

uint32_t CompositeProperty(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(a[0]);
    Ev(evProperty), LogText(name);
    const char *value = nullptr;
    int layer;
    if (std::strcmp(name, kBaseName) == 0) value = Value(gC.base, kTexts, kTextCount);
    else if (std::strcmp(name, kBumpName) == 0) value = Value(gC.bump, kTexts, kTextCount);
    else if (std::strcmp(name, kCountName) == 0) value = Value(gC.count, kCountTexts, 8);
    else if (std::strcmp(name, kFormatName) == 0) value = Value(gC.format, kFormats, 4);
    else if (std::strcmp(name, kAlphaName) == 0) value = gC.alpha == 0xff ? nullptr : "1";
    else if ((layer = LayerOf(name, "baseMaskAmount")) >= 0) value = Value(gC.layerAmount[layer], kAmounts, 9);
    else if ((layer = LayerOf(name, "baseMask")) >= 0) value = Value(gC.layerMask[layer], kTexts, kTextCount);
    else if ((layer = LayerOf(name, "baseTexture")) >= 0) value = Value(gC.layerTexture[layer], kTexts, kTextCount);
    else if ((layer = LayerOf(name, "bumpTexture")) >= 0) value = Value(gC.layerBump[layer], kTexts, kTextCount);
    return P(value);
}
uint32_t MaterialType(Obj *, uint32_t *) { return gC.type < 4 ? P(kTypes[gC.type]) : 0; }
uint32_t CompositeCopyKey(Obj *, uint32_t *a)
{
    auto *const out = reinterpret_cast<uint32_t *>(a[0]);
    std::memcpy(out, gC.key, 16);
    // The game's CopyKeyTo writes the 16-byte key, no more (the original's frame keeps spills right after it).
    difftest::FillOut(out, 16, 16);
    return P(out);
}
uint32_t MaterialFindOrLoad(Obj *, uint32_t *a)
{
    Ev(evName), LogText(reinterpret_cast<const char *>(a[0]));
    return uint32_t(gC.index);
}
uint32_t MaterialGetInfo(Obj *, uint32_t *a)
{
    auto *const out = reinterpret_cast<uint32_t *>(a[0]);
    Ev(evInfo), Ev(a[1]);
    out[0] = 0x1234 + a[1];
    out[1] = gC.noMaterial ? 0 : P(&F(fMaterial));
    out[2] = 0;
    out[3] = 3;
    out[4] = 1;
    difftest::FillOut(out, 0x14);
    return P(out);
}
uint32_t TextureHas(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(a[0]);
    Ev(evHas), LogText(name);
    return Hash(name) % 5 < 2 ? 0x101u : 0x100u; // only al counts
}
uint32_t TextureFindOrLoad(Obj *, uint32_t *a)
{
    Ev(evName), LogText(reinterpret_cast<const char *>(a[0]));
    return gC.textureIds[gIds++ % 6];
}
uint32_t TextureAdd(Obj *, uint32_t *a)
{
    Ev(evName), LogText(reinterpret_cast<const char *>(a[1]));
    return gC.textureIds[gIds++ % 6];
}
uint32_t ClassObject(Obj *, uint32_t *a)
{
    Obj &texture = F(gClassObjects++ % 2 ? fTexB : fTexA);
    ++texture.refs;
    *reinterpret_cast<void **>(a[2]) = &texture;
    return 1;
}

void EvString(const cRZString &s)
{
    Ev(vtpair::IsTable(s.mVTable, cRZString::kVTable)), Ev(s.mRefCount);
    Ev(uint32_t(s.mString.size())), Ev(uint32_t(s.mString.capacity()));
    for (char c : s.mString) Ev(uint8_t(c));
}

// CreateClosest (slot 10): the strategy as it is at the call (kind by vtable, count, both name lists, the alphas, the
// post-process flag, the output format or the bump word).
uint32_t CreateClosest(Obj *, uint32_t *a)
{
    const auto *const s = reinterpret_cast<const uint8_t *>(a[0]);
    const void *const vt = *reinterpret_cast<const void *const *>(s);
    const uint32_t kind =
        (vt == GameAddress(0xe8bb58) || vt == gOurBumpVTable)      ? 2
        : (vt == GameAddress(0xe8baf0) || vt == gOurDiffuseVTable) ? 1
                                                                   : 3;
    Ev(evStrategy), Ev(kind), Ev(*reinterpret_cast<const uint32_t *>(s + 4));
    for (uint32_t off : {8u, 0x14u}) {
        const auto &names = *reinterpret_cast<const std::vector<cRZString> *>(s + off);
        Ev(uint32_t(names.size())), Ev(uint32_t(names.capacity()));
        for (const cRZString &name : names) EvString(name);
    }
    const auto &alphas = *reinterpret_cast<const std::vector<uint8_t> *>(s + 0x20);
    Ev(uint32_t(alphas.size())), Ev(uint32_t(alphas.capacity()));
    for (uint8_t alpha : alphas) Ev(alpha);
    Ev(s[0x50]);
    const uint32_t word = kind == 1 ? *reinterpret_cast<const uint32_t *>(s + 0x88)
                          : kind == 2 ? *reinterpret_cast<const uint32_t *>(s + 0x54) : 0;
    Ev(word);
    if (gCount) gHits[kind == 2 ? 3 : 2] += 1, gHits[6] += kind == 1 && word == 1;
    return 0;
}

bool __cdecl CompositeResolve(cIGZString *out, const char *text, uint32_t group, const char *groupName)
{
    Ev(evResolve), LogText(text), Ev(group), Ev(Norm(P(groupName)));
    std::string &s = reinterpret_cast<cRZString *>(out)->mString;
    s.assign(text);
    if (group & 1) s.append("_g");
    return true;
}
uint8_t __cdecl CompositeExists(const char *name)
{
    Ev(evExists), LogText(name);
    static const uint8_t kAnswers[] = {0, 0, 0, 1, 1, 1, 1, 1, 2, 0x80, 0x41, 0xff};
    const uint8_t answer = kAnswers[Hash(name) % sizeof(kAnswers)];
    if (gCount) {
        gHits[4] += gDefault && std::strcmp(name, gDefault) == 0;
        gHits[5] += answer != 0 && !(answer & 1);
    }
    return answer;
}

} // namespace comptexfac_test

// SG_MaterialCompositeTextures (0xbad8f0, __cdecl (materialName, defaultTexture), al): the material manager (0x10f8fcc,
// fake 4) hands a handle index and the info naming the material (fake 1) or none; its type drawn (SimSkin in either
// case, others, none). The material answers its properties from a drawn table (each present or not: the base and bump
// names, the layer count, the format, the alpha flag, and per layer texture, mask, mask amount and bump), its resource
// (fake 2) a drawn key. The texture manager (0x10f8f94, fake 8) answers Has by a salted hash of the name, FindOrLoad
// and Add with drawn ids; the director's COM (fake 5) hands out the procedural textures (fakes 6, 7), whose
// CreateClosest logs the strategy as it is then. ResolveResourceName 0xae7340 and TextureImageExists 0xbae8c0 are stood
// in (logged; the latter answers bytes by the hash, even ones too). Compared: al, the event log, the fakes' counts,
// the block balance and the ordered allocation log (sizes in order, frees by block number; lane 261115g: it sees the
// order of the layer pushes and the image's vector<cRZString> growth, which copies the elements).
// ORIGINAL-BUG (0xbae70d): the director's texture is used unchecked, so every world hands one out.
DIFF_TEST(SG_MaterialCompositeTextures, 0xbad8f0)
{
    using Fn = bool(__cdecl *)(const char *, const char *);
    const auto original = ctx.Original<Fn>(0xbad8f0);
    Globals globals;
    globals.Set(0x10f8fcc, &F(fMatMgr));
    globals.Set(0x10f8f94, &F(fTexMgr));
    globals.Set(0x107cbb8, kCountName);
    globals.Set(0x107cbbc, kBaseName);
    globals.Set(0x107cbc4, kBumpName);
    globals.Set(0x107cbc8, kFormatName);
    globals.Set(0x107cbcc, kAlphaName);
    gFrameworkIndex = fCom;
    shape::StandIn resolve{0xae7340, &nGZSceneGraph::ResolveResourceName, &CompositeResolve};
    shape::StandIn exists{0xbae8c0, &nTSSG::TextureImageExists, &CompositeExists};
    {
        auto *const p = new nTSSG::cDiffuseCompositedTextureUpdateStrategy();
        gOurDiffuseVTable = *reinterpret_cast<void **>(p);
        nTSSG::cBumpMapCompositedTextureUpdateStrategy bump;
        gOurBumpVTable = *reinterpret_cast<void **>(&bump);
        p->AddRef();
        p->Release();
    }
    gEv.reserve(1 << 18);
    std::memset(gHits, 0, sizeof gHits);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbad8f0);
        auto maybe = [&](unsigned absentIn, unsigned values) -> uint8_t {
            return gen() % absentIn == 0 ? uint8_t(0xff) : uint8_t(gen() % values);
        };
        CompositeWorld w;
        w.salt = gen();
        const bool nullName = gen() % 30 == 0;
        w.noMaterial = gen() % 30 == 0;
        w.type = gen() % 10 < 7 ? uint8_t(gen() % 2) : uint8_t(2 + gen() % 3);
        w.index = gen() % 8 == 0 ? -1 : int32_t(gen() % 50);
        w.base = maybe(8, kTextCount);
        w.bump = maybe(3, kTextCount);
        w.count = maybe(12, 8);
        w.format = maybe(2, 4);
        w.alpha = maybe(2, 1);
        for (unsigned k = 0; k < kLayers; ++k) {
            w.layerTexture[k] = maybe(4, kTextCount);
            w.layerMask[k] = maybe(2, kTextCount);
            w.layerAmount[k] = maybe(2, 9);
            w.layerBump[k] = maybe(3, kTextCount);
        }
        for (uint32_t &word : w.key) word = gen();
        for (uint32_t &id : w.textureIds) id = gen() % 8 == 0 ? 0xffffffffu : gen() % 1000;
        const char *const name = nullName ? nullptr : kTexts[gen() % kTextCount];
        const char *const fallback = kTexts[gen() % kTextCount];
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            gC = w;
            gIds = gClassObjects = 0;
            gDefault = fallback;
            gCount = side == 1;
            F(fMatMgr).Set(19, "x", 0, &MaterialFindOrLoad);
            F(fMatMgr).Set(20, "d");
            F(fMatMgr).Set(21, "d");
            F(fMatMgr).Set(33, "xd", 0, &MaterialGetInfo);
            F(fMaterial).Set(8, "", &F(fResource));
            F(fMaterial).Set(15, "d");
            F(fMaterial).Set(20, "", 0, &MaterialType);
            F(fMaterial).Set(23, "x", 0, &CompositeProperty);
            F(fResource).Set(22, "x", 0, &CompositeCopyKey);
            F(fTexMgr).Set(17, "x", 0, &TextureFindOrLoad);
            F(fTexMgr).Set(18, "d");
            F(fTexMgr).Set(19, "d");
            F(fTexMgr).Set(20, "pxd", 0, &TextureAdd);
            F(fTexMgr).Set(25, "x", 0, &TextureHas);
            F(fCom).Set(3, "ddx", 0, &ClassObject);
            F(fTexA).Set(10, "xdddddd", 0, &CreateClosest);
            F(fTexB).Set(10, "xdddddd", 0, &CreateClosest);
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter counter;
            StartHeapLog();
            const uint8_t result = side ? uint8_t(nTSSG::BuildMaterialCompositeTextures(name, fallback))
                                        : uint8_t(original(name, fallback));
            StopHeapLog();
            counter.Stop();
            outcome[side] = gEv;
            outcome[side].push_back(evBalance);
            outcome[side].push_back(uint32_t(counter.Blocks()));
            outcome[side].push_back(result);
            DumpHeapLog(outcome[side]);
            CaptureFakes(outcome[side]);
            if (side == 1) gHits[result != 0] += 1;
        }
        if (!Same(ctx, outcome[0], outcome[1], "composite textures", seed)) return;
    }
    // Paths: false; true; a diffuse texture; a bump texture; the default tried; an even answer; RGBA.
    for (unsigned k = 0; k < 7; ++k)
        if (gHits[k] < 20) ctx.Fail("path %u hit %u times", k, gHits[k]);
}

namespace comptexfac_test {

// ---- BuildCompositeMaterialTextures' world (lane 261115g) ----
enum : uint32_t { evMultiResolve = 0x7d20, evMultiLoaded, evMultiReload, evMultiProperty, evMultiMaterialName,
                  evMultiMaterialType, evMultiFormats, evOut, evMultiMaterials, evMultiTextures };
enum : unsigned { fMatA = 9, fCloneA = 13, fCloneB = 14, fTexture = 15, fTexC = 16, fFormats = 17, fFormat = 18 };
constexpr unsigned kMaterials = 4; // fakes fMatA .. fMatA + 3
constexpr unsigned kNoFake = 0xff;
const char kSpecName[] = "compositeSpecTextureName";

struct MultiWorld {
    uint8_t materialOf[kTextCount]; // per text: the material the manager knows it by (kMaterials or more: none)
    uint8_t cloneOf[kMaterials];    // the material's Clone: fCloneA, fCloneB or none (2)
    uint8_t textures[kMaterials][3]; // base / spec / normal map text the material resolves to (0xff: absent)
    uint8_t loaded;                 // IsLoaded's al
    uint32_t junk;                  // IsLoaded's bits above al
    uint32_t indexBase, added;      // FindOrLoad's index base, AddMaterial's answer
    uint8_t materialName;           // the clone's GetMaterialName text
    uint8_t textureGone;            // GetTexture answers none for ids with id % 3 == textureGone
};
MultiWorld gW;
unsigned gTextures, gClones;
bool gTally;
enum : unsigned { hExit, hShortcut, hExisting, hReload, hReleaseResource, hBuilt, hTemplate, hTemplateFallback,
                  hSpecAdded, hBumpAdded, hMask, hAmount, hCreate, hRgba, hHair, hSkipped, hCount };
unsigned gMulti[hCount];
bool gSawLoaded;

unsigned TextIndex(const char *text)
{
    for (unsigned k = 0; k < kTextCount; ++k)
        if (std::strcmp(kTexts[k], text) == 0) return k;
    return kTextCount;
}
int MaterialFake(const void *p)
{
    for (unsigned m = 0; m < kMaterials; ++m)
        if (p == &F(fMatA + m)) return int(m);
    return -1;
}
bool EndsWith(const char *text, const char *suffix)
{
    const size_t n = std::strlen(text), m = std::strlen(suffix);
    return n >= m && std::strcmp(text + n - m, suffix) == 0;
}

uint32_t MultiFindOrLoad(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(a[0]);
    Ev(evName), LogText(name);
    return gW.indexBase + TextIndex(name);
}
uint32_t MultiGetInfo(Obj *, uint32_t *a)
{
    auto *const out = reinterpret_cast<uint32_t *>(a[0]);
    Ev(evInfo), Ev(a[1]);
    const uint32_t k = a[1] - gW.indexBase;
    const unsigned m = k < kTextCount ? gW.materialOf[k] : kNoFake;
    out[0] = 0x1234 + a[1];
    out[1] = m < kMaterials ? P(&F(fMatA + m)) : 0;
    out[2] = 0;
    out[3] = 3;
    out[4] = 1;
    difftest::FillOut(out, 0x14);
    return P(out);
}
uint32_t MultiIsLoaded(Obj *, uint32_t *a)
{
    Ev(evMultiLoaded), LogText(reinterpret_cast<const char *>(a[0]));
    gSawLoaded = true;
    return (gW.junk & ~0xffu) | gW.loaded;
}
uint32_t MultiReload(Obj *, uint32_t *a)
{
    Ev(evMultiReload), LogText(reinterpret_cast<const char *>(a[0])), Ev(a[1]);
    if (gTally) ++gMulti[hReload];
    return 0;
}
uint32_t MultiAddMaterial(Obj *, uint32_t *)
{
    if (gTally) ++gMulti[hBuilt];
    return gW.added;
}
uint32_t MultiClone(Obj *self, uint32_t *)
{
    const int m = MaterialFake(self);
    const unsigned c = m < 0 ? 2 : gW.cloneOf[m];
    ++gClones;
    return c == 0 ? P(&F(fCloneA)) : c == 1 ? P(&F(fCloneB)) : 0;
}
uint32_t MultiSetName(Obj *, uint32_t *a)
{
    Ev(evMultiMaterialName), LogText(reinterpret_cast<const char *>(a[0]));
    return 0;
}
uint32_t MultiSetType(Obj *, uint32_t *a)
{
    Ev(evMultiMaterialType), LogText(reinterpret_cast<const char *>(a[0]));
    return 0;
}
uint32_t MultiSetProperty(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(a[0]);
    Ev(evMultiProperty), LogText(name), LogText(reinterpret_cast<const char *>(a[1]));
    if (gTally) {
        gMulti[hAmount] += std::strncmp(name, "baseMaskAmount", 14) == 0;
        gMulti[hMask] += std::strncmp(name, "baseMask", 8) == 0 && name[8] >= '0' && name[8] <= '9';
        gMulti[hHair] += std::strcmp(name, "simHairFlag") == 0;
    }
    return 0;
}
uint32_t MultiMaterialName(Obj *, uint32_t *) { return P(kTexts[gW.materialName]); }
uint32_t MultiGetTexture(Obj *, uint32_t *a) { return a[0] % 3 == gW.textureGone ? 0 : P(&F(fTexture)); }
uint32_t MultiReleaseResource(Obj *, uint32_t *)
{
    if (gTally) ++gMulti[hReleaseResource];
    return 0;
}
uint32_t MultiTextureAdd(Obj *self, uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(a[1]);
    if (gTally) gMulti[hSpecAdded] += EndsWith(name, "-spec"), gMulti[hBumpAdded] += EndsWith(name, "-bump");
    return TextureAdd(self, a);
}
uint32_t MultiClassObject(Obj *, uint32_t *a)
{
    static const unsigned kTextures[] = {fTexA, fTexB, unsigned(fTexC)};
    Obj &texture = F(kTextures[gTextures++ % 3]);
    ++texture.refs;
    *reinterpret_cast<void **>(a[2]) = &texture;
    return 1;
}
uint32_t MultiCreate(Obj *self, uint32_t *a)
{
    if (gTally) ++gMulti[hCreate];
    return CreateClosest(self, a);
}
uint32_t MultiCreateClosest(Obj *self, uint32_t *a)
{
    // The diffuse strategy drawn closest (RGBA) asks for 0x20 bits and 8 of alpha.
    if (gTally) gMulti[hRgba] += a[4] == 0x20 && a[5] == 8;
    return CreateClosest(self, a);
}
void *__cdecl MultiFormats()
{
    Ev(evMultiFormats);
    return &F(fFormats);
}
// The cached getters (both lazy: on a first call each asks the framework, so the order of the asks is observable).
void *__cdecl MultiMaterials()
{
    Ev(evMultiMaterials);
    return &F(fMatMgr);
}
void *__cdecl MultiTextures()
{
    Ev(evMultiTextures);
    return &F(fTexMgr);
}
void __cdecl MultiResolve(nGZSceneGraph::cIMaterialDefinition *material, cRZString *base, cRZString *spec,
                          cRZString *normal)
{
    Ev(evMultiResolve), Ev(Norm(P(material)));
    const int m = MaterialFake(material);
    if (m < 0) return;
    cRZString *const outs[3] = {base, spec, normal};
    for (unsigned k = 0; k < 3; ++k) {
        Ev(uint32_t(outs[k]->mString.size())); // what the caller handed in
        if (gW.textures[m][k] != 0xff) outs[k]->mString.assign(kTexts[gW.textures[m][k] % kTextCount]);
    }
}
uint8_t __cdecl MultiExists(const char *name)
{
    const uint8_t answer = CompositeExists(name);
    if (gTally) gMulti[hSkipped] += answer == 0;
    return answer;
}

} // namespace comptexfac_test

// SG_CompositeMaterialTextures (0xbab290, __cdecl (names, masks, indices, out, reloadExisting, forceComposite, hair,
// rgba, templateMaterial)): 0-5 names from the string pool (the first sometimes null or empty), a mask entry per name
// and sometimes one more (null, empty or a name), an index per name (below, at and above 0xff); the byte flags passed
// with junk above them (reloadExisting 0, 1 or another byte); the template null, empty or a name. The material manager
// (0x10f8fcc, fake 4) knows each text by a drawn material (fakes 9-12, or none); FindOrLoad answers a drawn base plus
// the text's place in the pool, IsLoaded a drawn al with junk above, AddMaterial a drawn id. Each material's Clone
// answers one of two clone fakes (13, 14) or none; the clones log their name, type, properties and texture ids and
// answer a drawn name. ResolveMaterialTextureNames 0xbacc80 is stood in (each material's drawn base / spec / normal
// map texts, each sometimes absent), as are TextureImageExists 0xbae8c0 (answers by a salted hash) and the pixel formats
// getter 0x18acd0 (fake 17, whose GetDXT answers fake 18), and the cached getters of the material manager 0xae8900 and
// the texture manager 0xae8750 (logged: lazy, so the order of their first asks is observable). The texture manager (0x10f8f94, fake 8) answers Has by the
// hash, FindOrLoad and Add with drawn ids, GetTexture fake 15 or none; the director's COM (fake 5) hands out procedural
// textures in turn (fakes 6, 7, 16), whose Create and CreateClosest log the strategy as it is at the call. Compared:
// the result, the event log, the out string, the fakes' counts, the block balance and the ordered allocation log.
// The first name's material always exists and clones (ORIGINAL-BUG 0xbab90b / 0xbab92a: neither is checked), the mask
// and index lists are as long as the names (0xbab75c / 0xbabf91 read them unchecked), and only the first name may be
// null (0xbab6f2 reads the others unchecked; the game's callers never hand a null one).
DIFF_TEST(SG_CompositeMaterialTextures, 0xbab290)
{
    using Fn = uint32_t(__cdecl *)(const std::vector<cIGZString *> *, const std::vector<cIGZString *> *,
                                   const std::vector<uint32_t> *, cIGZString *, uint32_t, uint32_t, uint32_t, uint32_t,
                                   const char *);
    const auto original = ctx.Original<Fn>(0xbab290);
    const auto ours = reinterpret_cast<Fn>(&nTSSG::BuildCompositeMaterialTextures);
    StringPool pool;
    Globals globals;
    globals.Set(0x10f8fcc, &F(fMatMgr));
    globals.Set(0x10f8f94, &F(fTexMgr));
    globals.Set(0x107cbb8, kCountName);
    globals.Set(0x107cbbc, kBaseName);
    globals.Set(0x107cbc0, kSpecName);
    globals.Set(0x107cbc4, kBumpName);
    globals.Set(0x107cbc8, kFormatName);
    globals.Set(0x107cbcc, kAlphaName);
    gFrameworkIndex = fCom;
    shape::StandIn resolve{0xbacc80, &nTSSG::ResolveMaterialTextureNames, &MultiResolve};
    shape::StandIn exists{0xbae8c0, &nTSSG::TextureImageExists, &MultiExists};
    shape::StandIn formats{0x18acd0, &nGZGraphic4::GetPixelFormatsManagerCached, &MultiFormats};
    shape::StandIn materialGetter{0xae8900, &GetCachedQueriedObject, &MultiMaterials};
    shape::StandIn textureGetter{0xae8750, &nGZSceneGraph::TextureManager, &MultiTextures};
    {
        auto *const p = new nTSSG::cDiffuseCompositedTextureUpdateStrategy();
        gOurDiffuseVTable = *reinterpret_cast<void **>(p);
        nTSSG::cBumpMapCompositedTextureUpdateStrategy bump;
        gOurBumpVTable = *reinterpret_cast<void **>(&bump);
        p->AddRef();
        p->Release();
    }
    gEv.reserve(1 << 18);
    gCount = false;
    gDefault = nullptr;
    std::memset(gMulti, 0, sizeof gMulti);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbab290);
        MultiWorld w;
        for (uint8_t &m : w.materialOf) m = gen() % 6 == 0 ? uint8_t(kNoFake) : uint8_t(gen() % kMaterials);
        for (uint8_t &c : w.cloneOf) c = uint8_t(gen() % 3);
        for (auto &t : w.textures)
            for (uint8_t &k : t) k = gen() % 3 == 0 ? uint8_t(0xff) : uint8_t(gen() % kTextCount);
        w.loaded = gen() % 4 == 0 ? uint8_t(1 + gen() % 255) : 0;
        w.junk = gen();
        w.indexBase = gen() % 4 == 0 ? 0xfffffff0u : gen() % 1000;
        w.added = gen();
        w.materialName = uint8_t(gen() % kTextCount);
        w.textureGone = uint8_t(gen() % 4);
        uint32_t textureIds[6];
        for (uint32_t &id : textureIds) id = gen() % 6 == 0 ? 0xffffffffu : gen() % 1000;
        const uint32_t salt = gen();

        const unsigned count = gen() % 12 == 0 ? 0 : 1 + gen() % 5;
        std::vector<cIGZString *> names, masks;
        std::vector<uint32_t> indices;
        for (unsigned i = 0; i < count; ++i) names.push_back(pool.strings[gen() % kTextCount].AsInterface());
        if (count) {
            const unsigned first = gen() % 30;
            if (first == 0) names[0] = nullptr;
            else if (first == 1) names[0] = pool.strings[0].AsInterface();
            else names[0] = pool.strings[1 + gen() % (kTextCount - 1)].AsInterface();
            if (names[0]) {
                // The first name's material exists and clones.
                const unsigned t = TextIndex(reinterpret_cast<cRZString *>(names[0])->mString.c_str());
                w.materialOf[t] = uint8_t(gen() % kMaterials);
                w.cloneOf[w.materialOf[t]] = uint8_t(gen() % 2);
            }
        }
        const unsigned maskCount = (count ? count : 1) + gen() % 2;
        for (unsigned i = 0; i < maskCount; ++i) {
            const unsigned k = gen() % 6;
            masks.push_back(k < 2 ? nullptr : pool.strings[k == 2 ? 0 : gen() % kTextCount].AsInterface());
        }
        for (unsigned i = 0; i < count + gen() % 2; ++i) indices.push_back(DrawIndex(gen));
        const unsigned reloadKind = gen() % 5;
        const uint32_t reload = (gen() & ~0xffu) | (reloadKind < 2 ? 1u : reloadKind < 4 ? 0u : 2u + gen() % 254);
        const uint32_t force = (gen() & ~0xffu) | (gen() % 3 == 0 ? 1u + gen() % 255 : 0u);
        const uint32_t hair = (gen() & ~0xffu) | (gen() % 3 == 0 ? 1u + gen() % 255 : 0u);
        const uint32_t rgba = (gen() & ~0xffu) | (gen() % 2 ? 1u + gen() % 255 : 0u);
        const unsigned templateKind = gen() % 4;
        const char *const templateName = templateKind == 0 ? nullptr : templateKind == 1 ? "" : kTexts[gen() % kTextCount];
        const unsigned outText = gen() % kTextCount;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            gW = w;
            std::memcpy(gC.textureIds, textureIds, sizeof textureIds);
            gC.salt = salt;
            gIds = gTextures = gClones = 0;
            gTally = side == 1;
            gSawLoaded = false;
            F(fMatMgr).Set(19, "x", 0, &MultiFindOrLoad);
            F(fMatMgr).Set(20, "d");
            F(fMatMgr).Set(21, "d");
            F(fMatMgr).Set(23, "pd", 0, &MultiAddMaterial);
            F(fMatMgr).Set(24, "xd", 0, &MultiReload);
            F(fMatMgr).Set(31, "x", 0, &MultiIsLoaded);
            F(fMatMgr).Set(33, "xd", 0, &MultiGetInfo);
            for (unsigned m = 0; m < kMaterials; ++m) F(fMatA + m).Set(7, "", 0, &MultiClone);
            for (unsigned c : {unsigned(fCloneA), unsigned(fCloneB)}) {
                F(c).Set(10, "x", 0, &MultiSetName);
                F(c).Set(12, "x", 0, &MultiSetType);
                F(c).Set(13, "xx", 0, &MultiSetProperty);
                F(c).Set(15, "d");
                F(c).Set(19, "", 0, &MultiMaterialName);
            }
            F(fTexMgr).Set(17, "x", 0, &TextureFindOrLoad);
            F(fTexMgr).Set(18, "d");
            F(fTexMgr).Set(19, "d");
            F(fTexMgr).Set(20, "pxd", 0, &MultiTextureAdd);
            F(fTexMgr).Set(23, "d", 0, &MultiGetTexture);
            F(fTexMgr).Set(25, "x", 0, &TextureHas);
            F(fTexture).Set(4, "", 0, &MultiReleaseResource);
            F(fCom).Set(3, "ddx", 0, &MultiClassObject);
            for (unsigned t : {unsigned(fTexA), unsigned(fTexB), unsigned(fTexC)}) {
                F(t).Set(9, "xdddpd", 0, &MultiCreate);
                F(t).Set(10, "xdddddd", 0, &MultiCreateClosest);
            }
            F(fFormats).Set(10, "d", &F(fFormat));
            cRZString out;
            out.mVTable = cRZString::VTable();
            ::new (&out.mString) std::string(kTexts[outText]);
            out.mRefCount = 3;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter counter;
            const Fn fn = side ? ours : original;
            StartHeapLog();
            const uint32_t result = fn(&names, &masks, &indices, out.AsInterface(), reload, force, hair, rgba, templateName);
            StopHeapLog();
            counter.Stop();
            outcome[side] = gEv;
            outcome[side].push_back(evBalance);
            outcome[side].push_back(uint32_t(counter.Blocks()));
            outcome[side].push_back(result);
            DumpHeapLog(outcome[side]);
            outcome[side].push_back(evOut);
            DumpString(outcome[side], out);
            outcome[side].push_back(gClones);
            CaptureFakes(outcome[side]);
            out.mString.~basic_string();
            if (side == 1) {
                gMulti[hExit] += count == 0 || !names[0] || !*reinterpret_cast<cRZString *>(names[0])->mString.c_str();
                const bool valid = count && names[0] && *reinterpret_cast<cRZString *>(names[0])->mString.c_str();
                gMulti[hShortcut] += valid && !gSawLoaded;
                gMulti[hExisting] += gSawLoaded && w.loaded;
                const bool built = gSawLoaded && !w.loaded;
                const bool templated = templateName && *templateName;
                if (built && templated) {
                    const unsigned m = w.materialOf[TextIndex(templateName)];
                    if (m < kMaterials) gMulti[w.cloneOf[m] < 2 ? hTemplate : hTemplateFallback] += 1;
                }
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "composite material", seed)) return;
    }
    static const char *const kPaths[] = {"exit", "shortcut", "existing", "reload", "release resource", "built",
                                         "template", "template fallback", "spec added", "bump added", "mask",
                                         "amount", "create", "rgba", "hair", "skipped"};
    for (unsigned k = 0; k < hCount; ++k)
        if (gMulti[k] < 20) ctx.Fail("path %s hit %u times", kPaths[k], gMulti[k]);
}
