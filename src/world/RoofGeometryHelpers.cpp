// The rules for a diagonal roof's corners, and the outline of a roof (src/world/RoofGeometryHelpers.h). Built for speed, as
// the original is.
#include "world/RoofGeometryHelpers.h"

#include "sg/RoofFaces.h" // RoofKindIsDiagonal
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/cWorldRoof.h"

#include <algorithm>

namespace roofgeometry {

bool __cdecl IsDiamond(uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1)
{
    if (x0 >= x1 && y0 >= y1) return false;
    const bool isOnWholeTiles = (x1 - x0 + y1 - y0) % 2 == 0;
    return isOnWholeTiles && x1 - y1 != x0 - y0 && x1 + y1 != x0 + y0;
}

bool __cdecl RoofOutline(int32_t roofId, float (*corners)[2])
{
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(worldsvc::GetWorldDB()->GetRoofs());
    const nTSWorld::tRoofObject *const roof = roofs->GetRoof(roofId);
    if (!roof) return false;

    struct Point {
        float x, y;
    };
    Point outline[4];
    if (nTSSG::RoofKindIsDiagonal(static_cast<uint32_t>(roof->mType))) {
        const Point from{roof->mX0, roof->mY0}, to{roof->mX1, roof->mY1};
        Point side, otherSide;
        worlditer::RotateCornersFloat(from.x, from.y, to.x, to.y, &side.x, &side.y, &otherSide.x, &otherSide.y);
        if (to.y - from.y > to.x - from.x) {
            outline[0] = side;
            outline[1] = from;
            outline[2] = otherSide;
            outline[3] = to;
        } else {
            outline[0] = from;
            outline[1] = side;
            outline[2] = to;
            outline[3] = otherSide;
        }
        const float turn = (outline[1].x - outline[0].x) * (outline[2].y - outline[1].y) -
                           (outline[1].y - outline[0].y) * (outline[2].x - outline[1].x);
        if (turn < 0.0f) std::swap(outline[1], outline[3]);
    } else {
        constexpr float kInset = 0.1f;
        const float minX = std::min(roof->mX0, roof->mX1) + kInset, maxX = std::max(roof->mX0, roof->mX1) - kInset;
        const float minY = std::min(roof->mY0, roof->mY1) + kInset, maxY = std::max(roof->mY0, roof->mY1) - kInset;
        outline[0] = {minX, minY};
        outline[1] = {maxX, minY};
        outline[2] = {maxX, maxY};
        outline[3] = {minX, maxY};
    }
    for (int32_t i = 0; i < 4; ++i) {
        corners[i][0] = outline[i].x;
        corners[i][1] = outline[i].y;
    }
    return true;
}

} // namespace roofgeometry
