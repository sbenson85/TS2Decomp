#pragma once
// nTSSG::cPoolGeometryNode (lane 261207h, world-lot WL-B2b): the geometry node of the lot's straight pools. It draws
// the water surface (one subset), three layers under it and a ceiling-coloured floor layer, and keeps a height field
// that ripples when the water is disturbed (the manager, sg/cPoolManager.h, drives it).
//
//   class cPoolGeometryNode : public virtual cIPoolGeometryNode, public cBaseGeometryNode
//
//   +0x000 .. +0x133 the cBaseGeometryNode part (node vtable 0xdba0a0, 56 slots; persist face +8)
//   +0x134 the parts, +0x140 the height field, +0x144 the one before it, +0x148 .. +0x163 the ripple state
//   +0x164 the vtordisp, +0x168 the virtual base cIPoolGeometryNode (vtable 0xdba204)
//   +0x16c the vtordisp, +0x170 the virtual base cISGResource
//
// Method names are ours.
#include "compgeom/CompGeom.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZRefCount.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryNode.h"
#include "sg/cIPoolGeometryNode.h"
#include "world/WorldIterators.h" // PointCoord
#include "world/cWorldDB.h"       // WorldTile

#include <cstdint>
#include <unordered_map>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nTSSG {

using nGZCompGeom::BoundBox;

// nTSSG::cHeightField (vtable 0xdba06c, 0x3c bytes; not the global cHeightField of the common pool water): the water
// heights of a grid of quarter-tile cells, which cells hold water, and the cell of every surface vertex.
class cHeightField : public cRZRefCount {
public:
    int32_t mWidth = 0;             // +0x08
    int32_t mHeight = 0;            // +0x0c
    std::vector<float> mHeights;    // +0x10
    std::vector<char> mWet;         // +0x1c 1 where a surface vertex sits
    std::vector<int32_t> mVertexCells; // +0x28 per surface vertex, its cell
    float mCellSize = 1.0f;         // +0x34
    float mCellsPerUnit = 1.0f;     // +0x38
};
static_assert(sizeof(cHeightField) == 0x3c, "cHeightField size");

class cPoolGeometryNode : public virtual cIPoolGeometryNode, public cBaseGeometryNode {
public:
    // cPoolGeometryNode::cPoolGeomPart (0xb4 bytes): one subset's geometry, held counted by the node.
    class cPoolGeomPart : public cRZUnknown {
    public:
        static constexpr size_t kSize = 0xb4;
        cPoolGeomPart(); // 0x3509e0: everything empty, an empty box

        uint32_t VertexCount() const { return uint32_t(mBuffers.mPositions.size()); }

        LotGeometryVectors mBuffers;    // +0x08
        std::vector<uint16_t> mIndices; // +0x6c
        BoundBox mBox;                  // +0x78
        std::unordered_map<int32_t, int32_t> mVertexByHash; // +0x90 position hash -> vertex
        nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0xb0
    };
    using PartRef = nGZSceneGraph::cGeometryNodeRef<cPoolGeomPart>;

    static constexpr size_t kSize = 0x174;
    static constexpr uint32_t kTypeId = 0x4f46c335;
    static constexpr uint32_t kVersion = 1;
    static constexpr int kLayerCount = 3;

    // 0x350be0 (ret 4: the most-derived flag). User-provided: the virtual bases keep their vtordisps only then.
    cPoolGeometryNode();
    // 0x350e80: the height fields (the older first), the parts, then the cBaseGeometryNode part.
    ~cPoolGeometryNode() override;

    // 0x3539e0 (cdecl): the class id the COM director files Create under.
    static uint32_t __cdecl ClassId() { return kTypeId; }

