// Differential tests for the small world predicates of lane 261211k: 0x7dfdc0 IsAtGroundLevel, 0x7dfa70 / 0x7dfc00
// TileHasDeckKind1 / 2, 0x7e1d40 IsKind8Definition, 0x7e20f0 IsDefinitionType5, 0x7e1820 IsKind8Object, 0x7e15a0
// IsSurfaceObject, 0x7e2130 ObjectOnDeckFoundation, 0x7e2400 AnyCornerAboveGround, 0x7e0600 RoomUnderTile, 0x7e06e0
// HasFloorOrStructureAt, 0x7e29a0 QuadrantEdgeCorners, 0x7e00f0 ObjectBelowTile and 0x7df3f0 ObjectDeckPosition.
// Both sides run against one fake world DB, partitions, pool, object, selector, definition, tracker and host (worldfx),
// whose answers come from a hash of the call's arguments and the case's seed; every fake call is logged by worldfx
// (arguments as words) and the tiles by value. The verified callees outside the predicates (0x7e1760, 0x7e2630, 0x7e0920,
// 0x7e1a00, 0x7e18d0) are stood in on both sides by logging hash stand-ins.
//
// 0x7de9f0 (the segment set of a kind-8 definition, worldobjects::CollectFootprintSegments) is stood in on both sides
// with a hash-derived set that is empty one time in four.
//
// Narrowings (docs/verification.md): ObjectDeckPosition's log drops an immediate repeat of its kind-4 query (0x7df533,
// see DropRepeatedKind4Query). IsSurfaceObject and IsKind8Definition are never given an object whose info is null
// (0x7e1d40 dereferences it unchecked at its first load of the object info, ORIGINAL-BUG), a tracker query that fails
// (0x7e15a0 never looks at the answer after the call, ORIGINAL-BUG) or a host whose next host is itself (the walk never
// ends).
#include "difftest.h"
#include "code_patch.h"
#include "worldfx.h"

#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldStructureQueries.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <set>
#include <string>
#include <vector>

using worldfx::Fake;
using worldfx::gLog;
using nTSWorld::WorldTile;

