#pragma once
// Floors for the object tool's world (tests/user_tool_object_fx.h, user_tool_record_fx.h): elevations and patterns that change
// when they are set, the terrain's water, a wall graph, the pattern catalogue, and what the rules for changing a corner's
// height ask about a tile or a wall.
//
// Getters answer from the state and from a hash of their arguments, so a wrong question gives a wrong answer; only what
// changes something is logged. A test holds FloorServices for its whole length and calls Reset at the start of each run.
#include "user_tool_record_fx.h"

#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

namespace floorfx {

using namespace recordfx;

using nTSWorld::LayerVertex;
using nTSWorld::WorldName;
using Tile = nTSWorld::WorldTile;
using worldstructure::WallSegment;

inline const char *const kPatterns[] = {"", "none", "NONE", "floor_oak", "Floor_Oak", "floor_tile", "default", "under", nullptr};

constexpr int kSpan = 12; // corners 0..11 a way
constexpr int kLowest = -3, kLevels = 10;

struct Floors {
    float elevation[kSpan][kSpan][kLevels];
    float top, bottom, levelHeight, wallHeight, foundationHeight;
    int32_t minX, minY;
    // Bit (hash of the tile):
    uint32_t corners, inside, locked, floors, awnings, structures, blocking, plain, sunken, roads;
    uint32_t wallVertices, unnamedVertices, walls; // of the partitions: bit (hash of the vertex or segment)
    uint32_t flatBottoms, flatTops, submersible;   // bit: the wall id
    uint32_t edgesAtVertex;
    bool noVertex, noTerrain, noPartitions;
    WorldName pattern[2][4]; // of the side (floor, ceiling) and the quarter
    uint16_t rotation[2][4];
    uint32_t settles; // the corners whose water UpdateWater changes

    Plain catalog, floorManager, terrain, walling, graph;
    // A pattern as the catalogue gives it: its own table, the table of its virtual bases, and its material face.
    struct Product {
        void **vt;
        const int32_t *bases;
        Plain material;
    } product;
    const char *found; // the pattern the catalogue gave last
    int32_t price;
    float valueScale;
};
inline Floors gFloors;
inline Floors &F() { return gFloors; }

inline float &ElevationAt(const Tile &corner)
{
    if (corner.x < 0 || corner.x >= kSpan || corner.y < 0 || corner.y >= kSpan || corner.level < kLowest ||
        corner.level >= kLowest + kLevels) {
        Die("elevation", (std::to_string(corner.x) + " " + std::to_string(corner.y) + " " + std::to_string(corner.level)).c_str());
    }
    return gFloors.elevation[corner.x][corner.y][corner.level - kLowest];
}
inline int QuarterOf(const Tile &tile)
{
    switch (tile.segments) {
    case 1: return 0;
    case 2: return 1;
    case 4: return 2;
    case 8: return 3;
    }
    Die("quarter", std::to_string(tile.segments).c_str());
}
inline const char *Text(const WorldName &name) { return name.text ? name.text : "(null)"; }
inline const char *SideName(int side) { return side ? "ceiling" : "floor"; }
inline uint32_t SegmentHash(const WallSegment *wall) { return PointHash(&wall->from.x) + 3 * PointHash(&wall->to.x); }

inline void SetPattern(int side, const WorldName *name, const Tile *quarter)
{
    Log("%s at %d %d %d/%d becomes %s", SideName(side), quarter->x, quarter->y, quarter->level, quarter->segments, Text(*name));
    gFloors.pattern[side][QuarterOf(*quarter)] = *name;
}
inline void SetRotation(int side, const uint16_t *rotation, const Tile *quarter)
{
    Log("%s at %d %d %d/%d is turned %u", SideName(side), quarter->x, quarter->y, quarter->level, quarter->segments, *rotation);
    gFloors.rotation[side][QuarterOf(*quarter)] = *rotation;
}
inline void ShowPattern(int side, const char *const *name, const Tile *tile, uint32_t rotation)
{
    Log("shows %s %s at %d %d %d/%d turned %u", SideName(side), *name ? *name : "(null)", tile->x, tile->y, tile->level,
        tile->segments, rotation & 0xffff);
}
// Rotations are 16-bit; the getter leaves the rest of the register as it was.
inline uint32_t RotationOf(int side, const Tile *quarter) { return 0x70000u | gFloors.rotation[side][QuarterOf(*quarter)]; }
inline void *Named(WorldName *out, WorldName name)
{
    *out = name;
    return out;
}

struct FloorTables {
    // The tool's world and more.
    Table database = T().worldDb, globals = T().globals, scene = T().sceneSystem;
    Table catalog, floorManager, terrain, walling, graph, material;

