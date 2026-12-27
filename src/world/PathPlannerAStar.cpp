#include "world/PathPlannerAStar.h"

#include "gz/PixelFormat.h"
#include "gz/cRZAutoRefCount.h"
#include "world/PathPlannerPath.h"
#include "world/PathPlannerQuadTree.h"
#include "world/PathPlannerSearch.h"

#include <cfloat>
#include <cmath>
#include <new>

#pragma comment(linker, "/alternatename:_PP_cAStarGraphNode_Destructor=??1cAStarGraphNode@nPathPlanner@@UAE@XZ")

namespace nPathPlanner {

namespace {

// The straight-line distance (the planner's sqrt through double; 0x20d650).
float Distance(float dx, float dy) { return float(std::sqrt(double(dy * dy + dx * dx))); }

} // namespace

// ---- cAStarGraphNode ----

// 0x20d4d0.
cAStarGraphNode::cAStarGraphNode(float x, float y, int32_t level) : mX(x), mY(y), mLevel(level) {}

// 0x20d540: this class's own UnlinkAll and ResetSearch (the table is the base's again by then).
cAStarGraphNode::~cAStarGraphNode()
{
    UnlinkAll();
    ResetSearch();
}

// 0x20d990: no null check of ppv.
bool cAStarGraphNode::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIidUnknown && riid != kIid) return false;
    *ppv = this;
    AddRef();
    return true;
}

// 0x20d640.
uint32_t cAStarGraphNode::AddRef() { return ++mRefCount; }

// 0x20d9c0: destroyed at a count of one or less (not decremented first).
uint32_t cAStarGraphNode::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// 0x20d5c0.
void cAStarGraphNode::AddNeighbor(cAStarGraphNode *node) { mNeighbors.push_back(fx::CountedRef<cAStarGraphNode>(node)); }

// 0x20d6e0: only to a linked node; a portal by its position, anything else through the cell it ends in.
float cAStarGraphNode::CostTo(cSearchParams *params, cAStarGraphNode *node)
{
    cQuadTreeCell *cell = Cell();
    if (!cell) return FLT_MAX;
    for (const fx::CountedRef<cAStarGraphNode> &neighbor : mNeighbors) {
        if (neighbor.Get() != node) continue;
        if (node->IsPortal()) return cell->PathCost(params, cell->mX, cell->mY, node->mX, node->mY, nullptr, nullptr);
        cQuadTreeCell *target = node->TargetCell();
        if (!target) break;
        return cell->PathCostVia(params, cell->mX, cell->mY, target->mX, target->mY, target, nullptr, nullptr);
    }
    return FLT_MAX;
}

// 0x20d7c0: each linked node forgets this one (through a copy: RemoveNeighbor may run back into this list).
void cAStarGraphNode::UnlinkAll()
{
    std::vector<fx::CountedRef<cAStarGraphNode>> neighbors = mNeighbors;
    for (const fx::CountedRef<cAStarGraphNode> &neighbor : neighbors) {
        if (neighbor.Get() && neighbor.Get() != this) neighbor->RemoveNeighbor(this);
    }
    neighbors.clear();
    mNeighbors.clear();
}

// 0x20d9e0.
void cAStarGraphNode::RemoveNeighbor(cAStarGraphNode *node)
{
    for (auto it = mNeighbors.begin(); it != mNeighbors.end(); ++it) {
        if (it->Get() == node) {
            mNeighbors.erase(it);
            return;
        }
    }
}

// 0x20d950: the parent is skipped, null links are not.
void cAStarGraphNode::Expand(cSearchParams *params, cAStarSearch *search)
{
    for (const fx::CountedRef<cAStarGraphNode> &neighbor : mNeighbors) {
        if (neighbor.Get() != mParent.Get()) search->Consider(params, neighbor.Get(), this);
    }
}

// 0x20d650.
float cAStarGraphNode::StepCost(cSearchParams *, cAStarGraphNode *from, const float *, float fromX, float fromY,
                                float *outX, float *outY, cPortal **, uint16_t *, bool)
{
    *outX = mX;
    *outY = mY;
    if (!from) return 0.0f;
    return Distance(mX - fromX, mY - fromY);
}

