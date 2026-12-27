#pragma once
// nTSSG::cFenceGeometryNode (lane 261211e, world-lot WL-F1a): the geometry node of the lot's fences. The partition
// side queues fence segments (panels between two posts) and posts on its cIFenceGeometryNode face; a rebuild applies the
// queues, gathers the segments' and posts' pieces into named groups (one draw subset each) and fills the device
// buffers from them.
//
//   class cFenceGeometryNode : public virtual cIFenceGeometryNode, public cBaseGeometryNode
//
//   +0x000 .. +0x133 the cBaseGeometryNode part (node vtable 0xdb98f8; persist face +8 0xdb99dc, +20 0xdb99fc,
//                    +64 0xdb9a34)
//   +0x134 .. +0x1df the fence's members (below)
//   +0x1e0 the vtordisp, +0x1e4 the virtual base cIFenceGeometryNode (vtable 0xdb9a5c)
//   +0x1ec the vtordisp, +0x1f0 the virtual base cISGResource (vtable 0xdb9ac0)
//
// WL-F1a (lane 261211e) wrote the class, its lifetime, persistence, the queue slots and the rebuild's frame; WL-F1b
// (lane 261211h) the pieces, the whole rebuild (queue pass, group refresh, elements, device buffers) and the segment
// unbuild; WL-F1c (lane 261211i) the remaining slots (the partial update, the post build and unbuild, hiding, the
// subset names, the shape lookup); WL-F1d (lane 261211l) the post builders and lookups; WL-F1e (lane 261211n) the
// segment builders (0x343b90, 0x341f40, 0x348380 and their helpers) and the name listers 0x345b20 / 0x3446f0. Only the
// factory and the constructor are hooked; every other member is reached through our own vtables and calls.
// Method and member names are ours.
#include "compgeom/CompGeom.h"
#include "gz/cIGZUnknown.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZRefCount.h" // cRZUnknown
#include "rz/cRZString.h"
#include "sg/cBaseGeometryNode.h" // cGeometryNameLess
#include "sg/cFloorThicknessGeometryNode.h" // FloorEdge, FloorEdgeLess, OrderEdge
#include "sg/cGeometryNode.h"
#include "world/cVertexLayer.h" // LayerVertex, LayerVertexLess

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nTSSG {

using nTSWorld::LayerVertex;
using nTSWorld::LayerVertexLess;

// nTSSG::cIFenceGeometryNode (interface id 0xcc2a8ea0): what the lot's partitions ask of the fence node. Segments are
// passed as their two end points in either order (the node orders them with OrderEdge); posts as a vertex of a level.
class cIFenceGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcc2a8ea0;

    // UNKNOWN: 3 is the shared empty body 0x140fe0; what it stands for is not known.
    virtual void UnidentifiedSlot3() = 0;
    // 4 (0x34a270): the queued changes and post values built in place (no full rebuild), then, with a ready device and
    // a vertex buffer, the changed groups' vertices rewritten, the bounds made again and the listeners asked.
    virtual void UpdateChangedVertices() = 0;
    // 5 (0x349f20): with a ready device and an index buffer, the changed groups' indices rewritten (a hidden piece's
    // as nothing) and their draw elements marked changed.
    virtual void UpdateChangedIndices() = 0;
    // 6 (0x343ac0): a segment of `style` added: built now (`now`), else queued (a queued removal of it turns into a
    // change). Queued: true when it was queued as an add.
    virtual bool AddSegment(const FloorEdge *segment, const int32_t *style, bool now) = 0;
    // 7 (0x349170): a segment removed: now, else queued (a queued add of it is dropped instead).
    virtual void RemoveSegment(const FloorEdge *segment, bool now) = 0;
    // 8 (0x343810): the post of catalog entry `id` built at `post` (kind 1 or 3: a style piece, `second` its key's
    // second flag; kind 2: a pair piece); true. 9 (0x348ee0): the post's pieces taken out of their groups.
    virtual bool BuildPost(const uint32_t *id, const LayerVertex *post, bool second) = 0;
    virtual void UnbuildPost(const LayerVertex *post) = 0;
    virtual void ChangeSegment(const FloorEdge *segment, const int32_t *style) = 0;      // 10 (0x34a4c0): queued
    virtual void SetPostValue(const uint32_t *value, const LayerVertex *post) = 0;     // 11 (0x34a490)
    // 12 (0x341eb0) / 13 (0x3482f0): the second kind of segment piece queued for adding / removing; each cancels a
    // queued opposite instead. 12: true when it was queued.
    virtual bool AddSecondSegment(const FloorEdge *segment, const int32_t *style) = 0;
    virtual void RemoveSecondSegment(const FloorEdge *segment) = 0;
    // 14 (0x348b90) / 15 (0x343440): a segment's pieces shown again (only when the world's wall there is a kind 1 or 3
    // fence) / hidden: drawn as nothing by the index fills, the groups marked changed. 16 (0x349780) / 17 (0x3479c0):
    // the same for a post (16 asks no world). Show answers true; its second argument is never read.
    virtual bool ShowSegment(const FloorEdge *segment, int32_t unused) = 0;
    virtual void HideSegment(const FloorEdge *segment) = 0;
    virtual bool ShowPost(const LayerVertex *post, int32_t unused) = 0;
    virtual void HidePost(const LayerVertex *post) = 0;
    virtual void SetDetailLevel(uint32_t level) = 0; // 18 (0x3496f0): kept when 1 .. 10
    virtual void ClearChanged() = 0;                 // 19 (0x349500): every draw element's changed byte cleared
    // 20 (0x349b40): the subset names of a segment of catalog entry `id` and of its two end posts appended to `out`;
    // true when `out` is not empty (also for entries it held before).
    virtual bool ListSubsetNames(const FloorEdge *segment, const uint32_t *id, GeometrySubsetNames *out) = 0;
    virtual bool HasPost(const LayerVertex *post) const = 0; // 21 (0x3481b0): the post is hidden
    // 22 (0x347890): the scene graph shape of catalog fence `id` (by key, else the half wall's, else the default), by
    // the model name the two flags pick, counted into `out` (null when none).
    virtual void FindFenceShape(uint32_t id, bool first, bool second, cIGZUnknown **out) = 0;
    // 23 (0x3495c0): the draw element of the subset `name` marked changed.
    virtual void MarkChanged(const char *name) = 0;

protected:
    // UNKNOWN: the face is 8 bytes (the vtordisp after it sits at +0x1ec), and no fence code reads or writes its second
    // word (+0x1e8): neither the constructor 0x340c80, the destructor 0x341680 nor any slot.
    uint32_t mUnidentifiedWord;
};

