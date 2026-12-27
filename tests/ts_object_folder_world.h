// The fake world of the cTSObjectFolder differential tests (tests/ts_object_folder.cpp, tests/ts_object_folder_load.cpp):
// the fakes and their answers, the stand-ins, the folder dump and the fixture (globals and patches). See
// tests/ts_object_folder.cpp for the design.
#pragma once

#include "rz/RZMessageServer.h"
#include "code_patch.h"
#include "difftest.h"
#include "rz/PathFileOps.h"
#include "game_allocator.h"
#include "shape.h"
#include "ts_persist_world.h"

#include "app/AppInit.h"
#include "app/ReportFinish.h"
#include "app/SpecialFolders.h"
#include "game/game.h"
#include "gz/cIGZPropertySet.h"
#include "misc/UtilitiesC.h"
#include "rz/DirectoryScan.h"
#include "rz/GeneralAllocator.h"
#include "rz/MiscHelpersB.h"
#include "rz/PathAttributes.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/ObjectSaveTypeTable.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSProductInfo.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace ik {

using Blob = std::vector<uint32_t>;
using shape::P;
difftest::Context *gCtx = nullptr;

uint32_t TextHash(const char *s)
{
    if (!s) return 0xdead0000u;
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h & 0x0fffffffu;
}
uint32_t TextHash(const std::string &s) { return TextHash(s.c_str()); }

constexpr uint32_t kObjd = 0x4f424a44, kObjf = 0x4f424a66, kGlob = 0x474c4f42, kTree = 0x54524545, kFern = 0x4e524546;

// ---- fakes ----

enum Kind {
    kObject, kData, kBehavior, kPart, kLink, kFramework, kScript, kDirFw, kSingletonC, kService, kSettings, kOptions, kCached,
    kCatalog, kPersist, kResource, kRecord, kInMsg, kSource, kOutMsg, kServer, kWStream, kRStream, kVersion, kSrcPkg, kNewPkg,
    kEdit, kSegment, kList, kTag, kDbRecord, kLanguage, kAttrMgr, kNamed, kKinds
};
struct SlotSpec {
    unsigned slot, words;
    int keyArg; // the argument that points at a 16-byte key (logged), -1 none
};
const std::vector<SlotSpec> kSpecs[kKinds] = {
    /* kObject */ {{1, 0, -1}, {2, 0, -1}, {4, 0, -1}, {5, 1, -1}, {8, 0, -1}, {11, 1, -1}, {18, 0, -1}, {19, 1, -1}, {20, 1, -1},
                   {21, 0, -1}, {23, 1, -1}, {28, 0, -1}, {31, 1, -1}, {37, 0, -1}, {38, 0, -1}, {40, 0, -1}, {41, 1, -1},
                   {42, 0, -1}, {43, 1, -1}, {45, 0, -1}, {55, 1, -1}, {57, 0, -1}, {58, 1, -1}, {62, 1, -1}, {63, 0, -1},
                   {66, 0, -1}, {67, 0, -1}, {68, 2, -1}, {70, 0, -1}, {73, 0, -1}, {74, 0, -1}, {75, 0, -1}, {76, 0, -1},
                   {77, 1, -1},
                   // the loaders (tests/ts_object_folder_load.cpp)
                   {6, 1, -1}, {10, 1, -1}, {25, 1, -1}, {49, 1, -1}, {53, 1, -1}, {64, 1, -1}, {71, 2, -1}, {72, 1, -1}},
    /* kData */ {{1, 0, -1}, {2, 0, -1}, {3, 1, -1}, {8, 0, -1}, {9, 0, -1}, {11, 2, -1}, {14, 1, -1}},
    /* kBehavior */ {{1, 0, -1}, {2, 0, -1}, {3, 5, -1}, {5, 0, -1}, {8, 2, -1}, {11, 0, -1}, {14, 0, -1}, {15, 0, -1}, {16, 0, -1},
                     {28, 0, -1}},
    /* kPart */ {{7, 0, -1}, {8, 1, -1}, {10, 0, -1}, {12, 1, -1}},
    /* kLink */ {{10, 0, -1}},
    /* kFramework */ {{1, 0, -1}, {2, 0, -1}, {5, 2, -1}, {7, 0, -1}, {8, 1, -1}, {10, 0, -1}, {11, 0, -1}, {12, 1, -1},
                     {15, 1, -1}, {16, 0, -1}},
    /* kScript */ {{1, 0, -1}, {2, 0, -1}, {6, 0, -1}, {7, 0, -1}},
    /* kDirFw */ {{3, 3, -1}, {7, 1, -1}},
    /* kSingletonC */ {{58, 1, -1}, {59, 0, -1}, {73, 2, -1}},
    /* kService */ {{5, 3, -1}, {21, 0, -1}},
    /* kSettings */ {{1, 0, -1}, {2, 0, -1}, {9, 2, -1}},
    /* kOptions */ {{9, 1, -1}},
    /* kCached */ {{25, 0, -1}, {31, 0, -1}},
    /* kCatalog */ {{3, 0, -1}, {5, 5, 0}, {11, 1, -1}, {16, 2, -1}, {21, 7, -1}, {22, 7, -1}, {26, 1, -1}, {34, 3, 0},
                    {36, 3, -1}, {37, 4, 0}, {39, 0, -1}, {43, 1, -1}, {48, 2, -1}, {72, 3, -1}, {73, 4, -1}},
    /* kPersist */ {{3, 5, 0}, {5, 5, 0}, {8, 1, -1}, {10, 1, 0}, {11, 1, 0}, {19, 2, -1}, {30, 1, -1}, {32, 0, -1}, {34, 2, 0},
                    {35, 0, -1}, {36, 1, -1}, {39, 3, 0}},
    /* kResource */ {{1, 0, -1}, {2, 0, -1}, {3, 1, -1}, {8, 0, -1}, {9, 0, -1}, {14, 1, -1}, {15, 0, -1}}, // 15: GetSegmentID (mCachedResources order)
    /* kRecord */ {{0, 2, -1}, {1, 0, -1}, {2, 0, -1}, {3, 1, -1}, {4, 1, 0}, {6, 2, -1}, {14, 1, -1}, {15, 1, -1}},
    /* kInMsg */ {{0, 2, -1}, {1, 0, -1}, {2, 0, -1}, {4, 0, -1}, {8, 0, -1}, {9, 0, -1}, {29, 2, -1}, {32, 0, -1}},
    /* kSource */ {{0, 2, -1}},
    /* kOutMsg */ {{1, 0, -1}, {2, 0, -1}, {5, 1, -1}, {11, 1, -1}},
    /* kServer */ {{3, 1, -1}},
    /* kWStream */ {{6, 1, -1}},
    /* kRStream */ {{6, 1, -1}, {9, 1, -1}, {20, 0, -1}},
    /* kVersion */ {{78, 0, -1}},
    /* kSrcPkg */ {{0, 2, -1}, {1, 0, -1}, {2, 0, -1}, {4, 0, -1}, {9, 0, -1}, {11, 1, -1}, {19, 2, -1}},
    /* kNewPkg */ {{0, 2, -1}, {1, 0, -1}, {2, 0, -1}, {3, 0, -1}, {11, 2, 0}, {15, 0, -1}, {19, 2, -1}},
    /* kEdit */ {{1, 0, -1}, {2, 0, -1}, {4, 0, -1}, {9, 1, -1}},
    /* kSegment */ {{1, 0, -1}, {2, 0, -1}, {4, 0, -1}, {6, 0, -1}, {10, 0, -1}},
    /* kList */ {{8, 1, -1}},
    /* kTag */ {{1, 0, -1}, {2, 0, -1}, {3, 2, -1}},
    /* kDbRecord */ {{1, 0, -1}, {2, 0, -1}, {6, 0, -1}, {8, 2, -1}, {10, 0, -1}},
    /* kLanguage */ {{1, 0, -1}, {2, 0, -1}, {3, 1, -1}},
    /* kAttrMgr */ {{8, 1, -1}},
    /* kNamed */ {{1, 0, -1}, {2, 0, -1}, {13, 1, -1}, {19, 1, -1}, {32, 0, -1}},
};
constexpr unsigned kSlots = 80;

struct Fake {
    void **vt;
    uint32_t id;
    Kind kind;
    int32_t refs;
    uint32_t ret[kSlots];
};

