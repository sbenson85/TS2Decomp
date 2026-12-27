#pragma once
// nTSSG::cCurvedPoolGeometryNode (lane 261207b, world-lot WL-B2a): the geometry node of the lot's curved pool corners.
// Its sources are pool ids (cWorldCurvedPool's). Each id added gives parts filed by name (BuildPoolParts: the pool wall
// and its top; BuildWallParts: the wall mask, twice) and, for its curved wall, a subset name filed under the wall's
// segment, which the manager (sg/cCurvedPoolManager.h) looks up to rebind that wall's material.
//
//   class cCurvedPoolGeometryNode : public cICurvedPoolGeometryNode, public cBaseGeometryNode
//
//   +0x000 the cICurvedPoolGeometryNode face (vtable 0xdb888c, 8 slots)
//   +0x004 .. +0x137 the cBaseGeometryNode part (node vtable 0xdb88b0, 56 slots; persist face +0xc, vbptr +0x34)
//   +0x138 parts by name, +0x140 names by pool id, +0x148 subset name by wall segment, +0x150 wall segment by name,
//   +0x158 the shared vertex format; +0x15c the vtordisp, +0x160 the virtual base cISGResource
//
// Rebuild 0x316870 and the helpers it calls are the image's one copy shared with the rug and terrain cutout nodes
// (sg/LotPartGeometry.h), reached through our vtables and never hooked.
#include "compgeom/CompGeom.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "gz/cVertexFormat.h"
#include "rz/cRZRefCount.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryNode.h"
#include "sg/cLightingManager.h" // SegmentLess
#include "world/WorldStructureQueries.h" // WallSegment

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nGZSceneGraph {
class cIShape;
} // namespace nGZSceneGraph

namespace nTSSG {

struct CurvedPoolRecord;

// 0x329f70 (cdecl): `v` moved to the nearest whole or half step (a fraction of exactly a quarter rounds down, three
// quarters up). The curved pool and terrain cutout builders snap their wall vertices to the tile grid with it.
float __cdecl SnapToHalf(float v);

using nGZCompGeom::BoundBox;
using worldstructure::WallSegment;

// The order of the wall segment maps (the lighting manager's).
struct CurvedWallSegmentLess {
    bool operator()(const WallSegment &a, const WallSegment &b) const
    {
        return cLightingManager::SegmentLess(&a.from.x, &b.from.x);
    }
};

// nTSSG::cICurvedPoolGeometryNode (interface id 0x916df103; names ours).
class cICurvedPoolGeometryNode : public cIGeometryNode {
public:
    static constexpr uint32_t kIid = 0x916df103;
    // 4 (ret 4): every part pool `id` added dropped, with its names and wall segments.
    virtual void RemoveSource(int32_t id) = 0;
    // 5 (ret 8): the names of the parts pool `id` added appended to `out`; true when `out` is not empty.
    virtual bool ListSubsetNames(int32_t id, GeometrySubsetNames *out) = 0;
    // 6 (ret 8): the subset name filed for wall `segment` into `out`; false (and `out` untouched) when there is none.
    virtual bool FindSegmentName(const WallSegment &segment, GZServiceString *out) = 0;
    // 7 (ret 0xc): pool `id`'s curved wall as a segment between two tiles, and the wall shape it is drawn with.
    virtual void GetWallSegment(int32_t id, WallSegment *segment, nGZSceneGraph::cIShape **shape) = 0;
};

class cCurvedPoolGeometryNode : public cICurvedPoolGeometryNode, public cBaseGeometryNode {
public:
    // cCurvedPoolGeometryNode::cCurvedPoolGeomPart (vtable 0xdb8870, 0x94 bytes): one piece of a pool's geometry, a
    // cRZUnknown held by value in the node's part map (never counted or released). The terrain cutout part's layout.
    class cCurvedPoolGeomPart : public cRZUnknown {
    public:
        static constexpr uint32_t kVTable = 0xdb8870;
        static constexpr size_t kSize = 0x94;