// A fence group's piece key in the style caches (compared by 0x3403c0 / 0x340620): a catalog id, then two flags.
struct FenceStyleKey {
    uint32_t mId = 0;
    bool mFirst = false;  // the fence's rail (a segment's piece), else its post
    bool mSecond = false; // the rail's diagonal model (FindFenceShape, 0x347890)
};
struct FenceStyleKeyLess {
    bool operator()(const FenceStyleKey &a, const FenceStyleKey &b) const
    {
        if (a.mId != b.mId) return a.mId < b.mId;
        if (a.mFirst != b.mFirst) return !a.mFirst;
        if (a.mSecond != b.mSecond) return !a.mSecond;
        return false;
    }
};
// The second kind's key (compared by 0x340360): two words, in order.
struct FencePairKey {
    uint32_t mFirst = 0;
    uint32_t mSecond = 0;
};
struct FencePairKeyLess {
    bool operator()(const FencePairKey &a, const FencePairKey &b) const
    {
        return a.mFirst != b.mFirst ? a.mFirst < b.mFirst : a.mSecond < b.mSecond;
    }
};

// The names one fence piece goes by while it is made (0x94 bytes, a local of the piece builders 0x3440b0 / 0x3461f0;
// the names are ours): the container group's name, the material the shape gives it, where the piece is, and the subset
// name made of them. Each setter stores its part and makes mName again (Compose); only NamePiece (0x347060) calls them.
struct cFencePieceName {
    cRZString mGroup;         // +0x00
    cRZString mMaterial;      // +0x20
    uint16_t mRoom = 0xffff;  // +0x40
    uint32_t mLinkIndex = 0;  // +0x44
    int32_t mBlockX = -1;     // +0x48
    int32_t mBlockY = -1;     // +0x4c
    cRZString mName;          // +0x50
    cRZString mKind;          // +0x70 "Vertex" (a post, or a segment of no length) or "Segment"
    int32_t mPairSide = -1;   // +0x90 the second kind's side (0 or 1); -1 for a first-kind piece

