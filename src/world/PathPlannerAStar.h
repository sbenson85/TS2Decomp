#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// The path planner's A* graph (lane 261211u, row WL-P1b): the search nodes nPathPlanner::cAStarGraphNode and its three
// marker nodes (start, goal, portal). The quad tree's cells (world/PathPlannerQuadTree.h) are graph nodes too, and the
// search (world/PathPlannerSearch.h) walks them. RVAs are 1.18.0.187.
//
// A node is a counted object (a 16-bit count, destroyed when Release finds it at one or less) with a position, a
// level, the costs the search gives it, its parent on the best path so far and the nodes it links to. The open list is
// intrusive: the search threads its nodes through mPrev and mNext, sorted by estimate.
namespace nPathPlanner {

class cAStarSearch;
class cPathFilter;
class cPathHeuristic;
class cPathPlanner;
class cPortalPointFilter;
struct cPortalSideWords;
class cPortal;
class cQuadTreeCell;

// What a search is asked for (0x20 bytes, built on the planner's stack by 0x201b40 and passed down every cost call).
struct cSearchParams {
    const int16_t *mObjectId = nullptr;   // +0x00: the searching object's id, for the filters and the portal and edge callbacks; no callback runs without it
    cPathPlanner *mPlanner = nullptr;     // +0x04: the planner running the search (0x201b40); the nodes and the search never read it
    cPathHeuristic *mHeuristic = nullptr; // +0x08: the search's estimate of the cost still to go (0x20ac80)
    cPathFilter *mPathFilter = nullptr;          // +0x0c: FindPath's path filter (0x201b40); the nodes and the search never read it
    cPortalPointFilter *mPortalFilter = nullptr; // +0x10: FindPath's portal point filter (0x201b40); likewise
    uint32_t mLevelLimit = 0;             // +0x14: the cells' cost code reads and lowers it (0x206250, 0x206d90)
    uint32_t mFlags = 0;                  // +0x18: kBlockedPortalsCost and the cells' level rules
    // +0x1c: likely no member: FindPath 0x201b40 never sets it, and its stack word there holds the nudged goal's y;
    // nothing reads it
    uint32_t mUnused1c = 0;

    // A blocked portal costs kBlockedPortalCost to cross instead of being impassable.
    static constexpr uint32_t kBlockedPortalsCost = 0x200;
    static constexpr float kBlockedPortalCost = 5000.0f;
};
static_assert(offsetof(cSearchParams, mHeuristic) == 0x08 && offsetof(cSearchParams, mLevelLimit) == 0x14 &&
                  offsetof(cSearchParams, mFlags) == 0x18 && sizeof(cSearchParams) == 0x20,
              "cSearchParams layout");

// cAStarGraphNode (0x3c bytes, iid 0xca38442d, table 0xda7884). Constructed only inside its derived classes' constructors
// (0x20d4d0 in 0x205200, 0x20c5e0, 0x20c920 and 0x20d220).
class cAStarGraphNode : public cIGZUnknown {
public:
    static constexpr uint32_t kSize = 0x3c;
    static constexpr uint32_t kIid = 0xca38442d;
    static constexpr uint32_t kIidUnknown = 0x00000001; // cIGZUnknown

