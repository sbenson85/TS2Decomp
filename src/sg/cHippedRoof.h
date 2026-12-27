#pragma once
// The scene graph's plain hipped, half hipped, mansard and pagoda hipped roofs (lane 261212p, row WL-RF2a of
// docs/subsystems/world-lot.md). Their vtables have 24 slots (no BuildMesh slot, no GridHeight override): the mesh is
// written by a direct call from slot 19. Slot 14 is in src/sg/cGableRoof.cpp beside the gable family's.
#include "sg/SceneRoof.h"
#include "world/cPlainRoofTypes.h"

namespace nTSSG {

// 0x3f01f0: the mansard's top-face normal index for a face normal: 0 for a face falling towards -y, 1 towards -x, 2
// towards +y, 3 towards +x, else 4 (the flat top). Tests in that order against +-0.1.
uint32_t MansardNormalSlopeIndex(const float *normal);

class cHippedRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cHippedRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc03e0;
    // type 5 the hipped roof, 0x10 the pagoda hipped roof (its own heights in the roof type).
    __declspec(noinline) cHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                     const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d46d0; 14: 0x3e3c20; 15: 0x3ec6e0; 19: 0x3ef6e0. */
    ~cHippedRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override { return GridHipEdgesOf(*this, column, row); }
    void Rebuild() override;
    __declspec(noinline) void BuildMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
};

class cHalfHippedRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cHalfHippedRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0a40;
    __declspec(noinline) cHalfHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                         const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4690; 14: 0x3e2cf0; 15: 0x3ec710; 19: 0x3ef6e0. */
    ~cHalfHippedRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override { return HalfHipEdgesOf(*this, column, row); }
    // Slot 19 is the hipped roof's body (0x3ef6e0, one for the three) and so is its mesh writer (0x3eb770).
    void Rebuild() override;
    __declspec(noinline) void BuildMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
};

class cMansardRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cMansardRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0718;
    __declspec(noinline) cMansardRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                      const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4710; 14: 0x3e4b00; 15: 0x3ec770; 19: 0x3ef850. */
    ~cMansardRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override { return MansardHipEdgesOf(*this, column, row); }
    void Rebuild() override;
    __declspec(noinline) void BuildMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
};

class cPagodaHippedRoof : public cHippedRoof {
public:
    static constexpr uint32_t kVTable = 0xdc1700;
    __declspec(noinline) cPagodaHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                           const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4810; 14: 0x3e7800; 15: 0x3ec6e0; 19: 0x3ef6e0. */
    ~cPagodaHippedRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
};

} // namespace nTSSG
