#include "world/PathPlanner.h"

#include "gz/cFileParser.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cRZStopwatch.h"
#include "world/PathPlannerAStar.h"
#include "world/PathPlannerSearch.h"
#include "world/PathPlannerTree.h"

#include <bit>
#include <cmath>
#include <set>

namespace nPathPlanner {

namespace {
constexpr uint32_t kIidUnknown = 1;
// The stopwatches' mode (cRZStopwatch::Construct).
constexpr int32_t kStopwatchMode = 5;
// The flags FindPath adds when it only wants the obstacles: blocked portals cost instead of blocking, and 0x80.
constexpr uint32_t kObstacleSearchFlags = cSearchParams::kBlockedPortalsCost | 0x80;
// A goal cell this close to its border (in either direction) may be swapped for the neighbouring cell.
constexpr float kGoalBorderBand = 0.02f;
// How far past the border the goal is moved when it is.
constexpr float kGoalNudge = 0.001f;
// The level bits of a cell at level 1 and at level 2 (cQuadTreeCell::LevelBits).
constexpr uint32_t kLevel1Bits = 1u << cQuadTreeCell::kLevelShift;
constexpr uint32_t kLevel2Bits = 2u << cQuadTreeCell::kLevelShift;
// Costs above this are "cannot pass" (0xda7504, FLT_MAX / 2).
constexpr float kUnreachableCost = 1.7014117e38f;
// The side word the obstacle builder starts from (the image's .data word 0xff280c, never written): its key is 0.
constexpr uint32_t kInitialSideWord = 0x0000ffff;

// The obstacle key in a portal side's first word: its high half, sign-extended.
uint32_t ObstacleKey(uint32_t word) { return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(word >> 16))); }

// Whether the cell's level, after the search's level rules, makes it impassable (above level 1).
bool CellBlocks(cQuadTreeCell *cell) { return !(cell->mFlags & cQuadTreeCell::kLevelRuled) && cell->LevelBits() > kLevel1Bits; }

// The coordinate a goal at `value` moves to so that it lies just outside [low, high] on its nearer side. The
// comparisons are written so that a NaN goes the same way as in the image (to the low side, and is kept).
float NudgedOutside(float value, float low, float high)
{
    if (!(value >= (high + low) * 0.5f)) return low - kGoalNudge < value ? low - kGoalNudge : value;
    return high + kGoalNudge > value ? high + kGoalNudge : value;
}

// 1 when `value` lies well inside [low, high] or well outside it (no nudge along this axis), 0 when it lies within the
// band around either border.
int32_t FirstNudge(float value, float low, float high)
{
    return low - kGoalBorderBand > value || value > high + kGoalBorderBand ||
                   (value > low + kGoalBorderBand && high - kGoalBorderBand > value)
               ? 1
               : 0;
}
} // namespace

// ---- construction and the counted face ----

// 0x1fed50: the COM director's factory for class 0xbcb354af.
cIPathPlanner *__cdecl cPathPlanner::Create() { return new cPathPlanner; }

// 0x1fca70.
cPathPlanner::cPathPlanner()
{
    mRandom.ConstructAt(UINT32_MAX, 0x1fcb9e);
    mSearchTimer = (new cRZStopwatch)->Construct(kStopwatchMode);
    mUnidentified94 = (new cRZStopwatch)->Construct(kStopwatchMode);
    mSearch = new cAStarSearch;
}

// 0x1fce40.
cPathPlanner::~cPathPlanner()
{
    Clear();
    delete mSearchTimer;
    mSearchTimer = nullptr;
    delete mUnidentified94;
    mUnidentified94 = nullptr;
    delete mSearch;
    mSearch = nullptr;
}

// 0x203420: also answers the quad tree's second id (cQuadTree::kIidQuadTree2).
bool cPathPlanner::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIidUnknown && riid != kIid && riid != cQuadTree::kIidQuadTree2) return false;
    *ppv = this;
    AddRef();
    return true;
}

// 0x1fd780.
uint32_t cPathPlanner::AddRef() { return ++mRefCount; }

// 0x203450.
uint32_t cPathPlanner::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- levels ----

// 0x1ff810.
void cPathPlanner::Init(float x, float y, float width, float height, int32_t firstLevel, int32_t levelCount,
                        float cellSize, float unidentified)
{
    Clear();
    mX = x;
    mY = y;
    mWidth = width;
    mHeight = height;
    mCellSize = cellSize;
    mUnidentified68 = unidentified;
    SetLevelRange(firstLevel, levelCount);
}

