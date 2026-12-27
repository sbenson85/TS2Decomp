// Moving a point off the walls of its tile (src/ts/GoHerePlacement.h). Built for size, as the original is.
#include "ts/GoHerePlacement.h"

#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <cstdint>

using nTSWorld::WorldPoint;

namespace gohere {

namespace {

// The walls of a tile: one on each side and the two diagonals.
constexpr uint32_t kWallLowY = 0x01;
constexpr uint32_t kWallLowX = 0x02;
constexpr uint32_t kWallHighY = 0x04;
constexpr uint32_t kWallHighX = 0x08;
constexpr uint32_t kWallFalling = 0x10; // y goes down as x goes up
constexpr uint32_t kWallRising = 0x20;

// How far past the margin a point is put.
constexpr float kPastTheMargin = 0.001f;

constexpr float kSquareRootOf2 = 1.41421356f;

float Floor(float value) { return static_cast<float>(std::floor(static_cast<double>(value))); }
float Ceil(float value) { return static_cast<float>(std::ceil(static_cast<double>(value))); }

// How far to go for a wall `distance` away to be further than the margin; 0 when it is.
float MissingDistance(float distance, float margin)
{
    return distance < margin ? (margin - distance) + kPastTheMargin : 0.0f;
}

// The signed step along each axis for a diagonal wall `side` away, negative on its low side; 0 outside the margin.
float DiagonalStep(float side, float margin)
{
    if (side >= 0.0f) return side < margin ? ((margin - side) + kPastTheMargin) / kSquareRootOf2 : 0.0f;
    return -margin < side ? -((side + margin + kPastTheMargin) / kSquareRootOf2) : 0.0f;
}

} // namespace

// 0x68d50e
WorldPoint *__cdecl PushClearOfWalls(WorldPoint *out, ifaces::cITSPerson * /*person*/, const WorldPoint *point, float margin)
{
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    *out = *point;
    int32_t tile[3];
    worldmath::PositionToTile(tile, &point->x);

    for (uint32_t wall = kWallLowY; wall <= kWallRising; wall <<= 1) {
        const worlditer::TileCoordBit edge = {tile[0], tile[1], tile[2], wall};
        if (!world->GetPartitions()->WallOnCellEdge(&edge)) continue;
        const float x = out->x;
        const float y = out->y;
        switch (wall) {
        case kWallLowY: out->y = MissingDistance(y - Floor(y), margin) + y; break;
        case kWallLowX: out->x = MissingDistance(x - Floor(x), margin) + x; break;
        case kWallHighY: out->y = y - MissingDistance(Ceil(y) - y, margin); break;
        case kWallHighX: out->x = x - MissingDistance(Ceil(x) - x, margin); break;
        // ORIGINAL-BUG: 0x68d50e moves the point along a diagonal wall instead of away from it: the axis steps of the two
        // diagonals are swapped, so the sim stays as close to the wall as it was.
        case kWallFalling: {
            const float step = DiagonalStep(((y - Floor(y)) - (Ceil(x) - x)) / kSquareRootOf2, margin);
            out->x = x + step;
            out->y = y - step;
            break;
        }
        case kWallRising: {
            const float step = DiagonalStep(((y - Floor(y)) - (x - Floor(x))) / kSquareRootOf2, margin);
            out->x = x + step;
            out->y = y + step;
            break;
        }
        }
    }
    return out;
}

} // namespace gohere
