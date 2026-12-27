#pragma once
// nTSSG::cMergedGeometryNode (lane 261113d, scenegraph LT3a): a geometry node that merges named groups of source
// geometry (the lot's LotGeometryBuffers) into one vertex and index buffer pair. Standalone shape:
//
//   class cMergedGeometryNode : public virtual cIMergedGeometryNode, public cBaseGeometryNode
//   class cBaseGeometryNode : public nGZSceneGraph::cGeometryNode
//
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h; node vtable 0xdb9e34, 56 slots: 51-55 cBaseGeometryNode's)
//   +0x12c cBaseGeometryNode's bounds by name (sg/cBaseGeometryNode.h)
//   +0x134 the groups (map<string, Group>), +0x13c a map<int, string>
//   +0x144 the vtordisp, +0x148 the virtual base cIMergedGeometryNode (vtable 0xdb9f98, 6 slots)
//   +0x14c the vtordisp, +0x150 the virtual base cISGResource (vtable 0xdb9fb4)
//
// MSVC gives that layout from the declaration: the virtual bases in the order a depth-first walk meets them (this
// class's own first, so it sits below cGeometryNode's cISGResource), both with vtordisps (the class overrides
// QueryInterface and has a user constructor); the vbtable lists cISGResource first (cGeometryNode's vbptr is reused).
// The test checks the faces' offsets at run time.
//
// The class is final in the game: its factory 0x34fc20 (the COM director's) is the constructor's only caller and the
// deleting destructor the destructor's only one, so nothing derives from it.
//
// cBaseGeometryNode (slots 51-55 and the +0x12c map) is src/sg/cBaseGeometryNode.h.
#include "compgeom/CompGeom.h"
#include "sg/cBaseGeometryNode.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "sg/cGeometryNode.h"
#include "sg/cLotSkirt.h" // LotGeometryBuffers

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIShape;
} // namespace nGZSceneGraph

namespace nTSSG {

using nGZCompGeom::BoundBox;

// nTSSG::cIMergedGeometryNode (interface id 0x8fd79c0b; its base nTSSG::cIGeometryNode is in sg/cBaseGeometryNode.h).
// Names are ours.
class cIMergedGeometryNode : public cIGeometryNode {
public:
    static constexpr uint32_t kIid = 0x8fd79c0b;
    virtual void Slot4() = 0; // 4: does nothing (the shared empty body 0x140fe0)
    // 5 (0x3500b0, lane 261113h; ret 4, setne al): the filed pieces' names appended to `out`; true when `out` is not empty
    virtual bool ListSubsetNames(GeometrySubsetNames *out) = 0;
};

// The three names a piece is filed under (0x60 bytes, a local of 0x34e880; the names are ours): three cRZStrings, the
// container group's name, what the source's shape answers for it (its slot 53), and the piece's name made of the two.
// Every text goes through the strings' own vtables (FromChar slot 4, ToChar slot 5, Sprintf slot 31), but Compose reads
// the second string's text from its std::string directly, as the game's body does.
struct cMergedPieceNames {
    static constexpr const char *kSubFormat = "%s_sub[%s]"; // the shape's answer, then the group (image 0x1004880)

    cRZString mGroup;  // +0x00
    cRZString mShape;  // +0x20
    cRZString mName;   // +0x40

    // 0x332710 (thiscall, ret 4; 9 bytes): the second string set (its FromChar). Also called by 0x331e40 and 0x34cf20
    // on the same three-string shape.
    void SetShape(const char *text);
    // 0x350090 (thiscall, ret 4): the first string set, then Compose.
    void SetGroup(const char *text);
    // 0x34fbd0 (thiscall): mName.Sprintf(the format, the second's text, the first's ToChar).
    void Compose();
    // 0x34fc00 (__stdcall, ret 0x10; the first word unused): SetShape(shape), then SetGroup(group). Kept `noinline`
    // because SG_MergedGeometryNode_BuildPieces stands in 0x34fc00 on both sides to isolate BuildPieces from the
    // cMergedPieceNames helper chain.
    __declspec(noinline) static void __stdcall Set(void *unused, const char *shape, const char *group, cMergedPieceNames *names);
};
static_assert(sizeof(cMergedPieceNames) == 0x60, "cMergedPieceNames size");

class cMergedGeometryNode : public virtual cIMergedGeometryNode, public cBaseGeometryNode {
public:
    // nTSSG::cMergedGeometryNode::cPiece (RTTI 0x10a1100): one group of a source node's geometry (0x94 bytes, made by
    // 0x34e880, lane LT3a2), a cRZUnknown (the count at +4) held counted by its group. Vtable 0xdb9e18, 6 slots:
    // 0 QueryInterface (0x1b945c), 1 AddRef (0x148fb0, cross-family folded body, overridden natively in our vtable per
    // docs/verification.md), 2 Release (cRZUnknown::Release), 3 deleting destructor (0x34b6f0, folded with
    // cNHoodFloraGeometryNode::cFloraOccPiece so never hooked; implemented natively here), 4 RemoveRef (0x1b9538),
    // 5 RefCount (0x147a30, cross-family folded body, overridden natively in our vtable per docs/verification.md).
    class cPiece : public cRZUnknown {
    public:
        static constexpr uint32_t kVTable = 0xdb9e18;
        static constexpr size_t kSize = 0x94;