// 0x1fd840: a jump to Clear.
void cPathPlanner::Shutdown() { cPathPlanner::Clear(); }

// 0x1fd850.
void cPathPlanner::Clear()
{
    if (mSearch) mSearch->Reset();
    for (auto &[key, node] : mLinkEndNodes) {
        if (node.Get()) node->UnlinkAll();
    }
    mLinkEndNodes.clear();
    for (PortalRef &link : mLinks) {
        if (link.Get()) link->DetachNodes();
    }
    mLinks.clear();
    for (auto &[id, portal] : mPortals) {
        if (portal.Get()) portal->DetachNodes();
    }
    mPortals.clear();
    for (PortalRef &link : mPendingLinks) {
        if (link.Get()) link->DetachNodes();
    }
    mPendingLinks.clear();
    mPendingLinkRemovals.clear();
    mTrees.clear();
}

// 0x2036f0.
void cPathPlanner::SetLevelRange(int32_t firstLevel, int32_t levelCount)
{
    mTrees.clear();
    mTrees.resize(levelCount);
    mFirstLevel = firstLevel;
    for (int32_t level = firstLevel; level < firstLevel + levelCount; ++level) {
        TreeRef &tree = mTrees[level - mFirstLevel];
        tree.Assign(new cQuadTree);
        tree->Init(this, mX, mY, mWidth, mHeight, mCellSize, mUnidentified68, level);
    }
    for (auto &[key, node] : mLinkEndNodes) {
        if (node.Get()) node->UnlinkAll();
    }
    mLinkEndNodes.clear();
    // ORIGINAL-BUG: unlike Clear, the portals and links are dropped without DetachNodes, so each one that has nodes
    // keeps itself and its nodes alive through their references to each other.
    mPendingLinks.clear();
    mPortals.clear();
    mLinks.clear();
    mPendingLinkRemovals.clear();
}

// 0x203ac0.
void cPathPlanner::ResizeLevels(int32_t firstLevel, int32_t levelCount)
{
    const int32_t oldFirst = mFirstLevel;
    const int32_t oldCount = static_cast<int32_t>(mTrees.size());
    if (firstLevel == oldFirst && levelCount == oldCount) return;

    auto makeTree = [this](int32_t level) {
        TreeRef tree;
        tree.Assign(new cQuadTree);
        tree->Init(this, mX, mY, mWidth, mHeight, mCellSize, mUnidentified68, level);
        return tree;
    };

    if (oldFirst < firstLevel) {
        // ORIGINAL-BUG: more levels dropped than there are trees pops an empty deque (0x203ac0); ours stops when it is
        // empty.
        for (int32_t i = 0; i < firstLevel - oldFirst && !mTrees.empty(); ++i) mTrees.pop_front();
    } else {
        for (int32_t level = oldFirst - 1; level >= firstLevel; --level) mTrees.push_front(makeTree(level));
    }

    const int32_t oldLast = oldFirst + oldCount - 1;
    const int32_t newLast = firstLevel + levelCount - 1;
    if (oldLast < newLast) {
        // ORIGINAL-BUG: the new levels start after the old range's end even when the front was trimmed past it, so a
        // range moved wholly upwards gets trees labelled with the wrong levels.
        for (int32_t level = oldFirst + oldCount; level <= newLast; ++level) mTrees.push_back(makeTree(level));
    } else if (newLast < oldLast) {
        for (int32_t i = 0; i < oldLast - newLast; ++i) mTrees.pop_back();
    }
    mFirstLevel = firstLevel;
}

// 0x1ffc40.
bool cPathPlanner::IsLevelValid(int32_t level)
{
    return mFirstLevel <= level && level < mFirstLevel + static_cast<int32_t>(mTrees.size());
}

// 0x1fef80: a jump to slot 26.
cQuadTree *cPathPlanner::Tree(int32_t level) { return TreeForLevel(level); }

// 0x203350.
cQuadTree *cPathPlanner::TreeForLevel(int32_t level)
{
    if (!IsLevelValid(level)) return nullptr;
    return mTrees[level - mFirstLevel].Get();
}

// 0x203920.
void cPathPlanner::SetSummaryMode(bool summarize, bool leavesOnly)
{
    for (TreeRef &tree : mTrees) tree->SetSummaryMode(summarize, leavesOnly);
}

// ---- obstacles ----

// 0x2041e0: the corners put in order (from the old values). On a tie or a NaN each corner keeps its own value.
void __stdcall cPathPlanner::OrderRect(float *left, float *top, float *right, float *bottom)
{
    const float l = *left, t = *top, r = *right, b = *bottom;
    *left = l > r ? r : l;
    *right = r > l ? r : l;
    *top = t > b ? b : t;
    *bottom = b > t ? b : t;
}