namespace {

uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
uint32_t Mix(uint32_t h, uint32_t v)
{
    h ^= v + 0x9e3779b9u + (h << 6) + (h >> 2);
    h *= 0x85ebca6bu;
    return h ^ (h >> 13);
}

uint32_t gSeed;
ULONG_PTR gStackLow, gStackHigh;

uint32_t Mixed(std::initializer_list<uint32_t> words)
{
    uint32_t h = gSeed;
    for (uint32_t w : words) h = Mix(h, w);
    return h;
}

void Note(const Fake *self, unsigned slot) { gLog.insert(gLog.end(), {self->id, slot}); }
template <unsigned Slot> uint32_t Plain(Fake *self, const uint32_t *)
{
    Note(self, Slot);
    return self->ret[Slot];
}
void LogTile(const WorldTile *t)
{
    gLog.insert(gLog.end(), {uint32_t(t->x), uint32_t(t->y), uint32_t(t->level), uint32_t(uint8_t(t->segments))});
}
// The segments byte of a tile built from a corner is left unset by 0x7e2400, so only x, y and level are logged.
void LogTile3(const WorldTile *t) { gLog.insert(gLog.end(), {uint32_t(t->x), uint32_t(t->y), uint32_t(t->level)}); }
void LogWords(uint32_t pointer, int n)
{
    const auto *p = reinterpret_cast<const uint32_t *>(uintptr_t(pointer));
    for (int i = 0; i < n; ++i) gLog.push_back(p[i]);
}

// ---- hash stand-ins of the verified callees ----
uint32_t Answer(uint32_t h) { return (h & 0xffff0000u) | ((h >> 9) % 100 < 50 ? 1u : 0u) | ((h & 0x7f) << 9); }
uint32_t Stand(uint32_t rva, std::initializer_list<uint32_t> words)
{
    gLog.insert(gLog.end(), {700u, rva & 0xffff, uint32_t(words.size())});
    uint32_t h = Mix(gSeed, rva);
    for (uint32_t w : words) {
        gLog.push_back(w);
        h = Mix(h, w);
    }
    return h;
}
uint32_t __cdecl StandHasKind(const uint32_t *key, uint32_t kind) { return Answer(Stand(0x7e1760, {*key, kind})); }
uint32_t __cdecl StandVertexDeck(const int32_t *v) { return Answer(Stand(0x7e2630, {uint32_t(v[0]), uint32_t(v[1]), uint32_t(v[2])})); }
uint32_t __cdecl StandKind4Tile(const uint32_t *t) { return Answer(Stand(0x7e0920, {t[0], t[1], t[2], t[3] & 0xff})); }
uint32_t __cdecl StandStructureNear(const uint32_t *t, void *subject)
{
    return Answer(Stand(0x7e1a00, {t[0], t[1], t[2], t[3] & 0xff, P(subject)}));
}
uint32_t __cdecl StandFlat(const uint32_t *t) { return Answer(Stand(0x7e18d0, {t[0], t[1], t[2], t[3] & 0xff})); }

struct Stands {
    shape::StandIn hasKind{0x7e1760u, &worldcatalog::DeckFoundationHasKind, &StandHasKind};
    shape::StandIn vertexDeck{0x7e2630u, &worldheights::VertexTouchesDeckFoundation, &StandVertexDeck};
    shape::StandIn kind4Tile{0x7e0920u, &worldheights::IsDeckFoundationKind4Tile, &StandKind4Tile};
    shape::StandIn structureNear{0x7e1a00u, &worldstructure::StructureNear, &StandStructureNear};
    shape::StandIn flat{0x7e18d0u, &worldstructure::IsTileFlat, &StandFlat};
};

// ---- the fakes ----
Fake gDb, gParts, gPool, gObj, gMain, gObjects, gSel, gMasterSel, gDef, gTracker, gHost[3], gTable;
uint32_t gAttr3f, gAttr2a, gAttrMain3f, gAttrMain2a;
int32_t gKind, gForwards, gKey[3], gFlagsField, gTypeField, gFlagsOk, gHasMaster, gHasDef, gHasInfo;
float gKeyXy[2];
uint32_t gIdOdds, gShares, gVf116, gTableFlags, gHostMode, gHostCount;
int32_t gCount;

uint32_t DbHasFloor(Fake *self_, const uint32_t *a)
{
    Note(self_, 50);
    LogTile(reinterpret_cast<const WorldTile *>(uintptr_t(a[0])));
    gLog.push_back(a[1] & 0xff);
    gLog.push_back(a[2] & 0xff);
    return Mixed({a[1] & 0xff, a[2] & 0xff, 0x50}) | 0xff00u;
}
uint32_t DbVisibility(Fake *self_, const uint32_t *a)
{
    Note(self_, 49);
    LogTile(reinterpret_cast<const WorldTile *>(uintptr_t(a[0])));
    gLog.push_back(a[1]);
    return Mixed({a[1], 0x49}) % 3 != 0 ? 0x4101u : 0x4100u;
}
uint32_t DbAbove(Fake *self_, const uint32_t *a)
{
    Note(self_, 56);
    const auto *t = reinterpret_cast<const WorldTile *>(uintptr_t(a[0]));
    LogTile3(t);
    return Mixed({uint32_t(t->x), uint32_t(t->y), uint32_t(t->level), 0x56}) % 5 == 0 ? 0x5601u : 0x5600u;
}
uint32_t DbDeck(Fake *self_, const uint32_t *a)
{
    Note(self_, 58);
    const auto *t = reinterpret_cast<const WorldTile *>(uintptr_t(a[0]));
    LogTile(t);
    return Mixed({uint32_t(t->x), uint32_t(t->y), uint32_t(t->level), 0x58}) % 7;
}
uint32_t DbCount(Fake *self_, const uint32_t *a)
{
    Note(self_, 65);
    LogTile3(reinterpret_cast<const WorldTile *>(uintptr_t(a[0])));
    return uint32_t(gCount);
}
uint32_t DbObjectAt(Fake *self_, const uint32_t *a)
{
    Note(self_, 67);
    LogTile3(reinterpret_cast<const WorldTile *>(uintptr_t(a[1])));
    gLog.push_back(a[0]);
    gLog.push_back(a[2] & 0xff);
    return Mixed({a[0], 0x67}) % 100 < gIdOdds ? 1u + a[0] : 0u;
}
uint32_t PartsRoom(Fake *self_, const uint32_t *a)
{
    Note(self_, 80);
    LogWords(a[0], 3);
    gLog.push_back(a[1]);
    gLog.push_back(a[2] & 0xff);
    return Mixed({a[1], 0x80}) % 3;
}
uint32_t PoolIn(Fake *self_, const uint32_t *a)
{
    Note(self_, 15);
    gLog.push_back(a[0]);
    gLog.push_back(a[1]);
    return Mixed({a[0], a[1], 0x15}) % 3 == 0 ? 0x1501u : 0x1500u;
}
uint32_t ObjAttr(Fake *self, const uint32_t *a)
{
    Note(self, 13);
    gLog.push_back(a[0]);
    const bool main = self == &gMain;
    if (a[0] == 0x3f) return main ? gAttrMain3f : gAttr3f;
    if (a[0] == 0x2a) return main ? gAttrMain2a : gAttr2a;
    return 0x5a5a5a5au;
}
uint32_t ObjKey(Fake *self_, const uint32_t *a)
{
    Note(self_, 42);
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    std::memcpy(out, gKeyXy, 8);
    std::memcpy(out + 2, &gKey[2], 4);
    return a[0];
}
uint32_t ObjQi(Fake *self_, const uint32_t *a)
{
    Note(self_, 0);
    gLog.push_back(a[0]);
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = P(&gTracker);
    return 1;
}
uint32_t SelMaster(Fake *self_, const uint32_t *)
{
    Note(self_, 27);
    return gHasMaster ? P(&gMasterSel) : 0u;
}
uint32_t MasterDef(Fake *self_, const uint32_t *)
{
    Note(self_, 4);
    return gHasDef ? P(&gDef) : 0u;
}
uint32_t DefTryField(Fake *self_, const uint32_t *a)
{
    Note(self_, 4);
    gLog.push_back(a[0]);
    if (!gFlagsOk) return 0;
    *reinterpret_cast<int32_t *>(uintptr_t(a[1])) = gFlagsField;
    return 0x3301u;
}
uint32_t DefGetField(Fake *self_, const uint32_t *a)
{
    Note(self_, 3);
    gLog.push_back(a[0]);
    return uint32_t(gTypeField);
}
uint32_t TableFlags(Fake *self_, const uint32_t *a)
{
    Note(self_, 3);
    gLog.push_back(a[0]);
    return gTableFlags;
}
uint32_t FindObject(Fake *self_, const uint32_t *a)
{
    Note(self_, 29);
    gLog.push_back(a[0]);
    return a[0] == 0 ? 0u : (a[0] % 4 == 0 ? 0u : P(&gObj));
}
uint32_t HostGetMain(Fake *self, const uint32_t *)
{
    Note(self, 11);
    const uint32_t i = uint32_t(self - gHost);
    return (gHostMode >> i & 1) ? P(&gMain) : 0u;
}
uint32_t HostNext(Fake *self, const uint32_t *)
{
    Note(self, 7);
    const uint32_t i = uint32_t(self - gHost);
    return i + 1 < gHostCount ? P(&gHost[i + 1]) : 0u;
}
uint32_t TrackerHost(Fake *self_, const uint32_t *)
{
    Note(self_, 6);
    return gHostCount ? P(&gHost[0]) : 0u;
}
uint32_t gSharesOdds;
uint32_t ObjShares(Fake *self_, const uint32_t *a)
{
    Note(self_, 176);
    gLog.push_back(a[0] == P(&gObj));
    return Mixed({0x176}) % 100 < gSharesOdds ? 0x1701u : 0x1700u;
}
uint32_t ObjVf116(Fake *self_, const uint32_t *)
{
    Note(self_, 116);
    return gVf116 ? 0x11601u : 0x11600u;
}

struct World {
    worldfx::Scope scope;
    worldfx::Catalog cat;
    Stands stands;
    World()
    {
        GetCurrentThreadStackLimits(&gStackLow, &gStackHigh);
        gDb.Reset(800);
        gParts.Reset(801);
        gPool.Reset(802);
        gObj.Reset(803);
        gMain.Reset(804);
        gObjects.Reset(805);
        gSel.Reset(806);
        gMasterSel.Reset(807);
        gDef.Reset(808);
        gTracker.Reset(809);
        gTable.Reset(813);
        for (unsigned i = 0; i < 3; ++i) gHost[i].Reset(810 + i);
        scope.Set(worldfx::kWorldDbCell, &gDb);
        cat.Rebuild();
        cat.Plug(scope);
        cat.App().Set(26, 0, 0, [](Fake *self, const uint32_t *) { Note(self, 26); return P(&gObjects); });
        gDb.Set(38, 0, P(&gPool));
        gDb.Set(39, 0, P(&gParts));
        gDb.Set(49, 2, 0, &DbVisibility);
        gDb.Set(50, 3, 0, &DbHasFloor);
        gDb.Set(56, 1, 0, &DbAbove);
        gDb.Set(58, 1, 0, &DbDeck);
        gDb.Set(65, 1, 0, &DbCount);
        gDb.Set(67, 3, 0, &DbObjectAt);
        gParts.Set(80, 3, 0, &PartsRoom);
        gPool.Set(15, 2, 0, &PoolIn);
        gObjects.Set(29, 1, 0, &FindObject);
        for (Fake *o : {&gObj, &gMain}) {
            o->Set(0, 2, 0, &ObjQi);
            o->Set(1, 0, 0, &Plain<1>);
            o->Set(2, 0, 0, &Plain<2>);
            o->Set(13, 1, 0, &ObjAttr);
        }
        gObj.Set(42, 1, 0, &ObjKey);
        gObj.Set(64, 0, P(&gTable), &Plain<64>);
        gObj.Set(116, 0, 0, &ObjVf116);
        gObj.Set(176, 1, 0, &ObjShares);
        gObj.Set(98, 0, 0, [](Fake *self, const uint32_t *) { Note(self, 98); return uint32_t(gKind); });
        gObj.Set(104, 0, 0, [](Fake *self, const uint32_t *) { Note(self, 104); return uint32_t(gForwards) | 0xffffff00u; });
        gTable.Set(3, 1, 0, &TableFlags);
        gSel.Set(27, 0, 0, &SelMaster);
        gMasterSel.Set(4, 0, 0, &MasterDef);
        gDef.Set(4, 2, 0, &DefTryField);
        gDef.Set(3, 1, 0, &DefGetField);
        gTracker.Set(2, 0, 0, &Plain<2>);
        gTracker.Set(6, 0, 0, &TrackerHost);
        for (Fake &h : gHost) {
            h.Set(1, 0, 0, &Plain<1>);
            h.Set(2, 0, 0, &Plain<2>);
            h.Set(7, 0, 0, &HostNext);
            h.Set(11, 0, 0, &HostGetMain);
        }
        gObj.Set(61, 0, P(&gSel), &Plain<61>);
        worldfx::gLogging = false;
    }
    ~World() { worldfx::gLogging = true; }
};

// ---- one call ----
struct Out {
    uint32_t r = 0;
    float f[6] = {};
    std::vector<uint32_t> log;
};

template <class F> Out Go(F &&f)
{
    Out o;
    gLog.clear();
    f(o);
    o.log = gLog;
    for (auto &v : o.log)
        if (v >= gStackLow && v < gStackHigh) v = 0;
    return o;
}

bool Same(const Out &a, const Out &b)
{
    return a.r == b.r && std::memcmp(a.f, b.f, sizeof(a.f)) == 0 && a.log == b.log;
}

std::string Describe(const Out &a, const Out &b)
{
    std::string s;
    char buf[16];
    size_t i = 0;
    while (i < a.log.size() && i < b.log.size() && a.log[i] == b.log[i]) ++i;
    s += "first difference at " + std::to_string(i) + ": ";
    for (size_t k = i > 4 ? i - 4 : 0; k < i + 6 && k < a.log.size(); ++k) s += (std::snprintf(buf, sizeof buf, " %x", a.log[k]), buf);
    s += " |";
    for (size_t k = i > 4 ? i - 4 : 0; k < i + 6 && k < b.log.size(); ++k) s += (std::snprintf(buf, sizeof buf, " %x", b.log[k]), buf);
    return s;
}

#define CHECK_SAME(name, a, b, i)                                                                                      \
    do {                                                                                                               \
        ++ctx.cases;                                                                                                   \
        if (!Same(a, b))                                                                                               \
            ctx.Fail("%s case %d: result %x / %x, %s", name, i, a.r, b.r, Describe(a, b).c_str()); \
    } while (0)

// A random object's state.
void RandomObject(std::mt19937 &g)
{
    gSeed = g();
    gAttr3f = g() % 3 == 0 ? 8u : g() % 20;
    gAttr2a = g() % 3 == 0 ? (1u << 12) | (1u << 13) * (g() & 1) : g();
    gAttrMain3f = g() % 3 == 0 ? 8u : g() % 20;
    gAttrMain2a = g() % 3 == 0 ? 1u << 12 : g();
    gKind = g() % 3 == 0 ? 8 : int32_t(g() % 12);
    gForwards = int32_t(g() & 1);
    gHasMaster = g() % 5 != 0;
    gHasDef = g() % 5 != 0;
    gFlagsOk = g() % 4 != 0;
    gFlagsField = g() % 2 ? 8 : int32_t(g() % 16);
    gTypeField = g() % 2 ? 5 : int32_t(g() % 9);
    gHostCount = g() % 4;
    gHostMode = g() % 8;
    gHasInfo = 1;
}

WorldTile RandomTile(std::mt19937 &g)
{
    return WorldTile{int32_t(g() % 40) - 4, int32_t(g() % 40) - 4, int32_t(g() % 6) - 2, int8_t(g() % 16 ? g() % 16 : 0xf), {}};
}

} // namespace

