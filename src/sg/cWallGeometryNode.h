#pragma once
// nTSSG::cWallGeometryNode (lane 261211j, world-lot WL-W1a): the geometry node that draws one level's walls. The wall
// manager files each wall's two sides, its top and its vertex caps as pieces (cWallPiece: vertices, indices and the
// wall graph they were built from); the node groups the pieces into named batches (one draw element each), and draws
// them either from device buffers or, with the dynamic path (the default), from the render context's dynamic arrays.
// Standalone shape:
//
//   class cWallGeometryNode : public virtual cIWallGeometryNode, public nGZSceneGraph::cGeometryNode
//
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h): its vtables 0xdb9520 (+0), 0xdb95f0 (+8, persist),
//                    0xdb9610 (+0x14, resource), 0xdb9648 (+0x40, render)
//   +0x12c the wall graph, +0x130 the side batches, +0x138 the top batches (by name), +0x140 the vertex-piece batch
//   +0x150 / +0x158 the side and top segments' batch names, +0x160 the vertex format, +0x164 the collision shape
//   +0x168 .. +0x178 the piece builders' parameters, +0x17c the graph's tag, +0x180 the vertex-piece batch's name
//   +0x1a0 dirty, +0x1a4 the dynamic path's declaration, +0x1a8 the dynamic path, +0x1ac Render's first index for Begin
//   +0x1b0 the vtordisp, +0x1b4 the virtual base cIWallGeometryNode (vtable 0xdb9670)
//   +0x1b8 the vtordisp, +0x1bc the virtual base cISGResource (vtable 0xdb96dc)
//
// The vbtable (0xdb9740) lists cISGResource first (cGeometryNode's vbptr is reused), then this class's interface, as
// MSVC lays out the declaration below. The class is final: its factory 0x33d500 is the constructor's only caller and
// the deleting destructor the destructor's only one.
//
// Part 1 (WL-W1a) holds the class, its lifetime, the persist and render faces, Rebuild and the simple interface slots;
// part 2 (WL-W1b, lane 261211m) the batch builders: the collision shape, the elements, the bounds and the device buffers;
// part 3 (WL-W1c, lane 261211o) slots 12-22 (filing, moving and removing pieces, the height updates) and the derived
// pieces; part 4 (WL-W1d, lane 261212a) the pieces' geometry builders (cWallSegmentPiece::Build, cWallVertexPiece::Build,
// the frame and outline they share and the sides' and tops' BuildGeometry).
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZString.h"
#include "compgeom/CompGeom.h"    // BoundBox
#include "sg/cBaseGeometryNode.h" // cGeometryNameLess
#include "sg/cGeometryDataContainerClass.h" // cITriangleSetShape
#include "sg/cGeometryNode.h"
#include "world/cVertexLayer.h" // LayerVertex, LayerVertexLess
#include "world/cWallGraph.h"   // cWallGraph, WallSegmentLess
#include "world/cWorldDB.h"     // nTSWorld::WorldPoint

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nTSSG {

using nTSWorld::LayerVertex;
using worldstructure::WallSegment;

// One wall vertex (0x30 bytes, the node's vertex format): the position, the normal and three texture coordinates.
struct WallVertex {
    float pos[3];    // +0x00
    float normal[3]; // +0x0c
    float uv0[2];    // +0x18
    float uv1[2];    // +0x20
    float uv2[2];    // +0x28
};
static_assert(sizeof(WallVertex) == 0x30, "WallVertex size");

// One record per piece vertex (0x1c bytes, trivially destructible: its vector's destructor only frees the block), in the
// vertices' order. The piece builders fill it; BuildShape reads the collision height and writes the shape index; the
// height updates (UpdatePiece 0x33f720) move the vertex to the ground under mPoint.
struct WallPieceRecord {
    static constexpr uint32_t kCollisionHeight = 0x10; // mFlags: the vertex collides at mHeight plus parameter C
    // mFlags' low bits: which height updates move the vertex (UpdatePiece's mask). UpdateVertexHeights passes 1 for a
    // segment leaving the vertex and 4 for one arriving at it, UpdateWallHeights 2, UpdateAllHeights all three.
    static constexpr uint32_t kLeavingVertex = 1, kWall = 2, kArrivingVertex = 4;
    static constexpr uint32_t kAnyUpdate = kLeavingVertex | kWall | kArrivingVertex;
    static constexpr uint32_t kBottom = 8; // a side's vertex on the ground (its raised vertices have kCollisionHeight)
    nTSWorld::WorldPoint mPoint; // +0x00 where the vertex stands (UpdateVertexHeight 0x33eea0 asks the ground there)
    uint32_t mFlags;            // +0x0c
    float mHeight;              // +0x10 the collision height when kCollisionHeight is set
    uint32_t mShapeIndex;       // +0x14 the vertex's index in the node's triangle set (BuildShape writes it)
    uint32_t mUnidentified18;   // +0x18 UNKNOWN use: the piece builders store ~0 (0x33d660); nothing reads it
};
static_assert(sizeof(WallPieceRecord) == 0x1c, "WallPieceRecord size");

// nTSSG::cIWallGeometryNode (interface id 0x0b8f0c73). The slot names are ours.
class cIWallGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0b8f0c73;
    virtual void Initialize() = 0;                                                  // 3 (0x33d598)
    virtual void SetWallGraph(nTSWorld::cWallGraph *graph, int32_t tag) = 0;        // 4 (0x33f6e0)
    virtual void SetDynamic(bool dynamic) = 0;                                      // 5 (0x33f295)
    virtual void SetPieceParamA(float value) = 0;                                   // 6 (0x33f15c)
    virtual void SetPieceParamB(float value) = 0;                                   // 7 (0x33f6c0)
    virtual void SetPieceParamC(float value) = 0;                                   // 8 (0x33ee3b)
    virtual void SetPieceParamD(int32_t value) = 0;                                 // 9 (0x2b7710, shared)
    virtual void SetPieceFlag(bool flag) = 0;                                       // 10 (0x33ee70)
    virtual void SetName(const char *name) = 0;                                     // 11 (0x33f4bf)
    // 12 (0x338ac0): a side piece built for the segment (`flag` the piece's flag; the builder leaves `ignoredWall`, a
    // wall about to go, out of the corners) and filed in the named side batch.
    virtual void AddSide(const WallSegment *segment, int32_t flag, const char *name, const WallSegment *ignoredWall) = 0;
    virtual void RemoveSide(const WallSegment *segment, const char *name) = 0; // 13 (0x33eaa0)
    // 14 (0x33e420): the segment's side piece moved from batch `from` to batch `to`.
    virtual void MoveSide(const WallSegment *segment, const char *from, const char *to) = 0;
    // 15 (0x338e80): a top piece built for the segment and filed in the named top batch.
    virtual void AddTop(const WallSegment *segment, int32_t flag, const char *name, const WallSegment *ignoredWall) = 0;
    virtual void RemoveTop(const WallSegment *segment, const char *name) = 0;                   // 16 (0x33ec40)
    virtual void MoveTop(const WallSegment *segment, const char *from, const char *to) = 0;     // 17 (0x33e580)
    // 18 (0x33e7b0): the vertex piece at `vertex` rebuilt (without `ignoredWall`) and filed in the vertex-piece batch.
    virtual void AddVertexPiece(const LayerVertex *vertex, const WallSegment *ignoredWall) = 0;
    // 19 (0x33f4f0): the pieces around the graph vertex at `vertex` moved to the ground (`raised`: to parameter B above
    // it, else to their recorded heights).
    virtual void UpdateVertexHeights(const LayerVertex *vertex, int32_t raised) = 0;
    virtual void UpdateWallHeights(const WallSegment *segment, int32_t raised) = 0; // 20 (0x33efe0): the wall's pieces
    virtual void UpdateAllHeights(int32_t raised) = 0;                              // 21 (0x33f17e): every piece
    // 22 (0x33e050): the elements of the batches the segments' sides and tops are filed in marked changed.
    virtual void MarkSegmentsChanged(const std::vector<WallSegment> *segments) = 0;
    virtual void ClearChanged() = 0;                                               // 23 (0x33a573)
    virtual bool HasVertexPieces() = 0;                                            // 24 (0x33d584)
    virtual bool CanAddWalls(uint32_t count) = 0;                                  // 25 (0x33a542)
};

