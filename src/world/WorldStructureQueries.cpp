// The structure queries of nTSWorld's helper module (lane 261126j): src/world/WorldStructureQueries.h.
#include "world/WorldStructureQueries.h"

#include "game/game.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cIWorldRoof.h"
#include "ifaces/cTSObject.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/TokenObjectInfo.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "simantics/SimGeometry.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallVertex.h"
#include "world/cWorldCurvedPool.h"
#include "world/ObjectPlacementChecks.h"
#include "world/SnapState.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"

#include <cstring>

namespace worldstructure {

namespace {

using nTSWorld::LayerVertex;
using nTSWorld::WorldTile;

constexpr uint8_t kWholeTile = 0xf;
constexpr uint32_t kTrackerIid = 0x5a6216f6; // cIEdithMTObject: the multi-tile tracker of an object
constexpr int32_t kFirstWallSideKind = 8, kSecondWallSideKind = 9;

// A tile record of a quadrant as the world DB's slots take it (they read the tile's three ints).
WorldTile TileOfQuadrant(const worldmath::TileQuadrant &quadrant)
{
    WorldTile tile;
    tile.x = quadrant.x;
    tile.y = quadrant.y;
    tile.level = quadrant.level;
    tile.segments = 0;
    return tile;
}

void ReleaseCounted(void *counted) { As<cIGZUnknown>(counted)->Release(); }

nTSWorld::cIPartitionManager *Partitions(nTSWorld::cIWorldDB *db)
{
    return static_cast<nTSWorld::cIPartitionManager *>(db->GetPartitions());
}

// A wall that blocks: its catalog entry divides rooms of kind 1 (true without an entry), and a kind other than 1 or 3.
bool IsBlockingWall(nTSWorld::cIPartitionManager *partitions, const WallSegment *segment)
{
    if (!partitions->HasWallSegment(segment)) return false;
    const uint32_t id = partitions->GetWallId(segment);
    return worldcatalog::DividesRoomKind1(&id) && !worldcatalog::IsKind1Or3(&id);
}

// A post that blocks: the same flag, and kind 1 or 3.
bool IsBlockingPost(nTSWorld::cIPartitionManager *partitions, const LayerVertex *vertex)
{
    if (!partitions->HasPost(vertex)) return false;
    const uint32_t id = partitions->GetPostId(vertex);
    return worldcatalog::DividesRoomKind1(&id) && worldcatalog::IsKind1Or3(&id);
}

WorldTile TileAt(int32_t x, int32_t y, int32_t level, uint8_t quadrants)
{
    WorldTile tile;
    tile.x = x;
    tile.y = y;
    tile.level = level;
    tile.segments = static_cast<int8_t>(quadrants);
    return tile;
}

} // namespace

// 0x7e18d0
bool __cdecl IsTileFlat(const WorldTile *tile)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB(); // ORIGINAL-BUG: not checked for null
    const int32_t x = tile->x, y = tile->y, level = tile->level;
    WorldTile corner = TileAt(x, y, level, 0);
    const float h0 = db->GetElevation(&corner);
    corner = TileAt(x, y + 1, level, 0);
    const float h1 = db->GetElevation(&corner);
    corner = TileAt(x + 1, y + 1, level, 0);
    const float h2 = db->GetElevation(&corner);
    corner = TileAt(x + 1, y, level, 0);
    const float h3 = db->GetElevation(&corner);
    return h0 == h1 && h0 == h2 && h0 == h3;
}

// 0x7e0c50
bool __cdecl BlockingPartitionAt(const WorldTile *quadrant)
{
    nTSWorld::cIPartitionManager *const partitions = Partitions(worldsvc::CachedWorldDB());
    const float x = static_cast<float>(quadrant->x);
    const float y = static_cast<float>(quadrant->y);
    const int32_t below = quadrant->level - 1;

    // The two diagonals.
    WallSegment diagonal{{x, y, below}, {x + 1.0f, y + 1.0f, below}};
    if (IsBlockingWall(partitions, &diagonal)) return true;
    WallSegment antiDiagonal{{x + 1.0f, y, below}, {x, y + 1.0f, below}};
    if (IsBlockingWall(partitions, &antiDiagonal)) return true;

    // The outer edge of each quadrant in the mask.
    for (int32_t i = 0; i < 4; ++i) {
        const uint8_t bit = static_cast<uint8_t>(1 << i);
        if ((static_cast<uint8_t>(quadrant->segments) & bit) == 0) continue;
        WallSegment edge{{x, y, below}, {x, y, below}};
        switch (bit) {
        case 1: edge.to.y = y + 1.0f; break;
        case 2:
            edge.from.y = y + 1.0f;
            edge.to.x = x + 1.0f;
            edge.to.y = y + 1.0f;
            break;
        case 4:
            edge.from.x = x + 1.0f;
            edge.from.y = y + 1.0f;
            edge.to.x = x + 1.0f;
            break;
        default: edge.from.x = x + 1.0f; break;
        }
        if (IsBlockingWall(partitions, &edge)) return true;
    }

    // The four corners.
    for (int32_t dx = 0; dx < 2; ++dx) {
        for (int32_t dy = 0; dy < 2; ++dy) {
            LayerVertex corner{static_cast<float>(quadrant->x + dx), static_cast<float>(quadrant->y + dy), below};
            if (IsBlockingPost(partitions, &corner)) return true;
        }
    }
    return false;
}