DIFF_TEST(World_Predicates_Tiles, 0x7dfdc0)
{
    World world;
    using Tile = bool(__cdecl *)(const WorldTile *);
    std::mt19937 g(5);
    const struct {
        uint32_t rva;
        Tile ours;
        const char *name;
    } fns[] = {{0x7dfdc0, &worldheights::IsAtGroundLevel, "IsAtGroundLevel"},
               {0x7dfa70, &worldheights::TileHasDeckKind1, "TileHasDeckKind1"},
               {0x7dfc00, &worldheights::TileHasDeckKind2, "TileHasDeckKind2"},
               {0x7e0600, &worldheights::RoomUnderTile, "RoomUnderTile"}};
    for (const auto &fn : fns) {
        const Tile orig = ctx.Original<Tile>(fn.rva);
        for (int i = 0; i < 1500; ++i) {
            gSeed = g();
            const WorldTile tile = RandomTile(g);
            const Out a = Go([&](Out &o) { o.r = orig(&tile) & 0xff; });
            const Out b = Go([&](Out &o) { o.r = fn.ours(&tile) & 0xff; });
            CHECK_SAME(fn.name, a, b, i);
        }
    }
}

DIFF_TEST(World_Predicates_CornerAboveGround, 0x7e2400)
{
    World world;
    using Fn = bool(__cdecl *)(const WorldTile *);
    const Fn orig = ctx.Original<Fn>(0x7e2400);
    std::mt19937 g(7);
    for (int i = 0; i < 2000; ++i) {
        gSeed = g();
        const WorldTile tile{int32_t(g() % 40) - 4, int32_t(g() % 40) - 4, int32_t(g() % 6) - 2, 0, {}};
        const Out a = Go([&](Out &o) { o.r = orig(&tile) & 0xff; });
        const Out b = Go([&](Out &o) { o.r = worldheights::AnyCornerAboveGround(&tile) & 0xff; });
        CHECK_SAME("AnyCornerAboveGround", a, b, i);
    }
}

