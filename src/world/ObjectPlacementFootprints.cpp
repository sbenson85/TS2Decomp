// The footprint helpers of the neighbour rules (lane 261214za): CollectFootprintRects and FootprintsOverlap,
// src/world/ObjectPlacementRules.h.
#include "world/ObjectPlacementRules.h"

#include <bit>
#include <cmath>
#include <cstdint>

#include "compgeom/CompGeom.h"
#include "sg/FootprintRects.h"
#include "world/ObjectPlacementRects.h"
#include "world/WorldTileRects.h"

namespace ObjectPlacement {

namespace {

using ifaces::cTSObject;
using rects::RoundToTile;

// cTSObject slot 182 with its out buffer typed (the generated interface declares the fourth argument as a word);
// cTSObject::GetSpatialFootprint (0x540560) passes it on to the spatial data source as a footprint cache.
class SpatialFootprintFace : public vtable_detail::Pad<182> {
public:
    virtual uint8_t GetSpatialFootprint(int32_t layer, int32_t tileX, int32_t tileY, RectBuffer *found, uint32_t a5,
                                        uint32_t allCells) = 0; // 182
};

constexpr float kGrid = 0.125f;               // the snapping grid
constexpr float kPerCell = 8.0f;              // 1 / kGrid
constexpr float kGridMargin = 0.01f;          // kept inside the snapped edge
constexpr float kNarrowLimit = 0.0625f;       // a snapped interval narrower than this is widened
constexpr float kNarrowMargin = 0.02f;
constexpr float kHalf = 0.5f;
constexpr float kFloatMax = 3.4028235e+38f;

// The object attribute whose bit 0 makes FootprintsOverlap compare footprint tiles instead of placement corners.
constexpr uint32_t kOverlapAttribute = 0x62;
constexpr uint16_t kOverlapByTiles = 1;

// The footprint helpers in src/ts/cTSObjectFootprint.cpp (slot 65's) round and snap the same way; theirs are local to
// that unit.

// The game's floor and ceil take a double and give a float back.
float FloorF(float x) { return static_cast<float>(std::floor(static_cast<double>(x))); }
float CeilF(float x) { return static_cast<float>(std::ceil(static_cast<double>(x))); }

// One axis: [low, high] snapped inwards to the 1/8 grid with the margin, never leaving the interval (maxss / minss: the
// interval's own edge wins ties and NaNs); a real interval (low < high) that ends up narrower than 1/16 becomes one of
// 0.105 at the snapped low edge.
void SnapInterval(float low, float high, float *snappedLow, float *snappedHigh)
{
    const float lowEdge = FloorF(low * kPerCell + kHalf) * kGrid + kGridMargin;
    const float highEdge = CeilF(high * kPerCell - kHalf) * kGrid - kGridMargin;
    const float left = lowEdge > low ? lowEdge : low;
    float right = highEdge < high ? highEdge : high;
    if (high > low && kNarrowLimit > right - left) right = (left + kGrid) - kNarrowMargin;
    *snappedLow = left;
    *snappedHigh = right;
}

// The rectangle `rect` (x1, y1, x2, y2 about the object) turned to the facing's quarter (two facings each) and moved to
// the position.
void PlaceRect(const float *rect, const float *position, int32_t facing, float *x1, float *y1, float *x2, float *y2)
{
    const float x = position[0];
    const float y = position[1];
    switch (facing & 7) {
    default: // 0, 1
        *y1 = y + rect[1];
        *y2 = y + rect[3];
        *x2 = x + rect[2];
        *x1 = x + rect[0];
        break;
    case 2:
    case 3:
        *y1 = y + rect[0];
        *y2 = y + rect[2];
        *x2 = x - rect[1];
        *x1 = x - rect[3];
        break;
    case 4:
    case 5:
        *y1 = y - rect[3];
        *y2 = y - rect[1];
        *x2 = x - rect[0];
        *x1 = x - rect[2];
        break;
    case 6:
    case 7:
        *y1 = y - rect[2];
        *y2 = y - rect[0];
        *x2 = x + rect[3];
        *x1 = x + rect[1];
        break;
    }
}

// FootprintsOverlap compares footprint tiles (slots 161 and 169) for objects with attribute 0x62 bit 0 or placement
// type 0x76, placement corners (slots 159 and 164) for the rest.
bool OverlapsByTiles(cTSObject *candidate)
{
    return (candidate->GetAttribute(kOverlapAttribute) & kOverlapByTiles) || ObjectTraits::IsPlacementType76(candidate);
}

// One of the object's six-word segments (x, y, level bits, x, y, level bits), turned to the facing.
struct Segment {
    float words[6];
    int32_t Level(int end) const { return std::bit_cast<int32_t>(words[end * 3 + 2]); }
};

Segment TurnedSegment(cTSObject *candidate, bool byTiles, int32_t index, const int32_t *facing)
{
    float rect[6];
    if (byTiles) {
        candidate->GetFootprintTileRect(rect, index);
    } else {
        candidate->GetPlacementCornerRect(rect, index);
    }
    Segment turned;
    worldrect::RotateRect(turned.words, rect, facing);
    return turned;
}

// The two segments run between the same two points (the same levels, the coordinates nearly equal), in either direction.
bool SameSegment(const Segment &a, const Segment &b)
{
    using nGZCompGeom::NearlyEqual;
    const float *p = a.words;
    const float *q = b.words;
    if (a.Level(0) == b.Level(0) && NearlyEqual(p[0], q[0]) && NearlyEqual(p[1], q[1]) && a.Level(1) == b.Level(1) &&
        NearlyEqual(p[3], q[3]) && NearlyEqual(p[4], q[4]))
        return true;
    return a.Level(1) == b.Level(0) && NearlyEqual(p[3], q[0]) && NearlyEqual(p[4], q[1]) && a.Level(0) == b.Level(1) &&
           NearlyEqual(p[0], q[3]) && NearlyEqual(p[1], q[4]);
}

} // namespace

// 0x7e95b0 (noinline: the tests stand in on its address)
__declspec(noinline)
bool __cdecl CollectFootprintRects(cTSObject *subject, const float *position, const int32_t *facing, int32_t layer,
                                   uint32_t allCells, FootprintCache *out)
{
    float origin[3];
    subject->GetLeadTileOffset(origin);
    const int32_t tileX = RoundToTile(origin[0]);
    const int32_t tileY = RoundToTile(origin[1]);

    RectBuffer found;
    // Slot 182 fills `found` and answers in al.
    const uint8_t filled =
        As<SpatialFootprintFace>(subject)->GetSpatialFootprint(layer, tileX, tileY, &found, 1, allCells);
    if (!filled) return false;

    if (out->mBegin != out->mEnd) out->mEnd = out->mBegin;
    out->mMinX = kFloatMax;
    out->mMinY = kFloatMax;
    out->mMaxX = -kFloatMax;
    out->mMaxY = -kFloatMax;
    for (const float *rect = found.mBegin; rect != found.mEnd; rect += 4) {
        float x1, y1, x2, y2;
        PlaceRect(rect, position, *facing, &x1, &y1, &x2, &y2);
        float left, right, bottom, top;
        SnapInterval(x1, x2, &left, &right);
        SnapInterval(y1, y2, &bottom, &top);
        if (out->mMinX > left) out->mMinX = left;
        if (out->mMinY > bottom) out->mMinY = bottom;
        if (right > out->mMaxX) out->mMaxX = right;
        if (top > out->mMaxY) out->mMaxY = top;
        AppendFootprintRect(out, left, bottom, right, top);
    }
    return true;
}

// 0x7e78a0 (noinline: the tests stand in on its address)
__declspec(noinline)
bool __cdecl FootprintsOverlap(cTSObject *subject, cTSObject *other, const int32_t *facing)
{
    const bool subjectByTiles = OverlapsByTiles(subject);
    const bool otherByTiles = OverlapsByTiles(other);
    const int32_t subjectCount = subjectByTiles ? subject->GetFootprintTileCount() : subject->CountPlacementCorners();
    const int32_t otherCount = otherByTiles ? other->GetFootprintTileCount() : other->CountPlacementCorners();
    for (int32_t i = 0; i < subjectCount; ++i) {
        const Segment ours = TurnedSegment(subject, subjectByTiles, i, facing);
        for (int32_t j = 0; j < otherCount; ++j) {
            // ORIGINAL-BUG: the other object's footprint tiles are fetched with the outer index (i), so each of the
            // subject's tiles is compared with one of the other's, repeated; its placement corners use j.
            const int32_t index = otherByTiles ? i : j;
            float rect[6];
            if (otherByTiles) {
                other->GetFootprintTileRect(rect, index);
            } else {
                other->GetPlacementCornerRect(rect, index);
            }
            const int32_t otherFacing = other->GetFacingNotch();
            Segment theirs;
            worldrect::RotateRect(theirs.words, rect, &otherFacing);
            if (SameSegment(ours, theirs)) return true;
        }
    }
    return false;
}

} // namespace ObjectPlacement
