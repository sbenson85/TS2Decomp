// The wall and footprint checks of object placement (lane 261214h): src/world/ObjectPlacementValidate.h.
#include "world/ObjectPlacementValidate.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "game/vtable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ts/cTSObjectFootprint.h"
#include "ts/cTSObjectSelector.h"
#include "simantics/SimGeometry.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallVertex.h"
#include "world/cWorldRoof.h"

namespace ObjectPlacement {

namespace {

using ifaces::cTSObject;
using worldstructure::WallSegment;
using nTSWorld::cIWallEdge;
using nTSWorld::cIWallGraph;
using nTSWorld::cIWallVertex;

// The snap error codes these checks record (SnapErrorReport::mCode).
constexpr int32_t kErrorWallHungObject = 1;
constexpr int32_t kErrorNoWallToHangOn = 7;
constexpr int32_t kErrorWallInTheWay = 8;
constexpr int32_t kErrorRoofInTheWay = 0x2f;
constexpr int32_t kErrorWallOnDiagonal = 0x3b;
constexpr int32_t kErrorNoFenceToHangOn = 0x89;

// The definition fields ReportWallHungObject reads directly via TryGetField, and the values that mark a wall-hung
// object (ValidateWallMounts reads field 0x45 through cTSObject::GetDefinitionField45 instead).
constexpr uint32_t kDefinitionField45 = 0x45;    // 1 for wall-hung objects
constexpr uint32_t kDefinitionFlagsEntry = 0x4a; // 0x40 for wall-hung objects
constexpr int32_t kWallHungStyle = 1;
constexpr int32_t kWallHungFlags = 0x40;

// Attribute 0x2a, the placement attribute: objects with either bit are never stopped by walls through their footprint.
constexpr uint32_t kPlacementAttribute = 0x2a;
constexpr uint16_t kIgnoresWallsBit = 1u << 10;
constexpr uint16_t kIgnoresWallsBit2 = 1u << 13;

// The partition graphs (cIPartitionManager::GraphForKind) the footprint checks walk.
constexpr int32_t kWallGraph = 5;
constexpr int32_t kWallVertexGraph = 6;

// How far around a wall vertex FootprintTouchesWallVertex looks.
constexpr float kVertexReach = 0.05f; // 0xdaf068

// The six edge quadrants of a tile ValidateWallMounts looks at, the placement flag that asks for a wall on each (the
// quadrant's own bit), and the flag beside it: for the four edges (the first four) set means the edge must stay clear of
// walls; for the diagonals unset means it must.
constexpr uint32_t kEdgeQuadrants[6] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x40};
constexpr uint32_t kEdgeClearFlags[6] = {0x100, 0x200, 0x400, 0x800, 0x20, 0x80};
constexpr int32_t kStraightEdges = 4;
constexpr uint16_t kHangsOnFenceFlag = 0x1000; // the object hangs on fences (wall kinds 1 and 3) rather than walls

// A fence this tall (FenceRegionHeight) holds objects.
constexpr float kMinFenceHeight = 0.35f; // 0xda74fc
// The answer cTSObject::GetDefinitionField45 gives for an object that wants a fence dividing rooms.
constexpr int32_t kRoomDividerField45 = 4;

// One footprint rectangle as FootprintCache keeps it.
struct FootprintRect {
    float x1, y1, x2, y2;
};

bool IsEmpty(const FootprintRect &r)
{
    return r.x1 >= r.x2 || r.y1 >= r.y2;
}

// The two (non-empty) rectangles overlap with area.
bool Overlaps(const FootprintRect &a, const FootprintRect &b)
{
    return a.x2 > b.x1 && b.x2 > a.x1 && a.y2 > b.y1 && b.y2 > a.y1;
}

const FootprintRect *RectsBegin(const FootprintCache *footprint)
{
    return reinterpret_cast<const FootprintRect *>(footprint->mBegin);
}
const FootprintRect *RectsEnd(const FootprintCache *footprint)
{
    return reinterpret_cast<const FootprintRect *>(footprint->mEnd);
}
FootprintRect Bounds(const FootprintCache *footprint)
{
    return {footprint->mMinX, footprint->mMinY, footprint->mMaxX, footprint->mMaxY};
}

bool HasNonEmptyRect(const FootprintCache *footprint)
{
    for (const FootprintRect *r = RectsBegin(footprint); r != RectsEnd(footprint); ++r) {
        if (!IsEmpty(*r)) return true;
    }
    return false;
}

// The footprint of the object at the position and facing (the object keeps it; slot 65 refreshes it).
const FootprintCache *FootprintAt(cTSObject *subject, const float *position, const int32_t *facing)
{
    return static_cast<const FootprintCache *>(
        subject->GetFootprintRects(const_cast<float *>(position), const_cast<int32_t *>(facing)));
}

// The box `reach` around the point.
FootprintRect BoxAround(const float *point)
{
    return {point[0] - kVertexReach, point[1] - kVertexReach, point[0] + kVertexReach, point[1] + kVertexReach};
}

// The box lies inside the footprint: it overlaps the footprint's bounds and one of its rectangles.
bool BoxTouchesFootprint(const FootprintRect &box, const FootprintCache *footprint)
{
    const FootprintRect bounds = Bounds(footprint);
    if (IsEmpty(box) || IsEmpty(bounds) || !Overlaps(box, bounds)) return false;
    for (const FootprintRect *r = RectsBegin(footprint); r != RectsEnd(footprint); ++r) {
        if (!IsEmpty(*r) && Overlaps(*r, box)) return true;
    }
    return false;
}

// A wall segment's six words as the box SnapErrorReport places its report at (the level words are raw integer bits).
BoundBox BoxOf(const WallSegment &segment)
{
    return {
        {segment.from.x, segment.from.y, std::bit_cast<float>(segment.from.level)},
        {segment.to.x, segment.to.y, std::bit_cast<float>(segment.to.level)},
    };
}

const Vec3 &AsVec3(const float *position)
{
    return *reinterpret_cast<const Vec3 *>(position);
}

nTSWorld::cIPartitionManager *Partitions(nTSWorld::cIWorldDB *world)
{
    return static_cast<nTSWorld::cIPartitionManager *>(world->GetPartitions());
}

// The roofs leave room for a wall's height above the point (includeOverhang = true).
bool RoofsClearAt(nTSWorld::cIWorldDB *world, nTSWorld::cIWorldRoof *roofs, const float *point)
{
    constexpr bool kIncludeOverhang = true;
    return roofs->IsClearOfRoofs(world->GetWallHeight(), reinterpret_cast<const nTSWorld::WorldPoint *>(point),
                                 kIncludeOverhang);
}

} // namespace

