#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/CountedRef.h"
#include "world/PathPlannerQuadTree.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

// The path planner's quad tree (lane 261212j, row WL-P1c): nPathPlanner::cQuadTree, which owns the lot's cells and the
// edges laid over them, recycles cells it drops, and keeps a summary of the cells for the planner. RVAs are 1.18.0.187.
//
// Built by the planner (slots 6 and 7, 0x2036f0 and 0x203ac0) with operator new and released through its interface.
// The edges (lane 261212v, row WL-P1d) live in PathPlannerTreeEdges.cpp. An edge covers a rectangle; the tree splits
// a leaf an edge only partly covers (down to its last level), merges four children left listing the same edges, and
// while locked queues the changes for the next Lock.

namespace nPathPlanner {

class cPathPlanner; // the planner itself (row WL-P1e)

// What the planner reads about one cell (0x1c bytes, operator new): its square, cost and level when last summarised.
struct cCellSummary {
    float mBounds[4] = {};          // +0x00: left, top, right, bottom
    float mCostScale = 0.0f;        // +0x10
    uint32_t mLevel = 0;            // +0x14
    bool mHasCallbackEdge = false;  // +0x18
    // +0x19, unused: written false (0x208290, 0x20a230), never read.
    bool mUnidentified19 = false;
};
static_assert(offsetof(cCellSummary, mCostScale) == 0x10 && offsetof(cCellSummary, mLevel) == 0x14 &&
                  offsetof(cCellSummary, mHasCallbackEdge) == 0x18 && sizeof(cCellSummary) == 0x1c,
              "cCellSummary layout");

// How the planner names an edge: its side (cCellEdge::mSide, passed whole) and the id it gave it. Several edges may
// share a key; removing a key removes them all.
struct cEdgeKey {
    uint32_t mSide = 0;
    uint32_t mId = 0;

    bool operator<(const cEdgeKey &other) const
    {
        return mSide < other.mSide || (mSide == other.mSide && mId < other.mId);
    }
};
static_assert(sizeof(cEdgeKey) == 8, "cEdgeKey layout");

// Edges by key; the tree owns each edge (its data's reference with it). An entry of the removal queue holds no edge.
using cTreeEdges = std::multimap<cEdgeKey, cCellEdge *>;
using cCellSummaries = std::map<cQuadTreeCell *, cCellSummary *>;

class cIQuadTree : public cIGZUnknown {
public:
    virtual cCellSummaries *Summaries() = 0;                          // 3
    virtual void SetSummaryMode(bool summarize, bool leavesOnly) = 0; // 4
    // 5: the generation the planner's next search will stamp (cPathPlanner 0x2038d0). The body (0x209e20, folded with
    // other classes' setters) stores it at +0x68, and none of the tree's own functions reads it back.
    virtual void SetSearchGeneration(uint32_t generation) = 0;
};

// cQuadTree (0x84 bytes, table 0xda767c). Counted; Release destroys it at a count of one or less (the destructor is
// not virtual). AddRef (0x207d70), Summaries (0x208280) and SetSearchGeneration (0x209e20) are bodies other classes
// share, reached only through the table.
class cQuadTree : public cIQuadTree {
public:
    static constexpr uint32_t kSize = 0x84;
    static constexpr uint32_t kIid = 0x5cd6bfe7;
    // A second id QueryInterface (0x209980) answers with this object. cPathPlanner answers it too (0x203420), and
    // nothing in the image asks for it.
    static constexpr uint32_t kIidQuadTree2 = 0xbcd6bfec;

    cQuadTree();  // 0x2074d0
    ~cQuadTree(); // 0x207730 (Release only); needs a root, as the image's does

    bool QueryInterface(uint32_t riid, void **ppv) override;            // 0, 0x209980
    uint32_t AddRef() override { return ++mRefCount; }                  // 1 (0x207d70, shared)
    uint32_t Release() override;                                        // 2, 0x2099b0
    cCellSummaries *Summaries() override { return &mSummaries; }        // 3 (0x208280, shared)
    void SetSummaryMode(bool summarize, bool leavesOnly) override;      // 4, 0x209de0
    void SetSearchGeneration(uint32_t generation) override { mSearchGeneration = generation; } // 5 (0x209e20, shared)

