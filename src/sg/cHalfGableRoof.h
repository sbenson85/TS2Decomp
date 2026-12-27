#pragma once

#include "sg/cGableRoof.h"

namespace nTSSG {

class cHalfGableRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cHalfGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc08ac;
    __declspec(noinline) cHalfGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                        const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4650; 14: 0x3e1f50; 19: 0x3ef570. */
    ~cHalfGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    void Rebuild() override;
    __declspec(noinline) void BuildMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
};

class cPagodaHalfGableRoof : public cHalfGableRoof {
public:
    static constexpr uint32_t kVTable = 0xdc1a2c;
    __declspec(noinline) cPagodaHalfGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                              const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d47d0; 14: 0x3e6ce0; 19: 0x3ef570. */
    ~cPagodaHalfGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
};

} // namespace nTSSG