    void SetLinkIndex(uint32_t linkIndex);       // 0x349590
    void SetMaterial(const char *material);      // 0x349670
    void SetRoom(const uint16_t *room);          // 0x3496b0
    void SetBlock(int32_t x, int32_t y);         // 0x3496d0
    void SetGroup(const char *group);            // 0x349720
    void SetKind(const char *kind);              // 0x349740
    void SetPairSide(int32_t side);              // 0x349760
    // 0x347010: mName made of the other members.
    void Compose();
};
static_assert(sizeof(cFencePieceName) == 0x94, "cFencePieceName size");

class cFenceGeometryNode : public virtual cIFenceGeometryNode, public cBaseGeometryNode {
public:
    // cFenceGeometryNode::cFencePiece (RTTI; 0x94 bytes, vtable 0xdb98a4): one model's triangles placed on a segment or
    // a post. Constructor 0x3411c0, destructor body 0x341930, deleting destructor 0x341e20.
    class cFencePiece : public cRZUnknown {
    public:
        static constexpr size_t kSize = 0x94;

        cFencePiece();
        ~cFencePiece() override;
        cFencePiece(const cFencePiece &) = delete;
        cFencePiece &operator=(const cFencePiece &) = delete;

        LotGeometryVectors mBuffers;    // +0x08
        std::vector<uint16_t> mIndices; // +0x6c
        nGZCompGeom::BoundBox mBox;     // +0x78 (made empty)
        // +0x90: set by the hide slots (15, 17) and cleared by the show slots (14, 16); the index fills (0x347d80,
        // 0x347f70) write a hidden piece's triangles with each one's first index three times, so they draw as nothing.
        bool mHidden = false;
    };
    // cFenceGeometryNode::cFenceSegmentPiece (RTTI; 0xac bytes, vtable 0xdb98c0): a segment's piece, built only by
    // 0x3440b0; deleting destructor 0x341e50.
    class cFenceSegmentPiece : public cFencePiece {
    public:
        static constexpr size_t kSize = 0xac;
        FloorEdge mEdge{{{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}}}; // +0x94 the segment, ordered
    };
    // cFenceGeometryNode::cFenceVertexPiece (RTTI; 0xa0 bytes, vtable 0xdb98dc): a post's piece, built only by
    // 0x3461f0; deleting destructor 0x341e80.
    class cFenceVertexPiece : public cFencePiece {
    public:
        static constexpr size_t kSize = 0xa0;
        LayerVertex mPost; // +0x94
    };

    using PieceRef = nGZSceneGraph::cGeometryNodeRef<cFencePiece>;
    // What the style and pair caches hold (a shape and a geometry container, by the lookups 0x347420 / 0x347300).
    using CachedRef = nGZSceneGraph::cGeometryNodeRef<cIGZUnknown>;

    // A named group (0x30 bytes): one draw subset, the pieces filed in it and their totals.
    template <class Key, class Less> struct Group {
        nGZCompGeom::BoundBox mBox{};   // +0x00
        uint32_t mVertexCount = 0;      // +0x18
        uint32_t mIndexCount = 0;       // +0x1c
        bool mChanged = false;          // +0x20 the totals and box are refreshed (0x346e30) while set
        nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x24 the first piece's
        std::map<Key, PieceRef, Less> mPieces;                                  // +0x28

        // 0x346e30 (segments) / 0x346f20 (posts), stdcall: when changed, the totals, the box and the vertex format (the
        // first piece's) made again. Precondition: a changed group has a piece (an unbuild erases a group with its
        // last).
        void Refresh();
    };
    using SegmentGroup = Group<FloorEdge, FloorEdgeLess>;
    using PostGroup = Group<LayerVertex, LayerVertexLess>;
    using SegmentQueue = std::map<FloorEdge, int32_t, FloorEdgeLess>;