// 0x20dab0.
void cAStarGraphNode::ResetSearch()
{
    mCost = 0.0f;
    mEstimate = 0.0f;
    mState = eSearchState::kNew;
    mParent.Reset();
    mNext = nullptr;
    mPrev = nullptr;
}

// ---- cAStarStartNode ----

// 0x20c5e0.
cAStarStartNode::cAStarStartNode(float x, float y, int32_t level) : cAStarGraphNode(x, y, level)
{
    mFixedPosition = true;
}

// 0x20c690.
bool cAStarStartNode::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIid) return cAStarGraphNode::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

// ---- cAStarGoalNode ----

// 0x20d220.
cAStarGoalNode::cAStarGoalNode(float x, float y, int32_t level, uint32_t goalIndex, float priority)
    : cAStarGraphNode(x, y, level), mPriority(priority), mGoalIndex(goalIndex)
{
}

// 0x20d320.
bool cAStarGoalNode::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIid) return cAStarGraphNode::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

// 0x20d2a0: a goal gone stale cannot be reached; otherwise the step ends at the goal itself, costed through its cell.
float cAStarGoalNode::StepCost(cSearchParams *params, cAStarGraphNode *from, const float *, float fromX, float fromY,
                               float *outX, float *outY, cPortal **crossed, uint16_t *side, bool)
{
    *outX = mX;
    *outY = mY;
    if (mStale) return FLT_MAX;
    if (from && mCell) return mCell->PathCost(params, fromX, fromY, mX, mY, crossed, side);
    return 0.0f;
}

// 0x20d350: the first reset notes the search; a reset in another one marks the goal stale.
void cAStarGoalNode::ResetSearch()
{
    cAStarGraphNode::ResetSearch();
    if (!mReached) {
        mFirstGeneration = mGeneration;
        mReached = true;
    } else if (mFirstGeneration != mGeneration) {
        mStale = true;
    }
}

// ---- cAStarPortalNode ----

// 0x20c920.
cAStarPortalNode::cAStarPortalNode(float x, float y, int32_t level, cPortal *portal, bool side)
    : cAStarGraphNode(x, y, level), mPortal(portal), mSide(side)
{
}

// 0x20c9b0.
cAStarPortalNode::~cAStarPortalNode() = default;

// 0x20d140.
bool cAStarPortalNode::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIid) return cAStarGraphNode::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

// 0x20cbf0: to the portal's other node, its width unless blocked from this side.
float cAStarPortalNode::CostTo(cSearchParams *params, cAStarGraphNode *node)
{
    if (node && node->IsPortal() && mPortal.Get() &&
        (mPortal->mNodes[0].Get() == node || mPortal->mNodes[1].Get() == node)) {
        if (mPortal->IsBlocked(params, this == mPortal->mNodes[1].Get())) return FLT_MAX;
        return mPortal->mWidth;
    }
    if (IsDetached()) return 0.0f;
    return cAStarGraphNode::CostTo(params, node);
}

// 0x20cd40.
void cAStarPortalNode::UnlinkAll()
{
    cAStarGraphNode::UnlinkAll();
    if (mPortal.Get()) mPortal->mChanged = true;
}

// 0x20d190.
void cAStarPortalNode::Detach()
{
    UnlinkAll();
    mPortal.Reset();
}

// 0x20d170.
void cAStarPortalNode::RemoveNeighbor(cAStarGraphNode *node)
{
    cAStarGraphNode::RemoveNeighbor(node);
    if (mPortal.Get()) mPortal->mChanged = true;
}

