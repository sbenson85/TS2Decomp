// The outlines the wall tools draw (src/world/WallPlacementShapes.h). Built for size, as the original is.
#include "world/WallPlacementShapes.h"

#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

namespace wallplacement {
namespace {

constexpr float kPi = 3.1415927f;
constexpr float kEighthTurn = 0.7853982f;

LayerVertex VertexAt(int32_t x, int32_t y, int32_t level) { return {static_cast<float>(x), static_cast<float>(y), level}; }

} // namespace

Step StepOf(int32_t facing)
{
    static constexpr Step kSteps[8] = {{-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}};
    return kSteps[facing];
}

int32_t Round(float value) { return static_cast<int32_t>(std::lrint(value)); }

int32_t FacingOf(float dx, float dy)
{
    const float angle = static_cast<float>(std::atan2(static_cast<double>(dy), static_cast<double>(dx)));
    return Round((angle + kPi) / kEighthTurn) & 7;
}

// 0x79144e
void __cdecl MeasureRun(const LayerVertex *from, const LayerVertex *to, int32_t *facing, int32_t *tilesX, int32_t *tilesY)
{
    const float dx = to->x - from->x;
    const float dy = to->y - from->y;
    *facing = FacingOf(dx, dy);
    *tilesX = Round(std::fabs(dx));
    *tilesY = Round(std::fabs(dy));
}

// 0x791255
void __cdecl OutlineOctagon(int32_t level, float size, const LayerVertex *centre, WallList *out)
{
    if (!out) return;
    const float cut = std::floor(size / 3.0f);
    const float half = size * 0.5f;
    const float side = (size - 2.0f * cut) * 0.5f; // half as long as a wall that is not a diagonal
    const Step corners[] = {{side, -half}, {half, -side}, {half, side},   {side, half},
                            {-side, half}, {-half, side}, {-half, -side}, {-side, -half}};
    const auto vertex = [&](size_t index) {
        const Step &corner = corners[index % std::size(corners)];
        return LayerVertex{centre->x + corner.x, centre->y + corner.y, level};
    };
    for (size_t index = 0; index < std::size(corners); ++index) out->push_back({vertex(index), vertex(index + 1)});
}

// 0x79d003
void __cdecl OutlineArea(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to, WallList *out)
{
    if (diagonal) {
        OutlineDiamond(kind, from, to, out);
    } else {
        OutlineRectangle(kind, from, to, out);
    }
}

// 0x79d029
void __cdecl OutlineRectangle(DeckKind kind, const TileCoord *from, const TileCoord *to, WallList *out)
{
    const int32_t level = std::max(kind == DeckKind::Pool ? from->level - 1 : from->level,
                                   worldsvc::GetWorldDB()->GetMinLevel());
    const auto addAlongX = [out, level](int32_t x, int32_t y) {
        out->push_back({VertexAt(x, y, level), VertexAt(x + 1, y, level)});
    };
    const auto addAlongY = [out, level](int32_t x, int32_t y) {
        out->push_back({VertexAt(x, y, level), VertexAt(x, y + 1, level)});
    };

    // A single line. Its walls are listed twice more below, as both of the sides.
    if (from->x == to->x) {
        for (int32_t y = from->y; y < to->y; ++y) addAlongY(from->x, y);
    } else if (from->y == to->y) {
        for (int32_t x = from->x; x < to->x; ++x) addAlongX(x, from->y);
    }

    for (int32_t x = from->x; x < to->x; ++x) {
        addAlongX(x, from->y);
        addAlongX(x, to->y);
    }
    for (int32_t y = from->y; y < to->y; ++y) {
        addAlongY(from->x, y);
        addAlongY(to->x, y);
    }
}

// 0x79cb7e
void __cdecl OutlineDiamond(DeckKind kind, const TileCoord *from, const TileCoord *to, WallList *out)
{
    const int32_t width = to->x - from->x;
    const int32_t height = to->y - from->y;
    if (width <= 0 && height <= 0) return;
    if ((width + height) % 2 == 1) return;

    const int32_t level = kind == DeckKind::Pool ? from->level - 1 : from->level;
    const auto addWall = [out, level](int32_t x, int32_t y, int32_t nextY) {
        out->push_back({VertexAt(x, y, level), VertexAt(x + 1, nextY, level)});
    };

    // A single line. The loop below lists its walls again, as both of the sides.
    if (width == height) {
        for (int32_t i = 0; i < width; ++i) addWall(from->x + i, from->y + i, from->y + i + 1);
    }
    if (width == -height) {
        // ORIGINAL-BUG: the line goes to smaller y, but each wall is turned the other way, to y + 1; the walls of the
        // loop below are right (0x79cc84).
        for (int32_t i = 0; i < width; ++i) addWall(from->x + i, from->y - i, from->y - i + 1);
    }

    int32_t x, low, lowTurn, highTurn;
    worlditer::DiamondBounds(from->x, from->y, to->x, to->y, &x, &low, &lowTurn, &highTurn);
    int32_t high = low;
    do {
        const int32_t nextLow = x < lowTurn ? low - 1 : low + 1;
        const int32_t nextHigh = x < highTurn ? high + 1 : high - 1;
        addWall(x, low, nextLow);
        addWall(x, high, nextHigh);
        ++x;
        low = nextLow;
        high = nextHigh;
    } while (low < high);
}

// 0x79ecef
LayerVertex *__cdecl SnapToDiagonal(LayerVertex *out, const LayerVertex *position, const LayerVertex *reference)
{
    // The ends of the tile's side the position is nearest to: a diagonal keeps x + y even or odd, so it reaches one of them.
    enum Corner : int32_t { kAbove = 1, kOwn = 3, kRight = 5, kAboveRight = 7 }; // of worldmath::CornerTile
    worldmath::TileQuadrant tile;
    worldmath::PositionToTileQuadrant(&tile, &position->x);
    const int32_t referenceSum = static_cast<int32_t>(std::floor(reference->x + reference->y));
    const bool ownIsReached = ((tile.x + tile.y + referenceSum) & 1) == 0;
    int32_t corner = kOwn;
    switch (tile.quadrant) {
    case 1: corner = ownIsReached ? kOwn : kAbove; break;
    case 2: corner = ownIsReached ? kAboveRight : kAbove; break;
    case 4: corner = ownIsReached ? kAboveRight : kRight; break;
    case 8: corner = ownIsReached ? kOwn : kRight; break;
    }
    worldmath::CornerPosition(&out->x, &tile.x, corner);
    return out;
}

// 0x79e5d9
void __cdecl WidenDiamond(int32_t margin, const TileCoord *a, const TileCoord *b, TileCoord *first, TileCoord *last,
                          TileCoord *west, TileCoord *east, TileCoord *south, TileCoord *north)
{
    TileCoord p{-1, -1, a->level};
    TileCoord q{-1, -1, b->level};
    worlditer::RotateCornersInt(a->x, a->y, b->x, b->y, &p.x, &p.y, &q.x, &q.y);
    const bool tall = std::abs(b->x - a->x) < std::abs(b->y - a->y);
    *west = tall ? p : *a;
    *east = tall ? q : *b;
    *south = tall ? *a : p;
    *north = tall ? *b : q;

    west->x -= margin;
    east->x += margin;
    south->y -= margin;
    north->y += margin;
    *first = tall ? *south : *west;
    *last = tall ? *north : *east;
}

} // namespace wallplacement
