#include "world/PathPlannerSearch.h"

#include "gz/cRZAutoRefCount.h"
#include "world/PathHeuristics.h"
#include "world/PathPlannerPath.h"
#include "world/PathPlannerQuadTree.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>

#pragma comment(linker, "/alternatename:_PP_cAStarSearch_Constructor=??0cAStarSearch@nPathPlanner@@QAE@XZ")

namespace nPathPlanner {

namespace {

constexpr float kUnreachable = 1.7014117e38f; // a step costing this much or more cannot be taken
constexpr float kJitter = 0.01f;              // a new path's cost gains a random [0, kJitter) to break ties

// What the search expects a path through node to cost in all: cost so far, plus the heuristic's estimate of the rest
// from the node's position, weighed by the cost of a unit of distance in the node's cell. The product and sum are the
// original's x87 ones (double precision), rounded once.
// params and params->mHeuristic are never null here: Begin and Consider are only called by the search loop with the
// planner's parameters, and neither original checks them.
float EstimateTotal(cSearchParams *params, cAStarGraphNode *node, float cost, const float *goal)
{
    const float x = node->mX;
    const float y = node->mY;
    const float rest = params->mHeuristic->Estimate(x, y, float(node->Level()), cost, goal);
    if (!node->Cell()) return cost + rest;
    return float(double(node->Cell()->CostScale(params)) * double(rest) + double(cost));
}

// ---- Search's straightening of the path it found (inlined in 0x20b3e0) ----

constexpr float kWorthwhile = -1e-05f; // a change is taken only when it changes the path's cost by less than this
constexpr int kMaxPasses = 10;
constexpr int kMaxStepsPerPass = 4000;

// Counted node pointers ordered by address, looked up by raw pointer (the original's set of counted pointers).
struct ByAddress {
    using is_transparent = void;
    static const cAStarGraphNode *Of(const cAStarGraphNode *node) { return node; }
    static const cAStarGraphNode *Of(const fx::CountedRef<cAStarGraphNode> &ref) { return ref.Get(); }
    template <class A, class B> bool operator()(const A &a, const B &b) const { return Of(a) < Of(b); }
};

// The path runs from the goal back through mParent. Each pass walks it from the goal, looking at `mid` (the parent of
// `ahead`, the node nearer the goal) and `behind` (mid's parent). It tries, in turn: routing mid through one of its
// own neighbours instead (Detour), linking mid past behind to behind's parent (SkipOne) or past two nodes (SkipTwo),
// and sliding mid to where a step from behind ends (Slide). Every step is costed towards ahead's position; a change is
// taken when it makes the path cheaper by more than kWorthwhile, and the saving is passed on to every node between the
// goal and the node whose cost it was computed for. Passes repeat while one changes anything.
class cPathStraightener {
public:
    cPathStraightener(cSearchParams *params, cAStarGraphNode *goal) : mParams(params), mGoal(goal)
    {
        for (cAStarGraphNode *node = goal; node; node = node->mParent.Get()) {
            const bool start = node->IsStart();
            Add(node);
            if (start) break;
        }
    }

    void Run()
    {
        for (int pass = 0; pass < kMaxPasses && mGoal->mParent.Get(); ++pass) {
            if (!Pass()) break;
        }
    }

private:
    using NodeSet = std::set<fx::CountedRef<cAStarGraphNode>, ByAddress>;

    bool Pass()
    {
        bool changed = false;
        cAStarGraphNode *ahead = mGoal;
        cAStarGraphNode *mid = mGoal->mParent.Get();
        for (int step = 0; mid && !mid->IsStart() && step < kMaxStepsPerPass; ++step) {
            cAStarGraphNode *behind = Step(ahead, mid, changed);
            ahead = mid;
            mid = behind;
        }
        return changed;
    }

