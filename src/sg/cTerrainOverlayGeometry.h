#pragma once
// The overlay geometries (lane 261113a, scenegraph rows LTO / LTO1; docs/subsystems/scenegraph.md): what turns an overlay
// node's entries (sg/cOverlayNode.h) into triangles. nTSSG::cTerrainOverlayGeometryBase (0x9c bytes) is the abstract base:
// the geometry face cIOverlayGeometry at +0 (vtable 0xdbe258, 15 slots; slot 8, the draw, is _purecall) and a
// cIGZMessageTarget2 at +4 (0xdbe298). nTSSG::cLotSkirtOverlayGeometry (0xc8 bytes; vtables 0xdbe300 / 0xdbe340) draws a
// lot skirt's overlays on the skirt's height grid; the skirt's build (sg/cLotSkirtBuildAll.cpp) makes it.
//
// Standalone shape: the base constructor 0x3ae6d0 is hooked (its adapter builds a final shell over the abstract base);
// cFloor (0x291a60, 0x29ed20) and cTerrainOverlayGeometry (0x3ae5d0) call it and then store the image's vtables, so this
// class's slot order is the image's (checked by the shell's and the lot class's vtables in the tests). Every base slot
// body is hooked through an adapter (they are virtual), so the image's derived classes run ours too. The folded bodies
// (QueryInterface shared_vf_3af660, AddRef 0x145260, Release 0x313300, Prepare 0x18a5b0, Build 0x300a0, DoMessage
// 0x18a7a0) are not hooked; our classes have their own.
#include "gz/cIGZMessageTarget2.h"
#include "sg/cIGeometryRender.h"
#include "sg/cOverlayNode.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"
#include <vector>

namespace nGZGraphic4 {
class cIVertexFormat;
class cIVertexDeclarationDX;
class cIDynamicVertexArray;
} // namespace nGZGraphic4

struct cTSOverlayRecord;
struct cTSOverlayTable;

namespace nTSSG {

// The lot skirt's face as the geometry calls it (the cLotSkirt's cILotSkirt face, vtable 0xdb73a0; sg/cLotSkirt.h's
// cLotSkirtFace holds the bodies).
class cILotSkirt : public cIGZUnknown {
public:
    virtual bool MarkReady() = 0;                                                            // 3
    virtual bool Shutdown() = 0;                                                             // 4
    virtual void Build() = 0;                                                                // 5
    virtual void TearDown() = 0;                                                             // 6
    virtual void SetShown(uint8_t shown) = 0;                                                // 7
    virtual void GetWorldOrigin(int32_t *x, int32_t *z) = 0;                                 // 8
    virtual void GetHeights(float **heights, int32_t *width, int32_t *depth) = 0;            // 9
    virtual bool LeavesLot(const float rect[4]) = 0;                                         // 10
    virtual bool GetRectHeightRange(const float rect[4], float *lowest, float *highest) = 0; // 11
    virtual void GetHeightRange(float *lowest, float *highest) = 0;                          // 12
    virtual uint8_t GetSkirtRect(int32_t out[4]) = 0;                                        // 13
    virtual void LotToWorldTile(int32_t x, int32_t z, int32_t *worldX, int32_t *worldZ) = 0; // 14
    virtual void WorldToLot(float point[3]) = 0;                                             // 15
    virtual void Load() = 0;                                                                 // 16
};

// The terrain's height data as the overlay geometries ask it for bounds: nTSSG::cTerrainGeometryData's cITerrainData face
// (+0xc of that object, vtable 0xdbe49c). nTSSG::cTerrain (+0x3c) hands it to its terrain geometry (0x294e90 sets
// cTerrainOverlayGeometry's helper to it), cFloor its own (0x291a60).
class cITerrainData : public cIGZUnknown {
public:
    // 3 (0x3b33e0, ret 0x14): the height grid's vertices (three floats each; +4 of the data), the vertex normals (+0x10,
    // which the overlays do not use), the grid's texture coordinates (two floats a point; +0x1c, cFloorOverlayGeometry's),
    // then its strides: a grid column's (+0x184) and a row's (always 2). The first three outs may be null.
    virtual void GetGrid(const float **vertices, const float **normals, const float **texcoords, int32_t *columnStride,
                         int32_t *rowStride) = 0; // eax-ignored: leftover out pointer
    // 4 (0x3b3290, ret 8): the bound of the height cells x0..x1, z0..z1 (four words: x0, z0, x1, z1).
    virtual void GetCellsBound(const int32_t *cells, nGZCompGeom::BoundBox *bound) = 0;
    virtual void GetBound(nGZCompGeom::BoundBox *bound) = 0; // 5 (0x3b33c0, ret 4): the whole terrain's bound eax-ignored: leftover out pointer
};

class cTerrainOverlayGeometryBase : public cIOverlayGeometry, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x9c;