// 0x7e2b00
bool __cdecl IsHalfTileFromEdge(uint32_t edge, const int32_t *tile, const int32_t *facing, const float *position)
{
    // Straight edges (0x01..0x08, or their mount masks 0x100..0x800) map to one of the tile's odd CornerPosition
    // indices (1/3/5/7) before rotating by the facing's quarter-turns (the +6 turns by -90 deg / 6 eighth-turns into
    // CornerPosition's frame). Diagonals and centre bits (0x10..0x80) have no straight wall edge to check.
    // Valid callers (ValidateWallMounts) pass only these quadrant bits; stray bit patterns are unreachable.
    int32_t corner = 0;
    switch (edge) {
    case 0x10: case 0x20: case 0x40: case 0x80:
        return true;
    case 0x01: case 0x100: corner = 3; break;
    case 0x02: case 0x200: corner = 1; break;
    case 0x04: case 0x400: corner = 7; break;
    case 0x08: case 0x800: corner = 5; break;
    default: return false;
    }
    // Uses the raw facing word directly (unlike PartOffsetFromLead's FacingPointerToNotch) because 0x7e2b00 calls
    // CornerPosition directly in the tile's facing frame. The original computes a second corner and never reads it.
    constexpr int32_t kCornerFrameOffset = 6;
    const int32_t quarterTurns = *facing / 2 * 2;
    float at[3];
    worldmath::CornerPosition(at, tile, (corner + kCornerFrameOffset + quarterTurns) % 8);
    // East/West facings (2 and 6) measure across X; all other facings measure across Y.
    const float distance = (*facing == 6 || *facing == 2) ? position[0] - at[0] : position[1] - at[1];
    return std::fabs(distance) == 0.5f;
}

// 0x7e5ce0
bool __cdecl ReportWallHungObject(cTSObject *subject, const float *segment, SnapState *state)
{
    if (!subject->GetObjectInfo()) return false;
    ::cITSObjectSelector *const master = As<::cITSObjectSelector>(subject->GetObjectInfo())->GetMaster();
    if (!master) return false;
    ifaces::cITSObjectDefinition *const definition = master->GetDefinition();
    if (!definition) return false;
    int32_t hangStyle;
    if (!definition->TryGetField(kDefinitionField45, &hangStyle) || hangStyle != kWallHungStyle) return false;
    int32_t flags;
    if (!definition->TryGetField(kDefinitionFlagsEntry, &flags) || flags != kWallHungFlags) return false;

    // Below-ground levels count as ground level.
    const auto level = [](float word) { return std::bit_cast<float>(std::max(std::bit_cast<int32_t>(word), 0)); };
    const BoundBox box{{segment[0], segment[1], level(segment[2])}, {segment[3], segment[4], level(segment[5])}};
    state->Add(SnapErrorReport(kErrorWallHungObject, kOnGround, box));
    return true;
}