    // One position of the walk; returns mid's parent afterwards (null: the walk is over).
    cAStarGraphNode *Step(cAStarGraphNode *ahead, cAStarGraphNode *mid, bool &changed)
    {
        // The level word rides in the point's third float, as it does in Begin's goal. The step costs reimplemented so
        // far read only x and y; the word stays so every StepCost override is handed the point the original builds.
        const float toward[3] = {ahead->mX, ahead->mY, std::bit_cast<float>(ahead->Level())};
        cAStarGraphNode *behind = mid->mParent.Get();
        if (!behind) return nullptr;
        cAStarGraphNode *next = behind->mParent.Get();
        if (cAStarGraphNode *via = Detour(ahead, mid, behind, next, toward)) {
            behind = via;
            changed = true;
        }
        // SkipTwo drops behind and far: far is the node SkipOne linked mid to, or else the parent behind had at first
        // (so after a Detour that kept it, the node between the two stays out of the path but in mOnPath).
        cAStarGraphNode *far = next;
        if (next && SkipOne(mid, behind, next, toward)) {
            behind = next;
            far = next->mParent.Get();
            changed = true;
        }
        if (far && far->mParent.Get() && !far->IsMarker()) {
            cAStarGraphNode *beyond = far->mParent.Get();
            if (SkipTwo(ahead, mid, behind, far, beyond, toward)) {
                behind = beyond;
                changed = true;
            }
        }
        if (Slide(ahead, mid, behind, toward)) changed = true;
        return behind;
    }

    // Tries mid's neighbours (last first) that are off the path: one linked to `next` may replace behind
    // (ahead-mid-via-next), and one linked to behind may join between mid and behind (ahead-mid-via-behind).
    cAStarGraphNode *Detour(cAStarGraphNode *ahead, cAStarGraphNode *mid, cAStarGraphNode *behind,
                            cAStarGraphNode *next, const float *toward)
    {
        for (size_t i = mid->mNeighbors.size(); i-- > 0;) {
            cAStarGraphNode *via = mid->mNeighbors[i].Get();
            if (!via || via == ahead || via == behind || via->IsMarker() || mOnPath.contains(via)) continue;
            const uint16_t generation = cAStarSearch::Generation();
            if (via->mGeneration != generation) {
                via->ResetSearch();
                via->mGeneration = generation;
            }
            if (next && via->HasNeighbor(next) && !behind->IsMarker() &&
                Reroute(ahead, mid, via, next, behind, toward)) {
                return via;
            }
            if (via->HasNeighbor(behind) && Reroute(ahead, mid, via, behind, nullptr, toward)) return via;
        }
        return nullptr;
    }

    // ahead-mid-via-to in place of ahead-mid-...-to, dropping `dropped` (null: nothing) from the path.
    bool Reroute(cAStarGraphNode *ahead, cAStarGraphNode *mid, cAStarGraphNode *via, cAStarGraphNode *to,
                 cAStarGraphNode *dropped, const float *toward)
    {
        const float before = ahead->mCost - to->mCost;
        float viaX, viaY, midX, midY, unusedX, unusedY;
        const float toVia = StepCost(via, to, toward, to->mX, to->mY, &viaX, &viaY, via->mFixedPosition);
        const float viaToMid = StepCost(mid, via, toward, viaX, viaY, &midX, &midY, mid->mFixedPosition);
        const float midToAhead = StepCost(ahead, mid, toward, midX, midY, &unusedX, &unusedY, true);
        const float saving = viaToMid + toVia + midToAhead - before;
        if (!(saving < kWorthwhile)) return false;
        Link(via, to, toVia, viaX, viaY);
        Link(mid, via, viaToMid, midX, midY);
        if (dropped) {
            Remove(dropped);
            dropped->mParent.Reset();
        }
        Add(via);
        ahead->mCost = midToAhead + mid->mCost;
        PassOn(saving, ahead);
        return true;
    }

    // mid linked straight to next, dropping behind. The step is costed as if mid's position were free.
    bool SkipOne(cAStarGraphNode *mid, cAStarGraphNode *behind, cAStarGraphNode *next, const float *toward)
    {
        if (!mid->HasNeighbor(next) || behind->IsMarker()) return false;
        const float before = mid->mCost - next->mCost;
        float midX, midY;
        const float toMid = StepCost(mid, next, toward, next->mX, next->mY, &midX, &midY, false);
        const float saving = toMid - before;
        if (!(saving < kWorthwhile)) return false;
        Link(mid, next, toMid, midX, midY);
        behind->mParent.Reset();
        Remove(behind);
        PassOn(saving, mid);
        return true;
    }

