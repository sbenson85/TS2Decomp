#pragma once

#include "compgeom/CompGeom.h"
#include "sg/SceneRoof.h"
#include "rz/cRZString.h"
#include "gz/cRZAutoRefCount.h"

namespace nGZSceneGraph {
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
}

namespace nTSSG {
class cIMergedGeometryNode;

class cGableRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdbffdc;
    __declspec(noinline) cGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first, const nTSWorld::tRoofCorner &second,
                                  uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d45e0; 14: 0x3e0fc0; 19: 0x3ef2e0; 23: 0x3ec380; 24: 0x3eb0d0. */
    ~cGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    void Rebuild() override;
    float GridHeight(uint32_t column, uint32_t row) override { return VertexHeight(column, row); }
    virtual __declspec(noinline) void BuildMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
};

class cTallGableRoof : public cSceneRoof<cBaseSGRoof, nTSWorld::cTallGableRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc0f1c;
    __declspec(noinline) cTallGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                        const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4850; 14: 0x3e0fc0; 19: 0x3efe80; 23: 0x3ec380. */
    ~cTallGableRoof() override;
    __declspec(noinline) void BuildMesh(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
    void Rebuild() override;
    float GridHeight(uint32_t column, uint32_t row) override { return VertexHeight(column, row); }
};

class cGlassGableRoof : public cGableRoof {
public:
    static constexpr uint32_t kVTable = 0xdc0314;
    static constexpr uint32_t kSize = 0x98;

    // 0x3d1cb0: constructs cGableRoof(id, first, second, 0, 4) (ignoring hasEaves), clears glass members, and reads the
    // world roof's style (+0x2c) to pick the greenhouse texture suffix ("Metal" for 0x18, "White" for 0x19, else "Green").
    __declspec(noinline) cGlassGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                         const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    ~cGlassGableRoof() noexcept override;
    // slot 19, 0x3ef450: parts cleared, a new glass object (class 0x65245517) from the director, its geometry built by
    // BuildGlassMesh (0x3d4890), handed to the level's node through the service 0x20df51 and given its draw flags.
    __declspec(noinline) void Rebuild() override;
    // slot 21, 0x3f13b0: the glass object removed from the level's node (slot 46).
    __declspec(noinline) void DetachShape() override;

    // 0x3d4890: places the greenhouse roof slope and gable-end pieces, flushing merged batches past 64 pieces.
    __declspec(noinline) void BuildGlassMesh();
    // 0x3f0290: creates a new batch shape (0xfc6eb1f7) and merged geometry node (0xafd79c10), attaches them to mGlass.
    __declspec(noinline) void BeginGlassBatch();
    // 0x3d59d0: loads and places one greenhouse piece (0..8) at `pos`, rotated by `angle` around Z, into mGlassMerger.
    __declspec(noinline) bool AddGlassPiece(uint32_t pieceIndex, nGZCompGeom::Vec3 pos, float angle);
    // 0x3d9ce0: rebuilds the merged node, builds the collision mesh on batch 1, binds subset materials/groups, clears batch.
    __declspec(noinline) void FinishGlassBatch();
    // 0x3ebfb0: builds the 6-vertex, 6-triangle gable prism collision bound and attaches it to `geomNode`.
    __declspec(noinline) void BuildCollisionMesh(nGZSceneGraph::cIGeometryNode *geomNode);

    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mGlass; // +0x64: the glass object (iid 0xa516cd10), counted
    cRZAutoRefCount<nGZSceneGraph::cIShape> mGlassShape;   // +0x68: current batch shape (iid 0x3c6eb1f0), counted
    cRZAutoRefCount<cIMergedGeometryNode> mGlassMerger;    // +0x6c: current batch merger (iid 0x8fd79c0b), counted
    uint32_t mMergeBatchCount;                             // +0x70: cleared by Rebuild, incremented by BeginGlassBatch
    uint32_t mMergedPieceCount;                            // +0x74: cleared by ctor/BeginGlassBatch, incremented by AddGlassPiece
    cRZString mName;                                       // +0x78: style suffix ("Green", "Metal", "White")
};

} // namespace nTSSG