    // 0x207d80 (ret 0x14): a cell from the free list (re-initialised) or a new one, counted for the caller in *out.
    void MakeCell(int32_t depth, int32_t column, int32_t row, float size, cQuadTreeCell **out);
    // 0x2081c0 (ret 4): unlinks `cell` and its subtree and puts every cell on the free list (children first).
    void RecycleCells(cQuadTreeCell *cell);
    // 0x207ea0: drops every summary and every queued edge.
    void ClearSummaries();
    // 0x208290 (ret 8): summarises `cell`'s subtree into mSummaries, a uniform cell (unless leaves only) or a leaf
    // in one record. The second argument is forwarded verbatim to the recursive calls and never read: the records
    // always go to mSummaries.
    void Summarize(cQuadTreeCell *cell, cCellSummaries *forwarded);
    void SummarizeCell(cQuadTreeCell *cell) { Summarize(cell, &mSummaries); } // 0x207960 (ret 4)
    void RemoveSummary(cQuadTreeCell *cell);                                  // 0x2099e0 (ret 4)
    // 0x20a390 (ret 4): brings the cached flags of `cell`'s subtree up to date (and a uniform cell's cost).
    void RefreshCaches(cQuadTreeCell *cell);
    void RefreshAllCaches() { RefreshCaches(mRoot.Get()); } // 0x20a220
    // 0x209280: the queued edges apply first when the tree is not already locked.
    void Lock();
    void Unlock() { --mLockDepth; } // 0x207e90 (8 bytes, in_effect "callers")
    // 0x209310: every cell beside a portal recomputes its cost when next asked.
    void InvalidatePortalCells();
    // 0x2092a0: every callback edge asks its callback again, and every cell holding one recomputes its cost.
    void InvalidateCallbackEdges();

    // 0x208830 (ret 0x20; the planner's slots 6 and 7): covers the rectangle at (x, y), width by height, with a root
    // square of cellSize times a power of two, deep enough that the last level's cells are cellSize across. Any old
    // root is dropped as it is (its cells not recycled).
    void Init(cPathPlanner *planner, float x, float y, float width, float height, float cellSize, float unidentified,
              int32_t level);

    // Edges (PathPlannerTreeEdges.cpp). The planner adds and removes them by key; while the tree is locked the change
    // is queued, and the next unlocked Lock or RemoveEdge applies the queue (ApplyQueuedEdges below).
    // 0x207970 (ret 0x2c): a new edge over `bounds` (left, top, right, bottom); false only without a root, or (not
    // locked) when the edge covers no cell. `data` is counted by the edge.
    bool AddEdge(float left, float top, float right, float bottom, float cost, uint32_t level, uint32_t side,
                 uint32_t id, cCellEdgeCallback callback, cIGZUnknown *data, uint16_t flags);
    // 0x209c70 (ret 8): drops every edge under the key. Locked, the edges queued under it go at once and the key is
    // queued for removal; the answer is whether there was anything to drop.
    bool RemoveEdge(uint32_t side, uint32_t id);
    // 0x208140 (ret 8): the placed edges under the key (none if the key is queued for removal) plus its queued edges.
    int32_t EdgeCount(uint32_t side, uint32_t id);
    // 0x209910: each queued edge's key loses its placed edges, the queued removals are dropped unapplied, then the
    // queued edges are placed in key order (see the ORIGINAL-BUG at its definition).
    void ApplyQueuedEdges();

