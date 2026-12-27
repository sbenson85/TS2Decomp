#include "world/PathPlannerTree.h"

#include "rz/RZTextParse.h"

#include <algorithm>
#include <cmath>

#pragma comment(linker, "/alternatename:_PP_cQuadTree_Constructor=??0cQuadTree@nPathPlanner@@QAE@XZ")
#pragma comment(linker, "/alternatename:_PP_cQuadTree_Destructor=??1cQuadTree@nPathPlanner@@QAE@XZ")

namespace nPathPlanner {

namespace {

constexpr uint32_t kIidUnknown = 1;

} // namespace

// 0x2074d0: empty, every bound unset, summaries off, leaves only.
cQuadTree::cQuadTree() = default;

// 0x207730: the cells unlinked, to the free list and dropped, then the edges and the summaries (with the queued edges);
// the members' own destructors free what is left.
cQuadTree::~cQuadTree()
{
    RecycleCells(mRoot.Get());
    mRoot.Reset();
    mFreeCells.clear();
    for (auto &[key, edge] : mEdges) DeleteEdge(edge);
    ClearSummaries();
}

// 0x209980: the tree answers its own ids. AddRef'd.
bool cQuadTree::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIidUnknown && riid != kIid && riid != kIidQuadTree2) return false;
    *ppv = this;
    AddRef();
    return true;
}

// 0x2099b0
uint32_t cQuadTree::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// 0x209de0: a change of mode drops the summaries; switching summaries on summarises the whole tree again.
void cQuadTree::SetSummaryMode(bool summarize, bool leavesOnly)
{
    if (mSummarize == summarize && mLeavesOnly == leavesOnly) return;
    ClearSummaries();
    mSummarize = summarize;
    mLeavesOnly = leavesOnly;
    if (summarize) Summarize(mRoot.Get(), &mSummaries);
}

// 0x207d80
void cQuadTree::MakeCell(int32_t depth, int32_t column, int32_t row, float size, cQuadTreeCell **out)
{
    fx::CountedRef<cQuadTreeCell> cell;
    if (!mFreeCells.empty()) {
        cell = mFreeCells.back();
        mFreeCells.pop_back();
        cell->Init(depth, column, row, mLevel, size);
    } else {
        cell.Assign(new cQuadTreeCell(depth, column, row, mLevel, size));
    }
    cell->AddRef();
    *out = cell.Get();
}

// 0x2081c0: a cell with children has all four.
void cQuadTree::RecycleCells(cQuadTreeCell *cell)
{
    cell->UnlinkAll();
    if (cell->HasChildren()) {
        for (int32_t i = 0; i < 4; ++i) {
            RecycleCells(cell->mChildren[i].Get());
            cell->SetChild(i, nullptr);
        }
    }
    mFreeCells.push_back(fx::CountedRef<cQuadTreeCell>(cell));
}

// 0x207ea0
void cQuadTree::ClearSummaries()
{
    for (auto &[cell, summary] : mSummaries) delete summary;
    mSummaries.clear();
    for (auto &[key, edge] : mQueuedEdges) DeleteEdge(edge);
    mQueuedEdges.clear();
    mQueuedRemovals.clear();
}

// 0x208290: a known cell's record takes the cell's cost and level again; a new one is made from the cell's square.
// Either way the level is read with no search's rules applied. CostScale(nullptr) already does what the inlined
// ApplyLevelRules(nullptr) does, so the second one never changes anything.
void cQuadTree::Summarize(cQuadTreeCell *cell, cCellSummaries *forwarded)
{
    if (!cell) return;
    if ((mLeavesOnly || !cell->Uniform()) && cell->HasChildren()) {
        for (auto &child : cell->mChildren) Summarize(child.Get(), forwarded);
        return;
    }
    cCellEdge square;
    cell->Square(&square);
    if (auto found = mSummaries.find(cell); found != mSummaries.end()) {
        cCellSummary *summary = found->second;
        summary->mCostScale = cell->CostScale(nullptr);
        cell->ApplyLevelRules(nullptr);
        summary->mLevel = cell->LevelBits() >> cQuadTreeCell::kLevelShift;
        return;
    }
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

// 0x2099e0
void cQuadTree::RemoveSummary(cQuadTreeCell *cell)
{
    auto found = mSummaries.find(cell);
    if (found == mSummaries.end()) return;
    cCellSummary *summary = found->second;
    mSummaries.erase(found);
    delete summary;
}

// 0x20a390
void cQuadTree::RefreshCaches(cQuadTreeCell *cell)
{
    if (!cell) return;
    cell->HasCallbackEdge();
    if (cell->Uniform()) cell->CostScale(nullptr);
    for (auto &child : cell->mChildren) RefreshCaches(child.Get());
}

// 0x209280
void cQuadTree::Lock()
{
    if (mLockDepth == 0) ApplyQueuedEdges();
    ++mLockDepth;
}

// 0x209310
void cQuadTree::InvalidatePortalCells()
{
    Lock();
    for (cQuadTreeCell *cell : mPortalCells) cell->MarkCostDirty();
    Unlock();
}

// 0x2092a0
void cQuadTree::InvalidateCallbackEdges()
{
    Lock();
    for (cCellEdge *edge : mCallbackEdges) edge->mEvaluated = false;
    for (cQuadTreeCell *cell : mCallbackCells) cell->MarkCostDirty();
    Unlock();
}

// 0x208830: the levels are the first power of two of cells, across either way, that covers the rectangle, plus one.
void cQuadTree::Init(cPathPlanner *, float x, float y, float width, float height, float cellSize, float unidentified,
                     int32_t level)
{
    mBounds[0] = x;
    mBounds[1] = x + width;
    mBounds[2] = y;
    mBounds[3] = y + height;
    mCellSize = cellSize;
    mUnidentified38 = unidentified;
    mLevel = level;
    mEdgesChanged = true;

    const auto levelsFor = [](float extent) {
        const int32_t cells = static_cast<int32_t>(std::ceil(extent));
        return static_cast<int32_t>(std::ceil(static_cast<float>(std::log(double(cells)) / std::log(2.0))));
    };
    const int32_t depth = std::max(levelsFor(width / cellSize), levelsFor(height / cellSize));
    mMaxDepth = depth + 1;
    const float size = static_cast<float>(rztext::PowerOf(2, depth) * cellSize);
    mRoot.Reset();
    MakeCell(0, 0, 0, size, mRoot.Address());
}

bool __fastcall cQuadTreeAdapters::QueryInterface(cQuadTree *self, void *, uint32_t riid, void **ppv)
{
    return self->cQuadTree::QueryInterface(riid, ppv);
}

uint32_t __fastcall cQuadTreeAdapters::Release(cQuadTree *self, void *) { return self->cQuadTree::Release(); }

void __fastcall cQuadTreeAdapters::SetSummaryMode(cQuadTree *self, void *, bool summarize, bool leavesOnly)
{
    self->cQuadTree::SetSummaryMode(summarize, leavesOnly);
}

} // namespace nPathPlanner