// 0x7e69e0
bool __cdecl ObjectClearOfRoofs(cTSObject *subject, const float *position, const int32_t *facing)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(world->GetRoofs());
    if (!subject->IsKind8Or9()) return RoofsClearAt(world, roofs, position);

    int32_t tile[3];
    worldmath::PositionToTile(tile, position);
    float centre[3];
    simgeom::TileCentre(centre, tile);
    const int32_t count = subject->GetFootprintTileCount();
    for (int32_t i = 0; i < count; ++i) {
        float rect[6], turned[6], placed[6];
        subject->GetFootprintTileRect(rect, i);
        worldrect::RotateRect(turned, rect, facing);
        worldrect::OffsetRect(placed, turned, centre);
        float ends[6];
        worldrect::CanonicalSegment(ends, placed);
        if (!RoofsClearAt(world, roofs, &ends[0]) || !RoofsClearAt(world, roofs, &ends[3])) return false;
    }
    return true;
}

// 0x7e6fa0
bool __cdecl FootprintCrossesWall(cTSObject *subject, const float *position, const int32_t *facing, SnapState *state)
{
    const uint16_t placement = subject->GetAttribute(kPlacementAttribute);
    if (placement & (kIgnoresWallsBit | kIgnoresWallsBit2)) return false;
    const FootprintCache *const footprint = FootprintAt(subject, position, facing);
    if (!HasNonEmptyRect(footprint)) return false;

    cIWallGraph *const walls = Partitions(worldsvc::GetWorldDB())->GraphForKind(kWallGraph);
    const int32_t level = std::bit_cast<int32_t>(position[2]);
    WallSegment found;
    float *const foundWords = reinterpret_cast<float *>(&found);
    bool crosses = false;
    if (subject->UnidentifiedSlot107()) { // generated placeholder for cTSObject slot 107 (bounding-box wall test)
        const FootprintRect bounds = Bounds(footprint);
        if (IsEmpty(bounds)) return false;
        crosses = walls->WallInRect(&bounds.x1, level, foundWords);
    } else {
        for (const FootprintRect *r = RectsBegin(footprint); r != RectsEnd(footprint); ++r) {
            if (!IsEmpty(*r) && walls->WallInRect(&r->x1, level, foundWords)) {
                crosses = true;
                break;
            }
        }
    }
    if (crosses && state) state->Add(SnapErrorReport(kErrorWallInTheWay, kOnGround, BoxOf(found)));
    return crosses;
}

// 0x7e6ba0
bool __cdecl FootprintTouchesWallVertex(cTSObject *subject, const float *position, const int32_t *facing, SnapState *)
{
    const FootprintCache *const footprint = FootprintAt(subject, position, facing);
    if (!HasNonEmptyRect(footprint)) return false;
    if (subject->IsKind8Or9()) return false;

    cIWallGraph *const walls = Partitions(worldsvc::GetWorldDB())->GraphForKind(kWallVertexGraph);
    // The corners of the footprint's bounds pushed out to whole tiles, keeping the raw level bits verbatim.
    const float level = position[2];
    const float left = std::floor(footprint->mMinX), bottom = std::floor(footprint->mMinY);
    const float right = std::ceil(footprint->mMaxX), top = std::ceil(footprint->mMaxY);
    const float corners[4][3] = {{left, bottom, level}, {right, top, level}, {left, top, level}, {right, bottom, level}};

    for (const float *corner : corners) {
        cIWallVertex *const vertex = walls->FindVertex(corner);
        if (!vertex) continue;
        const FootprintRect cornerBox = BoxAround(corner);
        cIWallEdge *const first = vertex->FirstEdge();
        cIWallEdge *edge = first;
        do {
            const float *const farEnd = edge->DestVertex()->Position();
            if (BoxTouchesFootprint(cornerBox, footprint) || BoxTouchesFootprint(BoxAround(farEnd), footprint)) {
                return true;
            }
            edge = edge->OnextC();
        } while (edge != first);
    }
    return false;
}

// 0x7e72b0
float *__cdecl PartOffsetFromLead(float *out, ifaces::ObjectTrackerHost *part, const int32_t *facing)
{
    int32_t y, x, level;
    part->GetTilePosition(&y, &x, &level);
    // Precondition: GetLeadHost always returns a non-null host (lone hosts return `this` in 0x547520).
    ifaces::ObjectTrackerHost *const lead = part->GetLeadHost();
    lead->AddRef();
    int32_t leadY, leadX, leadLevel;
    lead->GetTilePosition(&leadY, &leadX, &leadLevel);
    const int32_t dx = x - leadX, dy = y - leadY;

    int32_t along = 0, across = 0;
    constexpr int32_t kNotchMask = 7; // 8 compass notches (0..7); cardinal notches are 0, 2, 4, 6
    switch (FacingPointerToNotch(facing) & kNotchMask) {
    case 0: along = dx; across = dy; break;
    case 2: along = dy; across = -dx; break;
    case 4: along = -dx; across = -dy; break;
    case 6: along = -dy; across = dx; break;
    default: break;
    }
    out[0] = static_cast<float>(along);
    out[1] = static_cast<float>(across);
    out[2] = std::bit_cast<float>(level - leadLevel);
    lead->Release();
    return out;
}