// 0x1fd6f0. A tree level outside the range adds nothing (the image dereferences the null tree).
bool cPathPlanner::AddObstacle(uint32_t id, float left, float top, float right, float bottom, int32_t treeLevel,
                               float cost, int32_t level, uint32_t side, cCellEdgeCallback callback,
                               cIGZUnknown *data, bool setsLevel)
{
    OrderRect(&left, &top, &right, &bottom);
    cQuadTree *tree = TreeForLevel(treeLevel);
    if (!tree) return false;
    return tree->AddEdge(left, top, right, bottom, cost, level, side, id, callback, data, setsLevel);
}

// 0x2036a0.
bool cPathPlanner::RemoveObstacle(uint32_t side, uint32_t id)
{
    bool removed = false;
    for (TreeRef &tree : mTrees) removed |= tree->RemoveEdge(side, id);
    return removed;
}

// 0x1fef90.
bool cPathPlanner::HasObstacle(uint32_t side, uint32_t id)
{
    for (TreeRef &tree : mTrees) {
        if (tree->EdgeCount(side, id)) return true;
    }
    return false;
}

// ---- portals and links ----

// 0x1fd250.
uint32_t cPathPlanner::AddPortal(uint32_t objectId, float x0, float y0, const cPortalSideWords *words0, float x1,
                                 float y1, const cPortalSideWords *words1, float width, bool blocked,
                                 cPortalBlockedCallback blockedCallback, cPortalClosedCallback closedCallback, int32_t level)
{
    if (mBusy) return 0;
    const float angle = static_cast<float>(std::atan2(static_cast<double>(y1 - y0), static_cast<double>(x1 - x0)));
    const int32_t id = mNextPortalId;
    mNextPortalId = static_cast<int32_t>(static_cast<uint32_t>(mNextPortalId) + 1u); // wraps like the image
    mPortals[id] = PortalRef(new cPortal(objectId, id, x0, y0, level, angle, 0, *words0, x1, y1, level, angle, 0,
                                         *words1, width, blocked, false, blockedCallback, closedCallback));
    return id;
}

// The body of 0x1fd450 (side 0) and 0x1fd110 (side 1). A tree level outside the range adds nothing (the image
// dereferences the null tree).
bool cPathPlanner::AddPortalEdgeOnSide(int32_t portalId, float left, float top, float right, float bottom,
                                       int32_t treeLevel, float cost, int32_t level, uint32_t side)
{
    if (mBusy || portalId == 0) return false;
    const auto found = mPortals.find(portalId);
    if (found == mPortals.end()) return false;
    cPortal *portal = found->second.Get();
    if (!portal) return false;
    OrderRect(&left, &top, &right, &bottom);
    cQuadTree *tree = TreeForLevel(treeLevel);
    if (!tree) return false;
    return tree->AddEdge(left, top, right, bottom, cost, level, side, portal->mObjectId, nullptr, portal, 0);
}

// 0x1fd450.
bool cPathPlanner::AddPortalEdge(int32_t portalId, float left, float top, float right, float bottom,
                                 int32_t treeLevel, float cost, int32_t level)
{
    return AddPortalEdgeOnSide(portalId, left, top, right, bottom, treeLevel, cost, level, 0);
}

// 0x1fd110.
bool cPathPlanner::AddPortalSideEdge(int32_t portalId, float left, float top, float right, float bottom,
                                     int32_t treeLevel, float cost, int32_t level)
{
    return AddPortalEdgeOnSide(portalId, left, top, right, bottom, treeLevel, cost, level, 1);
}

// 0x203470.
bool cPathPlanner::RemovePortal(uint32_t objectId)
{
    if (mBusy) return false;
    bool removed = false;
    for (TreeRef &tree : mTrees) {
        removed |= tree->RemoveEdge(0, objectId);
        removed |= tree->RemoveEdge(1, objectId);
    }

    std::vector<int32_t> ids;
    for (auto &[id, portal] : mPortals) {
        if (portal.Get() && portal->mObjectId == objectId) ids.push_back(id);
    }
    for (int32_t id : ids) {
        const auto found = mPortals.find(id);
        if (found == mPortals.end()) continue;
        const PortalRef portal = found->second;
        portal->DetachNodes();
        mPortals.erase(found);
    }
    return removed;
}