    cTerrainOverlayGeometryBase();           // 0x3ae6d0
    ~cTerrainOverlayGeometryBase() override; // 0x3aea20 (the deleting form 0x29bb30)

    // 0..2 (folded: shared_vf_3af660, 0x145260, 0x313300). Ids 1 and 0x89d39f12 answer the geometry face.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override;

    // 3 (0x3af000): a declaration that is missing, or lost with its device, asked for again; whether one is made.
    bool IsSupported(uint32_t what) override;
    // 4 (0x3af180): the subset count is the node's entry count; the helper (+0x8c), if any, writes the bound.
    const uint32_t *GetFlags() override;
    // 5 (0x3af590): an entry's subset: no format when the entry is inactive; else the helper's bound for its cells (raised
    // 0.75 for layer bit 0), the sub key flag from the frame's built flag and the entry's changed flag.
    uint32_t *GetDrawInfo(uint32_t index) override;
    uint32_t Prepare(uint32_t, uint32_t, uint32_t, uint32_t) override { return 0; } // 6 (0x18a5b0)
    // 7 (0x3af140): the drawn entry's triangles again (indexed triangle list).
    void Begin(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint32_t first) override;
    // 9 (0x3af360): the format made, the node kept, the message ids registered (none are ever added).
    bool Attach(cIOverlayNode *node) override;
    // 10 (0x3b17d0): the node forgotten, the helper dropped, the message ids unregistered.
    bool Detach() override;
    void Build(OverlayEntries *) override {} // 11 (0x300a0)
    // 13 (0x3af0e0): the vertex format, one position.
    virtual void CreateVertexFormat();
    // 14 (0x3af7b0): an entry's fixed-function draw state (texture in mode 0, texture coordinates, the two texture
    // matrices from the view, the colour, tinted by the lighting in a neighbourhood). Nothing in modes 2 and up.
    virtual void SetDrawState(const cTSOverlayRecord *entry, nGZSceneGraph::cGeometryRenderContext *context);

    bool DoMessage(void *) override { return false; } // cIGZMessageTarget2 3 (0x18a7a0)

    // 0x3afe20 (ret 4): the helper replaced unless it is the same one (the new one AddRef'd, stored, then the old
    // Released).
    __declspec(noinline) void SetHelper(cITerrainData *helper);

    // The span of an overlay patch a Render body reserved and filled.
    struct Patch {
        nGZGraphic4::cIDynamicVertexArray *vertices;
        nGZGraphic4::cIDynamicVertexArray *indices;
        uint32_t firstVertex;
        uint32_t vertexCount;
        uint32_t firstIndex;
        uint32_t triangles;
    };
    // The end the Render bodies share: the entry's draw state, the stream, indices and declaration, the counts Begin
    // draws, then Begin for the entry.
    void DrawPatch(uint32_t index, const cTSOverlayRecord *entry, nGZSceneGraph::cGeometryRenderContext *context,
                   const Patch &patch);

    template <class T> using Held = cOverlayNode::Held<T>;