class cWallGeometryNode : public virtual cIWallGeometryNode, public nGZSceneGraph::cGeometryNode {
public:
    static constexpr size_t kSize = 0x1c0;
    static constexpr uint32_t kTypeId = 0x0b8f0c7b; // the type-info record's word (also the COM class id)
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kVertexStride = sizeof(WallVertex);
    // The wall graph's section count plus a request's must stay under this (CanAddWalls).
    static constexpr uint32_t kMaxWallSections = 0x835;

    // cWallGeometryNode::cWallPiece (RTTI; 0x3c bytes, vtable 0xdb94d8): one built piece of wall. The derived pieces
    // (cWallSide and cWallTop with their segment, cWallVertexPiece with its vertex, below) are made by slots 12, 15 and
    // 18 and released through this class (Release 0x33ea70 is every piece's slot 2).
    class cWallPiece : public cIGZUnknown {
    public:
        static constexpr size_t kSize = 0x3c;

        cWallPiece() {}  // 0x338260: empty vectors, no graph
        ~cWallPiece() {} // 0x338630 (not virtual): the graph released, then the vectors in reverse
        cWallPiece(const cWallPiece &) = delete;
        cWallPiece &operator=(const cWallPiece &) = delete;

        bool QueryInterface(uint32_t, void **) override { return false; } // 0 (shared 0x1474b0)
        uint32_t AddRef() override { return ++mRefCount; }                // 1 (shared 0x193620)
        uint32_t Release() override;                                      // 2 (0x33ea70)

