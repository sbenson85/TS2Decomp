// nTSSG::cFenceGeometryNode (lane 261211e, WL-F1a) against the original.
//
//   SG_Fence_Construct  the factory 0x347930 and the constructor 0x340c80 (with the most-derived flag), the node filled
//                       through its queues and given groups, pieces and posts to free, then destroyed: the destructor
//                       0x341680 direct, the deleting destructor through the +0x14 face (slot 12, thunk 0x341ddc to
//                       0x341df0) with any flags, or the last Release through any face. The deletes are noted by size.
//                       Each face of a node of ours must store the pair of the game's table at that face.
//   SG_Fence_Ops        a random script through the cIFenceGeometryNode face (+0x1e4): AddSegment 0x343ac0,
//                       RemoveSegment 0x349170, ChangeSegment 0x34a4c0, SetPostValue 0x34a490, AddSecondSegment
//                       0x341eb0, RemoveSecondSegment 0x3482f0, SetDetailLevel 0x3496f0 (thunk 0x3496e6), ClearChanged
//                       0x349500, HasPost 0x3481b0, MarkChanged 0x3495c0 (thunk 0x3495ad), the empty slot 3 0x140fe0;
//                       Rebuild 0x3469b0; QueryInterface 0x348240 through each face; GetTypeInfo 0x349c20, Write
//                       0x34a9f0 and Read (the shared body 0x2ef8a0) through the persist face.
//   SG_Fence_Slots      lane 261211i (WL-F1c): the rest of the face, ours against the original's, among the queue
//                       slots and rebuilds: UpdateChangedVertices 0x34a270 and UpdateChangedIndices 0x349f20 (with the
//                       in-place changes 0x34a5b0, the group updates 0x34a0a0 / 0x34a180 / 0x349cf0 / 0x349e00; the
//                       device made unready now and then; the lock buffers compared), BuildPost 0x343810, UnbuildPost
//                       0x348ee0, Show/HideSegment 0x348b90 / 0x343440, Show/HidePost 0x349780 / 0x3479c0,
//                       ListSubsetNames 0x349b40, FindFenceShape 0x347890 and FindShapeByName 0x347710 (also called
//                       alone). StandIns on both sides over the post lookups and piece build 0x347420 / 0x347300 / 0x3461f0
//                       and the subset lists 0x345b20 / 0x3446f0 (each verified below);
//                       the world's 0x7f1ee0 is ours since WL-F1d; StandIns on both sides over the verified world
//                       helpers (the catalog kinds 0x7ef760 / 0x7ef790 / 0x7ef7b0 / 0x7ef700, the ground height
//                       0x7dddc0, the tile 0x7dddf0, the deck test 0x7e2630); worldfx fakes for the world DB's
//                       partitions, the catalog's fences (and a half wall's) and the scene graph system's FindShape.
//                       Narrowings (the original's preconditions, which the game's builders keep): every name filed by
//                       a key has its group, and the group the key's piece (gStrictFiling; ours skips where the
//                       original uses the name-to-group find 0x2eb8c0 unchecked: after the isnil test a miss falls back
//                       to the map's header node and uses it as the group: 0x343440 find 0x343614, isnil 0x34361f,
//                       header 0x343649; 0x3479c0 0x347b84 / 0x347b8f / 0x347bb9; 0x348b90 0x348d9c / 0x348da7 /
//                       0x348dd1; 0x348ee0 0x348f8e / 0x348f96 / 0x348fc0; 0x349780 0x349944 / 0x34994f / 0x349979);
//                       every piece holds whole triangles (fencefx::gWholeTriangles: a hidden piece's index fill steps
//                       by three; no builder makes indices of its own: the piece builders 0x3461f0 / 0x3440b0 append a
//                       model group's whole index range, AppendIndexRange 0x314290 at 0x3465f9 / 0x344492); the catalog
//                       has a default fence (0x347890 calls its GetDefaultFence,
//                       call [eax+0x6c] at 0x3478d1, then mov edx,[eax] at 0x3478db with no null test). AddGroup's
//                       stand also files each element's record (format, vertex count, first vertex) as the real
//                       0x3f4620 does (NameGroupWithRecord): 0x349cf0 / 0x349e00 index the record table by the found
//                       subset's number unchecked (mov edx,[eax+0x14] at 0x349dac / 0x349ebc, then
//                       push [eax+edx*8] at 0x349dd6 / 0x349ee6).
//   SG_Fence_PostLookups lane 261211l (WL-F1d): FindStyleGeometry 0x347420 and FindPairGeometry 0x347300 (with
//                       FindArchShape 0x347670 run for real down to the catalog's cIFenceArchFace fake): hits and misses,
//                       the caches and every AddRef compared. FillGeometryContainer 0xaebc70 is a StandIn.
//   SG_Fence_PieceNames NamePiece 0x347060 with the name's setters 0x349590 / 0x349670 / 0x3496b0 / 0x3496d0 / 0x349720 /
//                       0x349740 / 0x349760 and Compose 0x347010: every field and the composed name compared.
//   SG_Fence_PostPieces BuildPostPiece 0x3461f0 with FilePost 0x342e00 and NamePiece: pieces, bounds (StandGroupBounds
//                       over 0x3f4ba0), buffers, appended indices (whole triangles), the filed names and flags compared.
//                       Narrowing: each model group's link index is under the container's record count (0x3461f0 indexes
//                       the records by it unchecked, imul ecx,[ebp-0x114],0x64 at 0x3464f3 with no compare: ORIGINAL-BUG
//                       in src).
//   SG_Fence_SegmentPieces lane 261211n (WL-F1e): BuildSegmentPiece 0x3440b0 with FileSegment 0x342860 and NamePiece,
//                       as SG_Fence_PostPieces (the same narrowing: imul at 0x344386, ORIGINAL-BUG in src).
//   SG_Fence_SegmentBuild BuildSegment 0x343b90, BuildSecondSegment 0x341f40, UnbuildSecondSegment 0x348380, the pair
//                       posts' builds 0x3424a0 / 0x342680 and unbuild 0x3488b0, over StandIns of the verified pieces,
//                       lookups and world helpers.
//   SG_Fence_SubsetLists ListSegmentSubsets 0x345b20 and ListPostSubsets 0x3446f0 over random name maps.
//
// StandIns on both sides elsewhere (each verified in SG_Fence_SegmentBuild): the segment build 0x343b90 (it files real
// segment and post pieces in named groups, as the game's does) and the second kind's build 0x341f40 and unbuild
// 0x348380. The rebuild chain is ours on our side since WL-F1b (lane 261211h): the queue pass 0x343f40, the
// unbuild 0x349260, the group refresh 0x346dc0, the element pass 0x346870 and the device buffers 0x346b40 with their
// fills. AddGroup's stand files each group's subset as the real one does (fencefx::NameGroup), past the elements in some
// rebuilds. The node's services are the merged node's (tests/sg_merged_geometry_fakes.h).
//
// Narrowings (as the game's callers keep them): segments and posts on a 3 x 3 grid, two levels, so keys meet often; the
// face's word at +0x1e8 (never read or written; heap contents after the factory) is not compared; the constructor is
// called with the most-derived flag 1 only (our adapter ignores the flag: the factory 0x347930, its only caller, always
// passes 1, so the flag-0 path is unreachable in game); a destroyed node's +0x0 table may be one base above the
// original's (LeftTable: a dead store our compiler leaves out).
#include "lotfx_node_tests.h"
#include "sg_fence_fx.h"
#include "sg_merged_geometry_fakes.h"
#include "sg_render_world_fx.h"
#include "vt_pairs.h"
#include "worldfx.h"

#include "sg/cFenceGeometryNode.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"

#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <random>
#include <set>
#include <vector>

