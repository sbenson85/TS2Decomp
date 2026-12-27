#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/GameAllocator.h"
#include "rz/cRZRandom.h"
#include "ts/CountedRef.h"
#include "world/PathHeuristics.h"
#include "world/PathPlannerPath.h"
#include "world/PathPlannerQuadTree.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>
#include <map>
#include <vector>

class cRZStopwatch;

// The path planner, nPathPlanner::cPathPlanner (lane 261213k, row WL-P1f1). RVAs are 1.18.0.187.
//
// The planner owns one quad tree per floor level (the deque, indexed from mFirstLevel), the portals made by
// AddPortal (keyed by their id) and the links made by AddLink (doors, stairs and other object routes), and runs the A*
// search over the trees' cells and the portals' nodes. While a search runs (mBusy), new links and link removals wait in
// the pending lists and are applied when the last search ends.
namespace nPathPlanner {

class cAStarGoalNode;
class cAStarGraphNode;
class cAStarSearch;
class cPathPlanner;
class cQuadTree;
struct cSearchParams;

// One start or goal of a FindPath call (0x1c bytes; the route manager builds the starts, 0x457b20).
struct RouteGoal {
    float x;
    float y;
    int32_t level;
    // +0x0c: the facing the walk starts with (start nodes, cAStarStartNode::mAngle); -999 for none. The
    // route manager converts it from the game's facing (0x457b20).
    float angle;
    // +0x10: copied to the start node's +0x44 (cAStarStartNode::mWeight; 0x201ecd).
    float startWeight;
    // +0x14: 0 for a point on the floor; otherwise the key of a link end (mLinkEndNodes) the start or goal is.
    uint32_t linkEnd;
    // +0x18: a goal's priority (cAStarGoalNode::Priority; 0x201b40 passes the word as the goal node's float).
    float priority;
};
static_assert(sizeof(RouteGoal) == 0x1c && offsetof(RouteGoal, angle) == 0x0c && offsetof(RouteGoal, linkEnd) == 0x14,
              "RouteGoal layout");

// One end of a link, as LinkEnds lists it (slot 21, 0x1fedc0).
struct cLinkEnd {
    float x;
    float y;
    float level;
    // 0 or 1: the end's side of a marked link; 2: either side of an unmarked one.
    int32_t kind;
};
using cLinkEndList = std::list<cLinkEnd, GZServiceAllocator<cLinkEnd>>;

// nPathPlanner::cIPathPlanner (IID 0x7cb354d2, CLSID 0xbcb354af). Slots 3..18 are the face cTSRouteManager uses; the
// planner's own slots 19..26 follow in cPathPlanner.
class cIPathPlanner : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0xbcb354af;
    static constexpr uint32_t kIid = 0x7cb354d2;

