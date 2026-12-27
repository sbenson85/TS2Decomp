// nTSWorld::cProxyManager's collect and substitution passes (lane 261208r, campaign world-lot WL-3c), with its factory
// and the helper module's wall edits: original (by RVA) against ours over a stand-in catalog, world database, partition
// manager and roof manager, comparing the call log, the four maps, answers and the heap blocks left behind.
// fakes: cITSCatalog, cIWorldDB, cIPartitionManager, cIWorldRoof, cIPatternProduct, cIRoofPatternProduct, cIWallPartProduct
// Narrowings: the manager's four maps always exist (Init ran) and the database always has its partition and roof
// managers where a pass uses them (the passes do not check); the wall edits also run without a partition manager.
// WorldTile's padding bytes are not compared (the game passes an iterator's quadrant struct, ours a tile of its own).
#include "difftest.h"
#include "ts_services_fixture.h"
#include "ts/cITSCatalogProduct.h"
#include "vt_pairs.h"
#include "world/WorldWallEdits.h"
#include "world/cPartitionManager.h"
#include "world/cProxyManager.h"
#include "world_proxy_no_memory.h"

#include <cstring>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {
using nTSWorld::cProxyManager;
using nTSWorld::PatternNameSet;
using nTSWorld::WorldName;
using nTSWorld::WorldTile;
using Segment = worldstructure::WallSegment;
using Blob = std::vector<uint32_t>;

// Names the world, the maps and the catalog draw from: case variants of each other and one past the short-string size.
const char *const kNames[] = {"alpha", "ALPHA", "beta", "Beta", "gamma", "delta", "a pattern with a long name", "zeta"};
constexpr uint32_t kNameCount = 8, kKeys = 10;

Blob *sLog;
void Log(std::initializer_list<uint32_t> words) { sLog->insert(sLog->end(), words); }
uint32_t Text(const char *text)
{
    if (!text) return 0;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 16777619u;
    return h;
}
uint32_t NameIndex(const char *name)
{
    for (uint32_t i = 0; i < kNameCount; ++i)
        if (name && _stricmp(name, kNames[i]) == 0) return i;
    return kNameCount;
}

#define MATERIAL void SetSideValues(uint32_t, uint32_t, uint32_t) override {} void UnidentifiedMaterialSlot1() override {} void UnidentifiedMaterialSlot2() override {} void UnidentifiedMaterialSlot3() override {} void UnidentifiedMaterialSlot4() override {} void UnidentifiedMaterialSlot5() override {} void UnidentifiedMaterialSlot6() override {} void SetKindOneFlag(uint32_t) override {} void UnidentifiedMaterialSlot8() override {} void SetMaterialValue(uint32_t) override {} void UnidentifiedMaterialSlot10() override {} void UnidentifiedMaterialSlot11() override {} void UnidentifiedMaterialSlot12() override {} void NoteNamedMaterial() override {} void UnidentifiedMaterialSlot14() override {} void SetObjectSortValue(uint32_t) override {} void SetFireplaceValue(uint32_t) override {} void UnidentifiedMaterialSlot17() override {} void UnidentifiedMaterialSlot18() override {} void UnidentifiedMaterialSlot19() override {} int32_t SortKey() override { return 0; } float ScoreScale() override { return 0; } float ScoreBase() override { return 0; } void UnidentifiedMaterialSlot23() override {} void UnidentifiedMaterialSlot24() override {} void UnidentifiedMaterialSlot25() override {} bool GetSideValues(uint32_t, uint32_t *, uint32_t *, uint32_t *) override { return false; } void UnidentifiedMaterialSlot27() override {} \
    bool SortsFirst() override { return false; } void UnidentifiedMaterialSlot30() override {} const char *GetMaterialName() override { return nullptr; } void UnidentifiedMaterialSlot32() override {} void UnidentifiedMaterialSlot33() override {} bool GetResource(uint32_t *) override { return false; }
#define FACES(KeyType, Id)                                                                                              \
    bool QueryInterface(uint32_t riid, void **out) override;                                                            \
    uint32_t AddRef() override { Log({0xa1, Id}); return 2; }                                                           \
    uint32_t Release() override { Log({0xa2, Id}); return 1; }                                                          \
    MATERIAL                                                                                                            \
    bool IsSubstitute() override { Log({0xa3, Id}); return substitute; }                                                \
    void SetId(uint32_t) override {}                                                                                    \
    void SetDefaultKey(KeyType) override {}                                                                             \
    KeyType GetKey() override { Log({0xa4, Id}); return key; }                                                          \
    KeyType GetDefaultKey() override { Log({0xa5, Id}); return standIn; }                                               \
    bool HasOwnDefault() override { Log({0xa6, Id}); return own; }                                                      \
    uint32_t id = 0;                                                                                                    \
    bool substitute = false, own = false;                                                                               \
    KeyType key{};                                                                                                      \
    KeyType standIn{};