// Objects: 0..19 can be filed (LoadObject picks among them), 20..23 loose (20 and 21 without data, behaviour or parts), 24..25
// the lot objects the director makes, 26..27 the portals.
constexpr unsigned kLoadable = 20, kObjects = 28, kNewBehaviors = 6, kRecords = 6, kSrcPkgs = 5, kNewPkgs = 3, kTags = 3;
constexpr unsigned kNames = 6; // neighbourhood names
// The loaders' fakes: database records (GLOB and FERN), the tree / constants / tree table resources the custom scan names.
constexpr unsigned kDbRecs = 4, kNamedTables = 3, kRecBytes = 0x60;
struct World {
    Fake obj[kObjects], data[kObjects], beh[kObjects], partA[kObjects], partB[kObjects], link[kObjects], res[kObjects];
    Fake newBeh[kNewBehaviors], fw[2], script[4], dirFw, singC, service, settings, options, cached, catalog, persist,
        rec[kRecords], inMsg, source, outMsg, server, wstream, rstream, version, srcPkg[kSrcPkgs], newPkg[kNewPkgs], edit,
        segment, list, tag[kTags], dbRec[kDbRecs], language, attrMgr, named[kNamedTables];
    // what the world says
    uint32_t dataVal[kObjects][8]; // data indices 9, 0xcb, 10, 0xb, 0x38, 0x3f, 0x5a, 0xca
    uint32_t recVal[kRecords][5];  // record data 9, 10, 0xb, 0x3f, 0xca
    const char *objName[kObjects];
    uint32_t groupPkgs[4]; // catalogue slot 48: bit per source package, by group % 4
    uint32_t versionWord;
    uint32_t nextFw, nextBeh, nextTag, nextLot, nextNew;
    uint32_t owner;
    unsigned zeroId; // the object with id 0 (kObjects: none)
    uint32_t memTotal, memAvail;
    uint32_t importAnswer, readNameMask, dirCount;
    uint32_t sourceTarget; // the incoming message's source: what its QueryInterface gives (index into a small list)
    int32_t msgString;     // the name the incoming message's slot 29 gives (-1 fails)
    bool msgQi, sourceQi;
    uint32_t msgType, msg8, msg9;
    int16_t streamIndex;
    uint32_t streamId;
    // The loaders' world (BuildLoaderWorld). `loaders` switches on the answers only the real loaders ask for.
    bool loaders;
    uint32_t defVal[kObjects][5]; // the definitions' (resources') fields 9, 0x2a, 0x5a, 0xca, 0xd2
    uint32_t tile[kObjects];      // the definitions' tiles: bit 0 single tile, bit 1 multi-tile lead
    uint32_t productMask;         // the selectors' definitions (data) whose product is 0x1000, by object
    uint32_t recSize[kDbRecs];
    uint8_t recBytes[kDbRecs][kRecBytes];
    uint32_t attrMask, segmentMask, nextPool, asks;
};
World gW;
std::string gPartPath[kObjects], gFwPath[2]; // the file references' paths (source file references, the made ones)
std::vector<std::array<uint32_t, 4>> gGlobKeys, gObjdKeys, gPkgKeys[kSrcPkgs];
std::string gSrcPkgName[kSrcPkgs];
void *gVTables[kKinds][kSlots];
union NameString {
    cRZString s;
    NameString() {}
    ~NameString() {}
};
NameString gNames[kNames]; // neighbourhood names (messages 0xc3/0xc4/0xc5), import names and directories
const char *const kNameText[kNames] = {"N001", "n001", "N002", "Downtown", "lot", "dir/lots"};
Blob gLog;
uintptr_t gStackTop;
const void *gFolder; // the side's folder (its base)
uint32_t gEntries[8];
alignas(8) uint8_t gMessageBlock[0x2c];
bool gFailedSlot;

Fake *AllFakes(unsigned &count)
{
    count = unsigned(offsetof(World, dataVal) / sizeof(Fake));
    return reinterpret_cast<Fake *>(&gW);
}

uint32_t Map(uint32_t v)
{
    unsigned count;
    Fake *all = AllFakes(count);
    if (v >= P(&all[0]) && v < P(&all[count])) {
        const uint32_t off = v - P(&all[0]);
        return off % sizeof(Fake) == 0 ? 0xF0000000u | (off / sizeof(Fake)) : 0xF8000000u | off;
    }
    if (gFolder && v >= P(gFolder) && v < P(gFolder) + 0xa4) return 0xB0000000u | (v - P(gFolder));
    for (unsigned i = 0; i < kNames; ++i)
        if (v == P(&gNames[i].s)) return 0x57000000u | i;
    if (v >= P(&gEntries[0]) && v < P(&gEntries[8])) return 0x5E000000u | ((v - P(&gEntries[0])) / 4);
    if (v == P(gMessageBlock)) return 0x5B000000u;
    for (unsigned i = 0; i < kObjects; ++i)
        if (gW.objName[i] && v == P(gW.objName[i])) return 0x5C000000u | i;
    uint32_t here = 0;
    if (v >= P(&here) - 0x10000 && v < gStackTop) return 0x5AC0u;
    return v;
}

template <class T> T *AddRefd(T *p)
{
    if (p) ++p->refs;
    return p;
}
// The out-parameter word a slot call passed, as the pointer slot it names.
void **OutSlot(uint32_t outAddress) { return static_cast<void **>(reinterpret_cast<void *>(uintptr_t(outAddress))); }
void Give(uint32_t outAddress, Fake *f) { *OutSlot(outAddress) = AddRefd(f); }
cRZString *Str(uint32_t a) { return reinterpret_cast<cRZString *>(uintptr_t(a)); }
void LogText(const std::string &s) { gLog.push_back(TextHash(s)); }

using KeyVector = std::vector<std::array<uint32_t, 4>, GZServiceAllocator<std::array<uint32_t, 4>>>;

unsigned IndexIn(const Fake *base, unsigned n, const void *p)
{
    for (unsigned i = 0; i < n; ++i)
        if (p == &base[i]) return i;
    return ~0u;
}

uint32_t DataValue(const uint32_t *values, uint32_t index, uint32_t fallback)
{
    static const uint32_t kIndices[8] = {9, 0xcb, 10, 0xb, 0x38, 0x3f, 0x5a, 0xca};
    for (unsigned i = 0; i < 8; ++i)
        if (kIndices[i] == index) return values[i];
    return fallback + index;
}

// A package's key list (slot 19: &keys, filter): the keys the filter (its slot 3, logged) lets through.
void ListPackageKeys(const std::vector<std::array<uint32_t, 4>> &source, const uint32_t *a)
{
    auto *keys = reinterpret_cast<KeyVector *>(uintptr_t(a[0]));
    void *filter = reinterpret_cast<void *>(uintptr_t(a[1]));
    for (const auto &key : source) {
        bool in = true;
        if (filter) {
            using Included = uint32_t(__thiscall *)(void *, const uint32_t *);
            in = uint8_t((*static_cast<Included **>(filter))[3](filter, key.data())) != 0;
            gLog.insert(gLog.end(), {0xF117u, key[0], key[1], in});
        }
        if (in) keys->push_back(key);
    }
}

constexpr uint32_t kBhav = 0x42484156, kBcon = 0x42434f4e, kTtab = 0x54544142;
constexpr uint32_t kSelectorType = 0x5b12bf90;

// The definition (resource) fields the loaders read: 9 kind, 0x2a catalogue sort, 0x5a attribute count, 0xca GUID, 0xd2 product.
uint32_t DefinitionField(unsigned i, uint32_t index, uint32_t fallback)
{
    static const uint32_t kIndices[5] = {9, 0x2a, 0x5a, 0xca, 0xd2};
    for (unsigned k = 0; k < 5; ++k)
        if (kIndices[k] == index) return gW.defVal[i][k];
    return fallback + index;
}

