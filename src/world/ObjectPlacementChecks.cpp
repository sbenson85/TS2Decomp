// The tile and ceiling checks of the ObjectPlacement helper module (src/world/ObjectPlacementChecks.h). Built for speed
// (/O2).
#include "world/ObjectPlacementChecks.h"

#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSObjectFootprint.h"
#include "ts/cITSGlobals.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldCurvedPool.h"

#include <bit>
#include <cmath>

namespace ObjectPlacement {

namespace {

using nTSWorld::WorldTile;

constexpr int8_t kWholeTile = 0x0f;            // all four quadrants
constexpr float kCeilingClearanceEpsilon = 0.001f;
constexpr int32_t kObjectKind10 = 10;
constexpr float kCurvedPoolReach = 1.85f;      // how far from a curve's centre a point still counts as inside it
constexpr uint32_t kNoAwning = 0xffffffffu;
constexpr float kAwningTouchReach = 0.02f;     // how near a footprint an awning edge point still touches it
constexpr float kAwningTouchReachSquared = kAwningTouchReach * kAwningTouchReach;

struct Rect {
    float x1, y1, x2, y2;
};

bool IsEmpty(const Rect &r)
{
    return !(r.x1 < r.x2 && r.y1 < r.y2);
}

// Truncate float to int32_t without C++ UB (matching cvttss2si -> INT32_MIN on out-of-range / NaN, e.g. ClearFootprint's
// +/-FLT_MAX extent when BuildFootprint produces zero rectangles).
int32_t TruncateToInt32(float v)
{
    if (v >= -2147483648.0f && v < 2147483648.0f) return static_cast<int32_t>(v);
    return INT32_MIN;
}

// The point lies within kAwningTouchReach of the (non-empty) rectangle: inside the rectangle grown by the reach and,
// off both of its sides at once, within the reach of the nearest corner.
bool IsNear(const Rect &r, const nTSWorld::LayerVertex &p)
{
    if (p.x - kAwningTouchReach > r.x2 || r.x1 > p.x + kAwningTouchReach) return false;
    if (p.y - kAwningTouchReach > r.y2 || r.y1 > p.y + kAwningTouchReach) return false;
    if ((r.x1 <= p.x && p.x <= r.x2) || (r.y1 <= p.y && p.y <= r.y2)) return true;
    const float dx = p.x < r.x1 ? p.x - r.x1 : p.x - r.x2;
    const float dy = p.y < r.y1 ? p.y - r.y1 : p.y - r.y2;
    return dx * dx + dy * dy < kAwningTouchReachSquared;
}

// The tile corner a curved pool's curve turns about: its tile moved one step along each axis by its direction.
void CurveCentre(const nTSSG::CurvedPoolRecord &pool, int32_t *x, int32_t *y)
{
    *x = pool.mTile[0];
    *y = pool.mTile[1];
    switch (pool.mDirection) {
    case 0: --*x; --*y; break;
    case 2: ++*x; --*y; break;
    case 4: ++*x; ++*y; break;
    case 6: --*x; ++*y; break;
    default: break;
    }
}

} // namespace

bool __cdecl IsCeilingAboveWallHeight(const WorldTile *tile)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const float wallHeight = world->GetWallHeight();
    const WorldTile above = {tile->x, tile->y, tile->level + 1, tile->segments, {}};
    if (!world->IsInside(&above) || !worldstructure::StructureOrRoofAt(&above, nullptr)) return false;

    for (worlditer::TileCornerIterator it{0, {tile->x, tile->y, tile->level}}; !it.Done(); ++it.index) {
        worlditer::TileCoord coord;
        it.Get(&coord);
        const WorldTile corner = {coord.x, coord.y, coord.level, 0, {}};
        const WorldTile cornerAbove = {coord.x, coord.y, coord.level + 1, 0, {}};
        if (world->IsInsideCorners(&corner) && world->IsInsideCorners(&cornerAbove)) {
            const float low = world->GetElevation(&corner);
            const float high = world->GetElevation(&cornerAbove);
            // The x87 subtractions run at double precision and round once to float.
            const float gap = static_cast<float>(static_cast<double>(high) - static_cast<double>(low) -
                                                 static_cast<double>(kCeilingClearanceEpsilon));
            if (gap > wallHeight) return true;
        }
    }
    return false;
}

bool __cdecl IsWholeTileCeilingTooLow(const int32_t *tile, bool requireFloorAbove)
{
    const WorldTile whole = {tile[0], tile[1], tile[2], kWholeTile, {}};
    return worldlot::IsTileCeilingTooLow(&whole, requireFloorAbove);
}

bool __cdecl IsWholeTileDeckFoundation(const int32_t *tile)
{
    const worldmath::TileQuadrant whole = {tile[0], tile[1], tile[2], static_cast<uint8_t>(kWholeTile)};
    return worldheights::IsDeckFoundationTile(&whole);
}

bool __cdecl IsCeilingTooHighAt(ifaces::cTSObject *subject, const float *position)
{
    if (subject->ObjectKind() != kObjectKind10) return false;
    int32_t tile[3];
    worldmath::PositionToTile(tile, position);
    const WorldTile whole = {tile[0], tile[1], tile[2], kWholeTile, {}};
    return IsCeilingAboveWallHeight(&whole);
}

