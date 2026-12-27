#pragma once
// Walls for the floors' world (tests/user_tool_floor_fx.h): a partition manager that answers for walls, fences, fence arches,
// posts and rooms, the catalogue's wall parts, fence arches and awnings, awnings on the tiles, the scene's wall and fence
// managers, and the undo records of walls and awnings.
//
// Getters answer from a hash of their arguments, as in the other fixtures; what changes something is logged. A test holds
// WallServices for its whole length and calls Reset at the start of each run (CompareWalls).
#include "user_tool_floor_fx.h"

#include "sg/FootprintRects.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/FloorElevationRules.h"
#include "world/WallPlacement.h"
#include "world/WallPlacementGround.h"
#include "world/WallPlacementRules.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldLotQueries.h"
#include "world/cPartitionManager.h"
#include "world/cRoomManager.h"

namespace wallfx {

using namespace floorfx;

using WallRecord = cTSUserToolUndoableWall;
using AwningRecord = cTSUserToolUndoableAwning;
using GroundRecord = cTSUserToolUndoableFloorElevation;
using nTSWorld::WorldPair;
using ObjectPlacement::SnapErrorReport;
using worldmath::TileQuadrant;

constexpr uint32_t kNone = 0xffffffff;

// ---- the catalogue ----

// A partition, a fence arch or an awning: its own table and the table of its virtual bases, their faces, a wall's face and
// a fence's.
struct Product {
    struct Face {
        void **vt;
        Product *of;
    };
    void **vt;
    const int32_t *bases;
    Face unknown, product, fence;
    struct {
        void **vt;
        const int32_t *bases;
        Product *of;
    } wall;
    Counted count;
    int32_t kind, price;
    uint32_t tools;   // that delete it
    uint32_t spacing; // of a fence's posts
    const char *post; // the model; may be null or empty
    const char *pattern;
};
// The kinds of the wall parts 0 to 15; there is no part where it is -1.
constexpr int32_t kKinds[] = {-1, 0, 1, 3, 2, 0, 4, 5, 1, 3, 2, 0, 0, -1, 0, -1};
constexpr int kParts = int(std::size(kKinds));
constexpr uint32_t kSpecialIds[] = {0x12c, 0x12d};
constexpr int kAwnings = 6;

struct Walls {
    // Bit (hash of the segment or the vertex):
    uint32_t fences, arches, posts, straight, scenePosts, vertexObjects, deckVertices;
    uint32_t wallsAt, bare; // offsets of the numbers at a vertex
    uint32_t water, held;   // bit (hash of the tile): under water; the ground there may not be changed
    uint32_t blocked[3];    // bit (hash of the segment and the id): what 0x79484c, 0x794cf4 and 0x79438f refuse
    uint32_t onlyBuilt;     // the same: 0x79484c refuses because the wall stands there
    uint32_t turned;        // bit (hash of the segment): the manager has it the other way round
    uint32_t fits;          // bit (hash of the tile): there is a piece of awning for it
    uint32_t rooms;
    int32_t width, height;
    int32_t roomTiles[4]; // of each room
    TileQuadrant roomTile[4][3];
    bool noScene, noWallManager, noFenceManager, noDeckGraph, tooManyWalls;
    WorldPair awning[kSpan][kSpan][kLevels];
    Product part[kParts], special[std::size(kSpecialIds)], arch[kParts], canopy[kAwnings];
    Plain wallManager, fenceManager, ground;
    struct {
        FootprintCache cache;
        FootprintRect rect[2];
    } footprint[kObjects];
};
inline Walls gWalls;

inline Product *PartOf(uint32_t id)
{
    for (size_t i = 0; i < std::size(kSpecialIds); ++i) {
        if (id == kSpecialIds[i]) return gWalls.special[i].kind < 0 ? nullptr : &gWalls.special[i];
    }
    return id < uint32_t(kParts) && kKinds[id] >= 0 ? &gWalls.part[id] : nullptr;
}
inline int32_t KindOf(uint32_t id)
{
    const Product *const part = PartOf(id);
    return part ? part->kind : -1;
}
inline uint32_t AnyWallId(Rng &rng) { return rng.Chance(12) ? rng.Pick(kSpecialIds) : rng.Below(uint32_t(kParts)); }

inline int Clamped(int32_t value, int32_t low, int32_t count)
{
    return int((std::min)((std::max)(value - low, 0), count - 1));
}
inline WorldPair &AwningAt(const Tile &tile)
{
    return gWalls.awning[Clamped(tile.x, 0, kSpan)][Clamped(tile.y, 0, kSpan)][Clamped(tile.level, kLowest, kLevels)];
}
inline float &GroundAt(const Tile &corner)
{
    return gFloors.elevation[Clamped(corner.x, 0, kSpan)][Clamped(corner.y, 0, kSpan)][Clamped(corner.level, kLowest, kLevels)];
}

inline void LogSegment(const char *what, uint32_t id, const WallSegment *segment)
{
    Log("%s %u at %s", what, id, Words(segment, 6).c_str());
}
inline void *Turned(WallSegment *out, const WallSegment *segment)
{
    *out = Bit(gWalls.turned, SegmentHash(segment)) ? WallSegment{segment->to, segment->from} : *segment;
    return out;
}
inline const char *PatternOf(const WallSegment *segment, uint32_t salt)
{
    return kPatterns[(SegmentHash(segment) + salt) % std::size(kPatterns)];
}

struct WallTables {
    Table database = FloorT().database, scene = FloorT().scene, catalog = FloorT().catalog, walling = FloorT().walling;
    Table toolbar = ServiceT().toolbar;
    Table part, unknown, product, wall, fence, wallManager, fenceManager, graph;

