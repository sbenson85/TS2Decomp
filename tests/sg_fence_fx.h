// Shared fixtures for the nTSSG::cFenceGeometryNode tests (tests/sg_fence_geometry_node.cpp, sg_fence_geometry_build.cpp):
// pieces with random contents, the groups' words, and the AddGroup hooks that name a group's box and file its subset.
#pragma once

#include "sg_merged_geometry_fakes.h"

#include "sg/cFenceGeometryNode.h"

#include <random>
#include <vector>

// The node's private steps and builders, for the tests that call ours direct and the stand-ins over them (one
// definition for both test files).
struct nTSSG::cFenceGeometryNodeTestAccess {
    using Node = cFenceGeometryNode;
    // Direct calls on a node, for the tests that run ours (not through the member pointers below: the node inherits
    // virtually, and a call through one of them reaches the member with a wrong `this` under MSVC 14.40).
    struct Run {
        static void RefreshGroups(Node &n) { n.RefreshGroups(); }
        static void PassGroups(Node &n, uint32_t *vertices, uint32_t *indices) { n.PassGroups(vertices, indices); }
        static void MakeDeviceBuffers(Node &n, uint32_t vertices, uint32_t indices) { n.MakeDeviceBuffers(vertices, indices); }
        template <class G>
        static void FillVertices(Node &n, const G &group, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i)
        {
            n.FillVertices(group, lock, format, i);
        }
        template <class G> static void FillIndices(Node &n, const G &group, uint16_t *indices, uint32_t i)
        {
            n.FillIndices(group, indices, i);
        }
        static void UnbuildSegment(Node &n, const FloorEdge *segment) { n.UnbuildSegment(segment); }
        static void FindStyleGeometry(Node &n, const FenceStyleKey *key, cIGZUnknown **shape, cIGZUnknown **container)
        {
            n.FindStyleGeometry(key, shape, container);
        }
        static void FindPairGeometry(Node &n, const FencePairKey *key, cIGZUnknown **shape, cIGZUnknown **container)
        {
            n.FindPairGeometry(key, shape, container);
        }
        static void NamePiece(Node &n, const FloorEdge *edge, uint32_t link, const char *material, const char *group,
                              cFencePieceName *name, int32_t pairSide)
        {
            n.NamePiece(edge, link, material, group, name, pairSide);
        }
        static void BuildPostPiece(Node &n, const LayerVertex *post, cIGZUnknown *shape, cIGZUnknown *container,
                                   const float *transform, bool second, bool third)
        {
            n.BuildPostPiece(post, shape, container, transform, second, third);
        }
        static bool BuildSegment(Node &n, const FloorEdge *segment, const int32_t *style)
        {
            return n.BuildSegment(segment, style);
        }
        static void BuildSecondSegment(Node &n, const FloorEdge *segment, const int32_t *style)
        {
            n.BuildSecondSegment(segment, style);
        }
        static void UnbuildSecondSegment(Node &n, const FloorEdge *segment) { n.UnbuildSecondSegment(segment); }
        static void BuildSegmentPiece(Node &n, const FloorEdge *segment, cIGZUnknown *shape, cIGZUnknown *container,
                                      const float *transform, bool diagonal, bool second)
        {
            n.BuildSegmentPiece(segment, shape, container, transform, diagonal, second);
        }
        static bool BuildPairEndPost(Node &n, const LayerVertex *post, const uint32_t *id, float angle, bool alongX)
        {
            return n.BuildPairEndPost(post, id, angle, alongX);
        }
        static bool BuildPairStartPost(Node &n, const LayerVertex *post, const uint32_t *id, float angle, bool alongX)
        {
            return n.BuildPairStartPost(post, id, angle, alongX);
        }
        static void UnbuildPairPost(Node &n, const LayerVertex *post, bool second) { n.UnbuildPairPost(post, second); }
        static void ListSegmentSubsets(Node &n, const FloorEdge *segment, int32_t flags, GeometrySubsetNames *names)
        {
            n.ListSegmentSubsets(segment, flags, names);
        }
        static void ListPostSubsets(Node &n, const LayerVertex *post, int32_t flags, GeometrySubsetNames *names,
                                    bool pair)
        {
            n.ListPostSubsets(post, flags, names, pair);
        }
    };
    // the rebuild's steps (sg_fence_geometry_build.cpp)
    static constexpr auto RefreshGroups = &Node::RefreshGroups;
    static constexpr auto PassGroups = &Node::PassGroups;
    static constexpr auto MakeDeviceBuffers = &Node::MakeDeviceBuffers;
    static constexpr auto FillSegmentVertices = &Node::FillVertices<Node::SegmentGroup>;
    static constexpr auto FillPostVertices = &Node::FillVertices<Node::PostGroup>;
    static constexpr auto FillSegmentIndices = &Node::FillIndices<Node::SegmentGroup>;
    static constexpr auto FillPostIndices = &Node::FillIndices<Node::PostGroup>;
    static constexpr auto UnbuildSegment = &Node::UnbuildSegment;
    static constexpr auto ApplyQueues = &Node::ApplyQueues;
    // the lookups and the post builders
    static constexpr auto FindShapeByName = &Node::FindShapeByName;
    static constexpr auto FindArchShape = &Node::FindArchShape;
    static constexpr auto FindStyleGeometry = &Node::FindStyleGeometry;
    static constexpr auto FindPairGeometry = &Node::FindPairGeometry;
    static constexpr auto NamePiece = &Node::NamePiece;
    static constexpr auto BuildPostPiece = &Node::BuildPostPiece;
    static constexpr auto FilePost = &Node::FilePost;
    // the segment builders and the subset names
    static constexpr auto BuildSegment = &Node::BuildSegment;
    static constexpr auto BuildSecondSegment = &Node::BuildSecondSegment;
    static constexpr auto UnbuildSecondSegment = &Node::UnbuildSecondSegment;
    static constexpr auto BuildSegmentPiece = &Node::BuildSegmentPiece;
    static constexpr auto FileSegment = &Node::FileSegment;
    static constexpr auto BuildPairEndPost = &Node::BuildPairEndPost;
    static constexpr auto BuildPairStartPost = &Node::BuildPairStartPost;
    static constexpr auto UnbuildPairPost = &Node::UnbuildPairPost;
    static constexpr auto ListSegmentSubsets = &Node::ListSegmentSubsets;
    static constexpr auto ListPostSubsets = &Node::ListPostSubsets;
};

