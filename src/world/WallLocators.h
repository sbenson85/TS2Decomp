#pragma once
// nTSRoofModule's wall locators (lane 261215h, campaign world-lot). RVAs 1.18.0.187.
//
// The roof module walks along a roof's edges and collects the walls standing there in a set the caller keeps. A
// locator's slots each walk a run of tile edges or tile diagonals, one wall segment at a time, and decide which
// segments belong: cAppendWallLocator takes the partitions whose wall is the roof's own kind; cAppendValidWallLocator
// takes any segment with an end on the surface of the roof within a set of areas.
//
// Both are global-scope structs in the original; they share the triangles' namespace (world/RoofModuleTriangles.h).
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"

#include <cstddef>
#include <cstdint>
#include <new>
#include <set>
#include <vector>

namespace nTSRoofModule {

using nTSWorld::LayerVertex;
using nTSWorld::WallSegment;
using nTSWorld::WorldPoint;
using RoofWallSet = std::set<WallSegment, nTSWorld::WallSegmentLess>;

// An area of the lot, in tiles, its edges included.
struct tArea {
    float left, top, right, bottom;

    // 0x19d2b0: no coordinate outside (so a NaN is inside).
    bool Contains(const float (&point)[2]) const;
};
static_assert(sizeof(tArea) == 0x10, "layout");
using AreaIterator = std::vector<tArea>::const_iterator;

// Whether a roof comes down to a wall in an area: one of the wall's two ends is in the area, and at one of them (not
// always the same one) the roof's surface is where the ceiling is.
class tRoofReachesWall {
public:
    tRoofReachesWall(int32_t roofId, nTSWorld::cIWorldRoof *roofs, const WorldPoint &start, float endX, float endY,
                     int32_t level)
        : mRoofId(roofId), mRoofs(roofs), mStart(start), mEnd{endX, endY, level}
    {
    } // 0x7a2ab5

    bool operator()(const tArea &area) const;

private:
    bool MeetsCeilingAt(const WorldPoint &point) const;

    int32_t mRoofId;                // +0
    nTSWorld::cIWorldRoof *mRoofs;  // +4
    WorldPoint mStart;              // +8
    WorldPoint mEnd;                // +0x14
};
static_assert(sizeof(tRoofReachesWall) == 0x20, "passed by value");

// 0x7a0baa: the first of the areas in which the roof reaches the wall (std::find_if in the original, made here so that
// it can be hooked).
AreaIterator __cdecl FindReachedArea(AreaIterator first, AreaIterator last, tRoofReachesWall reaches);

struct cAppendWallLocator { // 0xdfe818
    explicit cAppendWallLocator(RoofWallSet *walls); // 0x7a20ff

    // `count` edges from `start` on: along x for direction 6, along y for direction 0.
    virtual void AppendStraightWalls(int32_t roofId, int32_t direction, int32_t count, const LayerVertex *start); // 0
    // `count` tile diagonals from `start` on, one row further each: to the right for direction 7, else to the left.
    virtual void AppendDiagonalWalls(int32_t roofId, int32_t direction, int32_t count, const LayerVertex *start); // 1

    RoofWallSet *mWalls;             // +4: where the walls go (the caller's)
    nTSWorld::cIWorldDB *mWorldDB;   // +8
    nTSWorld::cIWorldRoof *mRoofs;   // +0xc

private:
    void AppendWalls(int32_t count, const LayerVertex &start, float stepX, float stepY);
};
static_assert(sizeof(cAppendWallLocator) == 0x10, "layout");

struct cAppendValidWallLocator : cAppendWallLocator { // 0xdfe824
    cAppendValidWallLocator(const std::vector<tArea> *areas, RoofWallSet *walls); // 0x7a20e0

    void AppendStraightWalls(int32_t roofId, int32_t direction, int32_t count, const LayerVertex *start) override;
    void AppendDiagonalWalls(int32_t roofId, int32_t direction, int32_t count, const LayerVertex *start) override;

    const std::vector<tArea> *mAreas; // +0x10 (the caller's)

private:
    void AppendReachedWalls(int32_t roofId, int32_t count, const LayerVertex &start, float stepX, float stepY);
};
static_assert(sizeof(cAppendValidWallLocator) == 0x14, "layout");

// The hooks' entry points (src/hook/tables/RoofModuleTriangles.cpp).
struct WallLocatorAdapters {
    static cAppendWallLocator *__fastcall Construct(void *memory, void *, RoofWallSet *walls);
    static cAppendValidWallLocator *__fastcall ConstructValid(void *memory, void *, const std::vector<tArea> *areas,
                                                              RoofWallSet *walls);
    static cAppendValidWallLocator *__fastcall CopyValid(void *memory, void *, const cAppendValidWallLocator &other);
    static tRoofReachesWall *__fastcall ConstructReaches(void *memory, void *, int32_t roofId,
                                                         nTSWorld::cIWorldRoof *roofs, const WorldPoint &start,
                                                         float endX, float endY, int32_t level);
    static void __fastcall AppendStraightWalls(cAppendWallLocator *self, void *, int32_t roofId, int32_t direction,
                                               int32_t count, const LayerVertex *start);
    static void __fastcall AppendDiagonalWalls(cAppendWallLocator *self, void *, int32_t roofId, int32_t direction,
                                               int32_t count, const LayerVertex *start);
    static void __fastcall ValidAppendStraightWalls(cAppendValidWallLocator *self, void *, int32_t roofId,
                                                    int32_t direction, int32_t count, const LayerVertex *start);
    static void __fastcall ValidAppendDiagonalWalls(cAppendValidWallLocator *self, void *, int32_t roofId,
                                                    int32_t direction, int32_t count, const LayerVertex *start);
};

} // namespace nTSRoofModule
