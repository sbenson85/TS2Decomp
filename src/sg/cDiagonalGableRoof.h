#pragma once

#include "sg/SceneRoof.h"
#include "sg/SnowRoofFaces.h"
#include "world/cBaseDiagonalRoof.h"

namespace nTSSG {

class DiagonalRoofGeometry {
public:
    template <class Roof> explicit DiagonalRoofGeometry(Roof &roof) : scene(roof), type(roof) {}
    cBaseSGRoof &scene;
    nTSWorld::cBaseDiagonalRoof &type;

    // Slot 14 of the diagonal gable and tall gable (0x3db5e0, the body both vtables share): the top's triangles. The
    // plain gable's slot 14 (cGableRoof.cpp) on the diagonal grid: a cell's corners are the diamond's origin plus column
    // and row steps of the step matrix (0x100fde0), the counts come from the inline roof object, the cover test is
    // IsRoofPointCovered (0x3ed460) and the open test 0x3f21b0.
    __declspec(noinline) void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                          uint32_t normalIndex);
    // Slot 19 of the diagonal gable, tall gable and pagoda gable (0x3ee5a0): slots 8 and 7, the mesh built (BuildMesh),
    // then the plain gable's tail (AttachGableSubsets, sg/cGableRoof.h).
    __declspec(noinline) void Rebuild();

    // Lane 261117b, row LT3j2 (src/sg/DiagonalRoofMesh.cpp).
    // 0x3ea450: the gable's mesh: the grid's positions at three offsets under the base elevation (slot 10), the eight
    // normals (the slopes' four by the along-y byte, the sides' four), the edge positions (slot 11), then four groups
    // (the top and under side by slot 14, the two edge rings by slot 13).
    __declspec(noinline) void BuildMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
    // 0x3ea750: the gable snow's mesh: the grid's positions at one offset, the top's faces in the first group.
    __declspec(noinline) void BuildSnowMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
    // 0x3ec6a0 (a slot of the half gable classes): RoofHalfHipEdges (0x7ffc60) with the inline roof object's counts and
    // its rise bytes (+0x42, +0x43).
    __declspec(noinline) uint8_t HalfHipEdges(uint32_t i, uint32_t j);
    // Slot 19 of the half gable (0x3ee830), hipped (0x3eec30) and half hipped (0x3eeac0) classes: slots 8 and 7, the
    // class's mesh builder (0x3ea7c0, 0x3eadb0, 0x3eaa90), AttachGableSubsets.
    __declspec(noinline) void RebuildHalfGable();
    __declspec(noinline) void RebuildHipped();
    __declspec(noinline) void RebuildHalfHipped();
    // Slot 19 of the gable snow (0x3ee710): slots 8 and 7, BuildSnowMesh, the one snow subset attached.
    __declspec(noinline) void RebuildGableSnow();

