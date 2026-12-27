#pragma once
// nTSSG::cLightSnowGeometryNode (lane 261127m, scenegraph SG-SNOW): the geometry node that draws the lot's snow and its
// light-mapped floors. It builds, per light-map image, a group of textured triangles over the lot's quadrants (the ground
// as a grid, the snow-covered tiles, the floor tiles), then one draw element per group. Standalone shape:
//
//   class cLightSnowGeometryNode : public virtual cILightSnowGeometryNode, public nGZSceneGraph::cGeometryNode
//
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h; node vtable 0xdb861c)
//   +0x12c the vertex format (position, texture coordinates), +0x130 its software declaration
//   +0x134 software vertex processing (set by the constructor), +0x138 the level, +0x13c / +0x140 the ground grid strides
//   +0x144 the groups (map<int, Group>), +0x14c the subset names (map<string, int>), +0x154 the last software draw's first
//   index
//   +0x158 the vtordisp, +0x15c the virtual base cILightSnowGeometryNode (vtable 0xdb876c, 9 slots)
//   +0x160 the vtordisp, +0x164 the virtual base cISGResource (vtable 0xdb8794)
//
// The vbtable (+0x30, 0xdb87f8) lists cISGResource first (cGeometryNode's vbptr is reused), then this class's interface;
// MSVC gives that layout from the declaration below. The class is final: its factory 0x325890 is the constructor's only
// caller and the deleting destructor the destructor's only one.
//
// Its RTTI names nTSSG::cIGeometryNode as the interface's base, as cMergedGeometryNode's does, but this interface's slots
// 3 and 4 are not cIMergedGeometryNode's (src/sg/cMergedGeometryNode.h), so the two cannot share that declaration; ours
// derives from cIGZUnknown directly and the vtable is the same.
#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cVertexFormat.h"
#include "rz/GameAllocator.h"
#include "sg/cBaseGeometryNode.h" // cGeometryNameLess, GeometrySubsetNames
#include "sg/cGeometryNode.h"
#include "world/WorldTileMath.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nTSSG {

// nTSSG::cILightSnowGeometryNode (interface id 0xb230f329). The slot names are ours; cGeometryNode's own names (Prepare,
// GetSubsetNames) are avoided.
class cILightSnowGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb230f329;
    virtual void PrepareFormat() = 0;                             // 3 (0x325d40)
    virtual void Slot4() = 0;                                     // 4: does nothing (the shared empty body 0x140fe0)
    virtual void ClearGroups() = 0;                               // 5 (0x3257d5)
    virtual void Generate() = 0;                                  // 6 (0x3267b0)
    virtual void SetLevel(int32_t level) = 0;                     // 7 (0x326070)
    virtual bool ListSubsetNames(GeometrySubsetNames *out) = 0;   // 8 (0x326360)
};

// One vertex of the snow geometry (20 bytes: the position, then the light map's texture coordinates).
struct LightSnowVertex {
    float x, y, z;
    float u, v;
};
static_assert(sizeof(LightSnowVertex) == 0x14, "LightSnowVertex size");

// The groups' vertex list: growth copies (there is no move in the game's vector, so a type with only user copies keeps
// that). The allocator is the game's service heap.
struct LightSnowVertexList : std::vector<LightSnowVertex, GZServiceAllocator<LightSnowVertex>> {
    using Base = std::vector<LightSnowVertex, GZServiceAllocator<LightSnowVertex>>;
    LightSnowVertexList() = default;
    LightSnowVertexList(const LightSnowVertexList &other) : Base(other) {}
    LightSnowVertexList &operator=(const LightSnowVertexList &other)
    {
        Base::operator=(other);
        return *this;
    }
};

// A group (0x1c bytes, the value of the +0x144 map): the triangles drawn with one light-map image.
struct LightSnowGroup {
    LightSnowVertexList mVertices;  // +0x00
    std::vector<uint16_t> mIndices; // +0x0c
    bool mFlag = false;             // +0x18 (never read or written past the constructor)
};
static_assert(sizeof(LightSnowGroup) == 0x1c, "LightSnowGroup size");

class cLightSnowGeometryNode : public virtual cILightSnowGeometryNode, public nGZSceneGraph::cGeometryNode {
public:
    static constexpr size_t kSize = 0x168;
    static constexpr uint32_t kTypeId = 0xb230f32e; // the type-info record's word
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kSubsetFormat = 0xdb8804; // the subset names' format text "subsetSnowLight_%d"
    static constexpr uint32_t kGroundKey = 0;          // the ground grid's group
    static constexpr uint32_t kFloorKey = 1;           // the floor tiles' group
    static constexpr uint32_t kVertexStride = 0x14;

    // 0x323620 (thiscall, ret 4: the most-derived flag): the cGeometryNode part, then the members in order. Both
    // user-provided: defaulted ones lose the virtual bases' vtordisps.
    cLightSnowGeometryNode();
    // 0x3238e0: the maps (+0x14c, +0x144), the declaration, the format, then ~cGeometryNode (0xa3e320).
    ~cLightSnowGeometryNode() override;

    // 0x325890 (cdecl; the COM director's factory): a new node's cILightSnowGeometryNode face, uncounted (null when the
    // allocation fails).
    static cILightSnowGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x325f70: no out, false; kIid the +0x15c face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIGeometryNode ----
    // 34 (0x324270): the built state emptied (the device buffers too, with hardware processing), the elements made, the
    // device buffers filled (hardware processing, with groups); the listeners told and asked.
    void Rebuild() override;

