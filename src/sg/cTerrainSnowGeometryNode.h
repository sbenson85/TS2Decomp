#pragma once
// nTSSG::cTerrainSnowGeometryNode (lanes 261211v WL-4Sa, 261212b WL-4Sb): the geometry node that draws the lot's
// terrain snow mesh. Generate (slot 7, WL-4Sb) builds a single ground-grid vertex/index mesh (mGround) with snapped
// boundary vertices, wall snow ridges, smoothed normals, corner arcs, and curved-pool arcs; BuildElements splits it
// into two draw elements ("subsetSnowTerrain_0" and "subsetSnowTerrain_1") drawn through the render context's dynamic
// arrays (mSoftware = true by default) or through static device buffers. Standalone shape:
//
//   class cTerrainSnowGeometryNode : public virtual cITerrainSnowGeometryNode, public nGZSceneGraph::cGeometryNode
//
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h): its vtables 0xdb830c (+0), 0xdb83dc (+8, persist),
//                    0xdb83fc (+0x14, resource), 0xdb8434 (+0x40, render)
//   +0x12c the vertex format (position, normal, two texture coordinates), +0x130 its software declaration
//   +0x134 software vertex processing (set by the constructor), +0x138 the subset map (map<string, TerrainSnowGroup>)
//   +0x140 the ground snow mesh (TerrainSnowGroup: vertices, indices, flag)
//   +0x15c mPinnedVertices (set<uint32_t>, node size 0x14), +0x164 mPendingIndices (vector<uint16_t>)
//   +0x170 Render's first index for Begin
//   +0x174 the vtordisp, +0x178 the virtual base cITerrainSnowGeometryNode (vtable 0xdb845c, 9 slots)
//   +0x17c the vtordisp, +0x180 the virtual base cISGResource (vtable 0xdb8484)
//
// The vbtable (+0x30, 0xdb84e8) lists cISGResource first (cGeometryNode's vbptr is reused), then this class's
// interface; MSVC gives that layout from the declaration below. The class is final: its factory 0x320810 is the
// constructor's only caller and the deleting destructor the destructor's only one.
//
// Part 1 (WL-4Sa) holds the full 6-vtable class, factory, constructor/destructors, QueryInterface, persistence,
// Rebuild/BuildElements/MakeDeviceBuffers, render slots, Initialize, Clear, and GetVertices. Part 2 (WL-4Sb,
// src/sg/cTerrainSnowGeometryBuild.cpp) implements Generate (slot 7, 0x321f3c) and all snow-mesh builder helpers.
#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "gz/cVertexFormat.h"
#include "rz/GameAllocator.h"
#include "sg/cBaseGeometryNode.h" // cGeometryNameLess
#include "sg/cGeometryNode.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace worldmath {
struct TileQuadrant;
}

namespace nTSSG {

struct CurvedPoolRecord;

// One terrain snow vertex (0x28 bytes): position, normal, and two texture coordinates.
struct TerrainSnowVertex {
    float pos[3];    // +0x00
    float normal[3]; // +0x0c
    float uv0[2];    // +0x18
    float uv1[2];    // +0x20
};
static_assert(sizeof(TerrainSnowVertex) == 0x28, "TerrainSnowVertex size");

// The mesh's vertex list: growth copies (the game's vector uses GZServiceAllocator).
struct TerrainSnowVertexList : std::vector<TerrainSnowVertex, GZServiceAllocator<TerrainSnowVertex>> {
    using Base = std::vector<TerrainSnowVertex, GZServiceAllocator<TerrainSnowVertex>>;
    TerrainSnowVertexList() = default;
    TerrainSnowVertexList(const TerrainSnowVertexList &other) : Base(other) {}
    TerrainSnowVertexList &operator=(const TerrainSnowVertexList &other)
    {
        Base::operator=(other);
        return *this;
    }
};

// A terrain snow mesh group (0x1c bytes; destructor 0x31c760): vertices, 16-bit indices, and a flag byte.
struct TerrainSnowGroup {
    ~TerrainSnowGroup();            // 0x31c760: destroys mIndices, then frees mVertices through GZServiceAllocator
    TerrainSnowVertexList mVertices; // +0x00
    std::vector<uint16_t> mIndices;  // +0x0c
    // UNKNOWN: initialised to false in cTerrainSnowGeometryNode::cTerrainSnowGeometryNode (0x31c5a0, at +0x158);
    // never read or written by any cTerrainSnowGeometryNode method (including Generate and all WL-4Sb builders;
    // parallel to LightSnowGroup::mFlag).
    bool mUnidentified18 = false;    // +0x18
};
static_assert(sizeof(TerrainSnowGroup) == 0x1c, "TerrainSnowGroup size");

// nTSSG::cITerrainSnowGeometryNode (interface id 0xb224ec27). The slot names are ours.
class cITerrainSnowGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb224ec27;
    virtual void Initialize() = 0;                // 3 (0x3216be -> 0x3216d0)
    // UNKNOWN: slot 4 is the shared empty body 0x140fe0 (ret 0); its purpose is not known.
    virtual void UnidentifiedSlot4() = 0;         // 4 (0x25f51d -> 0x140fe0)
    // UNKNOWN: slot 5 is the shared empty body 0x300a0 (ret 4); its argument and purpose are not known.
    virtual void UnidentifiedSlot5(uint32_t) = 0; // 5 (0x258684 -> 0x300a0)
    virtual void Clear() = 0;                     // 6 (0x31fac0 -> 0x31fad0)
    virtual void Generate() = 0;                  // 7 (0x321f3c -> 0x321f50, WL-4Sb)
    virtual void GetVertices(const TerrainSnowVertex **vertices, int32_t *columnStride,
                             int32_t *rowStride) = 0; // 8 (0x321627) eax-ignored: leftover rowStride out-pointer
};