    WallTables()
    {
        database
            .On(31, [](Plain *, void *, const nTSWorld::AwningTile *value, const Tile *tile) -> void {
                Log("awning at %d %d %d becomes %s", tile->x, tile->y, tile->level, Words(value, 2).c_str());
                std::memcpy(&AwningAt(*tile), value, sizeof(WorldPair));
            })
            .On(56, [](Plain *, void *, const Tile *corner) -> bool { return Bit(gWalls.water, TileHash(corner)); })
            .On(58, [](Plain *, void *, const Tile *tile) -> uint32_t { return Bit(gWalls.deckVertices, TileHash(tile)) ? 4 : 0; })
            .On(59, [](Plain *, void *, const Tile *tile) -> uint32_t { return AwningAt(*tile).first; })
            .On(60, [](Plain *, void *, WorldPair *out, const Tile *tile) -> void * {
                *out = AwningAt(*tile);
                return out;
            })
            .On(62, [](Plain *, void *, const Tile *corner) -> float { return GroundAt(*corner); })
            .On(68, [](Plain *, void *, const LayerVertex *v) -> int32_t {
                const uint32_t hash = PointHash(&v->x);
                return Bit(gWalls.vertexObjects, hash) ? int32_t(hash % kObjects) : -1;
            })
            .On(73, [](Plain *, void *, const Tile *tile) -> bool {
                return tile->x >= 0 && tile->x < kSpan && tile->y >= 0 && tile->y < kSpan && Bit(W().inWorld, TileHash(tile));
            })
            .On(85, [](Plain *, void *) -> int32_t { return gWalls.width; })
            .On(86, [](Plain *, void *) -> int32_t { return gWalls.height; });
        scene.On(34, [](Plain *, void *) -> void * { return gWalls.noWallManager ? nullptr : &gWalls.wallManager; })
            .On(35, [](Plain *, void *) -> void * { return gWalls.noFenceManager ? nullptr : &gWalls.fenceManager; });
        wallManager.On(30, [](Plain *, void *, int32_t level, uint32_t count) -> bool {
            return !gWalls.tooManyWalls || (level + int32_t(count)) % 2 == 0;
        });
        fenceManager.On(18, [](Plain *, void *, const LayerVertex *v) -> bool { return Bit(gWalls.scenePosts, PointHash(&v->x)); });
        toolbar.On(47, [](Plain *, void *) -> void * { return &W().undoManager; });

        catalog.On(19, [](Plain *, void *, uint32_t key) -> void * { return PartOf(key); })
            .On(26, [](Plain *, void *, uint32_t key, bool orDefault) -> void * {
                if (orDefault) Die("find fence", "or default");
                Product *const part = PartOf(key);
                return part ? &part->fence : nullptr;
            })
            .On(34, [](Plain *, void *, uint32_t key, bool orDefault) -> void * {
                if (!orDefault) Die("find fence arch", "without default");
                return key < uint32_t(kParts) && key % 7 != 5 ? &gWalls.arch[key] : nullptr;
            })
            .On(61, [](Plain *, void *, uint32_t key) -> void * { return key < uint32_t(kAwnings) ? &gWalls.canopy[key] : nullptr; });
        part.On(24, [](Product *self, void *) -> int32_t { return self->kind; })
            .On(42, [](Product *self, void *, uint32_t tools) -> bool { return (self->tools & tools) != 0; });
        unknown
            .On(0, [](Product::Face *self, void *, uint32_t iid, void **out) -> bool {
                if (iid != cITSProductWall::kIid) Die("product interface", std::to_string(iid).c_str());
                if (!self->of->pattern) return false;
                self->of->count.Add();
                *out = &self->of->wall;
                return true;
            })
            .On(1, [](Product::Face *self, void *) -> uint32_t { return self->of->count.Add(); })
            .On(2, [](Product::Face *self, void *) -> uint32_t { return self->of->count.Drop(); });
        product.On(20, [](Product::Face *self, void *) -> int32_t { return self->of->price; });
        wall.On(2, [](decltype(Product::wall) *self, void *) -> const char * { return self->of->pattern; });
        fence.On(8, [](Product::Face *self, void *) -> const char * { return self->of->post; })
            .On(9, [](Product::Face *self, void *) -> uint32_t { return self->of->spacing; });

        graph.On(10, [](Plain *, void *, const float *at) -> void * {
            return Bit(gWalls.deckVertices, PointHash(at) + 9) ? &W().vertex[0] : nullptr;
        });
        walling
            .On(14, [](Plain *, void *, uint32_t id, const WorldName *a, const WorldName *b, const WallSegment *segment) -> bool {
                LogSegment("wall", id, segment);
                Log("  %s and %s", Text(*a), Text(*b));
                return true;
            })
            .On(15, [](Plain *, void *, const WallSegment *segment) -> bool {
                LogSegment("no wall", 0, segment);
                return true;
            })
            .On(16, [](Plain *, void *, uint32_t id, const WallSegment *segment) -> bool {
                LogSegment("arch", id, segment);
                return true;
            })
            .On(17, [](Plain *, void *, const WallSegment *segment) -> bool {
                LogSegment("no arch", 0, segment);
                return true;
            })
            .On(18, [](Plain *, void *, uint32_t id, const WallSegment *segment) -> bool {
                LogSegment("bare", id, segment);
                return true;
            })
            .On(19, [](Plain *, void *, const WallSegment *segment) -> bool {
                LogSegment("no bare", 0, segment);
                return true;
            })
            .On(20, [](Plain *, void *, uint32_t id, const WorldName *a, const WorldName *b, const WallSegment *segment) -> bool {
                LogSegment("fence", id, segment);
                Log("  %s and %s", Text(*a), Text(*b));
                return true;
            })
            .On(21, [](Plain *, void *, const WallSegment *segment) -> bool {
                LogSegment("no fence", 0, segment);
                return true;
            })
            .On(28, [](Plain *, void *, const WallSegment *wall) -> bool { return Bit(gWalls.fences, SegmentHash(wall)); })
            .On(29, [](Plain *, void *, WallSegment *out, const WallSegment *segment) -> void * { return Turned(out, segment); })
            .On(31, [](Plain *, void *, const LayerVertex *v, uint32_t id) -> bool {
                Log("set post %u at %s", id, Words(v, 3).c_str());
                return false;
            })
            .On(32, [](Plain *, void *, const LayerVertex *v, uint32_t id) -> bool {
                Log("no post %u at %s", id, Words(v, 3).c_str());
                return false;
            })
            .On(33, [](Plain *, void *, const LayerVertex *v) -> bool {
                Log("no post at %s", Words(v, 3).c_str());
                return false;
            })
            .On(34, [](Plain *, void *, const LayerVertex *v) -> void { Log("post again at %s", Words(v, 3).c_str()); })
            .On(36, [](Plain *, void *, const WorldName *name, const WallSegment *segment) -> bool {
                Log("pattern %s at %s", Text(*name), Words(segment, 6).c_str());
                return true;
            })
            .On(40, [](Plain *, void *, int32_t kind) -> void * {
                if (kind != 8) Die("wall graph", std::to_string(kind).c_str());
                return gWalls.noDeckGraph ? nullptr : &F().graph;
            })
            .On(49, [](Plain *, void *, WallSegment *out, const WallSegment *segment) -> void * { return Turned(out, segment); })
            .On(51, [](Plain *, void *, WorldName *out, const WallSegment *segment) -> void * {
                return Named(out, {PatternOf(segment, 0)});
            })
            .On(52, [](Plain *, void *, WorldName *out, const WallSegment *segment) -> void * {
                return Named(out, {PatternOf(segment, 4)});
            })
            .On(59, [](Plain *, void *, const LayerVertex *v) -> bool { return Bit(gWalls.posts, PointHash(&v->x)); })
            .On(62, [](Plain *, void *, const LayerVertex *v, uint32_t *products) -> uint32_t {
                const uint32_t hash = PointHash(&v->x) + gWalls.wallsAt;
                const uint32_t walls = hash % 4;
                if (products) *products = walls ? 1 + hash / 4 % walls : 0;
                return walls;
            })
            .On(63, [](Plain *, void *, const LayerVertex *v) -> uint32_t { return (PointHash(&v->x) * 3 + gWalls.wallsAt) % 5; })
            .On(64, [](Plain *, void *, const LayerVertex *v) -> bool { return Bit(gWalls.straight, PointHash(&v->x)); })
            .On(65, [](Plain *, void *, const LayerVertex *v) -> uint32_t { return (PointHash(&v->x) + gWalls.wallsAt) % 5; })
            .On(68, [](Plain *, void *, const LayerVertex *v) -> uint32_t {
                return Bit(gWalls.bare, PointHash(&v->x)) ? 1 + PointHash(&v->x) % 2 : 0;
            })
            .On(72, [](Plain *, void *, const WallSegment *wall) -> bool { return Bit(gWalls.arches, SegmentHash(wall)); })
            .On(73, [](Plain *, void *, WallSegment *out, const WallSegment *segment) -> void * { return Turned(out, segment); })
            .On(76, [](Plain *, void *, int16_t room, nTSWorld::QuadrantList *out, int32_t kind) -> void {
                if (kind != 2 || room < 1 || room > 4) Die("room tiles", std::to_string(kind).c_str());
                out->assign(gWalls.roomTile[room - 1], gWalls.roomTile[room - 1] + gWalls.roomTiles[room - 1]);
            })
            .On(79, [](Plain *, void *, const TileQuadrant *tile, int32_t kind, bool exact) -> int16_t {
                if (kind != 2 || !exact) Die("room at tile", std::to_string(kind).c_str());
                const auto hash = uint32_t(tile->x * 3 + tile->y * 5 + tile->level * 7 + tile->quadrant) + gWalls.rooms;
                return int16_t(int32_t(hash % 6) - 1);
            });
    }
};
inline WallTables &WallT()
{
    static WallTables tables;
    return tables;
}

struct WallStands {
    static bool Refuse(int which, const WallSegment *wall, const uint32_t *id, SnapState *report)
    {
        const uint32_t hash = SegmentHash(wall) + *id;
        if (!Bit(gWalls.blocked[which], hash)) return true;
        if (report) {
            const int32_t code = which == 0 && Bit(gWalls.onlyBuilt, hash) ? 0x41 : 0x34 + which;
            report->Add(SnapErrorReport(code, {wall->from.x, wall->from.y, float(wall->from.level)}));
        }
        return false;
    }
    static bool __cdecl IsClear(const WallSegment *wall, const uint32_t *id, SnapState *report) { return Refuse(0, wall, id, report); }
    static bool __cdecl FitsNeighbours(const WallSegment *wall, const uint32_t *id, SnapState *report)
    {
        return Refuse(1, wall, id, report);
    }
    static bool __cdecl IsSupported(const WallSegment *wall, const uint32_t *id, SnapState *report)
    {
        return Refuse(2, wall, id, report);
    }
    static bool __cdecl CanSetElevation(const Tile *corner, float elevation, uint32_t checks, SnapState *report)
    {
        if (!Bit(gWalls.held, TileHash(corner) + (Bits(elevation) >> 20) + checks % 31)) return true;
        if (report) report->Add(SnapErrorReport(0x36, {float(corner->x), float(corner->y), float(corner->level)}));
        return false;
    }
    static void __fastcall MoveCorner(GroundRecord *self, void *, const Tile *corner, float elevation, bool nearStructures,
                                      int32_t cost)
    {
        Log("%s moves %d %d %d to %08x, %d %d", Name(self).c_str(), corner->x, corner->y, corner->level, Bits(elevation),
            nearStructures, cost);
        GroundAt(*corner) = elevation;
    }
    static uint32_t __cdecl AwningPiece(const Tile *tile, nTSWorld::cIWorldDB *world)
    {
        if (static_cast<void *>(world) != &W().worldDb) Die("awning piece", "world");
        return Bit(gWalls.fits, TileHash(tile)) ? TileHash(tile) : kNone;
    }
    static bool __fastcall PickUpObject(cTSUserToolUndoableObject *self, void *, ifaces::cTSObject *object)
    {
        Log("%s picks up %s", Name(self).c_str(), Name(object).c_str());
        return object->GetAttribute(0x50) % 8 != 0;
    }
    static bool __fastcall DeleteObject(cTSUserToolUndoableObject *self, void *)
    {
        Log("%s deletes its object", Name(self).c_str());
        return self->mMode != 0;
    }
    static bool __cdecl IsKind1Or3(const uint32_t *id) { return KindOf(*id) == 1 || KindOf(*id) == 3; }