struct FakeDefault : cIWallPatternDefault {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 2; }
    uint32_t Release() override { Log({0xb1, id}); return 1; }
    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    const char *DefaultPatternName() override { Log({0xb2, id}); return name; }
    uint32_t id = 0;
    const char *name = nullptr;
};
struct FakePattern : cIPatternProduct {
    void UnidentifiedSlot0() override {} void UnidentifiedSlot1() override {} void UnidentifiedSlot2() override {} void UnidentifiedSlot3() override {} void UnidentifiedSlot4() override {} void UnidentifiedSlot5() override {}
    uint32_t PatternType() override { return 0; }
    const char *PatternName() override { Log({0xc1, id}); return world; }
    const char *MaterialName() override { return nullptr; } // slot 8: cProxyManager never calls it
    const char *DisplayName() override { return nullptr; }
    float RouteCost() override { return 0.0f; }
    const char *OrderingName() override { return nullptr; }
    FACES(const char *, 0x100 + id)
    const char *world = nullptr;
};
bool FakePattern::QueryInterface(uint32_t, void **) { return false; }
struct FakeRoof : cIRoofPatternProduct {
    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void UnidentifiedSlot3() override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    void UnidentifiedSlot6() override {}
    uint32_t RoofPatternKey() override { return 0; }
    const char *TopTexture() override { return nullptr; }
    const char *TopNormalMapTexture() override { return nullptr; }
    bool IsTopNormalMapEnabled() override { return false; }
    const char *UnderTexture() override { return nullptr; }
    const char *EdgesTexture() override { return nullptr; }
    const char *TrimTexture() override { return nullptr; }
    FACES(uint32_t, 0x200 + id)
};
bool FakeRoof::QueryInterface(uint32_t, void **) { return false; }
struct FakePart : cIWallPartProduct {
    void UnidentifiedSlot0() override {} void UnidentifiedSlot1() override {} void UnidentifiedSlot2() override {} void UnidentifiedSlot3() override {} void UnidentifiedSlot4() override {} void UnidentifiedSlot5() override {} void UnidentifiedSlot6() override {} void UnidentifiedSlot7() override {} void UnidentifiedSlot8() override {} void UnidentifiedSlot9() override {} void UnidentifiedSlot10() override {} void UnidentifiedSlot11() override {} void UnidentifiedSlot12() override {} void UnidentifiedSlot13() override {} void UnidentifiedSlot14() override {} void UnidentifiedSlot15() override {} void UnidentifiedSlot16() override {} void UnidentifiedSlot17() override {} void SetSide(uint32_t) override {} void UnidentifiedSlot19() override {} void UnidentifiedSlot20() override {} void UnidentifiedSlot21() override {} void CreatePart(uint32_t, void **) override {}
    uint32_t PartKey() override { Log({0xc2, id}); return partKey; }
    // The answer moves with each question: the wall edit asks twice.
    int32_t Kind() override { Log({0xc3, id}); return kinds[asked++ % 3]; }
    uint8_t UnidentifiedQueryA() override { return 0; }
    uint8_t UnidentifiedQueryB() override { return 0; }
    uint8_t UnidentifiedQueryC() override { return 0; }
    uint8_t UnidentifiedQueryD() override { return 0; }
    uint8_t UnidentifiedQueryE() override { return 0; }
    int32_t GraphRole() override { return 0; }
    uint8_t IsSolid() override { return 0; }
    uint8_t DividesRoomKind2() override { return 0; }
    uint8_t DividesRoomKind1() override { return 0; }
    uint8_t DividesRoomKind0() override { return 0; }
    uint8_t UsesRoleGraphs() override { return 0; }
    FACES(uint32_t, 0x300 + id)
    void UnidentifiedSlot30() override {}
    void UnidentifiedSlot31() override {}
    void UnidentifiedSlot33() override {}
    void UnidentifiedSlot34() override {}
    void UnidentifiedSlot39() override {}
    uint32_t partKey = 0, asked = 0;
    int32_t kinds[3] = {};
    FakeDefault *answer = nullptr;
    bool succeeds = false;
};
bool FakePart::QueryInterface(uint32_t riid, void **out)
{
    Log({0xc4, id, riid});
    if (answer) *out = static_cast<cIWallPatternDefault *>(answer);
    return succeeds;
}

// ---- the stand-ins ----

struct Fake {
    void **table;
};

struct Scene {
    FakePattern patterns[2][kNameCount]; // [type][name]
    FakePattern fallbackPattern;
    FakeRoof roofs[kKeys];
    FakeRoof defaultRoof;
    FakePart parts[kKeys];
    FakeDefault defaults[kKeys];
    bool hasPattern[2][kNameCount], hasFallback[2], hasRoof[kKeys], hasDefaultRoof, hasPart[kKeys], hasById[kKeys];
    uint32_t floorNames;       // bits of the names the floor uses
    uint32_t wallNames;        // and the walls
    uint32_t floorSeed = 0;
    uint32_t roofKey = 0;
    bool hasPartitions = true, grows = false;
    int32_t minX = 0, minY = 0, minLevel = 0, maxX = 0, maxY = 0, maxLevel = 0;
    std::vector<Segment> walls, unnamed;

