#pragma once
#include "game/owned.h"
#include "rz/RZFastFixedAllocators.h"
#include "ts/CountedRef.h"
#include "world/PathPlannerAStar.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The path planner's quad tree cells (lane 261211u, row WL-P1b): nPathPlanner::cQuadTreeCell, the graph node for one
// square of the lot at one depth of the tree. RVAs are 1.18.0.187.
//
// A cell covers the square [mColumn, mColumn + 1) x [mRow, mRow + 1) in units of mSize. It is a leaf, or it has four
// children. A leaf's edges (owned by the quad tree) carry what lies across the cell: a cost per unit of distance and a
// level, either fixed or asked of a callback, and optionally a portal. The cell caches what it derives from its edges
// and children in mFlags and recomputes lazily, when the matching dirty bit is set.

TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x74>, 10cc1e8); // the cells' pool (operator new / delete)

namespace nPathPlanner {

class cPathObstacleInfo;

// Asked for an edge's level and cost while the search runs (cdecl, called by 0x206d90 with the searching object's id).
using cCellEdgeCallback = void (*)(uint32_t *level, float *cost, cIGZUnknown *data, const int16_t *searcherId);

// One thing a leaf cell lies under (0x38 bytes; the quad tree builds and frees them, the cell keeps raw pointers).
struct cCellEdge {
    float mBounds[4] = {};              // +0x00: left, top, right, bottom (the quad tree's; see cQuadTreeCell::Square)
    // +0x10, unused: zeroed by the quad tree's AddEdge (0x207970) and by Square, never read.
    uint32_t mUnidentified10 = 0;
    float mCost = 1.0f;                 // +0x14: the cost of a unit of distance
    uint32_t mLevel = 0;                // +0x18
    uint16_t mSide = 0;                 // +0x1c: 0 marks the cell's portal edge, 1 a portal the cell lies beside
    uint16_t mFlags = 0;                // +0x1e: kSetsLevel (AddEdge stores the planner's word whole)
    uint32_t mId = 0;                   // +0x20: the planner's id for the edge; with mSide, the quad tree's key
    cCellEdgeCallback mCallback = nullptr; // +0x24: asked for mLevel and mCost once a search (0x206d90)
    cIGZUnknown *mData = nullptr;       // +0x28: the callback's argument (counted); a cPortal on portal edges
    // +0x2c: mEvaluatedCost and mEvaluatedLevel hold the callback's answer (the two are left unset until it does).
    bool mEvaluated = false;
    float mEvaluatedCost = 0.0f;        // +0x30
    uint32_t mEvaluatedLevel = 0;       // +0x34

    static constexpr uint16_t kSetsLevel = 0x01; // the edges' levels give the cell its level (0x206d90)

    // A callback edge asks its callback once a search (inlined in 0x206d90 and 0x206160): the answer starts from the
    // edge's own level and cost, and the callback is asked only when the search is an object's.
    void Evaluate(const cSearchParams *params)
    {
        if (mEvaluated) return;
        uint32_t level = mLevel;
        float cost = mCost;
        if (params && params->mObjectId) mCallback(&level, &cost, mData, params->mObjectId);
        mEvaluatedLevel = level;
        mEvaluatedCost = cost;
        mEvaluated = true;
    }
};
static_assert(offsetof(cCellEdge, mCost) == 0x14 && offsetof(cCellEdge, mSide) == 0x1c &&
                  offsetof(cCellEdge, mFlags) == 0x1e && offsetof(cCellEdge, mId) == 0x20 &&
                  offsetof(cCellEdge, mCallback) == 0x24 &&
                  offsetof(cCellEdge, mData) == 0x28 && offsetof(cCellEdge, mEvaluated) == 0x2c &&
                  offsetof(cCellEdge, mEvaluatedLevel) == 0x34 && sizeof(cCellEdge) == 0x38,
              "cCellEdge layout");

// cQuadTreeCell (0x74 bytes, table 0xda7600, from the 0x74 pool). Built by the quad tree's cell factory 0x207d80.
class cQuadTreeCell : public cAStarGraphNode {
public:
    static constexpr uint32_t kSize = 0x74;
    static constexpr uint32_t kPool = 0x10cc1e8; // cRZFastFixedAllocator2<0x74>