// 0x1fd590.
bool cPathPlanner::AddLink(uint32_t objectId, float x0, float y0, int32_t level0, float angle0, uint32_t extra0,
                           const cPortalSideWords *words0, float x1, float y1, int32_t level1, float angle1,
                           uint32_t extra1, const cPortalSideWords *words1, float width, bool blocked, bool marked,
                           cPortalBlockedCallback blockedCallback)
{
    const int32_t id = mNextPortalId;
    mNextPortalId = static_cast<int32_t>(static_cast<uint32_t>(mNextPortalId) + 1u); // wraps like the image
    const PortalRef link(new cPortal(objectId, id, x0, y0, level0, angle0, extra0, *words0, x1, y1, level1, angle1,
                                     extra1, *words1, width, blocked, marked, blockedCallback, 0));
    if (!mBusy) {
        ConnectLink(link.Get());
        mLinks.push_back(link);
    } else {
        mPendingLinks.push_back(link);
    }
    return true;
}

// 0x203660.
bool cPathPlanner::RemoveLink(uint32_t objectId)
{
    if (!mBusy) {
        DisconnectLink(objectId);
    } else {
        mPendingLinkRemovals.push_back(objectId);
    }
    return false;
}

// 0x1fedc0.
cLinkEndList cPathPlanner::LinkEnds()
{
    cLinkEndList ends;
    for (PortalRef &link : mLinks) {
        const cPortalSide &first = link->mSides[0];
        const cPortalSide &second = link->mSides[1];
        ends.push_back({first.x, first.y, static_cast<float>(first.mLevel), link->mOneWay ? 0 : 2});
        ends.push_back({second.x, second.y, static_cast<float>(second.mLevel), link->mOneWay ? 1 : 2});
    }
    return ends;
}

// ---- committing and relinking ----

// 0x203a10.
void cPathPlanner::Commit()
{
    Relink();
    for (TreeRef &tree : mTrees) {
        if (tree.Get()) tree->RefreshAllCaches();
    }
}

// 0x203a50.
void cPathPlanner::Relink()
{
    for (TreeRef &tree : mTrees) {
        tree->Lock();
        tree->Unlock();
    }
    RelinkPortals();
    LinkAllTrees();
}

// 0x1ffc60. A level outside the range is not blocked here (the image dereferences the null tree).
bool cPathPlanner::SegmentBlocked(cSearchParams *params, const float *from, const float *to, float margin)
{
    // The third word of `from` is read as an integer level, and the tree is asked with x and y swapped.
    cQuadTree *tree = TreeForLevel(std::bit_cast<int32_t>(from[2]));
    if (!tree) return false;
    return tree->SegmentBlocked(params, from[1], from[0], to[1], to[0], margin);
}

// 0x1ffb30.
void cPathPlanner::LinkAllTrees()
{
    for (TreeRef &tree : mTrees) tree->LinkAllCells();
}

// 0x2038d0: each tree learns the generation the next search will stamp.
void cPathPlanner::StampTrees()
{
    for (TreeRef &tree : mTrees) {
        tree->SetSearchGeneration(cAStarSearch::Generation() + 1);
    }
}

// 0x200bf0.
void cPathPlanner::InvalidateAllCallbackEdges()
{
    for (TreeRef &tree : mTrees) tree->InvalidateCallbackEdges();
}

// 0x200c30.
void cPathPlanner::InvalidateAllPortalCells()
{
    for (TreeRef &tree : mTrees) tree->InvalidatePortalCells();
}

// 0x200ac0.
void cPathPlanner::BeginSearch()
{
    ++mBusy;
    for (TreeRef &tree : mTrees) tree->Lock();
}

// 0x1fd990.
void cPathPlanner::EndSearch()
{
    --mBusy;
    for (TreeRef &tree : mTrees) tree->Unlock();
    if (mBusy == 0) FlushPending();
}

// 0x1ff870.
void cPathPlanner::FlushPending()
{
    for (PortalRef &link : mPendingLinks) {
        ConnectLink(link.Get());
        mLinks.push_back(link);
    }
    mPendingLinks.clear();
    // The size is read again each pass.
    for (size_t i = 0; i < mPendingLinkRemovals.size(); ++i) DisconnectLink(mPendingLinkRemovals[i]);
    mPendingLinkRemovals.clear();
}

// ---- the search ----