    // What a piece of footprint covers follows from where the object is asked about and how it faces.
    static FootprintCache *Footprint(const FakeObject *object, const float *position, int32_t facing)
    {
        auto &footprint = gWalls.footprint[object->id];
        static constexpr float kEdges[] = {-1.0f, -0.5f, -0.0625f, -0.05f, -0.04f, 0.0f, 0.04f, 0.05f, 0.0625f, 0.5f, 1.0f};
        const uint32_t stride = object->attribute[0x53] % std::size(kEdges); // 0: pieces without an extent
        const auto edge = [&](uint32_t salt) {
            return kEdges[(object->attribute[0x51] / 3u + salt * stride + uint32_t(facing) * 3u) % std::size(kEdges)];
        };
        for (uint32_t i = 0; i < 2; ++i) {
            const float x = position[0] + float(i), y = position[1];
            footprint.rect[i] = {x + (std::min)(edge(i), edge(i + 1)), y + (std::min)(edge(i + 2), edge(i + 3)),
                                 x + (std::max)(edge(i), edge(i + 1)), y + (std::max)(edge(i + 2), edge(i + 3))};
        }
        const FootprintRect &a = footprint.rect[0], &b = footprint.rect[1];
        const float spare = facing % 4 == 3 ? -0.5f : 0.0f; // now and then the box is smaller than what is in it
        FootprintCache &cache = footprint.cache;
        cache.mBegin = &footprint.rect[0].x1;
        cache.mEnd = cache.mCapacity = cache.mBegin + 4 * (object->attribute[0x52] % 8 ? 2 : 0);
        cache.mMinX = (std::min)(a.x1, b.x1) - spare;
        cache.mMinY = (std::min)(a.y1, b.y1) - spare;
        cache.mMaxX = (std::max)(a.x2, b.x2) + spare;
        cache.mMaxY = (std::max)(a.y2, b.y2) + spare;
        return &cache;
    }
};

struct WallWorld {
    FloorServices floors;
    Cell world{0x10cc298, &gWorld.worldDb}, partitions{0x10cc2b0, &gFloors.walling};
    shape::StandIn canSetElevation{0x7900f0, &floorelevation::CanSetElevation, &WallStands::CanSetElevation};
    shape::StandIn moveCorner{0x6b8419, &GroundRecord::MoveCorner, &WallStands::MoveCorner};
    shape::StandIn awningPiece{0x7f2880, &worldlot::GetOrComputeAwningIndex, &WallStands::AwningPiece};
    shape::StandIn pickUpObject{0x6b6878, &cTSUserToolUndoableObject::PickUpObject, &WallStands::PickUpObject};
    shape::StandIn deleteObject{0x6b6909, &cTSUserToolUndoableObject::DeleteObject, &WallStands::DeleteObject};