    // mFlags: cached answers and their dirty bits (each answer is recomputed when its dirty bit is set).
    static constexpr uint32_t kCallbackEdgesDirty = 0x001; // 0x206480
    static constexpr uint32_t kHasCallbackEdge = 0x002;
    static constexpr uint32_t kSide1EdgesDirty = 0x004;    // 0x2063e0
    static constexpr uint32_t kHasSide1Edge = 0x008;
    static constexpr uint32_t kHasSide0Edge = 0x010;
    static constexpr uint32_t kSide0EdgesDirty = 0x020;    // 0x206430
    static constexpr uint32_t kCostDirty = 0x040;          // 0x206d90
    static constexpr uint32_t kLinksDirty = 0x080;         // the neighbour links need rebuilding (0x20a420)
    static constexpr uint32_t kUniform = 0x100;
    static constexpr uint32_t kUniformDirty = 0x200;       // 0x2064d0
    static constexpr uint32_t kLinkedUniform = 0x400;      // Uniform() as the last link pass saw it (0x20a420)
    static constexpr uint32_t kLevelRuled = 0x800;         // the search's level rules apply (0x206250)
    static constexpr uint32_t kShapeChanged = kUniformDirty | kLinksDirty; // set wherever the tree's shape changes
    static constexpr uint32_t kEdgesDirty = kCallbackEdgesDirty | kSide1EdgesDirty | kSide0EdgesDirty;
    static constexpr uint32_t kLevelMask = 0x1f000;        // the cell's level, 5 bits
    static constexpr uint32_t kLevelShift = 12;

    // 0x205200 (ret 0x14): Init on an empty cell at the origin.
    cQuadTreeCell(int32_t depth, int32_t column, int32_t row, int32_t level, float size);
    ~cQuadTreeCell() override; // 0x205300; deleting 0x205460

    static void *operator new(size_t size);   // 0x2053b0 (the pool's Alloc inline)
    static void operator delete(void *block); // 0x2053e0 (the pool's Free inline); `::delete` frees to the heap
    static rz::cRZFastFixedAllocator2<kSize> &Pool() { return ts2_rva_10cc1e8; }

    // 15, 0x205a40: a step into the cell from a neighbouring cell lands just inside the shared border, where the line
    // from the neighbour's centre to the goal crosses it; from a marker node, at the node clamped into the cell.
    float StepCost(cSearchParams *params, cAStarGraphNode *from, const float *goal, float fromX, float fromY,
                   float *outX, float *outY, cPortal **crossed, uint16_t *side, bool fixed) override;
    float CostScale(cSearchParams *params) override;      // 16, 0x206250
    cQuadTreeCell *TargetCell() override { return this; } // 17 (0x1413e0, shared)
    cQuadTreeCell *Cell() override { return this; }       // 18 (0x1413e0, shared)
    void ResetSearch() override;                          // 19, 0x206d20

    // 0x206760 (ret 0x14): (re)places the cell: no parent, no children, no edges, its cost unknown.
    void Init(int32_t depth, int32_t column, int32_t row, int32_t level, float size);
    // 0x208790: an edge-shaped record of the cell's square, every other field cleared.
    void Square(cCellEdge *square) const;
    void MarkCostDirty() { mFlags |= kCostDirty; } // 0x206cc0
    // 0x206d30: adopts `cell` as child `index` (its parent set; the old child's cleared).
    void SetChild(int32_t index, cQuadTreeCell *cell);
    bool HasChildren() const { return mChildren[0].Get() || mChildren[1].Get() || mChildren[2].Get() || mChildren[3].Get(); }

    // The quad tree's edge bookkeeping (the tree owns the edges; a cell lists the ones lying over it).
    // 0x2054f0 (ret 4): lists `edge` and records what it brings (a callback, a portal, a portal beside). Always true.
    bool AddEdge(cCellEdge *edge);
    // 0x206cd0 (ret 4): unlists `edge`, if listed; the cached edge answers are then worked out again.
    bool RemoveEdge(cCellEdge *edge);
    // 0x206040 (ret 8, the iterator returned through a hidden pointer)
    std::vector<cCellEdge *>::iterator FindEdge(cCellEdge *edge);
    // 0x2054a0: a cell just split hands each of its edges to all four children (it keeps its own list).
    void GiveEdgesToChildren();
    // 0x205f50: whether every child lists exactly this cell's edges, in order (true for a leaf), so the children
    // could merge back into it.
    bool ChildrenShareEdges() const;

