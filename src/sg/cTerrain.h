#pragma once
// nTSSG::cTerrain (class 0x6b3a33c7; lanes 261112n/261112o for the parameter sets, 261209l for the water subsets,
// 261211p WL-Ta for the class): the lot's ground. The scene graph system makes it, Inits it, Loads it at the lot's size
// when the lot's scene is built, rebuilds it all (slot 8), Updates it every frame and Shuts it down with the lot. It
// keeps the world terrain's heights in a geometry data (the two ground layers' triangles) and a water builder (the third
// layer), each layer drawn by a geometry node in a shape under one "Ground" shape-reference node, and takes the world's
// height changes, cutouts and curved pools as messages.
//
//   +0x00 the cITerrain face (27 slots, vtable 0xdb2cc0)   +0x04 the cIGZMessageTarget2 face (vtable 0xdb2d30)
//   +0x08 the count   +0x0c initialised   +0x0d the ground in the scene   +0x0e the layers shown   +0x11 the overlay
//   +0x14 the message ids   +0x1c the world   +0x20 the scene graph system   +0x24 the world's terrain
//   +0x28 the ground node   +0x2c the layers' shapes   +0x38 the overlay's shape   +0x3c the geometry data
//   +0x40 the layers' geometry nodes   +0x4c the water builder   +0x50 the compactor   +0x54 the overlay nodes
//   +0x5c loaded   +0x60 the size in tiles   +0x68 the lot's tile rectangle   +0x78 its vertex rectangle
//   +0x88 the paint grid   +0x98 the layers' subsets   +0xb0 .. +0xd3 the terrain paints   +0xd4, +0xf4 two strings
//
// Standalone shape, as cFloorManager: the factory 0x295800 (its constructor 0x294670 has no other caller) is hooked, so
// every terrain carries our vtables and the rest is in effect through callers (lane 261211s, WL-Tb: the builders, the
// scene, the paints' alpha textures and the subsets' render groups).
//
// The static parameter sets: the water render parameters (sg/cTerrainWater.{h,cpp}) and the cliff tunables
// (sg/cTerrainCliff.{h,cpp}), loaded by Init and unloaded by cTSSGSystem::ReleaseManagers 0x24f4e0; both readers share
// the ini framework in sg/TerrainIniFiles.h.
#include "compgeom/CompGeom.h" // Vec3
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "sg/cTerrainGeometryData.h"
#include "sg/cTerrainPaintAlphaTextureUpdateStrategy.h"
#include "sg/cTextureManager.h" // nGZSceneGraph::cTextureHandle
#include "sg/cWaterGeometryBuilder.h"
#include "world/cWorldDB.h" // cIWorldDB, cIWorldTerrain, WorldTile

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace nGZSceneGraph {
class cICompactorBuilder; // sg/cCompactorBuilder.h
class cIGeometryNode;     // sg/cGeometryNode.h
class cIShape;            // sg/cShape.h
class cIShapeRefNode;     // sg/cShapeRefNode.h
} // namespace nGZSceneGraph

namespace nTSSG {

class cIOverlayNode; // sg/cOverlayNode.h
class cITSSGSystem;  // sg/cTSSGSystem.h

// An element of cTerrain's sets of lot subsets (0x48 bytes): the subset's name, the base name it was made from, and the
// sky sample key it was named for; the set is ordered by name, then key (0x294b90).
struct TerrainGene {
    cRZString mName;       // 0x00
    cRZString mBase;       // 0x20
    int32_t mWeight = 0;   // 0x40: the sky sample key
    uint8_t mFlag = 0;     // 0x44: a cutout's base subset (0x296e60); its render group is "GroundNoCanvas" too (0x2971a0)

    // 0x294b90 (__stdcall, ret 8): the names compared byte by byte (as unsigned), then the keys as unsigned numbers.
    static bool __stdcall Less(const TerrainGene *a, const TerrainGene *b);
    friend bool operator<(const TerrainGene &a, const TerrainGene &b) { return Less(&a, &b); }
};
static_assert(sizeof(TerrainGene) == 0x48, "gene");

// A rectangle of tiles, both corners included (RedrawRegion's and InvalidateRegion's argument, slots 13 and 14).
struct TerrainTileRect {
    int32_t minX, minY;
    int32_t maxX, maxY;
};

// nTSSG::cITerrain (interface id 0x6b40d998). The slot names are ours.
class cITerrain : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6b40d998;

