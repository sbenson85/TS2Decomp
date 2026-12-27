#pragma once
// nTSSG::cNHoodTerrain (class 0x0bcc8149; lanes 261212s & 261212u, world-lot WL-NTc/WL-NTd): the neighbourhood's
// rendered terrain mesh, water, reflection viewer, lot terrain meshes, lot outlines/highlights, and terrain overlays.
//
// Five-vtable standalone shape (docs/standalone-shape.md):
//   +0x00  rz::cRZUnknown       (vtable 0xdb2fa4, 6 slots; mRefCount at +0x04)
//   +0x08  nTSSG::cINHoodTerrain (vtable 0xdb2fc0, 21 slots; IID 0x8bcc813e)
//   +0x0c  cIGZMessageTarget2   (vtable 0xdb3018, 4 slots; IID 0x452294aa)
//   +0x10  cITSEffectMap        (vtable 0xdb302c, 8 slots; IID 0x2c2a7106)
//   +0x14  nTSSG::cITerrainData (vtable 0xdb3050, 6 slots)
//
// Size 0x20c (factory 0x2a00c0 allocates 0x20c; deleting destructor 0x29bb00 deletes 0x20c).
// Only the COM director factory (0x2a00c0) is hooked; the constructor (0x29a5f0), destructors, all 5 vtables' slots,
// all owned helpers, cSubset (0xdb2f8c), and cNHoodTerrainPaintAlphaTextureUpdateStrategy (0xdb306c) are reached
// through our vtables and marked in_effect: "callers" (trapped behind Hooks.nTSSG_cNHoodTerrain_Create=1).
#include "compgeom/CompGeom.h" // BoundBox, Vec3
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "rz/nGZLog.h"                       // HashChars
#include "sg/cNHoodTerrainGeometryBuilder.h" // cNHoodTerrainSubset, cNHoodTerrainGeometryBuilder
#include "sg/cShape.h"                       // ShapeMaterialHandle
#include "sg/cTerrainOverlayGeometry.h"      // cITerrainData
#include "sg/cTextureManager.h"              // cTextureHandle
#include "sg/cTextureUpdateStrategy.h"       // cTextureUpdateStrategy
#include "ts/cTSOverlayManager.h"            // cITSEffectMap

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

class cIGZString;
class cITSNHoodTerrain;

namespace nGZSceneGraph {
class cICompactorBuilder;
class cICompositionTreeNode;
class cIGeometryNode;
class cIIndexedMeshBuilder;
class cIShapeRefNode;
class cIViewerRefNodeRecursive;
} // namespace nGZSceneGraph

namespace nTSSG {

class cIOverlayNode;

// A tile or vertex rectangle (minX, minY, maxX, maxY; both corners included).
struct NHoodTerrainRect {
    int32_t minX;
    int32_t minY;
    int32_t maxX;
    int32_t maxY;
};

// A triangle coordinate on the neighbourhood grid: tile (x, y) and triangle index (0 or 1).
struct NHoodTriangleCoord {
    uint32_t x;
    uint32_t y;
    uint32_t triangle;
};

// Paint material entry in cNHoodTerrain::mPaintMaterials (+0x138; 0x44 bytes, destroyed by 0x29ba50).
struct NHoodPaintMaterialEntry {
    cRZString mMaterialName;                       // +0x00 ("NPaint<type>" or "NPaint<type>-<variant>")
    cRZString mAlphaTextureName;                   // +0x20 ("Alpha_N_<type>")
    nGZSceneGraph::ShapeMaterialHandle mMaterial;  // +0x40
};
static_assert(sizeof(NHoodPaintMaterialEntry) == 0x44, "NHoodPaintMaterialEntry layout");

// Outline highlight material set in cNHoodTerrain::mOutlineMaterials (+0x1e8; 0x38 bytes, destroyed by 0x29b9e0).
struct NHoodOutlineMaterialSet {
    cRZString mBaseName;                                          // +0x00
    std::vector<cRZString> mMaterialNames;                        // +0x20 (12 entries: subset0..subset11)
    std::vector<nGZSceneGraph::ShapeMaterialHandle> mMaterials;   // +0x2c (12 entries)
};
static_assert(sizeof(NHoodOutlineMaterialSet) == 0x38, "NHoodOutlineMaterialSet layout");

// Hash/equal for cNHoodTerrain::mSubsetNames (+0xa8): HashChars over cRZString::mString (node size 0x2c).
struct NHoodSubsetNameHash {
    size_t operator()(const cRZString &key) const noexcept { return nGZLog::HashChars(key.mString.c_str()); }
};
struct NHoodSubsetNameEqual {
    bool operator()(const cRZString &a, const cRZString &b) const noexcept { return a.mString == b.mString; }
};

class cNHoodTerrain;

// nTSSG::cNHoodTerrainPaintAlphaTextureUpdateStrategy (vtable 0xdb306c, 0x28 bytes): procedural alpha texture update
// strategy for one neighbourhood terrain paint type ("Alpha_N_<type>"). Constructed by CreatePaintTextureForType
// (0x29dc70), dirtied by GrowDirty (0x2a2ba0), updated via Update (0x2a3620), detached via ReleaseRefs (0x2a2ea0).
class cNHoodTerrainPaintAlphaTextureUpdateStrategy : public nRZSceneGraph::cTextureUpdateStrategy {
public:
    static constexpr size_t kSize = 0x28;

