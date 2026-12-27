#pragma once
// nTSSG::cFloorThicknessGeometryNode (lane 261208u, world-lot WL-FL1b): the geometry node that draws the edges of one
// level's floor, the vertical strips that give it its thickness. Each floor triangle added to it is kept as a piece (a
// strip under each of the triangle's three edges) in the subset named by its pattern; a rebuild draws only the strips
// under the floor's outline, the edges that an odd number of its triangles have. Standalone shape:
//
//   class cFloorThicknessGeometryNode : public virtual cIFloorThicknessGeometryNode, public nGZSceneGraph::cGeometryNode
//
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h): its vtables 0xdb70f0 (+0), 0xdb71c0 (+8, persist),
//                    0xdb71e0 (+0x14, resource), 0xdb7218 (+0x40, render)
//   +0x12c the level, +0x130 the vertex format, +0x134 the subsets (by name), +0x13c the tiles (triangle -> subset name)
//   +0x144 the outline's edges, +0x14c changed since Update
//   +0x150 the vtordisp, +0x154 the virtual base cIFloorThicknessGeometryNode (vtable 0xdb7240)
//   +0x158 the vtordisp, +0x15c the virtual base cISGResource (vtable 0xdb7268)
//
// The class is final: its factory 0x2f3b70 is the constructor's only caller and the deleting destructor the destructor's
// only one.
#include "compgeom/CompGeom.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZRefCount.h"
#include "sg/cFloorGeometryNode.h" // FloorTriangle, FloorTileMask, cGeometryNameLess
#include "sg/cGeometryNode.h"
#include "sg/cLightingManager.h" // SegmentLess
#include "world/WorldIterators.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace nTSWorld {
class cIWorldDB;
}

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nTSSG {

// One vertex of a floor edge strip (0x20 bytes).
struct FloorThicknessVertex {
    float pos[3];    // +0x00
    float normal[3]; // +0x0c
    float uv[2];     // +0x18
};
static_assert(sizeof(FloorThicknessVertex) == 0x20, "FloorThicknessVertex size");

// An edge of the floor: its two end points, ordered as OrderEdge leaves them.
struct FloorEdge {
    worlditer::PointCoord point[2];
};
static_assert(sizeof(FloorEdge) == 0x18, "FloorEdge size");

struct FloorEdgeLess {
    bool operator()(const FloorEdge &a, const FloorEdge &b) const
    {
        return cLightingManager::SegmentLess(&a.point[0].x, &b.point[0].x);
    }
};

// One floor triangle's strips (0x1ac bytes, vtable 0xdb70d4): under each of the triangle's three edges a quad from the
// ground down to 0.15 below it.
class cFloorTilePiece : public cRZUnknown {
public:
    static constexpr size_t kSize = 0x1ac;

    // 0x2f29a0 (thiscall, ret 8): the strips of `triangle` on `level`, at the ground's height.
    cFloorTilePiece(const FloorTriangle *triangle, int32_t level);
    // slot 3 (the scalar deleting destructor 0x2f2fb0): nothing of its own to release.
    ~cFloorTilePiece() override = default;

    // 0x2f4230 (cdecl): `in` turned a quarter turn in the ground plane: (in.y, -in.x, 0).
    static nGZCompGeom::Vec3 *__cdecl Perpendicular(nGZCompGeom::Vec3 *out, const nGZCompGeom::Vec3 *in);

    FloorThicknessVertex mVertices[3][4]; // +0x008 per edge: the two ends, then the two ends dropped
    uint16_t mIndices[3][6];              // +0x188 per edge: the quad's two triangles, from 0
};
static_assert(sizeof(cFloorTilePiece) == cFloorTilePiece::kSize, "cFloorTilePiece size");

// A subset (0x20 bytes, the value of the +0x134 map): one pattern's pieces and what the last rebuild drew of them.
struct cFloorThicknessSubset {
    std::vector<FloorThicknessVertex> mVertices;                                        // +0x00
    std::vector<uint16_t> mIndices;                                                     // +0x0c
    std::map<FloorTriangle, nGZSceneGraph::cGeometryNodeRef<cFloorTilePiece>> mPieces; // +0x18 (nodes 0x20)
};
static_assert(sizeof(cFloorThicknessSubset) == 0x20, "cFloorThicknessSubset size");

// nTSSG::cIFloorThicknessGeometryNode (interface id 0x4c4c96a0). The slot names are ours.
class cIFloorThicknessGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c4c96a0;
    virtual void Initialize() = 0;                                          // 3 (0x2f3c00)
    virtual void SetLevel(int32_t level) = 0;                               // 4 (0x2f4740)
    virtual void AddTiles(const FloorTileMask *tiles, const char *name) = 0; // 5 (0x2f4680)
    virtual void RemoveTiles(const FloorTileMask *tiles) = 0;               // 6 (0x2f4330)
    virtual void Clear() = 0;                                               // 7 (0x2f3420)
    virtual void Update() = 0;                                              // 8 (0x2f4f70)
};