        // A segment's frame (the builders' first local, 0x84 bytes): its ends on the ground, the wall's offsets from
        // them to the corners (front: along the normal, the side piece's face; back: against it) and the parameters.
        struct Frame {
            float from[3];      // +0x00 the segment's first end, on the ground
            float to[3];        // +0x0c its second
            float along[3];     // +0x18 to - from
            float normal[3];    // +0x24 the unit horizontal normal (along x up)
            float frontFrom[3]; // +0x30 from `from` to its front corner: half the thickness along the normal, unless
            float backFrom[3];  // +0x3c a wall meets the end, then mitred against it (the back corner likewise)
            float frontTo[3];   // +0x48
            float backTo[3];    // +0x54
            bool capFrom = false; // +0x60 no other wall at `from`: the side piece closes that end
            bool fullHeight;      // +0x61 the walls stand full height (else lowHeight above the ground)
            float thickness;      // +0x64 the node's parameter A
            float lowHeight;      // +0x68 parameter B
            float lift;           // +0x6c parameter C: added to every corner's height
            int32_t heightKind;   // +0x70 parameter D: which height a full wall rises to (TopHeight)
            // +0x74 / +0x7c the light map's (u, v) at the front corners: u along the light map's wall span, v its
            // bottom
            float lightFrom[2];
            float lightTo[2];
        };
        // One face set's three texture coordinates per outline vertex (0x90 bytes).
        struct UVSet {
            float uv0[6][2];
            float uv1[6][2];
            float uv2[6][2];
        };
        // The builders' second local (0x2a0 bytes): the wall's twelve corners (0-2 the front face's foot, 3-5 its head
        // in reverse, 6-8 the back face's foot, 9-11 its head in reverse), the faces' texture coordinates and, per face
        // column (from, middle, to, to, middle, from), the ground point and the height a full wall rises to there.
        struct Outline {
            float pos[12][3];          // +0x000
            UVSet side;                // +0x090 the front face
            UVSet cap;                 // +0x120 the end at `from` (four vertices)
            UVSet top;                 // +0x1b0
            LayerVertex anchors[6];    // +0x240
            float heights[6];          // +0x288
        };

        // 0x33a850 (thiscall, ret 0xc): the frame of `segment` (a wall in the graph), leaving `ignoredWall` out.
        void BuildFrame(const WallSegment *segment, const WallSegment *ignoredWall, Frame *frame);
        // 0x33bbc0 (thiscall, ret 0x10): the outline of the segment's wall from its frame. `heightKind` (callers pass
        // the frame's) only picks the light map's per-texture scale (kinds 0 and 5 take 1); the TopHeight calls and
        // the kind-4 v offset read frame->heightKind.
        void BuildOutline(const WallSegment *segment, const Frame *frame, int32_t heightKind, Outline *outline);
        // 0x33fcd0 (cdecl): the height a wall of `kind` rises to at the point.
        static float TopHeight(const nTSWorld::WorldPoint *point, int32_t kind);

        std::vector<WallVertex> mVertices;        // +0x04
        std::vector<WallPieceRecord> mRecords;    // +0x10
        std::vector<uint16_t> mIndices;           // +0x1c
        uint32_t mRefCount = 0;                   // +0x28
        nGZSceneGraph::cGeometryNodeRef<nTSWorld::cWallGraph> mGraph; // +0x2c the graph it was built from
        int32_t mId = -1;                         // +0x30 UNKNOWN use (MoveSide / MoveTop reset it to -1)
        // +0x34 the add slots' `flag`, its low byte as the builders store it (0x339dcb); nonzero, the height updates
        // scale the texture coordinate.
        uint8_t mFlag = 1;
        int32_t mValue = 0;                       // +0x38 UNKNOWN use
    };
    using PieceRef = nGZSceneGraph::cGeometryNodeRef<cWallPiece>;

    // cWallGeometryNode::cWallSegmentPiece (RTTI, no table: abstract, its constructor inlined into AddSide and AddTop):
    // a piece built along one wall segment.
    class cWallSegmentPiece : public cWallPiece {
    public:
        static constexpr size_t kSize = 0x5c;

        // 0x339d90 (thiscall, ret 0x1c): mFlag set, the frame and outline built, then BuildGeometry.
        void Build(const WallSegment *ignoredWall, int32_t flag, bool fullHeight, float thickness, float lift,
                   float lowHeight, int32_t heightKind);
        // 3: the piece's vertices, records and indices from the frame and outline (Build's last step).
        virtual void BuildGeometry(Frame *frame, Outline *outline) = 0;