// The answers only the real loaders ask for (World::loaders). Byte-valued answers use 0x100 for false: the original tests al.
bool LoaderHandle(Fake *self, unsigned slot, const uint32_t *a, uint32_t r, uint32_t &out)
{
    const auto key = [&](unsigned arg) { return reinterpret_cast<const uint32_t *>(uintptr_t(a[arg])); };
    switch (self->kind) {
    case kObject: {
        const unsigned i = IndexIn(gW.obj, kObjects, self);
        if (slot == 10 || slot == 25) LogText(Str(a[0])->mString); // SetName, SetDisplayName (const cIGZString &)
        else if (slot == 49 || slot == 53) Str(a[0])->mString = (slot == 49 ? "Catalog " : "About ") + std::to_string(i);
        else return false;
        out = r;
        return true;
    }
    case kData:
        if (slot == 3 && a[0] == 0xd2) { // the product mask of a filed object's definition
            const unsigned i = IndexIn(gW.data, kObjects, self);
            out = (gW.productMask >> i) & 1 ? 0x1000u : 0x20u + i;
            return true;
        }
        if (slot == 14) { // GetName (the selector's definition again)
            Str(a[0])->mString = "Def" + std::to_string(IndexIn(gW.data, kObjects, self));
            out = r;
            return true;
        }
        return false;
    case kResource: {
        const unsigned i = IndexIn(gW.res, kObjects, self);
        if (slot == 3 && a[0] >= 0x10000) { // GetKey (cIGZPersistResource): the hidden result pointer
            uint32_t *result = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
            result[0] = kObjd, result[1] = i % 4, result[2] = i, result[3] = 0;
            out = a[0];
            return true;
        }
        if (slot == 3) out = DefinitionField(i, a[0], r);
        else if (slot == 8) out = gW.tile[i] & 1 ? 0x201u : 0x200u; // IsSingleTile
        else if (slot == 9) out = gW.tile[i] & 2 ? 0x201u : 0x200u; // IsMultiTileLead
        else return false;
        return true;
    }
    case kPart: {
        if (slot != 12) return false; // GetPath: the source file references' paths (the semi-global ones have none set)
        const unsigned i = IndexIn(gW.partA, kObjects, self);
        Str(a[0])->mString = i < kObjects ? gPartPath[i] : std::string("semi");
        out = r;
        return true;
    }
    case kFramework: {
        const unsigned i = IndexIn(gW.fw, 2, self);
        if (slot == 12) Str(a[0])->mString = gFwPath[i];
        else if (slot == 15) LogText(Str(a[0])->mString);
        else if (slot == 16) out = (gW.asks++ + r) % 5 ? 1u : 0x100u; // IsOpen
        else return false;
        if (slot != 16) out = r;
        return true;
    }
    case kDirFw:
        if (slot != 3) return false;
        if (a[0] == 0xdb241995u) {
            Give(a[2], &gW.language);
            out = 1;
            return true;
        }
        if (a[0] == kSelectorType) { // the loaders' selectors and portals: the loose objects and the lot objects, in turn
            Give(a[2], &gW.obj[22 + gW.nextPool++ % 4]);
            out = 1;
            return true;
        }
        return false;
    case kCached:
        if (slot != 25) return false; // GetObjectTypeAttributes
        out = (gW.attrMask >> (gW.asks++ % 32)) & 1 ? P(&gW.attrMgr) : 0u;
        return true;
    case kCatalog:
        switch (slot) {
        case 5: // a cached selector (LoadObject's early out)
            if (key(0)[0] != kSelectorType) return false;
            Give(a[2], &gW.obj[(key(0)[1] * 3 + key(0)[2]) % kObjects]);
            out = 1;
            return true;
        case 21: // the import's segment: fails sometimes
            if ((r >> (gW.nextNew % 8)) % 5 != 0) return false;
            gLog.push_back(TextHash(reinterpret_cast<const char *>(uintptr_t(a[3]))));
            gLog.push_back(TextHash(reinterpret_cast<const char *>(uintptr_t(a[4]))));
            ++gW.nextNew;
            out = 0x100;
            return true;
        case 34: { // FindSegment (key, iid, &segment)
            const unsigned pick = (key(0)[1] + key(0)[2] + r) % (kSrcPkgs + 1);
            if (pick < kSrcPkgs) Give(a[2], &gW.srcPkg[pick]);
            out = pick < kSrcPkgs ? 1u : 0x100u;
            return true;
        }
        case 36: { // ListKeys (&keys, group, type): the group's GLOB keys
            if (a[2] != kGlob) return false;
            auto *keys = reinterpret_cast<KeyVector *>(uintptr_t(a[0]));
            for (const auto &k : gGlobKeys)
                if (k[1] % 4 == a[1] % 4) keys->push_back(k);
            out = uint32_t(keys->size());
            return true;
        }
        default: return false;
        }
    case kPersist:
        switch (slot) {
        case 3: { // GetResource (key, iid, &out, 0, 0)
            const uint32_t *k = key(0);
            Fake *made = nullptr;
            if (k[0] == kObjd) made = &gW.res[(k[1] * 3 + k[2]) % kObjects]; // the custom scan uses it untested
            else if ((k[0] == kBhav || k[0] == kBcon || k[0] == kTtab) && (k[1] + k[2] + r) % 4 != 0)
                made = &gW.named[k[2] % kNamedTables];
            if (made) Give(a[2], made);
            out = made ? 1u : 0x100u;
            return true;
        }
        case 11: // IsResourceCached
            out = (key(0)[1] + key(0)[2] * 3 + r) % 5 == 0 ? 1u : 0x100u;
            return true;
        case 34: // FindSegmentWithKey (&key, &segment): always one (LoadObject's duplicate path asks it for its path untested)
            Give(a[1], &gW.srcPkg[(key(0)[1] + key(0)[2] + r) % kSrcPkgs]);
            out = 1;
            return true;
        case 35: out = kSrcPkgs + 1; return true; // GetSegmentCount
        case 36: out = a[0] < kSrcPkgs && (gW.segmentMask >> a[0]) & 1 ? P(&gW.srcPkg[a[0]]) : 0u; return true;
        case 39: { // OpenRecord (key, &record, 0): GLOB records 0..1, FERN 2..3
            const uint32_t *k = key(0);
            const unsigned pick = (k[0] == kFern ? 2 : 0) + (k[1] + k[2]) % 2;
            if ((k[1] + k[2] * 3 + r) % 4 == 0 || (k[0] != kGlob && k[0] != kFern)) {
                out = 0x100;
                return true;
            }
            Give(a[1], &gW.dbRec[pick]);
            out = 1;
            return true;
        }
        default: return false;
        }
    case kSegment:
        if (slot != 6) return false; // GetKind: 1 is a custom package
        out = (gW.asks++ + r) % 3 == 0 ? 2u : 1u;
        return true;
    case kNewPkg:
        if (slot != 19) return false;
        ListPackageKeys(gPkgKeys[(IndexIn(gW.newPkg, kNewPkgs, self) + 2) % kSrcPkgs], a);
        out = r;
        return true;
    case kDbRecord: {
        const unsigned i = IndexIn(gW.dbRec, kDbRecs, self);
        if (slot == 10) out = gW.recSize[i];
        else if (slot == 8) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gW.recBytes[i], (std::min)(a[1], gW.recSize[i]));
            out = r;
        } else return false;
        return true;
    }
    case kNamed: {
        const unsigned i = IndexIn(gW.named, kNamedTables, self);
        static const char *const kTexts[] = {"Main", "Init", "Tuning"};
        if (slot == 32) out = P(gNames[(i * 2 + r) % kNames].s.AsInterface()); // the tree's name
        else if (slot == 13 || slot == 19) {
            Str(a[0])->mString = kTexts[(i + slot) % 3];
            out = r;
        } else return false;
        return true;
    }
    default: return false;
    }
}