DIFF_TEST(World_Predicates_HasFloorOrStructureAt, 0x7e06e0)
{
    World world;
    using Fn = bool(__cdecl *)(const nTSWorld::WorldPoint *, uint32_t, uint32_t, uint32_t);
    const Fn orig = ctx.Original<Fn>(0x7e06e0);
    std::mt19937 g(11);
    for (int i = 0; i < 4000; ++i) {
        gSeed = g();
        const nTSWorld::WorldPoint point{float(g() % 640) * 0.0625f - 2.0f, float(g() % 640) * 0.0625f - 2.0f, int32_t(g() % 4) - 1};
        const uint32_t a1 = g() & 1, a2 = g() & 1, a3 = g() & 1;
        const Out a = Go([&](Out &o) { o.r = orig(&point, a1, a2, a3) & 0xff; });
        const Out b = Go([&](Out &o) { o.r = worldheights::HasFloorOrStructureAt(&point, a1 != 0, a2 != 0, a3 != 0) & 0xff; });
        CHECK_SAME("HasFloorOrStructureAt", a, b, i);
    }
}

DIFF_TEST(World_Predicates_EdgeCorners, 0x7e29a0)
{
    World world;
    using Fn = void(__cdecl *)(float *, uint32_t, const int32_t *, const int32_t *);
    const Fn orig = ctx.Original<Fn>(0x7e29a0);
    std::mt19937 g(13);
    const uint32_t bits[] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800};
    for (int i = 0; i < 4000; ++i) {
        const uint32_t bit = bits[g() % 12];
        const int32_t tile[3] = {int32_t(g() % 40) - 4, int32_t(g() % 40) - 4, int32_t(g() % 6) - 2};
        const int32_t facing = int32_t(g() % 16) - 4;
        const Out a = Go([&](Out &o) { orig(o.f, bit, tile, &facing); });
        const Out b = Go([&](Out &o) { worldheights::QuadrantEdgeCorners(o.f, bit, tile, &facing); });
        CHECK_SAME("QuadrantEdgeCorners", a, b, i);
    }
}