// 0x7e0980
bool __cdecl StructureOrRoofAt(const WorldTile *quadrant, ifaces::cTSObject *subject)
{
    if (worldheights::AnyStructureAt(quadrant, subject)) return true;
    if (BlockingPartitionAt(quadrant)) return true;
    auto *const roofs = As<ifaces::cIWorldRoof>(worldsvc::GetWorldDB()->GetRoofs());
    return roofs->TileUnderRoof(const_cast<int32_t *>(&quadrant->x));
}

// 0x7e1a00
bool __cdecl StructureNear(const WorldTile *quadrant, ifaces::cTSObject *subject)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    if (db == nullptr) return false;
    const int32_t x = quadrant->x, y = quadrant->y, level = quadrant->level;
    WorldTile tile = TileAt(x, y, level, 0);
    if (level != 0 && !(IsTileFlat(&tile) && db->IsInterior(quadrant))) return false;

    WorldTile whole = TileAt(x, y, level, kWholeTile);
    if (StructureOrRoofAt(&whole, subject)) return true;

    // The sides: structure facing this tile, and whether any facing quadrant has a floor.
    bool facingFloor = false;
    for (worlditer::QuadrantBitIterator side{1}; !side.Done(); side.Next()) {
        const uint8_t direction = static_cast<uint8_t>(side.bit);
        WorldTile neighbour;
        worldmath::NeighbourTile(&neighbour.x, &tile.x, direction);
        if (!db->IsInside(&neighbour)) continue;
        const uint8_t facing = worldmath::OppositeQuadrant(static_cast<int8_t>(direction));
        WorldTile facingQuadrant = TileAt(neighbour.x, neighbour.y, neighbour.level, facing);
        if (worldheights::AnyStructureAt(&facingQuadrant, subject)) return true;
        if (db->HasAnyFloor(&neighbour, static_cast<int8_t>(facing), true)) facingFloor = true;
    }
    if (!facingFloor) return false;

    // The ring two and three steps away.
    for (int32_t dx = -2; dx <= 2; ++dx) {
        for (int32_t dy = -2; dy <= 2; ++dy) {
            const int32_t steps = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            if (steps != 2 && steps != 3) continue;
            WorldTile near = TileAt(x + dx, y + dy, level, kWholeTile);
            if (!db->IsInside(&near)) continue;
            if (worldheights::AnyStructureAt(&near, subject)) return true;
        }
    }

    // The 3 x 3 box around: blocking walls and posts.
    const worlditer::TileCoord lo{x - 1, y - 1, level};
    const worlditer::TileCoord hi{x + 1, y + 1, level};
    worlditer::TileBoxIterator box;
    for (box.Construct(&lo, &hi); !box.Done(); box.Next()) {
        worlditer::TileCoord at;
        box.Get(&at);
        WorldTile boxTile = TileAt(at.x, at.y, at.level, 0);
        if (!db->IsInside(&boxTile)) continue;
        boxTile.segments = static_cast<int8_t>(kWholeTile);
        if (BlockingPartitionAt(&boxTile)) return true;
    }
    return false;
}

// 0x7f2340
uint16_t __cdecl RoomBehindWall(const float *segment, int32_t kind)
{
    worldmath::TileQuadrant quadrant;
    worldrect::SegmentToQuadrants(&quadrant, segment);
    float centre[3];
    worldmath::QuadrantCentre(centre, &quadrant);
    // ORIGINAL-BUG: CachedWorldDB() and its partitions are not checked for null
    nTSWorld::cIPartitionManager *const partitions = Partitions(worldsvc::CachedWorldDB());
    WallSegment wall;
    std::memcpy(&wall, segment, sizeof wall);
    const uint32_t wallId = partitions->GetWallId(&wall);
    if (wallId == 3 && kind == 0 && partitions->GetRoomAtPosition(centre, 2, false) == 0) return 0;
    return static_cast<uint16_t>(partitions->GetRoomAtPosition(centre, kind, false));
}

