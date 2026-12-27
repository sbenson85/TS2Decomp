// The heights of nTSWorld's helper module (RVAs 1.18.0.187): src/world/WorldHeights.h. Built for speed (/O2).
#include "world/WorldHeights.h"

#include "misc/X87.h"
#include "rz/cRZString.h"
#include "world/WorldTileMath.h"
#include "world/WorldIterators.h"
#include "world/WorldCatalog.h"
#include "world/WorldService.h"

#include <cfloat>
#include <cmath>
#include <cstring>

namespace worldheights {

namespace {

constexpr float kHalf = 0.5f; // 0xd9c694
constexpr float kOne = 1.0f;  // 0xd9c698

using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;

// Matches the game's fast-floor (1.5 * 2^23 bias): std::floor differs on negative subnormals
// (-tiny rounds to 0, not -1) and |v| >= 2^22 bit patterns exercised by the existing difftest suites.
int32_t FloorToInt(float v)
{
    const float biased = v - 0.5f + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof(bits));
    const int32_t n = static_cast<int32_t>(bits + 0xb4c00000u);
    return static_cast<float>(n + 1) == v ? n + 1 : n;
}

// A float's bits as a sign-magnitude integer, so that the difference of two counts the floats between them.
int32_t Ordered(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    const uint32_t sign = bits >> 31;
    return static_cast<int32_t>((((0u - sign) >> 1) ^ bits) + sign);
}

// The original's closeness test: a and b at most 31 floats apart (the difference's bits above the low five all equal
// its sign).
bool Near(float a, float b)
{
    const int32_t distance = static_cast<int32_t>(static_cast<uint32_t>(Ordered(a)) - static_cast<uint32_t>(Ordered(b)));
    return ((distance >> 26 ^ distance) & ~31) == 0;
}

float Elevation(nTSWorld::cIWorldDB *db, int32_t x, int32_t y, int32_t level)
{
    WorldTile tile{};
    tile.x = x;
    tile.y = y;
    tile.level = level;
    return db->GetElevation(&tile);
}

// h0 at t = 0, h1 at t = 1, on the x87: h1 * t + (1 - t) * h0.
double Lerp87(float h0, float h1, float t)
{
    const double far = x87::Rounded(static_cast<double>(h1) * t);
    const double near = x87::Rounded(x87::Rounded(1.0 - static_cast<double>(t)) * h0);
    return x87::Rounded(far + near);
}

} // namespace

double __cdecl GroundHeightAt(const WorldPoint *point)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    const int32_t level = point->level;
    if (level < db->GetMinLevel()) {
        if (!db->IsInWorld(point->x, point->y)) return 0.0;
        const WorldPoint up{point->x, point->y, point->level + 1};
        const float above = static_cast<float>(GroundHeightAt(&up));
        const float wall = db->GetWallHeight();
        return x87::Rounded(static_cast<double>(above) - wall);
    }
    if (level > db->GetMaxLevel()) {
        if (!db->IsInWorld(point->x, point->y)) return 0.0;
        const float wall = db->GetWallHeight();
        const WorldPoint down{point->x, point->y, point->level - 1};
        return x87::Rounded(GroundHeightAt(&down) + wall);
    }

    const int32_t tx = FloorToInt(point->x);
    const int32_t ty = FloorToInt(point->y);
    WorldTile tile{};
    tile.x = tx;
    tile.y = ty;
    tile.level = level;
    if (!db->IsInside(&tile)) {
        // Clamp onto the corner grid: x to [GetMinX, GetMaxX + 1], y to [GetMinY, GetMaxY + 1] (in the original's call order).
        int32_t highX = db->GetMaxX() + 1;
        int32_t x = tx;
        const int32_t lowX = db->GetMinX();
        if (x < lowX) x = lowX;
        if (x <= highX) highX = x;
        int32_t highY = db->GetMaxY() + 1;
        int32_t y = ty;
        const int32_t lowY = db->GetMinY();
        if (y < lowY) y = lowY;
        if (y <= highY) highY = y;
        WorldTile corner{};
        corner.x = highX;
        corner.y = highY;
        corner.level = level;
        if (!db->IsInsideCorners(&corner)) return 0.0f;
        return db->GetElevation(&corner);
    }

    const float x = point->x;
    const float y = point->y;
    const float floorX = static_cast<float>(std::floor(static_cast<double>(x)));
    const float floorY = static_cast<float>(std::floor(static_cast<double>(y)));
    const bool onX = Near(x, floorX);
    const bool onY = Near(y, floorY);
    if (onX) {
        if (onY) return Elevation(db, tx, ty, level);
        const float t = y - floorY;
        const float h0 = Elevation(db, tx, ty, level);
        const float h1 = Elevation(db, tx, ty + 1, level);
        return Lerp87(h0, h1, t);
    }
    if (onY) {
        const float t = x - floorX;
        const float h0 = Elevation(db, tx, ty, level);
        const float h1 = Elevation(db, tx + 1, ty, level);
        return Lerp87(h0, h1, t);
    }
    const float u = x - floorX;
    const float v = y - floorY;
    const float a = Elevation(db, tx, ty, level);
    const float b = Elevation(db, tx + 1, ty, level);
    const float c = Elevation(db, tx + 1, ty + 1, level);
    const float d = Elevation(db, tx, ty + 1, level);
    const float rv = kOne - v;
    const float nearEdge = d * v + a * rv;
    const float farEdge = b * rv + c * v;
    return nearEdge * (kOne - u) + farEdge * u;
}