    virtual bool Init() = 0;                                                  // 3 (0x295b30)
    virtual void Shutdown() = 0;                                              // 4 (0x297ed0)
    virtual void Load(int32_t width, int32_t height) = 0;                     // 5 (0x295eb0)
    virtual void Unload() = 0;                                                // 6 (0x2980d0)
    virtual void Update() = 0;                                                // 7 (0x295d60)
    virtual void RebuildAll() = 0;                                            // 8 (0x2962a0)
    virtual void UpdateGeometryHeights() = 0;                                 // 9 (0x2962c0)
    virtual void UpdateWaterHeights() = 0;                                    // 10 (0x2964c0)
    virtual void RebuildTriangleMarks() = 0;                                  // 11 (0x296330)
    virtual void AssignLotSubsets() = 0;                                      // 12 (0x296520)
    virtual void RedrawRegion(const TerrainTileRect *tiles, const nTSWorld::TerrainRect *paintRect) = 0; // 13 (0x298390)
    virtual void InvalidateRegion(const TerrainTileRect *rect) = 0;           // 14 (0x2982c0)
    virtual void ClearTileTriangles(const nTSWorld::WorldTile *tile) = 0;     // 15 (0x295aa0)
    virtual void UpdateTileTriangles(const nTSWorld::WorldTile *tile) = 0;    // 16 (0x297cf0)
    virtual void SetVertexHeight(uint32_t x, uint32_t y, float height) = 0;   // 17 (0x297460)
    virtual void SetWaterVertexHeight(uint32_t x, uint32_t y, float height) = 0; // 18 (0x297a90)
    virtual void SetCollisionEnabled(bool enabled) = 0;                       // 19 (0x297190)
    virtual int32_t GetWidth() = 0;                                           // 20 (shared_vf_230120)
    virtual int32_t GetHeight() = 0;                                          // 21 (shared_vf_22fca0)
    virtual nGZCompGeom::Vec3 GetVertexNormal(uint32_t x, uint32_t y) = 0;    // 22 (0x298090)
    virtual float GetWaterHeight(uint32_t x, uint32_t y) = 0;                 // 23 (0x296e20)
    virtual void ShowLayer(int32_t layer, bool show) = 0;                     // 24 (0x297150)
    virtual void ShowOverlay(bool show) = 0;                                  // 25 (0x2957c0)
    virtual ~cITerrain() = default;                                           // 26 (deleting destructor 0x294c00)
};

