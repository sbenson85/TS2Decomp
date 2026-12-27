// The path planner's path builder (row WL-P1f2b): cPathPlanner::BuildPath turns the search's closed nodes into path
// points, then six passes smooth them. RVAs are 1.18.0.187.
//
// Every distance is the float length of the float difference; the passes' angles go through the double library
// functions and back to float, as the image's do.

#include "world/PathHeuristics.h"
#include "world/PathPlanner.h"
#include "world/PathPlannerAStar.h"
#include "world/PathPlannerPath.h"
#include "world/PathPlannerQuadTree.h"
#include "world/PathPlannerSearch.h"
#include "world/PathPlannerTree.h"

#include <cmath>
#include <vector>

namespace nPathPlanner {

namespace {

using Points = std::vector<cPathPoint>;

// Points closer than this on both axes to the previous portal node or the next node are the same place.
constexpr float kSamePlace = 0.0001f;
// The margin the passes keep from blocking leaves when they test a straight walk.
constexpr float kWalkMargin = 0.04f;
// The tighter margin of corner cutting.
constexpr float kCutMargin = 0.01f;
// How far apart SubdivideBlocked's points along a blocked step are.
constexpr float kSubdivideStep = 0.125f;
// How far SubdivideBlocked keeps its points from a portal point.
constexpr float kPortalKeepOut = 0.1f;
// The radius a moved point is pushed out of blocking leaves by.
constexpr float kPushOutRadius = 0.0625f;
// Points nearer each other than this are bunched (dropped or cut).
constexpr float kBunched = 0.1f;
// CutCorners' subdivision splits steps longer than this.
constexpr float kLongStep = 0.5f;
// A move shorter than this is not worth making.
constexpr float kMinMove = 0.0025f;
// Costs at or above this cannot be walked (FLT_MAX / 2, the planner's unreachable cost).
constexpr float kUnreachableCost = 1.7014117e38f;
// What a dropped point must save beyond its cost to be dropped.
constexpr float kDetourSlack = 0.5f;
// BendToFacings: a facing's pull keeps this share per unit walked, unless the path filter keeps a clearance.
constexpr float kDefaultFade = 0.35f;
// ... is followed while it is above this ...
constexpr float kMinPull = 0.01f;
// ... and counted while it is above this.
constexpr float kMinWeight = 0.001f;
// The pull of a facing the path filter snapped (leaving a portal or the start).
constexpr float kSnappedPull = 0.2f;
// A blocked bend is retried roughly a third of the way (exact float constants from 0x200c70).
constexpr float kRetryNew = 0.3334f;
constexpr float kRetryOld = 0.6666f;
// The passes BuildPath runs.
constexpr float kRelaxFactor = 0.45f;
constexpr int kRelaxRounds = 8;
constexpr float kFacingRelaxFactor = 0.325f;
constexpr int kFacingRelaxRounds = 2;
// SubdivideBlocked's merge and CutCorners' cut repeat at most this often.
constexpr int kMaxRounds = 5;
constexpr float kPi = 3.14159265358979f;

float Distance(float ax, float ay, float bx, float by)
{
    const float dx = ax - bx;
    const float dy = ay - by;
    return std::sqrt(dx * dx + dy * dy);
}

float Distance(const cPathPoint &a, const cPathPoint &b) { return Distance(a.x, a.y, b.x, b.y); }

float Cos(float angle) { return static_cast<float>(std::cos(static_cast<double>(angle))); }
float Sin(float angle) { return static_cast<float>(std::sin(static_cast<double>(angle))); }

bool IsFirstOrLast(size_t i, size_t count) { return i == 0 || i == count - 1; }

// Portal, start and goal points: the passes that move points leave them where they are.
bool IsAnchored(const cPathPoint &p)
{
    return p.mKind == cPathPoint::kPortalEntry || p.mKind == cPathPoint::kPortalExit ||
           p.mKind == cPathPoint::kGoal || p.mKind == cPathPoint::kStart;
}

// ... and edge crossings too, for the passes that drop points.
bool IsKept(const cPathPoint &p)
{
    return IsAnchored(p) || p.mKind == cPathPoint::kEdgeCrossing || p.mKind == cPathPoint::kEdgeMidpoint;
}

fx::CountedRef<cAStarPortalNode> AsPortalNode(cAStarGraphNode *node)
{
    fx::CountedRef<cAStarPortalNode> result;
    void *asPortal = nullptr;
    node->QueryInterface(cAStarPortalNode::kIid, &asPortal);
    result.Adopt(static_cast<cAStarPortalNode *>(asPortal));
    return result;
}

} // namespace

// 0x20cc70: the facing through the node's portal side; turned around when the node's parent is one of the portal's
// own nodes (the walk crosses the portal rather than arriving at it). No angle without a portal.
float cAStarPortalNode::PortalAngle()
{
    if (!mPortal.Get()) return cPathPoint::kNoAngle;
    float angle = mPortal->mSides[mSide ? 1 : 0].mAngle;
    if (mParent.Get()) {
        fx::CountedRef<cAStarPortalNode> parent = AsPortalNode(mParent.Get());
        if (parent.Get() == mPortal->mNodes[0].Get() || parent.Get() == mPortal->mNodes[1].Get()) angle += kPi;
    }
    return angle;
}

// 0x1fe2a0: the path through the search's closed nodes, one point per node. A portal node shared with the node before
// or after becomes the portal's exit or entry (with the portal's facing); the start and goal nodes keep their kinds;
// a cell node on a portal edge whose side changes from the last such node's becomes an edge crossing and a midpoint
// towards the next node. Plain points at the previous portal node's place, or at a next portal node's, are dropped.
// Then the smoothing passes run, in this order.
void cPathPlanner::BuildPath(cSearchParams *params, cPath *path)
{
    path->Clear();
    if (!mSearch) return;

    const std::vector<NodeRef> &closed = *mSearch->mClosed;
    fx::CountedRef<cAStarPortalNode> portalNode;
    fx::CountedRef<cAStarPortalNode> prevPortalNode;
    PortalRef lastPortal;    // the portal edge the last cell node lay on
    uint16_t lastPortalId = 0;
    uint32_t lastSide = UINT32_MAX;
    PortalRef edgePortal;

    for (auto it = closed.begin(); it != closed.end(); ++it) {
        cAStarGraphNode *node = it->Get();
        cAStarGraphNode *next = (it + 1 != closed.end()) ? (it + 1)->Get() : nullptr;
        prevPortalNode = portalNode;
        portalNode = AsPortalNode(node);
        if (node->IsDetached() || node->IsOffGrid()) continue;

        float angle = cPathPoint::kNoAngle;
        float weight = 1.0f;
        cPortalSideWords sideWords{cPathPoint::kNoSideWord, 0};
        cPathPoint::eKind kind = cPathPoint::kNormal;
        bool dedupe = true;

        if (portalNode.Get()) {
            if (portalNode->IsPortal() && portalNode->SideWords()) {
                sideWords = *portalNode->SideWords();
                if (prevPortalNode.Get() && prevPortalNode->mPortal.Get() == portalNode->mPortal.Get()) {
                    kind = cPathPoint::kPortalExit;
                    angle = portalNode->PortalAngle();
                } else if (next) {
                    fx::CountedRef<cAStarPortalNode> nextPortalNode = AsPortalNode(next);
                    if (nextPortalNode.Get() && nextPortalNode->mPortal.Get() == portalNode->mPortal.Get()) {
                        kind = cPathPoint::kPortalEntry;
                        angle = portalNode->PortalAngle();
                    }
                }
            }
            dedupe = kind == cPathPoint::kNormal;
        } else if (node->IsStart()) {
            kind = cPathPoint::kStart;
            dedupe = false;
            void *asStart = nullptr;
            node->QueryInterface(cAStarStartNode::kIid, &asStart);
            fx::CountedRef<cAStarStartNode> start;
            start.Adopt(static_cast<cAStarStartNode *>(asStart));
            if (start.Get()) {
                angle = start->Angle();
                weight = start->Weight();
            } else {
                angle = cPathPoint::kNoAngle;
            }
        } else if (node->IsGoal()) {
            kind = cPathPoint::kGoal;
            dedupe = false;
        } else if (node->Cell() && node->Cell()->HasSide0Edge()) {
            edgePortal.Reset();
            if (node->Cell()->FindPortalEdge(edgePortal.Address(), nullptr)) {
                const uint32_t side = edgePortal->SideOf(node->mX, node->mY);
                const uint16_t id = static_cast<uint16_t>(edgePortal->mObjectId);
                if (id != lastPortalId || lastSide != side) {
                    if (lastPortal.Get() && lastPortal->mObjectId == edgePortal->mObjectId && lastSide != side) {
                        // The walk changes sides of the edge: the side left at the node, the side entered half way
                        // to the next node. (A node on an edge is never the search's last, so `next` is there.)
                        cPathPoint crossing;
                        crossing.x = node->mX;
                        crossing.y = node->mY;
                        crossing.mLevel = node->Level();
                        crossing.mCost = node->mCost;
                        crossing.mUnidentified18[0] = crossing.mUnidentified18[2] = crossing.x;
                        crossing.mUnidentified18[1] = crossing.mUnidentified18[3] = crossing.y;
                        crossing.mKind = cPathPoint::kEdgeCrossing;
                        crossing.mSideWords = edgePortal->mSideWords[lastSide ? 1 : 0];
                        path->AddPoint(crossing);

                        cPathPoint midpoint = crossing;
                        midpoint.x = static_cast<float>(static_cast<double>(next->mX) * 0.5 +
                                                        static_cast<double>(node->mX) * 0.5);
                        midpoint.y = next->mY * 0.5f + node->mY * 0.5f;
                        midpoint.mLevel = node->Level();
                        midpoint.mUnidentified18[0] = midpoint.mUnidentified18[2] = midpoint.x;
                        midpoint.mUnidentified18[1] = midpoint.mUnidentified18[3] = midpoint.y;
                        midpoint.mKind = cPathPoint::kEdgeMidpoint;
                        midpoint.mSideWords = edgePortal->mSideWords[lastSide ? 0 : 1];
                        path->AddPoint(midpoint);

                        lastPortalId = id;
                        lastPortal = edgePortal;
                        lastSide = side;
                        continue;
                    }
                    lastPortalId = id;
                    lastPortal = edgePortal;
                    lastSide = side;
                }
            } else {
                lastPortalId = 0;
            }
        }

        if (dedupe) {
            if (prevPortalNode.Get() && std::fabs(node->mX - prevPortalNode->mX) < kSamePlace &&
                std::fabs(node->mY - prevPortalNode->mY) < kSamePlace)
                continue;
            if (next && next->IsPortal() && std::fabs(node->mX - next->mX) < kSamePlace &&
                std::fabs(node->mY - next->mY) < kSamePlace)
                continue;
        }

        cPathPoint point;
        point.x = node->mX;
        point.y = node->mY;
        point.mLevel = node->Level();
        point.mCost = node->mCost;
        point.mAngle = angle;
        point.mWeight = weight;
        point.mUnidentified18[0] = point.mUnidentified18[2] = point.x;
        point.mUnidentified18[1] = point.mUnidentified18[3] = point.y;
        point.mKind = kind;
        point.mSideWords = sideWords;
        path->AddPoint(point);
    }

    if (params && params->mPathFilter) params->mPathFilter->SetObject(params->mObjectId);
    SubdivideBlocked(params, path);
    DropCheapDetours(params, path);
    CutCorners(params, path, false, true);
    for (int round = 0; round < kRelaxRounds; ++round) Relax(params, path, kRelaxFactor, false);
    BendToFacings(params, path);
    for (int round = 0; round < kFacingRelaxRounds; ++round) RelaxByFacing(params, path, kFacingRelaxFactor, true);
}

// 0x1feff0: a step whose straight walk is blocked gets points every eighth of a unit along it, each pushed out of the
// blocking leaves; non-anchored points after the first (other than portal exits) are pushed out too. Then, up to five
// rounds, a plain point bunched up with both neighbours is dropped where the walk past it is clear.
// Precondition: every point's level has a quadtree (TreeForLevel(p.mLevel) != nullptr).
// Note: the image's kPortalKeepOut (0.1) clamp below is inert because kPortalKeepOut < kSubdivideStep (0.125), so
// `from` and `to` always stay at `step` and `1 - step`; kept to preserve the original's structure.
void cPathPlanner::SubdivideBlocked(cSearchParams *params, cPath *path)
{
    Points &points = path->mPoints;
    if (points.size() <= 1) return;

    Points out;
    for (size_t i = 0; i < points.size(); ++i) {
        cPathPoint p = points[i];
        cQuadTree *tree = TreeForLevel(p.mLevel);
        if (i != 0 && p.mKind != cPathPoint::kPortalExit) {
            const cPathPoint &prev = points[i - 1];
            if (tree->SegmentBlocked(params, p.x, p.y, prev.x, prev.y, kWalkMargin)) {
                const float length = Distance(p, prev);
                const float step = kSubdivideStep / length;
                if (step <= 0.5f) {
                    float from = step;
                    float to = 1.0f - step;
                    if (prev.mKind == cPathPoint::kPortalExit) {
                        const float keepOut = kPortalKeepOut / length;
                        from = keepOut > step ? keepOut : step;
                    }
                    if (p.mKind == cPathPoint::kPortalEntry) {
                        const float keepOut = 1.0f - kPortalKeepOut / length;
                        to = keepOut < 1.0f - step ? keepOut : 1.0f - step;
                    }
                    cPathPoint added = p;
                    added.mAngle = cPathPoint::kNoAngle;
                    added.mKind = cPathPoint::kNormal;
                    for (float t = from; to > t; t += step) {
                        added.x = (1.0f - t) * prev.x + t * p.x;
                        added.y = (1.0f - t) * prev.y + t * p.y;
                        tree->PushOut(params, added.x, added.y, &added.x, &added.y, kPushOutRadius);
                        out.push_back(added);
                    }
                }
            }
            if (i != points.size() - 1 && !IsAnchored(p))
                tree->PushOut(params, p.x, p.y, &p.x, &p.y, kPushOutRadius);
        }
        out.push_back(p);
    }
    points = out;

    cPathPoint last;
    for (int round = 0; round < kMaxRounds;) {
        bool changed = false;
        out.clear();
        ++round;
        for (size_t i = 0; i < points.size(); ++i) {
            const cPathPoint &p = points[i];
            if (!IsFirstOrLast(i, points.size()) && !IsKept(p)) {
                const cPathPoint &next = points[i + 1];
                if (Distance(p, last) <= kBunched && Distance(next, p) <= kBunched &&
                    !TreeForLevel(p.mLevel)->SegmentBlocked(params, last.x, last.y, next.x, next.y, kWalkMargin)) {
                    changed = true;
                    continue;
                }
            }
            out.push_back(p);
            last = p;
        }
        points = out;
        if (!changed) break;
    }
}

// 0x1fd9e0: drops plain points the walk can skip for no more than they save (or that sit within a tenth of a unit
// of the last kept point). A dropped point's saving is carried into the costs of the points after it.
void cPathPlanner::DropCheapDetours(cSearchParams *params, cPath *path)
{
    Points &points = path->mPoints;
    if (points.size() <= 2) return;

    Points out;
    float carried = 0.0f;
    float pending = 0.0f;
    cPathPoint last;      // the last point kept, with its carried cost
    cPathPoint lastPlain; // ... unadjusted (for fixed points — endpoints, portals, crossings, midpoints — adjusted)
    for (size_t i = 0; i < points.size(); ++i) {
        cPathPoint p = points[i];
        const bool fixed = IsFirstOrLast(i, points.size()) || IsKept(p);
        if (!fixed) {
            const cPathPoint &next = points[i + 1];
            const float cost = TreeForLevel(p.mLevel)->PathCost(params, last.x, last.y, next.x, next.y);
            if (kUnreachableCost > cost &&
                (next.mCost - lastPlain.mCost > cost - kDetourSlack || kBunched > Distance(last, p))) {
                // Overwrite (not +=): each skipped point replaces the shortcut from `last` directly to `next`.
                pending = cost - (next.mCost - last.mCost);
                continue;
            }
        }
        carried += pending;
        pending = 0.0f;
        p.mCost += carried;
        out.push_back(p);
        last = p;
        lastPlain = fixed ? p : points[i];
    }
    points = out;
}

// 0x202a80: with `cut`, up to five rounds of moving plain points towards their nearer bunched neighbour (or dropping
// them where both neighbours are close and the walk past is clear); with `subdivide`, then splitting every step
// longer than half a unit on one level until none is left.
void cPathPlanner::CutCorners(cSearchParams *params, cPath *path, bool cut, bool subdivide)
{
    Points &points = path->mPoints;
    Points out;
    if (cut && points.size() > 2) {
        cPathPoint last;
        for (int round = 0; round < kMaxRounds;) {
            bool changed = false;
            out.clear();
            ++round;
            for (size_t i = 0; i < points.size(); ++i) {
                cPathPoint p = points[i];
                if (IsFirstOrLast(i, points.size()) || IsAnchored(p)) {
                    out.push_back(p);
                    last = p;
                    continue;
                }
                const cPathPoint &next = points[i + 1];
                cQuadTree *tree = TreeForLevel(p.mLevel);
                const float toLast = Distance(p, last);
                const float toNext = Distance(next, p);
                bool cutHere;
                if (!(toLast <= kBunched)) {
                    cutHere = toNext <= kBunched;
                } else if (!(toNext <= kBunched)) {
                    cutHere = true;
                } else if (tree->SegmentBlocked(params, last.x, last.y, next.x, next.y, kCutMargin)) {
                    cutHere = true;
                } else {
                    changed = true;
                    continue;
                }
                if (cutHere) {
                    float t = 0.5f;
                    float qx;
                    float qy;
                    if (toNext > toLast) {
                        if (toNext > 1.0f) t = 0.5f / toNext;
                        qx = (1.0f - t) * p.x + t * next.x;
                        qy = (1.0f - t) * p.y + t * next.y;
                    } else {
                        if (toLast > 1.0f) t = 0.5f / toLast;
                        qx = (1.0f - t) * p.x + t * last.x;
                        qy = (1.0f - t) * p.y + t * last.y;
                    }
                    if (!tree->SegmentBlocked(params, last.x, last.y, qx, qy, kCutMargin) &&
                        !tree->SegmentBlocked(params, next.x, next.y, qx, qy, kCutMargin)) {
                        p.x = qx;
                        p.y = qy;
                        changed = true;
                    }
                }
                out.push_back(p);
                last = p;
            }
            points = out;
            if (!changed) break;
        }
    }

    if (subdivide && points.size() >= 2) {
        bool changed;
        do {
            changed = false;
            out.clear();
            cPathPoint last;
            for (size_t i = 0; i < points.size(); ++i) {
                const cPathPoint &p = points[i];
                if (i != 0 && p.mKind != cPathPoint::kPortalExit && p.mLevel == last.mLevel &&
                    Distance(p, last) > kLongStep) {
                    cPathPoint mid = p;
                    mid.x = (last.x + p.x) * 0.5f;
                    mid.y = (last.y + p.y) * 0.5f;
                    mid.mAngle = cPathPoint::kNoAngle;
                    mid.mKind = cPathPoint::kNormal;
                    out.push_back(mid);
                    changed = true;
                }
                out.push_back(p);
                last = p;
            }
            points = out;
        } while (changed);
    }
}

namespace {

// Whether a plain point may move to (x, y): the walks from the last point there and on to the next are clear (or, by
// cost, uniform).
bool MoveIsClear(cQuadTree *tree, cSearchParams *params, const cPathPoint &last, float x, float y,
                 const cPathPoint &next, bool checkBlocked)
{
    if (!checkBlocked) {
        return tree->SegmentUniformCost(params, last.x, last.y, x, y, kWalkMargin, nullptr) &&
               tree->SegmentUniformCost(params, x, y, next.x, next.y, kWalkMargin, nullptr);
    }
    return !tree->SegmentBlocked(params, last.x, last.y, x, y, kWalkMargin) &&
           !tree->SegmentBlocked(params, x, y, next.x, next.y, kWalkMargin);
}

} // namespace

// 0x1ffcc0: each plain point moves `factor` of the way towards the middle of its neighbours (as they were), where the
// move is worth making and clear.
void cPathPlanner::Relax(cSearchParams *params, cPath *path, float factor, bool checkBlocked)
{
    Points &points = path->mPoints;
    if (points.size() <= 2) return;

    Points out;
    cPathPoint last;
    for (size_t i = 0; i < points.size(); ++i) {
        cPathPoint p = points[i];
        if (!IsFirstOrLast(i, points.size()) && !IsAnchored(p)) {
            const cPathPoint &prev = points[i - 1];
            const cPathPoint &next = points[i + 1];
            const float x = ((next.x + prev.x) * 0.5f - p.x) * factor + p.x;
            const float y = ((next.y + prev.y) * 0.5f - p.y) * factor + p.y;
            if (Distance(x, y, p.x, p.y) > kMinMove &&
                MoveIsClear(TreeForLevel(p.mLevel), params, last, x, y, next, checkBlocked)) {
                p.x = x;
                p.y = y;
            }
        }
        out.push_back(p);
        last = p;
    }
    points = out;
}

// 0x2001c0: as Relax, the factor shrunk by the stronger facing pull on the point (BendToFacings' weights).
void cPathPlanner::RelaxByFacing(cSearchParams *params, cPath *path, float factor, bool checkBlocked)
{
    Points &points = path->mPoints;
    if (points.size() <= 2) return;

    Points out;
    cPathPoint last;
    for (size_t i = 0; i < points.size(); ++i) {
        cPathPoint p = points[i];
        if (!IsFirstOrLast(i, points.size()) && !IsAnchored(p)) {
            const float pull = p.mBackwardWeight > p.mForwardWeight ? p.mBackwardWeight : p.mForwardWeight;
            const float share = (1.0f - pull) * factor;
            if (share > 0.0f) {
                const cPathPoint &prev = points[i - 1];
                const cPathPoint &next = points[i + 1];
                const float x = ((next.x + prev.x) * 0.5f - p.x) * share + p.x;
                const float y = ((next.y + prev.y) * 0.5f - p.y) * share + p.y;
                if (Distance(x, y, p.x, p.y) > kMinMove &&
                    MoveIsClear(TreeForLevel(p.mLevel), params, last, x, y, next, checkBlocked)) {
                    p.x = x;
                    p.y = y;
                }
            }
        }
        out.push_back(p);
        last = p;
    }
    points = out;
}

// 0x200c70: the start's and portal exits' facings pull the plain points after them along the facing (forward), the
// portal entries' and goal's facings the points before them (backward); a pull fades by the clearance share (0.35
// without a filter) per unit walked. Where the path filter restricts turns, a facing-less start or portal takes the
// filter's snap of the direction to its neighbour. Each plain point then moves to its pulls' weighted middle where
// that is clear, or a third of the way there.
void cPathPlanner::BendToFacings(cSearchParams *params, cPath *path)
{
    cPathFilter *filter = params ? params->mPathFilter : nullptr;
    const float fade = filter ? filter->Clearance() : kDefaultFade;
    Points &points = path->mPoints;
    const size_t count = points.size();
    if (count < 3) return;
    const bool restricted = filter && filter->IsRestricted();

    float dirX = 0.0f;
    float dirY = 0.0f;
    float anchorX = 0.0f;
    float anchorY = 0.0f;
    float pull = 0.0f;

    // Forward: the facings behind.
    Points forward;
    for (size_t i = 0; i < count; ++i) {
        cPathPoint p = points[i];
        if (!IsFirstOrLast(i, count) && !IsAnchored(p)) {
            const cPathPoint &prev = points[i - 1];
            if (pull > kMinPull) {
                pull *= static_cast<float>(std::pow(static_cast<double>(fade), static_cast<double>(Distance(p, prev))));
                const float along = Distance(p.x, p.y, anchorX, anchorY);
                p.mForwardX = (dirX * along + anchorX) * pull + (1.0f - pull) * p.x;
                p.mForwardY = (dirY * along + anchorY) * pull + (1.0f - pull) * p.y;
            } else {
                p.mForwardX = p.x;
                p.mForwardY = p.y;
            }
            p.mForwardWeight = pull;
        } else {
            if (p.mKind == cPathPoint::kPortalExit || p.mKind == cPathPoint::kStart) {
                if (p.mAngle != cPathPoint::kNoAngle) {
                    dirX = Cos(p.mAngle);
                    dirY = Sin(p.mAngle);
                    anchorX = p.x;
                    anchorY = p.y;
                    pull = p.mKind == cPathPoint::kStart ? p.mWeight : 1.0f;
                } else if (restricted && i < count - 1) {
                    const int32_t mode = p.mKind == cPathPoint::kStart ? cPathFilter::kSnapStart : cPathFilter::kSnapPortalExit;
                    const cPathPoint &next = points[i + 1];
                    const float heading = static_cast<float>(
                        std::atan2(static_cast<double>(next.y - p.y), static_cast<double>(next.x - p.x)));
                    const float snapped = filter->SnapAngle(heading, mode);
                    dirX = Cos(snapped);
                    dirY = Sin(snapped);
                    pull = kSnappedPull;
                    anchorX = p.x;
                    anchorY = p.y;
                } else {
                    pull = 0.0f;
                }
            } else {
                pull = 0.0f;
            }
            p.mForwardX = p.x;
            p.mForwardY = p.y;
            p.mForwardWeight = pull;
        }
        forward.push_back(p);
    }

    // Backward: the facings ahead (collected last point first).
    Points backward;
    pull = 0.0f;
    for (size_t i = count; i-- > 0;) {
        cPathPoint p = forward[i];
        if (!IsFirstOrLast(i, count) && !IsAnchored(p)) {
            const cPathPoint &next = points[i + 1];
            if (pull > kMinPull) {
                pull *= static_cast<float>(std::pow(static_cast<double>(fade), static_cast<double>(Distance(p, next))));
                const float along = Distance(p.x, p.y, anchorX, anchorY);
                p.mBackwardX = (anchorX - dirX * along) * pull + p.x * (1.0f - pull);
                p.mBackwardY = (anchorY - dirY * along) * pull + p.y * (1.0f - pull);
            } else {
                p.mBackwardX = p.x;
                p.mBackwardY = p.y;
            }
            p.mBackwardWeight = pull;
        } else {
            if (p.mKind == cPathPoint::kPortalEntry || p.mKind == cPathPoint::kGoal) {
                if (p.mAngle != cPathPoint::kNoAngle) {
                    dirX = Cos(p.mAngle);
                    dirY = Sin(p.mAngle);
                    pull = 1.0f;
                    anchorX = p.x;
                    anchorY = p.y;
                } else if (restricted && i != 0) {
                    const int32_t mode = p.mKind != cPathPoint::kGoal ? cPathFilter::kSnapPortalEntry : cPathFilter::kSnapGoal;
                    const cPathPoint &prev = points[i - 1];
                    const float heading = static_cast<float>(
                        std::atan2(static_cast<double>(p.y - prev.y), static_cast<double>(p.x - prev.x)));
                    const float snapped = filter->SnapAngle(heading, mode);
                    dirX = Cos(snapped);
                    dirY = Sin(snapped);
                    pull = 1.0f;
                    anchorX = p.x;
                    anchorY = p.y;
                } else {
                    pull = 0.0f;
                }
            } else {
                pull = 0.0f;
            }
            p.mBackwardX = p.x;
            p.mBackwardY = p.y;
            p.mBackwardWeight = pull;
        }
        backward.push_back(p);
    }

    // Move: back in path order.
    points.clear();
    cPathPoint last;
    for (size_t i = count; i-- > 0;) {
        cPathPoint p = backward[i];
        const size_t index = count - 1 - i;
        if (!IsFirstOrLast(index, count) && !IsAnchored(p) &&
            (p.mForwardX != p.x || p.mForwardY != p.y || p.mBackwardX != p.x || p.mBackwardY != p.y)) {
            const float wf = p.mForwardWeight;
            const float wb = p.mBackwardWeight;
            float x;
            float y;
            if (wf > kMinWeight && wb > kMinWeight) {
                x = (wb * p.mBackwardX + wf * p.mForwardX) / (wb + wf);
                y = (wb * p.mBackwardY + wf * p.mForwardY) / (wb + wf);
            } else if (wf > kMinWeight) {
                x = p.mForwardX;
                y = p.mForwardY;
            } else if (wb > kMinWeight) {
                x = p.mBackwardX;
                y = p.mBackwardY;
            } else {
                x = p.x;
                y = p.y;
            }
            if (Distance(x, y, p.x, p.y) > kMinMove) {
                const cPathPoint &next = backward[i - 1];
                cQuadTree *tree = TreeForLevel(p.mLevel);
                if (tree->SegmentBlocked(params, last.x, last.y, x, y, kWalkMargin) ||
                    tree->SegmentBlocked(params, x, y, next.x, next.y, kWalkMargin)) {
                    x = x * kRetryNew + p.x * kRetryOld;
                    y = y * kRetryNew + p.y * kRetryOld;
                    if (Distance(x, y, p.x, p.y) > kMinMove &&
                        !tree->SegmentBlocked(params, last.x, last.y, x, y, kWalkMargin) &&
                        !tree->SegmentBlocked(params, x, y, next.x, next.y, kWalkMargin)) {
                        p.x = x;
                        p.y = y;
                    }
                } else {
                    p.x = x;
                    p.y = y;
                }
            }
        }
        points.push_back(p);
        last = p;
    }
}

} // namespace nPathPlanner
