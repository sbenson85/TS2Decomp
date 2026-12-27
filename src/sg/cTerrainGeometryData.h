#pragma once
// nTSSG::cTerrainGeometryData (lane 261207i, world-lot row WL-4a): the terrain's vertex grid, shared by cTerrain, the
// terrain geometry nodes (sg/cTerrainGeometryNode.h) and the water builder (sg/cWaterGeometryBuilder.h). It keeps the
// grid's positions, normals and texture coordinates, which draw group ("subset") each triangle belongs to, the
// terrain's collision mesh and the cliff paint, and answers height queries.
//
// The grid is the water builder's: W x H tiles, each a centre vertex and four triangles (k 0..3) fanning around it;
// vertex (x, y) is index s*x + 2y with s = 2H + 2, the centre of tile (x, y) is s*x + 2y + 1, and triangle k of tile
// (x, y) is number (H*x + y)*4 + k.
//
//   class cTerrainGeometryData : public cRZUnknown, public cITSEffectMap, public cITerrainData
//
//   +0x00 cRZUnknown (0xdbe45c), +0x08 cITSEffectMap (0xdbe478), +0x0c cITerrainData (0xdbe49c); size 0x1e8.
//
// Subsets come in three kinds: kind 0 gives each triangle at most one subset (the base ground), kind 1 any number (the
// layers on top), and nothing here fills kind 2.
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "rz/GameAllocator.h"
#include "rz/cRZRandom.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "sg/SGLocalString.h"
#include "sg/cBoundingVolumeBuilder.h"   // cBoundingVolumeNameLess: the subset names' case-blind order
#include "sg/cTerrainOverlayGeometry.h"  // cITerrainData
#include "ts/cTSOverlayManager.h"        // cITSEffectMap

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

TS2_OWNED_STATIC(float, 100cee0)[3]; // {0, 0, 1} in the image: the flat grid's normal

namespace nGZCompGeom {
class TriangleSet;
}

namespace nTSSG {

// C4324: RandomBlock's alignment, intended.
#pragma warning(push)
#pragma warning(disable : 4324)
class cTerrainGeometryData : public cRZUnknown, public cITSEffectMap, public cITerrainData {
public:
    using Vec3 = nGZCompGeom::Vec3;
    struct Vec2 {
        float x, y;
    };
    struct Vertex {
        Vec3 position;
        Vec3 normal;
        Vec2 texCoord;
    };
    struct Rect {
        int32_t xmin, ymin, xmax, ymax;
    };
    // A triangle: tile (x, y), quarter k (0..3).
    struct TriangleCoord {
        uint32_t x, y, k;
    };

    static constexpr int32_t kBaseKind = 0;
    static constexpr int32_t kLayerKind = 1;
    static constexpr int32_t kKinds = 3;
    static constexpr uint16_t kNoSubset = 0xffff;

    // The bits of mTriangleFlags.
    static constexpr uint8_t kCliffPainted = 1;
    static constexpr uint8_t kCliffCheck = 2; // a corner moved since the last UpdateCliffs
    static constexpr uint8_t kMarked = 4;     // set by 0x3b35e0, cleared by 0x3b5580; cTerrain's 0x297ad0 leaves a marked triangle alone

    // A draw group: its name, its triangles (numbers, in the order added), and the vertex and index lists a geometry
    // node builds for it. Counted (deleting destructor 0x3b2630; destructor 0x3b22c0).
    class cSubset : public rz::cRZRefCount {
    public:
        cSubset() = default;
        ~cSubset() override = default;

        SGLocalString mName;              // +0x08
        std::vector<uint32_t> mTriangles; // +0x28
        std::vector<uint16_t> mIndices;   // +0x34: three per triangle, into mVertices
        std::vector<uint32_t> mVertices;  // +0x40: the grid vertices the subset uses
    };

    // +0x78: a generator the class never draws from (seeded from the clock by the constructor) and 12 bytes nothing
    // touches; 8-aligned in the original's layout.
    struct alignas(8) RandomBlock {
        cRZRandom mRandom;
        uint32_t mUnidentified84[3]; // +0x84 (object): left as it is by 0x3b2000; no function of the class reads it
    };