    // 0x20d4d0 (ret 0xc): the position and level; costs, links and search state empty.
    cAStarGraphNode(float x, float y, int32_t level);
    cAStarGraphNode(const cAStarGraphNode &) = delete;
    cAStarGraphNode &operator=(const cAStarGraphNode &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x20d990
    uint32_t AddRef() override;                              // 1, 0x20d640
    uint32_t Release() override;                             // 2, 0x20d9c0
    // 3: deleting 0x20d5a0 (sized 0x3c); complete 0x20d540: unlinks, resets, then drops the links and the parent.
    virtual ~cAStarGraphNode();
    virtual void AddNeighbor(cAStarGraphNode *node);                    // 4, 0x20d5c0: appended, duplicates kept
    virtual float CostTo(cSearchParams *params, cAStarGraphNode *node); // 5, 0x20d6e0: through this node's cell
    virtual void UnlinkAll();                                           // 6, 0x20d7c0: both directions
    virtual void RemoveNeighbor(cAStarGraphNode *node);                 // 7, 0x20d9e0: the first match only
    virtual bool IsPortal() { return false; }                           // 8 (0x147480, shared)
    virtual bool IsGoal() { return false; }                             // 9 (0x147480, shared)
    virtual bool IsStart() { return false; }                            // 10 (0x147480, shared)
    virtual bool IsMarker() { return false; }                           // 11 (0x147480, shared): start, goal or portal
    virtual bool IsDetached() { return false; }                         // 12 (0x147480, shared): a portal node without its portal
    virtual bool IsOffGrid() { return false; }                          // 13 (0x147480, shared): a goal node without a cell
    virtual void Expand(cSearchParams *params, cAStarSearch *search);   // 14, 0x20d950: offers each link but the parent
    // 15, 0x20d650 (ret 0x28): the cost of the step from `from` (at fromX, fromY) to this node, and where the step ends
    // (out). A step crossing a portal hands back the portal (counted) and the side it is crossed from; `fixed` is the
    // node's mFixedPosition (a cell may then choose where on its border the step lands).
    virtual float StepCost(cSearchParams *params, cAStarGraphNode *from, const float *goal, float fromX, float fromY,
                           float *outX, float *outY, cPortal **crossed, uint16_t *side, bool fixed);
    virtual float CostScale(cSearchParams *) { return 1.0f; }   // 16 (0x20d940, shared): the cost of a unit of distance
    virtual cQuadTreeCell *TargetCell() { return nullptr; }      // 17 (0x6c6b0, shared): the cell a step to the node ends in
    virtual cQuadTreeCell *Cell() { return nullptr; }            // 18 (0x6c6b0, shared): the cell the node lies in
    virtual void ResetSearch();                                  // 19, 0x20dab0: costs, list links and parent cleared
    virtual void SetLevel(int32_t level) { mLevel = level; }     // 20 (0x20daf0, shared)
    virtual int32_t Level() { return mLevel; }                   // 21 (0x149d00, shared)

    // Whether `node` is among the links (inlined wherever a link is looked for before one is added).
    bool HasNeighbor(const cAStarGraphNode *node) const
    {
        for (const fx::CountedRef<cAStarGraphNode> &neighbor : mNeighbors) {
            if (neighbor.Get() == node) return true;
        }
        return false;
    }

    // Where the node stands in the current search: Consider (0x20ac80) opens a new node and rereads only an open one;
    // the search loop (0x20b3e0) closes the node it expands.
    enum class eSearchState : uint8_t { kNew = 0, kOpen = 1, kClosed = 2 };

    float mCost = 0.0f;                               // +0x04: the cost of the best path to the node so far (g)
    float mEstimate = 0.0f;                           // +0x08: mCost plus the heuristic's estimate (f), the list's key
    float mX = 0.0f;                                  // +0x0c
    float mY = 0.0f;                                  // +0x10
    int32_t mLevel = 0;                               // +0x14
    fx::CountedRef<cAStarGraphNode> mParent;          // +0x18: the node the best path so far comes from
    std::vector<fx::CountedRef<cAStarGraphNode>> mNeighbors; // +0x1c
    uint16_t mGeneration = 0;                         // +0x28: the search the costs belong to (0x20ac80)
    alignas(4) eSearchState mState = eSearchState::kNew; // +0x2c (+0x2a, +0x2b unused)
    uint16_t mRefCount = 0;                           // +0x2e
    bool mFixedPosition = false;                      // +0x30: steps end at the node's position (cells: on a border)
    cAStarGraphNode *mPrev = nullptr;                 // +0x34: the open list, by estimate
    cAStarGraphNode *mNext = nullptr;                 // +0x38
};
static_assert(offsetof(cAStarGraphNode, mCost) == 0x04 && offsetof(cAStarGraphNode, mX) == 0x0c &&
                  offsetof(cAStarGraphNode, mLevel) == 0x14 && offsetof(cAStarGraphNode, mParent) == 0x18 &&
                  offsetof(cAStarGraphNode, mNeighbors) == 0x1c && offsetof(cAStarGraphNode, mGeneration) == 0x28 &&
                  offsetof(cAStarGraphNode, mState) == 0x2c && offsetof(cAStarGraphNode, mRefCount) == 0x2e &&
                  offsetof(cAStarGraphNode, mFixedPosition) == 0x30 && offsetof(cAStarGraphNode, mPrev) == 0x34 &&
                  offsetof(cAStarGraphNode, mNext) == 0x38 && sizeof(cAStarGraphNode) == cAStarGraphNode::kSize,
              "cAStarGraphNode layout");

// cAStarStartNode (0x48 bytes, iid 0x8dae1299, table 0xda770c): where a plan starts, inside a cell.
class cAStarStartNode : public cAStarGraphNode {
public:
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kIid = 0x8dae1299;

