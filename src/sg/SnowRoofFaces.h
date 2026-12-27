#pragma once
// The scene graph's snow roofs' grid positions (lane 261117l, scenegraph row LT3g): nTSSG::cBaseSGRoofSnow's slots 9
// and 10, the snow layer's counterparts of cBaseSGRoof's AddGridPositions / AddDiagonalGridPositions. The snow grid
// runs two vertices past the roof's grid on every side (columns and rows -2 .. count + 1, each clamped into the grid
// for its height), fading to 0 over the two outer rings; each vertex is lifted by the roof manager's Perlin noise.
// Every square and diagonal snow roof shares both bodies (the round ones only slot 10).
#include "sg/cBaseSGRoof.h"

#include <cstdint>

namespace nTSWorld {
class cBaseRoofType;
}

namespace nTSSG {

class cBaseSGRoofSnow : public cBaseSGRoof {
public:
    static constexpr uint32_t kVTable = 0xdbff78;
    __declspec(noinline) cBaseSGRoofSnow();
    /* Grid slots 9, 10 and 11: 0x3d55d0, 0x3d50d0 and 0x300a0 (no texture coordinates). */
    void AddGridPositions(nGZSceneGraph::cIIndexedMeshBuilder *mesh, float x, float y, float z) override;
    void AddDiagonalGridPositions(const nTSWorld::cBaseRoofType *type, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                  float x, float y, float z) override;
    void AddGridTexCoords(nGZSceneGraph::cIIndexedMeshBuilder *) override {}
};
static_assert(sizeof(cBaseSGRoofSnow) == 0x14);

class __declspec(novtable) cGridSnowRoof : public cBaseSGRoofSnow {
public:
    void Rebuild() override;
    virtual void BuildSnowMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh) = 0;

protected:
    void BuildGableSnowMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh, const float &elevation);
    void BuildSnowMeshAfterCounts(nGZSceneGraph::cIIndexedMeshBuilder *mesh, const float &elevation);
    void AddGableSnowFaces(const nTSWorld::tRoofObject &roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                           uint32_t positionBase, uint32_t normalIndex);
    template <class Step>
    void WalkSnowGrid(const nTSWorld::tRoofObject &roof, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                      uint32_t positionBase, uint32_t normalIndex, Step step);
};

} // namespace nTSSG