        WallSegment mSegment; // +0x3c
        // +0x54 / +0x58: the light map's v at the front face's foot and its span to the head (a side's BuildGeometry
        // 0x33d660 writes them; zero for a top). UpdatePiece 0x33f720 passes them to UpdateVertexHeight, which ignores
        // them.
        float mLightMapV = 0.0f;
        float mLightMapVSpan = 0.0f;
    };
    // cWallGeometryNode::cWallSide (RTTI; 0x5c bytes, vtable 0xdb94f8): a wall's face along a segment (its side batch's).
    class cWallSide : public cWallSegmentPiece {
    public:
        void BuildGeometry(Frame *frame, Outline *outline) override; // 3 (0x33d660): the front face and the cap
    };
    // cWallGeometryNode::cWallTop (RTTI; 0x5c bytes, vtable 0xdb950c): a wall's top along a segment.
    class cWallTop : public cWallSegmentPiece {
    public:
        void BuildGeometry(Frame *frame, Outline *outline) override; // 3 (0x33db50)
    };
    // cWallGeometryNode::cWallVertexPiece (RTTI; 0x48 bytes, vtable 0xdb94e8): the cap where walls meet at a vertex.
    class cWallVertexPiece : public cWallPiece {
    public:
        static constexpr size_t kSize = 0x48;
        // 0x339e80 (thiscall, ret 0x1c; the arguments as cWallSegmentPiece::Build's): where three or more walls meet
        // at the vertex, a fan over the head corners each wall has there.
        void Build(const WallSegment *ignoredWall, int32_t flag, bool fullHeight, float thickness, float lift,
                   float lowHeight, int32_t heightKind);

        LayerVertex mVertex; // +0x3c
    };

    // A batch (0x10 bytes): the pieces drawn as one element and their totals (CountBatches fills them).
    template <class Key, class Less> struct Batch {
        uint32_t mVertexCount = 0; // +0x00 (the original leaves it uninitialised; CountBatches sets it before use)
        uint32_t mIndexCount = 0;  // +0x04 (likewise)
        std::map<Key, PieceRef, Less> mPieces; // +0x08
        void Count();          // 0x33a620 / 0x33a6a0
    };
    using SegmentBatch = Batch<WallSegment, nTSWorld::WallSegmentLess>; // sides and tops (nodes 0x2c)
    using VertexBatch = Batch<LayerVertex, nTSWorld::LayerVertexLess>;  // vertex pieces (nodes 0x20)
    using BatchMap = std::map<std::string, SegmentBatch, cGeometryNameLess>;   // nodes 0x38
    using SegmentNames = std::map<WallSegment, std::string, nTSWorld::WallSegmentLess>; // nodes 0x40

    // 0x338000 (thiscall, ret 4: the most-derived flag): the cGeometryNode part, then the members in order. Both
    // user-provided: defaulted ones lose the virtual bases' vtordisps.
    cWallGeometryNode();
    // 0x338420: the members in reverse order, then ~cGeometryNode.
    ~cWallGeometryNode() override;

    // 0x33d500 (cdecl; the COM director's factory): a new node's cIWallGeometryNode face, uncounted. The original
    // tests its allocation for null; ours uses the throwing operator new, so it never returns null.
    static cIWallGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x33e720: no out, false; kIid the +0x1b4 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIGeometryNode ----
    // 34 (0x339860): when dirty the batches counted, packed and the built state emptied; with device buffers those
    // released; the elements made (dirty), the bounds, the device buffers; the listeners told and asked; clean.
    void Rebuild() override;

    // ---- the persist face (+8) ----
    // 3: the shared body 0x2ef8a0 (not hooked): this type info read (and dropped), then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                // 4 (0x33fb20): {"cWallGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x33feb0): this type info, then cGeometryNode's Write

    // ---- cIGeometryRender (+0x40) ----
    bool IsSupported(uint32_t what) override; // 3 (0x33d3a0): on the dynamic path the declaration, made once
    // 7 (0x33d430): on the dynamic path element `index` drawn from `first` at Render's first index.
    void Begin(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint32_t first) override;
    // 8 (0x33f2c0): on the dynamic path the element's batch (a side batch, a top batch, or the vertex-piece batch for
    // the last element) copied into the context's dynamic arrays and drawn; the first vertex (0xffffffff when the
    // element has no batch). Else cGeometryNode's.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t hardware, uint32_t flag) override;