// 0x1fd790: the entry of startNodes the found path begins at, or -1. ORIGINAL-BUG: the closed list is not checked.
int32_t cPathPlanner::StartIndex(const std::vector<NodeRef> &startNodes)
{
    if (!mSearch || mSearch->mClosed->empty()) return -1;
    const NodeRef first = (*mSearch->mClosed)[0];
    for (size_t i = 0; i < startNodes.size(); ++i) {
        if (startNodes[i].Get() == first.Get()) return static_cast<int32_t>(i);
    }
    return -1;
}

// Part of 0x201b40: the cell a floor goal is linked to. A goal in a blocking cell, near its border, takes the first
// neighbouring cell (past the nearer border in x, in y, or in both) that does not block, and moves there unless its
// position is fixed. A level with no tree has no cell (the image dereferences the null tree).
cQuadTreeCell *cPathPlanner::GoalCell(cAStarGoalNode *goal, const RouteGoal &target, cSearchParams *params)
{
    cQuadTree *tree = TreeForLevel(target.level);
    cQuadTreeCell *cell = tree ? tree->CellAt(target.x, target.y) : nullptr;
    if (!cell) return nullptr;
    cell->ApplyLevelRules(params);
    if (!CellBlocks(cell)) return cell;

    const float size = cell->mSize;
    const float x = target.x;
    const float y = target.y;
    const float x0 = static_cast<float>(cell->mColumn) * size;
    const float y0 = static_cast<float>(cell->mRow) * size;
    const float x1 = static_cast<float>(cell->mColumn + 1) * size;
    const float y1 = static_cast<float>(cell->mRow + 1) * size;
    // Written as the image tests them, so a NaN coordinate passes both tests.
    const bool farFromCell = x0 - kGoalBorderBand > x || x > x1 + kGoalBorderBand || y0 - kGoalBorderBand > y ||
                             y > y1 + kGoalBorderBand;
    const bool wellInside = x > x0 + kGoalBorderBand && x1 - kGoalBorderBand > x && y > y0 + kGoalBorderBand &&
                            y1 - kGoalBorderBand > y;
    if (farFromCell || wellInside) return cell;

    // Index 0 nudges along the axis, 1 leaves it; both 1 is no move and is skipped.
    // ORIGINAL-BUG: the y index is not reset for the second x index, so after the first x index's pass the second only
    // tries the combinations its y index has not already passed.
    int32_t yi = FirstNudge(y, y0, y1);
    for (int32_t xi = FirstNudge(x, x0, x1); xi < 2; ++xi) {
        for (; yi < 2; ++yi) {
            if (xi == 1 && yi == 1) continue;
            const float nx = xi == 0 ? NudgedOutside(x, x0, x1) : x;
            const float ny = yi == 0 ? NudgedOutside(y, y0, y1) : y;
            cQuadTreeCell *neighbour = tree->CellAt(nx, ny);
            if (!neighbour) continue;
            neighbour->ApplyLevelRules(params);
            if (!CellBlocks(neighbour)) {
                if (!goal->mFixedPosition) {
                    goal->mX = nx;
                    goal->mY = ny;
                }
                return neighbour;
            }
        }
    }
    return cell;
}