    // 0x20c5e0 (ret 0xc): no cell yet, a fixed position.
    cAStarStartNode(float x, float y, int32_t level);
    ~cAStarStartNode() override = default; // 0x20c640; deleting 0x20c650 (sized 0x48)

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x20c690
    // 1 and 2: 0x20c670 and 0x20c6c0, jumps to the base's (shared_vf_*, this family only).
    bool IsStart() override { return true; }                 // 10 (0x144910, shared)
    bool IsMarker() override { return true; }                // 11 (0x144910, shared)
    cQuadTreeCell *TargetCell() override { return mCell; }   // 17 (0x1674b0, shared)
    cQuadTreeCell *Cell() override { return mCell; }         // 18 (0x1674b0, shared)

    // Inline accessors for BuildPath (matching folded getters 0x20c680 and 0x1547a0).
    float Angle() const { return mAngle; }
    float Weight() const { return mWeight; }

    cQuadTreeCell *mCell = nullptr;    // +0x3c (not counted; the planner sets it)
    // +0x40: the start's facing (RouteGoal::angle), set by the planner 0x201b40 through setter 0x20c6d0; -999 for none.
    // The path builder gives it to the start point.
    float mAngle = -999.0f;
    // +0x44: how strongly the facing bends the path's first steps (RouteGoal::startWeight, set by the planner
    // 0x201b40 through setter 0x20c6e0; constructor 0x20c5e0 writes 1); the path builder gives it to the start point.
    float mWeight = 1.0f;
};
static_assert(offsetof(cAStarStartNode, mCell) == 0x3c && offsetof(cAStarStartNode, mWeight) == 0x44 &&
                  sizeof(cAStarStartNode) == cAStarStartNode::kSize,
              "cAStarStartNode layout");

// cAStarGoalNode (0x50 bytes, iid 0x8dae12a0, table 0xda77f4): where a plan ends. It notes the first search that reaches
// it; a later search finding it with another generation marks it stale, and a stale goal cannot be stepped to.
class cAStarGoalNode : public cAStarGraphNode {
public:
    static constexpr uint32_t kSize = 0x50;
    static constexpr uint32_t kIid = 0x8dae12a0;

    // 0x20d220 (ret 0x14).
    cAStarGoalNode(float x, float y, int32_t level, uint32_t goalIndex, float priority);
    // No destructor of its own: the deleting destructor 0x20d280 (sized 0x50) runs the base's.

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x20d320
    bool IsGoal() override { return true; }                  // 9 (0x144910, shared)
    bool IsMarker() override { return true; }                // 11 (0x144910, shared)
    bool IsOffGrid() override { return mCell == nullptr; }   // 13 (0x20cff0, shared)
    float StepCost(cSearchParams *params, cAStarGraphNode *from, const float *goal, float fromX, float fromY,
                   float *outX, float *outY, cPortal **crossed, uint16_t *side, bool fixed) override; // 15, 0x20d2a0
    cQuadTreeCell *TargetCell() override { return mCell; }   // 17 (0x1674b0, shared)
    cQuadTreeCell *Cell() override { return mCell; }         // 18 (0x1674b0, shared)
    void ResetSearch() override;                             // 19, 0x20d350
    // 22 (0x1547a0, shared): among goals reached, the search (0x20b3e0) takes the highest priority, then the lowest cost.
    virtual float Priority() { return mPriority; }
    virtual uint32_t GoalIndex() { return mGoalIndex; } // 23 (0x145520, shared): the entry in the planner's goal list

