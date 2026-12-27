// The wall segment nearest to a point (nTSWorld's helper module): src/world/WorldWallSnap.h. Built for speed (/O2).
#include "world/WorldWallSnap.h"

#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "sg/cLightingManager.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <cfloat>
#include <cstring>
#include <set>

namespace worldwalls {

namespace {

using worldstructure::WallSegment;

// A wall segment {x0, y0, level, x1, y1, level} (the levels as raw int32 words).
struct Segment {
    float v[6];
};
static_assert(sizeof(Segment) == sizeof(WallSegment), "Segment layout");

// The candidates' order is the lighting manager's segment order; the set's nodes (0x28 bytes) come from the allocator
// service (0x2e5870) and are freed through it (0x197100).
struct SegmentOrder {
    bool operator()(const Segment &a, const Segment &b) const { return nTSSG::cLightingManager::SegmentLess(a.v, b.v); }
};
using SegmentSet = std::set<Segment, SegmentOrder, GZServiceAllocator<Segment>>;

Segment ToSegment(const WallSegment &wall)
{
    Segment segment;
    std::memcpy(segment.v, &wall, sizeof segment.v);
    return segment;
}

WallSegment ToWall(const Segment &segment)
{
    WallSegment wall;
    std::memcpy(&wall, segment.v, sizeof wall);
    return wall;
}

// The squared distance from p to the segment (p0, p1): to the nearer end, or to the line when p projects inside.
float SquaredDistance(const float *p, const float *p0, const float *p1)
{
    const float dx = p1[0] - p0[0], dy = p1[1] - p0[1];
    const float ax = p0[0] - p[0], ay = p0[1] - p[1];
    const float bx = p1[0] - p[0], by = p1[1] - p[1];
    if (dx * ax + dy * ay > 0.0f) return ay * ay + ax * ax;
    if (0.0f > bx * dx + by * dy) return by * by + bx * bx;
    const float cross = dx * ay - dy * ax;
    return cross * cross / (dy * dy + dx * dx);
}

} // namespace

bool __cdecl NearestWallSegment(const float *position, float *out)
{
    // ORIGINAL-BUG: 0x7e2de0 uses the cached world database and its partition manager without a null check (neither
    // is null once a world is loaded, the only time this is called).
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::WorldPoint point;
    std::memcpy(&point, position, sizeof point);
    if (!world->IsInWorldPoint(&point)) return false;

    float rounded[3];
    worldmath::RoundPositionDown(rounded, position);
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(world->GetPartitions());
    int32_t tile[3];
    worldmath::PositionToTile(tile, position);

    SegmentSet candidates;

    // The tile's own sides and diagonals that carry a wall.
    worldmath::KindedTile edges;
    edges.Set(tile);
    for (; !edges.AtEnd(); edges.Advance()) {
        Segment segment;
        edges.Edge(segment.v);
        const WallSegment wall = ToWall(segment);
        if (partitions->GetWallId(&wall) != 0) candidates.insert(segment);
    }

    // The walls listed at the rounded position, except the ones lying on this tile's own quadrant.
    nTSWorld::LayerVertex roundedVertex;
    std::memcpy(&roundedVertex, rounded, sizeof roundedVertex);
    const int32_t count = static_cast<int32_t>(partitions->WallEdgeCount(&roundedVertex));
    for (int32_t i = 0; i < count; ++i) {
        const Segment segment = ToSegment(partitions->WallEdgeAt(&roundedVertex, static_cast<uint32_t>(i)));
        worldmath::TileQuadrant quadrant;
        worldrect::SegmentToQuadrants(&quadrant, segment.v);
        if (!(quadrant.x == tile[0] && quadrant.y == tile[1] && quadrant.level == tile[2])) candidates.insert(segment);
    }

    if (candidates.empty()) {
        // No wall here: look one level down (the level word is decremented as an integer).
        // ORIGINAL-BUG: 0x7e2de0 recurses with no lower bound on the level: a point with no wall on any level below
        // keeps going down until IsInWorldPoint refuses the level and ends the recursion (answering false).
        float below[3] = {position[0], position[1], 0.0f};
        int32_t level;
        std::memcpy(&level, &position[2], sizeof level);
        --level;
        std::memcpy(&below[2], &level, sizeof level);
        return NearestWallSegment(below, out);
    }

    float best = FLT_MAX;
    Segment result = {{-1.0f, -1.0f, 0.0f, -1.0f, -1.0f, 0.0f}};
    for (const Segment &s : candidates) {
        const float distance = SquaredDistance(position, &s.v[0], &s.v[3]);
        if (!(best > distance)) continue;
        best = distance;
        // The point on the left of (or on) the directed segment keeps its direction; otherwise it is reversed.
        const float bx = s.v[3] - position[0], by = s.v[4] - position[1];
        const float ax = s.v[0] - position[0], ay = s.v[1] - position[1];
        if (bx * ay - by * ax >= 0.0f) {
            result = s;
        } else {
            const float reversed[6] = {s.v[3], s.v[4], s.v[5], s.v[0], s.v[1], s.v[2]};
            std::memcpy(result.v, reversed, sizeof reversed);
        }
    }
    std::memcpy(out, result.v, sizeof result.v);
    return true;
}

bool __cdecl NearestWallSegmentOnGround(const float *position, float *out)
{
    nTSWorld::WorldPoint ground{};
    worldheights::WithLevelOfGround(&ground, position);
    float point[3];
    std::memcpy(point, &ground, sizeof point);
    return NearestWallSegment(point, out);
}

} // namespace worldwalls