    static constexpr size_t kSize = 0x1f4;
    static constexpr uint32_t kTypeId = 0xcc2a8ea9;
    static constexpr uint32_t kVersion = 1;
    static constexpr int32_t kDefaultDetailLevel = 4;
    static constexpr uint32_t kMaxDetailLevel = 10;
    // What queued removals carry. The queue pass (0x343f40) hands only their keys to the unbuilds (0x349260, 0x348380)
    // and nothing found reads the values.
    static constexpr int32_t kQueuedRemove = 10;
    static constexpr int32_t kQueuedSecondRemove = 11;

    // 0x340c80 (ret 4: the most-derived flag; its only caller, the factory, passes 1). Declared, not implicit: MSVC
    // gives a virtual base a vtordisp (+0x1e0, +0x1ec) only when the class declares a constructor or destructor and
    // overrides one of that base's functions, and the original's layout has both.
    cFenceGeometryNode();
    // 0x341680: the members in reverse order, then the cBaseGeometryNode part.
    ~cFenceGeometryNode() override;

    // 0x347930 (cdecl): a new node's cIFenceGeometryNode face, uncounted.
    static cIFenceGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x348240: no out, false; kIid the interface face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIFenceGeometryNode ----
    void UnidentifiedSlot3() override {}
    void UpdateChangedVertices() override;
    void UpdateChangedIndices() override;
    bool AddSegment(const FloorEdge *segment, const int32_t *style, bool now) override;
    void RemoveSegment(const FloorEdge *segment, bool now) override;
    bool BuildPost(const uint32_t *id, const LayerVertex *post, bool second) override;
    void UnbuildPost(const LayerVertex *post) override;
    void ChangeSegment(const FloorEdge *segment, const int32_t *style) override;
    void SetPostValue(const uint32_t *value, const LayerVertex *post) override { mPostValues[*post] = *value; }
    bool AddSecondSegment(const FloorEdge *segment, const int32_t *style) override;
    void RemoveSecondSegment(const FloorEdge *segment) override;
    bool ShowSegment(const FloorEdge *segment, int32_t unused) override;
    void HideSegment(const FloorEdge *segment) override;
    bool ShowPost(const LayerVertex *post, int32_t unused) override;
    void HidePost(const LayerVertex *post) override;
    void SetDetailLevel(uint32_t level) override;
    void ClearChanged() override;
    bool ListSubsetNames(const FloorEdge *segment, const uint32_t *id, GeometrySubsetNames *out) override;
    bool HasPost(const LayerVertex *post) const override { return mHiddenPosts.find(*post) != mHiddenPosts.end(); }
    void FindFenceShape(uint32_t id, bool first, bool second, cIGZUnknown **out) override;
    void MarkChanged(const char *name) override;

    // ---- cGeometryNode ----
    // 34 (0x3469b0): the queues applied and the groups refreshed, the built state dropped, the groups' subsets and
    // device buffers made, then the listeners told and asked.
    void Rebuild() override;