    cQuadTreeCell *mCell = nullptr;     // +0x3c (not counted; the planner sets it)
    uint16_t mFirstGeneration = 0;      // +0x40: the generation of the first search that reached the node
    float mPriority = 0.0f;             // +0x44: the constructor's fifth argument (planner 0x201b40)
    uint32_t mGoalIndex = 0;            // +0x48: the constructor's fourth argument (planner 0x201b40)
    bool mReached = false;              // +0x4c
    bool mStale = false;                // +0x4d
};
static_assert(offsetof(cAStarGoalNode, mCell) == 0x3c && offsetof(cAStarGoalNode, mFirstGeneration) == 0x40 &&
                  offsetof(cAStarGoalNode, mPriority) == 0x44 && offsetof(cAStarGoalNode, mGoalIndex) == 0x48 &&
                  offsetof(cAStarGoalNode, mReached) == 0x4c && offsetof(cAStarGoalNode, mStale) == 0x4d &&
                  sizeof(cAStarGoalNode) == cAStarGoalNode::kSize,
              "cAStarGoalNode layout");

// cAStarPortalNode (0x44 bytes, iid 0x8a3930fd, table 0xda777c): one side of a portal. The portal's mLinks hold its two
// nodes; a node holds its portal counted. Changing a portal node's links marks the portal changed.
class cAStarPortalNode : public cAStarGraphNode {
public:
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kIid = 0x8a3930fd;

    // 0x20c920 (ret 0x14): `side` is the portal side the node stands for (ConnectLink 0x200700 makes side 0's and side
    // 1's; FindPath 0x201b40 makes a link end's with side 0 and no portal).
    cAStarPortalNode(float x, float y, int32_t level, cPortal *portal, bool side);
    ~cAStarPortalNode() override; // 0x20c9b0; deleting 0x20ca00 (sized 0x44)

    bool QueryInterface(uint32_t riid, void **ppv) override;            // 0, 0x20d140
    // 4: 0x20ca20, a jump to the base's.
    float CostTo(cSearchParams *params, cAStarGraphNode *node) override; // 5, 0x20cbf0
    void UnlinkAll() override;                                          // 6, 0x20cd40
    void RemoveNeighbor(cAStarGraphNode *node) override;                // 7, 0x20d170
    bool IsPortal() override { return true; }                           // 8 (0x144910, shared)
    bool IsMarker() override { return true; }                           // 11 (0x144910, shared)
    bool IsDetached() override { return !mPortal.Get(); }                    // 12 (0x20cff0, shared)
    void Expand(cSearchParams *params, cAStarSearch *search) override;  // 14, 0x20d030
    float StepCost(cSearchParams *params, cAStarGraphNode *from, const float *goal, float fromX, float fromY,
                   float *outX, float *outY, cPortal **crossed, uint16_t *side, bool fixed) override; // 15, 0x20ca30
    // 22, 0x20cd60: drops the links to everything but itself, detached nodes and its portal's two nodes.
    virtual void PruneLinks();

    // 0x20d190: every link dropped (through the table's UnlinkAll), then the portal released.
    void Detach();

    // 0x20d000: whether the portal is blocked for a walk from this node (the portal's second node walks from side 1).
    bool IsBlockedFromHere(cSearchParams *params);
    // 0x20cfd0: the words of the node's side of its portal; null for a node without a portal.
    const cPortalSideWords *SideWords() const;
    // 0x20cc70 (PathPlannerSmooth.cpp): the facing through the node's portal side, -999 without a portal.
    float PortalAngle();

    fx::CountedRef<cPortal> mPortal; // +0x3c
    bool mSide = false;              // +0x40: the portal side the node stands for (0 or 1)
};
static_assert(offsetof(cAStarPortalNode, mPortal) == 0x3c && offsetof(cAStarPortalNode, mSide) == 0x40 &&
                  sizeof(cAStarPortalNode) == cAStarPortalNode::kSize,
              "cAStarPortalNode layout");

// The hook entries for the constructors the planner calls directly (placement new; `this` in ecx).
struct cAStarNodeAdapters {
    static cAStarStartNode *__fastcall ConstructStart(void *memory, void *, float x, float y, int32_t level);
    static cAStarGoalNode *__fastcall ConstructGoal(void *memory, void *, float x, float y, int32_t level,
                                                    uint32_t goalIndex, float priority);
    static cAStarPortalNode *__fastcall ConstructPortal(void *memory, void *, float x, float y, int32_t level,
                                                        cPortal *portal, bool side);
};

} // namespace nPathPlanner

extern "C" const uint8_t PP_cAStarGraphNode_Destructor; // 0x20d540, the complete destructor's hook entry