    // mid linked straight to beyond, dropping behind and far.
    bool SkipTwo(cAStarGraphNode *ahead, cAStarGraphNode *mid, cAStarGraphNode *behind, cAStarGraphNode *far,
                 cAStarGraphNode *beyond, const float *toward)
    {
        if (!mid->HasNeighbor(beyond)) return false;
        const float before = ahead->mCost - beyond->mCost;
        float midX, midY, unusedX, unusedY;
        const float toMid = StepCost(mid, beyond, toward, beyond->mX, beyond->mY, &midX, &midY, mid->mFixedPosition);
        const float midToAhead = StepCost(ahead, mid, toward, midX, midY, &unusedX, &unusedY, true);
        const float saving = midToAhead + toMid - before;
        if (!(saving < kWorthwhile)) return false;
        mid->mParent.Assign(beyond);
        if (!mid->mFixedPosition) {
            mid->mX = midX;
            mid->mY = midY;
        }
        mid->mCost = toMid + beyond->mCost;
        behind->mParent.Reset();
        far->mParent.Reset();
        ahead->mCost = midToAhead + mid->mCost;
        Remove(behind);
        Remove(far);
        PassOn(saving, ahead);
        return true;
    }

    // mid moved to where the step from behind ends when its position is free.
    bool Slide(cAStarGraphNode *ahead, cAStarGraphNode *mid, cAStarGraphNode *behind, const float *toward)
    {
        if (mid->IsMarker() || mid->mFixedPosition) return false;
        float midX, midY, unusedX, unusedY;
        const float toMid = StepCost(mid, behind, toward, behind->mX, behind->mY, &midX, &midY, false);
        const float midToAhead = StepCost(ahead, mid, toward, midX, midY, &unusedX, &unusedY, true);
        const float saving = midToAhead + toMid - (ahead->mCost - behind->mCost);
        if (!(saving < kWorthwhile)) return false;
        mid->mCost = behind->mCost + toMid;
        mid->mX = midX;
        mid->mY = midY;
        ahead->mCost = mid->mCost + midToAhead;
        PassOn(saving, ahead);
        return true;
    }

    float StepCost(cAStarGraphNode *node, cAStarGraphNode *from, const float *toward, float fromX, float fromY,
                   float *outX, float *outY, bool fixed)
    {
        return node->StepCost(mParams, from, toward, fromX, fromY, outX, outY, nullptr, nullptr, fixed);
    }

    // node takes `parent` at `cost` past the parent's, moving to (x, y) unless its position is fixed.
    static void Link(cAStarGraphNode *node, cAStarGraphNode *parent, float cost, float x, float y)
    {
        node->mParent.Assign(parent);
        node->mCost = cost + parent->mCost;
        if (!node->mFixedPosition) {
            node->mX = x;
            node->mY = y;
        }
    }

    // Every node from the goal up to (not including) `upTo` gains `saving`.
    void PassOn(float saving, cAStarGraphNode *upTo)
    {
        for (cAStarGraphNode *node = mGoal; node && node != upTo; node = node->mParent.Get()) node->mCost += saving;
    }

    void Add(cAStarGraphNode *node) { mOnPath.insert(fx::CountedRef<cAStarGraphNode>(node)); }
    // The original erases unchecked; a dropped node is always still in the set (it holds every node ever on the path).
    void Remove(cAStarGraphNode *node)
    {
        const auto found = mOnPath.find(node);
        if (found != mOnPath.end()) mOnPath.erase(found);
    }

