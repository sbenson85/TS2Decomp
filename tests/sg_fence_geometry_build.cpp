// nTSSG::cFenceGeometryNode's pieces and rebuild steps (lane 261211h, WL-F1b) against the original, each called direct.
//
//   SG_FencePiece  the piece constructor 0x3411c0 on a raw block (its table, its members), and the three deleting
//                  destructors 0x341e20 (cFencePiece), 0x341e50 (cFenceSegmentPiece), 0x341e80 (cFenceVertexPiece; all
//                  three through the destructor body 0x341930) with any flags, on a piece of our class filled at random.
//                  The deletes are noted by size; a kept block's table is the one the base destructor leaves.
//   SG_Fence_Build the rebuild's steps on a node with random groups, pieces and names: the group refresh 0x346e30
//                  (segments) / 0x346f20 (posts), stdcall; every group 0x346dc0; the element pass 0x346870; the device
//                  buffers 0x346b40 on every early exit; the index fills 0x347d80 / 0x347f70 and the vertex fills
//                  0x347e80 / 0x348070 at random elements and formats; the segment unbuild 0x349260 of a filed or a
//                  random segment.
//
// The node's services are the merged node's stands (tests/sg_merged_geometry_fakes.h); AddGroup files each group's
// subset as the real one does (fencefx::NameGroup). The rebuild as a whole, through the queues, is SG_Fence_Ops'.
//
// Narrowings: the pieces' (fencefx::FillPiece); a group with no piece is never marked changed (the refresh reads its
// first piece: no builder leaves one so, an unbuild erases a group with its last); a segment's name is filed only with
// its piece in that group (settled in WL-F1e: every filer, 0x342860 and 0x342e00, files the piece in that group's map
// first, at 0x342ce9, then the name, at 0x342dcd; every remover, 0x349260, 0x348ee0, 0x348380 and 0x3488b0, takes the
// pieces out under the names, then the names, so no remover leaves a name without its piece). The
// original's unbuild, when that group has no piece for the segment (the lookup at 0x3493c1 misses), calls _Extract
// (0x15feb0) at 0x3493ee on [esi+0x50], the map's header node: undefined, never reached by a filed name. Every group has
// a vertex format (the refresh makes one for each group it has a piece for) when the device buffers are filled; the
// fills' elements stay inside the stand locks.
#include "sg_fence_fx.h"
#include "sg_merged_geometry_fakes.h"
#include "sg_render_world_fx.h"
#include "vt_pairs.h"

#include "lotfx_node_tests.h"
#include "sg/cFenceGeometryNode.h"

#include <bit>
#include <type_traits>

namespace {

using drawfx::P;
using mgfx::w;
using fencefx::Node;
using fencefx::Piece;
using fencefx::SegmentPiece;
using fencefx::VertexPiece;
using Access = nTSSG::cFenceGeometryNodeTestAccess;
using Face = nTSSG::cIFenceGeometryNode;
using nTSSG::FloorEdge;
using nTSWorld::LayerVertex;

constexpr uint32_t kFactory = 0x347930;
constexpr uint32_t kFaceOffset = 0x1e4;
constexpr uint32_t kPieceTable = 0xdb98a4, kSegmentPieceTable = 0xdb98c0, kVertexPieceTable = 0xdb98dc;
constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};

// ---- the inputs: a 3 x 3 grid on two levels ----
FloorEdge RandomEdge(std::mt19937 &rng)
{
    FloorEdge e{};
    const int32_t level = int32_t(rng() % 2);
    const float x = float(rng() % 3), y = float(rng() % 3);
    const bool across = rng() % 2;
    e.point[0] = {x, y, level};
    e.point[1] = {across ? x + 1.0f : x, across ? y : y + 1.0f, level};
    if (rng() % 2) std::swap(e.point[0], e.point[1]);
    return e;
}
FloorEdge RandomKey(std::mt19937 &rng)
{
    const FloorEdge e = RandomEdge(rng);
    FloorEdge key;
    nTSSG::cFloorThicknessGeometryNode::OrderEdge(&key, &e);
    return key;
}
LayerVertex RandomPost(std::mt19937 &rng)
{
    LayerVertex v;
    v.x = float(rng() % 3);
    v.y = float(rng() % 3);
    v.level = int32_t(rng() % 2);
    return v;
}
nGZGraphic4::cIVertexFormat *FormatOf(unsigned k)
{
    return reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&w.formats[k % mgfx::kFormats]);
}