    // 0x205570: the cost of the straight walk between two points in the cell, crossing its portal if it has one.
    float PathCost(cSearchParams *params, float fromX, float fromY, float toX, float toY, cPortal **crossed,
                   uint16_t *side);
    // 0x205730: the cost of the straight walk from (fromX, fromY) in this cell to (toX, toY) in `other`, each cell's
    // share weighted by how much of the walk lies outside `other`.
    float PathCostVia(cSearchParams *params, float fromX, float fromY, float toX, float toY, cQuadTreeCell *other,
                      cPortal **crossed, uint16_t *side);

    void Recompute(cSearchParams *params); // 0x206d90 (ret 4): mCostScale and the level from the edges or children
    bool Uniform();                         // 0x2064d0: whether the four children could be one leaf
    float FirstLeafCostScale();             // 0x2063b0
    bool HasCallbackEdge();                 // 0x206480
    bool HasSide1Edge();                    // 0x2063e0
    bool HasSide0Edge();                    // 0x206430
    // 0x206160 (ret 8; called by the planner's obstacle builder 0x1fde50): down the first children while the cell is
    // uniform, then, unless the cell holds a portal, each edge whose level (a callback edge's evaluated one) is above
    // 1 is reported to `info` by its key.
    void ReportObstacles(cSearchParams *params, cPathObstacleInfo *info);
    // 0x206070 (ret 8): the leaf's portal (counted) and the edge holding it, when its first side-0 edge holds one.
    bool FindPortalEdge(cPortal **portal, cCellEdge **edge);
    // 0x206b80 (ret 0x20; called by the planner): CrossPortal for the portal on the cell's first side-0 edge, the
    // children not looked at.
    bool CrossesPortal(cSearchParams *params, float fromX, float fromY, float toX, float toY, float *cost,
                       cPortal **crossed, uint16_t *side);
    // 0x206a90 (ret 0x28; reads nothing of the cell): whether the walk from (fromX, fromY) to (toX, toY) crosses
    // `portal`; if so its cost, the portal (counted) and the side it is crossed from.
    bool CrossPortal(cSearchParams *params, cCellEdge *edge, cPortal *portal, float fromX, float fromY, float toX,
                     float toY, float *cost, cPortal **crossed, uint16_t *side);
    // Recompute if dirty, then the search's level rules (inlined in 0x206250, 0x206d90, 0x2064d0 and 0x208290).
    void ApplyLevelRules(cSearchParams *params);
    uint32_t LevelBits() const { return mFlags & kLevelMask; }

    // For the tree's queries and links (PathPlannerTreeQueries.cpp).
    // 0x206820 (ret 0x18): whether the segment from (fromX, fromY) to (toX, toY) passes through the cell's square grown
    // by `margin` on each side, over at least 1e-5 of its length; if so, and `length` is given, how long that stretch
    // is.
    bool ClipSegment(float fromX, float fromY, float toX, float toY, float margin, float *length) const;
    void UnlinkSubtree();  // 0x205fe0: every cell below this one loses all its links (this one keeps its own)
    void MarkLinksDirty(); // 0x206c80: this cell and every cell below it

    fx::CountedRef<cQuadTreeCell> mChildren[4];   // +0x3c
    cQuadTreeCell *mParentCell = nullptr;         // +0x4c
    int32_t mColumn = 0;                          // +0x50
    int32_t mRow = 0;                             // +0x54
    float mSize = 0.0f;                           // +0x58
    int32_t mDepth = 0;                           // +0x5c: 0 at the root, a child's one more (0x209e30)
    float mCostScale = 0.0f;                      // +0x60: the cost of a unit of distance, as last recomputed
    std::vector<cCellEdge *> mEdges;              // +0x64
    uint32_t mFlags = 0;                          // +0x70
};
static_assert(offsetof(cQuadTreeCell, mChildren) == 0x3c && offsetof(cQuadTreeCell, mParentCell) == 0x4c &&
                  offsetof(cQuadTreeCell, mColumn) == 0x50 && offsetof(cQuadTreeCell, mSize) == 0x58 &&
                  offsetof(cQuadTreeCell, mDepth) == 0x5c && offsetof(cQuadTreeCell, mCostScale) == 0x60 &&
                  offsetof(cQuadTreeCell, mEdges) == 0x64 && offsetof(cQuadTreeCell, mFlags) == 0x70 &&
                  sizeof(cQuadTreeCell) == cQuadTreeCell::kSize,
              "cQuadTreeCell layout");

struct cQuadTreeCellAdapters {
    static cQuadTreeCell *__fastcall Construct(void *memory, void *, int32_t depth, int32_t column, int32_t row,
                                               int32_t level, float size);
};

} // namespace nPathPlanner