// 0x7e2770
bool __cdecl IsWallSideKind(int32_t kind)
{
    return kind == kFirstWallSideKind || kind == kSecondWallSideKind;
}

namespace {

// The object of `kind` standing on both tiles: each object on the forward tile whose ObjectKind is `kind` (8 or 9) is
// looked for on the backward tile: the same object when it has no multi-tile tracker (interface 0x5a6216f6), else an
// object whose tracker has the same host. Not counted (the references taken are released before it returns).
void *ObjectOfKindOnBothTiles(nTSWorld::cIWorldDB *world, ifaces::GscObjectTable *objects, const WorldTile &forwardTile,
                              const WorldTile &backwardTile, int32_t kind)
{
    const int32_t forwardCount = world->CountObjects(&forwardTile);
    for (int32_t i = 0; i < forwardCount; ++i) {
        void *const found = objects->FindObject(world->GetObjectAt(i, &forwardTile, true));
        if (found) As<cIGZUnknown>(found)->AddRef();
        if (found == nullptr) continue;
        auto *const object = static_cast<ifaces::cTSObject *>(found);
        const int32_t objectKind = object->ObjectKind();
        if (IsWallSideKind(kind) && objectKind == kind) {
            void *rawTracker = nullptr;
            object->QueryInterface(kTrackerIid, &rawTracker);
            auto *const tracker = static_cast<ifaces::ObjectTracker *>(rawTracker);
            const int32_t backwardCount = world->CountObjects(&backwardTile);
            for (int32_t j = 0; j < backwardCount; ++j) {
                void *const other = objects->FindObject(world->GetObjectAt(j, &backwardTile, true));
                if (other == nullptr) continue;
                As<cIGZUnknown>(other)->AddRef();
                if (tracker == nullptr) {
                    if (other == found) {
                        ReleaseCounted(other);
                        ReleaseCounted(object);
                        return object;
                    }
                } else {
                    void *rawOther = nullptr;
                    if (static_cast<ifaces::cTSObject *>(other)->QueryInterface(kTrackerIid, &rawOther)) {
                        auto *const otherTracker = static_cast<ifaces::ObjectTracker *>(rawOther);
                        ifaces::ObjectTrackerHost *const otherHost = otherTracker->GetHost();
                        if (otherHost == tracker->GetHost()) {
                            otherTracker->Release();
                            ReleaseCounted(other);
                            tracker->Release();
                            ReleaseCounted(object);
                            return object;
                        }
                    }
                    if (rawOther) static_cast<ifaces::ObjectTracker *>(rawOther)->Release();
                }
                ReleaseCounted(other);
            }
            if (tracker) tracker->Release();
        }
        ReleaseCounted(object);
    }
    return nullptr;
}


}  // namespace

// 0x7e3b30
void *__cdecl ObjectOfKindAtSegment(const float *segment, int32_t kind)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB(); // ORIGINAL-BUG: not checked for null
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    worldmath::TileQuadrant forward, backward;
    worldrect::SegmentToQuadrants(&forward, segment);
    worldrect::ReversedSegmentToQuadrants(&backward, segment);
    const WorldTile forwardTile = TileOfQuadrant(forward);
    const WorldTile backwardTile = TileOfQuadrant(backward);
    if (!world->IsInside(&forwardTile) || !world->IsInside(&backwardTile)) return nullptr;
    return ObjectOfKindOnBothTiles(world, objects, forwardTile, backwardTile, kind);
}

// 0x7e37e0
__declspec(noinline) void *__cdecl ObjectOfKindAtSide(const worlditer::TileCoordBit *side, int32_t kind)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB(); // ORIGINAL-BUG: 0x7e37e0 does not check it for null
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    const WorldTile forwardTile = TileAt(side->x, side->y, side->level, 0);
    // The tile across the side: 1 is the y - 1 side, 2 the x - 1, 4 the y + 1, 8 the x + 1 (any other bit stays on the
    // tile). Not checked to be inside the lot.
    int32_t x = side->x, y = side->y;
    switch (side->bit) {
    case 1: --y; break;
    case 2: --x; break;
    case 4: ++y; break;
    case 8: ++x; break;
    default: break;
    }
    const WorldTile backwardTile = TileAt(x, y, side->level, 0);
    return ObjectOfKindOnBothTiles(world, objects, forwardTile, backwardTile, kind);
}