    void Draw(std::mt19937 &rng)
    {
        auto flag = [&](uint32_t oneIn) { return rng() % oneIn != 0; };
        for (uint32_t t = 0; t < 2; ++t) {
            hasFallback[t] = flag(2);
            for (uint32_t n = 0; n < kNameCount; ++n) {
                FakePattern &p = patterns[t][n];
                hasPattern[t][n] = flag(2);
                p.id = t * 16 + n;
                p.substitute = !flag(3);
                p.own = flag(3);
                p.standIn = kNames[rng() % kNameCount];
                p.world = rng() % 8 ? kNames[rng() % kNameCount] : nullptr;
            }
        }
        fallbackPattern.id = 99;
        fallbackPattern.own = flag(3);
        fallbackPattern.standIn = kNames[rng() % kNameCount];
        fallbackPattern.world = kNames[rng() % kNameCount];
        hasDefaultRoof = flag(4);
        defaultRoof.id = 99;
        defaultRoof.key = 0x7700;
        for (uint32_t k = 0; k < kKeys; ++k) {
            hasRoof[k] = flag(2);
            roofs[k].id = k;
            roofs[k].own = flag(3);
            roofs[k].key = 0x100 + rng() % 64;
            roofs[k].standIn = rng() % kKeys;
            hasPart[k] = flag(3);
            hasById[k] = flag(3);
            FakePart &part = parts[k];
            part.id = k;
            part.own = flag(3);
            part.standIn = rng() % kKeys;
            part.partKey = rng() % kKeys;
            for (int32_t &kind : part.kinds) kind = int32_t(rng() % 7);
            if (rng() % 2) part.kinds[1] = part.kinds[2] = part.kinds[0];
            defaults[k].id = k;
            defaults[k].name = rng() % 6 ? kNames[rng() % kNameCount] : nullptr;
            // A part that fails may still leave an answer behind (released all the same).
            part.succeeds = flag(3);
            part.answer = part.succeeds || rng() % 4 == 0 ? &defaults[k] : nullptr;
        }
        floorNames = rng() & 0xff;
        wallNames = rng() & 0xff;
        floorSeed = rng();
        roofKey = rng() % kKeys;
        grows = !flag(4);
        minX = int32_t(rng() % 3) - 1;
        minY = int32_t(rng() % 3) - 1;
        minLevel = int32_t(rng() % 3) - 1;
        maxX = minX + int32_t(rng() % 3);
        maxY = minY + int32_t(rng() % 3);
        maxLevel = minLevel + int32_t(rng() % 2);
        auto fill = [&](std::vector<Segment> &list) {
            list.clear();
            list.reserve(256);
            for (uint32_t i = 0, n = rng() % 7; i < n; ++i) {
                Segment s{};
                s.from = {float(rng() % 16), float(rng() % 16), int32_t(rng() % 2)};
                s.to = {float(rng() % 16), float(rng() % 16), int32_t(rng() % 2)};
                list.push_back(s);
            }
        };
        fill(walls);
        fill(unnamed);
    }
};
Scene *sScene;

uint32_t Hash(const Segment &s)
{
    uint32_t words[6];
    std::memcpy(words, &s, sizeof(words));
    uint32_t h = 17;
    for (uint32_t w : words) h = (h ^ w) * 0x9e3779b1u;
    return h >> 8;
}
void LogSegment(const Segment &s)
{
    uint32_t words[6];
    std::memcpy(words, &s, sizeof(words));
    sLog->insert(sLog->end(), words, words + 6);
}

// catalog
void *__fastcall FindWallPart(Fake *, void *, uint32_t id)
{
    Log({18, id});
    return id < kKeys && sScene->hasById[id] ? static_cast<cIWallPartEntry *>(&sScene->parts[id]) : nullptr;
}
void *__fastcall FindWallPartByKey(Fake *, void *, uint32_t key)
{
    Log({19, key});
    return key < kKeys && sScene->hasPart[key] ? static_cast<cIWallPartProduct *>(&sScene->parts[key]) : nullptr;
}
void *__fastcall FindPattern(Fake *, void *, uint32_t type, const char *name, uint32_t orDefault)
{
    Log({42, type, Text(name), orDefault & 0xff});
    const uint32_t n = NameIndex(name);
    if (type < 2 && n < kNameCount && sScene->hasPattern[type][n]) return static_cast<cIPatternProduct *>(&sScene->patterns[type][n]);
    if (type < 2 && (orDefault & 0xff) && sScene->hasFallback[type]) return static_cast<cIPatternProduct *>(&sScene->fallbackPattern);
    return nullptr;
}
void *__fastcall FindRoofPattern(Fake *, void *, uint32_t key, uint32_t orDefault)
{
    Log({67, key, orDefault & 0xff});
    if (key < kKeys && sScene->hasRoof[key]) return static_cast<cIRoofPatternProduct *>(&sScene->roofs[key]);
    return (orDefault & 0xff) && sScene->hasDefaultRoof ? static_cast<cIRoofPatternProduct *>(&sScene->defaultRoof) : nullptr;
}
void *__fastcall GetDefaultRoofPattern(Fake *)
{
    Log({68});
    return sScene->hasDefaultRoof ? static_cast<cIRoofPatternProduct *>(&sScene->defaultRoof) : nullptr;
}
Fake sCatalog;
void *__fastcall GetCatalog(Fake *) { return &sCatalog; }

