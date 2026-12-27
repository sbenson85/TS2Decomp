// The roof module's wall locators (src/world/WallLocators.h), size-built as the original.
#include "world/WallLocators.h"

#include "rz/StaticGetters.h"
#include "world/RoofMath.h" // UlpsClose
#include "world/cPartitionManager.h"

#include <algorithm>

namespace nTSRoofModule {

namespace {

// The directions a roof's edge can run in (an eighth of a turn each; the locators tell only these apart).
enum tDirection : int32_t { kAlongY = 0, kAlongX = 6, kDiagonalRight = 7 };

// The wall a roof puts under its own edges (also told apart by src/world/WorldStructureQueries.cpp, 0x7a37ec).
constexpr uint32_t kRoofWallId = 3;

constexpr float StepX(int32_t direction) { return direction == kAlongX ? 1.0f : 0.0f; }
constexpr float StepY(int32_t direction) { return direction == kAlongY ? 1.0f : 0.0f; }
constexpr float DiagonalStepX(int32_t direction) { return direction == kDiagonalRight ? 1.0f : -1.0f; }

// The segment from a vertex to the next one along.
WallSegment SegmentFrom(const LayerVertex &from, float stepX, float stepY)
{
    return {from, {from.x + stepX, from.y + stepY, from.level}};
}

} // namespace

// ---- the search for a reached area ----

bool tRoofReachesWall::operator()(const tArea &area) const
{
    if (!area.Contains({mStart.x, mStart.y}) && !area.Contains({mEnd.x, mEnd.y})) return false;
    return MeetsCeilingAt(mStart) || MeetsCeilingAt(mEnd);
}

bool tRoofReachesWall::MeetsCeilingAt(const WorldPoint &point) const
{
    const float roof = mRoofs->RoofHeightAt(mRoofId, point.x, point.y, point.level, false);
    return nTSWorld::roof::UlpsClose(roof, mRoofs->CeilingHeightAt(&point, false));
}

AreaIterator __cdecl FindReachedArea(AreaIterator first, AreaIterator last, tRoofReachesWall reaches)
{
    return std::find_if(first, last, reaches);
}

// ---- cAppendWallLocator ----

cAppendWallLocator::cAppendWallLocator(RoofWallSet *walls)
    : mWalls(walls), mWorldDB(static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())),
      mRoofs(static_cast<nTSWorld::cIWorldRoof *>(mWorldDB->GetRoofs()))
{
}

void cAppendWallLocator::AppendWalls(int32_t count, const LayerVertex &start, float stepX, float stepY)
{
    LayerVertex at = start;
    for (int32_t i = 0; i < count; ++i) {
        const WallSegment segment = SegmentFrom(at, stepX, stepY);
        if (mWorldDB->GetPartitions()->HasWallSegment(&segment) &&
            mWorldDB->GetPartitions()->GetWallId(&segment) == kRoofWallId)
            mWalls->insert(segment);
        at = segment.to;
    }
}

// 0x7a36bd
void cAppendWallLocator::AppendStraightWalls(int32_t, int32_t direction, int32_t count, const LayerVertex *start)
{
    AppendWalls(count, *start, StepX(direction), StepY(direction));
}

// 0x7a3a40
void cAppendWallLocator::AppendDiagonalWalls(int32_t, int32_t direction, int32_t count, const LayerVertex *start)
{
    AppendWalls(count, *start, DiagonalStepX(direction), 1.0f);
}

// ---- cAppendValidWallLocator ----

cAppendValidWallLocator::cAppendValidWallLocator(const std::vector<tArea> *areas, RoofWallSet *walls)
    : cAppendWallLocator(walls), mAreas(areas)
{
}

void cAppendValidWallLocator::AppendReachedWalls(int32_t roofId, int32_t count, const LayerVertex &start, float stepX,
                                                 float stepY)
{
    LayerVertex at = start;
    for (int32_t i = 0; i < count; ++i) {
        const WallSegment segment = SegmentFrom(at, stepX, stepY);
        if (mWalls->find(segment) == mWalls->end()) {
            const tRoofReachesWall reaches(roofId, mRoofs, {at.x, at.y, at.level}, segment.to.x, segment.to.y,
                                           at.level);
            if (FindReachedArea(mAreas->begin(), mAreas->end(), reaches) != mAreas->end()) mWalls->insert(segment);
        }
        at = segment.to;
    }
}

// 0x7a34f9
void cAppendValidWallLocator::AppendStraightWalls(int32_t roofId, int32_t direction, int32_t count,
                                                  const LayerVertex *start)
{
    AppendReachedWalls(roofId, count, *start, StepX(direction), StepY(direction));
}

// 0x7a388d
void cAppendValidWallLocator::AppendDiagonalWalls(int32_t roofId, int32_t direction, int32_t count,
                                                  const LayerVertex *start)
{
    AppendReachedWalls(roofId, count, *start, DiagonalStepX(direction), 1.0f);
}

// ---- the hooks' entry points ----

cAppendWallLocator *__fastcall WallLocatorAdapters::Construct(void *memory, void *, RoofWallSet *walls)
{
    return ::new (memory) cAppendWallLocator(walls);
}
cAppendValidWallLocator *__fastcall WallLocatorAdapters::ConstructValid(void *memory, void *,
                                                                        const std::vector<tArea> *areas,
                                                                        RoofWallSet *walls)
{
    return ::new (memory) cAppendValidWallLocator(areas, walls);
}
cAppendValidWallLocator *__fastcall WallLocatorAdapters::CopyValid(void *memory, void *,
                                                                   const cAppendValidWallLocator &other)
{
    return ::new (memory) cAppendValidWallLocator(other);
}
tRoofReachesWall *__fastcall WallLocatorAdapters::ConstructReaches(void *memory, void *, int32_t roofId,
                                                                   nTSWorld::cIWorldRoof *roofs,
                                                                   const WorldPoint &start, float endX, float endY,
                                                                   int32_t level)
{
    return ::new (memory) tRoofReachesWall(roofId, roofs, start, endX, endY, level);
}
void __fastcall WallLocatorAdapters::AppendStraightWalls(cAppendWallLocator *self, void *, int32_t roofId,
                                                         int32_t direction, int32_t count, const LayerVertex *start)
{
    [[msvc::forceinline_calls]] self->cAppendWallLocator::AppendStraightWalls(roofId, direction, count, start);
}
void __fastcall WallLocatorAdapters::AppendDiagonalWalls(cAppendWallLocator *self, void *, int32_t roofId,
                                                         int32_t direction, int32_t count, const LayerVertex *start)
{
    [[msvc::forceinline_calls]] self->cAppendWallLocator::AppendDiagonalWalls(roofId, direction, count, start);
}
void __fastcall WallLocatorAdapters::ValidAppendStraightWalls(cAppendValidWallLocator *self, void *, int32_t roofId,
                                                              int32_t direction, int32_t count,
                                                              const LayerVertex *start)
{
    [[msvc::forceinline_calls]] self->cAppendValidWallLocator::AppendStraightWalls(roofId, direction, count, start);
}
void __fastcall WallLocatorAdapters::ValidAppendDiagonalWalls(cAppendValidWallLocator *self, void *, int32_t roofId,
                                                              int32_t direction, int32_t count,
                                                              const LayerVertex *start)
{
    [[msvc::forceinline_calls]] self->cAppendValidWallLocator::AppendDiagonalWalls(roofId, direction, count, start);
}

} // namespace nTSRoofModule
