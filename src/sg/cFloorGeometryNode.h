#pragma once
// nTSSG::cFloorGeometryNode (lane 261208q, world-lot WL-FL1a): the geometry node that draws one level's floor tiles. Each
// tile quadrant is a triangle in the subset named by its floor pattern; the node keeps the triangles per subset (three
// vertices each, reused through a free list), builds one draw element per subset, and gives the floor's height grid to
// the floor overlays through its cITerrainData face. Standalone shape:
//
//   class cFloorGeometryNode : public virtual cIFloorGeometryNode, public nGZSceneGraph::cGeometryNode,
//                              public cITerrainData
//
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h): its vtables 0xdb6d50 (+0), 0xdb6e20 (+8, persist),
//                    0xdb6e40 (+0x14, resource), 0xdb6e78 (+0x40, render)
//   +0x12c the cITerrainData face (vtable 0xdb6ea0)
//   +0x130 raised (the level above the ground: heights 0.15 lower), +0x134 the level
//   +0x138 thick (the collision shape is the whole level's grid), +0x139 / +0x13a / +0x13b what changed since Update
//   +0x13c the vertex format, +0x140 the subsets (by name), +0x148 the tiles (triangle -> subset name)
//   +0x150 the collision shape, +0x154 the shape's changed triangles, +0x15c the software declaration
//   +0x160 software vertex processing, +0x164 Render's first index for Begin
//   +0x168 the height grid, +0x174 its texture coordinates, +0x180 / +0x184 its strides, +0x188 / +0x18c its z range
//   +0x190 the vtordisp, +0x194 the virtual base cIFloorGeometryNode (vtable 0xdb6ebc)
//   +0x198 the vtordisp, +0x19c the virtual base cISGResource (vtable 0xdb6f00)
//
// The vbtable (0xdb6f64) lists cISGResource first (cGeometryNode's vbptr is reused), then this class's interface; MSVC
// gives that layout from the declaration below. The class is final: its factory 0x2eefc0 is the constructor's only
// caller and the deleting destructor the destructor's only one.
#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cVertexFormat.h"
#include "rz/GameAllocator.h"
#include "sg/cBaseGeometryNode.h" // cGeometryNameLess
#include "sg/cGeometryDataContainerClass.h" // cITriangleSetShape
#include "sg/cGeometryNode.h"
#include "sg/cTerrainOverlayGeometry.h" // cITerrainData

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nTSSG {

// One floor triangle: a tile and its quadrant (0..3: the west, north, east and south quarters as the tile iterators
// give them). Ordered by x, then y, then quadrant (signed).
struct FloorTriangle {
    int32_t x, y, quadrant;
    bool operator<(const FloorTriangle &o) const
    {
        if (x != o.x) return x < o.x;
        if (y != o.y) return y < o.y;
        return quadrant < o.quadrant;
    }
};
static_assert(sizeof(FloorTriangle) == 0xc, "FloorTriangle size");

// A tile and the quadrants it names (bits 1, 2, 4, 8 for quadrants 0..3), as the floor's callers hand them in.
struct FloorTileMask {
    int32_t x, y, level;
    uint8_t mask;
    uint8_t pad[3];
};
static_assert(sizeof(FloorTileMask) == 0x10, "FloorTileMask size");

// One vertex of a floor subset (0x28 bytes): the position, the normal, the pattern's texture coordinates and the light
// map's.
struct FloorVertex {
    float pos[3];    // +0x00
    float normal[3]; // +0x0c
    float uv0[2];    // +0x18
    float uv1[2];    // +0x20
};
static_assert(sizeof(FloorVertex) == 0x28, "FloorVertex size");

// A point of the height grid (three floats, left unset when the grid grows).
struct FloorGridPoint {
    FloorGridPoint() {}
    FloorGridPoint(float px, float py, float pz) : x(px), y(py), z(pz) {}
    float x, y, z;
};
static_assert(sizeof(FloorGridPoint) == 0xc, "FloorGridPoint size");

struct FloorTexcoord {
    float u, v;
};
static_assert(sizeof(FloorTexcoord) == 8, "FloorTexcoord size");

// A subset (0x30 bytes, the value of the +0x140 map): one floor pattern's triangles.
struct cFloorSubset {
    std::vector<FloorVertex> mVertices;             // +0x00 three per triangle
    std::vector<uint16_t> mIndices;                 // +0x0c the live vertices, in order
    std::map<FloorTriangle, uint32_t> mFirstVertex; // +0x18 (nodes 0x20): triangle -> its first vertex
    std::vector<uint32_t> mFree;                    // +0x20 the dropped triangles' first vertices, reused last first
    bool mChanged = false;                          // +0x2c set by every add and remove; nothing reads it here
    bool mLifted = false;                           // +0x2d a subset named "s...": drawn and collided 0.75 higher
    int16_t mOrientation = 1;                       // +0x2e the last added triangle's pattern orientation
};
static_assert(sizeof(cFloorSubset) == 0x30, "cFloorSubset size");

// nTSSG::cIFloorGeometryNode (interface id 0x8bcf832e). The slot names are ours.
class cIFloorGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8bcf832e;
    virtual void Initialize(bool raised) = 0;                                       // 3 (0x2ef160)
    virtual void InitializeDefault() = 0;                                           // 4 (0x2ef140)
    // UNKNOWN: 5 is the shared empty body 0x140fe0; what it stands for is not known.
    virtual void UnidentifiedSlot5() = 0;
    virtual void SetGrid(int32_t level, int32_t width, int32_t height) = 0;          // 6 (0x2f0320)
    virtual void SetThickness(bool thick) = 0;                                      // 7 (0x2f02e0)
    virtual void AddTiles(const FloorTileMask *tiles, const char *name, uint32_t orientation) = 0; // 8 (0x2f0220)
    virtual void RemoveTiles(const FloorTileMask *tiles) = 0;                       // 9 (0x2ef960)
    virtual void SetTileHeight(const int32_t *corner, float height) = 0;            // 10 (0x2efc60)
    virtual void Clear() = 0;                                                       // 11 (0x2edf60)
    virtual void Update() = 0;                                                      // 12 (0x2f1bc0)
    virtual cITerrainData *GetTerrainData() = 0;                                    // 13 (0x2ecf90)
    virtual void MarkTilesChanged(const std::vector<FloorTileMask> *tiles) = 0;     // 14 (0x2ef410)
    virtual void ClearChanged() = 0;                                                // 15 (0x2edfd0)
};