DIFF_TEST(World_Predicates_ObjectKinds, 0x7e1d40)
{
    World world;
    using Fn = bool(__cdecl *)(ifaces::cTSObject *);
    std::mt19937 g(17);
    const struct {
        uint32_t rva;
        Fn ours;
        const char *name;
    } fns[] = {{0x7e1d40, &worldheights::IsKind8Definition, "IsKind8Definition"},
               {0x7e20f0, &worldheights::IsDefinitionType5, "IsDefinitionType5"},
               {0x7e1820, &worldheights::IsKind8Object, "IsKind8Object"},
               {0x7e15a0, &worldheights::IsSurfaceObject, "IsSurfaceObject"}};
    auto *subject = reinterpret_cast<ifaces::cTSObject *>(&gObj);
    for (const auto &fn : fns) {
        const Fn orig = ctx.Original<Fn>(fn.rva);
        for (int i = 0; i < 2000; ++i) {
            RandomObject(g);
            if (fn.rva == 0x7e15a0 && gForwards) gHostCount = gHostCount ? gHostCount : 1u;
            const Out a = Go([&](Out &o) { o.r = orig(subject) & 0xff; });
            const Out b = Go([&](Out &o) { o.r = fn.ours(subject) & 0xff; });
            CHECK_SAME(fn.name, a, b, i);
        }
        // The null object: IsDefinitionType5 and IsSurfaceObject answer false.
        if (fn.rva == 0x7e20f0 || fn.rva ==0x7e15a0) {
            ++ctx.cases;
            if ((orig(nullptr) & 0xff) != (fn.ours(nullptr) & 0xff)) ctx.Fail("%s(null)", fn.name);
        }
    }
}