namespace {

using drawfx::P;
using drawfx::Ptr;
using mgfx::w;
using Node = nTSSG::cFenceGeometryNode;
using Face = nTSSG::cIFenceGeometryNode;
using Access = nTSSG::cFenceGeometryNodeTestAccess;
using nTSSG::FloorEdge;
using nTSWorld::LayerVertex;

constexpr uint32_t kFactory = 0x347930;
constexpr uint32_t kFaceOffset = 0x1e4;
constexpr uint32_t kFaces[] = {0x00, 0x08, 0x14, 0x40, kFaceOffset, 0x1f0};
constexpr uint32_t kGameTables[] = {0xdb98f8, 0xdb99dc, 0xdb99fc, 0xdb9a34, 0xdb9a5c, 0xdb9ac0};
const char *const kNames[] = {"fence_picket", "fence_iron", "Fence_Picket", "railing", "never_filed"};

uint8_t *gBase = nullptr; // the node under test
uint32_t gStandSalt = 0;  // what the stands answer, set alike on each side before the call
uint32_t gStandCalls = 0;
bool gStrictFiling = false; // every name filed with its group and piece (SG_Fence_Slots)

uint32_t Mix(uint32_t a, uint32_t b) { return (a * 2654435761u) ^ (b * 40503u + (a >> 7)); }
uint32_t At(const void *self) { return gBase ? P(self) - P(gBase) : P(self); }
void EdgeWords(std::vector<uint32_t> &words, const FloorEdge &e) { mgfx::Bits(words, &e, sizeof e); }
void PostWords(std::vector<uint32_t> &words, const LayerVertex &v) { mgfx::Bits(words, &v, sizeof v); }

// ---- the builders still the original's (until WL-F1d): stands in the image ----
// The segment build 0x343b90: as the game's files a segment (ordered), a new segment piece in one or two of the three
// groups (any spelling), each name recorded by the segment, the group marked changed; sometimes a post piece at its
// first end. A segment already filed is left alone (one piece per segment per group). Now and then (not under
// gStrictFiling) the last name recorded is one no group has (the unbuild stops at it). The answer comes from the salt.
bool __fastcall StandBuildSegment(Node *self, void *, const FloorEdge *segment, const int32_t *style)
{
    std::vector<uint32_t> words{At(self), uint32_t(*style)};
    EdgeWords(words, *segment);
    mgfx::EmitChunks("build segment", words);
    const uint32_t h = Mix(gStandSalt, ++gStandCalls);
    FloorEdge key;
    nTSSG::cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    if (h % 5 != 0 && self->mSegmentGroupNames.find(key) == self->mSegmentGroupNames.end()) {
        std::mt19937 rng(h);
        const unsigned first = rng() % 3, groups = 1 + rng() % 2;
        for (unsigned k = 0; k < groups; ++k) {
            const unsigned group = (first + k) % 3;
            const char *const name = group == 0 && rng() % 2 ? "Fence_Picket" : fencefx::kGroupNames[group == 2 ? 3 : group];
            Node::SegmentGroup &g = self->mSegmentGroups[name];
            g.mPieces.emplace(key, fencefx::MakeSegmentPiece(key, rng));
            g.mChanged = true;
            self->mSegmentGroupNames.emplace(key, name);
        }
        if (!gStrictFiling && rng() % 8 == 0) self->mSegmentGroupNames.emplace(key, "never_filed");
        if (rng() % 3 == 0) {
            const LayerVertex post{key.point[0].x, key.point[0].y, key.point[0].level};
            Node::PostGroup &g = self->mPostGroups[fencefx::kGroupNames[rng() % 4]];
            if (g.mPieces.find(post) == g.mPieces.end()) {
                g.mPieces.emplace(post, fencefx::MakePostPiece(post, rng));
                g.mChanged = true;
            }
        }
    }
    return h % 3 != 0;
}
// 0x341f40 and 0x348380, the second kind's build and unbuild: what each was handed.
void __fastcall StandBuildSecondSegment(Node *self, void *, const FloorEdge *segment, const int32_t *style)
{
    std::vector<uint32_t> words{At(self), uint32_t(*style), Mix(gStandSalt, ++gStandCalls)};
    EdgeWords(words, *segment);
    mgfx::EmitChunks("build second segment", words);
}
void __fastcall StandUnbuildSecondSegment(Node *self, void *, const FloorEdge *segment)
{
    std::vector<uint32_t> words{At(self)};
    EdgeWords(words, *segment);
    mgfx::EmitChunks("unbuild second segment", words);
}

template <class Fn> shape::CodePatch Patch(uint32_t rva, Fn fn) { return {rva, reinterpret_cast<const void *>(fn)}; }

// The segment builders are stood in unless a test calls them (SG_Fence_SegmentBuild).
struct Scope {
    mgfx::Scope base;
    fencefx::Hooks hooks;
    std::optional<shape::StandIn> build, buildSecond, unbuildSecond;
    explicit Scope(bool standBuilders = true)
    {
        if (!standBuilders) return;
        build.emplace(0x343b90u, Access::BuildSegment, &StandBuildSegment);
        buildSecond.emplace(0x341f40u, Access::BuildSecondSegment, &StandBuildSecondSegment);
        unbuildSecond.emplace(0x348380u, Access::UnbuildSecondSegment, &StandUnbuildSecondSegment);
    }
};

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
LayerVertex RandomPost(std::mt19937 &rng)
{
    LayerVertex v;
    v.x = float(rng() % 3);
    v.y = float(rng() % 3);
    v.level = int32_t(rng() % 2);
    return v;
}

// ---- noting ----
Node *NodeAt(uint8_t *base) { return reinterpret_cast<Node *>(base); }
Face *FaceAt(uint8_t *base) { return reinterpret_cast<Face *>(base + kFaceOffset); }
cIGZUnknown *FaceOf(uint8_t *base, unsigned k) { return reinterpret_cast<cIGZUnknown *>(base + kFaces[k % 6]); }

void QueueWords(std::vector<uint32_t> &words, const Node::SegmentQueue &queue)
{
    words.push_back(uint32_t(queue.size()));
    for (const auto &[edge, value] : queue) {
        EdgeWords(words, edge);
        words.push_back(uint32_t(value));
    }
}

void NoteState(const char *label, uint8_t *base)
{
    difftest::NotCounted bookkeeping;
    const Node *n = NodeAt(base);
    std::vector<uint32_t> words{uint32_t(n->mDetailLevel)};
    for (const Node::SegmentQueue *q : {&n->mPendingAdds, &n->mPendingRemoves, &n->mPendingSecondAdds,
                                        &n->mPendingSecondRemoves, &n->mPendingChanges})
        QueueWords(words, *q);
    words.push_back(uint32_t(n->mPostValues.size()));
    for (const auto &[post, value] : n->mPostValues) {
        PostWords(words, post);
        words.push_back(value);
    }
    words.insert(words.end(), {uint32_t(n->mHiddenPosts.size()), uint32_t(n->mHiddenSegments.size()),
                               uint32_t(n->mSegmentGroups.size()), uint32_t(n->mPostGroups.size()),
                               uint32_t(n->mSubsets.size()), uint32_t(n->mRecords.size()),
                               uint32_t(n->mElements.size())});
    for (const auto &e : n->mElements) words.push_back(e.mPrepared);
    words.insert(words.end(), {uint32_t(n->mIndexArray.mPtr != nullptr), uint32_t(n->mVertexArray.mPtr != nullptr),
                               uint32_t(n->mSecondStreamArray.mPtr != nullptr)});
    mgfx::EmitChunks(label, words);
    fencefx::NoteGroups(label, *n);
}

uint32_t TableRole(uint32_t word)
{
    if (!word) return 0;
    const void *const vtable = reinterpret_cast<const void *>(uintptr_t(word));
    const uint32_t *col = static_cast<const uint32_t *const *>(vtable)[-1];
    return col[1]; // the face's offset as the complete object locator gives it
}

using Factory = Face *(__cdecl *)();
uint8_t *Make(difftest::Context &ctx, bool original)
{
    Face *const face = original ? ctx.Original<Factory>(kFactory)() : Node::Create();
    uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
    drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
    gBase = base;
    fencefx::gNode = NodeAt(base);
    drawfx::Note("addref", face->AddRef()); // the factory's answer holds no count
    return base;
}

void CheckTables(difftest::Context &ctx, uint8_t *base, bool original)
{
    for (unsigned k = 0; k < 6; ++k)
        if (!vtpair::IsTableOf(*reinterpret_cast<const uint32_t *>(base + kFaces[k]),
                               original ? vtpair::Side::Original : vtpair::Side::Ours, kGameTables[k]))
            ctx.Fail("%s side: the face at +0x%x does not store table 0x%x", original ? "original" : "our", kFaces[k],
                     kGameTables[k]);
}

// The game table a destroyed node's face is left holding, as its RVA (the side's registered table of that class), or
// ~0 for a word that is no registered table (a failure): compared across the sides, so each face is left at one class.
//
// Narrowing: at +0x0 the original's last store is cAbstractBehaviorTypeT's table (0xe696bc), one base below the graph
// node's (kGraphTable); our base there has an empty destructor whose store the compiler leaves out, so the face is left
// at the graph node's table. A store into an object whose lifetime has ended; no caller reads it.
constexpr uint32_t kGraphTable = 0xe6978c, kBehaviorTypeTable = 0xe696bc;
uint32_t LeftTable(uint32_t word, bool original)
{
    if (original && word == uint32_t(uintptr_t(GameAddress(kBehaviorTypeTable)))) return kGraphTable;
    size_t n = 0;
    const vtpair::Pair *const pairs = vtpair::Pairs(n);
    for (size_t i = 0; i < n; ++i)
        if (word == (original ? pairs[i].game : pairs[i].ours)) return pairs[i].gameRva;
    return ~0u;
}

// What a node holds for its destructor to free: queued segments, post values, posts and segments, groups with a
// format and pieces, the piece caches (the pieces are the merged fakes' objects, counted).
void Fill(uint8_t *base, std::mt19937 &rng)
{
    Node *const n = NodeAt(base);
    Face *const face = FaceAt(base);
    for (unsigned k = rng() % 8; k; --k) {
        const FloorEdge e = RandomEdge(rng);
        const int32_t style = int32_t(rng() % 5);
        switch (rng() % 4) {
        case 0: face->AddSegment(&e, &style, false); break;
        case 1: face->RemoveSegment(&e, false); break;
        case 2: face->AddSecondSegment(&e, &style); break;
        default: face->RemoveSecondSegment(&e); break;
        }
    }
    for (unsigned k = rng() % 4; k; --k) {
        const LayerVertex v = RandomPost(rng);
        const uint32_t value = rng();
        face->SetPostValue(&value, &v);
        n->mHiddenPosts.insert(RandomPost(rng));
        n->mHiddenSegments.insert(RandomEdge(rng));
    }
    auto cached = [&] { return Node::CachedRef(reinterpret_cast<cIGZUnknown *>(&w.objects[rng() % mgfx::kObjects])); };
    if (rng() % 2) {
        Node::SegmentGroup &g = n->mSegmentGroups[kNames[rng() % 4]];
        g.mFormat = nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat>(
            reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&w.formats[rng() % mgfx::kFormats]));
        const FloorEdge key = RandomEdge(rng);
        g.mPieces[key] = fencefx::MakeSegmentPiece(key, rng);
        n->mSegmentGroupNames.emplace(RandomEdge(rng), kNames[rng() % 4]);
        n->mChangedSegmentGroups.insert(kNames[rng() % 4]);
    }
    if (rng() % 2) {
        const LayerVertex post = RandomPost(rng);
        n->mPostGroups[kNames[rng() % 4]].mPieces[post] = fencefx::MakePostPiece(post, rng);
        n->mThirdPostGroupNames.emplace(RandomPost(rng), kNames[rng() % 4]);
    }
    if (rng() % 2) n->mStylePieces[{uint32_t(rng() % 4), rng() % 2 != 0, rng() % 2 != 0}] = cached();
    if (rng() % 2) n->mSecondPairPieces[{uint32_t(rng() % 4), uint32_t(rng() % 4)}] = cached();
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    mgfx::Build(seed, cells);
    for (const char *t : kNames) sgfx::gPool.Handle(t);
    for (auto &f : w.formats) f.On(7, &lotfx::nodetests::PlainElement);
    gBase = nullptr;
    gStandCalls = 0;
}

} // namespace

DIFF_TEST(SG_Fence_Construct, kFactory)
{
    // Also reached: cFenceGeometryNode 0x340c80, ~cFenceGeometryNode 0x341680, `scalar deleting destructor' 0x341df0.
    Scope scope;
    using Construct = Node *(__fastcall *)(Node *, void *, uint32_t);
    using Deleting = void *(__fastcall *)(void *, void *, uint32_t);
    static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};
    unsigned modes[4] = {};
    sgfx::CheckSides(ctx, "fence construct", 240, Build, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 4;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        uint8_t *base = nullptr;
        if (mode == 0) {
            base = Make(ctx, original);
        } else {
            base = static_cast<uint8_t *>(std::malloc(Node::kSize));
            std::memset(base, 0, Node::kSize);
            gBase = base;
            fencefx::gNode = NodeAt(base);
            const Construct construct =
                original ? ctx.Original<Construct>(0x340c80) : &nTSSG::cFenceGeometryNodeAdapters::Construct;
            drawfx::Note("constructed", P(construct(NodeAt(base), nullptr, 1)) - P(base));
            drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
            FaceAt(base)->AddRef();
        }
        if (!original) scope.base.stands.Ours(base);
        CheckTables(ctx, base, original);
        for (uint32_t off : kFaces) drawfx::Note("role", TableRole(*reinterpret_cast<const uint32_t *>(base + off)));
        NoteState("built", base);
        if (rng() % 2) NodeAt(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
        Fill(base, rng);
        NoteState("filled", base);
        mgfx::NoteRefs("refs filled");

        drawfx::gLog.reserve(drawfx::gLog.size() + 256);
        shape::DeleteRecorder deletes;
        bool keep = false;
        if (mode == 1) {
            deletes.Begin();
            if (original) ctx.Original<void(__fastcall *)(void *, void *)>(0x341680)(base, nullptr);
            else NodeAt(base)->~Node();
            deletes.End();
            keep = true;
        } else if (mode == 2) {
            const uint32_t flags = kFlags[rng() % 8];
            drawfx::Note("flags", flags);
            deletes.Begin();
            const void *const vfptr = *static_cast<void *const *>(static_cast<void *>(base + 0x14));
            void *const r = static_cast<const Deleting *>(vfptr)[12](base + 0x14, nullptr, flags);
            deletes.End();
            drawfx::Note("deleted", P(r) - P(base));
            keep = !(flags & 1);
        } else {
            FaceAt(base)->AddRef();
            drawfx::Note("release", FaceOf(base, rng() % 6)->Release());
            deletes.Begin();
            drawfx::Note("last release", FaceOf(base, rng() % 6)->Release());
            deletes.End();
        }
        gBase = nullptr;
        rwfx::NoteDeletes(deletes, base);
        if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
        if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
        if (keep) {
            // The words the destructor leaves at each face: the base class tables each base destructor stores last.
            for (uint32_t off : kFaces) {
                const uint32_t word = *reinterpret_cast<const uint32_t *>(base + off);
                const uint32_t left = LeftTable(word, original);
                if (left == ~0u)
                    ctx.Fail("%s side: the face at +0x%x is left at 0x%x, no registered table",
                             original ? "original" : "our", off,
                             original ? word - uint32_t(uintptr_t(GameAddress(0))) : word);
                drawfx::Note("left table", left);
            }
            std::free(base);
        }
        deletes.Release();
        mgfx::NoteRefs("refs after");
        sgfx::gPool.NoteCounts();
    });
    w.manager.Drop();
    if (modes[0] < 30 || modes[1] < 30 || modes[2] < 30 || modes[3] < 30)
        ctx.Fail("modes %u %u %u %u", modes[0], modes[1], modes[2], modes[3]);
}