    uint32_t mRefs = 0;                                // +0x08
    OverlayGeometryInfo mInfo;                                            // +0x0c (GetFlags' answer)
    nGZSceneGraph::GeometrySubset mSubset;              // +0x38 (GetDrawInfo's answer)
    Held<nGZGraphic4::cIVertexFormat> mFormat;          // +0x70
    Held<nGZGraphic4::cIVertexDeclarationDX> mDeclaration; // +0x74
    int32_t mDrawIndex = -1;                            // +0x78 the entry Render last drew
    uint32_t mPrimitiveCount = 0;                       // +0x7c
    uint32_t mFirstVertex = 0;                          // +0x80
    uint32_t mVertexCount = 0;                          // +0x84
    uint32_t mFirstIndex = 0;                           // +0x88
    Held<cITerrainData> mHelper;                        // +0x8c the bounds helper (slot 4: cells to bound; 5: whole bound)
    cIOverlayNode *mNode = nullptr;                     // +0x90 (not counted)
    MessageIdSet mMessageIds;                     // +0x94
};
static_assert(sizeof(cTerrainOverlayGeometryBase) == cTerrainOverlayGeometryBase::kSize, "base size");
static_assert(offsetof(cTerrainOverlayGeometryBase, mInfo) == 0xc &&
                  offsetof(OverlayGeometryInfo, mBound) == 0x14 &&
                  offsetof(cTerrainOverlayGeometryBase, mSubset) == 0x38 &&
                  offsetof(cTerrainOverlayGeometryBase, mFormat) == 0x70 &&
                  offsetof(cTerrainOverlayGeometryBase, mDrawIndex) == 0x78 &&
                  offsetof(cTerrainOverlayGeometryBase, mHelper) == 0x8c &&
                  offsetof(cTerrainOverlayGeometryBase, mMessageIds) == 0x94,
              "base layout");

class cLotSkirtOverlayGeometry : public cTerrainOverlayGeometryBase {
public:
    static constexpr size_t kSize = 0xc8;

    cLotSkirtOverlayGeometry() {}                   // 0x3ae3d0 (make it with `new (memory) cLotSkirtOverlayGeometry`)
    ~cLotSkirtOverlayGeometry() override = default; // in the deleting form 0x3aeab0

    // 5 (0x3af4a0): an entry's subset bounded by its rectangle and the skirt's heights under it; no format when the entry
    // is inactive or the skirt says the rectangle has none.
    uint32_t *GetDrawInfo(uint32_t index) override;
    // 8 (0x3b0530): the entry's cells as a height-grid patch, the triangles of the cells the mask keeps, then drawn
    // through Begin. Always 0.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t flag, uint32_t) override;
    // 10 (0x3b16c0): the skirt dropped, then the base's.
    bool Detach() override;
    // 11 (0x3b1c60): every record whose rectangle leaves the lot made inactive. `entries` is the node's entries and
    // free list (cOverlayNode's +0xb0 / +0xbc), the shape of a cTSOverlayTable.
    void Build(OverlayEntries *entries) override;

    // 0x3af6c0 (ret 4): the skirt (counted), its heights, grid size, origin and highest height.
    __declspec(noinline) void SetSkirt(cILotSkirt *skirt);
    // 0x3b1860: the mask of grid cells to draw: all set, then the world's lot area (world DB slots 81 / 82 / 85 / 86, in
    // grid cells from the origin) cleared.
    __declspec(noinline) void BuildMask();

    Held<cILotSkirt> mSkirt;          // +0x9c
    float *mHeights = nullptr;        // +0xa0 the skirt's (width * depth)
    int32_t mWidth = 0;               // +0xa4
    int32_t mDepth = 0;               // +0xa8
    float mOriginX = 0.0f;            // +0xac world units
    float mOriginZ = 0.0f;            // +0xb0
    std::vector<uint32_t> mMask;      // +0xb4 one bit per grid cell, x + z * width
    int32_t mStrideX = 0;             // +0xc0 BuildMask sets both
    int32_t mStrideZ = 0;             // +0xc4
};
static_assert(sizeof(cLotSkirtOverlayGeometry) == cLotSkirtOverlayGeometry::kSize, "lot geometry size");
static_assert(offsetof(cLotSkirtOverlayGeometry, mSkirt) == 0x9c &&
                  offsetof(cLotSkirtOverlayGeometry, mOriginX) == 0xac &&
                  offsetof(cLotSkirtOverlayGeometry, mMask) == 0xb4 &&
                  offsetof(cLotSkirtOverlayGeometry, mStrideZ) == 0xc4,
              "lot geometry layout");

