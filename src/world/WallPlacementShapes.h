#pragma once
// The outlines the wall tools draw and what they measure on them: runs of walls, rectangles, diagonal rooms and octagons
// (0x791255, 0x79144e and 0x79cb7e-0x79ed96 of the world module; RVAs 1.18.0.187). Free __cdecl functions.
#include "ts/cITSProductBuildStructures.h" // DeckKind
#include "world/WorldIterators.h"
#include "world/WorldStructureQueries.h"

#include <cstdint>
#include <vector>

namespace wallplacement {

using nTSWorld::LayerVertex;
using worlditer::TileCoord;
using worldstructure::WallSegment;

using WallList = std::vector<WallSegment>;

// Where a run of walls goes, in eighths of a turn: 0 to the west (-x), then by the south-west (-x, -y) round.
struct Step {
    float x, y;
};
Step StepOf(int32_t facing);
// The facing of a line that goes (dx, dy).
int32_t FacingOf(float dx, float dy);
// To the nearest whole number, the even one of two.
int32_t Round(float value);

// 0x79144e: the facing of the line and how many tiles it goes each way.
void __cdecl MeasureRun(const LayerVertex *from, const LayerVertex *to, int32_t *facing, int32_t *tilesX, int32_t *tilesY);

// 0x791255: the eight walls of an octagon round the centre, `size` tiles wide, with corners cut by a third of that.
void __cdecl OutlineOctagon(int32_t level, float size, const LayerVertex *centre, WallList *out);

// 0x79d003: the walls round the area between two corners, a rectangle or the same turned by 45 degrees. The walls of a pool
// stand on the level below. Nothing for corners the wrong way round.
void __cdecl OutlineArea(DeckKind kind, bool diagonal, const TileCoord *from, const TileCoord *to, WallList *out);
// 0x79d029
void __cdecl OutlineRectangle(DeckKind kind, const TileCoord *from, const TileCoord *to, WallList *out);
// 0x79cb7e: nothing when the extents add up to an odd number, which has no such shape.
void __cdecl OutlineDiamond(DeckKind kind, const TileCoord *from, const TileCoord *to, WallList *out);

// 0x79ecef: the corner or the middle of the position's tile that a diagonal through the reference can reach. Returns out.
LayerVertex *__cdecl SnapToDiagonal(LayerVertex *out, const LayerVertex *position, const LayerVertex *reference);

// 0x79e5d9: the diamond of the box from a to b, made `margin` tiles larger all round: its four corners and the box
// (first to last) that gives it.
void __cdecl WidenDiamond(int32_t margin, const TileCoord *a, const TileCoord *b, TileCoord *first, TileCoord *last,
                          TileCoord *west, TileCoord *east, TileCoord *south, TileCoord *north);

} // namespace wallplacement
