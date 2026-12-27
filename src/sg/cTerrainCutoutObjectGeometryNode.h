#pragma once
// nTSSG::cTerrainCutoutObjectGeometryNode (lane 261206z, world-lot WL-1): the geometry node that holds the terrain
// cutouts' dirt-pile masks. Each source object added to it gives one part: the "dirtPileMask_root_trans_shpe" shape's
// geometry carried through the object's world transform and laid on the terrain (BuildPart), filed under a name made of
// the shape's material, its subset and the object's address. Rebuild merges every part into one vertex and index buffer
// pair. The manager (sg/cTerrainCutoutObjectManager.h) owns the one node and feeds it the lot's cutout objects.
//
//   class cTerrainCutoutObjectGeometryNode : public cITerrainCutoutObjectGeometryNode, public cBaseGeometryNode
//
//   +0x000 the cITerrainCutoutObjectGeometryNode face (vtable 0xdb8cfc, 6 slots)
//   +0x004 .. +0x137 the cBaseGeometryNode part (node vtable 0xdb8d18, 56 slots; persist face +0xc, vbptr +0x34)
//   +0x138 the parts by name, +0x140 the names by source, +0x148 the shared vertex format
//   +0x14c the vtordisp, +0x150 the virtual base cISGResource
//
// MSVC gives that layout from the declaration (the interface first and non-virtual, so at +0; the virtual base and its
// vtordisp last, after this class's members, because the class has a user constructor and overrides a virtual base
// slot). The class is final in the game: its factory 0x32dfa0 is the constructor's only caller.
//
// Several of its bodies are the image's one copy shared with cRugGeometryNode (the same member layout): Rebuild 0x316870,
// RemoveSource 0x317970 and the build helpers 0x316700, 0x316a00, 0x3176c0, 0x317720; the part's deleting destructor
// 0x315b70; the draw element's 0x315a60. Those are never hooked here: ours are this class's own overrides and helpers,
// reached through our vtables, and tested through them.
#include "compgeom/CompGeom.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZRefCount.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryNode.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace ifaces {
class cTSObject;
} // namespace ifaces

namespace nGZSceneGraph {
class cIShape;
} // namespace nGZSceneGraph

namespace nTSSG {

using nGZCompGeom::BoundBox;

// nTSSG::cITerrainCutoutObjectGeometryNode (interface id 0x7188304d; names ours).
class cITerrainCutoutObjectGeometryNode : public cIGeometryNode {
public:
    static constexpr uint32_t kIid = 0x7188304d;
    // 4 (ret 4): every part `source` added dropped, with its names.
    virtual void RemoveSource(void *source) = 0;
    // 5 (ret 8): the names of the parts `source` added appended to `out`; true when `out` is not empty.
    virtual bool ListSubsetNames(void *source, GeometrySubsetNames *out) = 0;
};

class cTerrainCutoutObjectGeometryNode : public cITerrainCutoutObjectGeometryNode, public cBaseGeometryNode {
public:
    // cTerrainCutoutObjectGeometryNode::cTerrainCutoutObjectGeomPart (RTTI: nested in the node; vtable 0xdb8ce0, 0x94
    // bytes): one source's geometry, a cRZUnknown held by value in the node's part map (so never counted or released:
    // its slots are the cRZUnknown bodies, and slot 3 the deleting destructor 0x315b70 shared with the rug's part). Same
    // layout as cMergedGeometryPiece, with the vertex format in place of the source.
    class cTerrainCutoutObjectGeomPart : public cRZUnknown {
    public:
        static constexpr uint32_t kVTable = 0xdb8ce0;
        static constexpr size_t kSize = 0x94;

        // Built inline by AddSource: the vectors empty and cleared, no indices, an empty box, no format.
        cTerrainCutoutObjectGeomPart();
        // 0x32cec0 (thiscall, ret 4): member-wise, the count copied too (always 0 in the map), the format counted.
        cTerrainCutoutObjectGeomPart(const cTerrainCutoutObjectGeomPart &other);
        // 0x315810: the format released, then the members in reverse.
        ~cTerrainCutoutObjectGeomPart() override;
        cTerrainCutoutObjectGeomPart &operator=(const cTerrainCutoutObjectGeomPart &) = delete;

        LotGeometryVectors mBuffers;    // +0x08: positions, normals, texture coordinates 0 (BuildPart fills those three)
        std::vector<uint16_t> mIndices; // +0x6c
        BoundBox mBox;                  // +0x78 (made empty: FLT_MAX mins, -FLT_MAX maxes)
        nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x90 the node's format, counted

        uint32_t VertexCount() const { return uint32_t(mBuffers.mPositions.size()); }
    };

    static constexpr size_t kSize = 0x154;
    static constexpr uint32_t kTypeId = 0x71883050;
    static constexpr uint32_t kVersion = 1;
    static constexpr const char *kNameFormat = "%s_sub[%s]_0x%X"; // a part's name: material, subset, source address
    static constexpr const char *kMaskShape = "dirtPileMask_root_trans_shpe"; // the scene node AddSource takes

    // 0x32d040 (thiscall, ret 4: the most-derived flag). User-provided: MSVC gives the virtual base its vtordisp only then.
    cTerrainCutoutObjectGeometryNode();
    // 0x32d1d0: the format released, the name and part maps, then the cBaseGeometryNode part.
    ~cTerrainCutoutObjectGeometryNode() override;