DIFF_TEST(SG_Fence_Ops, 0x343ac0)
{
    // Also reached: RemoveSegment 0x349170, ChangeSegment 0x34a4c0, SetPostValue 0x34a490, AddSecondSegment 0x341eb0,
    // RemoveSecondSegment 0x3482f0, SetDetailLevel 0x3496f0, ClearChanged 0x349500, HasPost 0x3481b0, MarkChanged
    // 0x3495c0, Rebuild 0x3469b0, QueryInterface 0x348240, GetTypeInfo 0x349c20, Write 0x34a9f0.
    Scope scope;
    unsigned ops[16][2] = {}; // [op][a path inside it]
    sgfx::CheckSides(ctx, "fence ops", 400, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        if (!original) scope.base.stands.Ours(base);
        Node *const node = NodeAt(base);
        Face *const face = FaceAt(base);
        node->mKey.type = 0x1000 + rng() % 0x100;
        ++w.container.refs; // Write writes the container's record
        node->mContainer.mPtr = reinterpret_cast<decltype(node->mContainer.mPtr)>(&w.container);
        if (rng() % 2) node->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
        NoteState("made", base);
        for (int step = 0; step < 40; ++step) {
            const unsigned op = rng() % 16;
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            drawfx::Note("op", op);
            gStandSalt = rng();
            fencefx::gSubsetSkew = gStandSalt % 4 == 0 ? 2 : 0; // any op may rebuild (AddSegment now, the slots)
            const FloorEdge edge = RandomEdge(rng);
            const LayerVertex post = RandomPost(rng);
            const int32_t style = int32_t(rng() % 6) - 1;
            unsigned path = 0;
            switch (op) {
            case 0: {
                const bool now = rng() % 6 == 0;
                path = node->mPendingRemoves.size() != 0;
                drawfx::Note("added", uint8_t(face->AddSegment(&edge, &style, now)));
                break;
            }
            case 1: {
                const bool now = rng() % 6 == 0;
                path = node->mPendingAdds.size() != 0;
                face->RemoveSegment(&edge, now);
                break;
            }
            case 2: face->ChangeSegment(&edge, &style); break;
            case 3: {
                const uint32_t value = rng() % 3 ? rng() % 4 : rng();
                face->SetPostValue(&value, &post);
                break;
            }
            case 4:
                path = node->mPendingSecondRemoves.size() != 0;
                drawfx::Note("second added", uint8_t(face->AddSecondSegment(&edge, &style)));
                break;
            case 5:
                path = node->mPendingSecondAdds.size() != 0;
                face->RemoveSecondSegment(&edge);
                break;
            case 6: {
                static constexpr uint32_t kLevels[] = {0, 1, 4, 9, 10, 11, 0x80000001, 0xffffffff};
                face->SetDetailLevel(rng() % 2 ? kLevels[rng() % 8] : rng() % 12);
                break;
            }
            case 7:
                path = !node->mElements.empty();
                face->ClearChanged();
                break;
            case 8:
                if (rng() % 2) node->mHiddenPosts.insert(RandomPost(rng));
                path = face->HasPost(&post);
                drawfx::Note("has post", uint8_t(path));
                break;
            case 9:
                path = !node->mSubsets.empty();
                face->MarkChanged(kNames[rng() % 5]);
                break;
            case 10:
                if (rng() % 3 == 0) { // stale state from before: the rebuild drops it
                    for (auto *ref : {&node->mIndexArray, &node->mVertexArray, &node->mSecondStreamArray}) {
                        if (ref->mPtr) continue;
                        auto *const held = reinterpret_cast<cIGZUnknown *>(&w.objects[rng() % mgfx::kObjects]);
                        held->AddRef();
                        ref->mPtr = held;
                    }
                    node->mRecords.resize(node->mRecords.size() + 1);
                }
                if (rng() % 4 == 0) { // posts alone: every segment unbuilt, the posts kept (they leave by other slots)
                    node->mSegmentGroups.clear();
                    node->mSegmentGroupNames.clear();
                }
                node->Rebuild();
                path = !node->mSegmentGroups.empty() || !node->mPostGroups.empty();
                break;
            case 11: {
                static constexpr uint32_t kIids[] = {Face::kIid, nGZSceneGraph::cIGeometryNode::kIid, 0xfb859324, 1,
                                                     0x12345678};
                const uint32_t iid = kIids[rng() % 5];
                void *out = nullptr;
                const bool noOut = rng() % 8 == 0;
                const uint32_t before = reinterpret_cast<const uint32_t *>(base + 4)[0];
                const bool r = FaceOf(base, rng() % 6)->QueryInterface(iid, noOut ? nullptr : &out);
                const uint32_t counted = reinterpret_cast<const uint32_t *>(base + 4)[0] - before;
                drawfx::Note("qi", {iid, uint8_t(r), out ? P(out) - P(base) : 0xffffffffu, counted});
                if (out && counted) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                path = r;
                break;
            }
            case 12: {
                auto *const persist = reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8);
                cPersistTypeInfo info = rng() % 2 ? node->GetTypeInfo() : persist->GetTypeInfo();
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                persist->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                break;
            }
            case 13:
                sgfx::gReader.Reset();
                sgfx::gReader.Version(1).Version(7).Version(4).Version(1); // fence, node (no container), graph, resource
                reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8)
                    ->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake));
                break;
            case 14: face->UnidentifiedSlot3(); break; // the empty slot (the others: SG_Fence_Slots)
            default: // a few adds, so that the queues fill
                for (unsigned k = 0; k < 3; ++k) {
                    const FloorEdge e = RandomEdge(rng);
                    face->AddSegment(&e, &style, false);
                }
                break;
            }
            if (!original) ++ops[op][path ? 1 : 0];
            NoteState("after", base);
        }
        CheckTables(ctx, base, original);
        {
            difftest::FreeRecorder freed;
            const uint32_t left = FaceOf(base, rng() % 6)->Release();
            freed.Stop();
            size_t sizes[256];
            const size_t n = freed.SortedSizes(sizes, 256);
            drawfx::Note("last release", left);
            for (size_t i = 0; i < n; ++i) drawfx::Note("freed", uint32_t(sizes[i]));
        }
        gBase = nullptr;
        mgfx::NoteRefs("refs after");
        drawfx::Note("container refs", uint32_t(w.container.refs));
        sgfx::gPool.NoteCounts();
    });
    w.manager.Drop();
    // the paths inside an op that must each be seen: [op][path] (0 the plain one, 1 the other)
    for (unsigned op : {0u, 1u, 4u, 5u, 7u, 8u, 9u, 10u, 11u})
        for (unsigned path = 0; path < 2; ++path)
            if (ops[op][path] < 40) ctx.Fail("op %u path %u hit %u times", op, path, ops[op][path]);
    for (unsigned op : {2u, 3u, 6u, 12u, 13u, 14u, 15u})
        if (ops[op][0] + ops[op][1] < 200) ctx.Fail("op %u hit %u times", op, ops[op][0] + ops[op][1]);
}

// Our six compiler tables, paired with the game's (both tests check each face of a node of ours stores its pair).
extern "C" const uint8_t ts2_cFenceGeometryNode_vftable;
extern "C" const uint8_t ts2_cFenceGeometryNode_persist_vftable;
extern "C" const uint8_t ts2_cFenceGeometryNode_resource_vftable;
extern "C" const uint8_t ts2_cFenceGeometryNode_render_vftable;
extern "C" const uint8_t ts2_cFenceGeometryNode_fence_vftable;
extern "C" const uint8_t ts2_cFenceGeometryNode_sgresource_vftable;
#pragma comment(linker, "/alternatename:_ts2_cFenceGeometryNode_vftable=??_7cFenceGeometryNode@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIGeometryNode@nGZSceneGraph@@UcGeometryNodeBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_cFenceGeometryNode_persist_vftable=??_7cFenceGeometryNode@nTSSG@@6BcIGZPersistSerializableReferent@@@")
#pragma comment(linker, "/alternatename:_ts2_cFenceGeometryNode_resource_vftable=??_7cFenceGeometryNode@nTSSG@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cFenceGeometryNode_render_vftable=??_7cFenceGeometryNode@nTSSG@@6BcBaseGeometryNode@1@@")
#pragma comment(linker, "/alternatename:_ts2_cFenceGeometryNode_fence_vftable=??_7cFenceGeometryNode@nTSSG@@6BcIFenceGeometryNode@1@@")
#pragma comment(linker, "/alternatename:_ts2_cFenceGeometryNode_sgresource_vftable=??_7cFenceGeometryNode@nTSSG@@6BcISGResource@nGZSceneGraph@@@")
namespace {
const vtpair::Entry kFencePairs[] = {
    {"cFenceGeometryNode", 0xdb98f8, [] { return static_cast<const void *>(&ts2_cFenceGeometryNode_vftable); }},
    {"cFenceGeometryNode_persist", 0xdb99dc, [] { return static_cast<const void *>(&ts2_cFenceGeometryNode_persist_vftable); }},
    {"cFenceGeometryNode_resource", 0xdb99fc, [] { return static_cast<const void *>(&ts2_cFenceGeometryNode_resource_vftable); }},
    {"cFenceGeometryNode_render", 0xdb9a34, [] { return static_cast<const void *>(&ts2_cFenceGeometryNode_render_vftable); }},
    {"cFenceGeometryNode_fence", 0xdb9a5c, [] { return static_cast<const void *>(&ts2_cFenceGeometryNode_fence_vftable); }},
    {"cFenceGeometryNode_sgresource", 0xdb9ac0, [] { return static_cast<const void *>(&ts2_cFenceGeometryNode_sgresource_vftable); }},
};
REGISTER_VT_PAIRS(kFencePairs);
} // namespace

// The base classes' tables a destroyed node is left with (SG_Fence_Construct compares them on the kept paths).
extern "C" const uint8_t ts2_FenceLeft_graph_vftable;
extern "C" const uint8_t ts2_FenceLeft_graph_persist_vftable;
extern "C" const uint8_t ts2_FenceLeft_persist_resource_vftable;
extern "C" const uint8_t ts2_FenceLeft_geometry_render_vftable;
extern "C" const uint8_t ts2_FenceLeft_sgresource_vftable;
#pragma comment(linker, "/alternatename:_ts2_FenceLeft_graph_vftable=??_7?$cObjectGraphNodeT@VcIGeometryNode@nGZSceneGraph@@VcObjectGraphNodeImpl@2@UcGeometryNodeBehaviorTraits@2@@nGZSceneGraph@@6B?$cAbstractBehaviorTypeST@VcIGeometryNode@nGZSceneGraph@@UcGeometryNodeBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_FenceLeft_graph_persist_vftable=??_7?$cObjectGraphNodeT@VcIGeometryNode@nGZSceneGraph@@VcObjectGraphNodeImpl@2@UcGeometryNodeBehaviorTraits@2@@nGZSceneGraph@@6BcIGZPersistSerializableReferent@@@")
#pragma comment(linker, "/alternatename:_ts2_FenceLeft_persist_resource_vftable=??_7cGZPersistResource@@6B@")
#pragma comment(linker, "/alternatename:_ts2_FenceLeft_geometry_render_vftable=??_7cGeometryNode@nGZSceneGraph@@6B@")
#pragma comment(linker, "/alternatename:_ts2_FenceLeft_sgresource_vftable=??_7cSGResource@nGZSceneGraph@@6BcISGResource@1@@")
namespace {
const vtpair::Entry kFenceLeftPairs[] = {
    {"cObjectGraphNodeT<cIGeometryNode>", kGraphTable, [] { return static_cast<const void *>(&ts2_FenceLeft_graph_vftable); }},
    {"cObjectGraphNodeT<cIGeometryNode>_persist", 0xe6985c,
     [] { return static_cast<const void *>(&ts2_FenceLeft_graph_persist_vftable); }},
    {"cGZPersistResource", 0xe603ac, [] { return static_cast<const void *>(&ts2_FenceLeft_persist_resource_vftable); }},
    {"cGeometryNode_render", 0xe699a4, [] { return static_cast<const void *>(&ts2_FenceLeft_geometry_render_vftable); }},
    {"cSGResource_sgresource", 0xe695dc, [] { return static_cast<const void *>(&ts2_FenceLeft_sgresource_vftable); }},
};
REGISTER_VT_PAIRS(kFenceLeftPairs);
} // namespace

