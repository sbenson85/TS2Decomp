#pragma once

#include "sg/SceneRoof.h"
#include "sg/SnowRoofFaces.h"
#include "world/cPlainRoofTypes.h"

namespace nTSSG {

// The centre the round roofs' mesh writers take by value (12 bytes on the stack): the footprint's middle and the ground
// under it.
struct RoundSnowCentre {
    float x, y, z;
};
static_assert(sizeof(RoundSnowCentre) == 12, "passed as three words");

template <class Type>
class cSquareSnowRoof : public cSceneRoof<cGridSnowRoof, Type> {
public:
    using cSceneRoof<cGridSnowRoof, Type>::cSceneRoof;
    float GridHeight(uint32_t column, uint32_t row) override { return this->VertexHeight(column, row); }
    void BuildSnowMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh) override
    {
        this->BuildSnowMeshAfterCounts(mesh, this->mBaseElevation);
    }
};

template <class Type>
class cGableSnowRoof : public cSquareSnowRoof<Type> {
public:
    using cSquareSnowRoof<Type>::cSquareSnowRoof;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        this->AddGableSnowFaces(*this, mesh, positionBase, normalIndex);
    }
    void BuildSnowMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh) override
    {
        this->BuildGableSnowMesh(mesh, this->mBaseElevation);
    }
};

template <class Type>
class cRoundSnowRoof : public cSceneRoof<cBaseSGRoofSnow, Type> {
public:
    using cSceneRoof<cBaseSGRoofSnow, Type>::cSceneRoof;
    /* Round snow uses 0x16a930 for both the position and edge passes. */
    void AddGridPositions(nGZSceneGraph::cIIndexedMeshBuilder *, float, float, float) override {}
    void AddEdgeFaces(nGZSceneGraph::cIIndexedMeshBuilder *, uint32_t, uint32_t, uint32_t) override {}
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *, uint32_t, uint32_t) override {}
    float HeightAt(float, float) override { return 0.0f; }
    const std::vector<float> *GetHeights() override { return nullptr; }
};

class cGableRoofSnow : public cGableSnowRoof<nTSWorld::cGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc00a8;
    __declspec(noinline) cGableRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                        const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4600; 14: 0x3e1810; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb3d0. */
    ~cGableRoofSnow() override;
};

class cHalfGableRoofSnow : public cSquareSnowRoof<nTSWorld::cHalfGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0974;
    __declspec(noinline) cHalfGableRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                            const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4670; 14: 0x3e2740; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb6e0. */
    ~cHalfGableRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
};

class cHippedRoofSnow : public cSquareSnowRoof<nTSWorld::cHippedRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc04a8;
    __declspec(noinline) cHippedRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                         const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d46f0; 14: 0x3e4490; 15: 0x3ec6e0; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb6e0. */
    ~cHippedRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override { return GridHipEdgesOf(*this, column, row); }
};

class cOctogonalRoofSnow : public cRoundSnowRoof<nTSWorld::cOctogonalRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc1570;
    __declspec(noinline) cOctogonalRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                            const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4770; 14: 0x377e0; 19: 0x3efc50. */
    ~cOctogonalRoofSnow() override;
    void Rebuild() override;
    __declspec(noinline) void WriteOctagonSnowMesh(float rise, float spanLess,
                                                   nGZSceneGraph::cIIndexedMeshBuilder *mesh, RoundSnowCentre centre);
};

class cConicalRoofSnow : public cRoundSnowRoof<nTSWorld::cConicalRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc1318;
    __declspec(noinline) cConicalRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                          const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d42e0; 14: 0x377e0; 19: 0x3ee320. */
    ~cConicalRoofSnow() override;
    void Rebuild() override;
    __declspec(noinline) void WriteConeSnowMesh(float r, float rise, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                                RoundSnowCentre centre, uint32_t count);
};

class cDomeRoofSnow : public cRoundSnowRoof<nTSWorld::cDomeRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc13e0;
    __declspec(noinline) cDomeRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                       const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d45c0; 14: 0x377e0; 19: 0x3ef070. */
    ~cDomeRoofSnow() override;
    void Rebuild() override;
    __declspec(noinline) void WriteDomeSnowMesh(float r, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                                RoundSnowCentre centre, uint32_t count);
};

class cHalfHippedRoofSnow : public cSquareSnowRoof<nTSWorld::cHalfHippedRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0b08;
    __declspec(noinline) cHalfHippedRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                             const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d46b0; 14: 0x3e35a0; 15: 0x3ec710; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb6e0. */
    ~cHalfHippedRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override { return HalfHipEdgesOf(*this, column, row); }
};

class cMansardRoofSnow : public cSquareSnowRoof<nTSWorld::cMansardRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc07e0;
    __declspec(noinline) cMansardRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                          const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4730; 14: 0x3e5380; 15: 0x3ec770; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb6e0. */
    ~cMansardRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override { return MansardHipEdgesOf(*this, column, row); }
};

class cTallGableRoofSnow : public cGableSnowRoof<nTSWorld::cTallGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0fe4;
    __declspec(noinline) cTallGableRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                            const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4870; 14: 0x3e1810; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb3d0. */
    ~cTallGableRoofSnow() override;
};

class cPagodaGableRoofSnow : public cGableRoofSnow {
public:
    static constexpr uint32_t kVTable = 0xdc1960;
    __declspec(noinline) cPagodaGableRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                              const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d47b0; 14: 0x3e65b0; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb3d0. */
    ~cPagodaGableRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
};

class cPagodaHalfGableRoofSnow : public cHalfGableRoofSnow {
public:
    static constexpr uint32_t kVTable = 0xdc1af4;
    __declspec(noinline) cPagodaHalfGableRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                  const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d47f0; 14: 0x3e65b0; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb6e0. */
    ~cPagodaHalfGableRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
};

class cPagodaHippedRoofSnow : public cHippedRoofSnow {
public:
    static constexpr uint32_t kVTable = 0xdc17c8;
    __declspec(noinline) cPagodaHippedRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                               const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4830; 14: 0x3e8370; 15: 0x3ec6e0; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3eb6e0. */
    ~cPagodaHippedRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
};

} // namespace nTSSG
