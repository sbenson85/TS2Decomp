// nPathPlanner::cQuadTree (lanes 261212j and 261212v, rows WL-P1c and WL-P1d): the tree's constructor, slots, cell
// factory, summaries, caches, lock, Init, edges (added, removed, counted, queued while locked, laid over the cells with
// the splits and merges that brings) and destructor against the image's, over drawn scripts of operations on one tree
// per side.
//
// The edge helpers are reached through the hooked members above them (AddEdge 0x207970, RemoveEdge 0x209c70, Lock
// 0x209280, InsertEdge 0x207aa0): the cell's AddEdge 0x2054f0, FindEdge 0x206040 and RemoveEdge 0x206cd0, the tree's
// AddEdgeNow 0x208a50 and ApplyQueuedEdges 0x209910, and QuadrantOverlaps 0x20a170.
//
// The queries and links (lane 261213b, row WL-P1e) run in the same scripts, between the operations that change the
// tree: CellAt 0x2085f0, LinkNode 0x207fc0, PathCost 0x208440, SegmentBlocked 0x208cc0, SegmentUniformCost 0x208ec0,
// PushOut 0x209560 and LinkAllCells 0x20a400, with the search's level rules or none, over points and walks drawn on and
// near the cells' borders. Their helpers are reached through them: the cell's ClipSegment 0x206820 (the three walks),
// and LinkCells 0x20a420, LinkAlongSide 0x2091d0, UnlinkSubtree 0x205fe0 and MarkLinksDirty 0x206c80 (LinkAllCells).
// The marker nodes LinkNode links are plain graph nodes (ours on both sides), compared by their links.
//
// Narrowings, as the planner uses the tree:
// - the constructor leaves +0x34 unset (drawn bytes stay), so it is not compared; the containers' head nodes are
//   compared by shape (self-linked, colour and nil bytes), not by address. The planner calls Init (which sets +0x34)
//   on the tree it has just built (slots 6 and 7, 0x2036f0 and 0x203ac0) before any edge goes in, so a script either
//   starts with Init or sets +0x34 itself before making a root; Init is called again on a tree that has a root only
//   before any edge goes in (it drops the old root without taking its cells out of the tree's sets);
// - the destructor (reached by Release) needs a root, as the image's does: every script makes one first;
// - an edge's +0x30 and +0x34 are compared only once mEvaluated is set: AddEdge (0x207970) leaves them, and their only
//   reader (0x206d90) sets both before it sets mEvaluated;
// - cells are split (by the script's own factory calls or by Split 0x209e30) only above the last level, mMaxDepth - 1:
//   the tree's only split is InsertEdge's (0x207aa0), which stops at that level, and InsertEdge looks for equality
//   with it, so below it the image splits without end (until the pool runs out);
// - the edge sets are compared as sorted lists of normalised edges (the image orders them by heap address);
// - Unlock (0x207e90, 4 bytes) is inline on both sides;
// - the queries are asked of a tree with a root, as the planner asks them (after Init): the walks read the root's
//   children without a null test, on both sides. Their fixed walk stack (16 cells, and mMaxDepth for PathCost) never
//   fills: no cell is split at or below the last level (see above), so the walks never go deeper than mMaxDepth.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "path_planner_pool.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "world/PathPlannerQuadTree.h"
#include "world/PathPlannerTree.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <random>
#include <type_traits>
#include <vector>

using namespace nPathPlanner;

#pragma comment(linker, "/alternatename:_ts2_PP_cQuadTree_vftable=??_7cQuadTree@nPathPlanner@@6B@")
extern "C" const void *const ts2_PP_cQuadTree_vftable[];

namespace {

constexpr uint32_t kTreeTable = 0xda767c;

const vtpair::Entry kQuadTreePairs[] = {
    {"nPathPlanner::cQuadTree", kTreeTable, [] { return static_cast<const void *>(ts2_PP_cQuadTree_vftable); }},
};
REGISTER_VT_PAIRS(kQuadTreePairs);

using TreeCtorFn = void *(__thiscall *)(void *);
using TreeFn = void(__thiscall *)(cQuadTree *);
using TreeCellFn = void(__thiscall *)(cQuadTree *, cQuadTreeCell *);
using SummarizeFn = void(__thiscall *)(cQuadTree *, cQuadTreeCell *, cCellSummaries *);
using MakeCellFn = void(__thiscall *)(cQuadTree *, int32_t, int32_t, int32_t, float, cQuadTreeCell **);
using SetChildFn = void(__thiscall *)(cQuadTreeCell *, int32_t, cQuadTreeCell *);
using SquareFn = void(__thiscall *)(const cQuadTreeCell *, cCellEdge *);
using CellFn = void(__thiscall *)(cQuadTreeCell *);
using InitFn = void(__thiscall *)(cQuadTree *, cPathPlanner *, float, float, float, float, float, float, int32_t);
using AddEdgeFn = bool(__thiscall *)(cQuadTree *, float, float, float, float, float, uint32_t, uint32_t, uint32_t,
                                     cCellEdgeCallback, cIGZUnknown *, uint16_t);
using KeyFn = bool(__thiscall *)(cQuadTree *, uint32_t, uint32_t);
using EdgeCountFn = int32_t(__thiscall *)(cQuadTree *, uint32_t, uint32_t);
using TreeCellBoolFn = bool(__thiscall *)(cQuadTree *, cQuadTreeCell *);
using CellBoolFn = bool(__thiscall *)(const cQuadTreeCell *);
using CellCostFn = float(__thiscall *)(cQuadTreeCell *, cSearchParams *);
using CellAtFn = cQuadTreeCell *(__thiscall *)(cQuadTree *, float, float);
using LinkNodeFn = bool(__thiscall *)(cQuadTree *, cAStarGraphNode *);
using PathCostFn = float(__thiscall *)(cQuadTree *, cSearchParams *, float, float, float, float);
using SegmentBlockedFn = bool(__thiscall *)(cQuadTree *, cSearchParams *, float, float, float, float, float);
using SegmentUniformCostFn = bool(__thiscall *)(cQuadTree *, cSearchParams *, float, float, float, float, float,
                                                float *);
using PushOutFn = bool(__thiscall *)(cQuadTree *, cSearchParams *, float, float, float *, float *, float);

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
uint32_t Word(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

// Edge data: counts its references and never goes away.
struct Counter : cIGZUnknown {
    uint32_t count = 1;
    uint32_t releases = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++count; }
    uint32_t Release() override
    {
        ++releases;
        return --count;
    }
};

// A cell edge's callback: never asked here (the tree passes no search), but present so the cells see callback edges.
void EdgeCallback(uint32_t *, float *, cIGZUnknown *, const int16_t *) {}

struct Side {
    bool ours;
    difftest::Context &ctx;
    cQuadTree *tree = nullptr;
    std::vector<std::unique_ptr<cCellEdge>> cellEdges; // the cells' edges (the cells never own them)
    Counter counters[3];
    // The planner's marker nodes linked into the graph by LinkNode (ours on both sides; held until the script ends).
    std::vector<std::unique_ptr<cAStarGraphNode>> nodes;
    std::vector<uint32_t> log;