// ---- SG_Fence_Slots: the slots of lane 261211i (WL-F1c) ----
namespace {

namespace wcat = worldcatalog;

// The world's answers, from the id alone (both sides): kind 0 (none), 1, 2 or 3.
uint32_t KindOf(uint32_t id) { return Mix(id, 0x51) % 4; }
bool __cdecl StandIsKind1Or3(const uint32_t *id)
{
    drawfx::Note("is kind 1 or 3", *id);
    return KindOf(*id) % 2 == 1;
}
bool __cdecl StandIsKind2(const uint32_t *id)
{
    drawfx::Note("is kind 2", *id);
    return KindOf(*id) == 2;
}
bool __cdecl StandIsKind3(const uint32_t *id)
{
    drawfx::Note("is kind 3", *id);
    return KindOf(*id) == 3;
}
bool __cdecl StandDividingRooms(const uint32_t *id)
{
    drawfx::Note("dividing rooms", *id);
    return Mix(*id, 0x52) % 3 == 0;
}
float *__cdecl StandWithGroundHeight(float *out, const float *in)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, in, 12);
    mgfx::EmitChunks("with ground height", words);
    out[0] = in[0];
    out[1] = in[1];
    out[2] = float(Mix(words[0], words[2]) % 64) / 4.0f;
    return out;
}
int32_t *__cdecl StandRoundToTile(int32_t *out, const float *in)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, in, 12);
    mgfx::EmitChunks("round to tile", words);
    out[0] = int32_t(in[0]);
    out[1] = int32_t(in[1]);
    out[2] = int32_t(words[2] & 3);
    return out;
}
bool __cdecl StandTouchesDeck(const int32_t *tile)
{
    drawfx::Note("touches deck", {uint32_t(tile[0]), uint32_t(tile[1]), uint32_t(tile[2])});
    return Mix(uint32_t(tile[0] * 7 + tile[1]), gStandSalt) % 3 != 0;
}
bool __cdecl StandAnyWallAtPostIs(const nTSWorld::LayerVertex *post, uint32_t id)
{
    std::vector<uint32_t> words{id};
    mgfx::Bits(words, post, 12);
    mgfx::EmitChunks("any wall at post", words);
    return Mix(id, gStandSalt) % 2 == 0;
}

// The counted objects the lookups hand out (shapes and geometry containers): their Release is noted.
worldfx::Fake gGeometry[4];
uint32_t NoteRelease(worldfx::Fake *self, const uint32_t *)
{
    drawfx::Note("release", self->id);
    return 0;
}
uint32_t GeometryWord(uint32_t h) { return h % 4 == 0 ? 0 : P(&gGeometry[h % 4]); }
uint32_t GeometryId(const cIGZUnknown *object) { return object ? reinterpret_cast<const worldfx::Fake *>(object)->id : 0; }

// 0x347420 / 0x347300 (WL-F1d's lookups): the key, then a shape and a container from the salt (or none).
void FindGeometry(const char *label, std::vector<uint32_t> words, cIGZUnknown **shape, cIGZUnknown **container)
{
    words.insert(words.end(), {GeometryId(*shape), GeometryId(*container)});
    mgfx::EmitChunks(label, words);
    const uint32_t h = Mix(gStandSalt, ++gStandCalls);
    if (h % 5 == 0) return;
    *shape = reinterpret_cast<cIGZUnknown *>(uintptr_t(GeometryWord(h >> 4)));
    *container = reinterpret_cast<cIGZUnknown *>(uintptr_t(GeometryWord(h >> 8)));
}
void __fastcall StandFindStyle(Node *self, void *, const nTSSG::FenceStyleKey *key, cIGZUnknown **shape,
                               cIGZUnknown **container)
{
    FindGeometry("find style", {At(self), key->mId, uint32_t(key->mFirst), uint32_t(key->mSecond)}, shape, container);
}
void __fastcall StandFindPair(Node *self, void *, const nTSSG::FencePairKey *key, cIGZUnknown **shape,
                              cIGZUnknown **container)
{
    FindGeometry("find pair", {At(self), key->mFirst, key->mSecond}, shape, container);
}

// 0x3461f0 (WL-F1d's): what it was handed; then, as the game's files a post, a piece in one group (when the group has
// none at the post yet) with its name recorded by the post.
void __fastcall StandBuildPostPiece(Node *self, void *, const LayerVertex *post, cIGZUnknown *shape,
                                    cIGZUnknown *container, const float *transform, bool second, bool third)
{
    std::vector<uint32_t> words{At(self), GeometryId(shape), GeometryId(container), uint32_t(second), uint32_t(third)};
    PostWords(words, *post);
    mgfx::Bits(words, transform, 64);
    mgfx::EmitChunks("build post piece", words);
    const uint32_t h = Mix(gStandSalt, ++gStandCalls);
    std::mt19937 rng(h);
    const char *const name = fencefx::kGroupNames[rng() % 4];
    Node::PostGroup &g = self->mPostGroups[name];
    if (g.mPieces.find(*post) != g.mPieces.end()) return;
    g.mPieces.emplace(*post, fencefx::MakePostPiece(*post, rng));
    g.mChanged = true;
    (second ? self->mSecondPostGroupNames : third ? self->mThirdPostGroupNames : self->mPostGroupNames).emplace(*post, name);
}

// 0x345b20 / 0x3446f0 (WL-F1d's): what each was handed; then zero to two names appended with the flags.
void AppendNames(nTSSG::GeometrySubsetNames *names, int32_t flags)
{
    const uint32_t h = Mix(gStandSalt, ++gStandCalls);
    const unsigned count = h % 4 < 2 ? 0 : h % 4 - 1; // none half the time, so a listing can come back empty
    for (unsigned k = 0; k < count; ++k) {
        nTSSG::GeometrySubsetName &entry = names->emplace_back();
        entry.mName = fencefx::kGroupNames[(h >> (4 + 2 * k)) % 4];
        entry.mMaterial = "fence";
        entry.mValue = uint32_t(flags);
    }
}
void __fastcall StandListSegment(Node *self, void *, const FloorEdge *segment, int32_t flags,
                                 nTSSG::GeometrySubsetNames *names)
{
    std::vector<uint32_t> words{At(self), uint32_t(flags), uint32_t(names->size())};
    EdgeWords(words, *segment);
    mgfx::EmitChunks("list segment", words);
    AppendNames(names, flags);
}
void __fastcall StandListPost(Node *self, void *, const LayerVertex *post, int32_t flags,
                              nTSSG::GeometrySubsetNames *names, bool pair)
{
    std::vector<uint32_t> words{At(self), uint32_t(flags), uint32_t(names->size()), uint32_t(pair)};
    PostWords(words, *post);
    mgfx::EmitChunks("list post", words);
    AppendNames(names, flags);
}

// The world DB's partitions (slot 39): HasWallSegment (44) and GetWallId (50) from the wall's ends.
worldfx::Fake gPartitions;
uint32_t gIds[4];
uint32_t WallWords(const char *label, const uint32_t *args)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, reinterpret_cast<const void *>(uintptr_t(args[0])), 24);
    mgfx::EmitChunks(label, words);
    uint32_t h = 0;
    for (uint32_t word : words) h = Mix(h, word);
    return Mix(h, gStandSalt);
}
uint32_t HasWall(worldfx::Fake *, const uint32_t *args) { return WallWords("has wall", args) % 4 != 0; }
uint32_t WallId(worldfx::Fake *, const uint32_t *args) { return gIds[WallWords("wall id", args) % 4]; }

// The catalog's fences (FindFenceByKey 26, FindHalfWallByKey 31, GetDefaultFence 27) and their names (6, 7, 8).
worldfx::Fake gFences[3];
struct HalfWall {
    void *vt = nullptr;
    const int32_t *vbptr = nullptr;
} gHalfWall;
int32_t gHalfWallTable[8];
const char *const kModelNames[] = {"picket", "Iron_Rail", "", "picket"};

// The scene graph system (the state service, cell 0x10cc458): FindShape (24) finds some names.
constexpr uint32_t kSystemCell = 0x10cc458;
worldfx::Fake gSystem;
uint32_t FindShape(worldfx::Fake *, const uint32_t *args)
{
    const char *const name = reinterpret_cast<const char *>(uintptr_t(args[0]));
    sgfx::NoteText("find shape", name);
    uint32_t h = gStandSalt;
    for (const char *c = name; *c; ++c) h = Mix(h, uint8_t(*c));
    if (h % 3 == 0) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = GeometryWord(h >> 4);
    return 1;
}

// The group's subset and its record (format, vertex count, first vertex), as the real AddGroup (0x3f4620) files both:
// slots 4 and 5 read the record of each subset they find (0x349e00, 0x349cf0).
void NameGroupWithRecord(nTSSG::cBaseGeometryNode *self, const char *name, uint32_t element)
{
    fencefx::NameGroup(self, name, element);
    Node *const n = static_cast<Node *>(self);
    nGZGraphic4::cIVertexFormat *format = nullptr;
    uint32_t vertices = 0;
    if (const auto s = n->mSegmentGroups.find(name); s != n->mSegmentGroups.end()) {
        format = s->second.mFormat.mPtr;
        vertices = s->second.mVertexCount;
    } else if (const auto p = n->mPostGroups.find(name); p != n->mPostGroups.end()) {
        format = p->second.mFormat.mPtr;
        vertices = p->second.mVertexCount;
    }
    const uint32_t first = n->mElements.empty() ? 0 : n->mElements.back().mBaseVertex;
    n->mRecords.push_back({nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(format), vertices, first, first});
}

struct SlotScope {
    Scope scope;
    shape::StandIn findStyle{0x347420u, Access::FindStyleGeometry, &StandFindStyle};
    shape::StandIn findPair{0x347300u, Access::FindPairGeometry, &StandFindPair};
    shape::StandIn buildPostPiece{0x3461f0u, Access::BuildPostPiece, &StandBuildPostPiece};
    shape::StandIn listSegment{0x345b20u, Access::ListSegmentSubsets, &StandListSegment};
    shape::StandIn listPost{0x3446f0u, Access::ListPostSubsets, &StandListPost};
    shape::StandIn anyWall{0x7f1ee0u, &worldstructure::AnyWallAtPostIs, &StandAnyWallAtPostIs};
    shape::StandIn kind13{0x7ef760, &wcat::IsKind1Or3, &StandIsKind1Or3};
    shape::StandIn kind2{0x7ef790, &wcat::IsKind2, &StandIsKind2};
    shape::StandIn kind3{0x7ef7b0, &wcat::IsKind3, &StandIsKind3};
    shape::StandIn dividing{0x7ef700, &wcat::IsKind1Or3DividingRooms, &StandDividingRooms};
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandWithGroundHeight};
    shape::StandIn tile{0x7dddf0, &worldmath::RoundPositionToTileB, &StandRoundToTile};
    shape::StandIn deck{0x7e2630, &worldheights::VertexTouchesDeckFoundation, &StandTouchesDeck};
    worldfx::Scope cells;
    worldfx::Catalog catalog;
    bool logging = worldfx::gLogging;
    SlotScope()
    {
        worldfx::gLogging = false; // the fakes' arguments are stack addresses: the custom slots note contents
        catalog.Plug(cells);
        cells.Set(worldfx::kWorldDbCell, &worldfx::gWorldDb);
        cells.Set(kSystemCell, &gSystem);
        gStrictFiling = true;
        fencefx::gWholeTriangles = true;
        mgfx::gGroupNamed = &NameGroupWithRecord;
    }
    ~SlotScope()
    {
        worldfx::gLogging = logging;
        gStrictFiling = false;
        fencefx::gWholeTriangles = false;
    }
};