// The terrain's overlays (0xc0 bytes; vtables 0xdbe2ac / 0xdbe2ec; nTSSG::cTerrain makes it, 0x294e90 hands it the
// terrain data). Two masks of 4 bits per world tile (one per tile segment), x major: the floor mask (segments with a
// visible floor or ground on the geometry's level) and the deck mask (segments of tiles whose deck foundation is 4).
// Rebuilt on every message the geometry gets (DoMessage); Render keeps only the quadrants a mask allows.
class cTerrainOverlayGeometry : public cTerrainOverlayGeometryBase {
public:
    static constexpr size_t kSize = 0xc0;

    // 0x3ae5d0: the base, empty masks, zero strides and level, then message ids 0x2b4d18fb, 0x2b4cf334, 0x2b4d1900,
    // 0xec2a657e and 0xb3 (make it with `new (memory) cTerrainOverlayGeometry`).
    cTerrainOverlayGeometry();
    ~cTerrainOverlayGeometry() override = default; // in the deleting form 0x3aebb0: the deck mask, the floor mask, the base

    // 8 (0x3b0b30): with the settings' "useSnowForShadows" set, RenderSnow; otherwise the entry's cells as the terrain's
    // grid (two vertices a point, raised 0.75 for layer bit 0) and the quadrants the masks keep. Always 0.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t flag, uint32_t) override;
    // cIGZMessageTarget2 3 (0x3af130): BuildMasks; true.
    bool DoMessage(void *message) override;

    // 0x3b1a40: both masks sized to the world (4 bits a tile) and cleared, the strides set (x: height * 4, z: 4), then
    // the bits of each tile of the wall partitions' list on the geometry's level.
    __declspec(noinline) void BuildMasks();
    // 0x3b1150 (ret 0x10): Render on the snow manager's grid (half-cell points, one vertex each) instead.
    __declspec(noinline) uint32_t RenderSnow(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t flag,
                                             uint32_t unused);

    // A tile's quadrants (4 bits) to draw from mask bit `bit`: the floor mask's where the deck mask's bit equals the
    // layer's (`layerMask` 0: off decks, 0xffff: on them). The words are read unchecked, as the original does.
    uint32_t Quadrants(int32_t bit, uint32_t layerMask) const;

    std::vector<uint32_t> mFloorMask; // +0x9c
    std::vector<uint32_t> mDeckMask;  // +0xa8
    int32_t mStrideX = 0;             // +0xb4 a tile column's bits (the world's height * 4)
    int32_t mStrideZ = 0;             // +0xb8 a tile's bits (4)
    int32_t mLevel = 0;               // +0xbc the tiles' level BuildMasks keeps
};
static_assert(sizeof(cTerrainOverlayGeometry) == cTerrainOverlayGeometry::kSize, "terrain geometry size");
static_assert(offsetof(cTerrainOverlayGeometry, mFloorMask) == 0x9c &&
                  offsetof(cTerrainOverlayGeometry, mDeckMask) == 0xa8 &&
                  offsetof(cTerrainOverlayGeometry, mStrideX) == 0xb4 &&
                  offsetof(cTerrainOverlayGeometry, mLevel) == 0xbc,
              "terrain geometry layout");

// A floor's overlays (0xc0 bytes, the terrain's members; vtables 0xdb2b58 / 0xdb2b98). cFloor 0x291a60 makes it inline
// (the terrain's constructor 0x3ae5d0, then these vtables), hands it the floor's own cITerrainData and builds the masks.
// Its vertices carry the floor grid's texture coordinates as well as positions.
class cFloorOverlayGeometry : public cTerrainOverlayGeometry {
public:
    static constexpr size_t kSize = 0xc0;

    // 0x291740 (the deleting form 0x291990 is its only caller): the deck mask, the floor mask, then the base 0x3aea20.
    ~cFloorOverlayGeometry() override = default;

