#pragma once
// lotfx: the world-lot fixture (lane 261206z, WL-1; docs/subsystems/world-lot.md section 6). One set of recording fakes and
// planted game cells for the lot's scene graph and world code: the terrain cutouts (tests/world_terrain_cutout.cpp) first,
// then the lot's builders, walls, floors, lighting and roofs (WL-B1, WL-B2, WL-4, WL-W1, WL-FL1, WL-R1). Its node half,
// for the "+4" geometry nodes (terrain cutout, rug), is tests/lotfx_node.h.
//
// It is svcfx (tests/ts_services_fixture.h) with a fixed cast: every fake below has its index, its cell and its handlers,
// so a test only Sets the slots its code calls. Arguments keep svcfx's strict kinds ('p' pointer, 'd' data, 'x' logged by
// the slot's custom): a slot a test leaves undeclared fails on any argument that is not zero.
//
//   Scope       for a whole test: the allocator service, the planted cells (saved and restored), the game's new and
//               delete as ours (0x824632, 0x824624), the option mask cell. Build one per test.
//   Build(seed) for each side of each case: every fake reset, the framework's class and service tables emptied, the
//               standard wiring set again (below); the cells keep pointing at the same fakes.
//   Provide(class, fake)        the framework's slot 3 (GZCOM GetClassObject / CreateInstance) hands out the fake, counted.
//   ProvideService(id, fake)    the framework's slot 5 (GetSystemService) the same.
//   Objects     up to kObjects game objects (ifaces::cTSObject: GetAttribute 13, the tile 42, GetObjectId 47, the
//               kind 113; slot 0 answers no interface), found by id through TSGlobals()->GetObjectTable()->FindObject (slot 29). Registered as
//               blocks (kObjectTag | index << 16), so pointers to them log by identity; their counts in DumpObjects.
//   World       our nTSWorld::cWorldDB, built and Init through the fakes and then only through its own setters
//               (SetLevels, SetBounds, floor patterns and elevations), planted in the world DB cell 0x10cc45c. The
//               original's world database is never built: code under test on both sides reads the same planted world.
//
// The standard wiring after Build:
//   kFramework  the director's framework (svcfx::gFrameworkIndex) and the RZ framework cell 0x10c9378: slot 3 the class
//               table, slot 5 the service table. The message server (service 0x4fa845b) is kServer.
//   kServer     the message server, cell 0x10f519c: slot 3 MessageSend and slot 4 MessagePost log the message by content
//               (svcfx::LogMessage; declare a message's value kinds with svcfx::DeclareMessage), slots 5 / 6
//               AddNotification / RemoveNotification (target, id).
//   kApp        TSGlobals (cell 0x10cc288): slot 6 the lot holder (kHolder: slot 57 -> kLotLink: slot 4 -> kLot), slot 16
//               the catalogue (kCatalog: slot 43 -> kCatalogEntry, whose slot 7 is the default floor's name), slot 26 the
//               object table (kObjectTable).
//   kStateService  the scene graph system (cell 0x10cc458): slot 33 GetSceneManager answers kSceneManager (SetScene).
//   kSceneManager  cell 0x10cc460: slot 19 FirstFrame (SetFirstFrame), slots 8 / 10 AddNodeToFrame / RemoveNodeFromFrame.
//   kSettings, kTerrain, kRoofs, kPools, kCurved, kPartitions, kOutside  the world database's helpers (World).
//   kWallGraph, kLighting  reserved for the wall and lighting lanes: no wiring yet (Set and Provide them as the code asks).
// Indices from kFirstFree up are the test's own.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "world/WorldService.h"
#include "world/cLotEdgeHelper.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <utility>
#include <vector>

namespace lotfx {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kFramework, kServer, kApp, kObjectTable, kStateService, kSceneManager, kHolder, kLotLink, kLot, kCatalog,
    kCatalogEntry, kSettings, kTerrain, kRoofs, kPools, kCurved, kPartitions, kOutside, kWallGraph, kLighting,
    kFirstFree,
};
static_assert(kFirstFree <= svcfx::kFakes, "lotfx's cast fits svcfx's fakes");

