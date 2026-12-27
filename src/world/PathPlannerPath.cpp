#include "world/PathPlannerPath.h"

#include "world/PathHeuristics.h"
#include "world/PathPlannerAStar.h"

#include <cmath>
#include <new>

// The constructors' and destructor's hook entries (world/PathPlannerPath.h).
#pragma comment(linker, "/alternatename:_PP_cPath_Constructor=??0cPath@nPathPlanner@@QAE@XZ")
#pragma comment(linker, "/alternatename:_PP_cPath_Destructor=??1cPath@nPathPlanner@@UAE@XZ")
#pragma comment(linker, "/alternatename:_PP_cPathObstacleInfo_Constructor=??0cPathObstacleInfo@nPathPlanner@@QAE@XZ")

namespace nPathPlanner {

namespace {
constexpr uint32_t kIidUnknown = 1;
} // namespace

// ---- cPath ----

// 0x204660.
cPath::cPath() = default;

// 0x204790.
cPath::~cPath() = default;

// 0x204960 (the original null-checks the new object; its operator new throws rather than return null).
cIPath *__cdecl cPath::Create() { return new cPath; }

// 0x204b30 (after its vtordisp thunk 0x204b28, in one function): the class id answers the object itself. AddRef'd
// through the face.
bool cPath::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown || riid == cIPath::kIid) *ppv = static_cast<cIPath *>(this);
    else if (riid == kClassId) *ppv = this;
    else return false;
    AddRef();
    return true;
}

// 0x204940 (shared).
uint32_t cPath::AddRef() { return ++mRefCount; }

// 0x204bf0 (shared): at zero, deleted through its primary table.
uint32_t cPath::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// 0x204b10.
uint32_t cPath::PointCount() { return uint32_t(mPoints.size()); }

// 0x204ad0.
cPathPoint *cPath::PointAt(uint32_t index) { return &mPoints[index]; }

// 0x204a00: the sum, in double, of the straight steps from point `first` to point `last` (clamped to the last point;
// nothing when first is not before it), rounded to float. Each step's differences are float; their squares double.
float cPath::Length(uint32_t first, uint32_t last)
{
    const uint32_t count = uint32_t(mPoints.size());
    // ORIGINAL-BUG: 0x204a2b clamps with count - 1, which wraps to 0xffffffff for an empty path, so the loop reads past
    // the points. Never reached: the planner only measures the paths it built (narrowed in tests/path_planner_path.cpp).
    if (last >= count) last = count - 1;
    if (first >= last) return 0.0f;
    double sum = 0.0;
    for (uint32_t i = first + 1; i <= last; ++i) {
        const double dx = mPoints[i].x - mPoints[i - 1].x;
        const double dy = mPoints[i].y - mPoints[i - 1].y;
        sum += std::sqrt(dy * dy + dx * dx);
    }
    return float(sum);
}

// ---- cPathObstacleInfo ----

// 0x2046c0.
cPathObstacleInfo::cPathObstacleInfo() = default;

// 0x2047c0.
cPathObstacleInfo::~cPathObstacleInfo() = default;

// 0x204990 (as cPath::Create).
cIPathObstacleInfo *__cdecl cPathObstacleInfo::Create() { return new cPathObstacleInfo; }

// 0x204b90 (after its vtordisp thunk 0x204b80): as cPath's.
bool cPathObstacleInfo::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown || riid == cIPathObstacleInfo::kIid) *ppv = static_cast<cIPathObstacleInfo *>(this);
    else if (riid == kClassId) *ppv = this;
    else return false;
    AddRef();
    return true;
}

// 0x204940 (shared).
uint32_t cPathObstacleInfo::AddRef() { return ++mRefCount; }

// 0x204bf0 (shared).
uint32_t cPathObstacleInfo::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// 0x204890.
void cPathObstacleInfo::AddObstacle(uint32_t first, uint32_t second) { mObstacles.push_back({first, second}); }

// 0x204af0.
uint32_t cPathObstacleInfo::ObstacleCount() { return uint32_t(mObstacles.size()); }

// 0x204c20.
uint32_t cPathObstacleInfo::FirstAt(uint32_t index) { return mObstacles[index].mFirst; }

// 0x2049e0.
uint32_t cPathObstacleInfo::SecondAt(uint32_t index) { return mObstacles[index].mSecond; }

// ---- cPortal ----

// 0x204c30.
cPortal::cPortal(uint32_t objectId, uint32_t id, float x0, float y0, int32_t level0, float angle0, uint32_t extra0,
                 const cPortalSideWords &words0, float x1, float y1, int32_t level1, float angle1, uint32_t extra1,
                 const cPortalSideWords &words1, float width, bool blocked, bool marked,
                 cPortalBlockedCallback blockedCallback, cPortalClosedCallback closedCallback)
    : mObjectId(objectId), mId(id), mSides{{x0, y0, level0, angle0}, {x1, y1, level1, angle1}}, mWidth(width),
      mBlocked{blocked, blocked}, mLinkEnds{extra0, extra1}, mBlockedCallback(blockedCallback),
      mClosedCallback(closedCallback), mSideWords{words0, words1}, mDefaultBlocked(blocked), mOneWay(marked)
{
}

// 0x204d40.
cPortal::~cPortal() = default;

// 0x204f40: no null check of ppv.
bool cPortal::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIidUnknown && riid != kIid) return false;
    *ppv = this;
    AddRef();
    return true;
}

// 0x1972b0 (shared).
uint32_t cPortal::AddRef() { return ++mRefCount; }