// ---- the table a piece's +0 is left at ----
// The game RVA of the registered table `word` is on that side, or ~0 when it is none.
uint32_t TableRva(uint32_t word, bool original)
{
    size_t n = 0;
    const vtpair::Pair *const pairs = vtpair::Pairs(n);
    for (size_t i = 0; i < n; ++i)
        if (word == (original ? pairs[i].game : pairs[i].ours)) return pairs[i].gameRva;
    return ~0u;
}
uint32_t Word0(const void *block) { return *static_cast<const uint32_t *>(block); }

void NotePiece(const char *label, const Piece &piece)
{
    difftest::NotCounted bookkeeping;
    std::vector<uint32_t> words{uint32_t(piece.mBuffers.mNormals.size()), uint32_t(piece.mBuffers.mPositions.capacity())};
    fencefx::PieceWords(words, piece);
    mgfx::Bits(words, &piece.mBox, sizeof piece.mBox);
    mgfx::EmitChunks(label, words);
}

void PieceBuild(uint32_t seed, drawfx::Cells &cells) { mgfx::Build(seed, cells); }

} // namespace

DIFF_TEST(SG_FencePiece, 0x3411c0)
{
    // Also reached: the destructor body 0x341930 and the deleting destructors 0x341e20, 0x341e50, 0x341e80.
    mgfx::Scope scope;
    using Construct = Piece *(__fastcall *)(Piece *, void *);
    unsigned modes[4] = {}, deleted = 0, kept = 0;
    sgfx::CheckSides(ctx, "fence piece", 400, PieceBuild, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 4;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        const vtpair::Side side = original ? vtpair::Side::Original : vtpair::Side::Ours;
        const char *const sideName = original ? "original" : "our";
        shape::DeleteRecorder deletes;
        if (mode == 0) { // the constructor on a raw block, then the side's own deleting destructor
            void *const block = ::operator new(Piece::kSize);
            std::memset(block, 0xcd, Piece::kSize);
            Piece *const piece = original ? ctx.Original<Construct>(0x3411c0)(static_cast<Piece *>(block), nullptr)
                                          : ::new (block) Piece;
            drawfx::Note("constructed", uint8_t(piece == block));
            if (!vtpair::IsTableOf(Word0(block), side, kPieceTable))
                ctx.Fail("%s side: a constructed piece does not store table 0x%x", sideName, kPieceTable);
            NotePiece("constructed", *piece);
            fencefx::FillPiece(*piece, rng);
            using Fn = Piece *(__fastcall *)(Piece *, void *, uint32_t);
            deletes.Begin();
            if (original)
                ctx.Original<Fn>(0x341e20)(piece, nullptr, 1);
            else
                delete piece;
            deletes.End();
            rwfx::NoteDeletes(deletes, static_cast<uint8_t *>(block));
            if (!deletes.Deleted(block)) ctx.Fail("%s side: the constructed piece is not deleted", sideName);
            deletes.Release();
            return;
        }
        // A piece of our class (both sides), destroyed by the side's deleting destructor of that class.
        const uint32_t flags = kFlags[rng() % 8];
        drawfx::Note("flags", flags);
        // Each class through its own deleting destructor (the original's: P *(__fastcall *)(P *, void *, uint32_t)); ours
        // through delete (flag 1) or the destructor alone.
        const auto destroy = [&](auto *piece, uint32_t table, uint32_t rva) {
            using P = std::remove_pointer_t<decltype(piece)>;
            if (!vtpair::IsTableOf(Word0(piece), vtpair::Side::Ours, table))
                ctx.Fail("mode %u: our piece does not store the pair of table 0x%x", mode, table);
            fencefx::FillPiece(*piece, rng);
            const P *result = piece;
            deletes.Begin();
            if (original)
                result = ctx.Original<P *(__fastcall *)(P *, void *, uint32_t)>(rva)(piece, nullptr, flags);
            else if (flags & 1)
                delete piece;
            else
                piece->~P();
            deletes.End();
            drawfx::Note("result", uint8_t(result == piece));
            rwfx::NoteDeletes(deletes, reinterpret_cast<const uint8_t *>(piece));
            const bool gone = deletes.Deleted(piece);
            if (gone != ((flags & 1) != 0)) ctx.Fail("flags %x: the piece %s", flags, gone ? "deleted" : "kept");
            deletes.Release();
            if (!gone) {
                // the base destructor's table, the last one stored; the block (destroyed) freed raw
                const uint32_t left = TableRva(Word0(piece), original);
                if (left == ~0u) ctx.Fail("%s side: a destroyed piece is left at no registered table", sideName);
                drawfx::Note("left table", left);
                ::operator delete(piece);
            }
            if (!original) ++(gone ? deleted : kept);
        };
        if (mode == 1) {
            destroy(new Piece, kPieceTable, 0x341e20);
        } else if (mode == 2) {
            auto *const segment = new SegmentPiece;
            segment->mEdge = RandomKey(rng);
            destroy(segment, kSegmentPieceTable, 0x341e50);
        } else {
            auto *const vertex = new VertexPiece;
            vertex->mPost = RandomPost(rng);
            destroy(vertex, kVertexPieceTable, 0x341e80);
        }
    });
    for (unsigned k = 0; k < 4; ++k)
        if (modes[k] < 60) ctx.Fail("mode %u hit %u times", k, modes[k]);
    if (deleted < 60 || kept < 60) ctx.Fail("paths: deleted %u, kept %u", deleted, kept);
}