// The cells Scope plants (and restores).
constexpr uint32_t kFrameworkCell = 0x10c9378;     // RZFramework()
constexpr uint32_t kStateServiceCell = 0x10cc458;  // GetCachedStateService 0x211da3
constexpr uint32_t kSceneManagerCell = 0x10cc460;  // GetCachedSceneManager 0x211ce1
constexpr uint32_t kOptionMaskCell = 0x10faf94;    // appinit::GetOptionMask (computed from the options when 0)
constexpr uint32_t kMessageServiceId = 0x04fa845b; // the message server's service id (framework slot 5)
constexpr uint32_t evAttribute = 0x6a, evObjectId = 0x6b, evObjectQuery = 0x6c, evPatch = 0x6d;
constexpr uint32_t evObjectTile = 0x6e, evObjectKind = 0x6f;

// ---- the framework's tables ----

struct Provided {
    uint32_t id;
    unsigned fake;
};
inline std::vector<Provided> gClasses, gServices;

// Hands `obj` out through the out pointer `out`, counted (as every GZ getter does).
inline uint32_t HandOut(uint32_t out, Obj &obj)
{
    ++obj.refs;
    *reinterpret_cast<void **>(uintptr_t(out)) = &obj;
    return 1;
}
inline uint32_t FromTable(const std::vector<Provided> &table, uint32_t id, uint32_t out)
{
    *reinterpret_cast<void **>(uintptr_t(out)) = nullptr;
    for (const Provided &p : table)
        if (p.id == id) return HandOut(out, F(p.fake));
    return 0;
}
// The framework's slot 3 (class, iid, out) and slot 5 (service, iid, out): the tables, null and false for the rest.
inline uint32_t ClassObject(Obj *, uint32_t *a) { return FromTable(gClasses, a[0], a[2]); }
inline uint32_t SystemService(Obj *, uint32_t *a) { return FromTable(gServices, a[0], a[2]); }

inline void Provide(uint32_t classId, unsigned fake)
{
    for (Provided &p : gClasses)
        if (p.id == classId) return void(p.fake = fake);
    gClasses.push_back({classId, fake});
}
inline void ProvideService(uint32_t serviceId, unsigned fake)
{
    for (Provided &p : gServices)
        if (p.id == serviceId) return void(p.fake = fake);
    gServices.push_back({serviceId, fake});
}

// ---- the message server's post (slot 4: message, urgent), logged like svcfx's send ----

inline uint32_t __fastcall PostShim(Obj *self, void *, uint32_t message, uint32_t urgent)
{
    Ev(svcfx::evCall);
    Ev(self->id);
    Ev(4);
    Ev(2);
    svcfx::LogMessage(message);
    Ev(urgent & 0xff);
    return self->ret[4];
}

// ---- the game objects ----

constexpr unsigned kObjects = 8;
constexpr unsigned kAttributes = 0x80;
constexpr uint32_t kObjectTag = 0x0b000000; // object i: kObjectTag | i << 16

struct Object {
    void **vt;
    int32_t refs;
    uint16_t id;
    uint16_t index;
    uint16_t attributes[kAttributes];
    int32_t tile[3]; // slot 42 GetDefinitionKey: x, y, level
    uint32_t kind;   // slot 113 (only the low 16 bits are read)
};