        cPiece();
        ~cPiece() override;

        LotGeometryVectors mBuffers;    // +0x08 mPositions (12 bytes each), mNormals, mTexCoords[4], mColours[2], +0x68 mFlags
        std::vector<uint16_t> mIndices; // +0x6c
        BoundBox mBox;                  // +0x78 (made empty: FLT_MAX mins, -FLT_MAX maxes)
        nGZSceneGraph::cGeometryNodeRef<cIGZUnknown> mSource; // +0x90 the source node, counted

        // 0x3bc840 (library: the 12-byte vector's size) over mPositions.
        uint32_t VertexCount() const { return uint32_t(mBuffers.mPositions.size()); }
    };

    // A group (0x2c bytes, the value of the +0x134 map): its bounds and counts over its sources, their shared vertex format.
    struct cGroup {
        BoundBox mBox{};                  // +0x00
        uint32_t mVertexCount = 0;        // +0x18
        uint32_t mIndexCount = 0;         // +0x1c
        nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x20
        // +0x24 (nodes 0x18): each source counted (the image's eraser 0x1fc790 releases the values)
        std::map<const void *, nGZSceneGraph::cGeometryNodeRef<cPiece>> mSources;
    };

    static constexpr size_t kSize = 0x154;
    static constexpr uint32_t kTypeId = 0xafd79c10; // the type-info record's word (0x34fc90 answers it too)
    static constexpr uint32_t kVersion = 1;

    // 0x34e480 (thiscall, ret 4: the most-derived flag): the cGeometryNode part, the +0x12c map, the two maps. Both
    // user-provided: defaulted ones lose the virtual bases' vtordisps.
    cMergedGeometryNode();
    // 0x34e770: the maps (+0x13c, +0x134, +0x12c), then ~cGeometryNode (0xa3e320).
    ~cMergedGeometryNode() override;

    // 0x34fc20 (cdecl; the COM director's factory): a new node's cIMergedGeometryNode face, uncounted.
    static cIMergedGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x34ff60: no out, false; kIid the +0x148 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIGeometryNode ----
    // 34 (0x34f6f0): the groups' totals and bounds, the built state emptied, the elements made (slot 53) and the
    // bounds (slot 52), the device buffers filled when there are groups; the listeners told and asked.
    void Rebuild() override;

    // ---- the persist face (+8) ----
    // 3 (Read): the shared body shared_vf_2ef8a0 (0x2ef8a0, not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x3507e0): {"cMergedGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x3508d0): this type info, then cGeometryNode's Write

    // ---- cIMergedGeometryNode (+0x148) ----
    // 3 (0x34ef50, ret 4; lane 261113g): false for a null source, or when it has no shape (FirstShapeOfNode, uncounted
    // walk) or the shape no geometry container (its slot 50 object's answer, FillGeometryContainer); else the source's world
    // transform (its slot 54) as a 4x4 matrix (the quaternion's rotation, scale 1, the translation) and BuildPieces over
    // them; the container then the shape released; true. The body is AddSourceGeometry (the hook's adapter reaches the node
    // by the constant offset, as the original does, without the vbtable).
    bool AddSource(void *source) override
    {
        return AddSourceGeometry(static_cast<nGZSceneGraph::cICompositionTreeNode *>(source));
    }
    bool AddSourceGeometry(nGZSceneGraph::cICompositionTreeNode *source);
    void Slot4() override {}               // 4
    // 5 (0x3500b0, ret 4; lane 261113h): per entry of mNames, in order, an entry appended to `out` (push_back of a blank
    // one, the vector's own growth), then its mName assigned from a service string made of the group name's C text (so
    // up to an embedded NUL), and its mMaterial the same way from the std::string of the name up to the separator (the
    // char * at 0x1004888, "_sub["; std::string::find: an empty separator gives the empty prefix, none found the whole
    // name). Answers whether `out` is not empty (also for entries it held before). The body is CollectSubsetNames (the
    // hook's adapter reaches the node by the constant offset).
    bool ListSubsetNames(GeometrySubsetNames *out) override { return CollectSubsetNames(out); }
    bool CollectSubsetNames(GeometrySubsetNames *out);
    static constexpr const char *kSubsetSeparator = "_sub["; // where a subset name's material ends (image 0x1004888)

    // ---- the helpers (thiscall, no slots) ----
    void UpdateBounds();                                   // 0x34fab0: UpdateGroup over every group
    void UpdateGroup(cGroup *group);                       // 0x34faf0 (ret 4; `this` unused): counts, format, bounds
    void PassGroups(uint32_t *vertexTotal, uint32_t *indexTotal); // 0x34f5b0: slot 53 per group, slot 52, records24
    // 0x34f880 (ret 8): the vertex and index buffers made, locked and filled; a failure (a char * thrown and caught inside)
    // resets the node (Reset 0xa3ee00).
    void MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal);
    // 0x34fdc0 (ret 0x10): group `i`'s sources' vertices copied, element by element (slot 54), into `lock`.
    void FillVertices(cGroup *group, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i);
    // 0x34fcb0 (ret 0xc): group `i`'s sources' indices copied into `indices`, each source's offset by the vertices before.
    void FillIndices(cGroup *group, uint16_t *indices, uint32_t i);

