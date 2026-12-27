#pragma once
// Footprint rectangle tests and coordinate conversions shared by the placement rules (ObjectPlacement.cpp,
// ObjectPlacementFootprints.cpp, ObjectPlacementRules.cpp, ObjectPlacementNeighbours.cpp). Internal to src/world.
#include <bit>
#include <climits>
#include <cstdint>

#include "ts/cTSObjectFootprint.h"
#include "world/cWorldDB.h"

namespace ObjectPlacement::rects {

// The float-to-int conversion of the original (cvttss2si): its out-of-range answer as a defined value.
inline int32_t TruncateToInt32(float v)
{
    if (v >= -2147483648.0f && v < 2147483648.0f) return static_cast<int32_t>(v);
    return INT32_MIN;
}

// A position (x, y, and the level's bits in the third word) as the world point the rules take.
inline nTSWorld::WorldPoint PointAt(const float *position)
{
    return {position[0], position[1], std::bit_cast<int32_t>(position[2])};
}

// The two inlined ways the placement code turns a float into a tile coordinate with the 1.5 * 2^23 trick (the integer
// lands in the low bits of the float). They round in different steps, so they are kept apart.
constexpr float kRoundingShift = 12582912.0f;

// CollectFootprintRects 0x7e95b0: add 0.5, round the shifted value less 0.5 to nearest, then one more when that next
// integer equals the shifted value.
inline int32_t RoundToTile(float value)
{
    const float shifted = value + 0.5f;
    const float tricked = (shifted - 0.5f) + kRoundingShift;
    int32_t tile = static_cast<int32_t>(std::bit_cast<uint32_t>(tricked) - 0x4b400000u);
    if (static_cast<float>(tile + 1) == shifted) ++tile;
    return tile;
}

// ValidateNeighbours 0x7edf60: round x - 0.5 to nearest, then one more when that next integer equals x (rounding down).
inline int32_t FloorToTile(float x)
{
    const float tricked = (x - 0.5f) + kRoundingShift;
    const int32_t rounded = static_cast<int32_t>(std::bit_cast<uint32_t>(tricked) - 0x4b400000u);
    return static_cast<float>(rounded + 1) == x ? rounded + 1 : rounded;
}

// One footprint rectangle (x1, y1, x2, y2), as FootprintCache keeps them.
struct Rect {
    float x1, y1, x2, y2;
};

inline Rect RectAt(const float *words) { return {words[0], words[1], words[2], words[3]}; }
inline Rect ExtentOf(const FootprintCache &cache) { return {cache.mMinX, cache.mMinY, cache.mMaxX, cache.mMaxY}; }
inline Rect ExtentOf(const RectBuffer &buffer) { return {buffer.mMinX, buffer.mMinY, buffer.mMaxX, buffer.mMaxY}; }
inline bool IsNonEmpty(const Rect &r) { return r.x1 < r.x2 && r.y1 < r.y2; }

// `a` and `b` come within `margin` of each other (open intervals: touching at exactly the margin does not count).
inline bool WithinMargin(const Rect &a, const Rect &b, float margin)
{
    return a.x1 < b.x2 + margin && b.x1 - margin < a.x2 && a.y1 < b.y2 + margin && b.y1 - margin < a.y2;
}

// The circle of `radius` around `centre` (x, y) reaches the non-empty rectangle grown by `margin`: the bounding boxes
// first, then, when the centre lies diagonally off a corner, the distance to that corner.
inline bool CircleTouches(const Rect &r, const float *centre, float radius, float margin)
{
    if (!IsNonEmpty(r) || !(0.0f < radius)) return false;
    const float left = r.x1 - margin;
    const float right = r.x2 + margin;
    const float bottom = r.y1 - margin;
    const float top = r.y2 + margin;
    const float cx = centre[0];
    const float cy = centre[1];
    if (!(cx - radius <= right && left <= cx + radius && cy - radius <= top && bottom <= cy + radius)) return false;
    const bool outsideX = cx < left || right < cx;
    const bool outsideY = cy < bottom || top < cy;
    if (!(outsideX && outsideY)) return true;
    const float dx = cx >= left ? cx - right : cx - left;
    const float dy = cy >= bottom ? cy - top : cy - bottom;
    return radius * radius > dy * dy + dx * dx;
}

} // namespace ObjectPlacement::rects