namespace detail {
inline uint32_t __fastcall ObjectQuery(Object *self, void *, uint32_t iid, void **out)
{
    Ev(evObjectQuery);
    Ev(self->index);
    Ev(iid);
    (void)out; // left as it is: the object answers no interface
    return 0;
}
inline uint32_t __fastcall ObjectAddRef(Object *self, void *) { return uint32_t(++self->refs); }
inline uint32_t __fastcall ObjectRelease(Object *self, void *) { return uint32_t(--self->refs); }
inline uint32_t __fastcall ObjectAttribute(Object *self, void *, uint32_t index)
{
    Ev(evAttribute);
    Ev(self->index);
    Ev(index);
    return index < kAttributes ? self->attributes[index] : 0;
}
inline uint32_t __fastcall ObjectId(Object *self, void *)
{
    Ev(evObjectId);
    Ev(self->index);
    return self->id;
}
inline void *__fastcall ObjectTile(Object *self, void *, int32_t *out)
{
    Ev(evObjectTile);
    Ev(self->index);
    std::memcpy(out, self->tile, sizeof self->tile);
    return out;
}
inline uint32_t __fastcall ObjectKind(Object *self, void *)
{
    Ev(evObjectKind);
    Ev(self->index);
    return self->kind;
}
template <unsigned Slot> void __fastcall ObjectUnexpected(Object *self, void *)
{
    std::fprintf(stderr, "lotfx: game object %u: slot %u called (no fake for it: add one in tests/lotfx.h)\n",
                 unsigned(self->index), Slot);
    std::abort();
}
constexpr unsigned kObjectSlots = 128;
template <unsigned... S> void FillObjectTable(void **table, std::integer_sequence<unsigned, S...>)
{
    ((table[S] = reinterpret_cast<void *>(&ObjectUnexpected<S>)), ...);
    table[0] = reinterpret_cast<void *>(&ObjectQuery);
    table[1] = reinterpret_cast<void *>(&ObjectAddRef);
    table[2] = reinterpret_cast<void *>(&ObjectRelease);
    table[13] = reinterpret_cast<void *>(&ObjectAttribute);
    table[42] = reinterpret_cast<void *>(&ObjectTile);
    table[47] = reinterpret_cast<void *>(&ObjectId);
    table[113] = reinterpret_cast<void *>(&ObjectKind);
}
inline void **ObjectTable()
{
    static void *table[kObjectSlots];
    static const bool filled = (FillObjectTable(table, std::make_integer_sequence<unsigned, kObjectSlots>()), true);
    (void)filled;
    return table;
}
} // namespace detail

inline Object gObjects[kObjects];
inline unsigned gObjectCount = 0;

// `count` objects with ids 1..count (an attribute table of zeros, counts 1000), registered as blocks. After Build.
inline void ResetObjects(unsigned count)
{
    if (count > kObjects) std::abort(); // a test bug
    gObjectCount = count;
    for (unsigned i = 0; i < kObjects; ++i) {
        Object &o = gObjects[i];
        std::memset(&o, 0, sizeof o);
        o.vt = detail::ObjectTable();
        o.refs = 1000;
        o.id = uint16_t(i + 1);
        o.index = uint16_t(i);
        svcfx::AddRange(&o, sizeof o, kObjectTag | i << 16);
    }
}
inline Object &GameObject(unsigned i) { return gObjects[i]; }
// The object table's FindObject (slot 29: an int32 id): the object whose 16-bit id, sign-extended, is that id, else null
// (ids are signed shorts: an id with its top bit set is looked up negative).
inline uint32_t FindObject(Obj *, uint32_t *a)
{
    for (unsigned i = 0; i < gObjectCount; ++i)
        if (int32_t(int16_t(gObjects[i].id)) == int32_t(a[0])) return P(&gObjects[i]);
    return 0;
}
// Every object's count.
inline void DumpObjects(Blob &b)
{
    for (const Object &o : gObjects) b.push_back(uint32_t(o.refs));
}

// ---- the scene ----

inline void SetScene(bool present) { F(kStateService).Set(33, 0, present ? &F(kSceneManager) : nullptr); }
inline void SetFirstFrame(int32_t frame) { F(kSceneManager).Set(19, 0, uint32_t(frame)); }

// ---- per case ----