class cFloorGeometryNode : public virtual cIFloorGeometryNode, public nGZSceneGraph::cGeometryNode, public cITerrainData {
public:
    static constexpr size_t kSize = 0x1a0;
    static constexpr uint32_t kTypeId = 0x8bcf8334; // the type-info record's word (also the COM class id)
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kVertexStride = 0x28;

    // 0x2ec310 (thiscall, ret 4: the most-derived flag): the cGeometryNode part, then the members in order. Both
    // user-provided: defaulted ones lose the virtual bases' vtordisps.
    cFloorGeometryNode();
    // 0x2ec890: the members in reverse order, then ~cGeometryNode.
    ~cFloorGeometryNode() override;

    // 0x2eefc0 (cdecl; the COM director's factory): a new node's cIFloorGeometryNode face, uncounted. The original
    // tests its allocation for null; ours uses the throwing operator new, so it never returns null.
    static cIFloorGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x2ef820: no out, false; kIid the +0x194 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIGeometryNode ----
    // 34 (0x2edb30): the collision shape (unless thick), the indices, the built state emptied (the device buffers too,
    // with hardware processing), the elements, the device buffers (hardware, with subsets); the listeners told and asked.
    void Rebuild() override;

    // ---- the persist face (+8) ----
    // 3: the shared body 0x2ef8a0 (not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x2f1b20): {"cFloorGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x2f1ee0): this type info, then cGeometryNode's Write

    // ---- cIGeometryRender (+0x40) ----
    bool IsSupported(uint32_t what) override; // 3 (0x2eeed0): with software processing the declaration, made once
    // 7 (0x2eef60): with software processing element `index` drawn from `first` at Render's first index.
    void Begin(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint32_t first) override;
    // 8 (0x2f17a0): with software processing the element's subset copied into the context's dynamic arrays (a lifted
    // subset 0.75 higher, field by field at the format's offsets) and drawn; the first vertex (0xffffffff when the
    // element's name has no subset). Else cGeometryNode's.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t hardware, uint32_t flag) override;

    // ---- cITerrainData (+0x12c) ----
    void GetGrid(const float **vertices, const float **normals, const float **texcoords, int32_t *columnStride,
                 int32_t *rowStride) override; // 3 (0x2ef0d0) eax-ignored: leftover out pointer (as cITerrainData)
    void GetCellsBound(const int32_t *cells, nGZCompGeom::BoundBox *bound) override;  // 4 (0x2ef040)
    void GetBound(nGZCompGeom::BoundBox *bound) override; // 5 (0x2ef0b0) eax-ignored: leftover out pointer (as cITerrainData)