// 0x204f70: destroyed at a count of one or less (not decremented first).
uint32_t cPortal::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// 0x204e80: the near side's words first.
bool cPortal::IsBlocked(cSearchParams *params, bool side)
{
    const int nearSide = side ? 1 : 0;
    if (mStale[nearSide] && mBlockedCallback && params && params->mObjectId) {
        mBlocked[nearSide] = mDefaultBlocked;
        const cPortalSideWords &nearWords = mSideWords[nearSide];
        const cPortalSideWords &farWords = mSideWords[1 - nearSide];
        mBlockedCallback(&mBlocked[nearSide], &mWidth, nearWords.mFirst, nearWords.mSecond, farWords.mFirst,
                         farWords.mSecond, params->mObjectId);
        mStale[nearSide] = false;
    }
    return mBlocked[nearSide];
}

// 0x204db0: the sign of the point's offset from the midpoint, projected on the portal's direction.
uint16_t cPortal::SideOf(float x, float y)
{
    const cPortalSide &a = mSides[0];
    const cPortalSide &b = mSides[1];
    const float along = (y - (a.y + b.y) * 0.5f) * (b.y - a.y) + (x - (a.x + b.x) * 0.5f) * (b.x - a.x);
    return along > 0.0f ? 1 : 0;
}

// 0x204fa0.
void cPortal::DetachNodes()
{
    for (fx::CountedRef<cAStarGraphNode> &node : mNodes) {
        if (node.Get()) static_cast<cAStarPortalNode *>(node.Get())->Detach();
    }
    mNodes[0].Reset();
    mNodes[1].Reset();
}

// 0x204e20: side 0's words first.
uint32_t cPortal::ClosedSides(cSearchParams *params)
{
    uint32_t closedSides = 0;
    if (!mClosedCallback || !params || !params->mObjectId) return 0;
    mClosedCallback(&closedSides, mSideWords[0].mFirst, mSideWords[0].mSecond, mSideWords[1].mFirst,
                    mSideWords[1].mSecond, params->mObjectId);
    return closedSides;
}

namespace {
// How far a portal node may stray from its side's point before it is moved (0x204ff0).
constexpr float kNodeTolerance = 0.001f;

// Whether `node` strays from (x, y) by more than the tolerance on either axis (false for a NaN).
bool Strays(const cAStarGraphNode &node, float x, float y)
{
    return std::fabs(x - node.mX) > kNodeTolerance || std::fabs(y - node.mY) > kNodeTolerance;
}
} // namespace

// 0x204ff0.
void cPortal::MoveNodesToPoints(cSearchParams *params)
{
    float points[2][2] = {{mSides[0].x, mSides[0].y}, {mSides[1].x, mSides[1].y}};
    if (params && params->mPortalFilter) {
        for (int side = 0; side < 2; ++side) {
            params->mPortalFilter->AdjustPoint(&points[side][0], &points[side][1], mSides[side].mAngle,
                                               &mSideWords[side]);
        }
    }

    bool moved = false;
    for (int side = 0; side < 2; ++side) {
        cAStarGraphNode *node = mNodes[side].Get();
        if (!node || !Strays(*node, points[side][0], points[side][1])) continue;
        if (!node->mFixedPosition) {
            node->mX = points[side][0];
            node->mY = points[side][1];
        }
        moved = true;
    }
    if (!moved) return;

    if (mNodes[0].Get()) static_cast<cAStarPortalNode *>(mNodes[0].Get())->PruneLinks();
    // ORIGINAL-BUG: 0x205139 prunes side 0's node again where side 1's is meant (it tests mNodes[1], then calls
    // through mNodes[0]), so side 1's node keeps its stale links. The planner always gives a link both nodes.
    if (mNodes[1].Get()) static_cast<cAStarPortalNode *>(mNodes[0].Get())->PruneLinks();
    mChanged = true;
}

// ---- hook entries ----

// The bodies take ecx = the face and reach the members at a fixed distance (0x204b10: [ecx-0x14]): the object is the
// face less 0x1c (no static_cast from a virtual base; docs/standalone-shape/virtual-bases.md).
namespace {
constexpr uint32_t kPathFaceOffset = 0x1c;
cPath *PathOfFace(cIPath *face)
{
    return reinterpret_cast<cPath *>(reinterpret_cast<uint8_t *>(face) - kPathFaceOffset);
}
} // namespace

uint32_t __fastcall cPathAdapters::PointCount(cIPath *face, void *) { return PathOfFace(face)->cPath::PointCount(); }

cPathPoint *__fastcall cPathAdapters::PointAt(cIPath *face, void *, uint32_t index)
{
    return PathOfFace(face)->cPath::PointAt(index);
}

cPortal *__fastcall cPortalAdapters::Construct(void *memory, void *, uint32_t objectId, uint32_t id, float x0, float y0,
                                               int32_t level0, float angle0, uint32_t extra0,
                                               const cPortalSideWords *words0, float x1, float y1, int32_t level1,
                                               float angle1, uint32_t extra1, const cPortalSideWords *words1,
                                               float width, bool blocked, bool marked, cPortalBlockedCallback blockedCallback,
                                               cPortalClosedCallback closedCallback)
{
    return ::new (memory) cPortal(objectId, id, x0, y0, level0, angle0, extra0, *words0, x1, y1, level1, angle1, extra1,
                                  *words1, width, blocked, marked, blockedCallback, closedCallback);
}

} // namespace nPathPlanner