uint32_t Handle(Fake *self, unsigned slot, const uint32_t *a, unsigned n)
{
    gLog.insert(gLog.end(), {0xCA11u, self->id, slot});
    int keyArg = -1;
    for (const SlotSpec &s : kSpecs[self->kind])
        if (s.slot == slot) keyArg = s.keyArg;
    for (unsigned i = 0; i < n; ++i) {
        // The heap blocks some slots take (key filters, record buffers) are logged by presence: their addresses differ between
        // the sides.
        if (((self->kind == kSrcPkg || self->kind == kNewPkg) && slot == 19 && i == 1) ||
            (self->kind == kDbRecord && slot == 8 && i == 0)) {
            gLog.push_back(a[i] != 0);
            continue;
        }
        // A 16-bit argument (SetInstanceId) by its 16 bits: the word's upper half is whatever the caller's register held.
        if (self->kind == kObject && slot == 6) {
            gLog.push_back(a[i] & 0xffffu);
            continue;
        }
        // A key in a key vector (a heap block) is logged by its words only.
        gLog.push_back(int(i) == keyArg && a[i] && Map(a[i]) == a[i] ? 0x4EA90000u : Map(a[i]));
        if (int(i) == keyArg && a[i]) {
            const uint32_t *key = reinterpret_cast<const uint32_t *>(uintptr_t(a[i]));
            gLog.insert(gLog.end(), {key[0], key[1], key[2], key[3]});
        }
    }
    const uint32_t r = self->ret[slot];
    if (slot == 1) {
        for (const SlotSpec &s : kSpecs[self->kind])
            if (s.slot == 1) return uint32_t(++self->refs);
    }
    if (slot == 2) {
        for (const SlotSpec &s : kSpecs[self->kind])
            if (s.slot == 2) {
                if (--self->refs < 0) gLog.push_back(0xBAD0000u | self->id);
                return uint32_t(self->refs);
            }
    }
    uint32_t answer = 0;
    if (gW.loaders && LoaderHandle(self, slot, a, r, answer)) return answer;
    switch (self->kind) {
    case kObject: {
        const unsigned i = IndexIn(gW.obj, kObjects, self);
        if (slot == 8) return P(gW.objName[i]);
        if (slot == 11) { // contains(object)
            const unsigned j = IndexIn(gW.obj, kObjects, reinterpret_cast<void *>(uintptr_t(a[0])));
            return ((i * 7 + j * 3 + r) % 3 == 0) ? 0x101u : 0x100u;
        }
        return r;
    }
    case kData: {
        const unsigned i = IndexIn(gW.data, kObjects, self);
        if (slot == 3) return DataValue(gW.dataVal[i], a[0], r);
        if (slot == 11) return 0xab0000u | ((a[0] + a[1] + i) % 3);
        return r;
    }
    case kRecord: {
        const unsigned i = IndexIn(gW.rec, kRecords, self);
        if (slot == 0) { // QueryInterface: the tree (0xeda4decd) by the world, the object and persistent faces: itself
            const bool ok = a[0] == 0xeda4decdu ? (r & 1) != 0 : a[0] == 0x456b8f1du ? r != 0 : true;
            if (ok) Give(a[1], self);
            return ok ? 1u : 0x100u;
        }
        if (slot == 3) {
            const uint32_t values[8] = {gW.recVal[i][0], 0, gW.recVal[i][1], gW.recVal[i][2], 0, gW.recVal[i][3], 0, gW.recVal[i][4]};
            return DataValue(values, a[0], r);
        }
        if (slot == 14) {
            static const char *const kTexts[] = {"lot", "Chair", "lot - 0, 1", "lot - Lead"};
            Str(a[0])->mString = kTexts[(i + r) % 4];
        }
        if (slot == 15) LogText(Str(a[0])->mString);
        return r;
    }
    case kDirFw:
        if (slot == 3) {
            Fake *made = nullptr;
            switch (a[0]) {
            case 0x0b54e37d: made = &gW.fw[gW.nextFw++ % 2]; break;
            case 0x5b12bf90: made = &gW.obj[24 + gW.nextLot++ % 2]; break;
            case 0x1b269450: made = &gW.newBeh[gW.nextBeh++ % kNewBehaviors]; break;
            case 0x5a69d325: made = &gW.tag[gW.nextTag++ % kTags]; break;
            default: break;
            }
            Give(a[2], made);
            return made != nullptr;
        }
        *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = gW.owner;
        return r;
    case kSingletonC:
        if (slot == 58) LogText(Str(a[0])->mString);
        return r;
    case kService:
        if (slot == 5) {
            Give(a[2], &gW.settings); // the settings service is always there (Init uses it untested, 0x4d3d97)
            return 1;
        }
        return P(&gW.options);
    case kSettings: {
        const auto *name = reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]));
        gLog.push_back(TextHash(name->c_str()));
        const uint32_t answer = (r >> (TextHash(name->c_str()) % 8)) & 3;
        if ((answer & 1) || (r & 0x10000)) reinterpret_cast<uint8_t *>(uintptr_t(a[1]))[4] = uint8_t(answer >> 1 | 1); // written even when not found, sometimes
        return (answer & 1) | 0x200u;
    }
    case kOptions:
        LogText(Str(a[0])->mString);
        return r;
    case kCatalog:
        switch (slot) {
        case 3: return P(&gW.persist);
        case 5: { // (key, iid, &out, 0, 0): an object's resource
            const uint32_t *key = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
            if (key[2] % 5 == 3) return 0x100;
            Give(a[2], &gW.res[(key[1] * 3 + key[2]) % kObjects]);
            return 1;
        }
        case 11: return TextHash(Str(a[0])->mString) % 7;
        case 21: { // (type, &package, 1, path, name, 1, 1)
            gLog.push_back(TextHash(reinterpret_cast<const char *>(uintptr_t(a[3]))));
            gLog.push_back(TextHash(reinterpret_cast<const char *>(uintptr_t(a[4]))));
            Give(a[1], &gW.newPkg[gW.nextNew++ % kNewPkgs]);
            return 1;
        }
        case 22: { // (type, &package, arg, path, name, 1, 1)
            LogText(Str(a[3])->mString);
            LogText(Str(a[4])->mString);
            if ((r >> (gW.nextNew % 8)) % 7 == 0) {
                ++gW.nextNew;
                return 0x100;
            }
            Give(a[1], &gW.newPkg[gW.nextNew++ % kNewPkgs]);
            return 1;
        }
        case 36: { // (&keys, group, type)
            auto *keys = reinterpret_cast<KeyVector *>(uintptr_t(a[0]));
            for (const auto &key : gObjdKeys)
                if (key[1] % 4 == a[1] % 4) keys->push_back(key);
            return uint32_t(keys->size());
        }
        case 48: { // (group, &vector): the group's packages, each referenced
            auto *v = reinterpret_cast<ServiceRefVector *>(uintptr_t(a[1]));
            const uint32_t mask = gW.groupPkgs[a[0] % 4];
            for (unsigned i = 0; i < kSrcPkgs; ++i)
                if (mask & (1u << i)) v->PushBack(&gW.srcPkg[i]);
            return 0;
        }
        case 72:
        case 73: { // the save table: finder, lot scripts, translation (heap: presence), flag
            const uint32_t *table = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
            gLog.insert(gLog.end(), {Map(table[1]), Map(table[2]), table[3] != 0, table[4]});
            return r;
        }
        default: return r;
        }
    case kPersist:
        switch (slot) {
        case 5: { // (key, iid, &out, 0, 0): a record
            const uint32_t *key = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
            const uint32_t pick = (key[0] + key[1] * 5 + key[2] * 3 + r) % (kRecords + 2);
            if (pick >= kRecords) return 0x100;
            Give(a[2], &gW.rec[pick]);
            return 1;
        }
        case 19: { // (&keys, type)
            auto *keys = reinterpret_cast<KeyVector *>(uintptr_t(a[0]));
            for (const auto &key : a[1] == kGlob ? gGlobKeys : gObjdKeys) keys->push_back(key);
            return uint32_t(keys->size());
        }
        case 34: { // (&key, &package)
            const uint32_t *key = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
            const unsigned pick = (key[1] + key[2] + r) % (kSrcPkgs + 1);
            if (pick < kSrcPkgs) Give(a[1], &gW.srcPkg[pick]);
            return pick < kSrcPkgs;
        }
        default: return r;
        }
    case kInMsg:
        switch (slot) {
        case 0:
            if (!gW.msgQi) return 0x100;
            Give(a[1], self);
            return 1;
        case 4: return gW.msgType;
        case 8: return gW.msg8;
        case 9: return gW.msg9;
        case 29:
            if (gW.msgString < 0) return 0x100;
            *OutSlot(a[1]) = &gNames[gW.msgString].s;
            gNames[gW.msgString].s.AsInterface()->AddRef();
            return 1;
        case 32: return P(&gW.source);
        default: return r;
        }
    case kSource: {
        if (!gW.sourceQi) return 0x100;
        // a behaviour (0x7b269499, message 0xa2) or a framework object (0xeb54e473, message 0x7c26430f; compared by address)
        const uint32_t k = gW.sourceTarget;
        if (a[0] == 0x7b269499u) Give(a[1], k % 3 == 0 ? &gW.newBeh[k % kNewBehaviors] : &gW.beh[k % kLoadable]);
        else Give(a[1], k % 3 == 2 ? &gW.newBeh[0] : &gW.fw[k % 2]);
        return 1;
    }
    case kResource:
        if (slot == 3 && a[0] >= 0x10000) { // GetKey into the hidden result pointer (ForgetResource then reads the key)
            const unsigned i = IndexIn(gW.res, kObjects, self);
            uint32_t *result = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
            result[0] = kObjd, result[1] = i % 4, result[2] = i, result[3] = r;
            return a[0];
        }
        if (slot == 14) { // the record's name (AddLotObjectCopy compares it with the new name)
            static const char *const kTexts[] = {"lot", "N001", "x"};
            Str(a[0])->mString = kTexts[(IndexIn(gW.res, kObjects, self) + r) % 3];
        }
        return r;
    case kOutMsg:
        return r;
    case kRStream:
        if (slot == 20) return P(&gW.version);
        if (slot == 6) *reinterpret_cast<int16_t *>(uintptr_t(a[0])) = gW.streamIndex;
        if (slot == 9) *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = gW.streamId;
        return r;
    case kVersion:
        return P(&gW.versionWord);
    case kSrcPkg: {
        const unsigned i = IndexIn(gW.srcPkg, kSrcPkgs, self);
        if (slot == 0) {
            if (a[0] == 0x856c8cf7u) { // a lot script package: skipped by the import
                if ((r & 3) != 0) return 0x100;
                Give(a[1], &gW.script[i % 4]);
                return 1;
            }
            Give(a[1], &gW.segment);
            return 1;
        }
        if (slot == 11) Str(a[0])->mString = gSrcPkgName[i];
        if (slot == 19) ListPackageKeys(gPkgKeys[i], a);
        return r;
    }
    case kNewPkg:
        if (slot == 0) {
            if (a[0] == 0x8ceec300u) {
                if (!(r & 1)) return 0x100;
                Give(a[1], &gW.edit);
                return 1;
            }
            if (r & 2) return 0x100;
            Give(a[1], self);
            return 1;
        }
        if (slot == 3) return P(&gW.segment);
        if (slot == 11) {
            const uint32_t *source = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
            uint32_t *target = reinterpret_cast<uint32_t *>(uintptr_t(a[1]));
            target[0] = source[0];
            target[1] = 0x77;
            target[2] = source[2] + 1;
            target[3] = 0;
        }
        return r;
    default: return r;
    }
}