    cNHoodTerrainPaintAlphaTextureUpdateStrategy(uint8_t typeId, cITSNHoodTerrain *terrain,
                                                 cNHoodTerrain *owner); // 0x29ac70
    ~cNHoodTerrainPaintAlphaTextureUpdateStrategy() noexcept override;  // deleting dtor 0x29bb60

    void Update(nGZGraphic4::cILockableSurface *surface, uint32_t face, bool first) override; // 4 (0x2a3620)

    void GrowDirty(const NHoodTerrainRect *rect); // 0x2a2ba0
    void ReleaseRefs();                           // 0x2a2ea0: breaks ref cycle on Shutdown

    uint8_t mTypeId = 0;                          // +0x08
    cRZAutoRefCount<cIGZUnknown> mOwner;          // +0x0c (cNHoodTerrain's +0 cRZUnknown face)
    cRZAutoRefCount<cITSNHoodTerrain> mTerrain;   // +0x10
    NHoodTerrainRect mDirtyRect{};                // +0x14
    bool mDirty = false;                          // +0x24
    bool mClear = true;                           // +0x25
};
using NHoodPaintStrategyBase = cNHoodTerrainPaintAlphaTextureUpdateStrategy;

// nTSSG::cINHoodTerrain (interface id 0x8bcc813e, vtable 0xdb2fc0 at +8 of cNHoodTerrain).
class cINHoodTerrain : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8bcc813e;

    virtual bool Init() = 0;                                                                   // 3 (0x2a0880)
    virtual bool Shutdown() = 0;                                                               // 4 (0x2a2c50)
    virtual void Load() = 0;                                                                   // 5 (0x2a1df0)
    virtual void UpdateHeights() = 0;                                                          // 6 (0x2a23e0)
    virtual void GetGridSize(uint32_t *width, uint32_t *height) = 0;                           // 7 (0x2a0640) eax-ignored: writes *width and *height
    virtual void GetPoint(uint32_t x, uint32_t y, nGZCompGeom::Vec3 *out) = 0;                 // 8 (0x2a0410)
    virtual void GetNormal(uint32_t x, uint32_t y, nGZCompGeom::Vec3 *out) = 0;                // 9 (0x2a0330)
    virtual void SetVertexHeight(uint32_t x, uint32_t y, float height) = 0;                    // 10 (0x2a2b70)
    virtual uint32_t AddLotTerrain(const NHoodTerrainRect *rect, float heightOffset,
                                   const cIGZString *materialName, uint32_t lotId) = 0;        // 11 (0x29bd30)
    virtual void RemoveLotTerrain(uint32_t lotKey) = 0;                                        // 12 (0x2a2a60)
    virtual bool BuildLotOutline(const NHoodTerrainRect *rect, float heightOffset, uint8_t rotation,
                                 const cIGZString *materialName,
                                 nGZSceneGraph::cIShapeRefNode **outNode) = 0;                 // 13 (0x29f940)
    virtual bool BuildLotHighlight(const NHoodTerrainRect *rect, float heightOffset,
                                   const cIGZString *materialName,
                                   nGZSceneGraph::cIShapeRefNode **outNode) = 0;               // 14 (0x29e780)
    virtual void HideTriangle(const NHoodTriangleCoord *coord) = 0;                            // 15 (0x2a0790)
    virtual void ShowTriangle(const NHoodTriangleCoord *coord) = 0;                            // 16 (0x2a2c00)
    virtual void Update() = 0;                                                                 // 17 (0x2a1d50)
    virtual void SetWaterVisible(bool visible) = 0;                                            // 18 (0x2a0020)
    virtual void SetReflectionEnabled(bool enabled) = 0;                                       // 19 (0x29ff60)
    virtual void GetRectTerrainMaterials(const NHoodTerrainRect *rect,
                                         std::vector<cRZString> *outMaterials) = 0;            // 20 (0x2a01a0)
};

