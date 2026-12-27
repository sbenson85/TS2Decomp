#include "world/PathPlannerTree.h"

#include <algorithm>

// The quad tree's edges (lane 261212v, row WL-P1d): adding and removing them by key, the queue the tree keeps while
// locked, and laying an edge over the cells, which splits leaves it only partly covers and merges children it leaves
// alike. The cells' own edge lists are kept by the cQuadTreeCell helpers at the end.

namespace nPathPlanner {

namespace {

// 0x20a170: whether the part of `square` between the fractions (fromX, fromY) and (toX, toY) of its width and height
// overlaps `bounds` (both left, top, right, bottom) with some area.
bool QuadrantOverlaps(const float *square, float fromX, float fromY, float toX, float toY, const float *bounds)
{
    const float x0 = (1.0f - fromX) * square[0] + square[2] * fromX;
    const float x1 = (1.0f - toX) * square[0] + square[2] * toX;
    const float y0 = (1.0f - fromY) * square[1] + square[3] * fromY;
    const float y1 = (1.0f - toY) * square[1] + square[3] * toY;
    const float left = bounds[0] <= x0 ? x0 : bounds[0];
    const float right = x1 <= bounds[2] ? x1 : bounds[2];
    if (!(left < right)) return false;
    const float top = bounds[1] <= y0 ? y0 : bounds[1];
    const float bottom = y1 <= bounds[3] ? y1 : bounds[3];
    return top < bottom;
}

// The amount an edge may overlap a cell by and still be taken as not reaching it, when it comes out (0x209a40).
constexpr float kRemoveSlack = 0.000625f;

} // namespace

void cQuadTree::DeleteEdge(cCellEdge *edge)
{
    if (!edge) return;
    if (cIGZUnknown *data = edge->mData) {
        edge->mData = nullptr;
        data->Release();
    }
    delete edge;
}

// 0x207970
bool cQuadTree::AddEdge(float left, float top, float right, float bottom, float cost, uint32_t level, uint32_t side,
                        uint32_t id, cCellEdgeCallback callback, cIGZUnknown *data, uint16_t flags)
{
    if (!mRoot.Get()) return false;
    auto *edge = new cCellEdge;
    edge->mBounds[0] = left;
    edge->mBounds[1] = top;
    edge->mBounds[2] = right;
    edge->mBounds[3] = bottom;
    edge->mUnidentified10 = 0;
    edge->mCost = cost;
    edge->mLevel = level;
    edge->mSide = static_cast<uint16_t>(side);
    edge->mFlags = flags;
    edge->mId = id;
    edge->mCallback = callback;
    edge->mData = data;
    if (data) data->AddRef();
    edge->mEvaluated = false;

    if (mLockDepth != 0) {
        mQueuedEdges.insert({cEdgeKey{side, id}, edge});
        return true;
    }
    ApplyQueuedEdges();
    return AddEdgeNow(edge);
}

// 0x208a50: the key is the edge's own (its side cut to 16 bits).
bool cQuadTree::AddEdgeNow(cCellEdge *edge)
{
    if (!edge) return false;
    mEdgesChanged = true;
    if (!InsertEdge(edge, mRoot.Get())) {
        DeleteEdge(edge);
        return false;
    }
    mEdges.insert({cEdgeKey{edge->mSide, edge->mId}, edge});
    if (edge->mCallback) mCallbackEdges.insert(edge);
    return true;
}

// 0x208b90: true when there was an edge under the key, whether or not it still lay over a cell.
bool cQuadTree::RemoveEdgesNow(const cEdgeKey &key)
{
    bool removed = false;
    const auto [first, last] = mEdges.equal_range(key);
    for (auto it = first; it != last; ++it) {
        cCellEdge *edge = it->second;
        if (!edge) continue;
        if (RemoveEdgeFromCells(edge, mRoot.Get())) mEdgesChanged = true;
        if (edge->mCallback) mCallbackEdges.erase(edge);
        DeleteEdge(edge);
        removed = true;
    }
    mEdges.erase(first, last);
    return removed;
}

// 0x209910
void cQuadTree::ApplyQueuedEdges()
{
    // ORIGINAL-BUG: the removal pass walks the queued additions, not mQueuedRemovals: every queued edge first
    // removes the placed edges under its own key (so a queued add replaces them), while keys RemoveEdge queued
    // while locked are dropped unapplied and their placed edges stay.
    for (auto &[key, unused] : mQueuedEdges) RemoveEdgesNow(key);
    mQueuedRemovals.clear();
    for (auto &[key, edge] : mQueuedEdges) AddEdgeNow(edge);
    mQueuedEdges.clear();
}

// 0x209c70: locked, a key already queued for removal is not queued again, and then the answer is only whether
// there were queued edges under it.
bool cQuadTree::RemoveEdge(uint32_t side, uint32_t id)
{
    const cEdgeKey key{side, id};
    if (mLockDepth == 0) {
        ApplyQueuedEdges();
        return RemoveEdgesNow(key);
    }
    const bool alreadyQueued = mQueuedRemovals.find(key) != mQueuedRemovals.end();
    bool found = false;
    const auto [first, last] = mQueuedEdges.equal_range(key);
    for (auto it = first; it != last; ++it) {
        DeleteEdge(it->second);
        found = true;
    }
    mQueuedEdges.erase(first, last);
    if (!alreadyQueued) {
        mQueuedRemovals.insert({key, nullptr});
        if (!found) return mEdges.find(key) != mEdges.end();
    }
    return found;
}

// 0x208140
int32_t cQuadTree::EdgeCount(uint32_t side, uint32_t id)
{
    const cEdgeKey key{side, id};
    int32_t count = static_cast<int32_t>(mEdges.count(key));
    if (!mQueuedRemovals.empty() && mQueuedRemovals.find(key) != mQueuedRemovals.end()) count = 0;
    if (!mQueuedEdges.empty()) count += static_cast<int32_t>(mQueuedEdges.count(key));
    return count;
}

// 0x207aa0: a leaf the edge only partly covers splits, unless it is at the last level, or one above it with the edge
// reaching into all four of its quarters (the children would all take it).
bool cQuadTree::InsertEdge(cCellEdge *edge, cQuadTreeCell *cell)
{
    if (!cell) return false;
    cCellEdge square;
    cell->Square(&square);
    const float *bounds = edge->mBounds;
    const float *sq = square.mBounds;
    const float left = bounds[0] < sq[0] ? sq[0] : bounds[0];
    const float right = sq[2] < bounds[2] ? sq[2] : bounds[2];
    const float top = bounds[1] < sq[1] ? sq[1] : bounds[1];
    const float bottom = sq[3] < bounds[3] ? sq[3] : bounds[3];
    if (right <= left || bottom <= top) return false;

    cell->mFlags |= cQuadTreeCell::kShapeChanged;
    cell->UnlinkAll();
    cell->MarkCostDirty();

    bool split = cell->HasChildren();
    if (!split) {
        const bool partlyCovered = sq[0] < bounds[0] || bounds[2] < sq[2] || sq[1] < bounds[1] || bounds[3] < sq[3];
        const int32_t lastDepth = mMaxDepth - 1;
        // ORIGINAL-BUG: the depth test is an equality, so a leaf already below the last level (which only a split
        // from outside this code could make) is split again on every partly covering edge, without end.
        if (partlyCovered && cell->mDepth != lastDepth &&
            (cell->mDepth + 1 != lastDepth || !QuadrantOverlaps(sq, 0.0f, 0.0f, 0.5f, 0.5f, bounds) ||
             !QuadrantOverlaps(sq, 0.0f, 0.5f, 0.5f, 1.0f, bounds) ||
             !QuadrantOverlaps(sq, 0.5f, 0.0f, 1.0f, 0.5f, bounds) ||
             !QuadrantOverlaps(sq, 0.5f, 0.5f, 1.0f, 1.0f, bounds))) {
            Split(cell);
            split = true;
        }
    }
    if (split) {
        bool taken = false;
        for (auto &child : cell->mChildren) taken |= InsertEdge(edge, child.Get());
        return taken;
    }

    if (!cell->AddEdge(edge)) return false;
    if (edge->mCallback) mCallbackCells.insert(cell);
    if (edge->mSide == 1) mPortalCells.insert(cell);
    if (mSummarize) UpdateSummary(cell);
    return true;
}

// 0x209a40: children left as leaves listing the same edges merge back into `cell`.
bool cQuadTree::RemoveEdgeFromCells(cCellEdge *edge, cQuadTreeCell *cell)
{
    if (!cell) return false;
    cCellEdge square;
    cell->Square(&square);
    const float *bounds = edge->mBounds;
    const float *sq = square.mBounds;
    const float left = sq[0] < bounds[0] ? bounds[0] : sq[0];
    const float right = bounds[2] < sq[2] ? bounds[2] : sq[2];
    const float top = sq[1] < bounds[1] ? bounds[1] : sq[1];
    const float bottom = bounds[3] < sq[3] ? bounds[3] : sq[3];
    if (right + kRemoveSlack <= left || bottom + kRemoveSlack <= top) return false;

    const bool hadCallbackEdge = cell->HasCallbackEdge();
    cell->RemoveEdge(edge);
    if (hadCallbackEdge && !cell->HasCallbackEdge()) mCallbackCells.erase(cell);
    if (edge->mSide == 1) mPortalCells.erase(cell);
    cell->mFlags |= cQuadTreeCell::kShapeChanged;
    cell->UnlinkAll();
    cell->MarkCostDirty();

    if (!cell->HasChildren()) {
        if (mSummarize) UpdateSummary(cell);
        return true;
    }
    bool grandchildren = false;
    for (auto &child : cell->mChildren) {
        if (!child.Get()) continue;
        RemoveEdgeFromCells(edge, child.Get());
        grandchildren |= child->HasChildren();
    }
    if (!grandchildren && cell->ChildrenShareEdges()) Merge(cell);
    return true;
}

// 0x209e30: children 0 to 3 are the top-left, top-right, bottom-left and bottom-right quarters.
bool cQuadTree::Split(cQuadTreeCell *cell)
{
    if (!cell || cell->HasChildren()) return false;
    cell->mFlags |= cQuadTreeCell::kShapeChanged;
    cell->UnlinkAll();
    cell->MarkCostDirty();

    for (int32_t i = 0; i < 4; ++i) {
        cQuadTreeCell *child = nullptr;
        MakeCell(cell->mDepth + 1, cell->mColumn * 2 + (i & 1), cell->mRow * 2 + (i >> 1), cell->mSize * 0.5f,
                 &child);
        cell->SetChild(i, child);
        child->mFlags |= cQuadTreeCell::kShapeChanged;
        child->MarkCostDirty();
        child->Release();
    }
    cell->GiveEdgesToChildren();

    if (cell->HasCallbackEdge()) {
        mCallbackCells.erase(cell);
        for (auto &child : cell->mChildren) {
            if (child->HasCallbackEdge()) mCallbackCells.insert(child.Get());
        }
    }
    if (cell->HasSide1Edge()) {
        mPortalCells.erase(cell);
        for (auto &child : cell->mChildren) {
            if (child->HasSide1Edge()) mPortalCells.insert(child.Get());
        }
    }
    if (mSummarize) {
        RemoveSummary(cell);
        for (auto &child : cell->mChildren) SummarizeCell(child.Get());
        for (auto &child : cell->mChildren) UpdateSummary(child.Get());
    }
    return true;
}

// 0x209350
bool cQuadTree::Merge(cQuadTreeCell *cell)
{
    if (!cell || !cell->HasChildren()) return false;
    const fx::CountedRef<cQuadTreeCell> keep(cell);
    cell->mFlags |= cQuadTreeCell::kShapeChanged;
    cell->UnlinkAll();
    cell->MarkCostDirty();

    for (int32_t i = 0; i < 4; ++i) {
        const fx::CountedRef<cQuadTreeCell> child(cell->mChildren[i].Get());
        if (!child.Get()) continue;
        child->UnlinkAll();
        if (mSummarize) RemoveSummary(child.Get());
        if (child->HasCallbackEdge()) mCallbackCells.erase(child.Get());
        if (child->HasSide1Edge()) mPortalCells.erase(child.Get());
        RecycleCells(child.Get());
        cell->SetChild(i, nullptr);
    }

    if (mSummarize) SummarizeCell(cell);
    if (cell->HasCallbackEdge()) mCallbackCells.insert(cell);
    if (cell->HasSide1Edge()) mPortalCells.insert(cell);
    return true;
}

// 0x20a230: as Summarize does for one cell, except that a known record's callback answer is taken again too.
void cQuadTree::UpdateSummary(cQuadTreeCell *cell)
{
    if (auto found = mSummaries.find(cell); found != mSummaries.end()) {
        cCellSummary *summary = found->second;
        summary->mHasCallbackEdge = cell->HasCallbackEdge();
        summary->mCostScale = cell->CostScale(nullptr);
        cell->ApplyLevelRules(nullptr);
        summary->mUnidentified19 = false;
        summary->mLevel = cell->LevelBits() >> cQuadTreeCell::kLevelShift;
        return;
    }
    cCellEdge square;
    cell->Square(&square);
    auto *summary = new cCellSummary;
    cell->ApplyLevelRules(nullptr);
    const uint32_t level = cell->LevelBits() >> cQuadTreeCell::kLevelShift;
    const float costScale = cell->CostScale(nullptr);
    const bool hasCallbackEdge = cell->HasCallbackEdge();
    *summary = {{square.mBounds[0], square.mBounds[1], square.mBounds[2], square.mBounds[3]},
                costScale,
                level,
                hasCallbackEdge,
                false};
    mSummaries[cell] = summary;
}

// 0x2054f0
bool cQuadTreeCell::AddEdge(cCellEdge *edge)
{
    mEdges.push_back(edge);
    if (edge->mCallback) mFlags = (mFlags & ~kCallbackEdgesDirty) | kHasCallbackEdge;
    if (edge->mSide == 0) {
        mFlags = (mFlags & ~kSide0EdgesDirty) | kHasSide0Edge;
    } else if (edge->mSide == 1) {
        mFlags = (mFlags & ~kSide1EdgesDirty) | kHasSide1Edge;
    }
    MarkCostDirty();
    return true;
}

// 0x206cd0
bool cQuadTreeCell::RemoveEdge(cCellEdge *edge)
{
    const auto found = FindEdge(edge);
    if (found == mEdges.end()) return false;
    mEdges.erase(found);
    mFlags |= kEdgesDirty;
    MarkCostDirty();
    return true;
}

// 0x206040
std::vector<cCellEdge *>::iterator cQuadTreeCell::FindEdge(cCellEdge *edge)
{
    return std::find(mEdges.begin(), mEdges.end(), edge);
}

// 0x2054a0
void cQuadTreeCell::GiveEdgesToChildren()
{
    for (cCellEdge *edge : mEdges) {
        for (auto &child : mChildren) child->AddEdge(edge);
    }
}

// 0x205f50
bool cQuadTreeCell::ChildrenShareEdges() const
{
    if (!HasChildren()) return true;
    for (const auto &child : mChildren) {
        if (!child.Get() || child->mEdges.size() != mEdges.size()) return false;
    }
    for (const auto &child : mChildren) {
        if (!std::equal(mEdges.begin(), mEdges.end(), child->mEdges.begin())) return false;
    }
    return true;
}

} // namespace nPathPlanner