// roof manager
void __fastcall SetRoofPattern(Fake *, void *, uint32_t key) { Log({216, key}); }
uint32_t __fastcall GetRoofPattern(Fake *)
{
    Log({238});
    return sScene->roofKey;
}
Fake sRoofs;

// partition manager
uint32_t Add(uint32_t what, std::vector<Segment> &list, uint32_t id, const WorldName *a, const WorldName *b, const Segment *s)
{
    Log({what, id, a ? Text(a->text) : 1, b ? Text(b->text) : 1});
    LogSegment(*s);
    if (list.size() < 64) list.push_back(*s);
    return 1;
}
bool __fastcall AddWall(Fake *, void *, uint32_t id, const WorldName *a, const WorldName *b, const Segment *s) { return Add(14, sScene->walls, id, a, b, s); }
bool __fastcall AddUnnamedWall(Fake *, void *, uint32_t id, const Segment *s) { return Add(16, sScene->unnamed, id, nullptr, nullptr, s); }
bool __fastcall AddBareSegment(Fake *, void *, uint32_t id, const Segment *s) { return Add(18, sScene->walls, id, nullptr, nullptr, s); }
bool __fastcall AddFence(Fake *, void *, uint32_t id, const WorldName *a, const WorldName *b, const Segment *s) { return Add(20, sScene->walls, id, a, b, s); }
bool Remove(uint32_t what, std::vector<Segment> &list, const Segment *s)
{
    Log({what});
    LogSegment(*s);
    for (size_t i = 0; i < list.size(); ++i)
        if (std::memcmp(&list[i], s, sizeof(Segment)) == 0) {
            list.erase(list.begin() + i);
            return true;
        }
    return false;
}
bool __fastcall RemoveWall(Fake *, void *, const Segment *s) { return Remove(15, sScene->walls, s); }
bool __fastcall RemoveUnnamedWall(Fake *, void *, const Segment *s) { return Remove(17, sScene->unnamed, s); }
bool __fastcall RemoveBareSegment(Fake *, void *, const Segment *s) { return Remove(19, sScene->walls, s); }
bool __fastcall RemoveFence(Fake *, void *, const Segment *s) { return Remove(21, sScene->walls, s); }
// Posts: whether a vertex has one and its id follow from the vertex and the round's seed; the id is sometimes past the
// catalog (kKeys and up) so every branch of RemovePostAt is reached. Shaped like cPartitionManager's slots 59 / 65 / 32 / 33.
uint32_t sPostSeed = 0;
uint32_t FloatBits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, sizeof(b));
    return b;
}
uint32_t PostHash(const nTSWorld::LayerVertex *v)
{
    uint32_t h = sPostSeed;
    for (const uint32_t w : {FloatBits(v->x), FloatBits(v->y), uint32_t(v->level)}) h = (h ^ w) * 0x9e3779b1u;
    return h ^ h >> 15;
}
void LogVertex(const nTSWorld::LayerVertex *v) { Log({FloatBits(v->x), FloatBits(v->y), uint32_t(v->level)}); }
bool __fastcall HasPost(Fake *, void *, const nTSWorld::LayerVertex *v) { Log({59}); LogVertex(v); return PostHash(v) % 4 != 0; }
uint32_t __fastcall GetPostId(Fake *, void *, const nTSWorld::LayerVertex *v) { Log({65}); LogVertex(v); return PostHash(v) / 4 % (kKeys + 3); }
bool __fastcall RemovePostAs(Fake *, void *, const nTSWorld::LayerVertex *v, uint32_t id) { Log({32, id}); LogVertex(v); return true; }
bool __fastcall RemovePost(Fake *, void *, const nTSWorld::LayerVertex *v) { Log({33}); LogVertex(v); return true; }
void __fastcall SetWallPattern(Fake *, void *, const WorldName *name, const Segment *s)
{
    Log({36, Text(name->text)});
    LogSegment(*s);
    // Sometimes the list grows under the loop: the count was read before it.
    if (sScene->grows && sScene->walls.size() < 12) sScene->walls.push_back(*s);
}
uint32_t __fastcall GetWallId(Fake *, void *, const Segment *s)
{
    Log({50});
    LogSegment(*s);
    return Hash(*s) % kKeys;
}
WorldName *__fastcall GetWallRecord(Fake *, void *, WorldName *out, const Segment *s)
{
    Log({51});
    LogSegment(*s);
    const uint32_t n = Hash(*s) % (kNameCount + 2);
    out->text = n < kNameCount && (sScene->wallNames >> n & 1) ? kNames[n] : nullptr;
    return out;
}
void __fastcall WallPatternNames(Fake *, void *, PatternNameSet *out)
{
    Log({53});
    for (uint32_t n = 0; n < kNameCount; ++n)
        if (sScene->wallNames >> n & 1) out->insert(kNames[n]);
}
uint32_t __fastcall SegmentCount(Fake *)
{
    Log({55});
    return uint32_t(sScene->walls.size());
}
Segment *At(std::vector<Segment> &list, uint32_t i, Segment *out)
{
    if (i < list.size()) *out = list[i];
    else *out = Segment{};
    return out;
}
Segment *__fastcall GetSegment(Fake *, void *, Segment *out, uint32_t i)
{
    Log({56, i});
    return At(sScene->walls, i, out);
}
uint32_t __fastcall UnnamedWallCount(Fake *)
{
    Log({66});
    return uint32_t(sScene->unnamed.size());
}
Segment *__fastcall GetUnnamedWall(Fake *, void *, Segment *out, uint32_t i)
{
    Log({67, i});
    return At(sScene->unnamed, i, out);
}
uint32_t __fastcall UnnamedWallId(Fake *, void *, const Segment *s)
{
    Log({74});
    LogSegment(*s);
    return Hash(*s) / kKeys % kKeys;
}
Fake sPartitions;