    // ---- the persist face (+8) ----
    // 3: the shared body shared_vf_2ef8a0 (not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x3266d0): {"cLightSnowGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x326930): this type info, then cGeometryNode's Write

    // ---- cIGeometryRender (+0x40) ----
    // 3: the shared body shared_vf_320720 (not hooked). With software processing the software declaration of mFormat,
    // made once on the current device; else cGeometryNode's.
    bool IsSupported(uint32_t what) override;
    // 7 (0x325830): with software processing element `index` drawn from `first` at the last software draw's first index;
    // else cGeometryNode's.
    void Begin(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint32_t first) override;
    // 8 (0x3260b0): with software processing the element's group copied into the context's dynamic arrays and drawn
    // (0xffffffff when the element's name has no group); the first vertex. Else cGeometryNode's.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t hardware, uint32_t flag) override;

    // ---- cILightSnowGeometryNode (+0x15c) ----
    // 3 (0x325d40): the vertex format made once (position, texture coordinates), the node reset, the world's bounds.
    void PrepareFormat() override;
    void Slot4() override {}
    void ClearGroups() override;  // 5 (0x3257d5): both maps emptied
    // 6 (0x3267b0): the node reset and the groups emptied (slot 5, through the face); level 0: the ground grid, its
    // indices, the snow (only the snow-covered quadrants) and the floors; another level: every quadrant's snow.
    void Generate() override;
    void SetLevel(int32_t level) override { mLevel = level; } // 7 (0x326070)
    // 8 (0x326360): per subset name, an entry appended to `out` with the name and the group's key; whether `out` is not
    // empty (also for entries it held before).
    bool ListSubsetNames(GeometrySubsetNames *out) override;

    // ---- the helpers (thiscall, no slots) ----
    void BuildElements();                 // 0x323a30: one element per group, the subset names, the bounds
    void BuildGround();                   // 0x3243e0: group 0's vertices, a grid over the lot on mLevel
    void BuildSnowTiles(bool snowOnly);   // 0x324840 (ret 4): a triangle per outside quadrant, grouped by light map
    void BuildFloorTiles();               // 0x324ea0: a triangle per floor quadrant, into group 1
    void BuildGroundIndices();            // 0x325910: group 0's triangles, per quadrant of the grid
    void MakeDeviceBuffers();             // 0x325490: the static vertex and index buffers made and filled
    void ValidateIndices();               // 0x326810: every index checked against its element and the vertex count
    void StoreWorldBounds(nTSWorld::cIWorldDB *world); // inline in PrepareFormat and BuildElements: the world's box as the bounds

    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat;              // +0x12c
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexDeclarationDX> mDeclaration;  // +0x130
    bool mSoftware = true;                    // +0x134 the constructor sets it; nothing clears it
    int32_t mLevel = 0;                       // +0x138
    int32_t mStrideX = 0;                     // +0x13c the ground grid's vertices per column (x)
    int32_t mStrideY = 0;                     // +0x140 and per row (y)
    std::map<int32_t, LightSnowGroup> mGroups; // +0x144 (nodes 0x30): light-map key -> group
    std::map<std::string, int32_t, cGeometryNameLess> mSubsetNames; // +0x14c (nodes 0x2c): subset name -> key
    uint32_t mIndexBase;                      // +0x154 Render's first index for Begin (not initialised)
};

// The RVA hooks' entry points (src/hook/tables/cLightSnowGeometryNode.cpp): `this` as the game's bodies take it (the
// object; +8 for the persist face, +0x40 for the render face, +0x15c for this class's interface).
struct cLightSnowGeometryNodeAdapters {
    using Self = cLightSnowGeometryNode;
    static constexpr int kPersistOffset = 0x08;
    static constexpr int kRenderOffset = 0x40;
    static constexpr int kFaceOffset = 0x15c;
    static Self *FromFace(void *face, int offset)
    {
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) - offset));
    }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);          // 0x323620
    static void __fastcall Destruct(Self *self, void *);                                  // 0x3238e0
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);         // 0x3239f0
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);  // 0x325f70
    static void __fastcall Rebuild(Self *self, void *);                                   // 0x324270
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x3266d0
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);  // 0x326930
    static void __fastcall Begin(void *face, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                 uint32_t first);                                         // 0x325830
    static uint32_t __fastcall Render(void *face, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                      uint32_t hardware, uint32_t flag);                  // 0x3260b0
    static void __fastcall PrepareFormat(void *face, void *);                             // 0x325d40
    // 0x3257d5: the slot's only entry (no separate thunk); it takes the face and applies the vtordisp at face - 4 itself.
    static void __fastcall ClearGroups(void *face, void *);
    static void __fastcall Generate(void *face, void *);                                  // 0x3267b0
    static void __fastcall SetLevel(void *face, void *, int32_t level);                   // 0x326070
    static bool __fastcall ListSubsetNames(void *face, void *, GeometrySubsetNames *out); // 0x326360
    static void __fastcall BuildElements(Self *self, void *);                             // 0x323a30
    static void __fastcall BuildGround(Self *self, void *);                               // 0x3243e0
    static void __fastcall BuildSnowTiles(Self *self, void *, uint32_t snowOnly);         // 0x324840
    static void __fastcall BuildFloorTiles(Self *self, void *);                           // 0x324ea0
    static void __fastcall BuildGroundIndices(Self *self, void *);                        // 0x325910
    static void __fastcall MakeDeviceBuffers(Self *self, void *);                         // 0x325490
    static void __fastcall ValidateIndices(Self *self, void *);                           // 0x326810
};

} // namespace nTSSG

#pragma warning(pop)