DIFF_TEST(World_Predicates_ObjectOnDeckFoundation, 0x7e2130)
{
    World world;
    using Fn = bool(__cdecl *)(ifaces::cTSObject *, const float *);
    const Fn orig = ctx.Original<Fn>(0x7e2130);
    auto *subject = reinterpret_cast<ifaces::cTSObject *>(&gObj);
    std::mt19937 g(19);
    for (int i = 0; i < 4000; ++i) {
        RandomObject(g);
        gAttr2a = (g() & 1) << 13 | (g() & 0x1f);
        const float position[3] = {float(g() % 640) * 0.0625f - 2.0f, float(g() % 640) * 0.0625f - 2.0f, float(int32_t(g() % 6) - 2)};
        const Out a = Go([&](Out &o) { o.r = orig(subject, position) & 0xff; });
        const Out b = Go([&](Out &o) { o.r = worldheights::ObjectOnDeckFoundation(subject, position) & 0xff; });
        CHECK_SAME("ObjectOnDeckFoundation", a, b, i);
    }
}

DIFF_TEST(World_Predicates_ObjectBelowTile, 0x7e00f0)
{
    World world;
    using Fn = bool(__cdecl *)(const WorldTile *, ifaces::cTSObject *);
    const Fn orig = ctx.Original<Fn>(0x7e00f0);
    auto *subject = reinterpret_cast<ifaces::cTSObject *>(&gObj);
    std::mt19937 g(23);
    for (int i = 0; i < 4000; ++i) {
        RandomObject(g);
        const WorldTile above = RandomTile(g);
        gCount = int32_t(g() % 4);
        gIdOdds = 60 + g() % 41;
        gSharesOdds = g() % 50;
        gVf116 = g() % 4 != 0;
        gTableFlags = g() % 3 == 0 ? 8u : g() % 16;
        const int32_t level = above.level - 1;
        gKey[2] = g() % 4 ? level : level + 1;
        gKeyXy[0] = float(above.x) + (g() % 5 ? 0.0f : 1.0f);
        gKeyXy[1] = float(above.y) + (g() % 5 ? 0.0f : 1.0f);
        ifaces::cTSObject *const other = g() % 4 ? subject : nullptr;
        const Out a = Go([&](Out &o) { o.r = orig(&above, other) & 0xff; });
        const Out b = Go([&](Out &o) { o.r = worldheights::ObjectBelowTile(&above, other) & 0xff; });
        CHECK_SAME("ObjectBelowTile", a, b, i);
    }
}

// 0x7de9f0 stand-in: the segment set of a kind-8 definition, derived from gSeed (none in a quarter of the cases).
using Segment = worldobjects::FootprintSegment;
using SegmentSet = worldobjects::FootprintSegmentSet;

// The allocator service the segment set's allocator reaches (cache 0x10c95d4, guard 0x10c95d8): slot 3 allocates on the
// process heap, slot 4 frees, slots 1 and 2 are the holder's AddRef and Release. It is not logged: both sides allocate.
Fake gAllocator;
uint32_t __cdecl AllocateBlock(Fake *, const uint32_t *a) { return uint32_t(reinterpret_cast<uintptr_t>(::operator new(a[0]))); }
uint32_t __cdecl FreeBlock(Fake *, const uint32_t *a) { ::operator delete(reinterpret_cast<void *>(a[0])); return 0; }