// world database
void LogTile(const WorldTile *t) { Log({uint32_t(t->x), uint32_t(t->y), uint32_t(t->level), uint32_t(uint8_t(t->segments))}); }
void __fastcall SetFloorPattern(Fake *, void *, const WorldName *name, const WorldTile *tile)
{
    Log({113, Text(name->text)});
    LogTile(tile);
}
void *__fastcall GetRoofs(Fake *) { return &sRoofs; }
void *__fastcall GetPartitions(Fake *) { return sScene->hasPartitions ? &sPartitions : nullptr; }
WorldName *__fastcall GetFloorPatternName(Fake *, void *, WorldName *out, const WorldTile *t)
{
    Log({143});
    LogTile(t);
    const uint32_t h = (uint32_t(t->x) * 7 + uint32_t(t->y) * 13 + uint32_t(t->level) * 29 + uint8_t(t->segments) + sScene->floorSeed) % (kNameCount + 2);
    out->text = h < kNameCount && (sScene->floorNames >> h & 1) ? kNames[h] : nullptr;
    return out;
}
void __fastcall GetPatternNames(Fake *, void *, PatternNameSet *out)
{
    Log({147});
    for (uint32_t n = 0; n < kNameCount; ++n)
        if (sScene->floorNames >> n & 1) out->insert(kNames[n]);
}
int32_t __fastcall MinX(Fake *) { return sScene->minX; }
int32_t __fastcall MinY(Fake *) { return sScene->minY; }
int32_t __fastcall MaxX(Fake *) { return sScene->maxX; }
int32_t __fastcall MaxY(Fake *) { return sScene->maxY; }
int32_t __fastcall MinLevel(Fake *) { return sScene->minLevel; }
int32_t __fastcall MaxLevel(Fake *) { return sScene->maxLevel; }
Fake sWorld;

template <class F> void *Fn(F *f) { return reinterpret_cast<void *>(f); }

// The tables, and the game's cached globals, world database and allocator pointed at them for the scope of a test.
struct World {
    void *globals[64]{}, *catalog[96]{}, *roofs[48]{}, *partitions[96]{}, *world[128]{};
    Fake globalsObject{globals};
    svcfx::AllocatorScope allocator;
    void **globalsCell, **worldCell, *savedGlobals, *savedWorld;

    explicit World(difftest::Context &ctx)
        : globalsCell(ctx.image.At<void *>(0x10cc288)), worldCell(ctx.image.At<void *>(0x10cc45c)), savedGlobals(*globalsCell),
          savedWorld(*worldCell)
    {
        globals[16] = Fn(GetCatalog);
        catalog[18] = Fn(FindWallPart), catalog[19] = Fn(FindWallPartByKey), catalog[42] = Fn(FindPattern);
        catalog[67] = Fn(FindRoofPattern), catalog[68] = Fn(GetDefaultRoofPattern);
        roofs[16] = Fn(SetRoofPattern), roofs[38] = Fn(GetRoofPattern);
        partitions[14] = Fn(AddWall), partitions[15] = Fn(RemoveWall), partitions[16] = Fn(AddUnnamedWall);
        partitions[17] = Fn(RemoveUnnamedWall), partitions[18] = Fn(AddBareSegment), partitions[20] = Fn(AddFence);
        partitions[19] = Fn(RemoveBareSegment), partitions[21] = Fn(RemoveFence), partitions[32] = Fn(RemovePostAs);
        partitions[33] = Fn(RemovePost), partitions[59] = Fn(HasPost), partitions[65] = Fn(GetPostId);
        partitions[36] = Fn(SetWallPattern), partitions[50] = Fn(GetWallId), partitions[51] = Fn(GetWallRecord);
        partitions[53] = Fn(WallPatternNames), partitions[55] = Fn(SegmentCount), partitions[56] = Fn(GetSegment);
        partitions[66] = Fn(UnnamedWallCount), partitions[67] = Fn(GetUnnamedWall), partitions[74] = Fn(UnnamedWallId);
        world[13] = Fn(SetFloorPattern), world[36] = Fn(GetRoofs), world[39] = Fn(GetPartitions);
        world[43] = Fn(GetFloorPatternName), world[47] = Fn(GetPatternNames);
        world[81] = Fn(MinX), world[82] = Fn(MinY), world[83] = Fn(MaxX), world[84] = Fn(MaxY);
        world[88] = Fn(MinLevel), world[89] = Fn(MaxLevel);
        sCatalog.table = catalog, sRoofs.table = roofs, sPartitions.table = partitions, sWorld.table = world;
        *globalsCell = &globalsObject;
        *worldCell = &sWorld;
    }
    ~World()
    {
        *globalsCell = savedGlobals;
        *worldCell = savedWorld;
    }
    static nTSWorld::cIWorldDB *Database() { return reinterpret_cast<nTSWorld::cIWorldDB *>(&sWorld); }
};

