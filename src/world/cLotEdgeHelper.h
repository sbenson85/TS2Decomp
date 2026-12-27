#pragma once
// nTSWorld's lot-edge helper (RVAs 1.18.0.187): the 0x50-byte object the game builds on the stack to fit a lot made from a
// segment (a lot saved as a piece of neighbourhood terrain) to its surroundings. It remembers the world database's bounds,
// level range and level height, the lot's rotation and the strip of terrain along the lot's edge that rotation puts
// first. cWorldTerrain::CreateFromSegment (0x802980) uses its constructor and RotatePaint; cWorldDB::Create (0xd0ef80)
// and Load (0xd0fb30) and slot 12 (0xd0eea0) build one and then run the game's strip builders (0x81ee30, 0x81ea20), which
// are not ours yet and take it by pointer. Its layout is theirs.
//
// Constructor 0x81e800 (515 B), RotatePaint 0x81f670 (1,017 B), destructor 0x801530 (134 B), RVAs 1.18.0.187. Every
// caller of the three is ours (the object lives in its caller's frame), so they are in effect through their callers.
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "ts/c2DArray.h"
#include "world/cWorldDB.h"
#include "world/cWorldTerrain.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSLotInfo;

namespace nTSWorld {

// A terrain vertex the strip builders record (their vector at +0x28, 8-byte entries; same layout as TerrainPoint).
using LotEdgeVertex = TerrainPoint;
static_assert(sizeof(LotEdgeVertex) == 8);

struct cLotEdgeHelper {
    // 0x81e800: the world database counted (null allowed: the original counts only a non-null one); its bounds, level range
    // and level height read through its slots; the lot counted (the neighbourhood's slot 57), and, when there is one, the
    // lot's rotation (its base lot info's slot 10) decides which side of the bounds the strip is walked from. Without a lot,
    // or with a rotation above 3, the strip fields are left as they were (zero here; the original leaves its stack's words).
    cLotEdgeHelper(cIWorldDB *world, int32_t lotId);
    // 0x801530: the vertex list freed, the lot released, then the world database.
    ~cLotEdgeHelper();
    cLotEdgeHelper(const cLotEdgeHelper &) = delete;
    cLotEdgeHelper &operator=(const cLotEdgeHelper &) = delete;

    // 0x81f670: turns the paint array and every layer's weights a quarter turn per rotation step (1, 3 a quarter turn
    // either way, 2 a half turn); a rotation of 0 leaves them alone. Each result is the size of the paint array turned
    // (swapped width and height for 1 and 3); the last row and column of a result, which no source cell reaches, keep the
    // arrays' resize default. The layers are the paint array's size.
    void RotatePaint(c2DArray<tVertPaintInfo> *paint, std::vector<cWorldTerrain::PaintLayer> *layers);

    // 0x81ea20: places the lot-edge objects along the strip (two passes: GUID 0xf32f8109 validated at across - 13 * step,
    // then GUID 0x53351608 every 10 tiles at across - 2 * step with opposite facing).
    void PlaceEdgeObjects();

    // 0x81ee30: shapes the 20-tile beach/water strip along the lot edge, stitches the three outer edges to the
    // neighbourhood terrain when the base lot carries flag 0x100, and updates water on the touched vertices.
    void BuildEdgeTerrain();

    // 0x81fa90: sets the elevation of `tile` (snapping interior vertices to mLevelHeight) and records (x, y) in mVertices.
    void SetVertexHeight(const WorldTile *tile, float height);

    // 0x81fb40 (__cdecl): transforms a lot cell (cellX, cellY) into neighbourhood coordinates using the lot's relative
    // rotation, size, and origin.
    static void __cdecl LotCellToNeighborhood(cITSLotInfo *lot, int32_t cellX, int32_t cellY, int32_t *outXY);

    WorldRef<cIWorldDB> mWorld;                                       // 0x00 (counted)
    int32_t mMinX = 0, mMinY = 0, mMaxX = 0, mMaxY = 0;               // 0x04, 0x08, 0x0c, 0x10: the world's bounds, truncated
    int32_t mMinLevel = 0, mMaxLevel = 0;                             // 0x14, 0x18
    float mLevelHeight = 0.0f;                                        // 0x1c
    uint32_t mRotation = 0;                                           // 0x20: the lot's, 0-3
    WorldRef<cITSLotInfo> mLot;                                       // 0x24 (counted)
    std::vector<LotEdgeVertex, GZServiceAllocator<LotEdgeVertex>> mVertices; // 0x28: filled by 0x81ee30 and 0x81ea20
    // The strip: `mAlongFrom` to `mAlongTo` in steps of `mAlongStep` along the lot's edge, and across it from
    // `mAcrossStart` in steps of `mAcrossStep`; `mAcrossIsX` says the across coordinate is x (else y).
    int32_t mEdge = 0;        // 0x34: the bound the walk's edge lies on (no function of the original reads it)
    int32_t mAcrossStart = 0; // 0x38
    bool mAcrossIsX = false;  // 0x3c
    int32_t mAcrossStep = 0;  // 0x40
    int32_t mAlongFrom = 0;   // 0x44
    int32_t mAlongTo = 0;     // 0x48
    int32_t mAlongStep = 0;   // 0x4c
};
static_assert(sizeof(cLotEdgeHelper) == 0x50);
static_assert(offsetof(cLotEdgeHelper, mLot) == 0x24 && offsetof(cLotEdgeHelper, mVertices) == 0x28 &&
              offsetof(cLotEdgeHelper, mEdge) == 0x34 && offsetof(cLotEdgeHelper, mAcrossIsX) == 0x3c &&
              offsetof(cLotEdgeHelper, mAlongStep) == 0x4c);

} // namespace nTSWorld