    // ---- cIWallGeometryNode (+0x1b4) ----
    void Initialize() override; // 3: the vertex format made once (position, normal, three texture coordinates)
    void SetWallGraph(nTSWorld::cWallGraph *graph, int32_t tag) override; // 4: the graph counted, the tag kept
    void SetDynamic(bool dynamic) override;  // 5: the path chosen, the node rebuilt
    void SetPieceParamA(float value) override { mPieceParamA = value; } // 6
    void SetPieceParamB(float value) override { mPieceParamB = value; } // 7
    void SetPieceParamC(float value) override { mPieceParamC = value; } // 8
    void SetPieceParamD(int32_t value) override { mPieceParamD = value; } // 9
    void SetPieceFlag(bool flag) override { mPieceFlag = flag; }          // 10
    void SetName(const char *name) override { mVertexBatchName.FromChar(name); } // 11
    // 12 / 15: a new piece (counted, the graph's) built for the segment, the node dirty, the piece filed.
    void AddSide(const WallSegment *segment, int32_t flag, const char *name, const WallSegment *ignoredWall) override;
    // 13 / 16: dirty; the segment's piece dropped from the named batch (the batch too once empty), its name forgotten.
    void RemoveSide(const WallSegment *segment, const char *name) override;
    // 14 / 17: the piece held, its id reset, removed (through the slot) and filed under `to`.
    void MoveSide(const WallSegment *segment, const char *from, const char *to) override;
    void AddTop(const WallSegment *segment, int32_t flag, const char *name, const WallSegment *ignoredWall) override;
    void RemoveTop(const WallSegment *segment, const char *name) override;
    void MoveTop(const WallSegment *segment, const char *from, const char *to) override;
    // 18: dirty; the old piece at the vertex dropped, a new one built and filed when it has vertices.
    void AddVertexPiece(const LayerVertex *vertex, const WallSegment *ignoredWall) override;
    // 19: around the graph vertex each edge's sides (leaving and arriving) and its top, then the vertex piece.
    void UpdateVertexHeights(const LayerVertex *vertex, int32_t raised) override;
    // 20: both sides of the wall, then its top in the direction the graph's wall runs.
    void UpdateWallHeights(const WallSegment *segment, int32_t raised) override;
    void UpdateAllHeights(int32_t raised) override; // 21: every side, top and vertex piece
    void MarkSegmentsChanged(const std::vector<WallSegment> *segments) override; // 22
    void ClearChanged() override; // 23: every element's changed byte cleared
    bool HasVertexPieces() override { return !mVertexBatch.mPieces.empty(); } // 24
    bool CanAddWalls(uint32_t count) override; // 25

    // ---- the helpers (thiscall, no slots) ----
    void CountBatches();   // 0x33a5a0: every batch's totals from its pieces
    void BuildElements();  // 0x339750: one element per batch (sides, tops, then the vertex pieces), the element count
    // 0x33fa10 / 0x33fa90: room for a batch reserved in the dynamic arrays and its pieces copied in.
    template <class B>
    void FillBatch(const B &batch, nGZGraphic4::cIDynamicVertexArray *vertices, nGZGraphic4::cIDynamicVertexArray *indices,
                   uint32_t *firstVertex, uint32_t *firstIndex);
    // 0x33d490: the declaration, the arrays and the draw of `element` from `firstVertex` at `firstIndex`.
    void Draw(nGZSceneGraph::cGeometryRenderContext *context, const nGZSceneGraph::cGeometryNodeElement &element,
              uint32_t firstVertex, uint32_t firstIndex, nGZGraphic4::cIDynamicVertexArray *vertices,
              nGZGraphic4::cIDynamicVertexArray *indices);

    nGZSceneGraph::cGeometryNodeRef<nTSWorld::cWallGraph> mGraph; // +0x12c
    BatchMap mSides;                                               // +0x130
    BatchMap mTops;                                                // +0x138
    VertexBatch mVertexBatch;                                      // +0x140
    SegmentNames mSideNames;                                       // +0x150 segment -> its side batch
    SegmentNames mTopNames;                                        // +0x158 segment -> its top batch
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x160
    // +0x164 the side pieces' triangles (BuildShape), the node's only bounds object.
    nGZSceneGraph::cGeometryNodeRef<nGZCompGeom::cITriangleSetShape> mShape;
    // +0x168 .. +0x174: what the piece builders are handed (their meaning is WL-W1c's).
    float mPieceParamA = 0.15f;  // +0x168
    float mPieceParamB = 0.2f;   // +0x16c
    float mPieceParamC = -0.01f; // +0x170
    int32_t mPieceParamD = 1;    // +0x174
    bool mPieceFlag = false;     // +0x178
    int32_t mGraphTag = 0;       // +0x17c SetWallGraph's second argument
    cRZString mVertexBatchName;  // +0x180 the vertex-piece batch's element name
    bool mDirty = true;          // +0x1a0
    nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexDeclarationDX> mDeclaration; // +0x1a4
    bool mDynamic = true;        // +0x1a8 drawn from the dynamic arrays (no device buffers)
    uint32_t mIndexBase = 0;     // +0x1ac Render's first index for Begin (the original leaves it uninitialised)

private:
    friend struct cWallGeometryNodeAdapters; // the hook entries