// 0x7defd0
__declspec(noinline) void *__cdecl FirstWallSideObjectAtSide(const worlditer::TileCoordBit *side)
{
    return ObjectOfKindAtSide(side, kFirstWallSideKind);
}

// 0x7f2260
__declspec(noinline) uint32_t __cdecl RoomAtWallSide(const uint32_t *location, int32_t kind)
{
    const int32_t *const cell = reinterpret_cast<const int32_t *>(location);
    worldmath::TileQuadrant quadrant;
    worldrect::CellToQuadrants(&quadrant, cell);
    float centre[3];
    worldmath::QuadrantCentre(centre, &quadrant);
    // ORIGINAL-BUG: 0x7f2260 does not check CachedWorldDB() or its partitions for null
    nTSWorld::cIPartitionManager *const partitions = Partitions(worldsvc::CachedWorldDB());
    float segment[6];
    worldrect::CellToSegment(segment, cell);
    WallSegment wall;
    std::memcpy(&wall, segment, sizeof wall);
    const uint32_t wallId = partitions->GetWallId(&wall);
    if (wallId == 3 && kind == 0 && partitions->GetRoomAtPosition(centre, 2, false) == 0) return 0;
    return static_cast<uint16_t>(partitions->GetRoomAtPosition(centre, kind, false));
}

// 0x7e37b0
void *__cdecl WallSideObject(const float *segment)
{
    if (void *const object = ObjectOfKindAtSegment(segment, kFirstWallSideKind)) return object;
    return ObjectOfKindAtSegment(segment, kSecondWallSideKind);
}

// 0x7f1ee0
bool __cdecl AnyWallAtPostIs(const LayerVertex *post, uint32_t id)
{
    constexpr int32_t kFenceGraph = 11;
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions());
    nTSWorld::cIWallVertex *const vertex = partitions->GraphForKind(kFenceGraph)->FindVertex(&post->x);
    if (!vertex) return false;
    nTSWorld::cIWallEdge *const first = vertex->FirstEdge();
    nTSWorld::cIWallEdge *edge = first;
    do {
        WallSegment wall;
        wall.from = *post;
        // The vertex keeps x, y and the level's word as three floats' bits; copied whole, the level bits come along.
        std::memcpy(&wall.to, edge->DestVertex()->Position(), sizeof wall.to);
        if (partitions->GetWallId(&wall) == id) return true;
        edge = edge->OnextC();
    } while (edge != first);
    return false;
}

// 0x7defe0
void *__cdecl FirstWallSideObject(const float *segment)
{
    return ObjectOfKindAtSegment(segment, kFirstWallSideKind);
}

// 0x7e0800
__declspec(noinline) bool __cdecl IsPositionSupported(const nTSWorld::WorldPoint *position, bool allowStructureNear,
                                                      bool skipFloorCheck, bool ignorePools)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB(); // ORIGINAL-BUG: not checked for null
    worldmath::TileQuadrant quadrant;
    worldmath::PositionToTileQuadrant(&quadrant, &position->x);
    const WorldTile tile = TileAt(quadrant.x, quadrant.y, quadrant.level, quadrant.quadrant);
    if (!db->HasFloorOrGround(&tile, static_cast<int8_t>(quadrant.quadrant), true)) {
        if (!allowStructureNear || !StructureNear(&tile, nullptr)) return false;
    }
    if (position->level != 0 && !IsTileFlat(&tile)) return false;
    if (skipFloorCheck) return true;
    if (!ignorePools && position->level == 0) {
        auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(db->GetCurvedPools());
        if (pools->IsInPool(position->x, position->y)) return false;
    }
    return db->GetFloorVisibility(&tile, nullptr);
}

namespace {

// The wall ids a floor above may rest on.
bool IsLoadBearingWallId(uint32_t id)
{
    switch (id) {
    case 1: case 3: case 5: case 6: case 7: case 8: case 9: case 10: case 15: case 22: case 23: return true;
    default: return false;
    }
}

} // namespace