// A manager with its maps; `filled` is a bit mask over them (names 0-1, GUIDs 2-3) of those given entries.
cProxyManager *Make(std::mt19937 &rng, uint32_t filled)
{
    auto *p = new cProxyManager;
    p->cProxyManager::Init();
    for (int i = 0; i < 2; ++i) {
        if (filled >> i & 1)
            for (uint32_t k = 0, n = 1 + rng() % 4; k < n; ++k) {
                const cRZString key(kNames[rng() % kNameCount]);
                p->mNameMaps[i].Get()->mMap[key] = kNames[rng() % kNameCount];
            }
        if (filled >> (2 + i) & 1)
            for (uint32_t k = 0, n = 1 + rng() % 5; k < n; ++k) p->mGuidMaps[i].Get()->mMap[rng() % kKeys] = rng() % kKeys;
    }
    return p;
}

void Capture(Blob &out, const cProxyManager *p)
{
    for (const auto &map : p->mNameMaps) {
        out.push_back(uint32_t(map.Get()->mMap.size()));
        for (const auto &[key, value] : map.Get()->mMap) out.insert(out.end(), {Text(key.ToChar()), Text(value.ToChar())});
    }
    for (const auto &map : p->mGuidMaps) {
        out.push_back(uint32_t(map.Get()->mMap.size()));
        for (const auto &[key, value] : map.Get()->mMap) out.insert(out.end(), {key, value});
    }
}

void Check(difftest::Context &ctx, const Blob (&blobs)[2], const char *what, uint32_t a)
{
    if (blobs[0] != blobs[1])
        ctx.Fail("%s case %u: differs at word %u (sizes %u / %u)", what, a, uint32_t(vtpair::FirstDiff(blobs[0], blobs[1])),
                 uint32_t(blobs[0].size()), uint32_t(blobs[1].size()));
    ++ctx.cases;
}

// Runs one entry of the manager over drawn scenes. `answers` says whether it returns a bool.
template <class Ours> void Passes(difftest::Context &ctx, uint32_t rva, bool answers, Ours ours, uint32_t rounds)
{
    World world(ctx);
    static Scene scene;
    sScene = &scene;
    for (uint32_t round = 0; round < rounds; ++round) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(rva + round * 7919);
            scene.Draw(rng);
            for (auto &part : scene.parts) part.asked = 0;
            const uint32_t filled = round % 5 ? 15 : rng() % 16;
            cProxyManager *p = Make(rng, filled);
            blobs[side].reserve(1u << 15);
            sLog = &blobs[side];
            difftest::AllocationCounter heap;
            bool result = false;
            if (side) {
                result = ours(p, World::Database());
            } else if (answers) {
                result = ctx.Original<bool(__thiscall *)(void *, void *)>(rva)(p, World::Database());
            } else {
                ctx.Original<void(__thiscall *)(void *, void *)>(rva)(p, World::Database());
            }
            heap.Stop();
            if (answers) Log({0xd0, uint32_t(result)});
            Log({0xd1, uint32_t(heap.Blocks())});
            Capture(blobs[side], p);
            Log({uint32_t(scene.walls.size()), uint32_t(scene.unnamed.size())});
            p->cProxyManager::Shutdown();
            delete p;
        }
        Check(ctx, blobs, "pass", round);
    }
}

#define COLLECT(Name) [](cProxyManager *p, nTSWorld::cIWorldDB *w) { p->Name(w); return false; }
#define APPLY(Name) [](cProxyManager *p, nTSWorld::cIWorldDB *w) { return p->Name(w); }

void NullWorld(difftest::Context &ctx)
{
    std::mt19937 rng(5);
    cProxyManager *p = Make(rng, 15);
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        sLog = &blobs[side];
        if (side) p->cProxyManager::CollectFrom(nullptr);
        else ctx.Original<void(__thiscall *)(void *, void *)>(0x81b7e0)(p, nullptr);
        Log({side ? uint32_t(p->cProxyManager::ApplyTo(nullptr))
                  : uint32_t(ctx.Original<bool(__thiscall *)(void *, void *)>(0x81c2e0)(p, nullptr))});
        Capture(blobs[side], p);
    }
    Check(ctx, blobs, "null world", 0);
    p->cProxyManager::Shutdown();
    delete p;
}