    cSearchParams *mParams;
    cAStarGraphNode *mGoal;
    NodeSet mOnPath; // every node on the path, and nodes a Detour left behind
};

// Among goal nodes reached, the higher priority wins, then the lower cost.
bool IsBetterGoal(cAStarGoalNode *candidate, cAStarGoalNode *best)
{
    if (candidate->Priority() > best->Priority()) return true;
    return candidate->Priority() == best->Priority() && candidate->mCost < best->mCost;
}

} // namespace

cAStarSearch::cAStarSearch()
    : mOpen(new cAStarOpenList(nullptr)), mClosed(new std::vector<fx::CountedRef<cAStarGraphNode>>())
{
    mRandom.ConstructAt(UINT32_MAX, 0x20ab56); // the original's call returns to 0x20ab56
}

cAStarSearch::~cAStarSearch()
{
    ClearOpen();
    delete mOpen;
    mOpen = nullptr;
    ClearClosed();
    delete mClosed;
    mClosed = nullptr;
}

void cAStarSearch::Begin(cSearchParams *params, const std::set<cAStarGraphNode *> &starts, const float *goal)
{
    ++Generation();
    std::copy(goal, goal + 3, mGoal);
    ClearOpen();
    ClearClosed();
    for (cAStarGraphNode *start : starts) Consider(params, start, nullptr);
}

void cAStarSearch::Consider(cSearchParams *params, cAStarGraphNode *node, cAStarGraphNode *from)
{
    const uint16_t generation = Generation();
    if (node->mGeneration != generation) {
        node->ResetSearch();
        node->mGeneration = generation;
    }

    if (node->mState == cAStarGraphNode::eSearchState::kNew) {
        if (from) {
            cPortal *crossed = nullptr;
            uint16_t side = 2;
            float x;
            float y;
            const float step = node->StepCost(params, from, mGoal, from->mX, from->mY, &x, &y, &crossed, &side,
                                              node->mFixedPosition);
            if (!(step < kUnreachable)) {
                if (crossed) crossed->Release();
                return;
            }
            const double jitter = mRandom.RandomDoubleRangeUniform(0.0, double(kJitter));
            if (crossed && side < 2) crossed->SetClosed(1 - side, true);
            node->mParent.Assign(from);
            if (!node->mFixedPosition) {
                node->mX = x;
                node->mY = y;
            }
            node->mCost = float(jitter + double(step)) + from->mCost;
            if (crossed) crossed->Release();
        } else {
            node->mParent.Reset();
            node->mCost = 0.0f;
        }
        const float estimate = EstimateTotal(params, node, node->mCost, mGoal);
        node->mEstimate = estimate;
        node->mState = cAStarGraphNode::eSearchState::kOpen;

        // Sorted in after the open nodes estimated at or below it.
        cAStarOpenList &open = *mOpen;
        cAStarGraphNode *next = open.mFirst;
        while (next != open.mEnd && estimate > next->mEstimate) next = next->mNext;
        if (next != open.mEnd) {
            if (next == open.mFirst) {
                node->mPrev = open.mEnd;
                open.mFirst = node;
            } else {
                node->mPrev = next->mPrev;
                next->mPrev->mNext = node;
            }
            node->mNext = next;
            next->mPrev = node;
        } else if (open.mLast == open.mEnd) {
            open.mFirst = node;
            open.mLast = node;
            node->mPrev = open.mEnd;
            node->mNext = open.mEnd;
        } else {
            open.mLast->mNext = node;
            node->mPrev = open.mLast;
            node->mNext = open.mEnd;
            open.mLast = node;
        }
        return;
    }

    // A closed node keeps its path (0x20ac80 compares the state with 1).
    if (node->mState != cAStarGraphNode::eSearchState::kOpen || !from) return;

    // Already open: the new path replaces the old one only if it lowers the estimate. Unlike a node's first path, this
    // one is not jittered, and its estimate is taken from where the node lies before the step moves it.
    cPortal *crossed = nullptr;
    uint16_t side = 2;
    float x;
    float y;
    const float step = node->StepCost(params, from, mGoal, from->mX, from->mY, &x, &y, &crossed, &side,
                                      node->mFixedPosition);
    if (step >= kUnreachable) {
        if (crossed) crossed->Release();
        return;
    }
    const float cost = step + from->mCost;
    const float estimate = EstimateTotal(params, node, cost, mGoal);
    if (node->mEstimate > estimate) {
        node->mParent.Assign(from);
        if (!node->mFixedPosition) {
            node->mX = x;
            node->mY = y;
        }
        node->mCost = cost;
        node->mEstimate = estimate;
        if (crossed && side < 2) crossed->SetClosed(1 - side, true);

        // Moved up past the nodes now estimated above it.
        cAStarOpenList &open = *mOpen;
        if (node != open.mFirst) {
            cAStarGraphNode *const prev = node->mPrev;
            cAStarGraphNode *const next = node->mNext;
            cAStarGraphNode *before = prev;
            cAStarGraphNode *after = next;
            while (before != open.mEnd && before->mEstimate > node->mEstimate) {
                after = before;
                before = before->mPrev;
            }
            if (before != prev) {
                if (next == open.mEnd) {
                    open.mLast = prev;
                } else {
                    next->mPrev = prev;
                }
                if (prev == open.mEnd) {
                    open.mFirst = next;
                } else {
                    prev->mNext = next;
                }
                if (before) {
                    before->mNext = node;
                } else {
                    open.mFirst = node;
                }
                if (after) {
                    after->mPrev = node;
                } else {
                    open.mLast = node;
                }
                node->mPrev = before;
                node->mNext = after;
            }
        }
    }
    if (crossed) crossed->Release();
}

void cAStarSearch::Reset()
{
    ClearOpen();
    ClearClosed();
}

void cAStarSearch::ClearOpen()
{
    mOpen->mFirst = mOpen->mEnd;
    mOpen->mLast = mOpen->mEnd;
}

void cAStarSearch::ClearClosed()
{
    if (mClosed) {
        mClosed->clear();
    } else {
        mClosed = new std::vector<fx::CountedRef<cAStarGraphNode>>();
    }
}

bool cAStarSearch::Search(cSearchParams *params, const std::set<cAStarGraphNode *> &starts, const float *goal,
                          const std::vector<RouteGoal> &goals)
{
    if (starts.empty()) return false;
    Begin(params, starts, goal);

    // The search runs until every goal has been reached once (or the open list runs dry); the best of them wins.
    std::vector<cAStarGoalNode *> reached(goals.size());
    size_t reachedCount = 0;
    cAStarGoalNode *best = nullptr;
    while (!mOpen->Empty()) {
        cAStarGraphNode *node = mOpen->PopFirst();
        node->mState = cAStarGraphNode::eSearchState::kClosed;
        if (node->IsGoal()) {
            cRZAutoRefCount<cAStarGoalNode> goalNode;
            node->QueryInterface(cAStarGoalNode::kIid, goalNode.AsPPVoid());
            // The original indexes unchecked; the planner numbers its goal nodes from its own goal list.
            assert(static_cast<size_t>(goalNode->GoalIndex()) < reached.size());
            cAStarGoalNode *&slot = reached[goalNode->GoalIndex()];
            if (!slot) {
                ++reachedCount;
                slot = goalNode.Get();
                if (!best || IsBetterGoal(goalNode.Get(), best)) best = goalNode.Get();
                if (reachedCount == goals.size()) break;
            }
        }
        node->Expand(params, this);
    }

    if (!best) {
        mGoalIndex = kNoGoal;
        return false;
    }
    cPathStraightener(params, best).Run();
    cRZAutoRefCount<cAStarGoalNode> bestGoal;
    best->QueryInterface(cAStarGoalNode::kIid, bestGoal.AsPPVoid());
    mGoalIndex = bestGoal->GoalIndex();
    BuildPath(best);
    return true;
}

void cAStarSearch::BuildPath(cAStarGraphNode *goal)
{
    // A parent chain that loops without reaching a start never ends, in the original too.
    fx::CountedRef<cAStarGraphNode> node(goal);
    while (node.Get()) {
        const bool start = node->IsStart();
        mClosed->push_back(node);
        if (start) break;
        node.Assign(node->mParent.Get());
    }
    std::reverse(mClosed->begin(), mClosed->end());
}

} // namespace nPathPlanner