    // 8 (0x3b0020): the terrain's grid and masks without the snow path, two vertices a point each with its position
    // (raised 0.75 for layer bit 0) and texture coordinates; nothing without texture coordinates or vertices. Always 0.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t flag, uint32_t) override;
    // 13 (0x3af070): position (usage 0x5b830781, type 2) and texture coordinates (usage 0xbb8307ab, type 1).
    void CreateVertexFormat() override;
};
static_assert(sizeof(cFloorOverlayGeometry) == cFloorOverlayGeometry::kSize, "floor geometry size");

// The neighbourhood terrain's overlays (0x9c bytes, the base's members; vtables 0xdb308c / 0xdb30cc). 0x29ed20 makes it
// inline (the base's constructor 0x3ae6d0, then these vtables). No masks: every cell of an entry is drawn.
class cNHoodTerrainOverlayGeometry : public cTerrainOverlayGeometryBase {
public:
    static constexpr size_t kSize = 0x9c;

    // 8 (0x3b0880): one vertex a grid point (its position as it is), two triangles a cell. Always 0.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t flag, uint32_t) override;
};
static_assert(sizeof(cNHoodTerrainOverlayGeometry) == cNHoodTerrainOverlayGeometry::kSize, "nhood geometry size");

// The hooks' entry points (src/hook/tables/cTerrainOverlayGeometry.cpp): the original calling convention, our bodies.
struct cTerrainOverlayGeometryAdapters {
    using Base = cTerrainOverlayGeometryBase;
    using Lot = cLotSkirtOverlayGeometry;
    static Base *__fastcall ConstructBase(Base *memory, void *);
    static void __fastcall DestructBase(Base *self, void *);
    static Base *__fastcall DeletingDestructorBase(Base *self, void *, uint32_t flags);
    static bool __fastcall IsSupported(Base *self, void *, uint32_t what);
    static const uint32_t *__fastcall GetFlags(Base *self, void *);
    static uint32_t *__fastcall GetDrawInfo(Base *self, void *, uint32_t index);
    static void __fastcall Begin(Base *self, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                 uint32_t first);
    static bool __fastcall Attach(Base *self, void *, cIOverlayNode *node);
    static bool __fastcall Detach(Base *self, void *);
    static void __fastcall CreateVertexFormat(Base *self, void *);
    static void __fastcall SetDrawState(Base *self, void *, const cTSOverlayRecord *entry,
                                        nGZSceneGraph::cGeometryRenderContext *context);

    static Lot *__fastcall ConstructLot(Lot *memory, void *);
    static Lot *__fastcall DeletingDestructorLot(Lot *self, void *, uint32_t flags);
    static uint32_t *__fastcall LotGetDrawInfo(Lot *self, void *, uint32_t index);
    static uint32_t __fastcall LotRender(Lot *self, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                         uint8_t flag, uint32_t unused);
    static bool __fastcall LotDetach(Lot *self, void *);
    static void __fastcall LotBuild(Lot *self, void *, OverlayEntries *entries);

    using Terrain = cTerrainOverlayGeometry;
    static Terrain *__fastcall ConstructTerrain(Terrain *memory, void *);
    static Terrain *__fastcall DeletingDestructorTerrain(Terrain *self, void *, uint32_t flags);
    static uint32_t __fastcall TerrainRender(Terrain *self, void *, uint32_t index,
                                             nGZSceneGraph::cGeometryRenderContext *context, uint8_t flag, uint32_t unused);
    // `face` is the cIGZMessageTarget2 at +4.
    static bool __fastcall TerrainDoMessage(cIGZMessageTarget2 *face, void *, void *message);

    using Floor = cFloorOverlayGeometry;
    static void __fastcall DestructFloor(Floor *self, void *);
    static Floor *__fastcall DeletingDestructorFloor(Floor *self, void *, uint32_t flags);
    static void __fastcall FloorCreateVertexFormat(Floor *self, void *);
    static uint32_t __fastcall FloorRender(Floor *self, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                           uint8_t flag, uint32_t unused);

    using NHood = cNHoodTerrainOverlayGeometry;
    static uint32_t __fastcall NHoodRender(NHood *self, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                           uint8_t flag, uint32_t unused);
};

} // namespace nTSSG