class cTerrainSnowGeometryNode : public virtual cITerrainSnowGeometryNode, public nGZSceneGraph::cGeometryNode {
public:
    static constexpr size_t kSize = 0x184;
    static constexpr uint32_t kTypeId = 0xb224ec22; // the type-info record's word (also the COM class id)
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kVertexStride = sizeof(TerrainSnowVertex);

    // 0x31c5a0 (thiscall, ret 4: the most-derived flag): the cGeometryNode part, then the members in order. Both
    // user-provided: defaulted ones lose the virtual bases' vtordisps.
    cTerrainSnowGeometryNode();
    // 0x31c830: the members in reverse order, then ~cGeometryNode (0xa3e320).
    ~cTerrainSnowGeometryNode() override;

    // 0x320810 (cdecl; the COM director's factory): a new node's cITerrainSnowGeometryNode face, uncounted.
    static cITerrainSnowGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x321b60: no out, false; kIid the +0x178 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIGeometryNode ----
    // 34 (0x31f0f0): the built state emptied (the device buffers too, when !mSoftware), BuildElements,
    // MakeDeviceBuffers (when !mSoftware && !mSubsetMap.empty()); listeners notified and asked.
    void Rebuild() override;

    // ---- the persist face (+8) ----
    // 3: the shared body 0x2ef8a0 (not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x321e70): {"cTerrainSnowGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override;  // 5 (0x322d10): this type info, then cGeometryNode's Write

    // ---- cIGeometryRender (+0x40) ----
    // 3: the shared body 0x320720 (folded with cLightSnowGeometryNode, not hooked): with software processing the
    // declaration of mFormat, made once on the current device; else cGeometryNode's.
    bool IsSupported(uint32_t what) override;
    // 7 (0x3207b0): with software processing element `index` drawn from `first` at mIndexBase; else cGeometryNode's.
    void Begin(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint32_t first) override;
    // 8 (0x321c90): with software processing mGround's vertices and half-split indices copied into the context's
    // dynamic arrays and drawn; the first vertex returned. Else cGeometryNode's.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t hardware,
                    uint32_t flag) override;

    // ---- cITerrainSnowGeometryNode (+0x178) ----
    // 3 (0x3216d0): the vertex format made once (position, normal, two texture coordinates), the node reset, the
    // world's bounds stored.
    void Initialize() override;
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5(uint32_t) override {}
    void Clear() override;    // 6 (0x31fac0): clears mGround.mVertices and mGround.mIndices
    void Generate() override; // 7 (0x321f3c -> 0x321f50 -> 0x320890): resets node, builds ground mesh and indices
    void GetVertices(const TerrainSnowVertex **vertices, int32_t *columnStride, int32_t *rowStride) override; // 8

    // ---- the helpers (thiscall, no slots) ----
    void BuildElements();     // 0x31e9a0: two half-split elements ("subsetSnowTerrain_0", "_1") and world bounds
    void MakeDeviceBuffers(); // 0x31f260: the static vertex and index buffers made from mSubsetMap and validated
    void SetWorldBox(const nGZCompGeom::BoundBox &box);
    void StoreWorldBounds(nTSWorld::cIWorldDB *world);

    // ---- snow-mesh builders (src/sg/cTerrainSnowGeometryBuild.cpp) ----
    void BuildGroundMesh();                                                        // 0x31f5b0
    void BuildGroundIndices();                                                     // 0x320890 (tail of Generate 0x321f3c)
    void SnapBoundaryVertices(int32_t gridW, int32_t gridH);                       // 0x321f70
    bool FindEdgeBoundaryPoint(int32_t gx, int32_t gy, int32_t gridW, int32_t gridH, bool alongY,
                               float *outPos);                                     // 0x3218f0
    bool FindCornerBoundaryPoint(int32_t gx, int32_t gy, int32_t gridW, int32_t gridH,
                                 float *outPos);                                   // 0x322940
    void RaiseWallSnow(int32_t gridW);                                             // 0x322220
    void ComputeVertexNormals(int32_t gridW, int32_t gridH, std::vector<nGZCompGeom::Vec3> &outNormals); // 0x31faf0
    static void __stdcall SmoothVertexNormals(int32_t gridW, int32_t gridH,
                                              const std::vector<nGZCompGeom::Vec3> &inNormals,
                                              std::vector<nGZCompGeom::Vec3> &outNormals); // 0x320500
    void BuildCornerArcs(int32_t gridW, int32_t gridH);                            // 0x3221d0
    bool BuildCornerArc(int32_t gx, int32_t gy, int32_t gridW, int32_t gridH);     // 0x3226f0
    void BuildInnerCornerArc(const float *cornerPos, const worldmath::TileQuadrant *tile, int32_t gx, int32_t gy,
                             int32_t gridW);                                       // 0x31d110
    void BuildOuterCornerArc(const float *cornerPos, const worldmath::TileQuadrant *tile, int32_t gx, int32_t gy,
                             int32_t gridW);                                       // 0x31dc30
    void BuildCurvedPoolArcs(int32_t gridW);                                       // 0x31cdc0
    void BuildCurvedPoolArc(const float *arcCenter, const float *apexPos, float startAngle,
                            int32_t gridW);                                        // 0x31c9c0
    // Quarter-circle arc center for a curved pool corner (original 0x31fa00 takes CurvedPoolRecord *this in ecx,
    // writes outCenter, and returns outCenter; callers-trapped behind ctor/dtor).
    static float *CurvedPoolArcCenter(const CurvedPoolRecord &pool, float *outCenter);

    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat;             // +0x12c
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexDeclarationDX> mDeclaration; // +0x130
    bool mSoftware = true;                                                            // +0x134
    std::map<std::string, TerrainSnowGroup, cGeometryNameLess> mSubsetMap;            // +0x138 (nodes 0x44)
    TerrainSnowGroup mGround;                                                         // +0x140 (0x1c bytes)
    // Indices of border and outside/inside boundary vertices snapped to ground height in SnapBoundaryVertices
    // (0x321f70), skipped by RaiseWallSnow (0x322220), then cleared.
    std::set<uint32_t> mPinnedVertices;                                               // +0x15c (nodes 0x14)
    std::vector<uint16_t> mPendingIndices;                                            // +0x164
    uint32_t mIndexBase = 0; // +0x170 Render's first index for Begin (uninitialised in original ctor)