namespace fencefx {

using Node = nTSSG::cFenceGeometryNode;
using Piece = Node::cFencePiece;
using SegmentPiece = Node::cFenceSegmentPiece;
using VertexPiece = Node::cFenceVertexPiece;

// The four spellings, three groups (the group maps compare names without case).
inline const char *const kGroupNames[] = {"fence_picket", "fence_iron", "Fence_Picket", "railing"};

inline float Coordinate(std::mt19937 &rng) { return float(int(rng() % 2001) - 1000) / 8.0f; }

// Every piece holds whole triangles, shown or hidden (the slot tests, which hide and show pieces as the game does; the
// builders file only models' whole index ranges, see FillPiece).
inline bool gWholeTriangles = false;

// A piece's contents: 0-4 vertices, the format flags, 0-8 indices below 64, a box. Narrowing: a hidden piece
// (mHidden) holds whole triangles (the original's index fill steps by three and would write past a partial one; ours
// clamps). Settled in WL-F1e: no builder adds indices of its own; the piece builders 0x3461f0 and 0x3440b0 each append a
// model group's whole index range (AppendIndexRange), so a piece holds a partial triangle only if a model's group does:
// the narrowing stays on the models' group index ranges (a triangle list's are whole). An index plus the vertices
// before it stays below 0x10000 (a 16-bit index buffer holds no more).
inline void FillPiece(Piece &piece, std::mt19937 &rng)
{
    for (unsigned n = rng() % 5; n > 0; --n) {
        for (float &v : piece.mBuffers.mPositions.emplace_back().v) v = Coordinate(rng);
        for (float &v : piece.mBuffers.mNormals.emplace_back().v) v = Coordinate(rng);
    }
    for (unsigned bit = 0; bit < 3; ++bit)
        if (rng() % 2) piece.mBuffers.mFlags.set(bit);
    piece.mHidden = rng() % 4 == 0;
    const unsigned count = piece.mHidden || gWholeTriangles ? 3 * (rng() % 3) : rng() % 9;
    for (unsigned n = 0; n < count; ++n) piece.mIndices.push_back(uint16_t(rng() % 64));
    float *const box = &piece.mBox.min.x;
    for (int k = 0; k < 6; ++k) box[k] = Coordinate(rng);
}
inline Node::PieceRef MakeSegmentPiece(const nTSSG::FloorEdge &key, std::mt19937 &rng)
{
    auto *const piece = new SegmentPiece;
    FillPiece(*piece, rng);
    piece->mEdge = key;
    return Node::PieceRef(piece);
}
inline Node::PieceRef MakePostPiece(const nTSWorld::LayerVertex &post, std::mt19937 &rng)
{
    auto *const piece = new VertexPiece;
    FillPiece(*piece, rng);
    piece->mPost = post;
    return Node::PieceRef(piece);
}

// ---- noting ----
inline void PieceWords(std::vector<uint32_t> &words, const Piece &piece)
{
    words.push_back(piece.mRefCount); // the cRZUnknown count
    words.insert(words.end(), {uint32_t(piece.mBuffers.mPositions.size()), uint32_t(piece.mIndices.size()),
                               uint32_t(piece.mBuffers.mFlags.to_ulong()), uint32_t(piece.mHidden)});
    if (!piece.mBuffers.mPositions.empty()) mgfx::Bits(words, &piece.mBuffers.mPositions[0], 12);
}
template <class G> void GroupWords(std::vector<uint32_t> &words, const G &group)
{
    mgfx::Bits(words, &group.mBox, sizeof group.mBox);
    words.insert(words.end(), {group.mVertexCount, group.mIndexCount, uint32_t(group.mChanged),
                               drawfx::Ptr(group.mFormat.mPtr), uint32_t(group.mPieces.size())});
    for (const auto &[key, piece] : group.mPieces) {
        mgfx::Bits(words, &key, sizeof key);
        PieceWords(words, *piece.mPtr);
    }
}
// The groups by name, the names by key.
inline void NoteGroups(const char *label, const Node &node)
{
    difftest::NotCounted bookkeeping;
    std::vector<uint32_t> words{uint32_t(node.mSegmentGroups.size())};
    for (const auto &[name, group] : node.mSegmentGroups) {
        sgfx::NoteText("segment group", name.c_str());
        GroupWords(words, group);
    }
    words.push_back(uint32_t(node.mPostGroups.size()));
    for (const auto &[name, group] : node.mPostGroups) {
        sgfx::NoteText("post group", name.c_str());
        GroupWords(words, group);
    }
    words.push_back(uint32_t(node.mSegmentGroupNames.size()));
    for (const auto &[key, name] : node.mSegmentGroupNames) {
        sgfx::NoteText("segment name", name.c_str());
        mgfx::Bits(words, &key, sizeof key);
    }
    mgfx::EmitChunks(label, words);
}

// ---- AddGroup's hooks ----
inline const Node *gNode = nullptr; // the node whose groups AddGroup names by box
inline uint32_t gSubsetSkew = 0;    // added to the filed subsets' element index (past the elements, some runs)

// AddGroup's bounds: which group's box (the segment groups numbered first).
inline uint32_t GroupOfBox(const void *box)
{
    if (!gNode) return 0xeeee;
    uint32_t i = 0;
    for (const auto &entry : gNode->mSegmentGroups) {
        if (&entry.second.mBox == box) return i;
        ++i;
    }
    for (const auto &entry : gNode->mPostGroups) {
        if (&entry.second.mBox == box) return i;
        ++i;
    }
    return 0xdddd;
}
// The group's subset, as the real AddGroup (0x3f4620) files it.
inline void NameGroup(nTSSG::cBaseGeometryNode *self, const char *name, uint32_t element)
{
    nGZSceneGraph::cGeometryNodeCell cell;
    nGZSceneGraph::MakeNameCell(&cell.mCell, name);
    nGZSceneGraph::cGeometryNodeCell pair;
    pair.mCell.ConstructCopy(&cell.mCell);
    self->mSubsets.emplace(nGZSceneGraph::CellCopy{&pair.mCell}, element + gSubsetSkew);
}

struct Hooks {
    Hooks()
    {
        mgfx::gGroupIndex = &GroupOfBox;
        mgfx::gGroupNamed = &NameGroup;
    }
    ~Hooks()
    {
        mgfx::gGroupIndex = nullptr;
        mgfx::gGroupNamed = nullptr;
        gNode = nullptr;
        gSubsetSkew = 0;
    }
};

} // namespace fencefx