class cFloorThicknessGeometryNode : public virtual cIFloorThicknessGeometryNode, public nGZSceneGraph::cGeometryNode {
public:
    static constexpr size_t kSize = 0x160;
    static constexpr uint32_t kTypeId = 0x6c4c96b3; // the type-info record's word (also the COM class id)
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kVertexStride = 0x20;

    // 0x2f2750 (thiscall, ret 4: the most-derived flag). Both user-provided: defaulted ones lose the virtual bases'
    // vtordisps.
    cFloorThicknessGeometryNode();
    // 0x2f2dc0: the members in reverse order, then ~cGeometryNode.
    ~cFloorThicknessGeometryNode() override;

    // 0x2f3b70 (cdecl; the COM director's factory): a new node's cIFloorThicknessGeometryNode face, uncounted. The
    // original tests its allocation for null; ours uses the throwing operator new, so it never returns null.
    static cIFloorThicknessGeometryNode *__cdecl Create();
    static uint32_t __cdecl ClassId(); // 0x2f3be0: kTypeId

    // 0x2f41a0 (cdecl): the edge from `ends[0]` to `ends[1]` with its ends in one order whichever way round they came:
    // the higher level first, then the lower x, then the lower y.
    static FloorEdge *__cdecl OrderEdge(FloorEdge *out, const FloorEdge *ends);

    // ---- cIGZUnknown (every face) ----
    // 0x2f4280: no out, false; kIid the +0x154 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIGeometryNode ----
    // 34 (0x2f3080): the outline and the subsets' strips, the built state emptied, the elements and (with anything to
    // draw) the device buffers; the listeners told and asked.
    void Rebuild() override;

    // ---- the persist face (+8) ----
    // 3: the shared body 0x2ef8a0 (not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override; // 4 (0x2f4ed0): {"cFloorThicknessGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x2f5280): this type info, then cGeometryNode's Write

    // ---- cIFloorThicknessGeometryNode (+0x154) ----
    // 3: the vertex format made once (position, normal, texture coordinate), the node reset, the world's bounds.
    void Initialize() override;
    // 4: not hooked. Its body 0x2f4740 is folded with other classes' setters (the thunk 0x2f472c is in five vtables).
    void SetLevel(int32_t level) override;
    void AddTiles(const FloorTileMask *tiles, const char *name) override; // 5: AddPiece per named quadrant
    void RemoveTiles(const FloorTileMask *tiles) override;                // 6: RemovePiece per named quadrant
    void Clear() override;  // 7: unchanged, both maps emptied (not the edges), the node reset, the resources released
    void Update() override; // 8: if changed, rebuilt

    // ---- the helpers (thiscall, no slots) ----
    // 0x2f3000: AddSubset for every subset in name order; the render info's element count.
    void BuildSubsets(int32_t *vertexBase, int32_t *indexBase);
    // 0x2f3200: the static vertex and index buffers made and filled; a failure resets the node.
    void BuildArrays(int32_t vertexCount, int32_t indexCount);
    void Regenerate();                                      // 0x2f3480: the outline from the tiles, then every subset
    void BuildSubsetGeometry(cFloorThicknessSubset *subset); // 0x2f3540: the subset's vertices and indices anew
    // 0x2f35c0: a subset with something to draw gets its name entry and element; the running totals move on.
    void AddSubset(const char *name, const cFloorThicknessSubset *subset, uint32_t *elementIndex, int32_t *vertexBase,
                   int32_t *indexBase);
    // 0x2f3880: one element and its record.
    void AddElement(const char *name, uint32_t elementIndex, uint32_t vertexBase, uint32_t indexBase, uint32_t vertexCount,
                    uint32_t indexCount, const nGZCompGeom::BoundBox *box);
    // 0x2f3e50: the piece's strips under those of the tile's edges that are on the outline.
    void AppendPiece(cFloorThicknessSubset *subset, const worlditer::TileCoordQuadrant *tile, const cFloorTilePiece *piece);
    // 0x2f3ff0 and 0x2f4020 (`this` unused by the first): copied to *cursor, which moves past them; the vertices field
    // by field at the format's offsets.
    void CopyIndices(uint8_t **cursor, const std::vector<uint16_t> *indices);
    void CopyVertices(uint8_t **cursor, const std::vector<FloorThicknessVertex> *vertices);
    void RemovePiece(const FloorTriangle *triangle);                 // 0x2f43d0
    void AddPiece(const FloorTriangle *triangle, const char *name); // 0x2f4780
    // 0x2f4fa0: each of the triangle's edges taken off the outline if on it, else put on.
    void ToggleEdges(const FloorTriangle *triangle);
    void ValidateIndices(); // 0x2f5170: every index checked against its element and the vertex count
    void StoreWorldBounds(nTSWorld::cIWorldDB *world); // the world's box as the bounds (inlined into Initialize in the original)