int32_t __cdecl LevelOfGround(const float *position)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    const int32_t lowest = db->GetMinLevel();
    for (int32_t level = db->GetMaxLevel(); level >= lowest; --level) {
        const WorldPoint point{position[0], position[1], level};
        const float ground = static_cast<float>(GroundHeightAt(&point));
        if (position[2] + 0.01f > ground) return level;
    }
    return lowest;
}

int32_t __cdecl NearestGroundLevel(const float *position)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    const int32_t lowest = db->GetMinLevel();
    float above = FLT_MAX; // the ground of the level above
    for (int32_t level = db->GetMaxLevel(); level >= lowest; --level) {
        const WorldPoint point{position[0], position[1], level};
        const float ground = static_cast<float>(GroundHeightAt(&point));
        if (position[2] >= ground) return (ground + above) * 0.5f >= position[2] ? level : level + 1;
        above = ground;
    }
    return lowest;
}

bool __cdecl VertexTouchesDeckFoundation(const int32_t *vertex)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    worlditer::TileEdgeIterator around{0, {vertex[0], vertex[1], vertex[2]}};
    for (; around.index != 4; ++around.index) {
        worlditer::TileCoordQuadrant at;
        around.Get(&at);
        WorldTile tile{at.x, at.y, at.level, static_cast<int8_t>(at.quadrant)};
        if (!db->IsInside(&tile)) continue;
        for (int32_t bit = 1; bit <= 8; bit <<= 1) {
            if (!(bit & at.quadrant)) continue;
            const WorldTile quadrant{at.x, at.y, at.level, static_cast<int8_t>(bit)};
            if (db->GetDeckFoundation(&quadrant) == 4) return true;
        }
    }
    return false;
}

bool __cdecl IsDeckFoundationTile(const worldmath::TileQuadrant *tile)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    const WorldTile at{tile->x, tile->y, tile->level, static_cast<int8_t>(tile->quadrant)};
    // ORIGINAL-BUG: 0x7e0380 (and its wrappers 0x7e0430, 0x7e0470): the world database is dereferenced without a null check.
    if (!db->IsInside(&at)) return false;
    const uint32_t deck = db->GetDeckFoundation(&at);
    return worldcatalog::IsDeckFoundation(&deck);
}

bool __cdecl IsDeckFoundationKind4Tile(const worldmath::TileQuadrant *tile)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    // ORIGINAL-BUG: 0x7e0920: the world database is dereferenced without a null check.
    const uint32_t deck = db->GetDeckFoundation(reinterpret_cast<const WorldTile *>(tile));
    return worldcatalog::IsDeckFoundationKind4(&deck);
}

bool __cdecl IsLevelBelowDeckFoundation(const worldmath::TileQuadrant *tile)
{
    worldmath::TileQuadrant below = *tile;
    below.level = tile->level - 1;
    return IsDeckFoundationTile(&below);
}

bool __cdecl IsSunkenTile(const int32_t *tile)
{
    const worldmath::TileQuadrant whole{tile[0], tile[1], tile[2], 0xf};
    return IsLevelBelowDeckFoundation(&whole);
}

bool __cdecl TerrainTypeIsRoad(const int32_t *tile)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    const WorldTile whole{tile[0], tile[1], tile[2], 0xf, {}};
    const char *const pattern = db->GetFloorPatternName(&whole).text;
    const char *const empty = db->GetEmptyPatternName().text;
    if (!pattern) {
        if (!empty) return false;
    } else if (empty && _stricmp(pattern, empty) == 0) {
        return false;
    }
    // ORIGINAL-BUG: 0x7e056c falls through to strlen(nullptr) if pattern is null while empty is non-null.
    cRZString name(pattern);
    return name.StartsWith("road_", 5, true) || name.StartsWith("sidewalk", 8, true);
}

bool __cdecl SegmentOnDeckFoundation(const float *segment)
{
    int32_t start[3], end[3];
    return VertexTouchesDeckFoundation(worldmath::RoundPositionToTileB(start, segment)) &&
           VertexTouchesDeckFoundation(worldmath::RoundPositionToTileB(end, segment + 3));
}

WorldPoint *__cdecl WithLevelAboveGround(WorldPoint *out, const float *in)
{
    const int32_t level = LevelOfGround(in);
    out->x = in[0];
    out->y = in[1];
    out->level = level + 1;
    return out;
}

WorldPoint *__cdecl WithLevelOfGround(WorldPoint *out, const float *in)
{
    const int32_t level = LevelOfGround(in);
    out->x = in[0];
    out->y = in[1];
    out->level = level;
    return out;
}

bool __cdecl HasFloorOrGroundAt(const float *position, bool checkVisible)
{
    worldmath::TileQuadrant tile;
    worldmath::PositionToTileQuadrant(&tile, position);
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    if (!db) return false;
    const WorldTile worldTile{tile.x, tile.y, tile.level, static_cast<int8_t>(tile.quadrant), {}};
    if (!db->IsInside(&worldTile)) return false;
    return db->HasFloorOrGround(&worldTile, static_cast<int8_t>(tile.quadrant), checkVisible);
}

} // namespace worldheights