    // 0x353970 (cdecl): a new node's cIPoolGeometryNode face, uncounted.
    static cIPoolGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x353d10: no out, false; kIid the interface face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIPoolGeometryNode ----
    void Load() override { Rebuild(); }                                           // 3 (0x353f77)
    void Update(float seconds) override;                                          // 4 (0x353f40)
    void Disturb(float x, float y, float amount, int32_t level) override;         // 5 (0x352200)
    void MarkDirty() override { mRippling = false; }                              // 6 (0x353e39)

    // ---- cGeometryNode ----
    // 34 (0x3523d0): the built state and the parts dropped, the pools built again (BuildPools), the device buffers
    // filled, then only the surface part is kept (the ripples redraw it); the listeners told and asked.
    void Rebuild() override;

    // ---- the persist face (+8) ----
    void Read(ifaces::cIGZPersistReader *reader) override;   // 3: the shared body 0x2ef8a0 (not hooked)
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x353e70)
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x354250)

    // ---- the ripples ----
    void Step(float seconds);     // 0x353fa0: whole thirtieths of a second simulated, the rest kept
    void Simulate(float seconds); // 0x354000: one step of the wave equation; at rest the fields are dropped
    void WriteSurface();          // 0x352840: the surface vertices' heights and normals written to the device
    void BuildGrid();             // 0x352b90: the height fields over the surface part's box
    void MarkWetCells(int32_t width, int32_t height); // 0x3539f0 (ret 8; neither read)

    // ---- the geometry ----
    // 0x3531b0 (ret 8): the surface, layer and ceiling parts of every pool room, filed as subsets and kept in mParts.
    void BuildPools(uint32_t *vertexTotal, uint32_t *indexTotal);
    void AddSurfaceTile(const nTSWorld::WorldTile *tile, cPoolGeomPart *part);            // 0x3511d0
    void AddLayerTile(const nTSWorld::WorldTile *tile, cPoolGeomPart *part, uint32_t layer); // 0x351790
    void SetLayerTexCoords(cPoolGeomPart *part);                   // 0x351be0: the layer's edge fades at the walls
    // 0x352f00: one quad over the node's bounds, filed as subset `*groups`.
    void AddCeilingLayer(uint32_t *groups, uint32_t *vertexTotal, uint32_t *indexTotal);
    void EnsureSurfaceFormat(cPoolGeomPart *part);                 // 0x353900: position and normal
    void EnsureLayerFormat(cPoolGeomPart *part);                   // 0x353890: position and texture coordinates
    // 0x354200 (cdecl): the point halfway along an edge, on its first end's level.
    static worlditer::PointCoord __cdecl Midpoint(const worlditer::PointCoord *edge);

    void MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal); // 0x3525f0
    void FillIndices(cPoolGeomPart *part, uint16_t *indices, uint32_t i); // 0x353bc0
    void FillVertices(cPoolGeomPart *part, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i); // 0x353c20

    std::vector<PartRef> mParts;                              // +0x134 (after a build: the surface part)
    nGZSceneGraph::cGeometryNodeRef<cHeightField> mGrid;      // +0x140
    nGZSceneGraph::cGeometryNodeRef<cHeightField> mPrevious;  // +0x144
    float mTime = 0.0f;           // +0x148 seconds not simulated yet
    bool mRippling = false;       // +0x14c
    float mWaveSpeed = 30.0f;     // +0x150
    float mDamping = 0.01f;       // +0x154
    float mDampingScale = 100.0f; // +0x158
    float mRestEnergy = 0.01f;    // +0x15c
    float mDisturbScale = 0.25f;  // +0x160

private:
    static void CheckLayout(); // never called
};

using cPoolGeomPart = cPoolGeometryNode::cPoolGeomPart;

// The RVA hooks' entry points (src/hook/tables/cPoolGeometryNode.cpp).
struct cPoolGeometryNodeAdapters {
    static cPoolGeometryNode *__fastcall Construct(cPoolGeometryNode *self, void *, uint32_t mostDerived); // 0x350be0
};

} // namespace nTSSG

#pragma warning(pop)