// The world, the catalog and the system set afresh for a run (both sides alike).
void SetWorld(worldfx::Catalog &catalog, std::mt19937 &rng)
{
    for (uint32_t &id : gIds) id = rng() % 64;
    for (unsigned i = 0; i < 4; ++i) {
        gGeometry[i].Reset(700 + i);
        gGeometry[i].Set(2, 0, 0, &NoteRelease);
    }
    gPartitions.Reset(710);
    gPartitions.Set(44, 1, 0, &HasWall);
    gPartitions.Set(50, 1, 0, &WallId);
    worldfx::gWorldDb.Reset(711);
    worldfx::gWorldDb.Set(39, 0, rng() % 8 ? P(&gPartitions) : 0);
    catalog.Rebuild();
    for (unsigned i = 0; i < 3; ++i) {
        gFences[i].Reset(720 + i);
        for (unsigned slot = 6; slot < 9; ++slot) {
            const unsigned pick = rng() % 6;
            gFences[i].Set(slot, 0, pick < 4 ? P(kModelNames[pick]) : 0);
        }
    }
    gHalfWall.vbptr = gHalfWallTable;
    gHalfWallTable[6] = int32_t(P(&gFences[1]) - P(&gHalfWall.vbptr));
    worldfx::Fake &cat = catalog.CatalogFake();
    cat.Set(26, 2, rng() % 2 ? P(&gFences[0]) : 0);
    cat.Set(31, 1, rng() % 2 ? P(&gHalfWall) : 0);
    cat.Set(27, 0, P(&gFences[2])); // precondition: a default fence (FindFenceShape reads it unchecked)
    gSystem.Reset(730);
    gSystem.Set(24, 2, 0, &FindShape);
}

void NoteSlotState(const char *label, uint8_t *base)
{
    NoteState(label, base);
    difftest::NotCounted bookkeeping;
    const Node *n = NodeAt(base);
    for (const auto &[post, name] : n->mPostGroupNames) sgfx::NoteText("post name", name.c_str());
    for (const std::string &name : n->mChangedSegmentGroups) sgfx::NoteText("changed segment group", name.c_str());
    for (const std::string &name : n->mChangedPostGroups) sgfx::NoteText("changed post group", name.c_str());
    std::vector<uint32_t> words;
    for (const auto &[post, name] : n->mPostGroupNames) PostWords(words, post);
    for (const FloorEdge &e : n->mHiddenSegments) EdgeWords(words, e);
    for (const LayerVertex &v : n->mHiddenPosts) PostWords(words, v);
    for (const auto &e : n->mElements) mgfx::Bits(words, &e.mBox, sizeof e.mBox);
    mgfx::Bits(words, &n->mRenderInfo.mBox, sizeof n->mRenderInfo.mBox);
    words.push_back(uint32_t(n->mBoundingBoxes.size()));
    for (const auto &box : n->mBoundingBoxes) mgfx::Bits(words, &box, sizeof box);
    mgfx::EmitChunks(label, words);
}
void NoteLocks(const char *label)
{
    difftest::NotCounted bookkeeping;
    std::vector<uint32_t> words;
    mgfx::Bits(words, w.vertexLock, sizeof w.vertexLock);
    mgfx::Bits(words, w.indexLock, sizeof w.indexLock);
    mgfx::EmitChunks(label, words);
}

} // namespace

DIFF_TEST(SG_Fence_Slots, 0x343810)
{
    // Also reached: UpdateChangedVertices 0x34a270, UpdateChangedIndices 0x349f20, UnbuildPost 0x348ee0, ShowSegment
    // 0x348b90, HideSegment 0x343440, ShowPost 0x349780, HidePost 0x3479c0, ListSubsetNames 0x349b40, FindFenceShape
    // 0x347890, FindShapeByName 0x347710 (also directly), and the helpers 0x34a5b0, 0x34a0a0, 0x34a180, 0x349cf0,
    // 0x349e00 (the in-place changes and the groups' vertex and index updates).
    SlotScope s;
    unsigned ops[16][2] = {};
    sgfx::CheckSides(ctx, "fence slots", 400, Build, [&](bool original, std::mt19937 &rng) {
        SetWorld(s.catalog, rng);
        uint8_t *const base = Make(ctx, original);
        if (!original) s.scope.base.stands.Ours(base);
        Node *const node = NodeAt(base);
        if (rng() % 4 != 0) node->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&mgfx::w.listeners[0]));
        Face *const face = FaceAt(base);
        for (int step = 0; step < 40; ++step) {
            const unsigned op = step < 6 ? 0 : rng() % 16;
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            drawfx::Note("op", op);
            gStandSalt = rng();
            fencefx::gSubsetSkew = 0;
            const FloorEdge edge = RandomEdge(rng);
            const LayerVertex post = RandomPost(rng);
            const int32_t style = int32_t(rng() % 4);
            const uint32_t id = rng() % 8 ? gIds[rng() % 4] : rng();
            unsigned path = 0;
            switch (op) {
            case 0: drawfx::Note("added", uint8_t(face->AddSegment(&edge, &style, rng() % 3 == 0))); break;
            case 1: face->RemoveSegment(&edge, rng() % 3 == 0); break;
            case 2: face->ChangeSegment(&edge, &style); break;
            case 3: face->SetPostValue(&id, &post); break;
            case 4: node->Rebuild(); break;
            case 5:
                path = node->mVertexArray.mPtr != nullptr;
                w.device.value[0] = rng() % 8 != 0;
                face->UpdateChangedVertices();
                w.device.value[0] = 1;
                NoteLocks("locks");
                break;
            case 6:
                path = node->mIndexArray.mPtr != nullptr;
                w.device.value[0] = rng() % 8 != 0;
                face->UpdateChangedIndices();
                w.device.value[0] = 1;
                NoteLocks("locks");
                break;
            case 7:
                path = KindOf(id) != 0;
                drawfx::Note("built post", uint8_t(face->BuildPost(&id, &post, rng() % 2 != 0)));
                break;
            case 8:
                path = node->mPostGroupNames.count(post) != 0;
                face->UnbuildPost(&post);
                break;
            case 9:
                path = node->mSegmentGroupNames.size() != 0;
                drawfx::Note("shown", uint8_t(face->ShowSegment(&edge, int32_t(rng()))));
                break;
            case 10:
                path = node->mSegmentGroupNames.size() != 0;
                face->HideSegment(&edge);
                break;
            case 11:
                path = node->mPostGroupNames.count(post) != 0;
                drawfx::Note("shown", uint8_t(face->ShowPost(&post, int32_t(rng()))));
                break;
            case 12:
                path = node->mPostGroupNames.count(post) != 0;
                face->HidePost(&post);
                break;
            case 13: {
                nTSSG::GeometrySubsetNames names;
                if (rng() % 8 == 0) names.emplace_back().mName = "before";
                const bool listed = face->ListSubsetNames(&edge, &id, &names);
                path = listed;
                drawfx::Note("listed", {uint8_t(listed), uint32_t(names.size())});
                for (const auto &entry : names) {
                    sgfx::NoteText("name", entry.mName.c_str());
                    sgfx::NoteText("material", entry.mMaterial.c_str());
                    drawfx::Note("value", entry.mValue);
                }
                break;
            }
            case 14: {
                cIGZUnknown *out = reinterpret_cast<cIGZUnknown *>(&gGeometry[0]); // overwritten
                face->FindFenceShape(id, rng() % 2 != 0, rng() % 2 != 0, &out);
                path = out != nullptr;
                drawfx::Note("shape", GeometryId(out));
                break;
            }
            default: {
                static const char *const kNamesIn[] = {"picket", "Iron_Rail", "", nullptr};
                const char *const name = kNamesIn[rng() % 4];
                cIGZUnknown *out = reinterpret_cast<cIGZUnknown *>(&gGeometry[0]);
                using FindFn = void(__stdcall *)(const char *, cIGZUnknown **);
                if (original)
                    ctx.Original<FindFn>(0x347710)(name, &out);
                else
                    Access::FindShapeByName(name, &out);
                path = out != nullptr;
                drawfx::Note("shape", GeometryId(out));
                break;
            }
            }
            if (!original) ++ops[op][path ? 1 : 0];
            NoteSlotState("after", base);
        }
        CheckTables(ctx, base, original);
        FaceOf(base, rng() % 6)->Release();
        gBase = nullptr;
        mgfx::NoteRefs("refs after");
        sgfx::gPool.NoteCounts();
    });
    w.manager.Drop();
    for (unsigned op = 5; op < 16; ++op)
        for (unsigned path = 0; path < 2; ++path)
            if (ops[op][path] < 20) ctx.Fail("op %u path %u hit %u times", op, path, ops[op][path]);
}

// ---- SG_Fence_PostLookups, SG_Fence_PieceNames, SG_Fence_PostPieces: the post builders of lane 261211l (WL-F1d) ----
namespace {

using nTSSG::BoundBox;
using nGZSceneGraph::cIGeometryDataContainer;

worldfx::Fake gArch; // the catalog's fence arch (FindFenceArchByKey 34): its model names (slots 4-7)
worldfx::Fake gRooms; // the world DB's partitions for the names: GetRoomAtPosition (80)
worldfx::Fake gPostShape, gPostContainer; // what BuildPostPiece is handed

uint32_t NoteAddRef(worldfx::Fake *self, const uint32_t *)
{
    drawfx::Note("addref", self->id);
    return 1;
}

// FillGeometryContainer 0xaebc70: the shape it was handed; a container (always one when it answers true: the original
// caches it and AddRefs it unchecked on a hit), or none.
bool __cdecl StandFillContainer(nGZSceneGraph::cICompositionTreeNode *node, void *out)
{
    auto *const cell = static_cast<cIGZUnknown **>(out);
    drawfx::Note("fill container", {GeometryId(reinterpret_cast<cIGZUnknown *>(node)), GeometryId(*cell)});
    const uint32_t h = Mix(gStandSalt, ++gStandCalls);
    if (h % 4 == 0) return false;
    *cell = reinterpret_cast<cIGZUnknown *>(&gGeometry[1 + (h >> 4) % 3]);
    return true;
}

// GetRoomAtPosition: the position's words, the kind and the flag; a room from them (some past 0x7fff, some -1).
uint32_t RoomAt(worldfx::Fake *, const uint32_t *args)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, reinterpret_cast<const void *>(uintptr_t(args[0])), 12);
    words.insert(words.end(), {args[1], args[2] & 0xff});
    mgfx::EmitChunks("room at", words);
    const uint32_t h = Mix(Mix(words[0], words[1]), Mix(words[2], gStandSalt));
    return h % 5 == 0 ? 0xffffu : h % 7 == 0 ? 0x8000u + h % 64 : h % 40;
}

// The container: CountGroups (44), GetGroupInfo (45), GetGroupVertexIndices (46); the shape's MaterialNameOf (53).
const char *const kGroupsIn[] = {"post", "", "a_post_group_name_long_enough_for_the_heap", "Post"};
const char *const kMaterials[] = {"fence_mat", "", "a_material_name_long_enough_for_the_heap", "Fence_Mat"};
uint32_t gRecordCount = 1;
uint32_t GroupInfo(worldfx::Fake *, const uint32_t *args)
{
    auto *const info = reinterpret_cast<nGZSceneGraph::cGeometryGroupInfo *>(uintptr_t(args[0]));
    drawfx::Note("group info", args[1]);
    const uint32_t h = Mix(gStandSalt, args[1] + 0x40);
    *info = {args[1], h % 3, h % 30, (h >> 4) % gRecordCount, int32_t(h % 5) - 2, kGroupsIn[(h >> 8) % 4], h % 2};
    return P(info);
}
uint32_t GroupIndices(worldfx::Fake *, const uint32_t *args)
{
    drawfx::Note("group indices", args[1]);
    auto *const range = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    range[0] = range[1] = range[2] = 0; // empty: AppendIndexRange is stood in
    return args[0];
}
uint32_t MaterialOf(worldfx::Fake *, const uint32_t *args)
{
    const char *const group = reinterpret_cast<const char *>(uintptr_t(args[0]));
    sgfx::NoteText("material of", group);
    return P(kMaterials[Mix(gStandSalt, uint32_t(std::strlen(group))) % 4]);
}