template <unsigned S, unsigned... I> uint32_t __fastcall SlotThunk(Fake *self, void *, shape::StackWord<I>... w)
{
    const uint32_t args[] = {0u, static_cast<uint32_t>(w)...};
    return Handle(self, S, args + 1, sizeof...(I));
}
template <unsigned S, unsigned... I> void *ThunkAddress(std::integer_sequence<unsigned, I...>)
{
    return reinterpret_cast<void *>(&SlotThunk<S, I...>);
}
template <unsigned S> void *ThunkFor(unsigned words)
{
    switch (words) {
    case 0: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 0>{});
    case 1: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 1>{});
    case 2: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 2>{});
    case 3: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 3>{});
    case 4: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 4>{});
    case 5: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 5>{});
    default: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 7>{});
    }
}
template <unsigned... S> void *ThunkOf(unsigned slot, unsigned words, std::integer_sequence<unsigned, S...>)
{
    void *result = nullptr;
    ((slot == S ? (result = ThunkFor<S>(words), 0) : 0), ...);
    return result;
}
uint32_t BadSlot(void *self, unsigned words)
{
    if (!gFailedSlot && gCtx) gCtx->Fail("unexpected slot call on %08x (%u words)", Map(P(self)), words);
    gFailedSlot = true;
    return 0;
}

void *__fastcall DirectorFramework(void *, void *) { return &gW.dirFw; }
void *gDirectorVt[16];

void BuildVTables()
{
    static bool built;
    if (built) return;
    built = true;
    for (unsigned k = 0; k < kKinds; ++k) {
        for (unsigned s = 0; s < kSlots; ++s) gVTables[k][s] = shape::TrapFor<BadSlot>(0);
        for (const SlotSpec &spec : kSpecs[k])
            gVTables[k][spec.slot] = ThunkOf(spec.slot, spec.words, std::make_integer_sequence<unsigned, kSlots>{});
    }
    for (void *&slot : gDirectorVt) slot = shape::TrapFor<BadSlot>(0);
    gDirectorVt[12] = reinterpret_cast<void *>(&DirectorFramework);
}

void Init(Fake &f, Kind kind, uint32_t id, std::mt19937 &r)
{
    f.vt = gVTables[kind];
    f.id = id;
    f.kind = kind;
    f.refs = 1 + int32_t(r() % 3);
    for (unsigned s = 0; s < kSlots; ++s) {
        // Byte-valued answers include 0x100 (al 0 with the upper bits set): a caller reading eax shows.
        const uint32_t pick = r() % 8;
        f.ret[s] = pick < 3 ? 0u : pick < 6 ? 1u : pick == 6 ? 0x100u : (r() | 1u);
    }
}

const uint32_t kSpecialIds[] = {0x3c08965f, 0x7fd96b54, 0x4c859106, 0xacc53dff, 0xec85f0f3, 0x7c4,
                                0xecfedb37, 0xb21ada68, 0x532fb5a1, 0x6cd4a8bc};
const char *const kObjNames[] = {"Chair", "chair", "Lamp", "LAMP", "Sofa", "Bed", "bed", "Table"};

// The loaders' world, from its own random stream so the other tests' worlds stay as they were. `loaders` switches on the
// loader answers (LoaderHandle) and the package keys the custom scan and the import read.
void BuildLoaderWorld(uint32_t seed, bool loaders)
{
    std::mt19937 r(seed * 40503u + 11);
    uint32_t id = 0x900;
    for (Fake &f : gW.dbRec) Init(f, kDbRecord, id++, r);
    Init(gW.language, kLanguage, id++, r);
    Init(gW.attrMgr, kAttrMgr, id++, r);
    for (Fake &f : gW.named) Init(f, kNamed, id++, r);
    gW.loaders = loaders;
    gW.nextPool = gW.asks = 0;
    gW.productMask = r();
    gW.attrMask = r();
    gW.segmentMask = r() % 4 ? 0x1fu & ~(1u << r() % 8) : r();

    const std::string prefix = "Option" + std::to_string(gW.owner % 3);
    const std::string other = "Option" + std::to_string((gW.owner + 1) % 3);
    const uint32_t kinds[] = {2, 0x10, 0x11, 5, 0x20};
    for (unsigned i = 0; i < kObjects; ++i) {
        uint32_t *d = gW.defVal[i];
        d[0] = kinds[r() % 5];
        d[1] = r() % 7;
        d[2] = r() % 3 ? 0 : 1 + r() % 4;
        const uint32_t pick = r() % 8; // the GUID: none, a filed object's, a new one, a loader selector's
        d[3] = pick == 0 ? 0 : pick < 4 ? gW.obj[r() % kLoadable].ret[28] : pick < 6 ? 0x6000u + i : gW.obj[22 + r() % 4].ret[28];
        d[4] = r() % 3 == 0 ? 0x1000u : r() % 0x20;
        gW.tile[i] = r() % 4;
        // A portal's source path: under the neighbourhoods directory (the option text the stand-in gives) or not.
        const std::string hood = kNameText[r() % 4];
        switch (r() % 8) {
        case 0: gPartPath[i] = prefix + "/" + hood + "/Lots/x.package"; break;
        case 1: gPartPath[i] = prefix + "\\" + hood + "\\x.package"; break;
        case 2: gPartPath[i] = other + "/" + hood + "/x.package"; break;
        case 3: gPartPath[i] = "C:/" + prefix + "/" + hood + "/y"; break; // found past the start: the erase starts at 0
        case 4: gPartPath[i] = prefix; break;
        case 5: gPartPath[i] = prefix + hood + "/z"; break;
        case 6: gPartPath[i] = "option" + std::to_string(gW.owner % 3) + "/" + hood + "/x"; break;
        default: gPartPath[i] = prefix + "/" + hood; break;
        }
    }
    gFwPath[0] = "C:\\Downloads\\" + prefix + "\\a.package";
    gFwPath[1] = "C:/Elsewhere/b.package";

    // GLOB records (0..1): a 0x40-byte header, then a zero-terminated name (the record ends with a zero) or a length byte and
    // the name; some too short. FERN records (2..3): a few characters.
    for (unsigned k = 0; k < kDbRecs; ++k) {
        uint8_t *b = gW.recBytes[k];
        for (unsigned j = 0; j < kRecBytes; ++j) b[j] = uint8_t('a' + r() % 26);
        if (k < 2) {
            const uint32_t size = r() % 5 == 0 ? 0x30 + r() % 0x11 : 0x48 + r() % 0x18;
            gW.recSize[k] = size;
            const std::string name = kNameText[r() % 4];
            if (size > 0x40 && r() % 2) {
                std::memset(b + 0x40, 0, kRecBytes - 0x40);
                std::memcpy(b + 0x40, name.data(), std::min<size_t>(name.size(), size - 0x41));
            } else if (size > 0x40) {
                b[0x40] = uint8_t(std::min<size_t>(name.size(), size - 0x41));
                std::memcpy(b + 0x41, name.data(), b[0x40]);
            }
        } else {
            gW.recSize[k] = r() % 10;
            if (r() % 3 == 0) b[r() % 4] = 0;
        }
    }

    if (!loaders) return;
    for (unsigned k = 22; k < 26; ++k) { // the loaders' selectors
        gW.obj[k].ret[38] = r() % 2 ? 1u : r() % 2 ? 0x100u : 0u; // IsPortalType
        gW.partA[k].ret[10] = r() % 3 ? 1u : r() % 3;          // the source file's packed kind
    }
    gW.objName[26] = "N001"; // the portals' names
    gW.objName[27] = r() % 2 ? "Downtown" : "N002";
    // Every type LoadCustom's key filter names (GLOB OBJD TTAB TTAs OBJf BHAV BCON, the behaviour class, SLOT, TREE), and
    // two it does not (FERN, which a package also holds, and an unknown type), so each IsKeyIncluded answer reaches the
    // compared result.
    constexpr uint32_t kTtas = 0x54544173, kSlot = 0x534c4f54, kBehaviorClass = 0x1b269450;
    const uint32_t types[] = {kObjd, kBhav, kBcon, kTtab, kGlob, 0x12345678, kObjf, kObjd, kTtas, kSlot, kBehaviorClass, kTree, kFern};
    const uint32_t groups[] = {0x7fd46cd0, 1, 2, 3, 0x51};
    for (unsigned p = 0; p < kSrcPkgs; ++p) {
        gPkgKeys[p].clear();
        for (int i = int(r() % 7); i > 0; --i) gPkgKeys[p].push_back({types[r() % 13], groups[r() % 5], r() % 9, 0});
    }
}