private:
    void ValidateIndices(); // identical to 0x2f1c30 (cFloorGeometryNode::ValidateIndices, not hooked here)
};

// The RVA hooks' entry points (src/hook/tables/cTerrainSnowGeometryNode.cpp): `this` as the game's bodies take it (the
// object; +8 the persist face, +0x40 the render face, +0x178 this class's interface; vtordisp entries adjust by the
// word at face - 4).
struct cTerrainSnowGeometryNodeAdapters {
    using Self = cTerrainSnowGeometryNode;
    static constexpr int kPersistOffset = 0x08;
    static constexpr int kRenderOffset = 0x40;
    static constexpr int kFaceOffset = 0x178;
    static Self *FromFace(void *face, int offset)
    {
        return static_cast<Self *>(
            reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) - offset));
    }
    static void *Adjusted(void *face)
    {
        return static_cast<uint8_t *>(face) - *reinterpret_cast<const int32_t *>(static_cast<uint8_t *>(face) - 4);
    }

    // 0x31c5a0: mostDerived is unused because cTerrainSnowGeometryNode is final (factory 0x320810 always passes 1).
    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);
    static void __fastcall Destruct(Self *self, void *);                                        // 0x31c830
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);               // 0x31c990
    static void __fastcall DestructGroup(TerrainSnowGroup *self, void *);                       // 0x31c760
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);        // 0x321b60
    static void __fastcall Rebuild(Self *self, void *);                                         // 0x31f0f0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x321e70
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);        // 0x322d10
    static void __fastcall Begin(void *face, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                 uint32_t first);                                               // 0x3207b0
    static uint32_t __fastcall Render(void *face, void *, uint32_t index,
                                      nGZSceneGraph::cGeometryRenderContext *context, uint32_t hardware,
                                      uint32_t flag);                                           // 0x321c90
    static void __fastcall Initialize(void *face, void *);                                      // 0x3216d0
    static void __fastcall Clear(void *face, void *);                                           // 0x31fac0 (vtordisp)
    static void __fastcall GetVertices(void *face, void *, const TerrainSnowVertex **vertices, int32_t *columnStride,
                                       int32_t *rowStride); // 0x321627 (vtordisp) eax-ignored: leftover rowStride out-pointer
    static void __fastcall BuildElements(Self *self, void *);                                   // 0x31e9a0
    static void __fastcall MakeDeviceBuffers(Self *self, void *);                               // 0x31f260
};

} // namespace nTSSG

#pragma warning(pop)