    // ---- cIFloorGeometryNode (+0x194) ----
    // 3: the vertex format made once (position, normal, two texture coordinates), the node reset, the world's bounds,
    // the z range the level's.
    void Initialize(bool raised) override;
    void InitializeDefault() override; // 4: Initialize(false), through the face
    void UnidentifiedSlot5() override {}
    // 6: the height grid for a level of width x height tiles: the corners and the tile centres, flat at 0.
    void SetGrid(int32_t level, int32_t width, int32_t height) override;
    // 7: thick: the level's whole grid as the collision shape; else the subsets compacted and everything rebuilt.
    void SetThickness(bool thick) override;
    void AddTiles(const FloorTileMask *tiles, const char *name, uint32_t orientation) override; // 8: per named quadrant
    void RemoveTiles(const FloorTileMask *tiles) override;                                       // 9: per named quadrant
    // 10: the corner (x, y, level) moved to `height`: the triangles that touch it, the grid, the tile centres around it
    // (to the ground's height), and with a thick shape its vertex and the triangles to refit.
    void SetTileHeight(const int32_t *corner, float height) override;
    void Clear() override;  // 11: the flags, both maps, the node reset and the element resources released
    void Update() override; // 12: the thick shape refitted; anything changed rebuilt
    cITerrainData *GetTerrainData() override { return this; } // 13
    // 14: every element whose subset holds one of the named quadrants marked changed (the high byte of mPrepared).
    void MarkTilesChanged(const std::vector<FloorTileMask> *tiles) override;
    void ClearChanged() override; // 15: every element's changed byte cleared

    // ---- the helpers (thiscall, no slots) ----
    void BuildShape();         // 0x2ecfa0: the collision shape from every subset's vertices
    void BuildElements();      // 0x2ed3e0: one element per subset, the subset names, the z range
    void MakeDeviceBuffers();  // 0x2edcb0: the static vertex and index buffers made and filled
    void CompactSubsets();     // 0x2edff0: the free triangles squeezed out of every subset
    void RebuildIndices();     // 0x2ee460: every subset's indices, its live vertices in order
    void BuildThickShape();    // 0x2ee7c0: the lifted subsets plus the level's whole grid as the collision shape
    void ValidateIndices();    // 0x2f1c30: every index checked against its element and the vertex count
    // 0x2f1d40 (ret 0xc; `this` unused): the pattern's corners for a triangle turned by `orientation` (1, 2, 4, 8).
    void DetailCorners(uint16_t orientation, const FloorTriangle *triangle, nGZCompGeom::Vec3 *out);
    void RemoveTile(const FloorTriangle *triangle);                                   // 0x2efa00
    void AddTile(const FloorTriangle *triangle, const char *name, uint32_t orientation); // 0x2f0710
    void StoreWorldBounds(nTSWorld::cIWorldDB *world); // the world's box as the bounds (inlined into Initialize in the original)

    bool mRaised = false;                  // +0x130
    int32_t mLevel;                        // +0x134 (not initialised; SetGrid sets it)
    bool mThick = false;                   // +0x138
    bool mTilesChanged = false;            // +0x139 set by AddTile and RemoveTile
    bool mHeightsChanged = false;          // +0x13a set by SetTileHeight
    bool mSubsetsChanged = false;          // +0x13b a subset added or dropped
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat;              // +0x13c
    std::map<std::string, cFloorSubset, cGeometryNameLess> mSubsetMap;                 // +0x140 (nodes 0x58)
    std::map<FloorTriangle, std::string> mTiles;                                       // +0x148 (nodes 0x34)
    nGZSceneGraph::cGeometryNodeRef<nGZCompGeom::cITriangleSetShape> mShape;                       // +0x150
    std::set<int32_t, std::less<int32_t>, GZServiceAllocator<int32_t>> mChangedTriangles; // +0x154
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexDeclarationDX> mDeclaration;  // +0x15c
    bool mDynamic = true;                  // +0x160 software vertex processing (the constructor sets it)
    uint32_t mIndexBase;                   // +0x164 Render's first index for Begin (not initialised)
    std::vector<FloorGridPoint> mGrid;     // +0x168 corners and centres, two per (column, row)
    std::vector<FloorTexcoord> mTexcoords; // +0x174 the grid's light-map coordinates
    int32_t mColumnStride = 0;             // +0x180
    int32_t mRowStride = 0;                // +0x184
    float mMinZ = 0.0f;                    // +0x188
    float mMaxZ = 0.0f;                    // +0x18c
};