    // Queries and links (PathPlannerTreeQueries.cpp). The segment and point queries walk the cells under the root
    // (never the root itself) that the segment or point reaches, the tree locked meanwhile; "blocking" is a leaf the
    // search's level rules leave at level 2 or more.
    // 0x2085f0 (ret 8): the leaf (or uniform cell) holding (x, y); none outside mBounds or without a root.
    cQuadTreeCell *CellAt(float x, float y);
    // 0x207fc0 (ret 4): links `node` both ways with the cells at its position and at the four points 1/16 away on
    // the diagonals, each link added only if missing. Whether any link was added.
    bool LinkNode(cAStarGraphNode *node);
    // 0x208440 (ret 0x14): the cost of the straight walk from (fromX, fromY) to (toX, toY), each leaf (or uniform cell)
    // it crosses adding its cost scale times the length inside it; FLT_MAX if one cannot be passed. A walk reaching
    // below mMaxDepth levels stops counting there.
    float PathCost(cSearchParams *params, float fromX, float fromY, float toX, float toY);
    // 0x208cc0 (ret 0x18): whether a blocking leaf lies within `margin` of the segment (or the walk goes too deep).
    bool SegmentBlocked(cSearchParams *params, float fromX, float fromY, float toX, float toY, float margin);
    // 0x208ec0 (ret 0x1c): whether every leaf within `margin` of the segment costs the same (within 0.001) and none is
    // blocking or impassable; if so, and `cost` is given, that cost (FLT_MAX when no leaf was reached).
    bool SegmentUniformCost(cSearchParams *params, float fromX, float fromY, float toX, float toY, float margin,
                            float *cost);
    // 0x209560 (ret 0x18): moves (x, y) out of every blocking leaf whose square, grown by `radius`, holds it, each
    // pushing it across its nearest side; the point (moved or not) goes to (outX, outY). Whether any leaf pushed (or
    // the walk went too deep).
    bool PushOut(cSearchParams *params, float x, float y, float *outX, float *outY, float radius);
    // 0x20a400: brings every cell's links to its neighbours up to date (LinkCells from the root).
    void LinkAllCells();
    // 0x20a420 (ret 8): the links of `cell`'s subtree, where its neighbours are {right, below, left, above} (each the
    // cell of that size or the larger leaf beside it). Only cells marked kLinksDirty are relinked: a cell with children
    // passes its neighbours' facing children down; a leaf (or uniform cell) links to every leaf along its four sides.
    void LinkCells(cQuadTreeCell *const neighbours[4], cQuadTreeCell *cell);
    // 0x2091d0 (cdecl): links `node` both ways with every leaf (or uniform cell) of `cell`'s subtree on its side made
    // of children nearChild and farChild, each link added only if missing.
    static void LinkAlongSide(cAStarGraphNode *node, cQuadTreeCell *cell, int32_t nearChild, int32_t farChild);

    fx::CountedRef<cQuadTreeCell> mRoot;               // +0x04
    std::set<cQuadTreeCell *> mCallbackCells;           // +0x08: cells with an edge whose callback answers its cost
    std::set<cQuadTreeCell *> mPortalCells;             // +0x10: cells beside a portal (a side-1 edge)
    std::set<cCellEdge *> mCallbackEdges;               // +0x18: the edges in place that have a callback
    // +0x20: the rectangle Init covers, as minimum x, maximum x, minimum y, maximum y (unset, -1, until then).
    float mBounds[4] = {-1.0f, -1.0f, -1.0f, -1.0f};
    float mCellSize = -1.0f;                            // +0x30: the width of a cell at the last level
    // +0x34: the number of levels (the root's depth is 0; nothing splits a cell at mMaxDepth - 1). Zeroed here; the
    // image's constructor leaves it until Init.
    int32_t mMaxDepth = 0;
    // +0x38: Init's seventh argument (0x208830 stores it); nothing reads it back.
    float mUnidentified38 = -1.0f;
    cTreeEdges mEdges;                                  // +0x3c: the edges in place
    int32_t mLevel = 0;                                 // +0x44: the level the tree's cells are made with
    int32_t mLockDepth = 0;                             // +0x48
    cTreeEdges mQueuedEdges;                            // +0x4c: edges added while locked, in order
    cTreeEdges mQueuedRemovals;                         // +0x54: keys removed while locked (no edge in an entry)
    bool mSummarize = false;                            // +0x5c: keep mSummaries up to date
    bool mLeavesOnly = true;                            // +0x5d: summarise leaves, never a uniform parent whole
    cCellSummaries mSummaries;                          // +0x60
    // +0x68: set by slot 5; never read in the tree, its queries and links included.
    uint32_t mSearchGeneration = 0;
    std::vector<fx::CountedRef<cQuadTreeCell>> mFreeCells; // +0x6c
    // +0x78: set by Init and whenever an edge goes in or comes out of the cells; nothing in the tree reads or clears
    // it (for the planner, row WL-P1e).
    bool mEdgesChanged = true;
    // +0x7c, unused: released by the destructor, but nothing ever sets or reads it.
    fx::CountedRef<cIGZUnknown> mUnidentified7c;
    uint32_t mRefCount = 0;                             // +0x80