    FloorTables()
    {
        database.On(13, [](Plain *, void *, const WorldName *name, const Tile *tile) -> void { SetPattern(0, name, tile); })
            .On(14, [](Plain *, void *, const uint16_t *turn, const Tile *tile) -> void { SetRotation(0, turn, tile); })
            .On(15, [](Plain *, void *, const WorldName *name, const Tile *tile) -> void { SetPattern(1, name, tile); })
            .On(16, [](Plain *, void *, const uint16_t *turn, const Tile *tile) -> void { SetRotation(1, turn, tile); })
            .On(18, [](Plain *, void *, float elevation, const Tile *corner) -> void {
                Log("corner %d %d %d goes to %08x", corner->x, corner->y, corner->level, Bits(elevation));
                ElevationAt(*corner) = elevation;
            })
            .On(35, [](Plain *, void *) -> void * { return F().noTerrain ? nullptr : &F().terrain; })
            .On(39, [](Plain *, void *) -> void * { return F().noPartitions ? nullptr : &F().walling; })
            .On(40, [](Plain *, void *, WorldName *out) -> void * { return Named(out, {"none"}); })
            .On(41, [](Plain *, void *, WorldName *out) -> void * { return Named(out, {"default"}); })
            .On(42, [](Plain *, void *, WorldName *out) -> void * { return Named(out, {"under"}); })
            .On(43, [](Plain *, void *, WorldName *out, const Tile *tile) -> void * {
                return Named(out, F().pattern[0][QuarterOf(*tile)]);
            })
            .On(44, [](Plain *, void *, const Tile *tile) -> uint32_t { return RotationOf(0, tile); })
            .On(45, [](Plain *, void *, WorldName *out, const Tile *tile) -> void * {
                return Named(out, F().pattern[1][QuarterOf(*tile)]);
            })
            .On(46, [](Plain *, void *, const Tile *tile) -> uint32_t { return RotationOf(1, tile); })
            .On(51, [](Plain *, void *, const Tile *tile, int32_t mask, bool visible) -> bool {
                if (int8_t(mask) != 0xf || !visible) Die("any floor", std::to_string(mask).c_str());
                return Bit(F().floors, TileHash(tile));
            })
            .On(57, [](Plain *, void *, const Tile *tile) -> bool { return Bit(F().locked, TileHash(tile)); })
            .On(59, [](Plain *, void *, const Tile *tile) -> uint32_t {
                return Bit(F().awnings, TileHash(tile)) ? uint32_t(tile->x) : 0xffffffffu;
            })
            .On(62, [](Plain *, void *, const Tile *corner) -> float { return ElevationAt(*corner); })
            .On(70, [](Plain *, void *, const Tile *corner) -> bool { return Bit(F().corners, TileHash(corner)); })
            .On(71, [](Plain *, void *, const Tile *tile) -> bool { return Bit(F().inside, TileHash(tile)); })
            .On(81, [](Plain *, void *) -> int32_t { return F().minX; })
            .On(82, [](Plain *, void *) -> int32_t { return F().minY; })
            .On(91, [](Plain *, void *) -> float { return F().top; })
            .On(92, [](Plain *, void *) -> float { return F().bottom; })
            .On(94, [](Plain *, void *) -> float { return F().levelHeight; })
            .On(95, [](Plain *, void *) -> float { return F().wallHeight; })
            .On(96, [](Plain *, void *) -> float { return F().foundationHeight; });
        globals.On(16, [](Plain *, void *) -> void * { return &F().catalog; });
        scene.On(38, [](Plain *, void *) -> void * { return &F().floorManager; });

        catalog
            .On(42, [](Plain *, void *, uint32_t type, const char *name, bool orDefault) -> void * {
                if (type != 1 || !orDefault) Die("find pattern", std::to_string(type).c_str());
                if (!name || !*name) return nullptr;
                F().found = name;
                return &F().product;
            })
            .On(79, [](Plain *, void *) -> float { return F().valueScale; });
        // Every pattern has a price of its own.
        material.On(20, [](Plain *, void *) -> int32_t { return F().price + F().found[0] % 16 + F().found[1] % 16; });
        floorManager
            .On(7, [](Plain *, void *, const char *const *name, const Tile *tile, uint32_t turn) -> void {
                ShowPattern(0, name, tile, turn);
            })
            .On(8, [](Plain *, void *, const char *const *name, const Tile *tile, uint32_t turn) -> void {
                ShowPattern(1, name, tile, turn);
            });
        terrain.On(17, [](Plain *, void *, const nTSWorld::TerrainList<nTSWorld::TerrainPoint> &points, bool flatten,
                          nTSWorld::TerrainList<nTSWorld::TerrainHeightChange> &changes) -> void {
            for (const auto &point : points) Log("water at %d %d, %d", point.x, point.y, flatten);
            for (int i = 0; i < 9; ++i) {
                if (!Bit(F().settles, uint32_t(i + 5 * points[0].x + 3 * points[0].y))) continue;
                changes.push_back({points[0].x + i % 3 - 1, points[0].y + i / 3 - 1, float(i) * 0.5f,
                                   float(i + points[0].x) * 0.25f});
            }
        });

        walling
            .On(35, [](Plain *, void *, const LayerVertex *vertex, uint32_t wallId) -> bool {
                Log("post %u at %s", wallId, Words(vertex, 3).c_str());
                return false;
            })
            .On(40, [](Plain *, void *, int32_t kind) -> void * {
                if (kind != 6 && kind != 7) Die("wall graph", std::to_string(kind).c_str());
                return &F().graph;
            })
            .On(42, [](Plain *, void *, const LayerVertex *v) -> bool { return Bit(F().wallVertices, PointHash(&v->x)); })
            .On(44, [](Plain *, void *, const WallSegment *wall) -> bool { return Bit(F().walls, SegmentHash(wall)); })
            .On(50, [](Plain *, void *, const WallSegment *wall) -> uint32_t { return SegmentHash(wall) & 15; })
            .On(57, [](Plain *, void *, const LayerVertex *v) -> uint32_t { return (F().edgesAtVertex + PointHash(&v->x)) % 4; })
            .On(58, [](Plain *, void *, WallSegment *out, const LayerVertex *v, uint32_t index) -> void * {
                out->from = *v;
                out->to = {v->x + float(index), v->y - 1.0f, v->level};
                return out;
            })
            .On(62, [](Plain *, void *, const LayerVertex *v, uint32_t *products) -> uint32_t {
                if (products) Die("walls at vertex", "products");
                return PointHash(&v->x) % 4;
            })
            .On(69, [](Plain *, void *, const LayerVertex *v) -> bool { return Bit(F().unnamedVertices, PointHash(&v->x)); })
            .On(74, [](Plain *, void *, const WallSegment *wall) -> uint32_t { return (SegmentHash(wall) >> 1) & 15; });
        graph.On(10, [](Plain *, void *, const float *) -> void * { return F().noVertex ? nullptr : &W().vertex[0]; });
    }
};
inline FloorTables &FloorT()
{
    static FloorTables tables;
    return tables;
}

struct FloorStands {
    static bool __cdecl StructureNear(const Tile *quadrant, ifaces::cTSObject *subject)
    {
        if (subject) Die("structure near", "subject");
        return Bit(F().structures, TileHash(quadrant) + uint32_t(quadrant->segments));
    }
    static bool __cdecl Blocking(const Tile *tile, bool checkFlag)
    {
        return Bit(F().blocking, TileHash(tile) + (checkFlag ? 11 : 0));
    }
    static bool __cdecl PlainObject(const Tile *tile) { return Bit(F().plain, TileHash(tile)); }
    static bool __cdecl RoadZone(const WorldPoint *point, uint32_t flags)
    {
        if (flags != 7) Die("road zone", std::to_string(flags).c_str());
        return Bit(F().roads, PointHash(&point->x));
    }
    static bool __cdecl Sunken(const worldmath::TileQuadrant *tile)
    {
        return Bit(F().sunken, uint32_t(tile->x * 3 + tile->y * 5 + tile->level * 7 + tile->quadrant));
    }
    static float __cdecl Height(const int32_t *corner, float cornerHeight, const WorldPoint *position)
    {
        return cornerHeight + (position->x - float(corner[0])) * 0.5f - (position->y - float(corner[1])) * 0.25f +
               float(position->level - corner[2]);
    }
    static uint8_t __cdecl FlatBottom(const uint32_t *id) { return Bit(F().flatBottoms, *id); }
    static uint8_t __cdecl FlatTop(const uint32_t *id) { return Bit(F().flatTops, *id); }
    static uint8_t __cdecl Submersible(const uint32_t *id) { return Bit(F().submersible, *id); }
};

struct FloorServices {
    RecordServices records;
    shape::StandIn structureNear{0x7e1a00, &worldstructure::StructureNear, &FloorStands::StructureNear};
    shape::StandIn blocking{0x7dfc60, &worldobjects::TileHasBlockingObject, &FloorStands::Blocking};
    shape::StandIn plainObject{0x7dfdf0, &worldobjects::TileHasPlainObject, &FloorStands::PlainObject};
    shape::StandIn roadZone{0x7e1420, &worldheights::IsPointInLotRoadZone, &FloorStands::RoadZone};
    shape::StandIn sunken{0x7e0430, &worldheights::IsLevelBelowDeckFoundation, &FloorStands::Sunken};
    shape::StandIn height{0x7e0fd0, &worldmath::HeightAtPosition, &FloorStands::Height};
    shape::StandIn flatBottom{0x7ef840, &worldcatalog::UnidentifiedQueryD, &FloorStands::FlatBottom};
    shape::StandIn flatTop{0x7ef860, &worldcatalog::UnidentifiedQueryE, &FloorStands::FlatTop};
    shape::StandIn submersible{0x7ef900, &worldcatalog::IsSubmersible, &FloorStands::Submersible};