// 0x20d030: a step through this node's own portal is offered only while the portal is open from here (or blocked
// portals only cost more).
void cAStarPortalNode::Expand(cSearchParams *params, cAStarSearch *search)
{
    for (const fx::CountedRef<cAStarGraphNode> &link : mNeighbors) {
        cAStarGraphNode *neighbor = link.Get();
        if (!neighbor || neighbor == mParent.Get()) continue;
        if (!neighbor->IsPortal()) {
            search->Consider(params, neighbor, this);
            continue;
        }
        cRZAutoRefCount<cAStarPortalNode> other;
        if (!neighbor->QueryInterface(kIid, other.AsPPVoid()) || other->mPortal.Get() != mPortal.Get() ||
            !IsBlockedFromHere(params) || (params && (params->mFlags & cSearchParams::kBlockedPortalsCost))) {
            search->Consider(params, neighbor, this);
        }
    }
}

// 0x20ca30.
float cAStarPortalNode::StepCost(cSearchParams *params, cAStarGraphNode *from, const float *, float fromX,
                                 float fromY, float *outX, float *outY, cPortal **crossed, uint16_t *side, bool)
{
    *outX = mX;
    *outY = mY;
    if (IsDetached() || !from) return 0.0f;
    if (from->IsPortal()) {
        if (mPortal.Get() && (mPortal->mNodes[0].Get() == from || mPortal->mNodes[1].Get() == from)) {
            // The walk comes from the other node: from the second side when this is the first node (0x20ca8a).
            if (!mPortal->IsBlocked(params, this == mPortal->mNodes[0].Get())) return mPortal->mWidth;
            if (params && (params->mFlags & cSearchParams::kBlockedPortalsCost)) return cSearchParams::kBlockedPortalCost;
            return FLT_MAX;
        }
        if (from->IsDetached()) return 0.0f;
    }
    if (from->Cell()) return from->Cell()->PathCost(params, fromX, fromY, mX, mY, crossed, side);
    if (from->IsOffGrid()) return 0.0f;
    const float dx = mX - fromX;
    const float dy = mY - fromY;
    const float scale = from->CostScale(params);
    return float(std::sqrt(double(dx * dx + dy * dy))) * scale;
}

// 0x20cd60.
void cAStarPortalNode::PruneLinks()
{
    std::vector<fx::CountedRef<cAStarGraphNode>> neighbors = mNeighbors;
    std::vector<fx::CountedRef<cAStarGraphNode>> kept;
    for (const fx::CountedRef<cAStarGraphNode> &link : neighbors) {
        cAStarGraphNode *neighbor = link.Get();
        if (!neighbor || neighbor == this || neighbor->IsDetached() ||
            (mPortal.Get() && (neighbor == mPortal->mNodes[0].Get() || neighbor == mPortal->mNodes[1].Get()))) {
            kept.push_back(link);
        } else {
            neighbor->RemoveNeighbor(this);
        }
    }
    mNeighbors.assign(kept.begin(), kept.end());
    if (mPortal.Get()) mPortal->mChanged = true;
}

// 0x20d000.
bool cAStarPortalNode::IsBlockedFromHere(cSearchParams *params)
{
    if (!mPortal.Get()) return false;
    return mPortal->IsBlocked(params, this == mPortal->mNodes[1].Get());
}

// 0x20cfd0.
const cPortalSideWords *cAStarPortalNode::SideWords() const
{
    if (!mPortal.Get()) return nullptr;
    return &mPortal->mSideWords[mSide ? 1 : 0];
}

// ---- hook entries ----

cAStarStartNode *__fastcall cAStarNodeAdapters::ConstructStart(void *memory, void *, float x, float y, int32_t level)
{
    return ::new (memory) cAStarStartNode(x, y, level);
}

cAStarGoalNode *__fastcall cAStarNodeAdapters::ConstructGoal(void *memory, void *, float x, float y, int32_t level,
                                                             uint32_t goalIndex, float priority)
{
    return ::new (memory) cAStarGoalNode(x, y, level, goalIndex, priority);
}

cAStarPortalNode *__fastcall cAStarNodeAdapters::ConstructPortal(void *memory, void *, float x, float y, int32_t level,
                                                                 cPortal *portal, bool side)
{
    return ::new (memory) cAStarPortalNode(x, y, level, portal, side);
}

} // namespace nPathPlanner