    // ---- the batch builders (WL-W1b): Rebuild's steps, reached from outside only through their hook entries ----
    // 0x339240: the side pieces' vertices and triangles gathered into the collision shape (each record told its
    // vertex's index), the shape made the node's bounds object; with no side indices the shape and bounds dropped.
    void BuildShape();
    // 0x33a710 (ret 0x18): one element for a batch named `name` (`vertexCount` vertices and `indexCount` indices from
    // the running firsts), then the element index and the firsts moved on.
    void AddElement(const char *name, uint32_t vertexCount, uint32_t indexCount, uint32_t *element,
                    uint32_t *firstVertex, uint32_t *firstIndex);
    // 0x33d0c0 (ret 0x18): element `index` and its record appended (dynamic nodes draw from the arrays' start).
    void AppendElement(const char *name, uint32_t index, uint32_t firstVertex, uint32_t firstIndex,
                       uint32_t vertexCount, uint32_t indexCount);
    // 0x33a2d0: each element's box from its batch, the node's box from the side batches.
    void BuildBounds();
    // 0x33cb60 (ret 8, `this` unused): the box of a piece's vertices (all zero when empty).
    nGZCompGeom::BoundBox VertexBounds(const std::vector<WallVertex> &vertices) const;
    // 0x33cca0 / 0x33cd90 (ret 8): the box of a batch's pieces (all zero when empty).
    template <class B> nGZCompGeom::BoundBox BatchBounds(const B &batch) const;
    // 0x339a30 (ret 4): the static buffers made (`dirty`: anew; else the current ones refilled), filled and their
    // indices checked; a failure resets the node.
    void MakeDeviceBuffers(bool dirty);
    // 0x33de50 / 0x33dfb0 (ret 0xc): a batch's vertices copied to locked vertex memory at element `i`'s base vertex.
    template <class B> void FillVertices(uint8_t *vertices, const B &batch, uint32_t i) const;
    // 0x33dd70 / 0x33ded0 (ret 0xc): a batch's indices (each piece's moved by its first vertex in the batch) copied to
    // locked index memory at element `i`'s first index.
    template <class B> void FillIndices(const B &batch, uint16_t *indices, uint32_t i) const;
    // 0x33fbb0: every index of the static index array checked against the vertex array (a char * thrown).
    void ValidateIndices();
    // 0x33ce80 / 0x33cfa0 (ret 0xc): a batch's pieces copied into locked vertex and index memory, packed from the
    // locks' start (each piece's first vertex in the batch added to its indices).
    template <class B> void CopyBatch(void *vertices, void *indices, const B &batch) const;

    // ---- the piece slots' helpers (WL-W1c) ----
    // 0x338c30 / 0x338ff0 (ret 0xc): the piece filed under the segment in the named batch (made if new), the batch's
    // name kept for the segment.
    void FileSide(const WallSegment *segment, cWallPiece *piece, const char *name);
    void FileTop(const WallSegment *segment, cWallPiece *piece, const char *name);
    // 0x33fe60: whether a new piece is built flagged: always with the piece flag, else when the graph's tag is the
    // toolbar's level, as the toolbar's view says.
    bool PieceFlagged();
    // 0x33f7d0 / 0x33f8b0 (ret 0xc): the segment's side (top) piece updated when it is filed under a name. Both look
    // up with inserting operator[]: an unfiled segment gains an empty name (and a named one an empty slot).
    void UpdateSide(const WallSegment &segment, int32_t raised, uint32_t mask);
    void UpdateTop(const WallSegment &segment, int32_t raised, uint32_t mask);
    // 0x33f720 (ret 0x10): each vertex whose record has the collision height and a bit of `mask` moved.
    void UpdatePiece(cWallSegmentPiece *piece, int32_t raised, uint32_t mask, bool top);
    // 0x33f990 (ret 8): each vertex with the collision height moved (as a top: the shape untouched).
    void UpdateVertexPiece(cWallVertexPiece *piece, int32_t raised);
    // 0x33eea0 (ret 0x1c): the vertex moved to the ground under its record plus parameter C (`raised`: parameter B
    // above the ground, else the record's height) and its texture coordinates set; unless `top`, the shape's vertex
    // follows. The last two arguments are unused.
    void UpdateVertexHeight(WallVertex *vertex, const WallPieceRecord *record, int32_t raised, bool scaled, bool top,
                            float unused1, float unused2);
    // 0x33fcc0 (cdecl): the ground height at the point (UpdateVertexHeight passes parameter D too; unused).
    static double GroundHeightUnder(const nTSWorld::WorldPoint *point, int32_t paramD);
};