    void Reset(Rng &rng)
    {
        records.Reset(rng);
        Floors &f = gFloors;
        FloorTables &t = FloorT();
        World &w = gWorld;
        w.worldDb.vt = t.database.Slots();
        w.globals.vt = t.globals.Slots();
        w.sceneSystem.vt = t.scene.Slots();
        Place(f.catalog, t.catalog, "catalog");
        Place(f.floorManager, t.floorManager, "floormanager");
        Place(f.terrain, t.terrain, "terrain");
        Place(f.walling, t.walling, "walling");
        Place(f.graph, t.graph, "graph");
        Place(f.product.material, t.material, "material");
        // The material face is the second of the virtual bases (ts/cITSCatalogProduct.h).
        static const int32_t bases[] = {-4, 0x7000, int32_t(offsetof(Floors::Product, material)) - 4, 0x7000};
        f.product.vt = nullptr;
        f.product.bases = bases;
        f.price = int32_t(rng.Below(400));
        f.valueScale = float(rng.Below(17)) / 16.0f;

        // Levels a wall apart, some corners off by a little.
        f.levelHeight = 3.0f;
        f.wallHeight = 3.0f;
        f.foundationHeight = rng.Chance(80) ? 3.0f : 2.5f;
        for (auto &column : f.elevation) {
            for (auto &corner : column) {
                for (int level = 0; level < kLevels; ++level) {
                    corner[level] = float(level + kLowest) * 3.0f + (rng.Chance(30) ? rng.Quarter(-2, 16) : 0.0f);
                }
            }
        }
        f.top = 9.0f;
        f.bottom = -6.0f;
        f.minX = int32_t(rng.Below(3));
        f.minY = int32_t(rng.Below(3));
        w.maxX = int32_t(rng.Below(6)) + 3;
        w.maxY = int32_t(rng.Below(6)) + 3;
        w.minLevel = -int32_t(rng.Below(3));
        w.maxLevel = int32_t(rng.Below(5));
        w.tileObjects = int32_t(rng.Below(4));

        // A few places at fault, or none: most rules have to pass for the later ones to be seen.
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        const auto few = [&] { return rng.Chance(60) ? 0u : mask() & mask() & mask(); };
        f.corners = ~few();
        f.inside = ~few();
        f.locked = few();
        f.floors = few();
        f.awnings = few();
        f.structures = few();
        f.blocking = few();
        f.plain = mask();
        f.sunken = few();
        f.roads = few();
        f.wallVertices = mask();
        f.unnamedVertices = mask();
        f.walls = mask();
        f.flatBottoms = few();
        f.flatTops = few();
        f.submersible = ~few();
        f.edgesAtVertex = rng.Below(4);
        f.noVertex = f.noPartitions = false;
        f.noTerrain = rng.Chance(10);
        f.settles = mask();
        for (int side = 0; side < 2; ++side) {
            for (int quarter = 0; quarter < 4; ++quarter) {
                f.pattern[side][quarter].text = rng.Chance(40) ? "none" : rng.Pick(kPatterns);
                f.rotation[side][quarter] = uint16_t(rng.Below(4));
            }
        }
        // The objects stand about the corners the tests ask for, some of them stairs.
        static constexpr int32_t kStairs[] = {0xb, 0xc};
        for (FakeObject &object : w.object) {
            object.fixed[0] = int32_t(rng.Below(9));
            object.fixed[1] = int32_t(rng.Below(9));
            object.attribute[0x2a] = uint16_t(rng.Next());
            object.standing = rng.Quarter(-8, 100);
            object.kind = rng.Chance(50) ? rng.Pick(kStairs) : 4;
            object.facing = object.kind == 4 ? int32_t(rng.Below(8)) : 2 * int32_t(rng.Below(4));
        }
    }
};

// A corner in the middle of the floors, with some segments.
inline Tile AnyCorner(Rng &rng)
{
    const World &w = gWorld;
    return {int32_t(rng.Below(6)) + 3, int32_t(rng.Below(6)) + 3,
            w.minLevel + int32_t(rng.Below(uint32_t(w.maxLevel - w.minLevel + 1))), int8_t(rng.Below(16)), {0xa1, 0xa2, 0xa3}};
}
// Near the corner's own height, now and then the same.
inline float AnyElevation(Rng &rng, const Tile &corner) { return ElevationAt(corner) + rng.Quarter(-4, 32); }

// A record the original's constructor made, for the original's destructor.
template <class T> class Made {
public:
    Made(difftest::Context &ctx, uint32_t constructor, uint32_t destructor)
        : mDestroy(ctx.Original<void(__thiscall *)(void *)>(destructor))
    {
        std::memset(mBytes, 0xcd, sizeof(mBytes));
        ctx.Original<void *(__thiscall *)(void *)>(constructor)(mBytes);
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
    }
    ~Made() { mDestroy(mBytes); }
    Made(const Made &) = delete;
    Made &operator=(const Made &) = delete;
    T *Get() { return reinterpret_cast<T *>(mBytes); }
    T *operator->() { return Get(); }

private:
    void(__thiscall *mDestroy)(void *);
    alignas(8) uint8_t mBytes[sizeof(T)];
};

// One function, its world reset before each run: `body(rng, call)`.
template <class Ours, class Body>
void CompareFloor(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    FloorServices services;
    Compare(ctx, rva, ours, outcomes, 3000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        body(rng, call);
    });
}

} // namespace floorfx