// Every combination of the four passes' answers: with a scene where each pass finds something to replace, the pass
// whose map has an entry answers true and the others are not run.
void ApplyCombinations(difftest::Context &ctx)
{
    World world(ctx);
    static Scene scene;
    sScene = &scene;
    constexpr uint32_t kPasses[4] = {0x81cc10, 0x81c030, 0x81c350, 0x81cb40}; // in ApplyTo's order
    for (uint32_t mask = 0; mask < 16; ++mask) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(11);
            const auto force = [&] {
                std::mt19937 draw(11);
                scene.Draw(draw);
                for (auto &part : scene.parts) part.asked = 0;
                std::memset(scene.hasPattern, 0, sizeof(scene.hasPattern));
                scene.hasFallback[0] = scene.hasFallback[1] = true;
                scene.hasPart[1] = false, scene.hasPart[2] = true;
                scene.roofKey = 4, scene.hasRoof[4] = false, scene.hasRoof[3] = true;
            };
            cProxyManager *p = Make(rng, 0);
            if (mask & 1) p->mNameMaps[1].Get()->mMap[cRZString("alpha")] = "beta";
            if (mask & 2) p->mNameMaps[0].Get()->mMap[cRZString("alpha")] = "beta";
            if (mask & 4) p->mGuidMaps[0].Get()->mMap[1] = 2;
            if (mask & 8) p->mGuidMaps[1].Get()->mMap[4] = 3;
            blobs[side].reserve(1u << 15);
            sLog = &blobs[side];
            // Each pass whose bit is set does answer true here, so the mask is the combination ApplyTo combines.
            for (int i = 0; i < 4; ++i) {
                if (!(mask >> i & 1)) continue;
                force();
                if (!ctx.Original<bool(__thiscall *)(void *, void *)>(kPasses[i])(p, World::Database()))
                    ctx.Fail("combination %u: pass %d answers false", mask, i);
            }
            blobs[side].clear();
            force();
            const bool r = side ? p->cProxyManager::ApplyTo(World::Database())
                                : ctx.Original<bool(__thiscall *)(void *, void *)>(0x81c2e0)(p, World::Database());
            Log({uint32_t(r)});
            Capture(blobs[side], p);
            p->cProxyManager::Shutdown();
            delete p;
        }
        Check(ctx, blobs, "ApplyTo combination", mask);
    }
}

// ---- construction ----

void ObjectWords(Blob &out, const cProxyManager *p)
{
    out.insert(out.end(), {vtpair::ToGame(vtpair::WordAt(p, 0)), vtpair::ToGame(vtpair::WordAt(p, 4))});
    for (size_t at = 8; at < sizeof(cProxyManager); at += 4) out.push_back(vtpair::WordAt(p, at));
}

void ConstructCases(difftest::Context &ctx)
{
    for (uint32_t fill : {0x00u, 0xa5u, 0xffu}) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            alignas(4) unsigned char storage[sizeof(cProxyManager) + 8];
            std::memset(storage, int(fill), sizeof(storage));
            cProxyManager *const r = side ? nTSWorld::cProxyManagerAdapters::Construct(storage, nullptr)
                                          : ctx.Original<cProxyManager *(__thiscall *)(void *)>(0x81aad0)(storage);
            blobs[side].push_back(uint32_t(static_cast<void *>(r) == storage));
            ObjectWords(blobs[side], reinterpret_cast<cProxyManager *>(storage));
            for (size_t i = sizeof(cProxyManager); i < sizeof(storage); ++i) blobs[side].push_back(storage[i]);
        }
        Check(ctx, blobs, "constructor fill", fill);
    }
}

void CreateCases(difftest::Context &ctx)
{
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        blobs[side].reserve(32);
        difftest::AllocationCounter heap;
        nTSWorld::cIWorldProxies *const r = side ? cProxyManager::Create() : ctx.Original<nTSWorld::cIWorldProxies *(__cdecl *)()>(0x81ad10)();
        heap.Stop();
        auto *const p = static_cast<cProxyManager *>(r);
        blobs[side].insert(blobs[side].end(), {uint32_t(heap.Blocks()), uint32_t(heap.Bytes())});
        ObjectWords(blobs[side], p);
        ::operator delete(p, sizeof(cProxyManager));
    }
    Check(ctx, blobs, "Create", 0);
    // No memory: one request, a null answer.
    Blob none[2];
    for (int side = 0; side < 2; ++side) {
        proxyfx::FailNew noMemory(0);
        nTSWorld::cIWorldProxies *const r = side ? cProxyManager::Create() : ctx.Original<nTSWorld::cIWorldProxies *(__cdecl *)()>(0x81ad10)();
        none[side] = {uint32_t(r == nullptr), uint32_t(proxyfx::gNews)};
    }
    Check(ctx, none, "Create without memory", 0);
}

// ---- the wall edits ----