// FillLotGeometryBuffers 0x3bbf30: the container and the transform; one record per link, each 0-2 positions.
void __cdecl StandFill(cIGeometryDataContainer *container, const float *transform,
                       std::vector<nTSSG::LotGeometryVectors> *out)
{
    std::vector<uint32_t> words{GeometryId(reinterpret_cast<cIGZUnknown *>(container)), uint32_t(out->size())};
    mgfx::Bits(words, transform, 64);
    mgfx::EmitChunks("fill buffers", words);
    out->resize(gRecordCount);
    std::mt19937 rng(Mix(gStandSalt, 0xf111));
    for (auto &record : *out)
        for (unsigned n = rng() % 3; n > 0; --n)
            for (float &v : record.mPositions.emplace_back().v) v = fencefx::Coordinate(rng);
}
// AppendIndexRange 0x314290: whole triangles (a triangle list's group indices).
void __cdecl StandAppend(nGZSceneGraph::cGeometryRange<uint16_t> *, std::vector<uint16_t> *out)
{
    drawfx::Note("append indices", uint32_t(out->size()));
    const uint32_t h = Mix(gStandSalt, ++gStandCalls);
    for (unsigned n = 3 * (h % 3); n > 0; --n) out->push_back(uint16_t(Mix(h, n) % 64));
}
// GroupBounds (slot 55, 0x3f4ba0): what it was handed; a box from the salt.
BoundBox *__fastcall StandGroupBounds(nTSSG::cBaseGeometryNode *self, void *, BoundBox *out, const char *name,
                                      cIGeometryDataContainer *container, const float *transform, uint32_t link,
                                      uint32_t group)
{
    sgfx::NoteText("group bounds", name);
    std::vector<uint32_t> words{At(self), GeometryId(reinterpret_cast<cIGZUnknown *>(container)), link, group};
    mgfx::Bits(words, transform, 64);
    mgfx::EmitChunks("group bounds", words);
    std::mt19937 rng(Mix(gStandSalt, group));
    for (float *v = &out->min.x, *end = v + 6; v != end; ++v) *v = fencefx::Coordinate(rng);
    return out;
}

struct PostScope {
    Scope scope;
    shape::StandIn fillContainer{0xaebc70u, &nGZSceneGraph::FillGeometryContainer, &StandFillContainer};
    shape::StandIn fill{0x3bbf30u, &nTSSG::FillLotGeometryBuffers, &StandFill};
    shape::StandIn append{0x314290u, &nTSSG::AppendIndexRange, &StandAppend};
    shape::CodePatch bounds = Patch(0x3f4ba0u, &StandGroupBounds);
    std::optional<shape::CodePatch> oursBounds;
    worldfx::Scope cells;
    worldfx::Catalog catalog;
    bool logging = worldfx::gLogging;
    explicit PostScope(bool standBuilders = true) : scope(standBuilders)
    {
        worldfx::gLogging = false; // the fakes' arguments are stack addresses: the custom slots note contents
        catalog.Plug(cells);
        cells.Set(worldfx::kWorldDbCell, &worldfx::gWorldDb);
        cells.Set(kSystemCell, &gSystem);
        fencefx::gWholeTriangles = true;
    }
    ~PostScope()
    {
        worldfx::gLogging = logging;
        fencefx::gWholeTriangles = false;
    }
    // The world as SG_Fence_Slots sets it, with an arch (precondition: the catalog has a default arch), counted
    // objects, rooms, and the post builder's shape and container.
    void Set(std::mt19937 &rng)
    {
        SetWorld(catalog, rng);
        for (unsigned i = 0; i < 4; ++i) gGeometry[i].Set(1, 0, 0, &NoteAddRef);
        gArch.Reset(740);
        for (unsigned slot = 4; slot < 8; ++slot) {
            const unsigned pick = rng() % 6;
            gArch.Set(slot, 0, pick < 4 ? P(kModelNames[pick]) : 0);
        }
        catalog.CatalogFake().Set(34, 2, P(&gArch));
        gRooms.Reset(741);
        gRooms.Set(80, 3, 0, &RoomAt);
        worldfx::gWorldDb.Set(39, 0, P(&gRooms)); // precondition: the world DB has its partitions
        gPostShape.Reset(742);
        gPostShape.Set(53, 1, 0, &MaterialOf);
        gPostContainer.Reset(743);
        gPostContainer.Set(44, 0, rng() % 4);
        gPostContainer.Set(45, 2, 0, &GroupInfo);
        gPostContainer.Set(46, 2, 0, &GroupIndices);
        gRecordCount = 1 + rng() % 3;
    }
    void Ours(const uint8_t *base)
    {
        scope.base.stands.Ours(base);
        if (oursBounds) return;
        const void *object = base;
        void *const *vt = *static_cast<void *const *const *>(object);
        oursBounds.emplace(shape::VirtualMemberCode(&nTSSG::cBaseGeometryNode::GroupBounds, vt),
                           reinterpret_cast<const void *>(&StandGroupBounds));
    }
};

// The caches by key, with the objects they hold.
void NoteCaches(const char *label, const Node *n)
{
    difftest::NotCounted bookkeeping;
    std::vector<uint32_t> words;
    for (const auto *cache : {&n->mStylePieces, &n->mSecondStylePieces}) {
        words.push_back(uint32_t(cache->size()));
        for (const auto &[key, ref] : *cache)
            words.insert(words.end(), {key.mId, uint32_t(key.mFirst), uint32_t(key.mSecond), GeometryId(ref.mPtr)});
    }
    for (const auto *cache : {&n->mPairPieces, &n->mSecondPairPieces}) {
        words.push_back(uint32_t(cache->size()));
        for (const auto &[key, ref] : *cache) words.insert(words.end(), {key.mFirst, key.mSecond, GeometryId(ref.mPtr)});
    }
    mgfx::EmitChunks(label, words);
}

// The post groups' pieces in full (box, post, buffers, indices) and the names filed for each kind of post.
void NotePosts(const char *label, const Node *n)
{
    difftest::NotCounted bookkeeping;
    std::vector<uint32_t> words;
    for (const auto &[name, group] : n->mPostGroups) {
        sgfx::NoteText("post group", name.c_str());
        words.insert(words.end(), {uint32_t(group.mChanged), uint32_t(group.mPieces.size())});
        for (const auto &[post, ref] : group.mPieces) {
            const auto *const piece = static_cast<const nTSSG::cFenceVertexPiece *>(ref.mPtr);
            PostWords(words, post);
            PostWords(words, piece->mPost);
            mgfx::Bits(words, &piece->mBox, sizeof piece->mBox);
            words.insert(words.end(), {piece->mRefCount, uint32_t(piece->mHidden),
                                       uint32_t(piece->mBuffers.mPositions.size()), uint32_t(piece->mIndices.size())});
            for (const auto &v : piece->mBuffers.mPositions) mgfx::Bits(words, v.v, 12);
            for (uint16_t i : piece->mIndices) words.push_back(i);
        }
    }
    for (const auto *names : {&n->mPostGroupNames, &n->mSecondPostGroupNames, &n->mThirdPostGroupNames}) {
        words.push_back(uint32_t(names->size()));
        for (const auto &[post, name] : *names) {
            PostWords(words, post);
            sgfx::NoteText("filed name", name.c_str());
        }
    }
    mgfx::EmitChunks(label, words);
}

void Finish(difftest::Context &ctx, uint8_t *base, bool original, std::mt19937 &rng)
{
    CheckTables(ctx, base, original);
    FaceOf(base, rng() % 6)->Release();
    gBase = nullptr;
    mgfx::NoteRefs("refs after");
    sgfx::gPool.NoteCounts();
}

} // namespace

DIFF_TEST(SG_Fence_PostLookups, 0x347420)
{
    // Also reached: FindPairGeometry 0x347300 and FindArchShape 0x347670 (also called alone), over the verified
    // FindFenceShape 0x347890 and FindShapeByName 0x347710.
    PostScope s;
    using StyleFn = void(__fastcall *)(Node *, void *, const nTSSG::FenceStyleKey *, cIGZUnknown **, cIGZUnknown **);
    using PairFn = void(__fastcall *)(Node *, void *, const nTSSG::FencePairKey *, cIGZUnknown **, cIGZUnknown **);
    using ArchFn = void(__fastcall *)(Node *, void *, uint32_t, uint32_t, cIGZUnknown **);
    unsigned paths[3][3] = {};
    sgfx::CheckSides(ctx, "post lookups", 300, Build, [&](bool original, std::mt19937 &rng) {
        s.Set(rng);
        uint8_t *const base = Make(ctx, original);
        if (!original) s.Ours(base);
        Node *const node = NodeAt(base);
        for (int step = 0; step < 24; ++step) {
            const unsigned op = rng() % 3;
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            gStandSalt = rng();
            cIGZUnknown *shape = nullptr, *container = nullptr;
            const uint32_t id = rng() % 8 ? gIds[rng() % 4] : rng();
            unsigned path = 0;
            if (op == 0) {
                const nTSSG::FenceStyleKey key{id, rng() % 2 != 0, rng() % 2 != 0};
                path = node->mStylePieces.count(key) ? 2 : 0;
                if (original)
                    ctx.Original<StyleFn>(0x347420)(node, nullptr, &key, &shape, &container);
                else
                    Access::Run::FindStyleGeometry(*node, &key, &shape, &container);
                if (!path) path = node->mStylePieces.count(key) ? 1 : 0;
            } else if (op == 1) {
                const nTSSG::FencePairKey key{id, rng() % 6};
                path = node->mPairPieces.count(key) ? 2 : 0;
                if (original)
                    ctx.Original<PairFn>(0x347300)(node, nullptr, &key, &shape, &container);
                else
                    Access::Run::FindPairGeometry(*node, &key, &shape, &container);
                if (!path) path = node->mPairPieces.count(key) ? 1 : 0;
            } else {
                shape = rng() % 2 ? reinterpret_cast<cIGZUnknown *>(&gGeometry[0]) : nullptr; // overwritten
                const uint32_t part = rng() % 6;
                if (original)
                    ctx.Original<ArchFn>(0x347670)(node, nullptr, id, part, &shape);
                else
                    Access::FindArchShape(id, part, &shape);
                path = shape ? 1 : 0;
            }
            if (!original) ++paths[op][path];
            drawfx::Note("found", {GeometryId(shape), GeometryId(container)});
            if (shape) shape->Release();
            if (container) container->Release();
            NoteCaches("caches", node);
        }
        Finish(ctx, base, original, rng);
    });
    w.manager.Drop();
    // op 0/1: a miss left uncached, a miss cached, a hit; op 2: none, a shape.
    for (unsigned op = 0; op < 3; ++op)
        for (unsigned path = 0; path < (op < 2 ? 3u : 2u); ++path)
            if (paths[op][path] < 40) ctx.Fail("op %u path %u hit %u times", op, path, paths[op][path]);
}

