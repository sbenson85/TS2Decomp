#pragma once
// nTSSG::cFloor (vtable 0xdb2ab0, 0x94 bytes): one level of a lot's floors. It owns the scene nodes of that level (the
// floor surface, the slab edges, the ceiling under it and the pool water canvas), keeps the set of material groups the
// tiles fall into, and (above and below the ground level) the shadow overlays drawn on the floor.

#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "world/cWorldDB.h" // WorldTile

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

class cITSOverlayManager;

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace nTSSG {

class cILightMapManager;
class cIOverlayNode;
struct FloorTileMask;

// nTSSG::cIFloor (interface id 0x1aa2b685). The slot names are ours.
class cIFloor : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1aa2b685;

    virtual void Init(int32_t width, int32_t height, int32_t level) = 0; // 3
    virtual void Shutdown() = 0;                                         // 4
    // 5: one side of a tile given a material; the other side keeps what the world database has for it.
    virtual void SetTileSide(bool floorSide, const char *material, const nTSWorld::WorldTile *tile, uint16_t rotation,
                             bool pool) = 0;
    // 6: both sides of a tile.
    virtual void SetTile(const char *floorMaterial, const char *ceilingMaterial, uint16_t floorRotation,
                         uint16_t ceilingRotation, const nTSWorld::WorldTile *tile, bool pool) = 0;
    virtual void SetFloor(const char *material, const nTSWorld::WorldTile *tile, uint16_t rotation, bool pool) = 0;   // 7
    virtual void SetCeiling(const char *material, const nTSWorld::WorldTile *tile, uint16_t rotation, bool pool) = 0; // 8
    virtual void RemoveTile(const nTSWorld::WorldTile *tile) = 0;            // 9
    virtual void SetCornerHeight(int32_t x, int32_t y, float height) = 0;    // 10
    // 11: when deferred, the thickness is turned on at the next Update (whatever `thick` says).
    virtual void SetThickness(bool thick, bool deferred) = 0;
    virtual void ShowCeiling(bool show) = 0;                                 // 12
    virtual void ShowWaterCanvas(bool show) = 0;                             // 13
    virtual void SetWaterCanvasMaterial(const char *name) = 0;               // 14
    virtual void SetWaterCanvasScale(float scale) = 0;                       // 15
    virtual void SetWaterCanvasOffset(float x, float y) = 0;                 // 16
    virtual void Update() = 0;                                               // 17
    virtual void ShowReflection(bool show) = 0;                              // 18
    virtual void MarkTilesChanged(const std::vector<FloorTileMask> *tiles) = 0; // 19
    virtual int32_t GetLevel() = 0;                                          // 20
    virtual nGZSceneGraph::cICompositionTreeNode *GetNode() = 0;             // 21
    virtual int32_t GetWidth() = 0;                                          // 22
    virtual int32_t GetHeight() = 0;                                         // 23
    virtual nGZSceneGraph::cICompositionTreeNode *GetReflectionCamera() = 0; // 24
    virtual cITSOverlayManager *GetOverlayManager() = 0;                     // 25
};

// A group of tiles drawn with one pair of shape subsets: everything the subset names and their materials depend on.
struct FloorTileGroup {
    cRZString floorMaterial;
    cRZString ceilingMaterial;
    uint32_t floorRoom;
    uint32_t ceilingRoom;
    uint32_t sectorX; // the tile / 8
    uint32_t sectorY;
    int32_t floorLight; // the light map pages
    int32_t ceilingLight;
    bool pool;
    bool stage;
    bool cutout; // a curved pool cuts into the tile
    bool noCeiling;
};
static_assert(sizeof(FloorTileGroup) == 0x5c, "FloorTileGroup size");

// 0x291810 (`ret 8`): the groups' strict weak order.
struct FloorTileGroupLess {
    bool operator()(const FloorTileGroup &a, const FloorTileGroup &b) const;
};

class cFloor : public cIFloor {
public:
    static constexpr uint32_t kClassId = 0xbaa2b693;

    cFloor();          // 0x291380
    virtual ~cFloor(); // 0x291540 (deleting: slot 26, 0x291960)

    bool QueryInterface(uint32_t iid, void **out) override; // 0x292850
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override
    {
        const uint32_t count = --mRefCount;
        if (count == 0) delete this;
        return count;
    }