// The RVA hooks' entry points (src/hook/tables/cWallGeometryNode.cpp): `this` as the game's bodies take it (the object;
// +8 the persist face, +0x40 the render face, +0x1b4 this class's interface; a vtordisp entry the face before its
// adjustment).
struct cWallGeometryNodeAdapters {
    using Self = cWallGeometryNode;
    using Piece = cWallGeometryNode::cWallPiece;
    using SegmentPiece = cWallGeometryNode::cWallSegmentPiece;
    using VertexPiece = cWallGeometryNode::cWallVertexPiece;
    static constexpr int kPersistOffset = 0x08;
    static constexpr int kRenderOffset = 0x40;
    static constexpr int kFaceOffset = 0x1b4;
    static Self *FromFace(void *face, int offset)
    {
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) - offset));
    }
    // A vtordisp thunk's adjustment: the face moved by the word before it. In a whole node those words (+0x1b0, +0x1b8)
    // are 0: the destructor stores the vbase offset less 0x184 / 0x18c there (0x33847f / 0x33848f).
    static void *Adjusted(void *face) { return static_cast<uint8_t *>(face) - *reinterpret_cast<const int32_t *>(static_cast<uint8_t *>(face) - 4); }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);          // 0x338000
    static void __fastcall Destruct(Self *self, void *);                                  // 0x338420
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);         // 0x338a70
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);  // 0x33e720
    static void __fastcall Rebuild(Self *self, void *);                                   // 0x339860
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x33fb20
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);  // 0x33feb0
    static bool __fastcall IsSupported(void *face, void *, uint32_t what);                // 0x33d3a0
    static void __fastcall Begin(void *face, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                 uint32_t first);                                         // 0x33d430
    static uint32_t __fastcall Render(void *face, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                      uint32_t hardware, uint32_t flag);                  // 0x33f2c0
    static void __fastcall Initialize(void *face, void *);                                // 0x33d598 (vtordisp entry)
    static void __fastcall SetWallGraph(void *face, void *, nTSWorld::cWallGraph *graph, int32_t tag); // 0x33f6e0
    static void __fastcall SetDynamic(void *face, void *, uint32_t dynamic);              // 0x33f295 (vtordisp entry)
    static void __fastcall SetPieceParamB(void *face, void *, float value);               // 0x33f6c0
    static void __fastcall SetPieceFlag(void *face, void *, uint32_t flag);               // 0x33ee70
    static void __fastcall SetName(void *face, void *, const char *name);                 // 0x33f4bf (vtordisp entry)
    static void __fastcall ClearChanged(void *face, void *);                              // 0x33a573 (vtordisp entry)
    static bool __fastcall HasVertexPieces(void *face, void *);                           // 0x33d584 (vtordisp entry)
    static bool __fastcall CanAddWalls(void *face, void *, uint32_t count);               // 0x33a542 (vtordisp entry)
    static void __fastcall CountBatches(Self *self, void *);                              // 0x33a5a0
    static void __fastcall CountSegmentBatch(Self *, void *, Self::SegmentBatch *batch);  // 0x33a620
    static void __fastcall CountVertexBatch(Self *, void *, Self::VertexBatch *batch);    // 0x33a6a0
    static void __fastcall BuildElements(Self *self, void *);                             // 0x339750
    static void __fastcall FillSegmentBatch(Self *self, void *, const Self::SegmentBatch *batch,
                                            nGZGraphic4::cIDynamicVertexArray *vertices,
                                            nGZGraphic4::cIDynamicVertexArray *indices, uint32_t *firstVertex,
                                            uint32_t *firstIndex); // 0x33fa10
    static void __fastcall FillVertexBatch(Self *self, void *, const Self::VertexBatch *batch,
                                           nGZGraphic4::cIDynamicVertexArray *vertices,
                                           nGZGraphic4::cIDynamicVertexArray *indices, uint32_t *firstVertex,
                                           uint32_t *firstIndex); // 0x33fa90
    static void __fastcall Draw(Self *self, void *, nGZSceneGraph::cGeometryRenderContext *context,
                                const nGZSceneGraph::cGeometryNodeElement *element, uint32_t firstVertex,
                                uint32_t firstIndex, nGZGraphic4::cIDynamicVertexArray *vertices,
                                nGZGraphic4::cIDynamicVertexArray *indices); // 0x33d490
    static void __fastcall BuildShape(Self *self, void *);                                 // 0x339240
    static void __fastcall AddElement(Self *self, void *, const char *name, uint32_t vertexCount, uint32_t indexCount,
                                      uint32_t *element, uint32_t *firstVertex, uint32_t *firstIndex); // 0x33a710
    static void __fastcall AppendElement(Self *self, void *, const char *name, uint32_t index, uint32_t firstVertex,
                                         uint32_t firstIndex, uint32_t vertexCount, uint32_t indexCount); // 0x33d0c0
    static void __fastcall BuildBounds(Self *self, void *);                                // 0x33a2d0
    static nGZCompGeom::BoundBox *__fastcall VertexBounds(Self *self, void *, nGZCompGeom::BoundBox *out,
                                                          const std::vector<WallVertex> *vertices); // 0x33cb60
    static nGZCompGeom::BoundBox *__fastcall SegmentBatchBounds(Self *self, void *, nGZCompGeom::BoundBox *out,
                                                                const Self::SegmentBatch *batch); // 0x33cca0
    static nGZCompGeom::BoundBox *__fastcall VertexBatchBounds(Self *self, void *, nGZCompGeom::BoundBox *out,
                                                               const Self::VertexBatch *batch); // 0x33cd90
    static void __fastcall MakeDeviceBuffers(Self *self, void *, uint32_t dirty);          // 0x339a30
    static void __fastcall FillSegmentVertices(Self *self, void *, uint8_t *vertices, const Self::SegmentBatch *batch,
                                               uint32_t i); // 0x33de50
    static void __fastcall FillVertexVertices(Self *self, void *, uint8_t *vertices, const Self::VertexBatch *batch,
                                              uint32_t i); // 0x33dfb0
    static void __fastcall FillSegmentIndices(Self *self, void *, const Self::SegmentBatch *batch, uint16_t *indices,
                                              uint32_t i); // 0x33dd70
    static void __fastcall FillVertexIndices(Self *self, void *, const Self::VertexBatch *batch, uint16_t *indices,
                                             uint32_t i); // 0x33ded0
    static void __fastcall ValidateIndices(Self *self, void *);                            // 0x33fbb0
    static void __fastcall CopySegmentBatch(Self *self, void *, void *vertices, void *indices,
                                            const Self::SegmentBatch *batch); // 0x33ce80
    static void __fastcall CopyVertexBatch(Self *self, void *, void *vertices, void *indices,
                                           const Self::VertexBatch *batch); // 0x33cfa0
    static Piece *__fastcall ConstructPiece(Piece *self, void *);                         // 0x338260
    static void __fastcall DestructPiece(Piece *self, void *);                            // 0x338630
    static uint32_t __fastcall ReleasePiece(Piece *self, void *);                         // 0x33ea70
    static void __fastcall AddSide(void *face, void *, const WallSegment *segment, int32_t flag, const char *name,
                                   const WallSegment *ignoredWall);                       // 0x338ac0
    static void __fastcall RemoveSide(void *face, void *, const WallSegment *segment, const char *name); // 0x33eaa0
    static void __fastcall MoveSide(void *face, void *, const WallSegment *segment, const char *from,
                                    const char *to);                                      // 0x33e420
    static void __fastcall AddTop(void *face, void *, const WallSegment *segment, int32_t flag, const char *name,
                                  const WallSegment *ignoredWall);                        // 0x338e80
    static void __fastcall RemoveTop(void *face, void *, const WallSegment *segment, const char *name); // 0x33ec40
    static void __fastcall MoveTop(void *face, void *, const WallSegment *segment, const char *from,
                                   const char *to);                                       // 0x33e580
    static void __fastcall AddVertexPiece(void *face, void *, const LayerVertex *vertex,
                                          const WallSegment *ignoredWall);                 // 0x33e7b0
    static void __fastcall UpdateVertexHeights(void *face, void *, const LayerVertex *vertex, int32_t raised); // 0x33f4f0
    static void __fastcall UpdateWallHeights(void *face, void *, const WallSegment *segment, int32_t raised); // 0x33efe0
    static void __fastcall UpdateAllHeights(void *face, void *, int32_t raised); // 0x33f17e (vtordisp entry)
    static void __fastcall MarkSegmentsChanged(void *face, void *, const std::vector<WallSegment> *segments); // 0x33e050
    static void __fastcall FileSide(Self *self, void *, const WallSegment *segment, Piece *piece, const char *name); // 0x338c30
    static void __fastcall FileTop(Self *self, void *, const WallSegment *segment, Piece *piece, const char *name); // 0x338ff0
    static bool __fastcall PieceFlagged(Self *self, void *);                               // 0x33fe60
    static void __fastcall UpdateSide(Self *self, void *, const WallSegment *segment, int32_t raised, uint32_t mask); // 0x33f7d0
    static void __fastcall UpdateTop(Self *self, void *, const WallSegment *segment, int32_t raised, uint32_t mask); // 0x33f8b0
    static void __fastcall UpdatePiece(Self *self, void *, SegmentPiece *piece, int32_t raised, uint32_t mask,
                                       uint32_t top);                                     // 0x33f720
    static void __fastcall UpdateVertexPiece(Self *self, void *, VertexPiece *piece, int32_t raised); // 0x33f990
    static void __fastcall UpdateVertexHeight(Self *self, void *, WallVertex *vertex, const WallPieceRecord *record,
                                              int32_t raised, uint32_t scaled, uint32_t top, float unused1,
                                              float unused2);                             // 0x33eea0
    static double __cdecl GroundHeightUnder(const nTSWorld::WorldPoint *point, int32_t paramD); // 0x33fcc0
};

} // namespace nTSSG

#pragma warning(pop)