    Side(bool o, difftest::Context &c) : ours(o), ctx(c) {}
    void Note(uint32_t w) { log.push_back(w); }
    uint32_t Norm(const void *p) const
    {
        if (!p) return 0;
        if (p == tree) return 1;
        for (uint32_t i = 0; i < 3; ++i)
            if (p == &counters[i]) return 2 + i;
        for (uint32_t i = 0; i < nodes.size(); ++i)
            if (p == nodes[i].get()) return 0x100 + i;
        return PoolNorm(p);
    }

    cQuadTreeCell *CellAt(float x, float y)
    {
        if (ours) return tree->CellAt(x, y);
        return ctx.Original<CellAtFn>(0x2085f0)(tree, x, y);
    }
    bool LinkNode(cAStarGraphNode *node)
    {
        if (ours) return tree->LinkNode(node);
        return ctx.Original<LinkNodeFn>(0x207fc0)(tree, node);
    }
    float PathCost(cSearchParams *params, const float *seg)
    {
        if (ours) return tree->PathCost(params, seg[0], seg[1], seg[2], seg[3]);
        return ctx.Original<PathCostFn>(0x208440)(tree, params, seg[0], seg[1], seg[2], seg[3]);
    }
    bool SegmentBlocked(cSearchParams *params, const float *seg, float margin)
    {
        if (ours) return tree->SegmentBlocked(params, seg[0], seg[1], seg[2], seg[3], margin);
        return ctx.Original<SegmentBlockedFn>(0x208cc0)(tree, params, seg[0], seg[1], seg[2], seg[3], margin);
    }
    bool SegmentUniformCost(cSearchParams *params, const float *seg, float margin, float *cost)
    {
        if (ours) return tree->SegmentUniformCost(params, seg[0], seg[1], seg[2], seg[3], margin, cost);
        return ctx.Original<SegmentUniformCostFn>(0x208ec0)(tree, params, seg[0], seg[1], seg[2], seg[3], margin, cost);
    }
    bool PushOut(cSearchParams *params, float x, float y, float *outX, float *outY, float radius)
    {
        if (ours) return tree->PushOut(params, x, y, outX, outY, radius);
        return ctx.Original<PushOutFn>(0x209560)(tree, params, x, y, outX, outY, radius);
    }