    void Init(int32_t width, int32_t height, int32_t level) override; // 0x291a60
    void Shutdown() override;                                         // 0x293e30
    void SetTileSide(bool floorSide, const char *material, const nTSWorld::WorldTile *tile, uint16_t rotation,
                     bool pool) override; // 0x293c70
    void SetTile(const char *floorMaterial, const char *ceilingMaterial, uint16_t floorRotation,
                 uint16_t ceilingRotation, const nTSWorld::WorldTile *tile, bool pool) override; // 0x293650
    void SetFloor(const char *material, const nTSWorld::WorldTile *tile, uint16_t rotation, bool pool) override;   // 0x293e10
    void SetCeiling(const char *material, const nTSWorld::WorldTile *tile, uint16_t rotation, bool pool) override; // 0x293df0
    void RemoveTile(const nTSWorld::WorldTile *tile) override;         // 0x2928b0
    void SetCornerHeight(int32_t x, int32_t y, float height) override; // 0x292aa0
    void SetThickness(bool thick, bool deferred) override;             // 0x292be0
    void ShowCeiling(bool show) override;                              // 0x292b80
    void ShowWaterCanvas(bool show) override;                          // 0x292e10
    void SetWaterCanvasMaterial(const char *name) override;            // 0x2929f0
    void SetWaterCanvasScale(float scale) override;                    // 0x292db0
    void SetWaterCanvasOffset(float x, float y) override;              // 0x292ca0
    void Update() override;                                            // 0x292610
    void ShowReflection(bool show) override;                           // 0x292dc0
    void MarkTilesChanged(const std::vector<FloorTileMask> *tiles) override; // 0x2922f0
    int32_t GetLevel() override { return mLevel; }
    nGZSceneGraph::cICompositionTreeNode *GetNode() override { return mRootNode.Get(); }
    int32_t GetWidth() override { return mWidth; }
    int32_t GetHeight() override { return mHeight; }
    nGZSceneGraph::cICompositionTreeNode *GetReflectionCamera() override { return mReflectionCamera.Get(); }
    cITSOverlayManager *GetOverlayManager() override { return mOverlayManager.Get(); }

private:
    friend struct cFloorAdapters;
    friend struct cFloorPeek;
    using TileGroups = std::set<FloorTileGroup, FloorTileGroupLess>;

    void ApplyTileGroups(); // 0x292e60: the pending groups' materials and render groups set on their shape subsets

    uint32_t mRefCount = 0;
    int32_t mLevel = 0;
    int32_t mWidth; // +0x0c, +0x10: set by Init only
    int32_t mHeight;
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mRootNode;
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mFloorNode;
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mThicknessNode;
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mWaterCanvasNode;
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mCeilingNode;
    cRZAutoRefCount<nGZSceneGraph::cIShape> mFloorShape;
    cRZAutoRefCount<nGZSceneGraph::cIShape> mThicknessShape;
    cRZAutoRefCount<nGZSceneGraph::cIShape> mCeilingShape;
    // The three geometry nodes, held by their cIGeometryNode faces (interface id 0x5ba38381).
    cRZAutoRefCount<cIGZUnknown> mFloorGeometry;
    cRZAutoRefCount<cIGZUnknown> mThicknessGeometry;
    cRZAutoRefCount<cIGZUnknown> mCeilingGeometry;
    TileGroups mTileGroups;    // every group a tile has been put in
    TileGroups mPendingGroups; // the ones Update has still to apply
    cRZString mWaterCanvasMaterial;
    bool mDirty = false;
    bool mTilesMarked = false;
    bool mThicknessPending = false;
    int32_t mAlphaScaleIndex = -1; // the water canvas material's two animated attributes
    int32_t mAlphaOffsetIndex = -1;
    float mWaterCanvasScale = 8.0f;
    cRZAutoRefCount<cILightMapManager> mLightMaps;
    // UNKNOWN: zeroed by the constructor; ShowReflection (0x292dc0) acts only while it is non-zero; no writer found
    // among cFloor's functions.
    uint32_t mUnidentified84 = 0;
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mReflectionCamera;
    cRZAutoRefCount<cITSOverlayManager> mOverlayManager;
    cRZAutoRefCount<cIOverlayNode> mOverlayNode;
};
static_assert(sizeof(cFloor) == 0x94, "cFloor size");

// 0x2919f0: a new floor (the class factory the DLL's COM director registers).
cFloor *__cdecl CreateFloor();
// 0x291a50: cFloor's class id.
uint32_t __cdecl FloorClassId();
// 0x2923b0: the material for a floor or ceiling surface: `name` bound to a light map page (and, below ground, the pool
// caustics pass; with a curved pool, the cutout). Made from `name`'s definition the first time. -1 without a name.
int32_t __cdecl FloorSurfaceMaterial(const char *name, int32_t lightPage, bool belowGround, bool cutout);
// 0x2925e0: the material name of the catalog's floor pattern called *name (or of the default pattern); null without one.
const char *__cdecl FloorPatternMaterial(const char *const *name);

// The original entry points, for the hook table.
struct cFloorAdapters {
    static cFloor * __fastcall Construct(cFloor *self, void *);
    static void __fastcall Destruct(cFloor *self, void *);
    static void __fastcall ApplyTileGroups(cFloor *self, void *);
    // 0x291810: __thiscall on the (empty) comparator.
    static bool __fastcall Less(const FloorTileGroupLess *self, void *, const FloorTileGroup &a, const FloorTileGroup &b);
};

} // namespace nTSSG