    // ---- the persist face (+8) ----
    void Read(ifaces::cIGZPersistReader *reader) override;   // 3: the shared body 0x2ef8a0 (not hooked)
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x349c20)
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x34a9f0)

    std::map<std::string, SegmentGroup, cGeometryNameLess> mSegmentGroups; // +0x134
    std::map<std::string, PostGroup, cGeometryNameLess> mPostGroups;       // +0x13c
    // The groups a segment's / post's pieces are filed in, one name per piece: the unbuilds (0x349260, 0x348380,
    // 0x348ee0) walk a key's equal range. The two last hold the posts of the second kind's segments, by side (the pair
    // posts 0x3424a0 / 0x342680 build through FilePost, which emplaces one name per piece with the multimap emplace
    // 0x340a60 shared by all three post maps; 0x3488b0 walks a key's equal range).
    std::multimap<FloorEdge, std::string, FloorEdgeLess> mSegmentGroupNames;           // +0x144
    std::multimap<LayerVertex, std::string, LayerVertexLess> mPostGroupNames;          // +0x14c
    std::multimap<FloorEdge, std::string, FloorEdgeLess> mSecondSegmentGroupNames;     // +0x154
    std::multimap<LayerVertex, std::string, LayerVertexLess> mSecondPostGroupNames;    // +0x15c
    std::multimap<LayerVertex, std::string, LayerVertexLess> mThirdPostGroupNames;     // +0x164
    // The size of the blocks the pieces' subset names group them by (NamePiece divides the piece's floored centre by
    // it): fewer, larger draw subsets as it grows. SetDetailLevel (0x3496f0) stores it.
    int32_t mDetailLevel = kDefaultDetailLevel; // +0x16c
    std::set<std::string, cGeometryNameLess> mChangedSegmentGroups; // +0x170 (slots 4 and 5 rewrite these)
    std::set<std::string, cGeometryNameLess> mChangedPostGroups;    // +0x178
    // The queues a rebuild applies (0x343f40), in this order: changes (removed, then added), adds, removes, the second
    // kind's adds, its removes.
    SegmentQueue mPendingAdds;           // +0x180 style
    SegmentQueue mPendingRemoves;        // +0x188 kQueuedRemove
    SegmentQueue mPendingSecondAdds;     // +0x190 style
    SegmentQueue mPendingSecondRemoves;  // +0x198 kQueuedSecondRemove
    SegmentQueue mPendingChanges;        // +0x1a0 style
    std::map<LayerVertex, uint32_t, LayerVertexLess> mPostValues; // +0x1a8 slot 11's
    // The lookups' caches (FindStyleGeometry 0x347420, FindPairGeometry 0x347300): a key's geometry container, and
    // its shape. Filled together, never emptied before the destructor.
    std::map<FenceStyleKey, CachedRef, FenceStyleKeyLess> mStylePieces;       // +0x1b0 containers
    std::map<FencePairKey, CachedRef, FencePairKeyLess> mPairPieces;          // +0x1b8 containers
    std::map<FenceStyleKey, CachedRef, FenceStyleKeyLess> mSecondStylePieces; // +0x1c0 shapes
    std::map<FencePairKey, CachedRef, FencePairKeyLess> mSecondPairPieces;    // +0x1c8 shapes
    // The segments / posts hidden by slots 15 / 17 (and shown again by 14 / 16), by ordered key. The filers read them:
    // a first-kind post's piece filed by FilePost (0x342e00) while its post is hidden is made hidden.
    std::set<FloorEdge, FloorEdgeLess> mHiddenSegments;  // +0x1d0
    std::set<LayerVertex, LayerVertexLess> mHiddenPosts; // +0x1d8 HasPost's

