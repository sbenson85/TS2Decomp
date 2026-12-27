// nTSSG::cTerrain's water subsets (lane 261209l): the water builder's dry test, the base name of the lot subsets, the
// assignment of a lot triangle to its room's subset, and the order of the gene set that records them.
#include "sg/cTerrain.h"

#include "sg/SGLocalString.h"
#include "sg/cLightingManager.h" // SkySampleKey
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <cstring>

namespace nTSSG {

namespace {

// The quadrant mask of each of a tile's four triangles, as nTSWorld::WorldTile's mask byte.
constexpr uint8_t kQuadrantOfTriangle[4] = {1, 2, 4, 8};

} // namespace

// 0x294b90: the names byte by byte as unsigned, then the keys as unsigned numbers.
bool __stdcall TerrainGene::Less(const TerrainGene *a, const TerrainGene *b)
{
    const int order = std::strcmp(a->mName.ToChar(), b->mName.ToChar());
    if (order != 0) return order < 0;
    return static_cast<uint32_t>(a->mWeight) < static_cast<uint32_t>(b->mWeight);
}

// 0x295d30
bool cTerrain::IsTriangleDry(cWaterGeometryBuilder::TriangleCoord coord) { return mWater->IsTriangleDry(coord); }

// 0x298710
void cTerrain::GetLotSubsetBaseName(cRZString *out) const { out->mString.assign("waterOnTerrain", 14); }

// 0x297ad0
void cTerrain::AssignLotSubset(const cWaterGeometryBuilder::TriangleCoord *coord, const char *base)
{
    const cTerrainGeometryData::TriangleCoord triangle{coord->x, coord->y, coord->k};
    if (coord->x < mLotMinX || coord->y < mLotMinY || mLotMaxX < coord->x || mLotMaxY < coord->y) return;
    if (mGeometry->IsMarked(&triangle)) return;

    worldmath::TileQuadrant quadrant{static_cast<int32_t>(coord->x), static_cast<int32_t>(coord->y), 0,
                                     kQuadrantOfTriangle[coord->k]};
    float centre[3];
    worldmath::QuadrantCentre(centre, &quadrant);
    // ORIGINAL-BUG: the world database's partitions are not checked for null (0x297ad0)
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(mWorld->GetPartitions());
    const int32_t key = SkySampleKey(static_cast<uint16_t>(partitions->GetRoomAtPosition(centre, 0, false)));

    SGLocalString name;
    name.value.Sprintf("%s_%d_%d_%d", base, key, coord->x >> 3, coord->y >> 3);
    mWater->SetTriangleSubset(coord, name.Text());

    TerrainGene gene;
    gene.mName.mString = name.value.mString;
    gene.mBase.mString.assign(base);
    gene.mWeight = key;
    mLayerSubsets[kWaterLayer].insert(gene);
}

} // namespace nTSSG