    // 3: everything cleared, then the trees made for levels first .. first + count - 1 over the rectangle.
    // `unidentified` is kept and read by nothing: see cPathPlanner::mUnidentified68.
    virtual void Init(float x, float y, float width, float height, int32_t firstLevel, int32_t levelCount,
                      float cellSize, float unidentified) = 0;
    virtual void Shutdown() = 0; // 4: Clear (a jump to slot 5's body)
    virtual void Clear() = 0;    // 5: the portals, links, link ends and trees dropped
    virtual void SetLevelRange(int32_t firstLevel, int32_t levelCount) = 0; // 6: new trees for the range
    virtual void ResizeLevels(int32_t firstLevel, int32_t levelCount) = 0;  // 7: trees added or dropped at the ends
    // 8: an obstacle rectangle on one level's tree.
    virtual bool AddObstacle(uint32_t id, float left, float top, float right, float bottom, int32_t treeLevel,
                             float cost, int32_t level, uint32_t side, cCellEdgeCallback callback, cIGZUnknown *data,
                             bool setsLevel) = 0;
    virtual bool RemoveObstacle(uint32_t side, uint32_t id) = 0; // 9: from every tree
    virtual bool HasObstacle(uint32_t side, uint32_t id) = 0;    // 10: on any tree
    // 11: a portal between two points on one level; returns its id (0 while a search runs).
    virtual uint32_t AddPortal(uint32_t objectId, float x0, float y0, const cPortalSideWords *words0, float x1,
                               float y1, const cPortalSideWords *words1, float width, bool blocked,
                               cPortalBlockedCallback blockedCallback, cPortalClosedCallback closedCallback, int32_t level) = 0;
    // 12 and 13: the rectangle a portal crosses (side 0) or lies beside (side 1), as an edge of one level's tree.
    virtual bool AddPortalEdge(int32_t portalId, float left, float top, float right, float bottom, int32_t treeLevel,
                               float cost, int32_t level) = 0;
    virtual bool AddPortalSideEdge(int32_t portalId, float left, float top, float right, float bottom,
                                   int32_t treeLevel, float cost, int32_t level) = 0;
    virtual bool RemovePortal(uint32_t objectId) = 0; // 14: every portal of the object and its edges
    // 15: a link (a portal between two link ends, possibly on two levels).
    virtual bool AddLink(uint32_t objectId, float x0, float y0, int32_t level0, float angle0, uint32_t extra0,
                         const cPortalSideWords *words0, float x1, float y1, int32_t level1, float angle1,
                         uint32_t extra1, const cPortalSideWords *words1, float width, bool blocked, bool marked,
                         cPortalBlockedCallback blockedCallback) = 0;
    virtual bool RemoveLink(uint32_t objectId) = 0; // 16 (always false)
    virtual void Commit() = 0;                      // 17: relink, then every tree's caches refreshed
    // 18: a search from the starts to the goals; the path and/or the obstacles in its way. `objectId` is the searching
    // object's id, for the filters' SetObject and the callbacks (null for none: no callback is asked).
    virtual bool FindPath(const int16_t *objectId, cPathFilter *pathFilter, cPortalPointFilter *portalFilter,
                          const std::vector<RouteGoal> *starts, const float *goal, const std::vector<RouteGoal> *goals,
                          cIPath **path, int32_t *startIndex, uint32_t *goalIndex, uint32_t flags,
                          cIPathObstacleInfo **obstacles) = 0;
};

// nPathPlanner::cPathPlanner (0x98 bytes, table 0xda7464, 27 slots). Made by the COM director's factory (0x1fed50).
class cPathPlanner : public cIPathPlanner {
public:
    static constexpr uint32_t kSize = 0x98;