// 0x7e09d0
bool __cdecl IsSegmentSupported(const float *segment)
{
    worldmath::TileQuadrant sides[2];
    worldrect::SegmentToQuadrants(&sides[0], segment);
    worldrect::ReversedSegmentToQuadrants(&sides[1], segment);
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB(); // ORIGINAL-BUG: not checked for null
    auto *const roofs = As<ifaces::cIWorldRoof>(db->GetRoofs());
    const int32_t *const levels = reinterpret_cast<const int32_t *>(segment);
    for (const worldmath::TileQuadrant &side : sides) {
        const WorldTile tile = TileAt(side.x, side.y, side.level, side.quadrant);
        if (!db->IsInside(&tile)) continue;

        bool structureEverywhere = true;
        for (worlditer::QuadrantBitIterator bit{1}; !bit.Done(); bit.Next()) {
            if ((side.quadrant & bit.bit) == 0) continue;
            const WorldTile quadrant = TileAt(side.x, side.y, side.level, static_cast<uint8_t>(bit.bit));
            if (!worldheights::AnyStructureAt(&quadrant, nullptr)) {
                structureEverywhere = false;
                break;
            }
        }
        if (structureEverywhere) return true;
        if (roofs->TileUnderRoof(const_cast<int32_t *>(&tile.x))) return true;
        if (db->HasFloor(&tile, static_cast<int8_t>(side.quadrant), true)) return true;
        if (levels[2] <= 0) continue;
        nTSWorld::cIPartitionManager *const partitions = Partitions(db);
        if (!partitions) continue;
        WallSegment below;
        std::memcpy(&below, segment, sizeof below);
        --below.from.level;
        --below.to.level;
        if (partitions->HasWallSegment(&below) && IsLoadBearingWallId(partitions->GetWallId(&below))) return true;
    }
    return false;
}

// 0x7e17a0
bool __cdecl IsKindInSupportRange(int32_t kind)
{
    return (kind >= 0x12 && kind <= 0x16) || (kind >= 0x1d && kind <= 0x1f);
}

// 0x7e2530
bool __cdecl AnyTileAtCornerHasDeckFoundation(const int32_t *tile)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB(); // ORIGINAL-BUG: not checked for null
    constexpr uint32_t kNoFoundation = 0xffffffff;
    for (worlditer::TileEdgeIterator around{0, {tile[0], tile[1], tile[2]}}; around.index != 4; ++around.index) {
        worlditer::TileCoordQuadrant at;
        around.Get(&at);
        const WorldTile quadrant = TileAt(at.x, at.y, at.level, at.quadrant);
        if (db->IsInside(&quadrant) && db->GetDeckFoundation(&quadrant) != kNoFoundation) return true;
    }
    return false;
}

namespace {

constexpr int32_t kPoolOnDeck = 0x88, kKind2OnDeck = 0x2d, kBlockedOnDeck = 0x2e;
constexpr int32_t kBlockingObjectKind = 2;
constexpr uint32_t kPlacementField = 0x4a;
constexpr int32_t kNotOnDeckPlacement = 0x40;

// An object that forwards primitives and whose linked definition's placement field (0x4a) is 0x40.
bool ForbidsDeck(ifaces::cTSObject *found)
{
    if (!found->ForwardsPrimitives()) return false;
    // ORIGINAL-BUG: GetObjectInfo's answer is not checked for null.
    ifaces::TokenObjectInfo *const linked = found->GetObjectInfo()->GetLinkedInfo();
    if (!linked) return false;
    ifaces::cITSObjectDefinition *const definition = linked->GetDefinition();
    if (!definition) return false;
    int32_t value;
    return definition->TryGetField(kPlacementField, &value) && value == kNotOnDeckPlacement;
}

} // namespace

// 0x7de320
bool __cdecl IsDeckTileClear(const WorldTile *tile, bool skipPools, ObjectPlacement::SnapState *state)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB(); // ORIGINAL-BUG: not checked for null
    float centre[3];
    simgeom::TileCentre(centre, &tile->x);
    if (!ObjectPlacement::IsWholeTileDeckFoundation(&tile->x)) return true;

    bool clear = true;
    // Without a state the first finding answers; with one, each is reported and the scan goes on.
    auto report = [&](int32_t code) {
        if (!state) return false;
        state->Add(ObjectPlacement::SnapErrorReport(code, ObjectPlacement::kOnGround, *tile));
        clear = false;
        return true;
    };
    if (!skipPools) {
        auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(db->GetCurvedPools());
        if (pools->FindPoolAt(centre[0], centre[1], nullptr) && !report(kPoolOnDeck)) return false;
    }
    const int32_t count = db->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, tile, 1));
        if (!object) continue;
        if (object->ObjectKind() == kBlockingObjectKind && !report(kKind2OnDeck)) return false;
        if (ForbidsDeck(object) && !report(kBlockedOnDeck)) return false;
    }
    return clear;
}

} // namespace worldstructure