    cTerrainGeometryData();           // 0x3b2000
    ~cTerrainGeometryData() override; // 0x3b2400 (deleting 0x3b2650)

    bool QueryInterface(uint32_t riid, void **out) override; // 0x3b4330
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // ---- cITSEffectMap (+8) ----
    void GetBounds(float *minX, float *minY, float *maxX, float *maxY) override; // 0x3b3140 eax-ignored: leftover out pointer
    bool Contains(float x, float y) override;                                    // 0x3b4000
    float GetHeight(float x, float y) override;                                  // 0x3b34a0
    fx::Vector3 *GetNormal(fx::Vector3 *normal, float x, float y) override;      // 0x3b3d40
    float GetScale() override { return 0.0f; }                                   // shared_vf_3b58e0

    // ---- cITerrainData (+0xc) ----
    void GetGrid(const float **vertices, const float **normals, const float **texcoords, int32_t *columnStride,
                 int32_t *rowStride) override;                                      // 0x3b33e0 eax-ignored: leftover out pointer
    void GetCellsBound(const int32_t *cells, nGZCompGeom::BoundBox *bound) override; // 0x3b3290
    void GetBound(nGZCompGeom::BoundBox *bound) override;                            // 0x3b33c0 eax-ignored: leftover out pointer

    // ---- what cTerrain, the nodes and the water builder call ----
    void Setup(cIGZUnknown *terrain, uint32_t width, uint32_t height);      // 0x3b3850
    void Clear();                                                           // 0x3b4e70
    bool SetVertexHeight(uint32_t x, uint32_t y, float z);                  // 0x3b5080
    float GetVertexHeight(int32_t index);                                   // 0x3b58c0
    void GetVertex(uint32_t index, Vertex *out);                            // 0x3b3420
    void GetPosition(uint32_t index, Vec3 *out);                            // 0x3b3470
    uint32_t GetWidth();                                                    // 0x3b3fe0
    uint32_t GetHeightInTiles();                                            // 0x3b3ff0
    void UpdateCliffs();                                                    // 0x3b40c0
    void UpdateCollision();                                                 // 0x3b5710
    void SetCollisionEnabled(bool enabled);                                 // 0x3b53d0
    void ClearSubsetsChanged(int32_t kind);                                 // 0x3b3cf0 eax-ignored: no caller reads it
    void MarkTriangle(const TriangleCoord *coord);                          // 0x3b35e0
    void UnmarkTriangle(const TriangleCoord *coord);                        // 0x3b5580
    bool IsMarked(const TriangleCoord *coord) const { return (mTriangleFlags[TriangleNumber(*coord)] & kMarked) != 0; } // read inline by cTerrain 0x297ad0
    uint16_t GetBaseSubset(const TriangleCoord *coord);                     // 0x3b31d0
    void GetLayerSubsets(const TriangleCoord *coord, std::vector<uint16_t> *out); // 0x3b3200
    void SetBaseSubsetByName(const TriangleCoord *coord, const char *name); // 0x3b5030
    void SetLayerSubsetsByNames(const TriangleCoord *coord, const std::vector<cRZString> *names); // 0x3b53e0
    void ClearTriangleSubsets(const TriangleCoord *coord);                  // 0x3b4da0