DIFF_TEST(SG_Fence_PieceNames, 0x347060)
{
    // Also reached: the name's setters 0x349670 (material), 0x3496b0 (room), 0x3496d0 (block), 0x349590 (link index),
    // 0x349740 (kind), 0x349720 (group), 0x349760 (second kind's side) and its Compose 0x347010.
    PostScope s;
    using Fn = void(__fastcall *)(Node *, void *, const FloorEdge *, uint32_t, const char *, const char *,
                                  nTSSG::cFencePieceName *, int32_t);
    unsigned kinds[2] = {}, sides[2] = {};
    sgfx::CheckSides(ctx, "piece names", 200, Build, [&](bool original, std::mt19937 &rng) {
        s.Set(rng);
        uint8_t *const base = Make(ctx, original);
        if (!original) s.Ours(base);
        Node *const node = NodeAt(base);
        for (int step = 0; step < 16; ++step) {
            gStandSalt = rng();
            node->mDetailLevel = int32_t(1 + rng() % 6);
            FloorEdge edge{};
            for (auto &p : edge.point) p = {fencefx::Coordinate(rng), fencefx::Coordinate(rng), int32_t(rng() % 3)};
            switch (rng() % 4) {
            case 0: edge.point[1] = edge.point[0]; break; // a post
            case 1: // nearly a post: within the 32-ulp test, or just past it; or on another level
                edge.point[1] = edge.point[0];
                edge.point[1].x = std::bit_cast<float>(std::bit_cast<int32_t>(edge.point[0].x) + int32_t(rng() % 40));
                if (rng() % 4 == 0) edge.point[1].level += 1;
                break;
            default: break;
            }
            const int32_t side = rng() % 3 ? int32_t(rng() % 3) - 1 : int32_t(rng());
            const uint32_t link = rng() % 4 ? rng() % 4 : uint32_t(rng());
            nTSSG::cFencePieceName name;
            const char *const material = kMaterials[rng() % 4], *const group = kGroupsIn[rng() % 4];
            if (original)
                ctx.Original<Fn>(0x347060)(node, nullptr, &edge, link, material, group, &name, side);
            else
                Access::Run::NamePiece(*node, &edge, link, material, group, &name, side);
            if (!original) {
                ++kinds[name.mKind.mString == "Vertex"];
                ++sides[side != -1];
            }
            sgfx::NoteText("name", name.mName.ToChar());
            sgfx::NoteText("group", name.mGroup.ToChar());
            sgfx::NoteText("material", name.mMaterial.ToChar());
            sgfx::NoteText("kind", name.mKind.ToChar());
            drawfx::Note("parts", {name.mRoom, name.mLinkIndex, uint32_t(name.mBlockX), uint32_t(name.mBlockY),
                                   uint32_t(name.mPairSide)});
        }
        Finish(ctx, base, original, rng);
    });
    w.manager.Drop();
    if (kinds[0] < 100 || kinds[1] < 100 || sides[0] < 100 || sides[1] < 100)
        ctx.Fail("paths: segment %u, vertex %u, no side %u, side %u", kinds[0], kinds[1], sides[0], sides[1]);
}

DIFF_TEST(SG_Fence_PostPieces, 0x3461f0)
{
    // Also reached: FilePost 0x342e00 and NamePiece 0x347060 with the name's setters and Compose.
    // Narrowing: the container's groups name links under its records' count (0x3461f0 indexes the filled records by
    // the group's link index unchecked, imul ecx,[ebp-0x114],0x64 at 0x3464f3: ORIGINAL-BUG).
    PostScope s;
    using Fn = void(__fastcall *)(Node *, void *, const LayerVertex *, cIGZUnknown *, cIGZUnknown *, const float *,
                                  bool, bool);
    unsigned kinds[3] = {}, groups[2] = {}, hidden = 0;
    sgfx::CheckSides(ctx, "post pieces", 300, Build, [&](bool original, std::mt19937 &rng) {
        s.Set(rng);
        uint8_t *const base = Make(ctx, original);
        if (!original) s.Ours(base);
        Node *const node = NodeAt(base);
        for (unsigned k = rng() % 4; k; --k) node->mHiddenPosts.insert(RandomPost(rng));
        for (int step = 0; step < 8; ++step) {
            gStandSalt = rng();
            gPostContainer.Set(44, 0, rng() % 4);
            node->mDetailLevel = int32_t(1 + rng() % 4);
            const LayerVertex post = RandomPost(rng);
            float transform[16];
            for (float &v : transform) v = fencefx::Coordinate(rng);
            const unsigned kind = rng() % 3; // first, second, third
            cIGZUnknown *const shape = reinterpret_cast<cIGZUnknown *>(&gPostShape);
            cIGZUnknown *const container = reinterpret_cast<cIGZUnknown *>(&gPostContainer);
            if (original)
                ctx.Original<Fn>(0x3461f0)(node, nullptr, &post, shape, container, transform, kind == 1, kind == 2);
            else
                Access::Run::BuildPostPiece(*node, &post, shape, container, transform, kind == 1, kind == 2);
            if (!original) {
                const uint32_t count = gPostContainer.ret[44];
                ++kinds[kind], ++groups[count > 1];
                hidden += kind == 0 && count && node->mHiddenPosts.count(post);
            }
            NotePosts("posts", node);
        }
        NoteSlotState("after", base);
        Finish(ctx, base, original, rng);
    });
    w.manager.Drop();
    if (kinds[0] < 200 || kinds[1] < 200 || kinds[2] < 200 || groups[0] < 200 || groups[1] < 200 || hidden < 40)
        ctx.Fail("paths: first %u, second %u, third %u, 0-1 groups %u, more %u, hidden %u", kinds[0], kinds[1],
                 kinds[2], groups[0], groups[1], hidden);
}

namespace {

// The segment groups' pieces in full (box, edge, buffers, indices) and the names filed for each kind of segment.
void NoteSegments(const char *label, const Node *n)
{
    difftest::NotCounted bookkeeping;
    std::vector<uint32_t> words;
    for (const auto &[name, group] : n->mSegmentGroups) {
        sgfx::NoteText("segment group", name.c_str());
        words.insert(words.end(), {uint32_t(group.mChanged), uint32_t(group.mPieces.size())});
        for (const auto &[edge, ref] : group.mPieces) {
            const auto *const piece = static_cast<const nTSSG::cFenceSegmentPiece *>(ref.mPtr);
            EdgeWords(words, edge);
            EdgeWords(words, piece->mEdge);
            mgfx::Bits(words, &piece->mBox, sizeof piece->mBox);
            words.insert(words.end(), {piece->mRefCount, uint32_t(piece->mHidden),
                                       uint32_t(piece->mBuffers.mPositions.size()), uint32_t(piece->mIndices.size())});
            for (const auto &v : piece->mBuffers.mPositions) mgfx::Bits(words, v.v, 12);
            for (uint16_t i : piece->mIndices) words.push_back(i);
        }
    }
    for (const auto *names : {&n->mSegmentGroupNames, &n->mSecondSegmentGroupNames}) {
        words.push_back(uint32_t(names->size()));
        for (const auto &[edge, name] : *names) {
            EdgeWords(words, edge);
            sgfx::NoteText("filed name", name.c_str());
        }
    }
    mgfx::EmitChunks(label, words);
}

FloorEdge OrderedEdge(std::mt19937 &rng)
{
    const FloorEdge e = RandomEdge(rng);
    FloorEdge key;
    nTSSG::cFloorThicknessGeometryNode::OrderEdge(&key, &e);
    return key;
}

// ---- SG_Fence_SegmentBuild's stands: the verified world helpers and the node's verified pieces ----
// 0x3440b0 (SG_Fence_SegmentPieces verifies it): what it was handed; then, as the game's files a segment, a piece in one
// group (when the group has none at the segment yet) with its name recorded by the kind's names.
void __fastcall StandBuildSegmentPiece(Node *self, void *, const FloorEdge *segment, cIGZUnknown *shape,
                                       cIGZUnknown *container, const float *transform, bool diagonal, bool second)
{
    std::vector<uint32_t> words{At(self), GeometryId(shape), GeometryId(container), uint32_t(diagonal),
                                uint32_t(second)};
    EdgeWords(words, *segment);
    mgfx::Bits(words, transform, 64);
    mgfx::EmitChunks("build segment piece", words);
    std::mt19937 rng(Mix(gStandSalt, ++gStandCalls));
    const char *const name = fencefx::kGroupNames[rng() % 4];
    Node::SegmentGroup &g = self->mSegmentGroups[name];
    if (g.mPieces.find(*segment) != g.mPieces.end()) return;
    g.mPieces.emplace(*segment, fencefx::MakeSegmentPiece(*segment, rng));
    g.mChanged = true;
    (second ? self->mSecondSegmentGroupNames : self->mSegmentGroupNames).emplace(*segment, name);
}
// The ground height 0x7dddc0 over sloping ground: StandWithGroundHeight's `% 64` sees only the low bits of its hash,
// which are zero for whole-tile coordinates, so both ends of a segment got one height and the rise 0x343b90 shears into
// its transform (transform[8], stored at 0x343ea6) was never tested.
float *__cdecl StandSlopedGround(float *out, const float *in)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, in, 12);
    mgfx::EmitChunks("with ground height", words);
    out[0] = in[0];
    out[1] = in[1];
    out[2] = float(Mix(words[0], words[1] ^ words[2]) % 61) / 4.0f;
    return out;
}
bool __cdecl StandSegmentOnDeck(const float *segment)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, segment, 24);
    mgfx::EmitChunks("segment on deck", words);
    return Mix(Mix(words[0], words[1]), gStandSalt) % 3 == 0;
}
// CellOfRect 0x7ef3b0: the rectangle's words; a cell whose side mask is a diagonal (0x10 / 0x20) now and then.
int32_t *__cdecl StandCellOfRect(int32_t *out, const float *rect)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, rect, 24);
    mgfx::EmitChunks("cell of rect", words);
    const uint32_t h = Mix(Mix(words[0], words[4]), gStandSalt);
    const int32_t masks[] = {0x1, 0x2, 0x10, 0x20, 0x4};
    out[0] = int32_t(rect[0]);
    out[1] = int32_t(rect[1]);
    out[2] = int32_t(words[2] & 3);
    out[3] = masks[h % 5];
    out[4] = int32_t(h >> 8) % 3;
    return out;
}

// The world DB's partitions for the segment builders: WallSegmentOf (49) answers the wall handed in, the same with its
// ends swapped, or a unit diagonal from its first end (never a point); HasUnnamedSegment (72) and UnnamedWallId (74)
// from the run's words. The struct return's hidden pointer comes first.
uint32_t WallOf(worldfx::Fake *, const uint32_t *args)
{
    std::vector<uint32_t> words;
    const auto *const in = reinterpret_cast<const worldstructure::WallSegment *>(uintptr_t(args[1]));
    mgfx::Bits(words, in, 24);
    mgfx::EmitChunks("wall of", words);
    auto *const out = reinterpret_cast<worldstructure::WallSegment *>(uintptr_t(args[0]));
    const uint32_t h = Mix(Mix(words[0], words[3]), gStandSalt) % 4;
    *out = *in;
    if (h == 1) std::swap(out->from, out->to);
    if (h == 2) out->to = {in->from.x + 1.0f, in->from.y + (words[1] % 2 ? 1.0f : -1.0f), in->from.level};
    return args[0];
}
uint32_t HasUnnamed(worldfx::Fake *, const uint32_t *args) { return WallWords("has unnamed", args) % 3 != 0; }
uint32_t UnnamedId(worldfx::Fake *, const uint32_t *args) { return gIds[WallWords("unnamed id", args) % 4]; }

// The pair posts' headings: a grid run's (axis or diagonal).
float GridAngle(std::mt19937 &rng)
{
    const float dx = float(int(rng() % 3) - 1), dy = float(int(rng() % 3) - 1);
    return float(std::atan2(double(dy), double(dx)));
}

// Somewhere filed (by the first or second kind's names) or random.
template <class Names> auto FiledOr(const Names &names, std::mt19937 &rng, auto random)
{
    if (names.empty() || rng() % 3 == 0) return random(rng);
    auto it = names.begin();
    std::advance(it, rng() % names.size());
    return it->first;
}

} // namespace