    static void ResetProduct(Rng &rng, Product &product, int32_t kind, const char *what, int id)
    {
        static const int32_t bases[] = {-4, int32_t(offsetof(Product, unknown)) - 4, int32_t(offsetof(Product, product)) - 4};
        static const int32_t wallBases[] = {-4, int32_t(offsetof(Product, unknown)) - int32_t(offsetof(Product, wall)) - 4};
        WallTables &t = WallT();
        product.vt = t.part.Slots();
        product.bases = bases;
        product.unknown = {t.unknown.Slots(), &product};
        product.product = {t.product.Slots(), &product};
        product.fence = {t.fence.Slots(), &product};
        product.wall.vt = t.wall.Slots();
        product.wall.bases = wallBases;
        product.wall.of = &product;
        product.kind = kind;
        product.price = int32_t(rng.Below(400));
        product.tools = rng.Below(16);
        product.spacing = rng.Below(4);
        product.post = rng.Chance(8) ? nullptr : rng.Chance(8) ? "" : "post";
        product.pattern = rng.Chance(20) ? nullptr : rng.Chance(20) ? "wall_brick" : "wall_plain";
        Register(&product, &product.count, what, id);
    }
    void Reset(Rng &rng)
    {
        floors.Reset(rng);
        Walls &w = gWalls;
        WallTables &t = WallT();
        W().worldDb.vt = t.database.Slots();
        W().sceneSystem.vt = t.scene.Slots();
        S().toolbar.vt = t.toolbar.Slots();
        F().catalog.vt = t.catalog.Slots();
        F().walling.vt = t.walling.Slots();
        F().graph.vt = t.graph.Slots();
        Place(w.wallManager, t.wallManager, "wallmanager");
        Place(w.fenceManager, t.fenceManager, "fencemanager");
        Place(w.ground, t.wallManager, "ground");

        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        const auto few = [&] { return rng.Chance(55) ? 0u : mask() & mask() & mask(); };
        w.fences = mask() | mask();
        w.arches = mask() | mask();
        F().walls = mask() | mask();
        w.posts = mask();
        w.straight = mask();
        w.scenePosts = few();
        w.vertexObjects = rng.Chance(30) ? mask() : few();
        w.deckVertices = few();
        w.wallsAt = rng.Below(20);
        w.bare = few();
        w.water = few();
        w.held = few();
        for (uint32_t &blocked : w.blocked) blocked = few();
        w.onlyBuilt = rng.Chance(60) ? ~0u : mask();
        if (rng.Chance(25)) w.blocked[0] |= mask() & w.onlyBuilt; // many of the walls stand already
        w.turned = mask();
        w.fits = ~few();
        w.rooms = rng.Below(6);
        w.width = 9 + int32_t(rng.Below(4));
        w.height = 9 + int32_t(rng.Below(4));
        F().flatBottoms = mask() | mask();
        F().flatTops = mask();
        W().inWorld |= rng.Chance(50) ? ~0u : 0u;
        w.noWallManager = rng.Chance(10);
        w.noFenceManager = rng.Chance(10);
        w.noDeckGraph = rng.Chance(20);
        w.tooManyWalls = rng.Chance(20);
        for (int room = 0; room < 4; ++room) {
            w.roomTiles[room] = int32_t(rng.Below(4));
            for (TileQuadrant &tile : w.roomTile[room]) {
                tile = {3 + int32_t(rng.Below(5)), 3 + int32_t(rng.Below(5)), int32_t(rng.Below(3)), uint8_t(rng.Below(16))};
            }
        }
        // Awnings hang together over most of a level.
        for (auto &column : w.awning) {
            for (auto &tiles : column) {
                for (WorldPair &awning : tiles) {
                    awning.first = rng.Chance(70) ? rng.Below(kAwnings + 1) : kNone;
                    awning.second = rng.Chance(90) ? rng.Below(12) : kNone;
                }
            }
        }
        for (int id = 0; id < kParts; ++id) {
            ResetProduct(rng, w.part[id], kKinds[id], "part", id);
            ResetProduct(rng, w.arch[id], 2, "arch", id);
        }
        for (int id = 0; id < kAwnings; ++id) ResetProduct(rng, w.canopy[id], 0, "awning", id);
        ResetProduct(rng, w.special[0], 0, "special", 0);
        ResetProduct(rng, w.special[1], rng.Chance(85) ? 5 : -1, "special", 1);

        for (FakeObject &object : W().object) {
            object.fixed[0] = 3 + int32_t(rng.Below(4));
            object.fixed[1] = 3 + int32_t(rng.Below(4));
            object.facing = int32_t(rng.Below(8));
            object.kind = rng.Chance(15) ? 2 : 4;
            object.attribute[0x22] = uint16_t(rng.Chance(80) ? 0 : 1 + rng.Below(3));
            object.attribute[0x2a] = uint16_t(rng.Next() & (rng.Chance(80) ? 0xfbff : 0xffff));
            if (rng.Chance(40)) object.attribute[0x3b] = 0x7d;
            object.hangsOn = mask();
            object.beingPlaced = rng.Chance(50);
            object.footprint = &WallStands::Footprint;
        }
    }
};
// The same world with the three rules of wallplacement::CanPlaceWall stood in for; tests/wall_placement_can_place.cpp tests
// those.
struct WallServices : WallWorld {
    shape::StandIn fitsSite{0x79484c, &wallplacement::FitsSite, &WallStands::IsClear};
    shape::StandIn isClearOfObjects{0x794cf4, &wallplacement::IsClearOfObjects, &WallStands::FitsNeighbours};
    shape::StandIn suitsGround{0x79438f, &wallplacement::SuitsGround, &WallStands::IsSupported};
};
// Stands in inside a run, over the one that tests/user_tool_object_fx.h sets for a whole test.
struct Kinds {
    shape::StandIn isKind1Or3{0x7ef760, &worldcatalog::IsKind1Or3, &WallStands::IsKind1Or3};
};

inline SnapState *StateOrNull(Rng &rng) { return rng.Chance(60) ? State() : nullptr; }
inline GroundRecord *Ground() { return reinterpret_cast<GroundRecord *>(&gWalls.ground); }
inline GroundRecord *GroundOrNull(Rng &rng) { return rng.Chance(80) ? Ground() : nullptr; }

inline LayerVertex AnyVertex(Rng &rng)
{
    return {float(4 + rng.Below(4)), float(4 + rng.Below(4)), int32_t(rng.Below(4)) - 1};
}
// A wall from the vertex to one beside it.
inline WallSegment AnyWall(Rng &rng)
{
    const LayerVertex from = AnyVertex(rng);
    const wallplacement::Step step = wallplacement::StepOf(int32_t(rng.Below(8)));
    return {from, {from.x + step.x, from.y + step.y, from.level}};
}

inline void LogWalls(const wallplacement::WallList &walls)
{
    for (const WallSegment &wall : walls) Log("%s", Words(&wall, 6).c_str());
}
inline void LogRecord(const cTSUserToolUndoable &record)
{
    for (const auto &child : record.mPreChildren) Log("child %s", Name(child.Get()).c_str());
    Log("cost %08x", Bits(record.mValueToFloor));
}
inline void LogWallRecord(const WallRecord &record)
{
    for (const WallRecord::Wall &wall : record.mWalls) {
        LogSegment("recorded", wall.mWallId, &wall.mSegment);
        Log("  %s and %s", Text(wall.mPattern), Text(wall.mOtherPattern));
    }
    for (const WallRecord::Post &post : record.mPosts) {
        Log("recorded post %u at %s, %u", post.mWallId, Words(&post.mVertex, 3).c_str(), post.mChange);
    }
    Log("mode %u, full price %d", record.mMode, record.mRefundsFullPrice);
    LogRecord(record);
}
inline void LogAwningRecord(const AwningRecord &record)
{
    for (const AwningRecord::Change &change : record.mChanges) Log("recorded awning %s", Words(&change, 5).c_str());
    LogRecord(record);
}

struct WallRecords {
    Made<WallRecord> walls;
    Made<AwningRecord> awnings;

    WallRecords(difftest::Context &ctx, Rng &rng) : walls(ctx, 0x6baf1e, 0x6bafab), awnings(ctx, 0x6bccb9, 0x6bcce3)
    {
        walls->mRefundsFullPrice = rng.Chance(30);
        walls->mValueToFloor = float(rng.Below(50)) * 0.25f;
        awnings->mValueToFloor = float(rng.Below(50)) * 0.25f;
    }
    void LogBoth()
    {
        LogWallRecord(*walls.Get());
        LogAwningRecord(*awnings.Get());
    }
};

// One function, its world reset before each run: `body(rng, call)`.
template <class Ours, class Body>
void CompareWalls(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    WallServices services;
    Compare(ctx, rva, ours, outcomes, 3000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        const Kinds kinds;
        body(rng, call);
    });
}

} // namespace wallfx