        // 0x3274d0: the vectors empty and cleared, no indices, an empty box, no format.
        cCurvedPoolGeomPart();
        // 0x327350 (ret 4): member-wise, the count copied too, the format counted.
        cCurvedPoolGeomPart(const cCurvedPoolGeomPart &other);
        // 0x315810 (shared): the format released, then the members in reverse.
        ~cCurvedPoolGeomPart() override;
        cCurvedPoolGeomPart &operator=(const cCurvedPoolGeomPart &) = delete;

        LotGeometryVectors mBuffers;    // +0x08
        std::vector<uint16_t> mIndices; // +0x6c
        BoundBox mBox;                  // +0x78 (made empty: FLT_MAX mins, -FLT_MAX maxes)
        nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x90

        uint32_t VertexCount() const { return uint32_t(mBuffers.mPositions.size()); }
    };

    static constexpr size_t kSize = 0x164;
    static constexpr uint32_t kTypeId = 0x916df106;
    static constexpr uint32_t kVersion = 1;
    static constexpr const char *kWallShape = "poolShapeWall_wall_poolshape_shpe";
    static constexpr const char *kTopShape = "poolShapeWall_top_poolshape_shpe";
    static constexpr const char *kLightMapShape = "poolShapeWall_lightMap_poolshape_shpe";
    static constexpr const char *kMaskShape = "poolShapeMask_root_rot_shpe";
    static constexpr const char *kMaskStencil = "poolshapemask_maskstencil";
    static constexpr const char *kNameFormat = "%s_sub[%s]_0x%X"; // a part's name: material, subset, pool id

    // 0x3275f0 (ret 4: the most-derived flag). User-provided: MSVC gives the virtual base its vtordisp only then.
    cCurvedPoolGeometryNode();
    // 0x327850: the members in reverse, then the cBaseGeometryNode part.
    ~cCurvedPoolGeometryNode() override;

    // 0x329ba0 (cdecl): a new node, uncounted, as its +0 face.
    static cICurvedPoolGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x329c20 (ret 8): no out, false; kIid the +0 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }   // +0: 0x3166b0 (add ecx, 4)
    uint32_t Release() override { return cGeometryNode::Release(); } // +0: 0x317940 (add ecx, 4)

    // ---- cICurvedPoolGeometryNode (+0) ----
    // 3 (0x327af0, ret 4): `source` is the pool id. An id not filed yet: the format made when missing, then both
    // builders. The original's return register is whatever the last call left; we answer true.
    bool AddSource(void *source) override;
    void RemoveSource(int32_t id) override;                                          // 4 (0x329c90)
    bool ListSubsetNames(int32_t id, GeometrySubsetNames *out) override;             // 5 (0x32a020)
    bool FindSegmentName(const WallSegment &segment, GZServiceString *out) override; // 6 (0x32a650)
    // 7 (0x3299a0): the wall shape found, then the segment from the pool's tile and direction, both ends on level -1
    // (an unknown direction: -1, -1 to -1, -1 on level 0).
    void GetWallSegment(int32_t id, WallSegment *segment, nGZSceneGraph::cIShape **shape) override;

    // ---- cGeometryNode (+4) ----
    void Rebuild() override; // 34 (0x316870, shared)

    // ---- the persist face (+0xc) ----
    // 3 (Read): the shared body 0x2ef8a0 (not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x32a720): {"cCurvedPoolGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x32a810): this type info, then cGeometryNode's Write