    static cIPathPlanner *__cdecl Create(); // 0x1fed50
    cPathPlanner();                         // 0x1fca70
    cPathPlanner(const cPathPlanner &) = delete;
    cPathPlanner &operator=(const cPathPlanner &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x203420
    uint32_t AddRef() override;                              // 1, 0x1fd780
    uint32_t Release() override;                             // 2, 0x203450
    void Init(float x, float y, float width, float height, int32_t firstLevel, int32_t levelCount, float cellSize,
              float unidentified) override;                              // 3, 0x1ff810
    void Shutdown() override;                                           // 4, 0x1fd840
    void Clear() override;                                              // 5, 0x1fd850
    void SetLevelRange(int32_t firstLevel, int32_t levelCount) override; // 6, 0x2036f0
    void ResizeLevels(int32_t firstLevel, int32_t levelCount) override;  // 7, 0x203ac0
    bool AddObstacle(uint32_t id, float left, float top, float right, float bottom, int32_t treeLevel, float cost,
                     int32_t level, uint32_t side, cCellEdgeCallback callback, cIGZUnknown *data,
                     bool setsLevel) override;                          // 8, 0x1fd6f0
    bool RemoveObstacle(uint32_t side, uint32_t id) override;           // 9, 0x2036a0
    bool HasObstacle(uint32_t side, uint32_t id) override;              // 10, 0x1fef90
    uint32_t AddPortal(uint32_t objectId, float x0, float y0, const cPortalSideWords *words0, float x1, float y1,
                       const cPortalSideWords *words1, float width, bool blocked,
                       cPortalBlockedCallback blockedCallback, cPortalClosedCallback closedCallback,
                       int32_t level) override;                         // 11, 0x1fd250
    bool AddPortalEdge(int32_t portalId, float left, float top, float right, float bottom, int32_t treeLevel,
                       float cost, int32_t level) override;             // 12, 0x1fd450
    bool AddPortalSideEdge(int32_t portalId, float left, float top, float right, float bottom, int32_t treeLevel,
                           float cost, int32_t level) override;         // 13, 0x1fd110
    bool RemovePortal(uint32_t objectId) override;                      // 14, 0x203470
    bool AddLink(uint32_t objectId, float x0, float y0, int32_t level0, float angle0, uint32_t extra0,
                 const cPortalSideWords *words0, float x1, float y1, int32_t level1, float angle1, uint32_t extra1,
                 const cPortalSideWords *words1, float width, bool blocked, bool marked,
                 cPortalBlockedCallback blockedCallback) override;      // 15, 0x1fd590
    bool RemoveLink(uint32_t objectId) override;                        // 16, 0x203660
    void Commit() override;                                             // 17, 0x203a10
    bool FindPath(const int16_t *objectId, cPathFilter *pathFilter, cPortalPointFilter *portalFilter,
                  const std::vector<RouteGoal> *starts, const float *goal, const std::vector<RouteGoal> *goals,
                  cIPath **path, int32_t *startIndex, uint32_t *goalIndex, uint32_t flags,
                  cIPathObstacleInfo **obstacles) override;             // 18, 0x201b40

    virtual bool IsLevelValid(int32_t level);                // 19, 0x1ffc40
    virtual cQuadTree *Tree(int32_t level);                  // 20, 0x1fef80: a jump to slot 26
    virtual cLinkEndList LinkEnds();                         // 21, 0x1fedc0: both ends of every link
    virtual void SetSummaryMode(bool summarize, bool leavesOnly); // 22, 0x203920: every tree's
    virtual ~cPathPlanner();                                 // 23: deleting 0x1fd0e0 (sized 0x98); complete 0x1fce40
    virtual void Relink();                                   // 24, 0x203a50
    // 25, 0x1ffc60: whether the segment is blocked on the tree of from's level (from and to: x, y, level).
    virtual bool SegmentBlocked(cSearchParams *params, const float *from, const float *to, float margin);
    virtual cQuadTree *TreeForLevel(int32_t level);          // 26, 0x203350: null outside the range

private:
    friend struct cPathPlannerTestAccess; // the differential tests call the private helpers on either side's planner

    using TreeRef = fx::CountedRef<cQuadTree>;
    using PortalRef = fx::CountedRef<cPortal>;
    using NodeRef = fx::CountedRef<cAStarGraphNode>;

    // Small helpers (each called only from the planner).
    static void __stdcall OrderRect(float *left, float *top, float *right, float *bottom); // 0x2041e0
    bool AddPortalEdgeOnSide(int32_t portalId, float left, float top, float right, float bottom, int32_t treeLevel,
                             float cost, int32_t level, uint32_t side); // the body of slots 12 and 13
    void BeginSearch();                    // 0x200ac0: busy, every tree locked
    void EndSearch();                      // 0x1fd990: the last search applies the pending link changes
    void FlushPending();                   // 0x1ff870
    void LinkAllTrees();                   // 0x1ffb30
    void StampTrees();                     // 0x2038d0
    void InvalidateAllCallbackEdges();     // 0x200bf0
    void InvalidateAllPortalCells();       // 0x200c30
    cQuadTreeCell *GoalCell(cAStarGoalNode *goal, const RouteGoal &target, cSearchParams *params); // in 0x201b40
    int32_t StartIndex(const std::vector<NodeRef> &startNodes); // 0x1fd790

    // The link and portal helpers (row WL-P1f2a).
    void StepAlongPortal(cPortal *portal, float *dx, float *dy);         // 0x203970
    void ConnectLink(cPortal *link);                                     // 0x200700
    NodeRef LinkEndNode(uint32_t key, const cPortalSide &side);          // in 0x200700
    void DisconnectLink(uint32_t objectId);                              // 0x1ff900
    void PrepareSearch(cSearchParams *params);                           // 0x1fec70
    void RefreshPortalNodes();                                           // 0x200b00
    void LinkPortalCells(cSearchParams *params);                         // 0x203ea0
    void RelinkPortals();                                                // 0x1ffb70
    void BuildObstacles(cSearchParams *params, cPathObstacleInfo *info); // 0x1fde50

    // Building the path from the search's closed nodes, then smoothing it (row WL-P1f2b; PathPlannerSmooth.cpp).
    void BuildPath(cSearchParams *params, cPath *path);                  // 0x1fe2a0
    void SubdivideBlocked(cSearchParams *params, cPath *path);           // 0x1feff0
    void DropCheapDetours(cSearchParams *params, cPath *path);           // 0x1fd9e0
    void CutCorners(cSearchParams *params, cPath *path, bool cut, bool subdivide); // 0x202a80
    void Relax(cSearchParams *params, cPath *path, float factor, bool checkBlocked); // 0x1ffcc0
    void RelaxByFacing(cSearchParams *params, cPath *path, float factor, bool checkBlocked); // 0x2001c0
    void BendToFacings(cSearchParams *params, cPath *path);              // 0x200c70

public:
    std::deque<TreeRef> mTrees;                       // +0x04: level mFirstLevel + i at i
    std::vector<PortalRef> mLinks;                    // +0x18
    std::vector<PortalRef> mPendingLinks;             // +0x24: made while a search ran
    std::vector<uint32_t> mPendingLinkRemovals;       // +0x30: object ids removed while a search ran
    std::map<int32_t, PortalRef> mPortals;            // +0x3c: by id
    int32_t mNextPortalId = 1;                        // +0x44: shared by portals and links
    std::map<uint32_t, NodeRef> mLinkEndNodes;        // +0x48: by a RouteGoal's linkEnd
    uint32_t mRefCount = 0;                           // +0x50
    float mX = 0.0f;                                  // +0x54
    float mY = 0.0f;                                  // +0x58
    float mWidth = 0.0f;                              // +0x5c
    float mHeight = 0.0f;                             // +0x60
    float mCellSize = 0.125f;                         // +0x64
    // +0x68: Init's last argument, handed on to each tree (cQuadTree::mUnidentified38) and read by nothing. The route
    // manager passes 1.
    float mUnidentified68 = 1.0f;
    int32_t mBusy = 0;                                // +0x6c: searches running
    int32_t mFirstLevel = 0;                          // +0x70
    cAStarSearch *mSearch = nullptr;                  // +0x74
    // +0x78: seeded by the constructor 0x1fca70 (from the clock, UINT32_MAX) and never drawn from.
    cRZRandom mRandom;
    // +0x84..+0x8f, unused: the constructor 0x1fca70 skips them and nothing touches them. The same 12 untouched bytes
    // follow the generator in cAStarSearch, cWorldTerrain and cTSCASSystem.
    uint32_t mUnused84[3] = {};
    cRZStopwatch *mSearchTimer = nullptr;             // +0x90: reset and started by each FindPath
    // +0x94: an unused stopwatch, made by the constructor 0x1fca70 (mode 5) and deleted by the destructor.
    cRZStopwatch *mUnidentified94 = nullptr;
};
static_assert(offsetof(cPathPlanner, mTrees) == 0x04 && offsetof(cPathPlanner, mLinks) == 0x18 &&
                  offsetof(cPathPlanner, mPendingLinks) == 0x24 && offsetof(cPathPlanner, mPendingLinkRemovals) == 0x30 &&
                  offsetof(cPathPlanner, mPortals) == 0x3c && offsetof(cPathPlanner, mNextPortalId) == 0x44 &&
                  offsetof(cPathPlanner, mLinkEndNodes) == 0x48 && offsetof(cPathPlanner, mRefCount) == 0x50 &&
                  offsetof(cPathPlanner, mX) == 0x54 && offsetof(cPathPlanner, mCellSize) == 0x64 &&
                  offsetof(cPathPlanner, mBusy) == 0x6c && offsetof(cPathPlanner, mSearch) == 0x74 &&
                  offsetof(cPathPlanner, mRandom) == 0x78 && offsetof(cPathPlanner, mSearchTimer) == 0x90 &&
                  sizeof(cPathPlanner) == cPathPlanner::kSize,
              "cPathPlanner layout");

} // namespace nPathPlanner