// 0x201b40.
bool cPathPlanner::FindPath(const int16_t *objectId, cPathFilter *pathFilter, cPortalPointFilter *portalFilter,
                            const std::vector<RouteGoal> *starts, const float *goal,
                            const std::vector<RouteGoal> *goals, cIPath **path, int32_t *startIndex,
                            uint32_t *goalIndex, uint32_t flags, cIPathObstacleInfo **obstacles)
{
    if ((!path && !obstacles) || goals->empty() || starts->empty()) return false;

    cNoisyDistancePathHeuristic noisy;
    cDistancePathHeuristic distance;
    cSearchParams params;
    params.mObjectId = objectId;
    params.mPathFilter = pathFilter;
    params.mPortalFilter = portalFilter;
    params.mLevelLimit = 0;
    params.mFlags = flags;
    if (obstacles) {
        // Obstacles want the plain distance and every portal passable at a cost.
        params.mHeuristic = &distance;
        params.mFlags = flags | kObstacleSearchFlags;
    } else {
        params.mHeuristic = &noisy;
    }
    params.mPlanner = this;

    nGZCommandParser::ResetStopwatch(mSearchTimer);
    mSearchTimer->Start();
    BeginSearch();
    PrepareSearch(&params);
    InvalidateAllCallbackEdges();
    RefreshPortalNodes();
    InvalidateAllPortalCells();
    LinkPortalCells(&params);
    RelinkPortals();
    LinkAllTrees();
    if (!mSearch) {
        EndSearch();
        return false;
    }

    // The starts: a link end's node (made on first use), or a new start node linked with the floor cell under it.
    std::set<cAStarGraphNode *> startSet;
    std::vector<NodeRef> startNodes;
    uint32_t blockedStarts = 0;
    for (const RouteGoal &start : *starts) {
        if (start.linkEnd) {
            NodeRef &end = mLinkEndNodes[start.linkEnd];
            if (!end.Get()) end.Assign(new cAStarPortalNode(start.x, start.y, start.level, nullptr, false));
            if (end.Get()) {
                startSet.insert(end.Get());
                startNodes.push_back(end);
            }
            continue;
        }
        // A level with no tree has no cell (the image dereferences the null tree).
        cQuadTree *tree = TreeForLevel(start.level);
        const fx::CountedRef<cQuadTreeCell> cell(tree ? tree->CellAt(start.x, start.y) : nullptr);
        if (!cell.Get()) continue;
        if (!cell->mFixedPosition) {
            cell->mX = start.x;
            cell->mY = start.y;
        }
        const fx::CountedRef<cAStarStartNode> node(new cAStarStartNode(start.x, start.y, start.level));
        cell->AddNeighbor(node.Get());
        node->AddNeighbor(cell.Get());
        node->mCell = cell.Get();
        node->mAngle = start.angle;
        node->mWeight = start.startWeight;
        cell->ApplyLevelRules(&params);
        if (!(cell->mFlags & cQuadTreeCell::kLevelRuled) && cell->LevelBits() >= kLevel2Bits) ++blockedStarts;
        startSet.insert(node.Get());
        startNodes.push_back(NodeRef(node.Get()));
    }
    if (startNodes.empty()) {
        EndSearch();
        return false;
    }

    // The goals: new goal nodes, linked with a link end's node or with the floor cell they lie in.
    std::vector<NodeRef> goalNodes;
    for (size_t i = 0; i < goals->size(); ++i) {
        const RouteGoal &target = (*goals)[i];
        const fx::CountedRef<cAStarGoalNode> node(
            new cAStarGoalNode(target.x, target.y, target.level, static_cast<uint32_t>(i), target.priority));
        if (target.linkEnd) {
            cAStarGraphNode *end = mLinkEndNodes[target.linkEnd].Get();
            if (end) {
                end->AddNeighbor(node.Get());
                node->AddNeighbor(end);
            }
        } else {
            // A goal outside every cell stays unlinked (it is still a goal node, and cannot be reached).
            if (cQuadTreeCell *cell = GoalCell(node.Get(), target, &params)) {
                cell->AddNeighbor(node.Get());
                node->AddNeighbor(cell);
                node->mCell = cell;
            }
        }
        goalNodes.push_back(NodeRef(node.Get()));
    }

    // When every start lies in a blocking cell, the search may walk at the first start's level and estimates by plain
    // distance (to get out first).
    if (startNodes.size() <= blockedStarts) {
        if (cQuadTreeCell *cell = startNodes[0]->Cell()) {
            cell->ApplyLevelRules(&params);
            params.mLevelLimit = (cell->mFlags & cQuadTreeCell::kLevelRuled)
                                     ? 0
                                     : (cell->mFlags & cQuadTreeCell::kLevelMask) >> cQuadTreeCell::kLevelShift;
            params.mHeuristic = &distance;
        }
    }

    StampTrees();
    bool found = false;
    if (mSearch->Search(&params, startSet, goal, *goals)) {
        if (goalIndex) *goalIndex = mSearch->mGoalIndex;
        if (startIndex) *startIndex = StartIndex(startNodes);
        if (obstacles) {
            cIPathObstacleInfo *holder = nullptr;
            GZCOM()->GetClassObject(cPathObstacleInfo::kClassId, cIPathObstacleInfo::kIid, &holder);
            void *object = nullptr;
            if (holder) holder->QueryInterface(cPathObstacleInfo::kClassId, &object); // the image calls it unchecked
            auto *info = static_cast<cPathObstacleInfo *>(object);
            params.mFlags &= ~kObstacleSearchFlags;
            BuildObstacles(&params, info);
            *obstacles = holder;
            if (holder) holder->AddRef();
            if (info) info->Release();
            if (holder) holder->Release();
        }
        if (path) {
            cIPath *holder = nullptr;
            GZCOM()->GetClassObject(cPath::kClassId, cIPath::kIid, &holder);
            void *object = nullptr;
            if (holder) holder->QueryInterface(cPath::kClassId, &object); // the image calls it unchecked
            auto *built = static_cast<cPath *>(object);
            if (built) BuildPath(&params, built);
            *path = holder;
            if (holder) holder->AddRef();
            if (built) built->Release();
            if (holder) holder->Release();
        }
        found = true;
    }

    // The new start and goal nodes are unlinked from the graph (a link end's node stays).
    for (NodeRef &node : startNodes) {
        if (node.Get() && node->IsStart()) node->UnlinkAll();
    }
    for (NodeRef &node : goalNodes) {
        if (node.Get() && node->IsGoal()) node->UnlinkAll();
    }
    EndSearch();
    return found;
}