private:
    friend struct cFenceGeometryNodeAdapters;
    friend struct cFenceGeometryNodeTestAccess; // the differential tests' stand-ins over the private builders

    // ---- the rebuild's steps ----
    // 0x343f40: the queues applied in order (changes: unbuilt, then built; adds; removes; the second kind's adds, then
    // its removes), each emptied after.
    void ApplyQueues();
    void RefreshGroups(); // 0x346dc0: every segment group refreshed, then every post group
    // 0x346870: a draw element per group (segments, then posts; AddGroup), the bounds into the render info and the
    // first bounds record (made when missing).
    void PassGroups(uint32_t *vertexTotal, uint32_t *indexTotal);
    // The bounds into the render info and the first bounds record (made when missing): PassGroups' tail and slot 4's.
    void UpdateBounds();
    // 0x346b40: the vertex and index buffers made, locked and filled from the groups (segments, then posts); a
    // failure (a char * thrown and caught inside) resets the node.
    void MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal);
    // 0x347e80 (segments) / 0x348070 (posts): group `i`'s pieces' vertices, one after the other, at its element's
    // first vertex.
    template <class G> void FillVertices(const G &group, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i);
    // 0x347d80 (segments) / 0x347f70 (posts): group `i`'s pieces' indices at its element's first index, each moved by
    // the vertices of the pieces before it.
    template <class G> void FillIndices(const G &group, uint16_t *indices, uint32_t i);

    // ---- the partial update (slots 4 and 5) ----
    // 0x34a5b0: the queued changes rebuilt (unbuilt, then built with the new style) and the queued post values rebuilt
    // (unbuilt, then built as kind `value`), the groups of each one's names marked for the partial update; both queues
    // emptied after.
    void ApplyChangesInPlace();
    // 0x349cf0 (segments) / 0x349e00 (posts): the group `name` refreshed, its element's box set and its vertices
    // rewritten into `lock`. 0x34a0a0 / 0x34a180: its indices rewritten and its element marked changed. A name without
    // a group or a subset is skipped.
    template <class G> void UpdateGroupVertices(std::map<std::string, G, cGeometryNameLess> &groups,
                                                const std::string &name, uint8_t *lock);
    template <class G> void UpdateGroupIndices(std::map<std::string, G, cGeometryNameLess> &groups,
                                               const std::string &name, uint16_t *lock);
    // The draw element of the subset `name`: its index, or false when the node has no such subset.
    bool FindSubset(const char *name, uint32_t *index);
    // Each group a key's names give: `name` added to `changed` and the key's piece hidden or shown, the group marked
    // changed (slots 14 to 17).
    template <class G, class Names, class Key>
    void SetPiecesHidden(std::map<std::string, G, cGeometryNameLess> &groups, const Names &names, const Key &key,
                         std::set<std::string, cGeometryNameLess> &changed, bool hidden);

    // 0x347710 (the original is a thiscall that never reads ecx; ours takes no node): the scene graph's shape
    // "<name>_<name>", else "<name>_fence", counted into `out`; null for a null name or none.
    static void FindShapeByName(const char *name, cIGZUnknown **out);
    // 0x347670 (a thiscall that reads ecx only to pass it on; ours takes no node): the scene graph shape of the arch
    // model `part` (0 centre, 1 east, 2 west, 3 the arch post) of catalog arch `id` (else the default arch), counted
    // into `out`; null for another part or none.
    __declspec(noinline) static void FindArchShape(uint32_t id, uint32_t part, cIGZUnknown **out);

    // ---- the post builders ----
    // (Kept out of line, as the original's: the tests stand in for each on both sides.)
    // 0x347420: the shape and geometry container of a fence style, counted into `shape` and `container` (from the style
    // caches; on a miss looked up by FindFenceShape, made by the shape, and cached when both are there). Callers pass
    // both null.
    __declspec(noinline) void FindStyleGeometry(const FenceStyleKey *key, cIGZUnknown **shape, cIGZUnknown **container);
    // 0x347300: the same for an arch part (the pair caches, FindArchShape).
    __declspec(noinline) void FindPairGeometry(const FencePairKey *key, cIGZUnknown **shape, cIGZUnknown **container);
    // 0x347060: `name` filled in for a piece on `edge` (a post: both ends the same): the material, the room and the
    // block of the edge's centre, the link index, the kind, the group and (not -1) the second kind's side.
    __declspec(noinline) void NamePiece(const FloorEdge *edge, uint32_t linkIndex, const char *material,
                                        const char *group, cFencePieceName *name, int32_t pairSide);
    // 0x3461f0: a piece per group of the container, its triangles placed by `transform` (column-major 4x4), named and
    // filed for the post (`second` / `third`: a pair post of that side; neither: a first-kind post).
    __declspec(noinline) void BuildPostPiece(const LayerVertex *post, cIGZUnknown *shape, cIGZUnknown *container,
                                             const float *transform, bool second, bool third);
    // 0x342e00: `piece` filed in the post group `name` (made when missing, marked changed) and the name filed for the
    // post in the side's names; a first-kind piece of a hidden post is made hidden.
    void FilePost(const LayerVertex *post, cFencePiece *piece, const char *name, bool second, bool third);

    // ---- the segment builders ----
    // (Kept out of line, as the original's: the tests stand in for each on both sides.)
    // 0x343b90: a first-kind segment's pieces built and filed: the wall the partitions give for it, on the ground
    // (raised on a deck foundation), turned along it and sloped by its rise; the style's rail model (the diagonal one
    // on a diagonal). True always.
    __declspec(noinline) bool BuildSegment(const FloorEdge *segment, const int32_t *style);
    // 0x341f40: a second-kind (arch) segment's pieces built and filed, then each end's pair post: taken out where a
    // wall carries on past that end, else built as that end's arch post.
    __declspec(noinline) void BuildSecondSegment(const FloorEdge *segment, const int32_t *style);
    // 0x348380: a second-kind segment's pieces taken out of the groups its names give (a group left empty erased, else
    // marked changed), then its names; then each end's pair post taken out, or, where a second-kind wall carries on past
    // that end, built as that wall's post on that side.
    __declspec(noinline) void UnbuildSecondSegment(const FloorEdge *segment);
    // 0x3440b0: a piece per group of the container, its triangles placed by `transform`, named and filed for the
    // (ordered) segment; `second`: the second kind's.
    __declspec(noinline) void BuildSegmentPiece(const FloorEdge *segment, cIGZUnknown *shape, cIGZUnknown *container,
                                                const float *transform, bool diagonal, bool second);
    // 0x342860: `piece` filed in the segment group `name` (made when missing, marked changed) and the name filed for
    // the segment in the kind's names; a first-kind piece of a hidden segment is made hidden.
    void FileSegment(const FloorEdge *segment, cFencePiece *piece, const char *name, bool second);
    // 0x3424a0 (part 1) / 0x342680 (part 2): the arch post at a second-kind segment's end built, turned by `angle`
    // (radians about z) and filed as a pair post (`alongX`: the segment runs along x, its posts are the second side's,
    // else the third's). False when the arch has no such part.
    __declspec(noinline) bool BuildPairEndPost(const LayerVertex *post, const uint32_t *id, float angle, bool alongX);
    __declspec(noinline) bool BuildPairStartPost(const LayerVertex *post, const uint32_t *id, float angle, bool alongX);
    // The two's shared body (the original repeats it in each, with the part's key).
    bool BuildPairPost(const LayerVertex *post, const FencePairKey &key, float angle, bool alongX);
    // 0x3488b0: the pair post's pieces taken out of the groups its names on that side give (`second`: the second side's
    // names, else the third's; a missing group skipped), then its names.
    __declspec(noinline) void UnbuildPairPost(const LayerVertex *post, bool second);
    // 0x349260: the segment's pieces taken out of the groups its names give (a group left empty erased, else marked
    // changed), then its names. A name whose group is gone ends the walk.
    void UnbuildSegment(const FloorEdge *segment);

    // ---- the subset names (slot 20's) ----
    // 0x345b20: the names of the groups an ordered segment's pieces are filed in (`flags` 0x100: the first
    // kind's names, else the second's) appended to `names`, each with `flags` in its value.
    __declspec(noinline) void ListSegmentSubsets(const FloorEdge *segment, int32_t flags, GeometrySubsetNames *names);
    // 0x3446f0: the same for a post: its first-kind names, then (`pair`) its second and third sides'.
    __declspec(noinline) void ListPostSubsets(const LayerVertex *post, int32_t flags, GeometrySubsetNames *names,
                                              bool pair);

    static void CheckLayout(); // never called
};

using cFencePiece = cFenceGeometryNode::cFencePiece;
using cFenceSegmentPiece = cFenceGeometryNode::cFenceSegmentPiece;
using cFenceVertexPiece = cFenceGeometryNode::cFenceVertexPiece;

// The RVA hooks' entry points (src/hook/tables/cFenceGeometryNode.cpp; the factory is Create itself).
struct cFenceGeometryNodeAdapters {
    using Self = cFenceGeometryNode;
    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived); // 0x340c80
};

} // namespace nTSSG

#pragma warning(pop)