    // The edge machinery behind AddEdge and RemoveEdge, called only from inside the tree (PathPlannerTreeEdges.cpp).
    // An edge the tree drops: its data's reference released, then the edge freed (inlined wherever edges go).
    static void DeleteEdge(cCellEdge *edge);
    // 0x208a50 (ret 4): lays `edge` over the cells and keeps it, or frees it when it covers no cell.
    bool AddEdgeNow(cCellEdge *edge);
    // 0x208b90 (ret 8): takes every edge under the key out of the cells and frees it.
    bool RemoveEdgesNow(const cEdgeKey &key);
    // 0x207aa0 (ret 8): lists `edge` in each leaf of `cell`'s subtree it overlaps, splitting leaves it only partly
    // covers. Whether any cell took it.
    bool InsertEdge(cCellEdge *edge, cQuadTreeCell *cell);
    // 0x209a40 (ret 8): unlists `edge` from `cell`'s subtree, merging children left alike.
    bool RemoveEdgeFromCells(cCellEdge *edge, cQuadTreeCell *cell);
    bool Split(cQuadTreeCell *cell);          // 0x209e30 (ret 4): a leaf gets four children sharing its edges
    bool Merge(cQuadTreeCell *cell);          // 0x209350 (ret 4): the four children recycled, `cell` a leaf again
    void UpdateSummary(cQuadTreeCell *cell);  // 0x20a230 (ret 4): `cell`'s record made or brought up to date
};
static_assert(offsetof(cQuadTree, mRoot) == 0x04 && offsetof(cQuadTree, mCallbackCells) == 0x08 &&
                  offsetof(cQuadTree, mPortalCells) == 0x10 && offsetof(cQuadTree, mCallbackEdges) == 0x18 &&
                  offsetof(cQuadTree, mBounds) == 0x20 && offsetof(cQuadTree, mCellSize) == 0x30 &&
                  offsetof(cQuadTree, mMaxDepth) == 0x34 && offsetof(cQuadTree, mUnidentified38) == 0x38 &&
                  offsetof(cQuadTree, mEdges) == 0x3c && offsetof(cQuadTree, mLevel) == 0x44 &&
                  offsetof(cQuadTree, mLockDepth) == 0x48 && offsetof(cQuadTree, mQueuedEdges) == 0x4c &&
                  offsetof(cQuadTree, mQueuedRemovals) == 0x54 && offsetof(cQuadTree, mSummarize) == 0x5c &&
                  offsetof(cQuadTree, mLeavesOnly) == 0x5d && offsetof(cQuadTree, mSummaries) == 0x60 &&
                  offsetof(cQuadTree, mSearchGeneration) == 0x68 && offsetof(cQuadTree, mFreeCells) == 0x6c &&
                  offsetof(cQuadTree, mEdgesChanged) == 0x78 && offsetof(cQuadTree, mUnidentified7c) == 0x7c &&
                  offsetof(cQuadTree, mRefCount) == 0x80 && sizeof(cQuadTree) == cQuadTree::kSize,
              "cQuadTree layout");

// The hook entries for the table slots the image reaches by RVA: `this` in ecx as the image passes it, calling our
// bodies directly (a virtual member pointer would dispatch back through the game object's table).
struct cQuadTreeAdapters {
    static bool __fastcall QueryInterface(cQuadTree *self, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall Release(cQuadTree *self, void *);
    static void __fastcall SetSummaryMode(cQuadTree *self, void *, bool summarize, bool leavesOnly);
};

} // namespace nPathPlanner

extern "C" const uint8_t PP_cQuadTree_Constructor; // 0x2074d0, the constructor's hook entry
extern "C" const uint8_t PP_cQuadTree_Destructor;  // 0x207730, the destructor's hook entry