// ---- the link and portal helpers (row WL-P1f2a) ----

// 0x203970: one cell of the first side's tree along the portal's main axis, pointing from side 0 towards side 1 (the
// other axis 0). The tree is not checked.
void cPathPlanner::StepAlongPortal(cPortal *portal, float *dx, float *dy)
{
    const cPortalSide &first = portal->mSides[0];
    const cPortalSide &second = portal->mSides[1];
    const float ax = first.x - second.x;
    const float ay = first.y - second.y;
    const float cell = TreeForLevel(first.mLevel)->mCellSize;
    if (std::fabs(ax) > std::fabs(ay)) {
        *dx = ax > 0.0f ? -cell : cell;
        *dy = 0.0f;
    } else {
        *dx = 0.0f;
        *dy = ay > 0.0f ? -cell : cell;
    }
}

// 0x200700: the link's two portal nodes, each joined to its side's link end node (made on first use) when the side has
// one, and to each other; a one-way link is walked from side 0 to side 1 only.
void cPathPlanner::ConnectLink(cPortal *link)
{
    // The step is worked out and not used.
    float stepX;
    float stepY;
    StepAlongPortal(link, &stepX, &stepY);

    const cPortalSide &first = link->mSides[0];
    const cPortalSide &second = link->mSides[1];
    cAStarPortalNode *node0 = new cAStarPortalNode(first.x, first.y, first.mLevel, link, false);
    cAStarPortalNode *node1 = new cAStarPortalNode(second.x, second.y, second.mLevel, link, true);
    link->mNodes[0].Assign(node0);
    link->mNodes[1].Assign(node1);

    if (link->mLinkEnds[0]) {
        NodeRef end = LinkEndNode(link->mLinkEnds[0], first);
        end->AddNeighbor(node0);
        if (!link->IsOneWay()) node0->AddNeighbor(end.Get());
    }
    if (link->mLinkEnds[1]) {
        NodeRef end = LinkEndNode(link->mLinkEnds[1], second);
        node1->AddNeighbor(end.Get());
        if (!link->IsOneWay()) end->AddNeighbor(node1);
    }
    node0->AddNeighbor(node1);
    if (!link->IsOneWay()) node1->AddNeighbor(node0);
    link->mChanged = true;
}

// Part of 0x200700: the link end's node, made at the side's point on first use; an existing one moves to the point
// (unless its position is fixed) and takes the side's level.
cPathPlanner::NodeRef cPathPlanner::LinkEndNode(uint32_t key, const cPortalSide &side)
{
    NodeRef end = mLinkEndNodes[key];
    if (!end.Get()) {
        end.Assign(new cAStarPortalNode(side.x, side.y, side.mLevel, nullptr, false));
        mLinkEndNodes[key] = end;
    } else {
        if (!end->mFixedPosition) {
            end->mX = side.x;
            end->mY = side.y;
        }
        end->SetLevel(side.mLevel);
    }
    return end;
}

// 0x1ff900: the object's links leave the list, and their nodes are detached.
void cPathPlanner::DisconnectLink(uint32_t objectId)
{
    std::vector<PortalRef> kept;
    std::vector<PortalRef> removed;
    for (PortalRef &link : mLinks) {
        if (link->mObjectId == objectId) {
            removed.push_back(link);
        } else {
            kept.push_back(link);
        }
    }
    mLinks = kept;
    for (PortalRef &link : removed) link->DetachNodes();
}

// 0x1fec70: each portal's sides closed as its closed callback answers (1: side 0 only, 2: side 1 only, 0: neither,
// anything else: both).
void cPathPlanner::PrepareSearch(cSearchParams *params)
{
    for (auto &[id, portal] : mPortals) {
        if (!portal.Get()) continue;
        const uint32_t closed = portal->ClosedSides(params);
        portal->SetClosed(0, closed != 0 && closed != 2);
        portal->SetClosed(1, closed != 0 && closed != 1);
    }
}