void BuildWorld(uint32_t seed)
{
    BuildVTables();
    std::mt19937 r(seed * 2654435761u + 7);
    uint32_t id = 1;
    for (unsigned i = 0; i < kObjects; ++i) {
        Init(gW.obj[i], kObject, id++, r);
        Init(gW.data[i], kData, id++, r);
        Init(gW.beh[i], kBehavior, id++, r);
        Init(gW.partA[i], kPart, id++, r);
        Init(gW.partB[i], kPart, id++, r);
        Init(gW.link[i], kLink, id++, r);
        Init(gW.res[i], kResource, id++, r);
    }
    for (Fake &f : gW.newBeh) Init(f, kBehavior, id++, r);
    for (Fake &f : gW.fw) Init(f, kFramework, id++, r);
    for (Fake &f : gW.script) {
        Init(f, kScript, id++, r);
        if (f.ret[6] == 0x100u) f.ret[6] = 2; // object type 2 (idle) in place of the 0x100 pick (1 in 8), so AnyLotScriptBusy's test shows
        f.ret[7] = 0xabcd0000u | (r() % 5); // a 16-bit id with upper bits
    }
    Init(gW.dirFw, kDirFw, id++, r);
    Init(gW.singC, kSingletonC, id++, r);
    Init(gW.service, kService, id++, r);
    Init(gW.settings, kSettings, id++, r);
    Init(gW.options, kOptions, id++, r);
    Init(gW.cached, kCached, id++, r);
    Init(gW.catalog, kCatalog, id++, r);
    Init(gW.persist, kPersist, id++, r);
    for (Fake &f : gW.rec) Init(f, kRecord, id++, r);
    Init(gW.inMsg, kInMsg, id++, r);
    Init(gW.source, kSource, id++, r);
    Init(gW.outMsg, kOutMsg, id++, r);
    Init(gW.server, kServer, id++, r);
    Init(gW.wstream, kWStream, id++, r);
    Init(gW.rstream, kRStream, id++, r);
    Init(gW.version, kVersion, id++, r);
    for (Fake &f : gW.srcPkg) Init(f, kSrcPkg, id++, r);
    for (Fake &f : gW.newPkg) Init(f, kNewPkg, id++, r);
    Init(gW.edit, kEdit, id++, r);
    Init(gW.segment, kSegment, id++, r);
    Init(gW.list, kList, id++, r);
    for (Fake &f : gW.tag) Init(f, kTag, id++, r);
    gW.rstream.ret[20] = P(&gW.version);

    // The special ids go to a few filed objects (shuffled); the rest are plain and unique.
    std::vector<uint32_t> ids(kSpecialIds, kSpecialIds + 10);
    for (unsigned i = 0; i < 10; ++i) std::swap(ids[i], ids[r() % 10]);
    const unsigned zeroId = gW.zeroId = r() % 4 ? r() % kLoadable : kObjects;
    for (unsigned i = 0; i < kObjects; ++i) {
        Fake &o = gW.obj[i];
        const bool empty = i == 20 || i == 21;
        o.ret[4] = empty ? 0 : P(&gW.data[i]);
        o.ret[18] = empty ? 0 : P(&gW.beh[i]);
        o.ret[37] = empty || r() % 4 == 0 ? 0 : P(&gW.link[i]);
        o.ret[67] = empty ? 0 : P(&gW.partA[i]);
        o.ret[70] = empty || r() % 3 == 0 ? 0 : P(&gW.partB[i]);
        o.ret[75] = P(&gW.res[i]);
        o.ret[28] = i < kLoadable && i < 8 && r() % 2 ? ids[i] : (i == 22 ? 0x5000u + r() % 4 : 0x5000u + i);
        o.ret[45] = 0xabcd0000u | uint16_t(int16_t(int(r() % 9) - 2));
        o.ret[57] = 0x7770000u | (r() % 6 == 0 ? 0xffffu : r() % 5);
        o.ret[63] = (r() % 2) | (r() % 2 ? 0x100u : 0u);
        o.ret[66] = r() % 4;
        o.ret[73] = (i < kLoadable && r() % 5 == 0) ? r() % 2 : 0xffffffffu;
        o.ret[76] = r() % 4;
        if (i == zeroId) o.ret[28] = 0; // an object with id 0 (save index 0 then finds it unless excluded)
        if (i == 24) o.ret[66] = 1;            // the import's usual lot object: the group most package keys use
        o.ret[38] = r() % 4 == 0;
        gW.objName[i] = kObjNames[r() % 8];
        gW.link[i].ret[10] = P(&gW.obj[r() % kObjects]);
        gW.partA[i].ret[10] = r() % 3;
        for (int k = 0; k < 3; ++k) {
            // behaviour ids: pointers to the framework objects (message 0x7c26430f compares them) or small numbers
            const uint32_t choices[] = {P(&gW.fw[0]), P(&gW.fw[1]), 1, 2, 0, 3};
            gW.beh[i].ret[14 + k] = choices[r() % 6];
        }
        uint32_t *d = gW.dataVal[i];
        const uint32_t kinds[] = {2, 0x10, 0x11, 5};
        d[0] = kinds[r() % 4];
        d[1] = r() % 3 ? gW.obj[r() % kLoadable].ret[28] : r();
        d[2] = r() % 8 == 0 ? 0xffffu : r() % 3;
        d[3] = r() % 3;
        d[4] = r() % 3;
        d[5] = r() % 3 == 0;
        d[6] = r() % 2 ? 0 : r() % 50 + 1;
        d[7] = r() % 4;
        gW.data[i].ret[8] = r() % 6 == 0;
    }
    for (Fake &b : gW.newBeh)
        for (int k = 0; k < 3; ++k) b.ret[14 + k] = k;
    // the filed objects' ids again (the shuffle above assigned before the data looked them up)
    for (unsigned i = 0; i < kObjects; ++i)
        if (gW.dataVal[i][1] < 0x10000 || r() % 3 == 0) gW.dataVal[i][1] = gW.obj[r() % kLoadable].ret[28];
    for (unsigned i = 0; i < kRecords; ++i) {
        const uint32_t kinds[] = {2, 0x10, 0x11, 5};
        gW.recVal[i][0] = kinds[r() % 4];
        gW.recVal[i][1] = r() % 3 == 0 ? 0 : 1;
        // tile: a high byte of 0..2 over a low byte of 0..3, so the suffix's "high, low" split is pinned (tile / 256)
        gW.recVal[i][2] = r() % 3 == 0 ? 0xffffffffu : r() % 4 == 0 ? 0u - (r() % 0x300 + 2) : (r() % 0x300) & 0x303u;
        gW.recVal[i][3] = r() % 2;
        gW.recVal[i][4] = r() % 4;
    }
    gGlobKeys.clear();
    gObjdKeys.clear();
    for (int i = int(r() % 5); i > 0; --i) gGlobKeys.push_back({kGlob, r() % 4, r() % 3, 0});
    for (int i = int(r() % 9); i > 0; --i) gObjdKeys.push_back({kObjd, r() % 4, r() % 12, r() % 2});
    const uint32_t types[] = {kObjd, kTree, kFern, 0x12345678, kObjd, kTree};
    const char *sep = GameAddress<const char>(0xd9f880);
    for (unsigned p = 0; p < kSrcPkgs; ++p) {
        gPkgKeys[p].clear();
        for (int i = int(r() % 9); i > 0; --i) gPkgKeys[p].push_back({types[r() % 6], r() % 4 ? 1u : r() % 4, r() % 9, 0});
        char name[64];
        if (r() % 3 == 0)
            std::snprintf(name, sizeof name, "C:\\lots\\lot%u%s%u.package", p, sep, unsigned(r() % 3));
        else
            std::snprintf(name, sizeof name, "C:\\lots\\Lot%u.package", p);
        gSrcPkgName[p] = name;
    }
    for (auto &m : gW.groupPkgs) m = r() % 3 ? 0x1fu & ~(1u << r() % 8) : r() % 32; // mostly 4-5 source packages
    gW.versionWord = 0x2e + r() % 3; // around 0x2f, where ReadObjectRef switches formats
    gW.nextFw = gW.nextBeh = gW.nextTag = gW.nextLot = gW.nextNew = 0;
    gW.owner = 0x9900u + r() % 3;
    const uint32_t totals[] = {0x100, 0x1ff, 0x200, 0x400};
    gW.memTotal = totals[r() % 4];
    gW.memAvail = r() % 0x100;
    gW.importAnswer = r() % 2;
    gW.readNameMask = r();
    gW.dirCount = r() % 4;
    BuildLoaderWorld(seed, false);
}