void __cdecl StandSegments(ifaces::cTSObject *, SegmentSet *out)
{
    std::mt19937 h(gSeed * 2654435761u + 17);
    const int count = int(h() % 4) == 0 ? 0 : 1 + int(h() % 3);
    for (int i = 0; i < count; ++i) {
        Segment seg;
        const float x = float(h() % 40), y = float(h() % 40);
        const float w = 0.5f * float(1 + h() % 4), d = 0.5f * float(1 + h() % 4);
        const float box[6] = {x, y, 0.0f, x + w, y + d, float(h() % 3)};
        std::memcpy(seg.v, box, sizeof(box));
        out->insert(seg);
    }
}

// The original asks IsDeckFoundationKind4Tile about the same quadrant a second time when the first answer is no (the
// call at 0x7df533 pushes the quadrant of 0x7df523 again, where the reversed quadrant looks intended); the answer of a
// pure function cannot change, so ours asks once. The log of both sides drops an immediate repeat of that stand call.
void DropRepeatedKind4Query(Out &o)
{
    constexpr size_t kEntry = 7; // 700, 0x920, 4 and the tile's four words
    std::vector<uint32_t> kept;
    for (size_t i = 0; i < o.log.size();) {
        const bool kind4 = i + kEntry <= o.log.size() && o.log[i] == 700u && o.log[i + 1] == 0x920u;
        if (kind4 && kept.size() >= kEntry && std::equal(o.log.begin() + i, o.log.begin() + i + kEntry, kept.end() - kEntry)) {
            i += kEntry;
            continue;
        }
        kept.push_back(o.log[i++]);
    }
    o.log = kept;
}

DIFF_TEST(World_Predicates_ObjectDeckPosition, 0x7df3f0)
{
    World world;
    shape::StandIn segments{0x7de9f0u, &worldobjects::CollectFootprintSegments, &StandSegments};
    gAllocator.Reset(814);
    gAllocator.Set(1, 0, 0);
    gAllocator.Set(2, 0, 0);
    gAllocator.Set(3, 1, 0, &AllocateBlock);
    gAllocator.Set(4, 1, 0, &FreeBlock);
    world.scope.Set(0x10c95d4, &gAllocator);
    world.scope.SetWord(0x10c95d8, 0x80000000u);
    using Fn = float *(__cdecl *)(float *, ifaces::cTSObject *, int32_t, const float *, int32_t);
    const Fn orig = ctx.Original<Fn>(0x7df3f0);
    auto *subject = reinterpret_cast<ifaces::cTSObject *>(&gObj);
    std::mt19937 g(29);
    for (int i = 0; i < 3000; ++i) {
        RandomObject(g);
        const int32_t deck = g() % 2 ? -1 : int32_t(g() % 4);
        const float position[3] = {float(g() % 640) * 0.0625f, float(g() % 640) * 0.0625f, float(g() % 4)};
        const int32_t rotation = int32_t(g() % 8);
        Out a = Go([&](Out &o) { o.r = orig(o.f, subject, deck, position, rotation) == o.f; });
        Out b = Go([&](Out &o) { o.r = worldheights::ObjectDeckPosition(o.f, subject, deck, position, rotation) == o.f; });
        DropRepeatedKind4Query(a);
        DropRepeatedKind4Query(b);
        CHECK_SAME("ObjectDeckPosition", a, b, i);
    }
}

DIFF_TEST(World_Predicates_IsPointInLotEdgeBand, 0x7e1f00)
{
    worldfx::Scope scope;
    worldfx::gLogging = true;
    Fake db;
    db.Reset(900);
    float maxX = 40.0f;
    float maxY = 50.0f;
    db.SetFloatFn(77, 0, [](Fake *, const uint32_t *) { return 0.0f; });
    db.SetFloatFn(78, 0, [](Fake *, const uint32_t *) { return 0.0f; });
    scope.Set(worldfx::kWorldDbCell, &db);

    using Fn = bool(__cdecl *)(const nTSWorld::WorldPoint *, uint32_t, int32_t, int32_t);
    const Fn orig = ctx.Original<Fn>(0x7e1f00);

    std::mt19937 g(31);
    const float coords[] = {-5.0f, -0.001f, 0.0f,  0.001f, 3.5f,  4.0f,   7.999f, 8.0f,   8.001f,
                            11.9f, 12.0f,   12.1f, 19.9f,  20.0f, 20.1f,  27.9f,  28.0f,  28.1f,
                            31.9f, 32.0f,   32.1f, 39.9f,  40.0f, 40.1f,  49.9f,  50.0f,  50.1f,
                            std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                            -std::numeric_limits<float>::infinity()};
    const float maxVals[] = {20.0f, 30.5f, 40.0f, 50.25f, 60.0f, 0.0f, -10.5f};
    const int32_t offsets[] = {0, 4, 8, 12, -2};
    const int32_t widths[] = {0, 4, 8, -1};
    const uint32_t orients[] = {0, 1, 2, 3, 4, 5, 0xffffffffu};

    for (int i = 0; i < 1500; ++i) {
        maxX = maxVals[g() % (sizeof(maxVals) / sizeof(maxVals[0]))];
        maxY = maxVals[g() % (sizeof(maxVals) / sizeof(maxVals[0]))];
        db.SetFloat(77, 0, maxX);
        db.SetFloat(78, 0, maxY);
        const nTSWorld::WorldPoint pt{coords[g() % (sizeof(coords) / sizeof(coords[0]))],
                                      coords[g() % (sizeof(coords) / sizeof(coords[0]))],
                                      int32_t(g() % 5) - 1};
        const uint32_t orient = orients[g() % (sizeof(orients) / sizeof(orients[0]))];
        const int32_t offset = offsets[g() % (sizeof(offsets) / sizeof(offsets[0]))];
        const int32_t width = widths[g() % (sizeof(widths) / sizeof(widths[0]))];
        Out a = Go([&](Out &o) { o.r = orig(&pt, orient, offset, width) ? 1u : 0u; });
        Out b = Go([&](Out &o) { o.r = worldheights::IsPointInLotEdgeBand(&pt, orient, offset, width) ? 1u : 0u; });
        CHECK_SAME("IsPointInLotEdgeBand", a, b, i);
    }
}