// 0x7ee7a0
bool __cdecl ValidateWallMounts(cTSObject *subject, const float *position, const int32_t *facing, SnapState *state)
{
    const uint16_t flags = subject->GetPlacementFlags();
    if (!flags) return true;

    worlditer::TileCoord tile;
    worldmath::PositionToTile(&tile.x, position);
    nTSWorld::cIPartitionManager *const partitions = Partitions(worldsvc::CachedWorldDB());
    const bool hangsOnFence = (flags & kHangsOnFenceFlag) != 0;
    bool fits = true;
    for (int32_t i = 0; i < 6; ++i) {
        const uint32_t quadrant = kEdgeQuadrants[i];
        WallSegment edge;
        worldheights::QuadrantEdgeCorners(reinterpret_cast<float *>(&edge), quadrant, &tile.x, facing);
        const bool hasWall = partitions->HasWallSegment(&edge);
        bool wallOnEdge = hasWall;  // a room-dividing wall stands on the edge
        bool holdsObject = hasWall; // and it is one the object can hang on
        if (hasWall) {
            const uint32_t id = partitions->GetWallId(&edge);
            if (!worldcatalog::DividesRoomKind2(&id)) {
                wallOnEdge = holdsObject = false;
            } else if (!worldcatalog::UnidentifiedQueryB(&id)) {
                holdsObject = false;
            } else {
                const bool isFence = worldcatalog::IsKind1Or3(&id);
                const bool rightKind = hangsOnFence ? isFence : !isFence;
                const bool tallFence = isFence && worldcatalog::FenceRegionHeight(&id) > kMinFenceHeight;
                if (!rightKind || (isFence && !tallFence)) {
                    holdsObject = false;
                } else if (isFence) {
                    const uint8_t dividesRooms = worldcatalog::FenceDividesRoomKind1(&id);
                    const bool wantsDivider = subject->GetDefinitionField45() == kRoomDividerField45;
                    if (dividesRooms != static_cast<uint8_t>(wantsDivider)) holdsObject = false;
                }
                // Deliberate silent reject in 0x7ee7a0: when an object is not half a tile from a mountable wall edge,
                // the original returns false immediately even when `state` is non-null, without recording a report.
                if (!IsHalfTileFromEdge(quadrant, &tile.x, facing, position)) return false;
            }
            if (worldcatalog::HasGraphRole2(&id) && !ObjectClearOfRoofs(subject, position, facing)) {
                if (!state) return false;
                state->Add(SnapErrorReport(kErrorRoofInTheWay, kOnGround, AsVec3(position)));
                fits = false;
            }
        }

        const bool clearFlagSet = (kEdgeClearFlags[i] & flags) != 0;
        const bool mustStayClear = i < kStraightEdges ? clearFlagSet : !clearFlagSet;
        if (mustStayClear && wallOnEdge) {
            if (!state) return false;
            state->Add(SnapErrorReport(kErrorWallInTheWay, kOnGround, BoxOf(edge)));
            fits = false;
        }
        if ((quadrant & flags) && !holdsObject) {
            if (!state) return false;
            if (!ReportWallHungObject(subject, reinterpret_cast<const float *>(&edge), state)) {
                int32_t code;
                if (hangsOnFence) {
                    code = kErrorNoFenceToHangOn;
                } else {
                    code = partitions->WallOnDiagonal(&tile) ? kErrorWallOnDiagonal : kErrorNoWallToHangOn;
                }
                state->Add(SnapErrorReport(code, kOnGround, BoxOf(edge)));
            }
            fits = false;
        }
    }
    return fits;
}

// 0x7eeb20
bool __cdecl ValidateWalls(cTSObject *subject, const float *position, const int32_t *facing, SnapState *state)
{
    bool fits = true;
    if (!ValidateWallMounts(subject, position, facing, state)) {
        if (!state) return false;
        fits = false;
    }
    if (FootprintCrossesWall(subject, position, facing, state) ||
        FootprintTouchesWallVertex(subject, position, facing, state)) {
        if (!state) return false;
        fits = false;
    }
    if (state) {
        Vec3 at;
        if (state->FindPosition(kErrorWallOnDiagonal, &at)) {
            state->Reset();
            state->Add(SnapErrorReport(kErrorWallOnDiagonal, at));
        }
    }
    return fits;
}

} // namespace ObjectPlacement