    // 0x32dfa0 (cdecl): a new node, uncounted, as its +0 face.
    static cITerrainCutoutObjectGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x32e020 (ret 8): no out, false; kIid the +0 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }   // +0: 0x3166b0 (add ecx, 4)
    uint32_t Release() override { return cGeometryNode::Release(); } // +0: 0x317940 (add ecx, 4)

    // ---- cITerrainCutoutObjectGeometryNode (+0) ----
    // 3 (0x32d310, ret 4): false for a null source; a source already added answers true. Else the format made when missing (EnsureVertexFormat), the mask shape found (FindSceneNode), its first
    // subset binding's name and material (shape slot 54, the cursor's Get twice: both reads the same binding), the
    // material's name (the material manager's slot 33 for that index), a part built (BuildPart) and filed under
    // "<material>_sub[<subset>]_0x<source>" in both maps (neither overwrites an entry already there); true.
    bool AddSource(void *source) override;
    // 4 (0x317970, shared with the rug): every name `source` filed has its part erased, then the names.
    void RemoveSource(void *source) override;
    // 5 (0x32e080, ret 8): per name `source` filed, in order, an entry appended to `out`: its mName the name's text,
    // its mMaterial the name up to the separator ("_sub["; none found, the whole name). True when `out` is not empty
    // (also for entries it held before).
    bool ListSubsetNames(void *source, GeometrySubsetNames *out) override;

    // ---- cGeometryNode (+4) ----
    // 34 (0x316870, shared with the rug): the built state emptied, the elements made (slot 53 per part) and the bounds
    // (slot 52), the device buffers filled when there are parts; the listeners told and asked.
    void Rebuild() override;

    // ---- the persist face (+0xc) ----
    // 3 (Read): the shared body 0x2ef8a0 (not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x32e700): {"cTerrainCutoutObjectGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x32e7e0): this type info, then cGeometryNode's Write

    // ---- the helpers (thiscall, no slots) ----
    // 0x32df20: when there is no format, the formats manager builds one (stream 0: positions and normals, three floats;
    // texture coordinates 0, two floats) into mFormat.
    void EnsureVertexFormat();
    // 0x316700 (shared): slot 53 per part (its name, vertex and index counts, the format, its box), slot 52's bounds into
    // the render info and the first 24-byte record (made when missing).
    void PassParts(uint32_t *vertexTotal, uint32_t *indexTotal);
    // 0x316a00 (shared): the vertex and index buffers made, locked and filled; a failure (a char * thrown and caught
    // inside) resets the node.
    void MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal);
    // 0x317720 (shared): part `i`'s vertices copied, element by element (slot 54), into `lock` at its element's start.
    void FillVertices(cTerrainCutoutObjectGeomPart *part, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i);
    // 0x3176c0 (shared): part `i`'s indices copied as they are into `indices` at its element's first index.
    void FillIndices(const cTerrainCutoutObjectGeomPart *part, uint16_t *indices, uint32_t i);

    // 0x32da50 (thiscall on the +0 face, ret 0xc; in_effect: callers): `part` filled from `shape`'s geometry carried through
    // `source`'s world transform, each vertex snapped to the half-tile grid and set on the ground height, its box the
    // positions' extent.
    __declspec(noinline) void BuildPart(ifaces::cTSObject *source, nGZSceneGraph::cIShape *shape,
                                        cTerrainCutoutObjectGeomPart *part);

    // +0x138 (nodes 0xbc), ordered without case
    std::map<std::string, cTerrainCutoutObjectGeomPart, cGeometryNameLess> mParts;
    std::multimap<const void *, std::string> mNames; // +0x140 (nodes 0x2c): source -> part name
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x148
};

using cTerrainCutoutObjectGeomPart = cTerrainCutoutObjectGeometryNode::cTerrainCutoutObjectGeomPart;

// The RVA hooks' entry points (src/hook/tables/cTerrainCutoutObjectGeometryNode.cpp): `this` as the game's bodies take it
// (the object, +0xc for the persist face).
struct cTerrainCutoutObjectGeometryNodeAdapters {
    using Self = cTerrainCutoutObjectGeometryNode;
    using Part = cTerrainCutoutObjectGeomPart;
    static Self *FromPersist(void *face)
    {
        // cGeometryNode's persist face is its +8 (cGeometryNode sits at the object's +4, so the face at +0xc).
        uint8_t *const node = static_cast<uint8_t *>(face) - nGZSceneGraph::cGeometryNodeAdapters::kPersistOffset;
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(node));
    }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);                     // 0x32d040
    static void __fastcall Destruct(Self *self, void *);                                             // 0x32d1d0
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);                    // 0x32d2e0
    static cITerrainCutoutObjectGeometryNode *__cdecl Create();                                      // 0x32dfa0
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);             // 0x32e020
    static bool __fastcall AddSource(Self *self, void *, void *source);                              // 0x32d310
    static bool __fastcall ListSubsetNames(Self *self, void *, void *source, GeometrySubsetNames *out); // 0x32e080
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out);      // 0x32e700
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);             // 0x32e7e0
    static void __fastcall EnsureVertexFormat(Self *self, void *);                                   // 0x32df20
    static Part *__fastcall CopyPart(Part *self, void *, const Part *other);                         // 0x32cec0
};

} // namespace nTSSG

#pragma warning(pop)