    void MakeCell(int32_t depth, int32_t column, int32_t row, float size, cQuadTreeCell **out)
    {
        if (ours) tree->MakeCell(depth, column, row, size, out);
        else ctx.Original<MakeCellFn>(0x207d80)(tree, depth, column, row, size, out);
    }
    void SetChild(cQuadTreeCell *cell, int32_t i, cQuadTreeCell *child)
    {
        if (ours) cell->SetChild(i, child);
        else ctx.Original<SetChildFn>(0x206d30)(cell, i, child);
    }
    void RecycleCells(cQuadTreeCell *cell)
    {
        if (ours) tree->RecycleCells(cell);
        else ctx.Original<TreeCellFn>(0x2081c0)(tree, cell);
    }
    void TreeCall(uint32_t rva, void (cQuadTree::*fn)())
    {
        if (ours) (tree->*fn)();
        else ctx.Original<TreeFn>(rva)(tree);
    }
    void TreeCellCall(uint32_t rva, void (cQuadTree::*fn)(cQuadTreeCell *), cQuadTreeCell *cell)
    {
        if (ours) (tree->*fn)(cell);
        else ctx.Original<TreeCellFn>(rva)(tree, cell);
    }
    bool TreeCellBoolCall(uint32_t rva, bool (cQuadTree::*fn)(cQuadTreeCell *), cQuadTreeCell *cell)
    {
        if (ours) return (tree->*fn)(cell);
        return ctx.Original<TreeCellBoolFn>(rva)(tree, cell);
    }
    void Init(float x, float y, float width, float height, float cellSize, float unidentified, int32_t level)
    {
        if (ours) tree->Init(nullptr, x, y, width, height, cellSize, unidentified, level);
        else ctx.Original<InitFn>(0x208830)(tree, nullptr, x, y, width, height, cellSize, unidentified, level);
    }
    bool AddEdge(const float *b, float cost, uint32_t level, uint32_t side, uint32_t id, cCellEdgeCallback callback,
                 cIGZUnknown *data, uint16_t flags)
    {
        if (ours) return tree->AddEdge(b[0], b[1], b[2], b[3], cost, level, side, id, callback, data, flags);
        return ctx.Original<AddEdgeFn>(0x207970)(tree, b[0], b[1], b[2], b[3], cost, level, side, id, callback, data,
                                                 flags);
    }
    bool RemoveEdge(uint32_t side, uint32_t id)
    {
        if (ours) return tree->RemoveEdge(side, id);
        return ctx.Original<KeyFn>(0x209c70)(tree, side, id);
    }
    int32_t EdgeCount(uint32_t side, uint32_t id)
    {
        if (ours) return tree->EdgeCount(side, id);
        return ctx.Original<EdgeCountFn>(0x208140)(tree, side, id);
    }
    // An edge as a number both sides agree on: its place among the tree's edges, the queued ones, or the script's own
    // cell edges.
    uint32_t EdgeNorm(const cCellEdge *edge) const
    {
        if (!edge) return 0;
        uint32_t at = 1;
        for (const cTreeEdges *map : {&tree->mEdges, &tree->mQueuedEdges}) {
            for (auto &[key, entry] : *map) {
                if (entry == edge) return at;
                ++at;
            }
        }
        for (uint32_t i = 0; i < cellEdges.size(); ++i)
            if (cellEdges[i].get() == edge) return 0x10000 + i;
        return 0xeeeeeeee;
    }
};

// The cells of the tree from the root, depth first.
void TreeCells(cQuadTreeCell *cell, std::vector<cQuadTreeCell *> &out)
{
    if (!cell) return;
    out.push_back(cell);
    for (auto &child : cell->mChildren) TreeCells(child.Get(), out);
}

// Every cell's cost asked as RefreshCaches 0x20a390 asks it (CostScale 0x206250 with no search), so the cells recompute
// (0x206d90 clears +0x40) and the next changes show in which cells they mark.
void EvaluateCosts(Side &s)
{
    std::vector<cQuadTreeCell *> cells;
    TreeCells(s.tree->mRoot.Get(), cells);
    for (cQuadTreeCell *c : cells)
        s.Note(Bits(s.ours ? c->cQuadTreeCell::CostScale(nullptr) : s.ctx.Original<CellCostFn>(0x206250)(c, nullptr)));
}

void DumpCell(const Side &s, cQuadTreeCell *c, std::vector<uint32_t> &out)
{
    // The flags' bits above the level are left as they were by the image's cell constructor (as in the cell tests).
    out.insert(out.end(), {s.Norm(c), c->mRefCount, c->mFlags & 0x1ffffu, uint32_t(c->mColumn), uint32_t(c->mRow), Bits(c->mSize),
                           uint32_t(c->mDepth), Bits(c->mCostScale), uint32_t(c->mEdges.size()),
                           s.Norm(c->mParentCell), uint32_t(c->mLevel), uint32_t(c->mNeighbors.size())});
    for (auto &child : c->mChildren) out.push_back(s.Norm(child.Get()));
    for (auto &neighbor : c->mNeighbors) out.push_back(s.Norm(neighbor.Get()));
}

void DumpEdge(const Side &s, const cCellEdge *e, std::vector<uint32_t> &out)
{
    for (float f : e->mBounds) out.push_back(Bits(f));
    out.insert(out.end(), {e->mUnidentified10, Bits(e->mCost), e->mLevel, e->mSide, e->mFlags, e->mId,
                           uint32_t(e->mCallback != nullptr), s.Norm(e->mData), uint32_t(e->mEvaluated)});
    if (e->mEvaluated) out.insert(out.end(), {Bits(e->mEvaluatedCost), e->mEvaluatedLevel});
}

void DumpEdgeMap(const Side &s, const cTreeEdges &map, std::vector<uint32_t> &out)
{
    out.push_back(uint32_t(map.size()));
    for (auto &[key, edge] : map) {
        out.insert(out.end(), {key.mSide, key.mId, edge ? 1u : 0u});
        if (edge) DumpEdge(s, edge, out);
    }
}

void Dump(Side &s, std::vector<uint32_t> &out)
{
    const cQuadTree &t = *s.tree;
    out.insert(out.end(), {0xd0d0d0d0u, t.mRefCount, s.Norm(t.mRoot.Get())});
    for (const auto *set : {&t.mCallbackCells, &t.mPortalCells}) {
        out.push_back(uint32_t(set->size()));
        for (cQuadTreeCell *cell : *set) out.push_back(s.Norm(cell));
    }
    std::vector<uint32_t> callbackEdges;
    for (cCellEdge *edge : t.mCallbackEdges) callbackEdges.push_back(s.EdgeNorm(edge));
    std::sort(callbackEdges.begin(), callbackEdges.end());
    out.push_back(uint32_t(callbackEdges.size()));
    out.insert(out.end(), callbackEdges.begin(), callbackEdges.end());
    for (float f : t.mBounds) out.push_back(Bits(f));
    out.insert(out.end(), {Bits(t.mCellSize), uint32_t(t.mMaxDepth), Bits(t.mUnidentified38)});
    DumpEdgeMap(s, t.mEdges, out);
    out.insert(out.end(), {uint32_t(t.mLevel), uint32_t(t.mLockDepth)});
    DumpEdgeMap(s, t.mQueuedEdges, out);
    DumpEdgeMap(s, t.mQueuedRemovals, out);
    out.insert(out.end(), {uint32_t(t.mSummarize), uint32_t(t.mLeavesOnly), uint32_t(t.mSummaries.size())});
    for (auto &[cell, summary] : t.mSummaries) {
        out.push_back(s.Norm(cell));
        for (float f : summary->mBounds) out.push_back(Bits(f));
        out.insert(out.end(), {Bits(summary->mCostScale), summary->mLevel, uint32_t(summary->mHasCallbackEdge),
                               uint32_t(summary->mUnidentified19)});
    }
    out.insert(out.end(), {t.mSearchGeneration, uint32_t(t.mFreeCells.size())});
    for (auto &cell : t.mFreeCells) DumpCell(s, cell.Get(), out);
    out.insert(out.end(), {uint32_t(t.mEdgesChanged), s.Norm(t.mUnidentified7c.Get())});
    std::vector<cQuadTreeCell *> cells;
    TreeCells(t.mRoot.Get(), cells);
    for (cQuadTreeCell *cell : cells) {
        DumpCell(s, cell, out);
        // The edges a cell in the tree lists, in order (a cell on the free list may still list freed edges).
        for (cCellEdge *edge : cell->mEdges) out.push_back(s.EdgeNorm(edge));
    }
    for (const Counter &counter : s.counters) out.insert(out.end(), {counter.count, counter.releases});
    for (const auto &node : s.nodes) {
        out.insert(out.end(), {uint32_t(node->mRefCount), uint32_t(node->mNeighbors.size())});
        for (auto &neighbor : node->mNeighbors) out.push_back(s.Norm(neighbor.Get()));
    }
}

void Compare(difftest::Context &ctx, const char *what, int c, const std::vector<uint32_t> &a,
             const std::vector<uint32_t> &b)
{
    ++ctx.cases;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    if (at != a.size() || at != b.size())
        ctx.Fail("%s case %d: word %zu of %zu/%zu differs (original %08x, ours %08x)", what, c, at, a.size(), b.size(),
                 at < a.size() ? a[at] : 0u, at < b.size() ? b[at] : 0u);
}

// The constructed tree's bytes: the table, then everything but the containers' head pointers and +0x34; each head
// node by shape.
void DumpConstructed(Side &s, const uint8_t *bytes, std::vector<uint32_t> &out)
{
    out.push_back(vtpair::IsTableOf(vtpair::WordAt(bytes), s.ours ? vtpair::Side::Ours : vtpair::Side::Original,
                                    kTreeTable));
    static const uint32_t kHeads[] = {0x08, 0x10, 0x18, 0x3c, 0x4c, 0x54, 0x60};
    for (uint32_t at = 4; at < cQuadTree::kSize; at += 4) {
        bool head = at == 0x34;
        for (uint32_t h : kHeads) head |= at == h;
        uint32_t w;
        std::memcpy(&w, bytes + at, 4);
        out.push_back(head ? 0 : w);
    }
    for (uint32_t h : kHeads) {
        uint8_t *node;
        std::memcpy(&node, bytes + h, 4);
        uint32_t links[3];
        std::memcpy(links, node, sizeof(links));
        for (uint32_t link : links) out.push_back(link == Word(node));
        out.insert(out.end(), {node[0xc], node[0xd]});
    }
}

struct Draws {
    std::mt19937 rng;
    explicit Draws(uint32_t seed) : rng(seed) {}
    uint32_t Pick(uint32_t n) { return rng() % n; }
    bool Chance(uint32_t n) { return rng() % n == 0; }
};

void AddCellEdges(Side &s, Draws &d, cQuadTreeCell *cell)
{
    static const float kCosts[] = {1.0f, 0.5f, 1.5f, 2.0f, 4.0f, 1.25f};
    const uint32_t n = d.Pick(4);
    for (uint32_t k = 0; k < n; ++k) {
        auto edge = std::make_unique<cCellEdge>();
        for (float &bound : edge->mBounds) bound = float(int(d.Pick(64)) - 8) * 0.5f;
        edge->mCost = kCosts[d.Pick(6)];
        edge->mLevel = d.Pick(6);
        edge->mSide = uint16_t(d.Pick(3));
        edge->mFlags = uint8_t(d.Pick(2));
        edge->mCallback = d.Chance(3) ? &EdgeCallback : nullptr;
        cell->mEdges.push_back(edge.get());
        s.cellEdges.push_back(std::move(edge));
    }
    cell->mFlags |= cQuadTreeCell::kCallbackEdgesDirty | cQuadTreeCell::kSide1EdgesDirty |
                    cQuadTreeCell::kSide0EdgesDirty | cQuadTreeCell::kCostDirty | cQuadTreeCell::kUniformDirty;
}

// A leaf split in four by the factory; the caller's references go once the parent holds the children.
void Split(Side &s, Draws &d, cQuadTreeCell *leaf)
{
    for (int32_t i = 0; i < 4; ++i) {
        cQuadTreeCell *child = nullptr;
        s.MakeCell(leaf->mDepth + 1, 2 * leaf->mColumn + (i & 1), 2 * leaf->mRow + (i >> 1), leaf->mSize * 0.5f, &child);
        s.Note(s.Norm(child));
        s.SetChild(leaf, i, child);
        s.Note(child->Release());
        AddCellEdges(s, d, child);
    }
    leaf->mFlags |= cQuadTreeCell::kCostDirty | cQuadTreeCell::kUniformDirty;
}

// An edge put straight into one of the tree's maps (with no cell listing it), as the destructor and ClearSummaries
// find them.
cCellEdge *NewTreeEdge(Side &s, Draws &d)
{
    auto *edge = new cCellEdge;
    Counter &data = s.counters[d.Pick(3)];
    data.AddRef();
    edge->mData = &data;
    return edge;
}

// The planner's edge words: the rectangle on the half-unit grid the cells' borders lie on, some edges just short of a
// border (inside or outside the removal's slack of 0.000625, or exactly that far), some backwards or empty.
void DrawEdgeBounds(Draws &d, float *b)
{
    static const float kNudges[] = {0.0f,      0.0f,       0.0f,     -0.0003f,   -0.0006f,
                                    -0.00065f, -0.0007f,   0.0003f,  -0.000625f, -0.00061f};
    b[0] = float(int(d.Pick(40)) - 4) * 0.5f;
    b[1] = float(int(d.Pick(40)) - 4) * 0.5f;
    b[2] = d.Chance(8) ? b[0] - 0.5f : b[0] + float(1 + d.Pick(24)) * 0.5f;
    b[3] = d.Chance(8) ? b[1] : b[1] + float(1 + d.Pick(24)) * 0.5f;
    for (int i = 0; i < 4; ++i)
        if (d.Chance(3)) b[i] += (i < 2 ? -1.0f : 1.0f) * kNudges[d.Pick(10)];
}

// A point for the queries, in the cells' own space (a cell's square is its column and row times its size, from the
// origin): often on a line of the finest grid, else anywhere over the root and a little beyond; sometimes just off by
// the clip's least length (1e-5), PathCost's margin (0.001), or near it.
float QueryCoord(Draws &d, float extent)
{
    static const float kNudges[] = {1e-5f, -1e-5f, 0.001f, -0.001f, 0.0011f, -0.0009f, 0.01f, -0.01f};
    float v = d.Chance(3) ? extent * float(d.Pick(17)) / 16.0f : float(int(d.Pick(1200)) - 100) * extent / 1000.0f;
    if (d.Chance(3)) v += kNudges[d.Pick(8)];
    return v;
}

// A walk for the segment queries: anywhere, along a grid line (on a border between cells), backwards, or a point.
void QuerySegment(Draws &d, float extent, float *seg)
{
    for (int i = 0; i < 4; ++i) seg[i] = QueryCoord(d, extent);
    switch (d.Pick(8)) {
    case 0: seg[3] = seg[1]; break; // across
    case 1: seg[2] = seg[0]; break; // down
    case 2:
        seg[2] = seg[0];
        seg[3] = seg[1];
        break;
    default: break;
    }
}

// A walk to the right across the right border of `cell`, grown by PathCost's margin as the clip grows it, inside that
// border for a share of its length just under the clip's least share (1e-5), exactly it, or just over it. The end is
// put where the share divides out, then moved a float step at a time until the clip's own division gives it exactly
// (nine times in ten).
void GrazeSegment(Draws &d, const cQuadTreeCell *cell, float *seg)
{
    static const float kShares[] = {0.5e-5f, 1e-5f, 2e-5f};
    const float share = kShares[d.Pick(3)];
    const float edge = float(cell->mColumn + 1) * cell->mSize + 0.001f;
    const float length = cell->mSize * float(1 + d.Pick(4));
    const float from = edge - share * length;
    float to = from + (edge - from) / share; // about `length` on, as `edge - from` rounds
    for (int i = 0; i < 64 && (edge - from) / (to - from) != share; ++i)
        to = std::nextafter(to, (edge - from) / (to - from) > share ? FLT_MAX : -FLT_MAX);
    const float y = (float(cell->mRow) + 0.5f) * cell->mSize;
    seg[0] = from;
    seg[1] = y;
    seg[2] = to;
    seg[3] = y;
}

// A point in one quarter of a cell's square (the quarters the diagonals cut), out to a little past its side, as
// PushOut sees it from the cell's centre: on a diagonal (dx == ±dy, which quarter is then the tie's) two times in
// nine.
void NearCell(Draws &d, const cQuadTreeCell *cell, float *x, float *y)
{
    const float along = cell->mSize * float(1 + d.Pick(12)) / 16.0f;
    const float across = along * float(int(d.Pick(9)) - 4) / 4.0f;
    const float cx = float((cell->mColumn + 0.5) * cell->mSize);
    const float cy = float((cell->mRow + 0.5) * cell->mSize);
    switch (d.Pick(4)) {
    case 0: *x = cx + along, *y = cy + across; break; // right
    case 1: *x = cx + across, *y = cy + along; break; // below
    case 2: *x = cx - along, *y = cy + across; break; // left
    default: *x = cx + across, *y = cy - along; break; // above
    }
}

// The search's cost and level rules, or none (the planner passes none outside a search).
cSearchParams *QueryParams(Draws &d, cSearchParams &params)
{
    if (d.Chance(3)) return nullptr;
    params = cSearchParams{};
    params.mLevelLimit = d.Chance(3) ? d.Pick(4) : d.Pick(20);
    if (d.Chance(2)) params.mFlags |= d.rng() & 0x43f;
    if (d.Chance(3)) params.mFlags |= 0x40;
    if (d.Chance(4)) params.mFlags |= 0x80;
    if (d.Chance(4)) params.mFlags |= 0x100;
    return &params;
}

void RunScript(Side &s, uint32_t seed, std::vector<uint32_t> &out)
{
    Draws d(seed);
    std::vector<uint8_t> drawn(cQuadTree::kSize);
    for (auto &b : drawn) b = uint8_t(d.rng());
    void *memory = ::operator new(cQuadTree::kSize);
    std::memcpy(memory, drawn.data(), drawn.size());
    s.tree = s.ours ? ::new (memory) cQuadTree : static_cast<cQuadTree *>(s.ctx.Original<TreeCtorFn>(0x2074d0)(memory));
    DumpConstructed(s, static_cast<const uint8_t *>(memory), out);
    cQuadTree *tree = s.tree;
    s.Note(tree->AddRef()); // the planner's reference
    tree->mEdgesChanged = d.Chance(2); // either way, as the planner's reader leaves it (see case 14)

    tree->mLevel = int32_t(d.Pick(5));
    if (d.Chance(3)) { // a tree with no root yet: Summarize 0x208290 returns at once on a null cell
        cCellSummaries other;
        if (s.ours) tree->Summarize(nullptr, &other);
        else s.ctx.Original<SummarizeFn>(0x208290)(tree, nullptr, &other);
        s.Note(uint32_t(other.size()));
        tree->SetSummaryMode(true, d.Chance(2)); // slot 4: 0x209de0, summarising the missing root
        s.Note(uint32_t(tree->mSummaries.size()));
    }
    if (d.Chance(4)) { // an edge before there is a root: refused (0x207970), nothing allocated or queued
        float b[4];
        DrawEdgeBounds(d, b);
        const bool locked = d.Chance(2); // the root test comes before the lock's queue
        if (locked) tree->mLockDepth = 1;
        s.Note(s.AddEdge(b, 1.0f, 0, 0, 1, nullptr, nullptr, 0));
        if (locked) tree->mLockDepth = 0;
    }
    if (d.Chance(2)) { // slots 6 and 7 of the planner: Init on the new tree
        static const float kCellSizes[] = {1.0f, 2.0f, 0.5f, 1.5f};
        // Extents across powers of two, whole and not (the ceilings), and one cell or less (no levels below the root).
        static const float kExtents[] = {16.0f, 15.0f, 17.0f, 8.0f, 1.0f, 0.5f, 3.25f, 12.5f};
        const float cellSize = kCellSizes[d.Pick(4)];
        const float width = kExtents[d.Pick(8)], height = kExtents[d.Pick(8)];
        const float x = float(int(d.Pick(8)) - 2), y = float(int(d.Pick(8)) - 2);
        s.Init(x, y, width, height, cellSize, float(d.Pick(4)) * 0.25f, int32_t(d.Pick(5)));
        if (d.Chance(3)) {
            // Init again before any edge (no cell in the tree's sets yet), with the old root held: Init lets go of
            // the tree's reference to it before making the new one.
            cQuadTreeCell *old = tree->mRoot.Get();
            old->AddRef();
            s.Init(x, y, width, height, cellSize, 0.5f, int32_t(d.Pick(5)));
            s.Note(old->mRefCount);
            s.Note(uint32_t(tree->mRoot.Get() != old));
            s.Note(old->Release());
        }
    } else {
        tree->mMaxDepth = int32_t(1 + d.Pick(5));
        // The bounds Init would give the root's square (the queries test points against them).
        tree->mBounds[0] = tree->mBounds[2] = 0.0f;
        tree->mBounds[1] = tree->mBounds[3] = 16.0f;
        cQuadTreeCell *root = nullptr;
        s.MakeCell(0, 0, 0, 16.0f, &root);
        tree->mRoot.Assign(root);
        s.Note(root->Release());
    }
    AddCellEdges(s, d, tree->mRoot.Get());
    if (d.Chance(3)) {
        tree->mUnidentified7c.Assign(&s.counters[0]);
        s.counters[0].Release(); // the tree's reference only
        s.counters[0].releases = 0;
    }

    const uint32_t ops = 10 + d.Pick(40);
    for (uint32_t op = 0; op < ops; ++op) {
        std::vector<cQuadTreeCell *> cells;
        TreeCells(tree->mRoot.Get(), cells);
        cQuadTreeCell *cell = cells[d.Pick(uint32_t(cells.size()))];
        const uint32_t kind = d.Pick(41);
        s.Note(0xc0de0000u + kind);
        switch (kind) {
        case 0:
        case 1: {
            const bool summarize = !d.Chance(3), leavesOnly = d.Chance(2);
            // Slot 4: 0x209de0 on the image's table. Our side enters half the time through the adapter the hook
            // installs at that address, as the game's calls through the image's table do.
            const bool viaAdapter = d.Chance(2);
            if (s.ours && viaAdapter) cQuadTreeAdapters::SetSummaryMode(tree, nullptr, summarize, leavesOnly);
            else tree->SetSummaryMode(summarize, leavesOnly);
            break;
        }
        case 2: s.TreeCellCall(0x207960, &cQuadTree::SummarizeCell, cell); break;
        case 3: {
            cCellSummaries other;
            if (s.ours) tree->Summarize(cell, &other);
            else s.ctx.Original<SummarizeFn>(0x208290)(tree, cell, &other);
            s.Note(uint32_t(other.size()));
            break;
        }
        case 4: s.TreeCellCall(0x2099e0, &cQuadTree::RemoveSummary, cell); break;
        case 5: s.TreeCellCall(0x20a390, &cQuadTree::RefreshCaches, d.Chance(5) ? nullptr : cell); break;
        case 6: s.TreeCall(0x20a220, &cQuadTree::RefreshAllCaches); break;
        case 7: s.TreeCall(0x207ea0, &cQuadTree::ClearSummaries); break;
        case 8:
        case 9: // merge: a parent's children back to the free list
            if (cell->HasChildren()) {
                for (int32_t i = 0; i < 4; ++i) {
                    s.RecycleCells(cell->mChildren[i].Get());
                    s.SetChild(cell, i, nullptr);
                }
                cell->mFlags |= cQuadTreeCell::kCostDirty | cQuadTreeCell::kUniformDirty;
            }
            break;
        case 10:
        case 11:
        case 12: // split a leaf (from the free list when it has cells)
            if (!cell->HasChildren() && cell->mDepth < 4 && cell->mDepth + 1 < tree->mMaxDepth) Split(s, d, cell);
            break;
        case 13: {
            static const uint32_t kIds[] = {1, cQuadTree::kIid, cQuadTree::kIidQuadTree2, 0x5cd6bfe8, 0};
            void *out = nullptr;
            // Slots 0 and 2: 0x209980 and 0x2099b0 on the image's table; our side enters half the time through the
            // adapters the hooks install there.
            const uint32_t riid = kIds[d.Pick(5)];
            const bool drawn = d.Chance(2), viaAdapter = s.ours && drawn;
            const bool found = viaAdapter ? cQuadTreeAdapters::QueryInterface(tree, nullptr, riid, &out)
                                          : tree->QueryInterface(riid, &out);
            s.Note(found);
            s.Note(s.Norm(out));
            s.Note(tree->mRefCount);
            if (found) s.Note(viaAdapter ? cQuadTreeAdapters::Release(tree, nullptr) : tree->Release());
            break;
        }
        case 14:
            s.Note(tree->AddRef());
            s.Note(tree->Release());
            s.Note(tree->Summaries() == &tree->mSummaries);
            tree->SetSearchGeneration(d.rng());
            // The planner reads and clears +0x78 after the tree's edge changes (row WL-P1e); nothing in the tree does.
            if (d.Chance(2)) tree->mEdgesChanged = false;
            // A record's +0x19 set, as code outside the tree may leave it (UNKNOWN: no writer of true found yet);
            // UpdateSummary 0x20a230 writes it false again.
            if (!tree->mSummaries.empty() && d.Chance(2)) {
                auto it = tree->mSummaries.begin();
                std::advance(it, d.Pick(uint32_t(tree->mSummaries.size())));
                it->second->mUnidentified19 = true;
            }
            break;
        case 15: { // a lock taken and given back (the queue, if any, applies on the first)
            const bool twice = d.Chance(2);
            s.TreeCall(0x209280, &cQuadTree::Lock);
            if (twice) s.TreeCall(0x209280, &cQuadTree::Lock);
            s.Note(uint32_t(tree->mLockDepth));
            tree->Unlock();
            if (twice) tree->Unlock();
            break;
        }
        case 16:
            for (cQuadTreeCell *c : cells)
                if (d.Chance(3)) tree->mPortalCells.insert(c);
            EvaluateCosts(s);
            s.TreeCall(0x209310, &cQuadTree::InvalidatePortalCells);
            break;
        case 17: {
            cCellEdge square;
            uint32_t words[sizeof(cCellEdge) / 4];
            for (auto &w : words) w = d.rng();
            std::memcpy(&square, words, sizeof(words));
            if (s.ours) cell->Square(&square);
            else s.ctx.Original<SquareFn>(0x208790)(cell, &square);
            std::memcpy(words, &square, sizeof(words));
            s.log.insert(s.log.end(), std::begin(words), std::end(words));
            if (s.ours) cell->MarkCostDirty();
            else s.ctx.Original<CellFn>(0x206cc0)(cell);
            s.Note(cell->mFlags & 0x1ffffu);
            break;
        }
        case 18: { // map entries no cell lists, as the destructor, ClearSummaries and the edge code find them
            // Entries without an edge as well: the image null-checks every map edge it frees (the destructor at
            // 0x2077b7 and 0x20781d, ClearSummaries at 0x207f40, 0x208b90, 0x209c70).
            auto &map = d.Chance(2) ? tree->mEdges : tree->mQueuedEdges;
            const cEdgeKey key{d.Pick(3), d.Pick(6)};
            map.insert({key, d.Chance(4) ? nullptr : NewTreeEdge(s, d)});
            if (d.Chance(3)) tree->mCallbackCells.insert(cell);
            break;
        }
        case 19: { // two tree cells linked as graph neighbours both ways (each side's own AddNeighbor)
            cQuadTreeCell *other = cells[d.Pick(uint32_t(cells.size()))];
            if (other != cell) {
                cell->AddNeighbor(other);
                other->AddNeighbor(cell);
            }
            break;
        }
        case 20:
        case 21:
        case 22:
        case 23: { // the planner adds an edge (slot work of 0x207970)
            // 1.0005 is within kSameCost (0.001) of 1, so SegmentUniformCost takes the two as one cost; FLT_MAX can't
            // be passed whatever the edge's level.
            static const float kCosts[] = {1.0f, 0.5f, 1.5f, 2.0f, 4.0f, 1.25f, 1.0005f, FLT_MAX};
            float b[4];
            DrawEdgeBounds(d, b);
            // The key's side is passed whole; the edge keeps its low 16 bits (and the tree keys it by those once the
            // edge is in place).
            const uint32_t side = d.Chance(10) ? 0x10000u + d.Pick(2) : d.Pick(3);
            const uint32_t id = d.Pick(6);
            const float cost = kCosts[d.Pick(8)];
            const uint32_t level = d.Pick(6);
            const cCellEdgeCallback callback = d.Chance(3) ? &EdgeCallback : nullptr;
            const uint32_t data = d.Pick(5);
            const uint16_t flags = uint16_t(d.Chance(4) ? d.rng() : d.Pick(2));
            s.Note(s.AddEdge(b, cost, level, side, id, callback, data < 3 ? &s.counters[data] : nullptr, flags));
            break;
        }
        case 24:
        case 25: { // the planner removes a key (0x209c70)
            uint32_t side = d.Chance(10) ? 0x10000u : d.Pick(3), id = d.Pick(6);
            bool placed = false;
            if (d.Chance(3)) {
                // An edge over a cell's square ending exactly the removal's slack short of its right or bottom
                // border, added first: the removal passes over the cells beyond that border (the slack test's equality).
                cCellEdge square;
                if (s.ours) cell->Square(&square);
                else s.ctx.Original<SquareFn>(0x208790)(cell, &square);
                float b[4] = {square.mBounds[0], square.mBounds[1], square.mBounds[2], square.mBounds[3]};
                b[d.Chance(2) ? 2 : 3] -= 0.000625f;
                s.Note(s.AddEdge(b, 1.0f, 0, side, id, nullptr, nullptr, 0));
                placed = true;
            } else if (!tree->mEdges.empty() && d.Chance(2)) { // a placed edge's key
                auto it = tree->mEdges.begin();
                std::advance(it, d.Pick(uint32_t(tree->mEdges.size())));
                side = it->first.mSide;
                id = it->first.mId;
                placed = true;
            }
            if (placed && d.Chance(2)) {
                // Costs evaluated since, so the cells the removal visits show, and not those an edge ends exactly
                // the removal's slack short of.
                EvaluateCosts(s);
            }
            s.Note(s.RemoveEdge(side, id));
            break;
        }
        case 26: { // 0x208140, locked or not
            uint32_t side = d.Chance(10) ? 0x10000u : d.Pick(3), id = d.Pick(6);
            if (!tree->mEdges.empty() && d.Chance(2)) { // a placed edge's key (then queued removals decide)
                auto it = tree->mEdges.begin();
                std::advance(it, d.Pick(uint32_t(tree->mEdges.size())));
                side = it->first.mSide;
                id = it->first.mId;
            }
            s.Note(uint32_t(s.EdgeCount(side, id)));
            break;
        }
        case 27:
            EvaluateCosts(s);
            for (cCellEdge *edge : tree->mCallbackEdges) { // as a search's evaluation leaves them (0x206d90)
                edge->mEvaluatedCost = 2.0f;
                edge->mEvaluatedLevel = 3;
                edge->mEvaluated = true;
            }
            s.TreeCall(0x2092a0, &cQuadTree::InvalidateCallbackEdges);
            break;
        case 28: // the planner holds the lock across several operations, so edges queue (0x209280, then 0x207e90)
            if (tree->mLockDepth == 0) s.TreeCall(0x209280, &cQuadTree::Lock);
            else tree->Unlock();
            break;
        case 29: // a split by the tree's own code (0x209e30), above the last level (see the header)
            if (cell->mDepth + 1 < tree->mMaxDepth)
                s.Note(s.TreeCellBoolCall(0x209e30, &cQuadTree::Split, d.Chance(8) ? nullptr : cell));
            break;
        case 30: // a merge by the tree's own code (0x209350)
            if (cell->HasChildren() && d.Chance(2)) { // neighbours on the cell and one child (graph links, case 19)
                for (cQuadTreeCell *linked : {cell, cell->mChildren[d.Pick(4)].Get()}) {
                    cQuadTreeCell *other = cells[d.Pick(uint32_t(cells.size()))];
                    if (linked && other != linked) {
                        linked->AddNeighbor(other);
                        other->AddNeighbor(linked);
                    }
                }
            }
            if (cell->HasChildren() && d.Chance(3)) {
                // ChildrenShareEdges 0x205f50 (no hook: RemoveEdgeFromCells 0x209a40 is its only caller) asked on the
                // children given the cell's edges, as GiveEdgesToChildren 0x2054a0 leaves them, sometimes one edge
                // another (the same count); the children's own lists put back before the merge.
                std::vector<cCellEdge *> saved[4];
                for (int32_t i = 0; i < 4; ++i) {
                    saved[i] = cell->mChildren[i]->mEdges;
                    cell->mChildren[i]->mEdges = cell->mEdges;
                }
                auto &edges = cell->mChildren[d.Pick(4)]->mEdges;
                if (!edges.empty() && !s.cellEdges.empty() && d.Chance(2))
                    edges[d.Pick(uint32_t(edges.size()))] = s.cellEdges[d.Pick(uint32_t(s.cellEdges.size()))].get();
                s.Note(s.ours ? cell->ChildrenShareEdges() : s.ctx.Original<CellBoolFn>(0x205f50)(cell));
                for (int32_t i = 0; i < 4; ++i) cell->mChildren[i]->mEdges = saved[i];
            } else if (!cell->HasChildren() && d.Chance(3)) { // and on a leaf: nothing to share, so true
                s.Note(s.ours ? cell->ChildrenShareEdges() : s.ctx.Original<CellBoolFn>(0x205f50)(cell));
            }
            s.Note(s.TreeCellBoolCall(0x209350, &cQuadTree::Merge, d.Chance(8) ? nullptr : cell));
            break;
        case 31: { // the cell at a point (0x2085f0): inside the tree's bounds, on them, or outside
            const float extent = tree->mRoot->mSize;
            for (int k = 0; k < 4; ++k) {
                float x = QueryCoord(d, extent), y = QueryCoord(d, extent);
                if (d.Chance(6)) x = tree->mBounds[d.Pick(2)];
                if (d.Chance(6)) y = tree->mBounds[2 + d.Pick(2)];
                s.Note(s.Norm(s.CellAt(x, y)));
            }
            // NaN on either axis (the other at the bounds' centre) finds no cell; no draws, so the stream stays put.
            const float nan = std::numeric_limits<float>::quiet_NaN();
            const float midX = (tree->mBounds[0] + tree->mBounds[1]) * 0.5f;
            const float midY = (tree->mBounds[2] + tree->mBounds[3]) * 0.5f;
            s.Note(s.Norm(s.CellAt(nan, midY)));
            s.Note(s.Norm(s.CellAt(midX, nan)));
            break;
        }
        case 32: { // a marker node linked to the cells at and around it (0x207fc0): a new node, one linked before, none
            const float extent = tree->mRoot->mSize;
            cAStarGraphNode *node = nullptr;
            if (!s.nodes.empty() && d.Chance(3)) {
                node = s.nodes[d.Pick(uint32_t(s.nodes.size()))].get();
            } else if (!d.Chance(8)) {
                float x = QueryCoord(d, extent) + tree->mBounds[0], y = QueryCoord(d, extent) + tree->mBounds[2];
                if (d.Chance(3)) {
                    // Just off a cell's corner (CellAt descends by the cells' own squares), inside LinkNode's reach
                    // (1/16) of it on both axes, to one of the four sides: each diagonal probe then falls in a cell of
                    // its own.
                    const cQuadTreeCell *corner = cells[d.Pick(uint32_t(cells.size()))];
                    x = float(corner->mColumn) * corner->mSize + (d.Chance(2) ? 0.03f : -0.03f);
                    y = float(corner->mRow) * corner->mSize + (d.Chance(2) ? 0.03f : -0.03f);
                }
                s.nodes.push_back(std::make_unique<cAStarGraphNode>(x, y, 0));
                node = s.nodes.back().get();
                node->AddRef(); // the script's own reference
            }
            s.Note(s.LinkNode(node));
            break;
        }
        case 33: { // the cost of a walk (0x208440)
            cSearchParams params;
            cSearchParams *p = QueryParams(d, params);
            float seg[4];
            if (d.Chance(3)) GrazeSegment(d, cell, seg);
            else QuerySegment(d, tree->mRoot->mSize, seg);
            s.Note(Bits(s.PathCost(p, seg)));
            if (p) s.Note(p->mLevelLimit);
            break;
        }
        case 34:
        case 35: { // whether a walk is blocked (0x208cc0), and whether it costs the same throughout (0x208ec0)
            static const float kMargins[] = {0.0f, 0.001f, 0.01f, 0.25f, 0.5f, -0.01f};
            cSearchParams params;
            cSearchParams *p = QueryParams(d, params);
            float seg[4];
            QuerySegment(d, tree->mRoot->mSize, seg);
            if (kind == 35 && d.Chance(3)) {
                // A walk across the middle of a cell's square, its halves given level-setting edges of the open levels
                // (0, 1): cost 1 on the left; on the right within the same-cost slack of it, over it, or no way
                // through.
                static const float kRightCosts[] = {1.0f, 1.0005f, 1.25f, FLT_MAX};
                cCellEdge square;
                if (s.ours) cell->Square(&square);
                else s.ctx.Original<SquareFn>(0x208790)(cell, &square);
                const float midX = (square.mBounds[0] + square.mBounds[2]) * 0.5f;
                const float left[4] = {square.mBounds[0], square.mBounds[1], midX, square.mBounds[3]};
                const float right[4] = {midX, square.mBounds[1], square.mBounds[2], square.mBounds[3]};
                s.Note(s.AddEdge(left, 1.0f, d.Pick(2), 0, 6, nullptr, nullptr, cCellEdge::kSetsLevel));
                s.Note(s.AddEdge(right, kRightCosts[d.Pick(4)], d.Pick(2), 0, 7, nullptr, nullptr,
                                 cCellEdge::kSetsLevel));
                const float quarter = (square.mBounds[2] - square.mBounds[0]) * 0.25f;
                seg[0] = square.mBounds[0] + quarter;
                seg[2] = square.mBounds[2] - quarter;
                seg[1] = seg[3] = (square.mBounds[1] + square.mBounds[3]) * 0.5f;
            }
            const float margin = kMargins[d.Pick(6)];
            if (kind == 34) {
                s.Note(s.SegmentBlocked(p, seg, margin));
            } else {
                float cost = -3.0f;
                s.Note(s.SegmentUniformCost(p, seg, margin, d.Chance(5) ? nullptr : &cost));
                s.Note(Bits(cost));
            }
            if (p) s.Note(p->mLevelLimit);
            break;
        }
        case 36: { // a point pushed out of the blocking leaves around it (0x209560)
            static const float kRadii[] = {0.0f, 0.01f, 0.25f, 0.5f, 1.0f, 3.0f};
            const float extent = tree->mRoot->mSize;
            if (d.Chance(4)) {
                // A down push from a leaf the walk meets later that is smaller than one from a leaf it met first (a
                // down push is the radius less how far the point is below the leaf's bottom): blocking edges over the
                // root's top-left quarter and over the top-left eighth of its top-right quarter, which end higher;
                // the point just below the root's centre, between the two, reaches both. (The root, split twice, and
                // mostly clear of the drawn edges, which lie near the origin.)
                const cQuadTreeCell *root = tree->mRoot.Get();
                const float size = root->mSize;
                const float x0 = float(root->mColumn) * size, y0 = float(root->mRow) * size;
                const float quarter[4] = {x0, y0, x0 + size * 0.5f, y0 + size * 0.5f};
                const float eighth[4] = {x0 + size * 0.5f, y0, x0 + size * 0.75f, y0 + size * 0.25f};
                s.Note(s.AddEdge(quarter, 1.0f, 2 + d.Pick(3), 1, 8, nullptr, nullptr, d.Pick(2)));
                s.Note(s.AddEdge(eighth, 1.0f, 2 + d.Pick(3), 1, 9, nullptr, nullptr, d.Pick(2)));
                float outX = -7.0f, outY = -7.0f;
                s.Note(s.PushOut(nullptr, x0 + size * 0.5f, y0 + size * 0.6f, &outX, &outY, size * 0.5f));
                s.log.insert(s.log.end(), {Bits(outX), Bits(outY)});
            }
            for (int k = 0; k < 3; ++k) { // anywhere, or about one of the cells, where its blocking neighbours push too
                cSearchParams params;
                cSearchParams *p = QueryParams(d, params);
                float x, y;
                if (d.Chance(3)) {
                    x = QueryCoord(d, extent);
                    y = QueryCoord(d, extent);
                } else {
                    NearCell(d, cells[d.Pick(uint32_t(cells.size()))], &x, &y);
                }
                float outX = -7.0f, outY = -7.0f;
                s.Note(s.PushOut(p, x, y, &outX, &outY, kRadii[d.Pick(6)]));
                s.log.insert(s.log.end(), {Bits(outX), Bits(outY)});
                if (p) s.Note(p->mLevelLimit);
            }
            break;
        }
        case 37:
        case 38:
        case 39: { // the cells' graph links rebuilt where they changed (0x20a400)
            cQuadTreeCell *root = tree->mRoot.Get();
            if (kind == 39 && root->HasChildren()) {
                // A cell that turns uniform with its children kept (its quarters alike, a grandchild's edges keeping
                // them split): after a pass that linked it split, it answers uniform and a child or grandchild gains
                // a link, so the next pass drops the whole subtree's links (0x205fe0) and leaves its flags alone.
                s.TreeCall(0x20a400, &cQuadTree::LinkAllCells);
                if (!(root->mFlags & cQuadTreeCell::kLinkedUniform)) {
                    root->mFlags = (root->mFlags | cQuadTreeCell::kUniform) & ~cQuadTreeCell::kUniformDirty;
                    cQuadTreeCell *linked = root->mChildren[d.Pick(4)].Get();
                    if (linked->HasChildren() && !d.Chance(4)) linked = linked->mChildren[d.Pick(4)].Get();
                    cQuadTreeCell *other = cells[d.Pick(uint32_t(cells.size()))];
                    if (other != linked) {
                        linked->AddNeighbor(other);
                        other->AddNeighbor(linked);
                    }
                }
            }
            s.TreeCall(0x20a400, &cQuadTree::LinkAllCells);
            break;
        }
        default: { // the factory alone: a cell made and released (back to the pool, or the free list's emptied)
            cQuadTreeCell *made = nullptr;
            s.MakeCell(int32_t(d.Pick(5)), int32_t(d.Pick(8)), int32_t(d.Pick(8)), float(1 + d.Pick(8)), &made);
            s.Note(s.Norm(made));
            DumpCell(s, made, s.log);
            s.Note(made->Release());
            break;
        }
        }
        Dump(s, out);
    }

    // The marker nodes go first, as the planner's do (each unlinks itself from its cells both ways).
    s.nodes.clear();
    Dump(s, out);

    // Released to the end (0x2099b0, then the destructor 0x207730): summaries, edges, cells, containers freed.
    // Room for every free (the first ones held are sorted, so a cut would show the order of a big tree's frees).
    std::vector<size_t> sizes(1 << 16);
    bool overflowed = false;
    {
        difftest::FreeRecorder rec;
        while (tree->mRefCount > 1) tree->Release();
        s.Note(tree->Release());
        sizes.resize(rec.SortedSizes(sizes.data(), sizes.size()));
        overflowed = rec.Overflowed();
    }
    out.insert(out.end(), {uint32_t(overflowed), uint32_t(sizes.size())});
    for (size_t size : sizes) out.push_back(uint32_t(size));
    for (const Counter &counter : s.counters) out.insert(out.end(), {counter.count, counter.releases});
    out.insert(out.end(), s.log.begin(), s.log.end());
}

} // namespace

// Scripts over one tree a side: the constructor on drawn bytes, every slot, the factory (new and reused cells), the
// merges that recycle cells, the summaries in both modes, the caches, the lock, the portal cells, the cell's square,
// and Release to the destructor (its frees and the pool's state).
DIFF_TEST(PathPlanner_QuadTreeScript, 0x2074d0)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    PoolScope pool;
    std::mt19937 rng(0x0ad7ee);
    for (int c = 0; c < 300; ++c) {
        const uint32_t seed = rng();
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            pool.Reset();
            Side s(side == 1, ctx);
            RunScript(s, seed, out[side]);
            const auto state = pool.State();
            out[side].insert(out[side].end(), state.begin(), state.end());
        }
        Compare(ctx, "quad tree script", c, out[0], out[1]);
    }
}