    int32_t mLevel = -1;                                                        // +0x12c
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat;       // +0x130
    std::map<std::string, cFloorThicknessSubset, cGeometryNameLess> mSubsetMap; // +0x134 (nodes 0x48)
    std::map<FloorTriangle, std::string> mTiles;                                // +0x13c (nodes 0x34)
    std::set<FloorEdge, FloorEdgeLess> mEdges;                                  // +0x144 (nodes 0x28)
    bool mChanged = false;                                                      // +0x14c
};

// The RVA hooks' entry points (src/hook/tables/cFloorThicknessGeometryNode.cpp): `this` as the game's bodies take it
// (the object; +8 the persist face, +0x154 this class's interface).
struct cFloorThicknessGeometryNodeAdapters {
    using Self = cFloorThicknessGeometryNode;
    static constexpr int kPersistOffset = 0x08;
    static constexpr int kFaceOffset = 0x154;
    static Self *FromFace(void *face, int offset)
    {
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) - offset));
    }

    static cFloorTilePiece *__fastcall PieceConstruct(cFloorTilePiece *self, void *, const FloorTriangle *triangle,
                                                      int32_t level);                                         // 0x2f29a0
    static cFloorTilePiece *__fastcall PieceDeletingDestruct(cFloorTilePiece *self, void *, uint32_t flags); // 0x2f2fb0

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);         // 0x2f2750
    static void __fastcall Destruct(Self *self, void *);                                 // 0x2f2dc0
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);        // 0x2f2f80
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out); // 0x2f4280
    static void __fastcall Rebuild(Self *self, void *);                                  // 0x2f3080
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x2f4ed0
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);        // 0x2f5280
    // The face slots are hooked at the bodies the vtordisp thunks jump to, so `face` is already adjusted.
    static void __fastcall Initialize(void *face, void *);                                      // 0x2f3c00
    static void __fastcall AddTiles(void *face, void *, const FloorTileMask *tiles, const char *name); // 0x2f4680
    static void __fastcall RemoveTiles(void *face, void *, const FloorTileMask *tiles);          // 0x2f4330
    static void __fastcall Clear(void *face, void *);                                            // 0x2f3420
    static void __fastcall Update(void *face, void *);                                           // 0x2f4f70
    static void __fastcall BuildSubsets(Self *self, void *, int32_t *vertexBase, int32_t *indexBase);  // 0x2f3000
    static void __fastcall BuildArrays(Self *self, void *, int32_t vertexCount, int32_t indexCount);   // 0x2f3200
    static void __fastcall Regenerate(Self *self, void *);                                             // 0x2f3480
    static void __fastcall BuildSubsetGeometry(Self *self, void *, cFloorThicknessSubset *subset);     // 0x2f3540
    static void __fastcall AddSubset(Self *self, void *, const char *name, const cFloorThicknessSubset *subset,
                                     uint32_t *elementIndex, int32_t *vertexBase, int32_t *indexBase); // 0x2f35c0
    static void __fastcall AddElement(Self *self, void *, const char *name, uint32_t elementIndex, uint32_t vertexBase,
                                      uint32_t indexBase, uint32_t vertexCount, uint32_t indexCount,
                                      const nGZCompGeom::BoundBox *box); // 0x2f3880
    static void __fastcall AppendPiece(Self *self, void *, cFloorThicknessSubset *subset,
                                       const worlditer::TileCoordQuadrant *tile, const cFloorTilePiece *piece); // 0x2f3e50
    static void __fastcall CopyIndices(Self *self, void *, uint8_t **cursor, const std::vector<uint16_t> *indices); // 0x2f3ff0
    static void __fastcall CopyVertices(Self *self, void *, uint8_t **cursor,
                                        const std::vector<FloorThicknessVertex> *vertices);         // 0x2f4020
    static void __fastcall RemovePiece(Self *self, void *, const FloorTriangle *triangle);          // 0x2f43d0
    static void __fastcall AddPiece(Self *self, void *, const FloorTriangle *triangle, const char *name); // 0x2f4780
    static void __fastcall ToggleEdges(Self *self, void *, const FloorTriangle *triangle);          // 0x2f4fa0
    static void __fastcall ValidateIndices(Self *self, void *);                                     // 0x2f5170
};

} // namespace nTSSG

#pragma warning(pop)