namespace {

uint8_t *gBase = nullptr;

Node *NodeAt(uint8_t *base) { return reinterpret_cast<Node *>(base); }
Face *FaceAt(uint8_t *base) { return reinterpret_cast<Face *>(base + kFaceOffset); }

uint8_t *Make(difftest::Context &ctx, bool original)
{
    using Factory = Face *(__cdecl *)();
    Face *const face = original ? ctx.Original<Factory>(kFactory)() : Node::Create();
    uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
    drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
    gBase = base;
    fencefx::gNode = NodeAt(base);
    face->AddRef();
    return base;
}

nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> FormatRef(std::mt19937 &rng)
{
    return nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat>(FormatOf(rng()));
}
template <class G> void FillGroup(G &group, std::mt19937 &rng)
{
    float *const box = &group.mBox.min.x;
    for (int k = 0; k < 6; ++k) box[k] = fencefx::Coordinate(rng);
    group.mVertexCount = rng() % 40;
    group.mIndexCount = rng() % 40;
    if (!group.mFormat.mPtr) group.mFormat = FormatRef(rng);
}

// Groups of each kind under any spelling, each with 0-3 pieces and their names; some names point at no group (the
// unbuild stops there). Answers the segments filed.
std::vector<FloorEdge> Populate(Node &n, std::mt19937 &rng)
{
    std::vector<FloorEdge> filed;
    for (unsigned g = rng() % 4; g; --g) {
        const char *const name = fencefx::kGroupNames[rng() % 4];
        Node::SegmentGroup &group = n.mSegmentGroups[name];
        FillGroup(group, rng);
        for (unsigned k = rng() % 4; k; --k) {
            const FloorEdge key = RandomKey(rng);
            if (group.mPieces.find(key) != group.mPieces.end()) continue;
            group.mPieces.emplace(key, fencefx::MakeSegmentPiece(key, rng));
            n.mSegmentGroupNames.emplace(key, name);
            filed.push_back(key);
            if (rng() % 8 == 0) n.mSegmentGroupNames.emplace(key, "never_filed");
        }
    }
    for (unsigned g = rng() % 4; g; --g) {
        Node::PostGroup &group = n.mPostGroups[fencefx::kGroupNames[rng() % 4]];
        FillGroup(group, rng);
        for (unsigned k = rng() % 4; k; --k) {
            const LayerVertex post = RandomPost(rng);
            if (group.mPieces.find(post) == group.mPieces.end())
                group.mPieces.emplace(post, fencefx::MakePostPiece(post, rng));
        }
    }
    for (auto &entry : n.mSegmentGroups) entry.second.mChanged = !entry.second.mPieces.empty() && rng() % 3 != 0;
    for (auto &entry : n.mPostGroups) entry.second.mChanged = !entry.second.mPieces.empty() && rng() % 3 != 0;
    return filed;
}

void NoteNode(const char *label, uint8_t *base)
{
    difftest::NotCounted bookkeeping;
    const Node *const n = NodeAt(base);
    std::vector<uint32_t> words{uint32_t(n->mElements.size())};
    for (const auto &e : n->mElements) words.insert(words.end(), {e.mFirstIndex, e.mBaseVertex, e.mPrepared});
    words.insert(words.end(), {uint32_t(n->mSubsets.size()), uint32_t(n->mRecords.size()), n->mRenderInfo.mElementCount,
                               n->mBoundsInfo, uint32_t(n->mBoundingBoxes.size()),
                               uint32_t(n->mBoundsRecords == n->mBoundingBoxes.data()),
                               uint32_t(n->mIndexArray.mPtr != nullptr), uint32_t(n->mVertexArray.mPtr != nullptr)});
    mgfx::Bits(words, &n->mRenderInfo.mBox, sizeof n->mRenderInfo.mBox);
    for (const auto &r : n->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
    mgfx::EmitChunks(label, words);
    fencefx::NoteGroups(label, *n);
}
void NoteIndexLock(const char *label)
{
    difftest::NotCounted bookkeeping;
    std::vector<uint32_t> words;
    mgfx::Bits(words, w.indexLock, sizeof w.indexLock);
    mgfx::EmitChunks(label, words);
}

// The services' answers: every early exit of the device buffers (path 0-4), and random bounds and formats.
void SetWorld(unsigned path, std::mt19937 &rng)
{
    w.graphics.value[1] = path == 0 ? 0xffffffffu : rng() % 3;
    w.device.value[0] = path == 1 ? 0u : 1u;
    w.resetAnswer = path == 2 ? 0x100u : 1u;
    w.arrays[0].value[0] = path == 3 ? 0u : 1u;
    w.arrays[1].value[0] = path == 4 ? 0u : 1u;
    w.arrays[0].value[1] = w.arrays[1].value[1] = 0;
    for (auto &v : w.boundsFloats) v = std::bit_cast<uint32_t>(fencefx::Coordinate(rng));
    w.boundsElsewhere = rng() % 4 == 0;
    w.addGroupAnswer = rng();
    w.copyAnswer = rng();
    for (auto &f : w.formats) { // a stream (or none), its elements, its stride
        f.value[0] = rng() % 4 != 0;
        f.value[1] = rng() % 4;
        f.value[2] = 4 * (1 + rng() % 4);
        f.value[3] = rng();
        f.On(7, &lotfx::nodetests::PlainElement);
    }
}

// Random elements for the fills: their first index and vertex inside the stand locks.
void RandomElements(Node &n, std::mt19937 &rng)
{
    n.mElements.clear();
    for (unsigned k = 1 + rng() % 6; k; --k) {
        nGZSceneGraph::cGeometryNodeElement &e = n.mElements.emplace_back();
        e.mFirstIndex = rng() % 0x300;
        e.mBaseVertex = rng() % 0x100;
    }
}
// The elements as the element pass makes them: one per group (segments, then posts), the totals running.
void PassedElements(Node &n, uint32_t *vertexTotal, uint32_t *indexTotal)
{
    n.mElements.clear();
    auto add = [&](const auto &group) {
        nGZSceneGraph::cGeometryNodeElement &e = n.mElements.emplace_back();
        e.mFirstIndex = *indexTotal;
        e.mBaseVertex = *vertexTotal;
        for (const auto &entry : group.mPieces) {
            *vertexTotal += uint32_t(entry.second.mPtr->mBuffers.mPositions.size());
            *indexTotal += uint32_t(entry.second.mPtr->mIndices.size());
        }
    };
    for (const auto &entry : n.mSegmentGroups) add(entry.second);
    for (const auto &entry : n.mPostGroups) add(entry.second);
}
template <class Map> auto *GroupAt(Map &groups, uint32_t k)
{
    auto it = groups.begin();
    std::advance(it, k % groups.size());
    return &it->second;
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    mgfx::Build(seed, cells);
    for (const char *t : fencefx::kGroupNames) sgfx::gPool.Handle(t);
    sgfx::gPool.Handle("never_filed");
    gBase = nullptr;
}

} // namespace

DIFF_TEST(SG_Fence_Build, 0x346870)
{
    // Also reached: 0x346e30, 0x346f20, 0x346dc0, 0x346b40, 0x347d80, 0x347e80, 0x347f70, 0x348070, 0x349260.
    mgfx::Scope scope;
    fencefx::Hooks hooks;
    unsigned ops[10][2] = {}; // [op][a path inside it]
    unsigned devicePaths[6] = {};
    sgfx::CheckSides(ctx, "fence build", 400, Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 8192);
        uint8_t *const base = Make(ctx, original);
        if (!original) scope.stands.Ours(base);
        Node &node = *NodeAt(base);
        std::vector<FloorEdge> filed = Populate(node, rng);
        NoteNode("populated", base);
        for (int step = 0; step < 8; ++step) {
            unsigned op = rng() % 10;
            if ((op == 0 || op == 5 || op == 7) && node.mSegmentGroups.empty()) op = 2;
            if ((op == 1 || op == 6 || op == 8) && node.mPostGroups.empty()) op = 2;
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            drawfx::Note("op", op);
            const unsigned path = rng() % 6;
            SetWorld(path, rng);
            unsigned seen = 0;
            switch (op) {
            case 0: {
                Node::SegmentGroup *const group = GroupAt(node.mSegmentGroups, rng());
                seen = group->mChanged;
                using Fn = void(__stdcall *)(Node::SegmentGroup *);
                if (original)
                    ctx.Original<Fn>(0x346e30)(group);
                else
                    group->Refresh();
                break;
            }
            case 1: {
                Node::PostGroup *const group = GroupAt(node.mPostGroups, rng());
                seen = group->mChanged;
                using Fn = void(__stdcall *)(Node::PostGroup *);
                if (original)
                    ctx.Original<Fn>(0x346f20)(group);
                else
                    group->Refresh();
                break;
            }
            case 2: {
                seen = node.mSegmentGroups.empty() && node.mPostGroups.empty();
                using Fn = void(__fastcall *)(Node *, void *);
                if (original)
                    ctx.Original<Fn>(0x346dc0)(&node, nullptr);
                else
                    Access::Run::RefreshGroups(node);
                break;
            }
            case 3: { // the element pass, onto elements and bounds records already there or not
                if (rng() % 2) node.mElements.clear();
                if (rng() % 2) node.mSubsets.clear();
                if (rng() % 4 == 0) { // records already there are kept, not remade
                    node.mBoundingBoxes.resize(2);
                    node.mBoundsRecords = node.mBoundingBoxes.data();
                    node.mBoundsInfo = 2;
                }
                seen = !node.mBoundingBoxes.empty();
                fencefx::gSubsetSkew = rng() % 4 == 0 ? 2 : 0;
                uint32_t totals[2] = {rng() % 8, rng() % 8};
                using Fn = void(__fastcall *)(Node *, void *, uint32_t *, uint32_t *);
                if (original)
                    ctx.Original<Fn>(0x346870)(&node, nullptr, &totals[0], &totals[1]);
                else
                    Access::Run::PassGroups(node, &totals[0], &totals[1]);
                drawfx::Note("totals", {totals[0], totals[1]});
                break;
            }
            case 4: { // the device buffers, on each early exit
                for (auto &entry : node.mSegmentGroups)
                    if (!entry.second.mFormat.mPtr) entry.second.mFormat = FormatRef(rng);
                for (auto &entry : node.mPostGroups)
                    if (!entry.second.mFormat.mPtr) entry.second.mFormat = FormatRef(rng);
                uint32_t vertexTotal = 0, indexTotal = 0;
                PassedElements(node, &vertexTotal, &indexTotal);
                if (rng() % 8 == 0) indexTotal = 0; // nothing unlocked
                vertexTotal += rng() % 4;
                seen = indexTotal != 0;
                if (!original) ++devicePaths[path];
                using Fn = void(__fastcall *)(Node *, void *, uint32_t, uint32_t);
                if (original)
                    ctx.Original<Fn>(0x346b40)(&node, nullptr, vertexTotal, indexTotal);
                else
                    Access::Run::MakeDeviceBuffers(node, vertexTotal, indexTotal);
                NoteIndexLock("index lock");
                break;
            }
            case 5:
            case 6: { // a group's indices at an element
                RandomElements(node, rng);
                const uint32_t i = rng() % uint32_t(node.mElements.size());
                uint16_t *const indices = w.indexLock;
                if (op == 5) {
                    const Node::SegmentGroup *const group = GroupAt(node.mSegmentGroups, rng());
                    for (const auto &entry : group->mPieces) seen |= entry.second.mPtr->mHidden;
                    using Fn = void(__fastcall *)(Node *, void *, const Node::SegmentGroup *, uint16_t *, uint32_t);
                    if (original)
                        ctx.Original<Fn>(0x347d80)(&node, nullptr, group, indices, i);
                    else
                        Access::Run::FillIndices(node, *group, indices, i);
                } else {
                    const Node::PostGroup *const group = GroupAt(node.mPostGroups, rng());
                    for (const auto &entry : group->mPieces) seen |= entry.second.mPtr->mHidden;
                    using Fn = void(__fastcall *)(Node *, void *, const Node::PostGroup *, uint16_t *, uint32_t);
                    if (original)
                        ctx.Original<Fn>(0x347f70)(&node, nullptr, group, indices, i);
                    else
                        Access::Run::FillIndices(node, *group, indices, i);
                }
                NoteIndexLock("index lock");
                break;
            }
            case 7:
            case 8: { // a group's vertices at an element, in a format
                RandomElements(node, rng);
                const uint32_t i = rng() % uint32_t(node.mElements.size());
                const unsigned k = rng() % mgfx::kFormats;
                nGZGraphic4::cIVertexFormat *const format = FormatOf(k);
                seen = w.formats[k].value[0] != 0;
                uint8_t *const lock = w.vertexLock;
                if (op == 7) {
                    const Node::SegmentGroup *const group = GroupAt(node.mSegmentGroups, rng());
                    using Fn = void(__fastcall *)(Node *, void *, const Node::SegmentGroup *, uint8_t *,
                                                  nGZGraphic4::cIVertexFormat *, uint32_t);
                    if (original)
                        ctx.Original<Fn>(0x347e80)(&node, nullptr, group, lock, format, i);
                    else
                        Access::Run::FillVertices(node, *group, lock, format, i);
                } else {
                    const Node::PostGroup *const group = GroupAt(node.mPostGroups, rng());
                    using Fn = void(__fastcall *)(Node *, void *, const Node::PostGroup *, uint8_t *,
                                                  nGZGraphic4::cIVertexFormat *, uint32_t);
                    if (original)
                        ctx.Original<Fn>(0x348070)(&node, nullptr, group, lock, format, i);
                    else
                        Access::Run::FillVertices(node, *group, lock, format, i);
                }
                break;
            }
            default: { // a segment unbuilt: one filed (either way round) or any
                FloorEdge segment = RandomEdge(rng);
                if (!filed.empty() && rng() % 4 != 0) {
                    segment = filed[rng() % filed.size()];
                    if (rng() % 2) std::swap(segment.point[0], segment.point[1]);
                }
                FloorEdge key;
                nTSSG::cFloorThicknessGeometryNode::OrderEdge(&key, &segment);
                seen = node.mSegmentGroupNames.find(key) != node.mSegmentGroupNames.end();
                using Fn = void(__fastcall *)(Node *, void *, const FloorEdge *);
                if (original)
                    ctx.Original<Fn>(0x349260)(&node, nullptr, &segment);
                else
                    Access::Run::UnbuildSegment(node, &segment);
                break;
            }
            }
            if (!original) ++ops[op][seen ? 1 : 0];
            NoteNode("after", base);
            mgfx::NoteRefs("refs");
            if (rng() % 8 == 0) filed = Populate(node, rng); // more groups and pieces
        }
        drawfx::Note("last release", FaceAt(base)->Release());
        gBase = nullptr;
        fencefx::gNode = nullptr;
        mgfx::NoteRefs("refs after");
        sgfx::gPool.NoteCounts();
    });
    w.manager.Drop();
    for (unsigned op = 0; op < 10; ++op)
        for (unsigned path = 0; path < 2; ++path) {
            if (op == 2 && path == 1) continue; // no groups at all: seen, not required
            if (ops[op][path] < 40) ctx.Fail("op %u path %u hit %u times", op, path, ops[op][path]);
        }
    for (unsigned path = 0; path < 6; ++path)
        if (devicePaths[path] < 40) ctx.Fail("device path %u hit %u times", path, devicePaths[path]);
}