// The RVA hooks' entry points (src/hook/tables/cFloorGeometryNode.cpp): `this` as the game's bodies take it (the object;
// +8 the persist face, +0x40 the render face, +0x12c the terrain data face, +0x194 this class's interface).
struct cFloorGeometryNodeAdapters {
    using Self = cFloorGeometryNode;
    static constexpr int kPersistOffset = 0x08;
    static constexpr int kRenderOffset = 0x40;
    static constexpr int kTerrainOffset = 0x12c;
    static constexpr int kFaceOffset = 0x194;
    static Self *FromFace(void *face, int offset)
    {
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) - offset));
    }
    // A vtordisp thunk's adjustment: the face moved by the word before it.
    static void *Adjusted(void *face) { return static_cast<uint8_t *>(face) - *reinterpret_cast<const int32_t *>(static_cast<uint8_t *>(face) - 4); }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);          // 0x2ec310
    static void __fastcall Destruct(Self *self, void *);                                  // 0x2ec890
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);         // 0x2ecf10
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);  // 0x2ef820
    static void __fastcall Rebuild(Self *self, void *);                                   // 0x2edb30
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x2f1b20
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);  // 0x2f1ee0
    static bool __fastcall IsSupported(void *face, void *, uint32_t what);                // 0x2eeed0
    static void __fastcall Begin(void *face, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                 uint32_t first);                                         // 0x2eef60
    static uint32_t __fastcall Render(void *face, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                      uint32_t hardware, uint32_t flag);                  // 0x2f17a0
    static void __fastcall GetGrid(void *face, void *, const float **vertices, const float **normals,
                                   const float **texcoords, int32_t *columnStride, int32_t *rowStride); // 0x2ef0d0 eax-ignored: leftover out pointer
    static void __fastcall GetCellsBound(void *face, void *, const int32_t *cells, nGZCompGeom::BoundBox *bound); // 0x2ef040
    static void __fastcall GetBound(void *face, void *, nGZCompGeom::BoundBox *bound); // 0x2ef0b0 eax-ignored: leftover out pointer
    static void __fastcall Initialize(void *face, void *, uint32_t raised);               // 0x2ef160
    static void __fastcall InitializeDefault(void *face, void *);                         // 0x2ef140
    static void __fastcall SetGrid(void *face, void *, int32_t level, int32_t width, int32_t height); // 0x2f0320
    static void __fastcall SetThickness(void *face, void *, uint32_t thick);              // 0x2f02cf (the slot entry: vtordisp, then the body)
    static void __fastcall AddTiles(void *face, void *, const FloorTileMask *tiles, const char *name,
                                    uint32_t orientation);                                // 0x2f0220
    static void __fastcall RemoveTiles(void *face, void *, const FloorTileMask *tiles);   // 0x2ef960
    static void __fastcall SetTileHeight(void *face, void *, const int32_t *corner, float height); // 0x2efc4d (the slot entry: vtordisp, then the body)
    static void __fastcall Clear(void *face, void *);                                     // 0x2edf60
    static void __fastcall Update(void *face, void *);                                    // 0x2f1bc0
    static cITerrainData *__fastcall GetTerrainData(void *face, void *);                  // 0x2ecf86 (the slot entry: vtordisp, then the body)
    static void __fastcall MarkTilesChanged(void *face, void *, const std::vector<FloorTileMask> *tiles); // 0x2ef410
    static void __fastcall ClearChanged(void *face, void *);                              // 0x2edfc6 (the slot entry: vtordisp, then the body)
    static void __fastcall BuildShape(Self *self, void *);                                // 0x2ecfa0
    static void __fastcall BuildElements(Self *self, void *);                             // 0x2ed3e0
    static void __fastcall MakeDeviceBuffers(Self *self, void *);                         // 0x2edcb0
    static void __fastcall CompactSubsets(Self *self, void *);                            // 0x2edff0
    static void __fastcall RebuildIndices(Self *self, void *);                            // 0x2ee460
    static void __fastcall BuildThickShape(Self *self, void *);                           // 0x2ee7c0
    static void __fastcall ValidateIndices(Self *self, void *);                           // 0x2f1c30
    static void __fastcall DetailCorners(Self *self, void *, uint32_t orientation, const FloorTriangle *triangle,
                                         nGZCompGeom::Vec3 *out);                         // 0x2f1d40
    static void __fastcall RemoveTile(Self *self, void *, const FloorTriangle *triangle); // 0x2efa00
    static void __fastcall AddTile(Self *self, void *, const FloorTriangle *triangle, const char *name,
                                   uint32_t orientation);                                 // 0x2f0710
};

} // namespace nTSSG

#pragma warning(pop)