    // ---- the helpers (no slots) ----
    // 0x329810: when there is no format, the formats manager builds one (stream 0: position and normal, three floats;
    // texture coordinates 0 to 2, two floats) into mFormat.
    void EnsureVertexFormat();
    // 0x316700, 0x316a00, 0x317720, 0x3176c0 (shared with the rug and cutout; sg/LotPartGeometry.h).
    void PassParts(uint32_t *vertexTotal, uint32_t *indexTotal);
    void MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal);
    void FillVertices(cCurvedPoolGeomPart *part, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i);
    void FillIndices(const cCurvedPoolGeomPart *part, uint16_t *indices, uint32_t i);

    // 0x328010 (thiscall on the +0 face, ret 4): pool `id`'s wall and top parts, from the wall, top and light-map
    // shapes. The wall's third texture set is its light-map place: each vertex takes one of the four wall segments
    // around the corner by its light-map shape's v, and that segment's light-map rectangle. Both parts filed by name
    // under the id, and the wall part's name under its first segment (both ways).
    __declspec(noinline) void BuildPoolParts(int32_t id);
    // 0x327b50 (thiscall on the +0 face, ret 4): pool `id`'s wall mask part, snapped to the ground, filed twice: under
    // its material's name and under the mask stencil's.
    __declspec(noinline) void BuildWallParts(int32_t id);
    // 0x329480 and 0x329050 (thiscall on the +0 face, ret 0xc; `this` unread): `shape`'s geometry turned to the pool's
    // direction and placed on the ground at its tile, into `part` (positions, normals, the first texture set in all
    // three, the indices and the box). The wall's is a level up, each vertex then snapped to the half-tile grid and
    // dropped onto the ground there. A shape without geometry leaves `part` alone.
    __declspec(noinline) void PlacePoolPart(const CurvedPoolRecord *pool, nGZSceneGraph::cIShape *shape,
                                            cCurvedPoolGeomPart *part);
    __declspec(noinline) void PlaceWallPart(const CurvedPoolRecord *pool, nGZSceneGraph::cIShape *shape,
                                            cCurvedPoolGeomPart *part);

    // +0x138, ordered without case
    std::map<std::string, cCurvedPoolGeomPart, cGeometryNameLess> mParts;
    std::multimap<int32_t, std::string> mNames;                          // +0x140 pool id -> part name
    std::map<WallSegment, std::string, CurvedWallSegmentLess> mSegmentNames; // +0x148 wall -> subset name
    std::map<std::string, WallSegment, cGeometryNameLess> mNameSegments; // +0x150 subset name -> wall
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x158
};

using cCurvedPoolGeomPart = cCurvedPoolGeometryNode::cCurvedPoolGeomPart;

// The RVA hooks' entry points (src/hook/tables/cCurvedPoolGeometryNode.cpp).
struct cCurvedPoolGeometryNodeAdapters {
    using Self = cCurvedPoolGeometryNode;
    using Part = cCurvedPoolGeomPart;
    static Self *FromPersist(void *face)
    {
        uint8_t *const node = static_cast<uint8_t *>(face) - nGZSceneGraph::cGeometryNodeAdapters::kPersistOffset;
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(node));
    }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);            // 0x3275f0
    static void __fastcall Destruct(Self *self, void *);                                    // 0x327850
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);           // 0x327ac0
    static cICurvedPoolGeometryNode *__cdecl Create();                                      // 0x329ba0
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);    // 0x329c20
    static bool __fastcall AddSource(Self *self, void *, void *source);                     // 0x327af0
    static void __fastcall RemoveSource(Self *self, void *, int32_t id);                    // 0x329c90
    static bool __fastcall ListSubsetNames(Self *self, void *, int32_t id, GeometrySubsetNames *out); // 0x32a020
    static bool __fastcall FindSegmentName(Self *self, void *, const WallSegment *segment,
                                           GZServiceString *out);                           // 0x32a650
    static void __fastcall GetWallSegment(Self *self, void *, int32_t id, WallSegment *segment,
                                          nGZSceneGraph::cIShape **shape);                  // 0x3299a0; eax-ignored: the leftover segment pointer, unread by CreateWall
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x32a720
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);    // 0x32a810
    static void __fastcall EnsureVertexFormat(Self *self, void *);                          // 0x329810
    static Part *__fastcall ConstructPart(Part *self, void *);                              // 0x3274d0
    static Part *__fastcall CopyPart(Part *self, void *, const Part *other);                // 0x327350
};

} // namespace nTSSG

#pragma warning(pop)