class cTerrain : public cITerrain, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x114;
    static constexpr uint32_t kClassId = 0x6b3a33c7;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr int32_t kLayerCount = 3;
    static constexpr int32_t kBaseLayer = 0;  // the geometry data's base (canvas) subsets
    static constexpr int32_t kPaintLayer = 1; // the geometry data's paint layer subsets
    static constexpr int32_t kWaterLayer = 2; // the water builder's layer; 0 and 1 are the geometry data's

    cTerrain();                    // 0x294670
    ~cTerrain() noexcept override; // 0x294940 (deleting 0x294c00): Shutdown, then the members
    cTerrain(const cTerrain &) = delete;
    cTerrain &operator=(const cTerrain &) = delete;

    // 0x295800 (__cdecl): the COM director's factory.
    static cTerrain *__cdecl Create();

    bool QueryInterface(uint32_t iid, void **out) override; // 0x296220 (+4 thunk 0x296290)
    uint32_t AddRef() override { return ++mRefCount; }      // shared 0x145260 (+4 thunk 0x1448e9)
    uint32_t Release() override;                            // shared 0x162c40 (+4 thunk 0x162c55)

    // The tunables loaded (once), the system taken, the geometry data and water builder made (the builder and the
    // compactor only when missing), the subsets forgotten and the message ids subscribed. True.
    bool Init() override;
    // Once initialised, unloaded when loaded; the ids unsubscribed and every reference dropped.
    void Shutdown() override;
    // At the world's size (unloading first when loaded): the lot's rectangles, the world and its terrain, the paint grid
    // and its texture's size, the paints' and the canvases' materials, the geometry data and the water set up, then the
    // scene built.
    void Load(int32_t width, int32_t height) override;
    // When loaded: the scene taken down, the subsets forgotten and the paints' textures dropped.
    void Unload() override;
    // When loaded, each frame: the layers whose triangles or subsets changed rebuilt (the cliffs first, when dirty), and
    // the render groups of their new subsets set.
    void Update() override;
    // Both height grids from the world, the triangles' marks made again, then the lot's subsets.
    void RebuildAll() override;
    // Every vertex of the vertex rectangle given the world's ground elevation (the water: the world terrain's height).
    void UpdateGeometryHeights() override;
    void UpdateWaterHeights() override;
    // Every lot triangle marked unless its floor is visible, the base and paint subsets of every lot tile, then every
    // paint layer redrawn whole.
    void RebuildTriangleMarks() override;
    // Every water triangle of the lot put in its room's subset ("waterOnTerrain_...").
    void AssignLotSubsets() override;
    // The paint changed in a tile rectangle: the world terrain's paint normalised over `paintRect`, the tiles' paint
    // subsets assigned again and every layer's alpha texture redrawn over `paintRect`.
    void RedrawRegion(const TerrainTileRect *tiles, const nTSWorld::TerrainRect *paintRect) override;
    // A cutout or pool changed over a tile rectangle: its base subsets assigned again, then layer 0's render groups.
    void InvalidateRegion(const TerrainTileRect *rect) override;
    // A tile of the lot: each of its named triangles taken out of every subset, marked, and removed from the water.
    void ClearTileTriangles(const nTSWorld::WorldTile *tile) override;
    // A tile of the lot: each of its named triangles unmarked and given its base, paint and water subsets again.
    void UpdateTileTriangles(const nTSWorld::WorldTile *tile) override;
    // A vertex of the vertex rectangle given a new height; a changed ground height grows the water's dirty rectangle.
    void SetVertexHeight(uint32_t x, uint32_t y, float height) override;
    void SetWaterVertexHeight(uint32_t x, uint32_t y, float height) override;
    // The geometry data's collision switched (no check for a missing data).
    void SetCollisionEnabled(bool enabled) override;
    int32_t GetWidth() override { return mWidth; }
    int32_t GetHeight() override { return mHeight; }
    // The geometry data's normal of a vertex (no bounds check).
    nGZCompGeom::Vec3 GetVertexNormal(uint32_t x, uint32_t y) override;
    // The water's height at a vertex of the vertex rectangle, else 0.
    float GetWaterHeight(uint32_t x, uint32_t y) override;
    // A layer's (the overlay's) shape added to or taken from the ground node when the setting changes.
    void ShowLayer(int32_t layer, bool show) override;
    void ShowOverlay(bool show) override;

    // 0x295300: the height changes, cutouts and curved pools. False without a message or for another type.
    bool DoMessage(void *message) override;

    // ---- helpers (no slots) ----
    // 0x295d30 (__thiscall, ret 0xc): whether the water builder takes the triangle for dry.
    bool IsTriangleDry(cWaterGeometryBuilder::TriangleCoord coord);
    // 0x298710 (thiscall, ret 4): the base name of the lot subsets, "waterOnTerrain", assigned to the string on the stack
    // (the `this` in ecx is not used).
    void GetLotSubsetBaseName(cRZString *out) const;
    // 0x297ad0 (__thiscall, ret 8): a water triangle of the lot (inside the lot's rectangle, and not marked in the
    // geometry data) is put in the subset named for its quadrant's room: "<base>_<sky key>_<x / 8>_<y / 8>", and that
    // subset recorded in the water layer's set of genes.
    void AssignLotSubset(const cWaterGeometryBuilder::TriangleCoord *coord, const char *base);

    // 0x294e90: the "Ground" node, the three layers' shapes and nodes (two terrain geometry nodes, a geometry node of the
    // water and the compactor) and the overlay's shape made; the ground node added to the scene's frame 0, then an
    // overlay node (a terrain overlay geometry) for each overlay manager the system has (0 and 1).
    void BuildScene();
    // 0x296ce0: the ground and overlay nodes taken out of the scene's frame, every node and shape dropped, the overlay
    // nodes shut down.
    void TearDownScene();
    // 0x296920: a "TerrainPaint" material for each catalogue terrain paint (not flagged 1): its texture, its alpha map
    // "alpha_<paint>" and the map's scale (vertices per tile over the paint texture's size).
    void BuildPaintMaterials();
    // 0x296640: the two canvas materials of the world terrain's base paint, "ter_canvas_<base>" and the cutout's
    // "ter_canvas_cutout<base>" ("hasCutout"), their names kept.
    void BuildCanvasMaterials();
    // 0x2971a0 (ret 4): the layer's shape given each of the layer's subsets: its material (the base), its sky key and
    // the render groups "Ground" and "GroundCanvas" or "GroundNoCanvas" (a cutout's: "GroundNoCanvas" as well).
    void ApplyRenderGroups(int32_t layer);
    // 0x297330: the overlay's shape (when there is one) given layer 0's subsets, lit by "terrainLightingMaterial" in the
    // three ground render groups.
    void ApplyOverlayGroups();
    // 0x2970f0 (ret 4): a tile of the lot: each of its four triangles' base subset assigned.
    void AssignTileBaseSubsets(const nTSWorld::TerrainPoint *tile);
    // 0x296e60 (ret 4): a triangle of the lot, not marked: the base subset of its room and canvas (the cutout canvas
    // under a curved pool or a cutout object), "<canvas>_<sky key>_<x / 8>_<y / 8>", recorded in layer 0's genes.
    void AssignTileBaseSubset(const cTerrainGeometryData::TriangleCoord *coord);
    // 0x297910 (ret 4): a tile of the lot: each of its four triangles given the paint subsets of the tile's layers.
    void UpdateTilePaintSubsets(const nTSWorld::TerrainPoint *tile);
    // 0x2974c0 (ret 8): a triangle of the lot, not marked: one subset per paint layer, "<layer>_<sky key>_<x / 8>_<y /
    // 8>", recorded in layer 1's genes, then given to the geometry data.
    void AssignTilePaintSubsets(const cTerrainGeometryData::TriangleCoord *coord, const nTSWorld::TerrainList<uint8_t> *layers);
    // 0x295ea0 (ret 8): the world terrain's name of a paint layer.
    void GetPaintLayerName(uint8_t layer, cRZString *out);
    // 0x298200 (ret 8): a paint layer's alpha texture (made the first time) grown dirty over `rect` and redrawn.
    void RedrawPaintLayer(uint8_t layer, const nTSWorld::TerrainRect *rect);
    // 0x294c90 (ret 4): a paint layer's strategy and procedural texture made, the texture added to the texture manager
    // as "alpha_<paint>".
    void BuildPaintTexture(uint8_t layer);
    // 0x295870 (__cdecl): whether an object of the tile (its footprints too) cuts the terrain: the optional cutout kind
    // (attribute 0x3b of 0x9c) not flagged 0x20000, or, for an object that forwards its primitives, one whose tracker's
    // first host's main object is of that kind (only the first is checked) and none of whose hosts' main objects is
    // flagged 0x20000 or 0x10000.
    static bool __cdecl TileHasCutout(const nTSWorld::WorldTile *tile);

    // 0x3b7c40 (__cdecl): reads the parameters from every existing ini path of the option's list, last to first (so the
    // first path wins); each existing file sets every parameter (its value, or the default when the key is absent).
    static void ReadWaterRenderParameters();
    // 0x3b9360 (__cdecl, al = 1): reads the parameters unless the flag says they have been; sets the flag.
    static bool LoadWaterRenderParameters();
    // 0x3b9380 (__cdecl, al = 1): clears the flag.
    static bool UnloadWaterRenderParameters();

    // 0x3b4380 (__cdecl): the [CliffTunables] section of every existing ini path, last to first: the cliff angles'
    // cosines and the 255 / (cos min - cos max) scale between them (sg/cTerrainCliff.h).
    static void ReadCliffTunables();
    // 0x3b55b0 (__cdecl, al = 1): reads the tunables unless the flag 0x10da170 says they have been; sets the flag.
    static bool LoadCliffTunables();
    // 0x3b55d0 (__cdecl, al = 1): clears the flag 0x10da170.
    static bool UnloadCliffTunables();

    // 0x298050 (__cdecl, al = 1): unless the flag 0x10d8dcc is set, loads the cliff tunables then the water parameters,
    // and sets it.
    static bool LoadTunables();
    // 0x298070 (__cdecl, al = 1): if the flag 0x10d8dcc is set, unloads the water parameters then the cliff tunables,
    // and clears it.
    static bool UnloadTunables();

    uint32_t mRefCount = 0;                                    // +0x08
    bool mInitialized = false;                                 // +0x0c
    bool mGroundInScene = false;                               // +0x0d: the ground node is in the scene's frame
    bool mLayerShown[kLayerCount] = {true, true, true};       // +0x0e
    bool mOverlayShown = true;                                 // +0x11
    MessageIdSet mMessageIds;                                  // +0x14
    cRZAutoRefCount<nTSWorld::cIWorldDB> mWorld;               // +0x1c: its slot 39 gives the partitions
    cRZAutoRefCount<cITSSGSystem> mSystem;                     // +0x20
    cRZAutoRefCount<nTSWorld::cIWorldTerrain> mWorldTerrain;   // +0x24: the world's slot 35
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mGround;    // +0x28: "Ground" (class 0x65245517)
    cRZAutoRefCount<nGZSceneGraph::cIShape> mLayerShapes[kLayerCount]; // +0x2c (class 0xfc6eb1f7)
    cRZAutoRefCount<nGZSceneGraph::cIShape> mOverlayShape;     // +0x38
    cRZAutoRefCount<cTerrainGeometryData> mGeometry;           // +0x3c: layers 0 and 1, the triangle flags (kMarked)
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> mLayerNodes[kLayerCount]; // +0x40: two terrain geometry nodes, the water's
    cRZAutoRefCount<cWaterGeometryBuilder> mWater;             // +0x4c: layer 2
    cRZAutoRefCount<nGZSceneGraph::cICompactorBuilder> mCompactor; // +0x50 (class 0xdcdda078)
    cRZAutoRefCount<cIOverlayNode> mOverlayNodes[2];           // +0x54: one per overlay manager the system has
    bool mLoaded = false;                                      // +0x5c
    // +0x60 .. +0x97 are written by Load (0x295eb0), which the constructor leaves alone; ours starts them at 0.
    int32_t mWidth = 0, mHeight = 0;                           // +0x60: in tiles (Load's arguments)
    uint32_t mLotMinX = 0, mLotMinY = 0;                       // +0x68: the lot's tiles, 0 .. size - 1 (unsigned)
    uint32_t mLotMaxX = 0, mLotMaxY = 0;                       // +0x70
    uint32_t mVertexMinX = 0, mVertexMinY = 0;                 // +0x78: the lot's vertices, 0 .. size (unsigned)
    uint32_t mVertexMaxX = 0, mVertexMaxY = 0;                 // +0x80
    uint32_t mPaintWidth = 0, mPaintHeight = 0;                // +0x88: the world's size times its vertices per tile, + 1
    uint32_t mPaintTextureWidth = 0, mPaintTextureHeight = 0;  // +0x90: the powers of two above the paint grid's
    std::set<TerrainGene> mLayerSubsets[kLayerCount];          // +0x98: the lot subsets made so far, per layer
    // +0xb0: one alpha texture per catalogue terrain paint (Load sizes them; each made on its first redraw).
    std::vector<cRZAutoRefCount<cTerrainPaintAlphaTextureUpdateStrategy>> mPaints;
    std::vector<nGZSceneGraph::cTextureHandle> mPaintTextures; // +0xbc
    std::vector<cRZString> mPaintNames;                        // +0xc8: "alpha_<paint>"
    cRZString mCanvasMaterialName;                             // +0xd4: "ter_canvas_<base paint>"
    cRZString mCutoutCanvasMaterialName;                       // +0xf4: "ter_canvas_cutout<base paint>"

private:
    // Both overlay nodes told their geometry moved (inline in Update, twice).
    void MoveOverlayNodes();
    // The sky sample key of the room at a triangle's quadrant centre (inline in both subset assigners).
    int32_t QuadrantSkyKey(const cTerrainGeometryData::TriangleCoord *coord);
};

} // namespace nTSSG
