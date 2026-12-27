// The ground a roof covers (src/world/RoofHelpers.h). Built for speed, as the original is.
#include "world/RoofHelpers.h"

#include "sg/RoofFaces.h" // RoofKindIsDiagonal
#include "world/WorldIterators.h"

#include <algorithm>

namespace roofplacement {

void __cdecl RoofFootprint(float x0, float x1, float y0, float y1, uint32_t type, float (*corners)[2])
{
    struct Point {
        float x, y;
    };
    Point outline[4];
    if (nTSSG::RoofKindIsDiagonal(type)) {
        const Point from{x0, y0}, to{x1, y1};
        Point side, otherSide;
        worlditer::RotateCornersFloat(x0, y0, x1, y1, &side.x, &side.y, &otherSide.x, &otherSide.y);
        // Counter-clockwise, `side` comes after `from` when `to` is to its left.
        const float turn = (side.x - from.x) * (to.y - side.y) - (side.y - from.y) * (to.x - side.x);
        if (turn < 0.0f) std::swap(side, otherSide);
        outline[0] = from;
        outline[1] = side;
        outline[2] = to;
        outline[3] = otherSide;
    } else {
        const auto [minX, maxX] = std::minmax({x0, x1});
        const auto [minY, maxY] = std::minmax({y0, y1});
        outline[0] = {minX, minY};
        outline[1] = {maxX, minY};
        outline[2] = {maxX, maxY};
        outline[3] = {minX, maxY};
    }
    for (int32_t i = 0; i < 4; ++i) {
        corners[i][0] = outline[i].x;
        corners[i][1] = outline[i].y;
    }
}

} // namespace roofplacement