DIFF_TEST(World_Predicates_IsPointInLotRoadZone, 0x7e1420)
{
    worldfx::Scope scope;
    worldfx::Catalog cat;
    worldfx::gLogging = true;
    cat.Rebuild();
    cat.Plug(scope);

    Fake db, gsc, lotInfo, baseInfo;
    db.Reset(910);
    gsc.Reset(911);
    lotInfo.Reset(912);
    baseInfo.Reset(913);
    scope.Set(worldfx::kWorldDbCell, &db);

    bool inWorld = true;
    bool hasFlag80 = true;
    uint32_t rotation = 0;
    float maxX = 40.0f;
    float maxY = 50.0f;

    cat.App().Set(23, 0, P(&gsc));
    gsc.Set(9, 0, P(&lotInfo));
    lotInfo.Set(4, 0, P(&baseInfo));

    using Fn = bool(__cdecl *)(const nTSWorld::WorldPoint *, uint32_t);
    const Fn orig = ctx.Original<Fn>(0x7e1420);

    const float coords[] = {-1.0f, 0.0f,  4.0f,  7.9f,  8.0f,  8.1f,  10.0f, 11.9f, 12.0f, 12.1f,
                            16.0f, 19.9f, 20.0f, 20.1f, 25.0f, 27.9f, 28.0f, 28.1f, 30.0f, 31.9f,
                            32.0f, 32.1f, 35.0f, 39.9f, 40.0f, 40.1f, 49.9f, 50.0f, 50.1f};
    const uint32_t flagList[] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 0x100u, 0x107u, 0xf8u};
    const int32_t levels[] = {0, 0, 0, 0, 1, -1, 2};
    std::mt19937 g(37);

    for (int i = 0; i < 2000; ++i) {
        inWorld = (g() % 5) != 0;
        hasFlag80 = (g() % 4) != 0;
        rotation = g() % 5;
        maxX = (g() % 2) ? 40.0f : 30.0f;
        maxY = (g() % 2) ? 50.0f : 30.0f;
        const uint32_t junkA = (g() & 0xffu) << 8;
        const uint32_t junkB = (g() & 0xffu) << 8;

        db.Set(69, 1, junkA | (inWorld ? 1u : 0u));
        db.SetFloat(77, 0, maxX);
        db.SetFloat(78, 0, maxY);
        baseInfo.Set(10, 0, rotation);
        baseInfo.Set(24, 1, junkB | (hasFlag80 ? 1u : 0u));

        const nTSWorld::WorldPoint pt{coords[g() % (sizeof(coords) / sizeof(coords[0]))],
                                      coords[g() % (sizeof(coords) / sizeof(coords[0]))],
                                      levels[g() % (sizeof(levels) / sizeof(levels[0]))]};
        const uint32_t flags = flagList[g() % (sizeof(flagList) / sizeof(flagList[0]))];
        Out a = Go([&](Out &o) { o.r = orig(&pt, flags) ? 1u : 0u; });
        Out b = Go([&](Out &o) { o.r = worldheights::IsPointInLotRoadZone(&pt, flags) ? 1u : 0u; });
        CHECK_SAME("IsPointInLotRoadZone", a, b, i);
    }
}