// ---- stand-ins ----

cTSObjectFolder *FolderOf(void *face0) { return static_cast<cTSObjectFolder *>(static_cast<cITSBehaviorFinder *>(face0)); }

bool Contains(const FolderObjects &v, void *o)
{
    for (const auto &ref : v)
        if (ref.Get() == o) return true;
    return false;
}

// 0x4d76a0 (folder, group, instance, &out, load, name): files the object (group, instance) picks in the lot list or, when a
// neighbourhood is current and the instance is odd, in its list (with the id maps), unless an object with its id is there.
bool __fastcall StandLoadObject(void *face0, void *, uint32_t group, uint16_t instance, void **out, bool load, const char *name)
{
    gLog.insert(gLog.end(), {0x4d76a0u, group, instance, out != nullptr, load, TextHash(name)});
    cTSObjectFolder *f = FolderOf(face0);
    const unsigned i = (group * 5 + instance) % kLoadable;
    Fake *o = &gW.obj[i];
    const uint32_t id = o->ret[28];
    const int32_t portal = int32_t(o->ret[73]);
    if (portal >= 0 && uint32_t(portal) >= f->mPortals.size()) return 0;
    if (Contains(f->mObjects, o) || f->mObjectsById.count(id)) return 0;
    if (f->mGlobals && (Contains(*f->mGlobals, o) || f->mGlobalIds->count(id))) return 0;
    if (f->mGlobals && (instance & 1)) {
        f->mGlobals->push_back(FolderRef(o));
        (*f->mGlobalIds)[id].Assign(o);
    } else {
        f->mObjects.push_back(FolderRef(o));
        f->mObjectsById[id].Assign(o);
    }
    if (out && (instance % 7 != 5 || gW.owner % 2)) *out = AddRefd(o); // sometimes filed without handing it out
    return 1;
}
uint32_t __fastcall StandImport(void *face0, void *)
{
    gLog.push_back(0x4d5d00u);
    (void)face0;
    return gW.importAnswer;
}
void __fastcall StandLoadCustom(void *, void *, bool removeSegments, const FolderNameMap *names)
{
    gLog.insert(gLog.end(), {0x4cfc20u, uint32_t(removeSegments), uint32_t(names->size())});
    for (const auto &e : *names) gLog.insert(gLog.end(), {e.first, TextHash(e.second.s.mString)});
}
bool __fastcall StandReadName(void *, void *, uint32_t group, uint32_t instance, cRZString *out)
{
    gLog.insert(gLog.end(), {0x4d8850u, group, instance});
    if ((gW.readNameMask >> ((group * 3 + instance) % 32)) & 1) return 0;
    static const char *const kTexts[] = {"N001", "n001", "N002", "Downtown"};
    out->mString += kTexts[(group + instance) % 4]; // appended: what the string held before shows
    return 1;
}
void __fastcall StandReadTranslation(void *table, void *, void *package)
{
    gLog.insert(gLog.end(), {0xc0b669u, table != nullptr, Map(P(package))});
}
uint32_t __cdecl StandKindValue()
{
    gLog.push_back(0xb39360u);
    return 0x20000u + gW.owner;
}
uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    gLog.insert(gLog.end(), {0x1c5031u, TextHash(path->mString)});
    return 1;
}
void __cdecl StandDirectoryOf(const cRZString *name, cRZString *out, uint32_t a, uint32_t b)
{
    gLog.insert(gLog.end(), {0xc0b150u, TextHash(name->mString), a, b});
    out->mString = "C:\\hood\\" + name->mString;
}
void *__fastcall StandScanCtor(uint8_t *self, void *, const cRZString *dir, uint32_t a, uint32_t b, uint32_t c)
{
    gLog.insert(gLog.end(), {0x1c48dau, TextHash(dir->mString), a, b, c});
    std::memset(self, 0, 0x5c);
    *reinterpret_cast<uint32_t *>(self + 8) = gW.dirCount;
    return self;
}
void __fastcall StandScanFind(void *, void *, cRZString *pattern, uint32_t flag)
{
    gLog.insert(gLog.end(), {0x1c63d4u, TextHash(pattern->mString), flag});
}
void *__fastcall StandScanEntry(void *, void *, uint32_t i)
{
    gLog.insert(gLog.end(), {0x1c5047u, i});
    return &gEntries[i % 8];
}
void __fastcall StandEntryPath(uint32_t *entry, void *, cRZString *out)
{
    const uint32_t i = uint32_t(entry - gEntries);
    gLog.insert(gLog.end(), {0x1c509fu, i});
    char text[48];
    std::snprintf(text, sizeof text, "C:\\hood\\Pkg%u.package", unsigned((i * 7 + gW.owner) % 3));
    out->mString = text;
}
void __fastcall StandScanDtor(void *, void *) { gLog.push_back(0x1c49ebu); }
uint8_t __cdecl StandIsFile(cRZString *path, uint32_t flag)
{
    gLog.insert(gLog.end(), {0x1c1931u, TextHash(path->mString), flag});
    return uint8_t(TextHash(path->mString) & 1);
}
uint8_t __cdecl StandDeleteA(cRZString *path, uint32_t flag)
{
    gLog.insert(gLog.end(), {0x1c5fa0u, TextHash(path->mString), flag});
    return 1;
}
uint8_t __cdecl StandDeleteB(cRZString *path)
{
    gLog.insert(gLog.end(), {0x1c2e25u, TextHash(path->mString)});
    return 1;
}
// The message's 0x2c bytes come from the allocator (the image's RZMalloc 0x1be3b0 behind 0x1c03b7, our RZMemory::Malloc);
// the constructor stand-in hands out the message fake instead and frees the block (logged by presence: heap addresses differ).
void *__fastcall StandMessageCtor(void *memory, void *)
{
    gLog.insert(gLog.end(), {0x1c033du, memory != nullptr});
    if (memory) RZMemory::Free(memory);
    return &gW.outMsg;
}
void *__cdecl StandMessageServer() { return &gW.server; }
uint32_t __cdecl StandCommonImpl4(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    gLog.insert(gLog.end(), {0x1d0c00u, a, Map(b), c, d, e});
    Str(b)->mString = "Option" + std::to_string(gW.owner % 3);
    return 1;
}
void __fastcall StandWalk5(std::set<uint32_t> *ids, void *, uint32_t arg, void *object)
{
    gLog.insert(gLog.end(), {0x1c0458u, Map(arg), P(object), uint32_t(ids->size())});
    for (uint32_t id : *ids) gLog.push_back(id);
}
void __fastcall StandWalk6(std::set<uint32_t> *ids, void *, uint32_t arg, void *object)
{
    gLog.insert(gLog.end(), {0x1c081eu, Map(arg), P(object), uint32_t(ids->size())});
    for (uint32_t id : *ids) gLog.push_back(id);
}
void *__fastcall StandVersionConstruct(uint32_t *self, void *)
{
    gLog.push_back(0x1c98d6u);
    std::memset(self, 0, 0x30);
    return self;
}
void __fastcall StandVersionDestruct(void *, void *) { gLog.push_back(0x1c9901u); }
uint8_t __fastcall StandGetMemory(void *, void *, uint32_t *total, uint32_t *available)
{
    gLog.push_back(0x1c9c01u);
    *total = gW.memTotal;
    *available = gW.memAvail;
    return 1;
}

// ---- the folder's state ----