// 0x200b00: every link's and portal's blocked answers are asked again, where a callback gives them.
void cPathPlanner::RefreshPortalNodes()
{
    for (size_t i = mLinks.size(); i-- > 0;) {
        cPortal *link = mLinks[i].Get();
        if (link && link->mBlockedCallback) link->MarkStale();
    }
    for (auto &[id, portal] : mPortals) {
        if (portal.Get() && portal->mBlockedCallback) portal->MarkStale();
    }
}

// 0x203ea0: the portal point filter learns the searching object, then each link's nodes move to its points.
void cPathPlanner::LinkPortalCells(cSearchParams *params)
{
    if (params && params->mPortalFilter) params->mPortalFilter->SetObject(params->mObjectId);
    for (size_t i = mLinks.size(); i-- > 0;) {
        if (cPortal *link = mLinks[i].Get()) link->MoveNodesToPoints(params);
    }
}

// 0x1ffb70: each changed link's nodes that stand on a tree (no link end) are linked into their level's tree, which is
// not checked.
void cPathPlanner::RelinkPortals()
{
    for (size_t i = mLinks.size(); i-- > 0;) {
        cPortal *link = mLinks[i].Get();
        if (!link || !link->mChanged) continue;
        for (int side = 0; side < 2; ++side) {
            if (link->mNodes[side].Get() && !link->mLinkEnds[side]) {
                TreeForLevel(link->mSides[side].mLevel)->LinkNode(link->mNodes[side].Get());
            }
        }
        link->mChanged = false;
    }
}

// 0x1fde50: the obstacles along the found path. A step through a blocked link (two nodes of one portal in a row)
// reports the link's previous key; a step across a portal on a cell's first side-0 edge that cannot be passed reports
// the key of the side it is crossed from; every other cell the path enters reports its own blocking edges.
void cPathPlanner::BuildObstacles(cSearchParams *params, cPathObstacleInfo *info)
{
    if (!mSearch) return;
    NodeRef current;
    NodeRef prev;
    fx::CountedRef<cAStarPortalNode> portalNode;
    fx::CountedRef<cAStarPortalNode> prevPortalNode;
    cQuadTreeCell *lastCell = nullptr;
    uint32_t pendingWord = kInitialSideWord;
    for (const NodeRef &step : *mSearch->mClosed) {
        prev = current;
        prevPortalNode = portalNode;
        current = step;
        portalNode.Reset();
        void *asPortal = nullptr;
        current->QueryInterface(cAStarPortalNode::kIid, &asPortal);
        portalNode.Adopt(static_cast<cAStarPortalNode *>(asPortal));

        if (portalNode.Get() && portalNode->IsPortal() && portalNode->SideWords()) {
            const uint32_t word = portalNode->SideWords()->mFirst;
            if (prevPortalNode.Get() && prevPortalNode->mPortal.Get() == portalNode->mPortal.Get() &&
                portalNode->IsBlockedFromHere(params)) {
                info->AddObstacle(0, ObstacleKey(pendingWord));
            }
            pendingWord = word;
        }

        cQuadTreeCell *cell = current->Cell();
        if (!cell) continue;
        float cost = 0.0f;
        if (cell->HasSide0Edge()) {
            if (prev.Get() && cell->CrossesPortal(params, prev->mX, prev->mY, current->mX, current->mY, &cost, nullptr,
                                                  nullptr) &&
                cost > kUnreachableCost) {
                PortalRef edge;
                if (cell->FindPortalEdge(edge.Address(), nullptr)) {
                    const uint16_t side = edge->SideOf(prev->mX, prev->mY);
                    info->AddObstacle(0, ObstacleKey(edge->mSideWords[side == 0 ? 0 : 1].mFirst));
                }
            }
        } else {
            cQuadTreeCell *prevCell = prev.Get() ? prev->Cell() : nullptr;
            if (prevCell && prevCell->HasSide0Edge() &&
                prevCell->CrossesPortal(params, prev->mX, prev->mY, current->mX, current->mY, &cost, nullptr,
                                        nullptr) &&
                cost > kUnreachableCost) {
                PortalRef edge;
                if (prevCell->FindPortalEdge(edge.Address(), nullptr)) {
                    // Walking out of the portal's cell, the far side is the one crossed from.
                    const uint16_t side = edge->SideOf(prev->mX, prev->mY);
                    info->AddObstacle(0, ObstacleKey(edge->mSideWords[side == 0 ? 1 : 0].mFirst));
                }
            }
            if (cell != lastCell) {
                lastCell = cell;
                lastCell->ReportObstacles(params, info);
            }
        }
    }
}

} // namespace nPathPlanner
