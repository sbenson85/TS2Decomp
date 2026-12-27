#pragma once
// nTSSG::cRugGeometryNode (lane 261207a, world-lot WL-B1a): the geometry node of one lot level's rugs. Each rug object
// added to it gives one part per texture page: BuildTriangles (0x316e30) lays the model's triangles out by light-map page
// and AddSource files each page as a part named "<material>_sub[<subset>]_0x<object>_page<page>". Rebuild merges every
// part into one vertex and index buffer pair. The manager (sg/cRugManager.h) owns one node per level.
//
//   class cRugGeometryNode : public cIRugGeometryNode, public cBaseGeometryNode
//
// The twin of cTerrainCutoutObjectGeometryNode, with the same layout (+0x138 the parts by name, +0x140 the names by
// source, +0x148 the vertex format, vtordisp +0x14c, virtual base +0x150); the bodies the two share are in
// sg/LotPartGeometry.h. The factory 0x317630 is the constructor's only caller.
#include "compgeom/CompGeom.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZRefCount.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryNode.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

class cRZString;
namespace worldmath {
struct TileQuadrant;
}
namespace ifaces {
class cTSObject;
}
namespace nGZSceneGraph {
class cIShape;
} // namespace nGZSceneGraph

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nTSSG {

class cILightMapManager;

// nTSSG::cIRugGeometryNode (interface id 0x2f5e4edc; method names ours). Sources are cTSObjects.
class cIRugGeometryNode : public cIGeometryNode {
public:
    static constexpr uint32_t kIid = 0x2f5e4edc;
    // 4 (ret 4): every part `source` added dropped, with its names.
    virtual void RemoveSource(void *source) = 0;
    // 5 (ret 8): the names of the parts `source` added appended to `out`; true when `out` is not empty.
    virtual bool ListSubsetNames(void *source, GeometrySubsetNames *out) = 0;
};

class cRugGeometryNode : public cIRugGeometryNode, public cBaseGeometryNode {
public:
    // cRugGeometryNode::cRugGeomPart (RTTI: nested in the node; 0x94 bytes): one source's triangles of one texture page,
    // held by value in the node's part map. Two sets of texture coordinates, unlike the cutout's part.
    class cRugGeomPart : public cRZUnknown {
    public:
        static constexpr size_t kSize = 0x94;

        cRugGeomPart();
        cRugGeomPart(const cRugGeomPart &other); // member-wise, the format counted
        ~cRugGeomPart() override;
        cRugGeomPart &operator=(const cRugGeomPart &) = delete;

        LotGeometryVectors mBuffers;    // +0x08: positions, normals, texture coordinates 0 and 1
        std::vector<uint16_t> mIndices; // +0x6c
        nGZCompGeom::BoundBox mBox;     // +0x78 (made empty: FLT_MAX mins, -FLT_MAX maxes)
        nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x90

        uint32_t VertexCount() const { return uint32_t(mBuffers.mPositions.size()); }
    };

    static constexpr size_t kSize = 0x154;
    static constexpr uint32_t kTypeId = 0x2f5e4ee0; // also the class id the manager creates it by
    static constexpr uint32_t kVersion = 1;
    static constexpr const char *kNameFormat = "%s_sub[%s]_0x%X_page%d"; // material, subset, source address, page

    // 0x3153b0 (thiscall, ret 4: the most-derived flag). User-provided: MSVC gives the virtual base its vtordisp only then.
    cRugGeometryNode();
    // 0x3158f0: the format released, the name and part maps, then the cBaseGeometryNode part.
    ~cRugGeometryNode() override;

    // 0x317630 (cdecl): a new node, uncounted, as its +0 face.
    static cIRugGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x317870 (ret 8): no out, false; kIid the +0 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }   // +0: 0x3166b0
    uint32_t Release() override { return cGeometryNode::Release(); } // +0: 0x317940

    // ---- cIRugGeometryNode (+0) ----
    // 3 (0x315bd0, ret 4): nothing for a null source, a source already added or one without a model name. Else the
    // model "<name>TexInfo" is looked up, the object's own shape gives the subset and material names, BuildTriangles lays
    // the model's triangles out by page, and each page becomes a part (an existing name kept and appended to). The
    // original leaves its return register unset and no caller reads it; false for a null source here, else true.
    bool AddSource(void *source) override;
    void RemoveSource(void *source) override; // 4: 0x317970, shared with the cutout
    // 5 (0x317bf0, ret 8): as the cutout's.
    bool ListSubsetNames(void *source, GeometrySubsetNames *out) override;

    // ---- cGeometryNode (+4) ----
    void Rebuild() override; // 34: 0x316870, shared

    // ---- the persist face (+0xc) ----
    // 3 (Read): the shared body 0x2ef8a0 (not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                // 4 (0x318280): {"cRugGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x318360)

    // ---- the helpers (thiscall, no slots) ----
    // 0x3175a0: when there is no format, the formats manager builds one (stream 0: positions and normals, three floats;
    // texture coordinates 0 and 1, two floats) into mFormat.
    void EnsureVertexFormat();
    // The bodies shared with the cutout (sg/LotPartGeometry.h).
    void PassParts(uint32_t *vertexTotal, uint32_t *indexTotal);                                    // 0x316700
    void MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal);                              // 0x316a00
    void FillVertices(cRugGeomPart *part, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i); // 0x317720
    void FillIndices(const cRugGeomPart *part, uint16_t *indices, uint32_t i);                      // 0x3176c0

    // 0x316c30 (cdecl): the source's model name into *out: its attribute 0 (or, when 0, its definition's field), plus
    // one, as an entry of string table 0x85 in the source's group, blanks trimmed. False (out empty) when both are 0.
    __declspec(noinline) static bool __cdecl ModelName(cRZString *out, ifaces::cTSObject *source);
    // 0x316e30 (thiscall on the +0 face, ret 0x14; `this` unused): `shape`'s geometry placed by the model's world
    // transform, appended to `vertices` (positions, normals, its first texture coordinates into both sets, indices) and
    // laid on the floor under `source`: every vertex dropped to the ground (level 0) or to the floor of the source's
    // level, raised kDeckLift on a deck foundation. Each triangle (three indices from `i`) is filed under the light-map
    // page of the floor quadrant at its centre (`triangles`: page -> i, `pages`: the pages used), and each of its vertices
    // on a corner of that quadrant's triangle takes the corner's light-map coordinates as its second set. Nothing for a
    // shape without geometry.
    __declspec(noinline) void BuildTriangles(void *source, nGZSceneGraph::cIShape *shape, cRugGeomPart *vertices,
                                             std::unordered_multimap<uint32_t, uint32_t> *triangles,
                                             std::set<uint32_t> *pages);

    // The light-map coordinates of a floor quadrant's triangle, in the order worlditer::TileTriangle visits its points:
    // the outer edge's two tile corners, then the tile's centre.
    struct QuadrantUVs {
        float point[3][2]; // [0], [1]: the edge's corners (set for sides 0-3 only); [2]: the centre
    };
    // 0x316d60 (cdecl): `tile`'s light-map rectangle (the manager's GetFloorUV, its answer ignored) as the coordinates of
    // the quadrant's triangle; `side` is the quadrant's bit number (0: x edge at the low corner, 1: the high y edge,
    // 2: the high x edge, 3: the low y edge).
    __declspec(noinline) static void __cdecl QuadrantTriangleUVs(const worldmath::TileQuadrant *tile, uint32_t side,
                                                                 cILightMapManager *lights, QuadrantUVs *out);

    std::map<std::string, cRugGeomPart, cGeometryNameLess> mParts; // +0x138, ordered without case
    std::multimap<const void *, std::string> mNames;               // +0x140: source -> part name
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x148
};

using cRugGeomPart = cRugGeometryNode::cRugGeomPart;

// The RVA hooks' entry points (src/hook/tables/cRugGeometryNode.cpp): `this` as the game's bodies take it.
struct cRugGeometryNodeAdapters {
    using Self = cRugGeometryNode;
    static Self *FromPersist(void *face)
    {
        uint8_t *const node = static_cast<uint8_t *>(face) - nGZSceneGraph::cGeometryNodeAdapters::kPersistOffset;
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(node));
    }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);                 // 0x3153b0
    static void __fastcall Destruct(Self *self, void *);                                         // 0x3158f0
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);                // 0x315ba0
    static cIRugGeometryNode *__cdecl Create();                                                  // 0x317630
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);         // 0x317870
    static bool __fastcall AddSource(Self *self, void *, void *source);                          // 0x315bd0
    static void __fastcall RemoveSource(Self *self, void *, void *source);                       // 0x317970
    static bool __fastcall ListSubsetNames(Self *self, void *, void *source, GeometrySubsetNames *out); // 0x317bf0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out);  // 0x318280
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);         // 0x318360
    static void __fastcall EnsureVertexFormat(Self *self, void *);                               // 0x3175a0
};

} // namespace nTSSG

#pragma warning(pop)