    // ---- helpers ----
    static nGZCompGeom::TriangleSet *TriangleSetOf(nGZCompGeom::cITriangleSetShape *shape); // the mesh's triangles
    static void GrowRect(Rect *rect, int32_t x, int32_t y);                 // 0x3b2680 (cdecl)
    uint16_t FindOrAddSubset(int32_t kind, const char *name);               // 0x3b55f0
    void AddSubset(int32_t kind, const char *name);                         // 0x3b26b0
    void SetBaseSubset(uint16_t subset, const TriangleCoord *coord);        // 0x3b2970
    void AddLayerSubset(uint16_t subset, const TriangleCoord *coord);       // 0x3b29c0
    void RemoveBaseSubset(uint16_t subset, const TriangleCoord *coord);     // 0x3b4c30
    void RemoveLayerSubset(uint16_t subset, const TriangleCoord *coord);    // 0x3b4c80
    void AddTriangleToSubset(cSubset *subset, const TriangleCoord *coord);  // 0x3b2a20
    void RemoveTriangleFromSubset(cSubset *subset, uint32_t triangle);      // 0x3b4d60
    void InitVertex(uint32_t index, const Vec3 *position);                  // 0x3b37e0
    void FillCornerTables();                                                // 0x3b2fa0
    void BuildCollision();                                                  // 0x3b3610
    void ResetCollision();                                                  // 0x3b3110
    void SetVertexZ(uint32_t index, float z);                               // 0x3b5360
    void UpdateCentreHeight(uint32_t x, uint32_t y);                        // 0x3b2a80
    void ComputeTriangleNormal(const TriangleCoord *coord);                 // 0x3b2b00
    void ComputeCentreNormal(uint32_t x, uint32_t y);                       // 0x3b4900
    void ComputeGridNormal(uint32_t x, uint32_t y);                         // 0x3b4a00
    int32_t CornerIndex(const TriangleCoord *coord, int32_t corner);        // 0x3b3d00
    int32_t CentreIndex(int32_t x, int32_t y);                              // 0x3b2cc0
    bool CliffPlane(const TriangleCoord *coord, float *plane);              // 0x3b2ce0
    void RepaintRect(const Rect *tiles);                                    // 0x3b57c0
    uint32_t TriangleNumber(const TriangleCoord &coord) const { return (mHeight * coord.x + coord.y) * 4 + coord.k; }

    std::vector<Vec3> mPositions;                 // +0x10
    std::vector<Vec3> mNormals;                   // +0x1c
    std::vector<Vec2> mTexCoords;                 // +0x28
    std::vector<cSubset *> mSubsets[kKinds];      // +0x34 counted
    std::map<std::string, uint32_t, nGZSceneGraph::cBoundingVolumeNameLess> mSubsetIndex[kKinds]; // +0x58
    uint8_t mSubsetsChanged[kKinds] = {};         // +0x70
    RandomBlock mRandom;                          // +0x78
    std::vector<uint16_t> mTriangleSubset;        // +0x90: each triangle's base subset
    std::unordered_multimap<uint32_t, uint32_t> mLayerSubsets; // +0x9c: triangle -> layer subset
    int32_t mCornerTable[12] = {};                // +0xbc: triangle k's corners c at [k*3 + c], tile-relative
    float mCornerX[12] = {};                      // +0xec: the same corners' tile coordinates
    float mCornerY[12] = {};                      // +0x11c
    std::vector<Vec3> mTriangleNormals;           // +0x14c
    std::vector<uint8_t> mTriangleFlags;          // +0x158
    std::set<uint32_t, std::less<uint32_t>, GZServiceAllocator<uint32_t>> mChangedTriangles; // +0x164: to refit
    uint8_t mRebuildCollision = 0;                // +0x16c
    uint8_t mCollisionEnabled = 1;                // +0x16d
    uint8_t mCliffsDirty = 0;                     // +0x16e
    Rect mDirtyRect = {};                         // +0x170: the vertices moved since the last UpdateCliffs
    uint8_t mSkipPaint = 0;                       // +0x180: the next UpdateCliffs only records (after Setup)
    uint32_t mWidth = 0;                          // +0x184 tiles
    uint32_t mHeight = 0;                         // +0x188 tiles
    float mScale = 0.0f;                          // +0x18c: world units per tile
    int32_t mStride = 0;                          // +0x190: 2H + 2, the vertices of one grid column
    Rect mBounds = {};                            // +0x194: {0, 0, W - 1, H - 1}
    Rect mVertexRect = {};                        // +0x1a4: {0, 0, W, H}
    uint32_t mPaintSubdivisions = 0;              // +0x1b4: paint texels per tile edge
    uint32_t mPaintHalf = 0;                      // +0x1b8: half of that
    nGZCompGeom::cITriangleSetShape *mShape = nullptr; // +0x1bc counted: the collision mesh
    cIGZUnknown *mService = nullptr;              // +0x1c0 counted: the placement service
    cIGZUnknown *mPainter = nullptr;              // +0x1c4 counted: its terrain painter
    cIGZUnknown *mTerrain = nullptr;              // +0x1c8 counted: the cTerrain
    nGZCompGeom::BoundBox mBound = {};            // +0x1cc
};
#pragma warning(pop)

} // namespace nTSSG