void PushRefs(Blob &b, const FolderObjects &v)
{
    b.insert(b.end(), {uint32_t(v.size()), uint32_t(v.capacity())});
    for (const auto &ref : v) b.push_back(Map(P(ref.Get())));
}
void PushIds(Blob &b, const FolderIdMap &m)
{
    b.insert(b.end(), {uint32_t(m.size()), uint32_t(m.bucket_count())});
    for (const auto &e : m) b.insert(b.end(), {e.first, Map(P(e.second.Get()))});
}
void Dump(Blob &b, const cTSObjectFolder *f)
{
    b.insert(b.end(), {0xD0D0u, f->mRefCount, f->mLoaded, f->mRegistered, f->mImporting, f->mLoadingGlobals,
                       Map(P(f->mFramework.Get())), Map(P(f->mLotObject.Get()))});
    PushRefs(b, f->mLotScripts);
    b.push_back(uint32_t(f->mGroupObjects.size()));
    uint32_t current = 0xffffffff, currentIds = 0xffffffff, at = 0;
    for (const auto &e : f->mGroupObjects) {
        b.push_back(TextHash(e.first.s.mString));
        PushRefs(b, e.second);
        if (&e.second == f->mGlobals) current = at;
        ++at;
    }
    b.push_back(uint32_t(f->mGroupIds.size()));
    at = 0;
    for (const auto &e : f->mGroupIds) {
        b.push_back(TextHash(e.first.s.mString));
        PushIds(b, e.second);
        if (&e.second == f->mGlobalIds) currentIds = at;
        ++at;
    }
    b.insert(b.end(), {current, currentIds, f->mGlobals != nullptr, f->mGlobalIds != nullptr});
    PushIds(b, f->mObjectsById);
    PushRefs(b, f->mObjects);
    PushRefs(b, f->mPortals);
    b.push_back(uint32_t(f->mPackageInfos.size()));
    for (const auto &info : f->mPackageInfos) b.insert(b.end(), {TextHash(info.mName.c_str()), info.mFlag, uint32_t(info.mEntries.size())});
    b.push_back(uint32_t(f->mCachedResources.size()));
    for (const FolderRef &v : f->mCachedResources) b.push_back(Map(P(v.Get())));
    b.insert(b.end(), {uint32_t(f->mSaveIndex.size()), uint32_t(f->mSaveIndex.capacity())});
    for (uint32_t v : f->mSaveIndex) b.push_back(v);
    b.push_back(uint32_t(f->mMessageIds.size()));
    for (uint32_t v : f->mMessageIds) b.push_back(v);
    b.push_back(f->mMessageCount);
}
void DumpCounts(Blob &b)
{
    unsigned count;
    Fake *all = AllFakes(count);
    b.push_back(0xC0C0u);
    for (unsigned i = 0; i < count; ++i) b.push_back(uint32_t(all[i].refs));
    for (auto &n : gNames) b.push_back(n.s.mRefCount);
    b.insert(b.end(), {gW.nextFw, gW.nextBeh, gW.nextTag, gW.nextLot, gW.nextNew, gW.nextPool, gW.asks});
}

// ---- globals and patches ----

struct Fixture {
    difftest::Context &ctx;
    static constexpr unsigned kGlobalCount = 8;
    static constexpr uint32_t kGlobals[kGlobalCount] = {0x10c95d4, 0x10c95d8, 0x10c9378, 0x10faf6c,
                                                        0x10cc288, 0x10cc290, 0x10c9390, 0x10c93f4};
    uint32_t saved[kGlobalCount];
    bool builtAllocator = false;
    pworld::Patches patches;

    struct AllocService {
        void **vt;
    } alloc;
    void *allocVt[8] = {};
    static void *__fastcall Alloc(AllocService *, void *, uint32_t bytes) { return RZMemory::Malloc(bytes); }
    static void __fastcall Free(AllocService *, void *, void *block)
    {
        if (block) RZMemory::Free(block);
    }

    uint32_t savedOptionMask = 0;
    bool loaders;

    // `loaders`: the loaders themselves under test (tests/ts_object_folder_load.cpp), not stood in. The option mask is set (its
    // first read would fill it from 32 option texts) and restored afterwards.
    explicit Fixture(difftest::Context &c, bool realLoaders = false) : ctx(c), loaders(realLoaders)
    {
        gCtx = &ctx;
        BuildVTables();
        for (unsigned i = 0; i < kGlobalCount; ++i) saved[i] = *ctx.image.At<uint32_t>(kGlobals[i]);
        auto *ga = GameAddress<GeneralAllocator>(0x10cb098);
        const auto *bytes = reinterpret_cast<const uint8_t *>(ga);
        bool zero = true;
        for (size_t i = 0; i < sizeof(GeneralAllocator); ++i) zero = zero && bytes[i] == 0;
        if (zero) ga->Construct(nullptr, 0, 0, 0, nullptr, nullptr), builtAllocator = true;
        allocVt[3] = reinterpret_cast<void *>(&Alloc);
        allocVt[4] = reinterpret_cast<void *>(&Free);
        alloc.vt = allocVt;
        *ctx.image.At<void *>(0x10c95d4) = &alloc;
        *ctx.image.At<int32_t>(0x10c95d8) = INT32_MIN;
        *ctx.image.At<void *>(0x10c9378) = &gW.service;
        *ctx.image.At<void *>(0x10faf6c) = &gW.catalog;
        *ctx.image.At<void *>(0x10cc288) = &gW.cached;
        *ctx.image.At<void *>(0x10cc290) = &gW.singC;
        *ctx.image.At<void *>(0x10c9390) = gDirectorVt;
        *ctx.image.At<int32_t>(0x10c93f4) = INT32_MIN;

        patches.Heap();
        if (loaders) {
            savedOptionMask = *ctx.image.At<uint32_t>(0x10faf94);
            *ctx.image.At<uint32_t>(0x10faf94) = 0x5;
        } else {
            patches.Both(0x4d76a0, &cTSObjectFolder::LoadObject, &StandLoadObject); // tested: tests/ts_object_folder_load.cpp
            patches.Both(0x4d5d00, &cTSObjectFolder::ImportPackages, &StandImport);
            patches.Both(0x4cfc20, &cTSObjectFolder::LoadCustom, &StandLoadCustom);
            patches.Both(0x4d8850, &cTSObjectFolder::ReadGlobalName, &StandReadName);
        }
        patches.Both(0xc0b669, &GUIDTranslation::ReadFrom, &StandReadTranslation);
        patches.Both(0xb39360, &cTSProductInfo::RunningProductMask, &StandKindValue);
        patches.Both(0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory); // ours too (lane LY)
        patches.Both(0xc0b150, &BuildNeighborhoodCharactersPath, &StandDirectoryOf);
        patches.Both(0x1c48da, &DirectoryScanAdapters::Construct, &StandScanCtor);
        patches.Both(0x1c63d4, &DirectoryScan::SetPattern, &StandScanFind);
        patches.Both(0x1c5047, &DirectoryScan::EntryAt, &StandScanEntry);
        patches.Both(0x1c509f, &dscan::Entry::FullPath, &StandEntryPath);
        patches.Both(0x1c49eb, &DirectoryScanAdapters::Destruct, &StandScanDtor);
        patches.Both(0x1c1931, &PathAttributesMatch, &StandIsFile); // ours too (lane MA)
        patches.Both(0x1c5fa0, &RemoveDirectoryPath, &StandDeleteA);
        patches.Both(0x1c2e25, &PathDelete, &StandDeleteB);
        patches.Both(0x1c033d, &cRZMessage2Standard::Construct, &StandMessageCtor);
        patches.Both(0x9c5a89, &GetCachedMessageServer, &StandMessageServer);
        patches.Both(0x1d0c00, &appinit::GetAppOptionText, &StandCommonImpl4);
        patches.Both(0x1c0458, &MessageIdSet::AddNotifications, &StandWalk5);
        patches.Both(0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6);
        patches.Both(0x1c98d6, &appbase::cRZVersion::Construct, &StandVersionConstruct);
        patches.Both(0x1c9901, &appbase::cRZVersion::Destruct, &StandVersionDestruct);
        patches.Both(0x1c9c01, &appbase::cRZVersion::GetMemory, &StandGetMemory);

        NT_TIB *tib = reinterpret_cast<NT_TIB *>(NtCurrentTeb());
        gStackTop = reinterpret_cast<uintptr_t>(tib->StackBase);
        for (unsigned i = 0; i < kNames; ++i) {
            gNames[i].s.Construct(kNameText[i]);
            gNames[i].s.AsInterface()->AddRef();
        }
    }
    ~Fixture()
    {
        for (unsigned i = 0; i < kNames; ++i) gNames[i].s.Destruct();
        for (unsigned i = 0; i < kGlobalCount; ++i) *ctx.image.At<uint32_t>(kGlobals[i]) = saved[i];
        if (loaders) *ctx.image.At<uint32_t>(0x10faf94) = savedOptionMask;
        if (builtAllocator) difftest_alloc::ShutdownAndRelease(GameAddress<GeneralAllocator>(0x10cb098));
        gCtx = nullptr;
    }
};

template <class R = uint32_t, class... A> R CallSlot(void *object, int slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return (*static_cast<Fn *const *>(object))[slot](object, args...);
}

} // namespace ik
} // namespace