    // 0x34f0d0 (ret 0xc; lane LT3a2): `piece` filed in the group named `name` (made, empty, when missing) under `key` (the
    // source node's address; counted, the old one released, nothing when the same), and {key, name} added to mNames
    // (after the equal keys). The map helpers it calls (0x2eb8c0, 0x34e1a0, 0x34e3c0, 0x148bb0) are library.
    // Not inlined: BuildPieces' test stands it in.
    __declspec(noinline) void AddPiece(const void *key, cPiece *piece, const char *name);
    // 0x34e880 (ret 0x10; lane 261113g): the container's linkages as LotGeometryVectors (FillLotGeometryBuffers through
    // `matrix`), then per group of the container (slot 44, asked again each pass) a new piece (counted while it is built,
    // holding `source` counted): when the shape names the group's material (its slot 53; nothing more without one) the
    // piece takes its linkage's vectors (no bounds check on the link index), the group's vertex indices (slot 46,
    // AppendIndexRange), its bounds by a name made of the group, the source and the link (this node's slot 55, through the
    // vtable), and is filed (AddPiece) under the source's address and "<material>_sub[<group>]". Not inlined: AddSource's
    // test stands it in.
    __declspec(noinline) void BuildPieces(cIGZUnknown *source, nGZSceneGraph::cIShape *shape,
                                          nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix);

    // +0x134 (nodes 0x54), ordered without case (the image's one lower bound 0x2eb8c0 for such maps)
    std::map<std::string, cGroup, cGeometryNameLess> mGroups;
    std::multimap<const void *, std::string> mNames; // +0x13c (nodes 0x2c): source node address -> group name
};

using cMergedGeometryPiece = cMergedGeometryNode::cPiece;
using cMergedGeometryGroup = cMergedGeometryNode::cGroup;
static_assert(sizeof(cMergedGeometryPiece) == 0x94, "cMergedGeometryPiece size");
static_assert(sizeof(cMergedGeometryGroup) == 0x2c, "cMergedGeometryGroup size");

// The RVA hooks' entry points (src/hook/tables/cMergedGeometryNode.cpp): `this` as the game's bodies take it (the
// object, +8 for the persist face).
struct cMergedGeometryNodeAdapters {
    using Self = cMergedGeometryNode;
    static constexpr int kPersistOffset = 0x08;
    static Self *FromPersist(void *face)
    {
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) -
                                                                                     kPersistOffset));
    }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);             // 0x34e480
    static void __fastcall Destruct(Self *self, void *);                                     // 0x34e770
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);            // 0x34e850
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);     // 0x34ff60
    static void __fastcall Rebuild(Self *self, void *);                                      // 0x34f6f0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x3507e0
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);     // 0x3508d0
    static void __fastcall UpdateBounds(Self *self, void *);                                 // 0x34fab0
    static void __fastcall UpdateGroup(Self *self, void *, cMergedGeometryGroup *group);     // 0x34faf0
    static void __fastcall PassGroups(Self *self, void *, uint32_t *vertexTotal, uint32_t *indexTotal); // 0x34f5b0
    static void __fastcall MakeDeviceBuffers(Self *self, void *, uint32_t vertexTotal, uint32_t indexTotal); // 0x34f880
    static void __fastcall FillVertices(Self *self, void *, cMergedGeometryGroup *group, uint8_t *lock,
                                        nGZGraphic4::cIVertexFormat *format, uint32_t i);    // 0x34fdc0
    static void __fastcall FillIndices(Self *self, void *, cMergedGeometryGroup *group, uint16_t *indices,
                                       uint32_t i);                                          // 0x34fcb0
    static void __fastcall AddPiece(Self *self, void *, const void *key, cMergedGeometryPiece *piece,
                                    const char *name);                                       // 0x34f0d0
    static void __fastcall SetShape(cMergedPieceNames *names, void *, const char *text);     // 0x332710
    static void __fastcall SetGroup(cMergedPieceNames *names, void *, const char *text);     // 0x350090
    static void __fastcall Compose(cMergedPieceNames *names, void *);                        // 0x34fbd0
    static void __fastcall BuildPieces(Self *self, void *, cIGZUnknown *source, nGZSceneGraph::cIShape *shape,
                                       nGZSceneGraph::cIGeometryDataContainer *container,
                                       const float *matrix);                                 // 0x34e880
    // 0x34ef50: `this` is the cIMergedGeometryNode face (+0x148); the body steps back to the node by the constant.
    static constexpr int kMergedFaceOffset = 0x148;
    static bool __fastcall AddSource(void *face, void *, void *source);                      // 0x34ef50
    static bool __fastcall ListSubsetNames(void *face, void *, GeometrySubsetNames *out);    // 0x3500b0
};

} // namespace nTSSG

#pragma warning(pop)