// Our three piece tables, paired with the game's (SG_FencePiece checks a piece of ours stores its pair).
extern "C" const uint8_t ts2_cFencePiece_vftable;
extern "C" const uint8_t ts2_cFenceSegmentPiece_vftable;
extern "C" const uint8_t ts2_cFenceVertexPiece_vftable;
#pragma comment(linker, "/alternatename:_ts2_cFencePiece_vftable=??_7cFencePiece@cFenceGeometryNode@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cFenceSegmentPiece_vftable=??_7cFenceSegmentPiece@cFenceGeometryNode@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cFenceVertexPiece_vftable=??_7cFenceVertexPiece@cFenceGeometryNode@nTSSG@@6B@")
namespace {
const vtpair::Entry kFencePiecePairs[] = {
    {"cFenceGeometryNode::cFencePiece", kPieceTable, [] { return static_cast<const void *>(&ts2_cFencePiece_vftable); }},
    {"cFenceGeometryNode::cFenceSegmentPiece", kSegmentPieceTable,
     [] { return static_cast<const void *>(&ts2_cFenceSegmentPiece_vftable); }},
    {"cFenceGeometryNode::cFenceVertexPiece", kVertexPieceTable,
     [] { return static_cast<const void *>(&ts2_cFenceVertexPiece_vftable); }},
};
REGISTER_VT_PAIRS(kFencePiecePairs);
} // namespace