    // Lane 261117d (src/sg/DiagonalRoofMesh.cpp). The class mesh builders: BuildMesh's three position rings, then
    // their own normals and face calls.
    // 0x3ea7c0: the half gable's: two slope normals picked by the along-y and rise bytes (+0x41, +0x42, +0x43), the
    // sides' four; the under side by slot 14 with normal 1, the edge rings by slot 12 (the square grid's) with normal 2.
    __declspec(noinline) void BuildHalfGableMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
    // 0x3eaa90: the half hipped's: twelve normals (the slopes' eight, the sides' four); the under side by slot 14 with
    // normal 4, the edge rings by slot 12 with normal 8.
    __declspec(noinline) void BuildHalfHippedMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
    // 0x3eadb0: the hipped's: as the half hipped's but for the under slopes' normals; the edge rings by slot 13.
    __declspec(noinline) void BuildHippedMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
    // Lane 261117d, row LT3j4 (src/sg/DiagonalRoofTopFaces.cpp).
    // Slot 14 of the half gable (0x3dc700): AddTopFaces with the half gable's four triangle classes (0x412ae0, 0x412cf0,
    // 0x412f00, 0x413110) and the side word as handed in (one slope, no halves).
    __declspec(noinline) void AddHalfGableTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                   uint32_t normalIndex);

    // 0x3dcfe0: the half gable's top faces with the half hipped triangles (the roof's rise bytes handed on), the open
    // test 0x3f14f0 and each built triangle's side word RoofNormalSlopeIndex(its normal) + normalIndex.
    __declspec(noinline) void AddHalfHippedTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                    uint32_t normalIndex);
    // 0x3dd950: the same with the hipped triangles (no rise bytes); one middle sums in another order.
    __declspec(noinline) void AddHippedTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                uint32_t normalIndex);

    // shared_vf_3dbee0 (2066 B): slot 14 of cDiagonalGableRoofSnow, cDiagonalHippedRoofSnow,
    // cDiagonalHalfGableRoofSnow, cDiagonalHalfHippedRoofSnow and cDiagonalTallGableRoofSnow. The snow layer's cells
    // run two past the roof's grid on every side (columns and rows -2 .. count, the four corner blocks skipped), each
    // clamped into the grid for its corners and split as the diagonal gable's. A cell off the grid (SnowGridSide not
    // 0) keeps one edge, c00 to c10 (to c01 on sides 1 and 3), whose midpoint both its triangles test. A triangle is
    // built (the snow triangles 0x413260 / 0x4132a0 rising, 0x4132e0 / 0x413320 falling) when its middle is not
    // covered (IsRoofPointCovered, 0x3ed460) and no lower roof id shares its corners (0x3ecaf0) or edge (0x3ec7a0).
    __declspec(noinline) void AddSnowTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                              uint32_t normalIndex);
    // 0x3e07b0 (2050 B): slot 14 of cDiagonalPagodaHippedRoofSnow, the same with IsHalfPagodaPointCovered (0x3eda60)
    // for the cover test.
    __declspec(noinline) void AddPagodaHippedSnowTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                                          uint32_t positionBase, uint32_t normalIndex);

    // Slot 14 of cDiagonalPagodaGableRoof (0x3de290): the diagonal gable's cells and side halves (+0x41 along y), the
    // pagoda cover test (0x3ed7e0) for every middle, the gable heights' slot-3 normals (0x414870 for the rising split's
    // first triangle, 0x414890 for the other three).
    __declspec(noinline) void AddPagodaGableTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                     uint32_t normalIndex);
    // Slot 14 of cDiagonalPagodaHalfGableRoof (0x3deed0): one side word, the half gable triangles, the rising split's
    // middles tested by IsHalfPagodaPointCovered (0x3eda60), the falling split's by IsRoofPointCovered (0x3ed460), the half gable
    // heights' slot-3 normals (the falling split's from their own corners).
    __declspec(noinline) void AddPagodaHalfGableTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                                         uint32_t positionBase, uint32_t normalIndex);
    // Slot 14 of cDiagonalPagodaHippedRoof (0x3dfb30, lane 261117i): no slot 18; the hip heights (0x7f65b0) in the
    // local vector give both the open sides and the slot-3 normals; IsHalfPagodaPointCovered on both splits; the
    // square open test 0x3f14f0; each built triangle's side word RoofNormalSlopeIndex(its normal) + normalIndex; the
    // hipped triangles.
    __declspec(noinline) void AddPagodaHippedTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase,
                                                      uint32_t normalIndex);
};

template <class Scene, class Type>
class cDiagonalSceneRoof : public cSceneRoof<Scene, Type> {
public:
    using cSceneRoof<Scene, Type>::cSceneRoof;
    float GridHeight(uint32_t column, uint32_t row) override { return this->VertexHeight(column, row); }
};

template <class Type>
class cDiagonalGridSnowRoof : public cDiagonalSceneRoof<cGridSnowRoof, Type> {
public:
    using cDiagonalSceneRoof<cGridSnowRoof, Type>::cDiagonalSceneRoof;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddSnowTopFaces(mesh, positionBase, normalIndex);
    }
    void BuildSnowMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh) override
    {
        DiagonalRoofGeometry(*this).BuildSnowMesh(mesh);
    }
};

class cDiagonalGableRoof : public cDiagonalSceneRoof<cBaseSGRoof, nTSWorld::cDiagonalGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0244;
    __declspec(noinline) cDiagonalGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                            const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4300; 14: 0x3db5e0; 19: 0x3ee5a0; 23: 0x3ec380. */
    ~cDiagonalGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddTopFaces(mesh, positionBase, normalIndex);
    }
    void Rebuild() override { DiagonalRoofGeometry(*this).Rebuild(); }
};

class cDiagonalGableRoofSnow : public cDiagonalSceneRoof<cBaseSGRoofSnow, nTSWorld::cDiagonalGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0174;
    __declspec(noinline) cDiagonalGableRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4330; 14: 0x3dbee0; 19: 0x3ee710; 23: 0x3ec380. */
    ~cDiagonalGableRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddSnowTopFaces(mesh, positionBase, normalIndex);
    }
    void Rebuild() override { DiagonalRoofGeometry(*this).RebuildGableSnow(); }
};

class cDiagonalHalfGableRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cDiagonalHalfGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0ca8;
    __declspec(noinline) cDiagonalHalfGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4360; 14: 0x3dc700; 19: 0x3ee830. */
    ~cDiagonalHalfGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddHalfGableTopFaces(mesh, positionBase, normalIndex);
    }
    void Rebuild() override { DiagonalRoofGeometry(*this).RebuildHalfGable(); }
};

class cDiagonalHalfGableRoofSnow : public cDiagonalGridSnowRoof<nTSWorld::cDiagonalHalfGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0bd4;
    __declspec(noinline) cDiagonalHalfGableRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                    const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4390; 14: 0x3dbee0; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3ea750. */
    ~cDiagonalHalfGableRoofSnow() override;
};

class cDiagonalHalfHippedRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cDiagonalHalfHippedRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0e4c;
    __declspec(noinline) cDiagonalHalfHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                 const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d43c0; 14: 0x3dcfe0; 15: 0x3ec6a0; 19: 0x3eeac0. */
    ~cDiagonalHalfHippedRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddHalfHippedTopFaces(mesh, positionBase, normalIndex);
    }
    void Rebuild() override { DiagonalRoofGeometry(*this).RebuildHalfHipped(); }
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override
    {
        return DiagonalRoofGeometry(*this).HalfHipEdges(column, row);
    }
};

class cDiagonalHalfHippedRoofSnow : public cDiagonalGridSnowRoof<nTSWorld::cDiagonalHalfHippedRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0d78;
    __declspec(noinline) cDiagonalHalfHippedRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                     const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d43f0; 14: 0x3dbee0; 15: 0x3ec6a0; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3ea750. */
    ~cDiagonalHalfHippedRoofSnow() override;
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override
    {
        return DiagonalRoofGeometry(*this).HalfHipEdges(column, row);
    }
};

class cDiagonalHippedRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cDiagonalHippedRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0648;
    __declspec(noinline) cDiagonalHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                             const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4420; 14: 0x3dd950; 15: 0x3ec6e0; 19: 0x3eec30. */
    ~cDiagonalHippedRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddHippedTopFaces(mesh, positionBase, normalIndex);
    }
    void Rebuild() override { DiagonalRoofGeometry(*this).RebuildHipped(); }
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override { return GridHipEdgesOf(*this, column, row); }
};

class cDiagonalHippedRoofSnow : public cDiagonalGridSnowRoof<nTSWorld::cDiagonalHippedRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0574;
    __declspec(noinline) cDiagonalHippedRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                 const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4450; 14: 0x3dbee0; 15: 0x3ec6e0; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3ea750. */
    ~cDiagonalHippedRoofSnow() override;
    uint8_t GridHipEdges(uint32_t column, uint32_t row) override { return GridHipEdgesOf(*this, column, row); }
};

class cDiagonalTallGableRoof : public cDiagonalSceneRoof<cBaseSGRoof, nTSWorld::cDiagonalTallGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc1180;
    __declspec(noinline) cDiagonalTallGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4540; 14: 0x3db5e0; 19: 0x3ee5a0; 23: 0x3ec380. */
    ~cDiagonalTallGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddTopFaces(mesh, positionBase, normalIndex);
    }
    void Rebuild() override { DiagonalRoofGeometry(*this).Rebuild(); }
};

class cDiagonalTallGableRoofSnow : public cDiagonalSceneRoof<cBaseSGRoofSnow, nTSWorld::cDiagonalTallGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc10b0;
    __declspec(noinline) cDiagonalTallGableRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                    const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4570; 14: 0x3dbee0; 19: 0x3ee710; 23: 0x3ec380. */
    ~cDiagonalTallGableRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddSnowTopFaces(mesh, positionBase, normalIndex);
    }
    void Rebuild() override { DiagonalRoofGeometry(*this).RebuildGableSnow(); }
};

class cDiagonalPagodaGableRoof : public cDiagonalGableRoof {
public:
    static constexpr uint32_t kVTable = 0xdc1d64;
    __declspec(noinline) cDiagonalPagodaGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                  const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4480; 14: 0x3de290; 19: 0x3ee5a0; 23: 0x3ec380. */
    ~cDiagonalPagodaGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddPagodaGableTopFaces(mesh, positionBase, normalIndex);
    }
};

class cDiagonalPagodaHalfGableRoof : public cDiagonalHalfGableRoof {
public:
    static constexpr uint32_t kVTable = 0xdc1e34;
    __declspec(noinline) cDiagonalPagodaHalfGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                      const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d44b0; 14: 0x3deed0; 19: 0x3ee830. */
    ~cDiagonalPagodaHalfGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddPagodaHalfGableTopFaces(mesh, positionBase, normalIndex);
    }
};

class cDiagonalPagodaHippedRoof : public cDiagonalHippedRoof {
public:
    static constexpr uint32_t kVTable = 0xdc1bc0;
    __declspec(noinline) cDiagonalPagodaHippedRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                   const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d44e0; 14: 0x3dfb30; 15: 0x3ec6e0; 19: 0x3eec30. */
    ~cDiagonalPagodaHippedRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddPagodaHippedTopFaces(mesh, positionBase, normalIndex);
    }
};

class cDiagonalPagodaHippedRoofSnow : public cDiagonalHippedRoofSnow {
public:
    static constexpr uint32_t kVTable = 0xdc1c90;
    __declspec(noinline) cDiagonalPagodaHippedRoofSnow(uint32_t id, const nTSWorld::tRoofCorner &first,
                                                       const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4510; 14: 0x3e07b0; 15: 0x3ec6e0; 19: 0x3ee9a0; 23: 0x3ec380; 24: 0x3ea750. */
    ~cDiagonalPagodaHippedRoofSnow() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override
    {
        DiagonalRoofGeometry(*this).AddPagodaHippedSnowTopFaces(mesh, positionBase, normalIndex);
    }
};

} // namespace nTSSG