DIFF_TEST(SG_Fence_SegmentPieces, 0x3440b0)
{
    // Also reached: FileSegment 0x342860 and NamePiece 0x347060 with the name's setters and Compose.
    // Narrowing: the container's groups name links under its records' count (0x3440b0 indexes the filled records by
    // the group's link index unchecked, imul at 0x344386: ORIGINAL-BUG).
    PostScope s;
    using Fn = void(__fastcall *)(Node *, void *, const FloorEdge *, cIGZUnknown *, cIGZUnknown *, const float *, bool,
                                  bool);
    unsigned kinds[2] = {}, groups[2] = {}, diagonals[2] = {}, hidden = 0, refiled = 0;
    sgfx::CheckSides(ctx, "segment pieces", 300, Build, [&](bool original, std::mt19937 &rng) {
        s.Set(rng);
        uint8_t *const base = Make(ctx, original);
        if (!original) s.Ours(base);
        Node *const node = NodeAt(base);
        for (unsigned k = rng() % 8; k; --k) node->mHiddenSegments.insert(OrderedEdge(rng));
        for (int step = 0; step < 8; ++step) {
            gStandSalt = rng();
            gPostContainer.Set(44, 0, rng() % 4);
            node->mDetailLevel = int32_t(1 + rng() % 4);
            const FloorEdge segment = OrderedEdge(rng);
            float transform[16];
            for (float &v : transform) v = fencefx::Coordinate(rng);
            const bool diagonal = rng() % 2, second = rng() % 2;
            cIGZUnknown *const shape = reinterpret_cast<cIGZUnknown *>(&gPostShape);
            cIGZUnknown *const container = reinterpret_cast<cIGZUnknown *>(&gPostContainer);
            if (!original) {
                const uint32_t count = gPostContainer.ret[44];
                ++kinds[second], ++groups[count > 1], ++diagonals[diagonal];
                hidden += !second && count && node->mHiddenSegments.count(segment);
                for (const auto &[name, group] : node->mSegmentGroups) refiled += count && group.mPieces.count(segment);
            }
            if (original)
                ctx.Original<Fn>(0x3440b0)(node, nullptr, &segment, shape, container, transform, diagonal, second);
            else
                Access::Run::BuildSegmentPiece(*node, &segment, shape, container, transform, diagonal, second);
            NoteSegments("segments", node);
        }
        NoteSlotState("after", base);
        Finish(ctx, base, original, rng);
    });
    w.manager.Drop();
    if (kinds[0] < 200 || kinds[1] < 200 || groups[0] < 200 || groups[1] < 200 || diagonals[0] < 200 ||
        diagonals[1] < 200 || hidden < 40 || refiled < 40)
        ctx.Fail("paths: first %u, second %u, 0-1 groups %u, more %u, straight %u, diagonal %u, hidden %u, refiled %u",
                 kinds[0], kinds[1], groups[0], groups[1], diagonals[0], diagonals[1], hidden, refiled);
}

DIFF_TEST(SG_Fence_SegmentBuild, 0x343b90)
{
    // Also reached: BuildSecondSegment 0x341f40, UnbuildSecondSegment 0x348380, BuildPairEndPost 0x3424a0,
    // BuildPairStartPost 0x342680 and UnbuildPairPost 0x3488b0 (each also called alone), over the verified
    // FindPairGeometry 0x347300 run for real (0x341f40 has its own copy inline, 0x342108-0x342250, which ours calls as
    // the pair posts' builds do). StandIns on both sides over the verified style lookup 0x347420, the piece builders
    // 0x3440b0 / 0x3461f0 and the world helpers (the kind 0x7ef790, the ground height 0x7dddc0 over sloping ground, the
    // deck test 0x7e2050, the cell 0x7ef3b0); worldfx fakes for the world
    // DB's partitions (49, 72, 74). Narrowing: every second-kind name filed has its group and the group the segment's
    // piece (the stands file so; 0x348380 uses the find 0x2eb8c0 at 0x348447 unchecked and takes the piece's node at
    // 0x34851f without the header test). Precondition: the world DB has its partitions (0x343b90 calls them
    // unchecked).
    PostScope s(false);
    shape::StandIn findStyle{0x347420u, Access::FindStyleGeometry, &StandFindStyle};
    shape::StandIn postPiece{0x3461f0u, Access::BuildPostPiece, &StandBuildPostPiece};
    shape::StandIn segmentPiece{0x3440b0u, Access::BuildSegmentPiece, &StandBuildSegmentPiece};
    shape::StandIn kind2{0x7ef790, &wcat::IsKind2, &StandIsKind2};
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandSlopedGround};
    shape::StandIn deck{0x7e2050, &worldheights::SegmentOnDeckFoundation, &StandSegmentOnDeck};
    shape::StandIn cell{0x7ef3b0, &worldrect::CellOfRect, &StandCellOfRect};
    gStrictFiling = true;
    using BuildFn = bool(__fastcall *)(Node *, void *, const FloorEdge *, const int32_t *);
    using SecondFn = void(__fastcall *)(Node *, void *, const FloorEdge *, const int32_t *);
    using UnbuildFn = void(__fastcall *)(Node *, void *, const FloorEdge *);
    using PairFn = bool(__fastcall *)(Node *, void *, const LayerVertex *, const uint32_t *, float, bool);
    using UnpairFn = void(__fastcall *)(Node *, void *, const LayerVertex *, bool);
    unsigned ops[6] = {}, effects[6] = {};
    sgfx::CheckSides(ctx, "segment build", 300, Build, [&](bool original, std::mt19937 &rng) {
        s.Set(rng);
        gRooms.Set(49, 2, 0, &WallOf);
        gRooms.Set(72, 1, 0, &HasUnnamed);
        gRooms.Set(74, 1, 0, &UnnamedId);
        uint8_t *const base = Make(ctx, original);
        if (!original) s.Ours(base);
        Node *const node = NodeAt(base);
        for (int step = 0; step < 16; ++step) {
            const unsigned op = rng() % 6;
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            gStandSalt = rng();
            const size_t before = node->mSegmentGroupNames.size() + node->mSecondSegmentGroupNames.size() +
                                  node->mSecondPostGroupNames.size() + node->mThirdPostGroupNames.size();
            const int32_t style = int32_t(rng() % 8 ? gIds[rng() % 4] : rng());
            const uint32_t id = uint32_t(style);
            if (op == 0) {
                const FloorEdge segment = RandomEdge(rng);
                bool built;
                if (original)
                    built = ctx.Original<BuildFn>(0x343b90)(node, nullptr, &segment, &style);
                else
                    built = Access::Run::BuildSegment(*node, &segment, &style);
                drawfx::Note("built", uint32_t(built));
            } else if (op == 1 || op == 2) {
                FloorEdge segment = op == 2 ? FiledOr(node->mSecondSegmentGroupNames, rng, OrderedEdge)
                                            : RandomEdge(rng);
                if (rng() % 2) std::swap(segment.point[0], segment.point[1]);
                if (op == 1 && rng() % 6 == 0) segment.point[1].y = segment.point[0].y + 1.0f; // a diagonal run
                if (op == 1 && original)
                    ctx.Original<SecondFn>(0x341f40)(node, nullptr, &segment, &style);
                else if (op == 1)
                    Access::Run::BuildSecondSegment(*node, &segment, &style);
                else if (original)
                    ctx.Original<UnbuildFn>(0x348380)(node, nullptr, &segment);
                else
                    Access::Run::UnbuildSecondSegment(*node, &segment);
            } else if (op == 3 || op == 4) {
                const LayerVertex post = RandomPost(rng);
                const float angle = GridAngle(rng);
                const bool alongX = rng() % 2;
                const uint32_t rva = op == 3 ? 0x3424a0 : 0x342680;
                bool built;
                if (original)
                    built = ctx.Original<PairFn>(rva)(node, nullptr, &post, &id, angle, alongX);
                else if (op == 3)
                    built = Access::Run::BuildPairEndPost(*node, &post, &id, angle, alongX);
                else
                    built = Access::Run::BuildPairStartPost(*node, &post, &id, angle, alongX);
                drawfx::Note("built", uint32_t(built));
            } else {
                const bool second = rng() % 2;
                const LayerVertex post = FiledOr(second ? node->mSecondPostGroupNames : node->mThirdPostGroupNames,
                                                 rng, RandomPost);
                if (original)
                    ctx.Original<UnpairFn>(0x3488b0)(node, nullptr, &post, second);
                else
                    Access::Run::UnbuildPairPost(*node, &post, second);
            }
            const size_t after = node->mSegmentGroupNames.size() + node->mSecondSegmentGroupNames.size() +
                                 node->mSecondPostGroupNames.size() + node->mThirdPostGroupNames.size();
            if (!original) ++ops[op], effects[op] += after != before;
            NoteSegments("segments", node);
            NotePosts("posts", node);
            NoteCaches("caches", node);
        }
        NoteSlotState("after", base);
        Finish(ctx, base, original, rng);
    });
    gStrictFiling = false;
    w.manager.Drop();
    for (unsigned op = 0; op < 6; ++op)
        if (effects[op] < 100 || ops[op] - effects[op] < 40)
            ctx.Fail("op %u: %u runs, %u changed the names", op, ops[op], effects[op]);
}

DIFF_TEST(SG_Fence_SubsetLists, 0x345b20)
{
    // Also reached: ListPostSubsets 0x3446f0 (also called alone): the names filed for the segment or post, of the kind
    // the flags (0x100: the first kind's segments) or the pair flag pick, appended after what the list held.
    PostScope s;
    using SegmentFn = void(__fastcall *)(Node *, void *, const FloorEdge *, int32_t, nTSSG::GeometrySubsetNames *);
    using PostFn = void(__fastcall *)(Node *, void *, const LayerVertex *, int32_t, nTSSG::GeometrySubsetNames *, bool);
    const char *const names[] = {"fence_picket", "fence_iron_sub[2]", "", "a_name_long_enough_for_the_heap_sub[x]_sub[",
                                 "_sub[0]", "Railing"};
    unsigned paths[2][2] = {}, empty = 0;
    sgfx::CheckSides(ctx, "subset lists", 200, Build, [&](bool original, std::mt19937 &rng) {
        s.Set(rng);
        uint8_t *const base = Make(ctx, original);
        Node *const node = NodeAt(base);
        for (unsigned k = rng() % 12; k; --k) {
            const char *const name = names[rng() % 6];
            switch (rng() % 5) {
            case 0: node->mSegmentGroupNames.emplace(OrderedEdge(rng), name); break;
            case 1: node->mSecondSegmentGroupNames.emplace(OrderedEdge(rng), name); break;
            case 2: node->mPostGroupNames.emplace(RandomPost(rng), name); break;
            case 3: node->mSecondPostGroupNames.emplace(RandomPost(rng), name); break;
            default: node->mThirdPostGroupNames.emplace(RandomPost(rng), name); break;
            }
        }
        for (int step = 0; step < 12; ++step) {
            nTSSG::GeometrySubsetNames list;
            for (unsigned k = rng() % 3 == 0; k; --k) list.emplace_back().mName = "held";
            const int32_t flags = rng() % 2 ? 0x100 : int32_t(rng() % 3 ? 0x200 : rng());
            const bool post = rng() % 2, pair = rng() % 2;
            if (!post) {
                const FloorEdge segment = OrderedEdge(rng);
                if (original)
                    ctx.Original<SegmentFn>(0x345b20)(node, nullptr, &segment, flags, &list);
                else
                    Access::Run::ListSegmentSubsets(*node, &segment, flags, &list);
            } else {
                const LayerVertex vertex = RandomPost(rng);
                if (original)
                    ctx.Original<PostFn>(0x3446f0)(node, nullptr, &vertex, flags, &list, pair);
                else
                    Access::Run::ListPostSubsets(*node, &vertex, flags, &list, pair);
            }
            if (!original) ++paths[post][post ? pair : flags == 0x100], empty += list.empty();
            drawfx::Note("listed", uint32_t(list.size()));
            for (const nTSSG::GeometrySubsetName &entry : list) {
                sgfx::NoteText("name", entry.mName.c_str());
                sgfx::NoteText("material", entry.mMaterial.c_str());
                drawfx::Note("value", entry.mValue);
            }
        }
        Finish(ctx, base, original, rng);
    });
    w.manager.Drop();
    if (paths[0][0] < 200 || paths[0][1] < 200 || paths[1][0] < 200 || paths[1][1] < 200 || empty < 100)
        ctx.Fail("paths: segment other %u, first %u; post %u, pair %u; empty %u", paths[0][0], paths[0][1],
                 paths[1][0], paths[1][1], empty);
}
