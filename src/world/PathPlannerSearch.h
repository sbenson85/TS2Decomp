#pragma once
#include "game/owned.h"
#include "rz/cRZRandom.h"
#include "ts/CountedRef.h"
#include "world/PathPlanner.h"
#include "world/PathPlannerAStar.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

// The path planner's A* search, nPathPlanner::cAStarSearch (lane 261211u, row WL-P1b). RVAs are 1.18.0.187.
//
// The search keeps an open list of graph nodes sorted by estimate (threaded through the nodes' mPrev and mNext) and
// a list of the nodes it has closed. Begin opens the start nodes; Consider offers a node a path from a neighbour and
// (re)sorts it into the open list. Search (0x20b3e0, called by the planner 0x201b40; lane 261212j, row WL-P1c) runs
// the loop, straightens the path it finds and leaves it, start first, in the closed list (BuildPath, 0x20b220).
// The generation of the current search: Begin advances it, and a node whose mGeneration differs has costs left over
// from an earlier search (Consider resets it).
TS2_OWNED_STATIC(uint16_t, 10cc214);

namespace nPathPlanner {

// The open list's header (0xc bytes, allocated by the constructor 0x20aaf0; its constructor 0x20aad0 is inlined there).
struct cAStarOpenList {
    explicit cAStarOpenList(cAStarGraphNode *end) : mFirst(end), mLast(end), mEnd(end) {}

    bool Empty() const { return mFirst == mEnd; }
    // Unlinks the first node (inlined in Search, 0x20b3e0); the node keeps its own links.
    cAStarGraphNode *PopFirst()
    {
        cAStarGraphNode *node = mFirst;
        mFirst = node->mNext;
        if (mFirst == mEnd) {
            mLast = mEnd;
        } else {
            mFirst->mPrev = mEnd;
        }
        return node;
    }

    cAStarGraphNode *mFirst; // +0x00: the node with the lowest estimate
    cAStarGraphNode *mLast;  // +0x04
    // +0x08: what an end link holds. Always null: the constructor (0x20aaf0) passes 0 and nothing else writes it, so
    // the code that compares links with null (0x20b1c2, 0x20b1cd) and the code that compares them with this agree.
    cAStarGraphNode *mEnd;
};
static_assert(sizeof(cAStarOpenList) == 0xc, "layout: the size the destructor frees");

// cAStarSearch (0x38 bytes, table 0xda76e4, one slot: the destructor). Built by the planner (0x1fca70).
class cAStarSearch {
public:
    static constexpr uint32_t kSize = 0x38;

    cAStarSearch(); // 0x20aaf0
    cAStarSearch(const cAStarSearch &) = delete;
    cAStarSearch &operator=(const cAStarSearch &) = delete;
    virtual ~cAStarSearch(); // 0: deleting 0x20ac60 (sized 0x38); complete 0x20ab60

    // 0x20c4b0: a new search towards goal (x, y and a third word): every node's costs go stale, both lists empty, and
    // each start node is opened with no parent and no cost.
    void Begin(cSearchParams *params, const std::set<cAStarGraphNode *> &starts, const float *goal);
    // 0x20ac80: offers node the path through `from` (null: a start node). A node not yet open takes it when the step
    // is passable and is sorted into the open list; an open node takes it only when its estimate improves.
    void Consider(cSearchParams *params, cAStarGraphNode *node, cAStarGraphNode *from);
    void Reset();       // 0x20b210: both lists emptied
    void ClearOpen();   // 0x20c520 (12 bytes: inlined wherever ours call it)
    void ClearClosed(); // 0x20c530: releases the closed nodes (makes the list if there is none)
    // 0x20b3e0: searches from starts until every entry of goals has a goal node closed (or the open list runs dry),
    // then straightens the path to the best goal reached and leaves it in the closed list. False when no goal node
    // was reached (mGoalIndex kNoGoal), or at once when there are no starts.
    bool Search(cSearchParams *params, const std::set<cAStarGraphNode *> &starts, const float *goal,
                const std::vector<RouteGoal> &goals); // the goals: only their count is read
    // 0x20b220: appends the path from goal back to its start (or to a node without a parent) to the closed list, then
    // reverses the list.
    void BuildPath(cAStarGraphNode *goal);

    static uint16_t &Generation() { return ts2_rva_10cc214; }

    // +0x04, unused: neither the constructor 0x20aaf0 nor any other function of the class, nor the search loop
    // 0x20b3e0, touches it.
    uint32_t mUnused04 = 0;
    float mGoal[3] = {}; // +0x08: x, y and a third word, copied by Begin (0x20c4b0); the nodes' step costs read x, y
    cAStarOpenList *mOpen = nullptr;                                   // +0x14
    std::vector<fx::CountedRef<cAStarGraphNode>> *mClosed = nullptr; // +0x18: Search leaves the path here
    static constexpr uint32_t kNoGoal = UINT32_MAX;
    // +0x1c: the GoalIndex() of the goal Search last reached (kNoGoal: none); the planner reads it.
    uint32_t mGoalIndex = 0;
    cRZRandom mRandom; // +0x20: the jitter Consider adds to each new path's cost (seeded from the clock)
    // +0x2c..+0x37, unused: inside the size the deleting destructor frees (0x20ac60), touched by nothing. See
    // cPathPlanner's +0x84.
    uint32_t mUnused2c[3] = {};
};
static_assert(offsetof(cAStarSearch, mGoal) == 0x08 && offsetof(cAStarSearch, mOpen) == 0x14 &&
                  offsetof(cAStarSearch, mClosed) == 0x18 && offsetof(cAStarSearch, mRandom) == 0x20 &&
                  sizeof(cAStarSearch) == cAStarSearch::kSize,
              "cAStarSearch layout");

} // namespace nPathPlanner

extern "C" const uint8_t PP_cAStarSearch_Constructor; // 0x20aaf0, the constructor's hook entry