// Every fake reset and wired (the file comment); objects none, the scene present at frame 0.
inline void Build()
{
    svcfx::ResetAll();
    gClasses.clear();
    gServices.clear();
    gObjectCount = 0;
    svcfx::gFrameworkIndex = kFramework;
    F(kFramework).Set(3, "ddp", 0, &ClassObject);
    F(kFramework).Set(5, "ddp", 0, &SystemService);
    ProvideService(kMessageServiceId, kServer);

    svcfx::UseAsMessageServer(F(kServer), 1);
    F(kServer).Set(4, "x-", 1);
    F(kServer).table[4] = reinterpret_cast<void *>(&PostShim);
    F(kServer).Set(5, "pd", 1);
    F(kServer).Set(6, "pd", 1);

    F(kApp).Set(6, 0, &F(kHolder));
    F(kApp).Set(16, 0, &F(kCatalog));
    F(kApp).Set(26, 0, &F(kObjectTable));
    F(kHolder).Set(57, "d", &F(kLotLink));
    F(kLotLink).Set(4, 0, &F(kLot));
    F(kLot).Set(24, "d", 1);
    F(kCatalog).Set(43, "d", &F(kCatalogEntry));
    F(kCatalogEntry).Set(7, 0, "Floor_Wood");
    F(kObjectTable).Set(29, "d", 0, &FindObject);

    SetScene(true);
    SetFirstFrame(0);
    F(kSceneManager).Set(8, "pd");
    F(kSceneManager).Set(10, "pd");
}

// ---- the whole test ----

inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Scope {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    Scope()
    {
        globals.Set(svcfx::kAppCell, &F(kApp));
        globals.Set(kFrameworkCell, &F(kFramework));
        globals.Set(svcfx::kMessageServerCell, &F(kServer));
        globals.Set(kStateServiceCell, &F(kStateService));
        globals.Set(kSceneManagerCell, &F(kSceneManager));
        globals.SetWord(worldsvc::kWorldDbCell, 0);
        globals.SetWord(kOptionMaskCell, 0x1000);
    }
    // The option mask: never 0 (that would compute it from the command line); bit 12 always set, as the game's.
    static void SetOptions(uint32_t mask) { *GameAddress<uint32_t>(kOptionMaskCell) = mask | 0x1000; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

// ---- the planted world database ----

// The original callees cWorldDB's Init and setters reach that nobody has replaced, recorded (evPatch, the rva, `this`).
template <uint32_t Rva, unsigned... I> uint32_t __fastcall PatchRecord(void *self, void *, shape::StackWord<I>...)
{
    Ev(evPatch);
    Ev(Rva);
    Ev(svcfx::Norm(P(self)));
    if constexpr (Rva == 0x81e800) return P(self);
    else return 0;
}
template <uint32_t Rva, unsigned... I> const void *PatchAt(std::integer_sequence<unsigned, I...>)
{
    return reinterpret_cast<const void *>(&PatchRecord<Rva, I...>);
}
template <uint32_t Rva, unsigned N> const void *PatchFor() { return PatchAt<Rva>(std::make_integer_sequence<unsigned, N>()); }

// The terrain's height at a vertex (slot 12, x, y; a float in st0): gTerrainHeight's answer, logged.
inline float (*gTerrainHeight)(int32_t x, int32_t y) = [](int32_t, int32_t) { return 0.0f; };
inline float __fastcall TerrainHeight(Obj *self, void *, int32_t x, int32_t y)
{
    Ev(svcfx::evCall);
    Ev(self->id);
    Ev(12);
    Ev(uint32_t(x));
    Ev(uint32_t(y));
    return gTerrainHeight(x, y);
}

struct Lot {
    int32_t minX = 0, minY = 0, maxX = 4, maxY = 4;
    int32_t minLevel = 0, maxLevel = 1;
};

// Our world database for one side of one case: wire it (after Build), then Plant. Dropped (Shutdown, released) by the
// destructor, which empties the cell. Pointers into it log as kWorldTag | offset.
class World {
public:
    static constexpr uint32_t kWorldTag = 0x7d000000;

    // The helpers' fakes Init asks for (classes through slot 3, the settings service through slot 5).
    static void Wire()
    {
        ProvideService(0x0ac1887e, kSettings);
        Provide(0x4b58975b, kTerrain);
        Provide(0xab9406aa, kRoofs);
        Provide(0x0c900fdb, kPools);
        Provide(0x916da14d, kCurved);
        Provide(0x6ca2a642, kPartitions);
        Provide(0xb21f9b20, kOutside);
        F(kSettings).Set(4, "pdpp", 1);
        F(kSettings).Set(5, "pdp", 1);
        for (unsigned k : {kTerrain, kRoofs, kPools, kCurved, kPartitions, kOutside}) {
            F(k).Set(3, 0, 1);
            F(k).Set(4, 0, 1);
        }
        for (unsigned k : {kTerrain, kRoofs, kPools, kCurved}) F(k).Set(5, "p", 1);
        F(kPartitions).Set(5, "dddd", 1);
        F(kPartitions).Set(6, "dd", 1);
        F(kPartitions).Set(7, "p", 1);
        F(kPartitions).Set(11, "dd", 1);
        F(kPartitions).Set(12, "d", 1);
        F(kPartitions).Set(13, 0, 1);
        F(kTerrain).Set(9, "dd", 1);
        F(kTerrain).Set(12, "dd");
        F(kTerrain).table[12] = reinterpret_cast<void *>(&TerrainHeight);
        F(kTerrain).Set(13, "dd", 1);
    }

    World() = default;
    World(const World &) = delete;
    World &operator=(const World &) = delete;
    ~World() { Drop(); }

    // Built (our constructor), Init, the levels and the bounds set, planted in the cell; false when Init failed.
    bool Plant(const Lot &lot)
    {
        Drop();
        memory_ = ::operator new(nTSWorld::cWorldDB::kSize);
        db_ = nTSWorld::cWorldDBAdapters::Construct(memory_, nullptr);
        svcfx::AddRange(memory_, nTSWorld::cWorldDB::kSize, kWorldTag);
        db_->AddRef();
        if (!db_->Init()) return false;
        Face()->SetBounds(lot.minX, lot.minY, lot.maxX, lot.maxY);
        Face()->SetLevels(lot.minLevel, lot.maxLevel);
        *GameAddress<void *>(worldsvc::kWorldDbCell) = Face();
        return true;
    }
    // A tile's floor pattern on its segments (WorldTile::segments: a bit per quarter, 0xf the whole tile; the pattern table
    // interns the name) and its elevation, through the database's setters.
    void SetFloor(const nTSWorld::WorldTile &tile, const char *pattern)
    {
        const nTSWorld::WorldName name{pattern};
        Face()->SetFloorPattern(&name, &tile);
    }
    void SetFloorElevation(const nTSWorld::WorldTile &tile, float elevation) { Face()->SetFloorElevation(elevation, &tile); }

    nTSWorld::cIWorldDB *Face() const { return db_; }
    nTSWorld::cWorldDB *Db() const { return db_; }

    void Drop()
    {
        if (!db_) return;
        *GameAddress<void *>(worldsvc::kWorldDbCell) = nullptr;
        db_->Shutdown();
        db_->Release(); // the last count: deletes it
        db_ = nullptr;
        memory_ = nullptr;
    }

    // PlaceLotEdgeObjects (0xd0eea0) reaches cLotEdgeHelper::PlaceEdgeObjects (0x81ea20), recorded on both sides.
    shape::StandIn helper2_{0x81ea20u, &nTSWorld::cLotEdgeHelper::PlaceEdgeObjects, PatchFor<0x81ea20, 0>()};

private:
    void *memory_ = nullptr;
    nTSWorld::cWorldDB *db_ = nullptr;
};

} // namespace lotfx