class cNHoodTerrain : public rz::cRZUnknown,
                      public cINHoodTerrain,
                      public cIGZMessageTarget2,
                      public cITSEffectMap,
                      public cITerrainData {
public:
    static constexpr size_t kSize = 0x20c;
    static constexpr uint32_t kLevelCount = 4;

    using cSubset = cNHoodTerrainSubset;
    using Vec3 = nGZSceneGraph::cGeometryVector<3>;
    using Vec2 = nGZSceneGraph::cGeometryVector<2>;

    cNHoodTerrain();                     // 0x29a5f0
    ~cNHoodTerrain() noexcept override;  // 0x29b400 (deleting 0x29bb00)
    cNHoodTerrain(const cNHoodTerrain &) = delete;
    cNHoodTerrain &operator=(const cNHoodTerrain &) = delete;

    // 0x2a00c0 (__cdecl): COM director factory (returns the cINHoodTerrain face at +8, uncounted).
    static cINHoodTerrain *__cdecl Create();

    // ---- cRZUnknown (+0) & all 5 faces' IUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override;     // 0x2a1ef0 (+8/+12/+16/+20 thunks)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }  // folded shared_vf_148fb0
    uint32_t Release() override { return cRZUnknown::Release(); } // cRZUnknown::Release

    // ---- cINHoodTerrain (+8) ----
    bool Init() override;                                                                   // 3 (0x2a0880)
    bool Shutdown() override;                                                               // 4 (0x2a2c50)
    void Load() override;                                                                   // 5 (0x2a1df0)
    void UpdateHeights() override;                                                          // 6 (0x2a23e0)
    void GetGridSize(uint32_t *width, uint32_t *height) override;                           // 7 (0x2a0640) eax-ignored: leftover out pointer
    void GetPoint(uint32_t x, uint32_t y, nGZCompGeom::Vec3 *out) override;                 // 8 (0x2a0410) eax-ignored: leftover out pointer
    void GetNormal(uint32_t x, uint32_t y, nGZCompGeom::Vec3 *out) override;                // 9 (0x2a0330) eax-ignored: leftover out pointer
    void SetVertexHeight(uint32_t x, uint32_t y, float height) override;                    // 10 (0x2a2b70)
    uint32_t AddLotTerrain(const NHoodTerrainRect *rect, float heightOffset,
                           const cIGZString *materialName, uint32_t lotId) override;        // 11 (0x29bd30)
    void RemoveLotTerrain(uint32_t lotKey) override;                                        // 12 (0x2a2a60)
    bool BuildLotOutline(const NHoodTerrainRect *rect, float heightOffset, uint8_t rotation,
                         const cIGZString *materialName,
                         nGZSceneGraph::cIShapeRefNode **outNode) override;                 // 13 (0x29f940)
    bool BuildLotHighlight(const NHoodTerrainRect *rect, float heightOffset,
                           const cIGZString *materialName,
                           nGZSceneGraph::cIShapeRefNode **outNode) override;               // 14 (0x29e780)
    void HideTriangle(const NHoodTriangleCoord *coord) override;                            // 15 (0x2a0790)
    void ShowTriangle(const NHoodTriangleCoord *coord) override;                            // 16 (0x2a2c00)
    void Update() override;                                                                 // 17 (0x2a1d50)
    void SetWaterVisible(bool visible) override;                                            // 18 (0x2a0020)
    void SetReflectionEnabled(bool enabled) override;                                       // 19 (0x29ff60)
    void GetRectTerrainMaterials(const NHoodTerrainRect *rect,
                                 std::vector<cRZString> *outMaterials) override;            // 20 (0x2a01a0)

    // ---- cIGZMessageTarget2 (+12) ----
    bool DoMessage(void *message) override; // 3 (0x29fda0)

    // ---- cITSEffectMap (+16) ----
    void GetBounds(float *minX, float *minY, float *maxX, float *maxY) override; // 3 (0x2a0130) eax-ignored: leftover out pointer
    bool Contains(float x, float y) override;                                    // 4 (0x2a1d80)
    float GetHeight(float x, float y) override;                                  // 5 (0x2a0660)
    fx::Vector3 *GetNormal(fx::Vector3 *normal, float x, float y) override;      // 6 (0x2a1ac0)
    float GetScale() override { return mWaterLevel; }                            // 7 (shared_vf_2a3870, 4 B)

    // ---- cITerrainData (+20) ----
    void GetGrid(const float **vertices, const float **normals, const float **texcoords, int32_t *columnStride,
                 int32_t *rowStride) override;                                       // 3 (0x2a0560) eax-ignored: leftover out pointer
    void GetCellsBound(const int32_t *cells, nGZCompGeom::BoundBox *bound) override; // 4 (0x2a0440) eax-ignored: leftover out pointer
    void GetBound(nGZCompGeom::BoundBox *bound) override;                            // 5 (0x2a0540) eax-ignored: leftover out pointer

    // ---- owned helpers (WL-NTc & WL-NTd) ----
    static void __cdecl LoadRenderTunables();                                       // 0x2a1f70
    static void __stdcall RemoveTriangleFromSubset(cSubset *subset, uint32_t triIdx); // 0x2a29f0
    void ClearLotTerrainNodes();                                                    // 0x2a2930
    void TearDownScene();                                                           // 0x2a2ed0
    void HandleTerrainTypeChanged();                                                // 0x29ff40
    void RebuildTriangleSubsets();                                                  // 0x2a2320
    void CreateReflectionNode(nGZSceneGraph::cIShapeRefNode *waterNode);            // 0x29d600
    void UpdateWaterMaterial();                                                     // 0x29fc50
    void RebuildDirtyLevels();                                                      // 0x2a3460
    bool BuildScene();                                                              // 0x29c020
    void CreateBuilders();                                                          // 0x29ed20

    // ---- mesh, paint, subset, water, skirt, and outline builders (src/sg/cNHoodTerrainBuild.cpp) ----
    void InitVariantGrid();                                                                                // 0x2a1300
    void SetupGrid(uint32_t width, uint32_t height);                                                       // 0x2a13c0
    void BuildPaintMaterials();                                                                            // 0x2a08b0
    void RebuildNormals(const NHoodTerrainRect *rect);                                                     // 0x2a35b0
    void GetPaintAlphaTextureName(uint8_t typeId, cRZString *outName);                                     // 0x2a0390
    void CreatePaintTextureForType(uint8_t typeId);                                                        // 0x29dc70
    void UpdatePaintTextureForType(uint8_t typeId, const NHoodTerrainRect *rect);                          // 0x2a3290
    void UpdatePaintTextures(const NHoodTerrainRect *rect);                                                // 0x2a31a0
    void CreateSubset(const cRZString *subsetName, const cRZString *materialName);                         // 0x29bc10
    uint16_t FindOrCreateSubset(const cRZString *subsetName, const cRZString *materialName);               // 0x2a3120
    void ClassifyTriangleWater(const NHoodTriangleCoord *coord, bool *outAllUnder, bool *outAllAbove);     // 0x2a05a0
    void AddTriangleToSubset(cSubset *subset, const NHoodTriangleCoord *coord);                            // 0x29c770
    void ExpandRect(NHoodTerrainRect *rect, int32_t margin);                                               // 0x2a0060
    void AssignTriangleBaseSubset(const NHoodTriangleCoord *coord);                                        // 0x29c2f0
    void AssignTrianglePaintSubsets(const NHoodTriangleCoord *coord);                                      // 0x29c360
    void AssignAllSubsets();                                                                               // 0x2a17f0
    void RebuildLevel(int32_t level);                                                                      // 0x2a3340
    bool BuildWaterNode(nGZSceneGraph::cIShapeRefNode *node);                                              // 0x29d750
    bool BuildSkirtNode(nGZSceneGraph::cIShapeRefNode *node);                                              // 0x29d200
    void BuildOutlinePoint(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t x, uint32_t y,
                           float heightOffset, uint8_t rotation);                                          // 0x29cf20
    void BuildOutlineLine(nGZSceneGraph::cIIndexedMeshBuilder *mesh, const NHoodTerrainRect *rect,
                          float heightOffset, uint8_t rotation);                                           // 0x29c8d0
    void BuildOutlineRect(nGZSceneGraph::cIIndexedMeshBuilder *mesh, const NHoodTerrainRect *rect,
                          float heightOffset, uint8_t rotation);                                           // 0x29cbd0
    void AppendHighlightQuad(uint32_t x, uint32_t y, float heightOffset, uint32_t *vertexCount,
                             nGZSceneGraph::cIIndexedMeshBuilder *mesh);                                   // 0x29c170
    int32_t FindOrCreateOutlineMaterialSet(const cRZString *baseName);                                     // 0x2a2430

    // ---- members (layout verified by static_asserts in cNHoodTerrain.cpp) ----
    bool mInitialized = false;                                       // +0x18
    float mCellSize = 0.0f;                                          // +0x1c
    float mWaterLevel = 0.0f;                                        // +0x20
    uint32_t mVertexWidth = 0;                                       // +0x24
    uint32_t mVertexHeight = 0;                                      // +0x28
    uint32_t mTileWidth = 0;                                         // +0x2c
    uint32_t mTileHeight = 0;                                        // +0x30
    uint32_t mRowTriangleStride = 0;                                 // +0x34: mTileWidth * 2
    uint32_t mChunkWidth = 0;                                        // +0x38: (mTileWidth >> 3) + 1
    uint32_t mChunkHeight = 0;                                       // +0x3c: (mTileHeight >> 3) + 1
    uint32_t mLevelSubsetCount = 0;                                  // +0x40: mChunkWidth * mChunkHeight
    uint32_t mTriVertexOffsets[2][3] = {};                           // +0x44: triangle 0/1 vertex offsets in a cell
    uint32_t mPaintTextureWidth = 0;                                 // +0x5c: next pow2 of mTileWidth
    uint32_t mPaintTextureHeight = 0;                                // +0x60: next pow2 of mTileHeight
    bool mSceneInFrame = false;                                      // +0x64
    bool mDirty = false;                                             // +0x65
    bool mWaterVisible = true;                                       // +0x66 (ctor stores 0x10000 at +0x64)
    bool mReflectionEnabled = false;                                 // +0x67
    bool mRegisteredReflectionListener = false;                      // +0x68
    MessageIdSet mMessageIds;                                        // +0x6c
    cRZAutoRefCount<cITSNHoodTerrain> mTerrain;                      // +0x74
    std::vector<Vec3> mPositions;                                    // +0x78
    std::vector<Vec3> mNormals;                                      // +0x84
    std::vector<Vec2> mTexCoords;                                    // +0x90
    std::vector<cSubset *> mSubsets;                                 // +0x9c (owned counted cRZRefCount pointers)
    std::unordered_map<cRZString, uint32_t, NHoodSubsetNameHash, NHoodSubsetNameEqual> mSubsetNames; // +0xa8 (node size 0x2c)
    std::vector<uint16_t> mLevelSubsets[3];                          // +0xc8: levels 0..2 subset indices
    std::unordered_map<int32_t, uint16_t> mSubsetMap;                // +0xec: level 3 subset map (node size 0x10)
    std::vector<std::vector<uint16_t>> mTriangleSubsets;             // +0x10c: extra paint subsets per triangle
    std::vector<uint8_t> mTriangleFlags;                             // +0x118: bit 0 = hidden/cutout
    std::vector<uint8_t> mVariantGrid;                               // +0x124: per-cell texture variant index
    uint32_t mVariantGridWidth = 0;                                  // +0x130
    uint32_t mVariantGridHeight = 0;                                 // +0x134
    std::unordered_map<uint32_t, NHoodPaintMaterialEntry> mPaintMaterials; // +0x138 (node size 0x50)
    std::vector<cNHoodTerrainPaintAlphaTextureUpdateStrategy *> mPaintStrategies; // +0x158 (counted pointers)
    std::vector<nGZSceneGraph::cTextureHandle> mPaintTextures;       // +0x164
    nGZSceneGraph::ShapeMaterialHandle mWaterMaterial;               // +0x170
    cRZAutoRefCount<cNHoodTerrainGeometryBuilder> mBuilders[kLevelCount]; // +0x174 (virtual-base release)
    cRZAutoRefCount<nGZSceneGraph::cICompactorBuilder> mCompactor;   // +0x184 (virtual-base release)
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mTerrainNode; // +0x188
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mLevelShapeRefNodes[kLevelCount]; // +0x18c
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mLightingNode;    // +0x19c
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mLightingImposterNode; // +0x1a0
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mLevelGeometryNodes[kLevelCount]; // +0x1a4
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mWaterNode;       // +0x1b4
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mWaterShapeRefNode; // +0x1b8
    cRZAutoRefCount<nGZSceneGraph::cIViewerRefNodeRecursive> mReflectionNode; // +0x1bc
    std::unordered_map<uint32_t, cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode>> mLotTerrainNodes; // +0x1c0
    cRZAutoRefCount<cIOverlayNode> mOverlayNodes[2];                 // +0x1e0
    std::vector<NHoodOutlineMaterialSet> mOutlineMaterials;          // +0x1e8
    nGZCompGeom::BoundBox mBound = {};                               // +0x1f4
};

// Owned statics (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(uint8_t, 10d8e20);  // NHoodTerrain render tunables loaded flag
TS2_OWNED_STATIC(uint32_t, ffa400);  // TextureVariantGridSize (default 4)

} // namespace nTSSG