bool __cdecl IsCeilingTooLowAt(ifaces::cTSObject *subject, const float *position)
{
    if (subject->HasPostTransform()) return false;
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    ifaces::TokenObjectInfo *const info = subject->GetObjectInfo();
    if (definitions && (definitions->IsSelected(info) || definitions->Unidentified49(info) ||
                        definitions->Unidentified51(info) || definitions->Unidentified50(info))) {
        return false;
    }

    int32_t tile[3];
    worldmath::PositionToTile(tile, position);
    // A kind-5 object (IsKind5Object) without a post-transform needs no floor above. The original asks the kind
    // either way, after that test.
    const bool floorless = subject->IsKind5Object() && !subject->HasPostTransform();
    const bool requireFloorAbove = subject->ObjectKind() != kObjectKind10 && !floorless;
    return IsWholeTileCeilingTooLow(tile, requireFloorAbove);
}

bool __cdecl IsBesideRaisedTile(const WorldTile *tile)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (worldheights::AnyCornerAboveGround(tile)) return false;

    const worlditer::TileCoord lo = {tile->x - 1, tile->y - 1, tile->level};
    const worlditer::TileCoord hi = {tile->x + 1, tile->y + 1, tile->level};
    worlditer::TileBoxIterator box;
    for (box.Construct(&lo, &hi); !box.Done(); box.Next()) {
        worlditer::TileCoord at;
        box.Get(&at);
        const bool isTile = at.x == tile->x && at.y == tile->y && at.level == tile->level;
        const bool alongEdge = at.x == tile->x || at.y == tile->y;
        if (isTile || !alongEdge) continue;
        const WorldTile neighbour = {at.x, at.y, at.level, 0, {}};
        if (world->IsInside(&neighbour) && worldheights::AnyCornerAboveGround(&neighbour)) return true;
    }
    return false;
}

bool __cdecl AllCornersAboveGround(const int32_t *tile)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    for (worlditer::TileCornerIterator it{0, {tile[0], tile[1], tile[2]}}; !it.Done(); ++it.index) {
        worlditer::TileCoord coord;
        it.Get(&coord);
        const WorldTile corner = {coord.x, coord.y, coord.level, 0, {}};
        if (!world->IsAboveGround(&corner)) return false;
    }
    return true;
}

bool __cdecl IsDeckFoundationInsideCurvedPool(const nTSWorld::WorldPoint *point)
{
    worldmath::TileQuadrant quadrant;
    if (!worldheights::IsDeckFoundationTile(worldmath::PositionToTileQuadrant(&quadrant, &point->x))) return false;

    auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(worldsvc::CachedWorldDB()->GetCurvedPools());
    int32_t id;
    if (!pools->FindPoolAt(point->x, point->y, &id)) return true;

    int32_t cx, cy;
    CurveCentre(*pools->GetPool(id), &cx, &cy);
    const float dx = point->x - static_cast<float>(cx);
    const float dy = point->y - static_cast<float>(cy);
    const float distance = static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy)));
    return distance < kCurvedPoolReach;
}

bool __cdecl FootprintTouchesAwning(ifaces::cTSObject *subject, const float *position)
{
    const uint32_t notch = static_cast<uint32_t>(subject->GetFacingNotch());
    RectBuffer footprint;
    // ifaces::cTSObject and ::cTSObject share the same primary face address.
    cTSObjectFootprintAdapters::BuildFootprint(reinterpret_cast<::cTSObject *>(subject), position, &notch,
                                               reinterpret_cast<FootprintCache *>(&footprint));
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();

    const Rect extent = {footprint.mMinX, footprint.mMinY, footprint.mMaxX, footprint.mMaxY};
    const Rect *const rectsBegin = reinterpret_cast<const Rect *>(footprint.mBegin);
    const Rect *const rectsEnd = reinterpret_cast<const Rect *>(footprint.mEnd);
    const int32_t level = std::bit_cast<int32_t>(position[2]); // the third word is the level's bits
    const worlditer::TileCoord lo = {TruncateToInt32(extent.x1 - 1.0f), TruncateToInt32(extent.y1 - 1.0f), level};
    const worlditer::TileCoord hi = {TruncateToInt32(extent.x2 + 1.0f), TruncateToInt32(extent.y2 + 1.0f), level};
    worlditer::TileBoxIterator box;
    for (box.Construct(&lo, &hi); !box.Done(); box.Next()) {
        worlditer::TileCoord at;
        box.Get(&at);
        const WorldTile tile = {at.x, at.y, at.level, 0, {}};
        if (world->GetAwning(&tile) == kNoAwning) continue;
        worldlot::LayerVertexVector edges;
        worldlot::TileEdgeQuery(&tile, world, &edges);
        for (const nTSWorld::LayerVertex &edge : edges) {
            if (IsEmpty(extent) || !IsNear(extent, edge)) continue;
            for (const Rect *r = rectsBegin; r != rectsEnd; ++r) {
                if (!IsEmpty(*r) && IsNear(*r, edge)) return true;
            }
        }
    }
    return false;
}

} // namespace ObjectPlacement