void WallEditCases(difftest::Context &ctx, uint32_t rva)
{
    World world(ctx);
    static Scene scene;
    sScene = &scene;
    for (uint32_t round = 0; round < 600; ++round) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(rva + round);
            scene.Draw(rng);
            for (auto &part : scene.parts) part.asked = 0;
            scene.hasPartitions = round % 7 != 0 || rva == 0x7f2070; // RemovePostAt does not check (ORIGINAL-BUG in src)
            sPostSeed = round * 0x2545f491u;
            // A segment in the list or not, and a part the catalog has or not.
            Segment segment{};
            const std::vector<Segment> &list = rva == 0x7f2010 ? scene.unnamed : scene.walls;
            if (!list.empty() && rng() % 2) segment = list[rng() % list.size()];
            const uint32_t id = rng() % (kKeys + 2);
            const WorldName a{kNames[rng() % kNameCount]}, b{kNames[rng() % kNameCount]};
            blobs[side].reserve(1024);
            sLog = &blobs[side];
            if (rva == 0x7f2070) {
                // A vertex on the segment grid, or a fractional one.
                nTSWorld::LayerVertex vertex;
                vertex.x = float(rng() % 8) * (rng() % 4 ? 1.0f : 0.25f), vertex.y = float(rng() % 8), vertex.level = int32_t(rng() % 4) - 1;
                if (side) worldwalls::RemovePostAt(&vertex);
                else ctx.Original<void(__cdecl *)(const nTSWorld::LayerVertex *)>(rva)(&vertex);
            } else if (rva == 0x7f1df0) {
                if (side) worldwalls::AddWallOfKind(&id, &segment, &a, &b);
                else ctx.Original<void(__cdecl *)(const uint32_t *, const Segment *, const WorldName *, const WorldName *)>(rva)(&id, &segment, &a, &b);
            } else if (side) {
                if (rva == 0x7f2200) worldwalls::RemoveWall(&segment);
                else if (rva == 0x7f2010) worldwalls::RemoveUnnamedWall(&segment);
                else if (rva == 0x7f2140) worldwalls::RemoveBareSegment(&segment);
                else worldwalls::RemoveFence(&segment);
            } else {
                ctx.Original<void(__cdecl *)(const Segment *)>(rva)(&segment);
            }
            Log({uint32_t(scene.walls.size()), uint32_t(scene.unnamed.size())});
        }
        Check(ctx, blobs, "wall edit", round);
    }
    scene.hasPartitions = true;
}

} // namespace

DIFF_TEST(ProxyManager_Construct, 0x81aad0) { ConstructCases(ctx); }
DIFF_TEST(ProxyManager_Create, 0x81ad10) { CreateCases(ctx); }
DIFF_TEST(ProxyManager_ClassId, 0x81ad70)
{
    const uint32_t original = ctx.Original<uint32_t(__cdecl *)()>(0x81ad70)();
    if (original != cProxyManager::ClassId()) ctx.Fail("class id: 0x%x against ours 0x%x", original, cProxyManager::ClassId());
    ++ctx.cases;
}
DIFF_TEST(ProxyManager_CollectFloorPatterns, 0x81b030) { Passes(ctx, 0x81b030, false, COLLECT(CollectFloorPatterns), 300); }
DIFF_TEST(ProxyManager_CollectWallPatterns, 0x81b810) { Passes(ctx, 0x81b810, false, COLLECT(CollectWallPatterns), 300); }
DIFF_TEST(ProxyManager_CollectWallParts, 0x81b3a0) { Passes(ctx, 0x81b3a0, false, COLLECT(CollectWallParts), 600); }
DIFF_TEST(ProxyManager_CollectRoofPattern, 0x81b750) { Passes(ctx, 0x81b750, false, COLLECT(CollectRoofPattern), 400); }
DIFF_TEST(ProxyManager_ApplyWallPatterns, 0x81cc10) { Passes(ctx, 0x81cc10, true, APPLY(ApplyWallPatterns), 600); }
DIFF_TEST(ProxyManager_ApplyFloorPatterns, 0x81c030) { Passes(ctx, 0x81c030, true, APPLY(ApplyFloorPatterns), 600); }
DIFF_TEST(ProxyManager_ApplyWallParts, 0x81c350) { Passes(ctx, 0x81c350, true, APPLY(ApplyWallParts), 1200); }
DIFF_TEST(ProxyManager_ApplyRoofPattern, 0x81cb40) { Passes(ctx, 0x81cb40, true, APPLY(ApplyRoofPattern), 600); }
DIFF_TEST(ProxyManager_CollectFrom, 0x81b7e0)
{
    Passes(ctx, 0x81b7e0, false, COLLECT(cProxyManager::CollectFrom), 600);
    NullWorld(ctx);
}
DIFF_TEST(ProxyManager_ApplyTo, 0x81c2e0)
{
    Passes(ctx, 0x81c2e0, true, APPLY(cProxyManager::ApplyTo), 1200);
    ApplyCombinations(ctx);
}
DIFF_TEST(WorldWalls_RemoveWall, 0x7f2200) { WallEditCases(ctx, 0x7f2200); }
DIFF_TEST(WorldWalls_RemoveUnnamedWall, 0x7f2010) { WallEditCases(ctx, 0x7f2010); }
DIFF_TEST(WorldWalls_AddWallOfKind, 0x7f1df0) { WallEditCases(ctx, 0x7f1df0); }
DIFF_TEST(WorldWalls_RemoveBareSegment, 0x7f2140) { WallEditCases(ctx, 0x7f2140); }
DIFF_TEST(WorldWalls_RemoveFence, 0x7f21a0) { WallEditCases(ctx, 0x7f21a0); }
DIFF_TEST(WorldWalls_RemovePostAt, 0x7f2070) { WallEditCases(ctx, 0x7f2070); }
