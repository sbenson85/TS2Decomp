#pragma once
// Rectangles of terrain vertices or tiles, for the terrain tools and their undo records.
#include "gz/cDraw2D.h"
#include "sg/cTerrainGeometryData.h"
#include "world/cWorldDB.h"

#include <climits>

namespace terraintools {

// Holds nothing yet.
constexpr nTSWorld::TerrainRect kNoVertices{INT_MAX, INT_MAX, INT_MIN, INT_MIN};

// 0x3b2680
inline void Grow(nTSWorld::TerrainRect *rect, int32_t x, int32_t y)
{
    nTSSG::cTerrainGeometryData::Rect grown{rect->x0, rect->y0, rect->x1, rect->y1};
    nTSSG::cTerrainGeometryData::GrowRect(&grown, x, y);
    *rect = {grown.xmin, grown.ymin, grown.xmax, grown.ymax};
}

// 0x150e20: false when they do not meet.
inline bool Overlap(nTSWorld::TerrainRect *out, const nTSWorld::TerrainRect &a, const nTSWorld::TerrainRect &b)
{
    const cGZRect first{a.x0, a.y0, a.x1, a.y1};
    const cGZRect second{b.x0, b.y0, b.x1, b.y1};
    cGZRect both;
    const bool meet = nGZGraphic4::cDraw2D::Intersect(&both, &first, &second);
    *out = {both.left, both.top, both.right, both.bottom};
    return meet;
}

} // namespace terraintools
