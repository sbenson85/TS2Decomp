#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The path planner's result and portal objects (lane 261211q, row WL-P1a): nPathPlanner::cPath (a planned path: its
// points), nPathPlanner::cPathObstacleInfo (the obstacles a plan ran into, as pairs of words) and nPathPlanner::cPortal
// (a passage between two planner cells). RVAs are 1.18.0.187. Not to be confused with nGZSceneDBAnim::cPath
// (sg/cPath.h), an animation path.
//
// cPath and cPathObstacleInfo are COM classes registered with the path planner's COM director (classes 0xeb300672 and
// 0x4dacec74, factories 0x204960 and 0x204990, rz/COMDirectorData.cpp). Each has its interface as a virtual base, so
// each has a vbptr and a vtordisp before the face, and every face slot of the image is a vtordisp thunk
// `sub ecx, [ecx - 4]; jmp body`. AddRef and Release are bodies two families share: AddRef 0x204940 (behind thunk
// shared_vf_204933, which nGZSceneDBAnim's path classes' tables also hold), Release 0x204bf0 (behind shared_vf_204bde,
// these two classes only).
namespace nPathPlanner {

class cAStarGraphNode;
struct cSearchParams;

// The two words of a portal's side, copied in from the planner by reference and handed to the blocked callback.
struct cPortalSideWords {
    uint32_t mFirst = 0;  // the portal's type (low half) and its object's id (high half); 0x204e80 passes it on
    uint32_t mSecond = 0; // copied in by 0x204c30; bit 0x200: the point filter leaves the side's point alone (0x4574d0)
};

// One point of a planned path (0x4c bytes; the vector's library code: _Tidy 0x204720). cPathPlanner::BuildPath
// (0x1fe2a0) makes the points from the search's nodes and its smoothing passes move them; the path's own slots
// (PointAt 0x204ad0 and Length 0x204a00) read only x and y, the route (ts/cTSRoute.cpp) the level, kind and side words.
// The default constructor is the image's 0x1fc9e0.
struct cPathPoint {
    // What the point stands for.
    enum eKind : int32_t {
        kNormal = 0,       // a cell node's position, or one a smoothing pass added
        kPortalEntry = 1,  // a portal node the next node shares the portal with: the walk enters the portal here
        kPortalExit = 2,   // a portal node the previous node shares the portal with: the walk leaves the portal here
        kEdgeCrossing = 3, // a cell node on a portal edge where the walk changes the edge's side (the side left)
        kEdgeMidpoint = 4, // half way to the node after such a cell node (the side entered)
        kStart = 5,
        kGoal = 6,
    };
    static constexpr float kNoAngle = -999.0f;
    static constexpr uint32_t kNoSideWord = 0x0000ffff; // the first side word of a point off every portal

    float x = 0.0f;                 // +0x00
    float y = 0.0f;                 // +0x04
    int32_t mLevel = 0;             // +0x08: the node's level
    float mCost = 0.0f;             // +0x0c: the search's cost to the node (the cost pass carries removed points' in)
    float mAngle = kNoAngle;        // +0x10: the facing to arrive or leave with (portal and start points)
    float mWeight = 1.0f;           // +0x14: how strongly the start's facing bends the path (cAStarStartNode)
    // +0x18: the position, twice, written by cPathPlanner::BuildPath 0x1fe2a0 and read by nothing.
    float mUnidentified18[4] = {};
    float mForwardX = 0.0f;         // +0x28: where the facing behind pulls the point (the tangent pass, forward)
    float mForwardY = 0.0f;         // +0x2c
    float mBackwardX = 0.0f;        // +0x30: where the facing ahead pulls the point (the tangent pass, backward)
    float mBackwardY = 0.0f;        // +0x34
    float mForwardWeight = 0.0f;    // +0x38: the pull's strength, fading with the distance walked
    float mBackwardWeight = 0.0f;   // +0x3c
    eKind mKind = kNormal;          // +0x40
    // +0x44: the words of the portal side the point belongs to (portal points, edge crossings); the route reads
    // mFirst as the portal type (low half) and object id (high half), mSecond as flags and slot.
    cPortalSideWords mSideWords{kNoSideWord, 0};
};
static_assert(offsetof(cPathPoint, mLevel) == 0x08 && offsetof(cPathPoint, mAngle) == 0x10 &&
                  offsetof(cPathPoint, mForwardX) == 0x28 && offsetof(cPathPoint, mForwardWeight) == 0x38 &&
                  offsetof(cPathPoint, mKind) == 0x40 && offsetof(cPathPoint, mSideWords) == 0x44,
              "cPathPoint layout");
static_assert(sizeof(cPathPoint) == 0x4c, "cPathPoint size: the path's slots step by 0x4c");

// cIPath (iid 0xeb30066b): a planned path's points. The image's own table 0xda7524 (pure).
class cIPath : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xeb30066b;

    virtual uint32_t PointCount() = 0;                     // 3
    virtual cPathPoint *PointAt(uint32_t index) = 0;       // 4 (the index not checked)
    virtual float Length(uint32_t first, uint32_t last) = 0; // 5: the polyline's length from first to last
};

// cPath (0x20 bytes, from the compiler, checked below):
//   +0x00 primary vtable (the image's 0xda7560: 0 the deleting destructor 0x204840, sized delete)
//   +0x04 vbptr (the image's 0xda7580 {-4, 0x18}: the face)
//   +0x08 the points, +0x14 the reference count
//   +0x18 vtordisp, +0x1c the face (the image's 0xda7568)
// The planner builds paths on its stack too (constructor and destructor called directly from 0x1fd9e0, 0x1feff0,
// 0x1ffcc0, 0x2001c0, 0x200c70, 0x202a80), and calls slots 3 and 4's bodies (0x204b10, 0x204ad0) directly.
class cPath : public virtual cIPath {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kClassId = 0xeb300672;

    // 0x204660 (ret 4, the most-derived flag): no points, count 0.
    cPath();
    // 0x204790: the points freed.
    virtual ~cPath();
    cPath(const cPath &) = delete;
    cPath &operator=(const cPath &) = delete;

    // 0x204960 (__cdecl; the COM director's factory for class 0xeb300672): a new path's face, uncounted.
    static cIPath *__cdecl Create();

    // ---- cIPath (this = object + 0x1c) ----
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x204b30 (behind its thunk 0x204b28)
    uint32_t AddRef() override;                              // 1 (0x204940, shared)
    uint32_t Release() override;                             // 2 (0x204bf0, shared)
    uint32_t PointCount() override;                          // 3, 0x204b10
    cPathPoint *PointAt(uint32_t index) override;            // 4, 0x204ad0
    float Length(uint32_t first, uint32_t last) override;    // 5, 0x204a00

    // The planner's own (not slots): 0x2048e0 appends a point, 0x204950 drops them all.
    void AddPoint(const cPathPoint &point) { mPoints.push_back(point); }
    void Clear() { mPoints.clear(); }

    std::vector<cPathPoint> mPoints; // +0x08
    uint32_t mRefCount = 0;          // +0x14
};
static_assert(offsetof(cPath, mPoints) == 0x08 && offsetof(cPath, mRefCount) == 0x14 && sizeof(cPath) == cPath::kSize,
              "cPath layout");

// One obstacle of a plan's obstacle info: two words the planner stores and reads back.
struct cPathObstacle {
    uint32_t mFirst = 0;  // the layer it was met in, with an edge's side; 0 for a portal
    uint32_t mSecond = 0; // the id of the obstacle or object in the way
};

// cIPathObstacleInfo (iid 0x4dacec6b): the obstacles a plan met. The image's own table 0xda75b8 (pure).
class cIPathObstacleInfo : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4dacec6b;

    virtual void AddObstacle(uint32_t first, uint32_t second) = 0; // 3
    virtual uint32_t ObstacleCount() = 0;                          // 4
    virtual uint32_t FirstAt(uint32_t index) = 0;                  // 5 (the index not checked)
    virtual uint32_t SecondAt(uint32_t index) = 0;                 // 6 (the index not checked)
};

// cPathObstacleInfo (0x20 bytes), laid out as cPath: +0 primary vtable (the image's 0xda758c: the deleting destructor
// 0x204860), +4 vbptr (0xda75b0), +8 the obstacles, +0x14 the count, +0x18 vtordisp, +0x1c the face (0xda7594).
// Only its factory builds it.
class cPathObstacleInfo : public virtual cIPathObstacleInfo {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kClassId = 0x4dacec74;

    // 0x2046c0 (ret 4, the most-derived flag): no obstacles, count 0.
    cPathObstacleInfo();
    // 0x2047c0: the obstacles freed.
    virtual ~cPathObstacleInfo();
    cPathObstacleInfo(const cPathObstacleInfo &) = delete;
    cPathObstacleInfo &operator=(const cPathObstacleInfo &) = delete;

    // 0x204990 (__cdecl; the COM director's factory for class 0x4dacec74): a new obstacle info's face, uncounted.
    static cIPathObstacleInfo *__cdecl Create();

    // ---- cIPathObstacleInfo (this = object + 0x1c) ----
    bool QueryInterface(uint32_t riid, void **ppv) override;        // 0, 0x204b90 (behind its thunk 0x204b80)
    uint32_t AddRef() override;                                     // 1 (0x204940, shared)
    uint32_t Release() override;                                    // 2 (0x204bf0, shared)
    void AddObstacle(uint32_t first, uint32_t second) override;     // 3, 0x204890 (behind its thunk 0x204880)
    uint32_t ObstacleCount() override;                              // 4, 0x204af0 (behind its thunk 0x204adb)
    uint32_t FirstAt(uint32_t index) override;                      // 5, 0x204c20 (behind its thunk 0x204c09)
    uint32_t SecondAt(uint32_t index) override;                     // 6, 0x2049e0 (behind its thunk 0x2049d6)

    std::vector<cPathObstacle> mObstacles; // +0x08
    uint32_t mRefCount = 0;                // +0x14
};
static_assert(offsetof(cPathObstacleInfo, mObstacles) == 0x08 && offsetof(cPathObstacleInfo, mRefCount) == 0x14 &&
                  sizeof(cPathObstacleInfo) == cPathObstacleInfo::kSize,
              "cPathObstacleInfo layout");

// One side of a portal: a point, a level and an angle.
struct cPortalSide {
    float x = 0.0f;       // +0x00
    float y = 0.0f;       // +0x04
    int32_t mLevel = 0;   // +0x08 (the planner passes the same value for both sides)
    float mAngle = 0.0f;  // +0x0c
};

// The planner's test of whether a portal is blocked (cdecl; 0x5af7c0 in the traced game): it may rewrite the flag and
// the width. The words are the near side's pair, then the far side's; `searcherId` is the searching object's id
// (cSearchParams::mObjectId, never null here).
using cPortalBlockedCallback = void (*)(bool *blocked, float *width, uint32_t nearFirst, uint32_t nearSecond,
                                        uint32_t farFirst, uint32_t farSecond, const int16_t *searcherId);

// The planner's question, before each search, of which sides of a portal are closed (cdecl; 0x5af6b0 in the traced
// game; asked by 0x204e20 for each portal of 0x1fec70). It writes *closedSides: 0 neither, 1 side 0, 2 side 1, any other
// value both. The words are side 0's pair, then side 1's; `searcherId` as above.
using cPortalClosedCallback = void (*)(uint32_t *closedSides, uint32_t side0First, uint32_t side0Second,
                                       uint32_t side1First, uint32_t side1Second, const int16_t *searcherId);

// cPortal (0x68 bytes, iid 0xabfb0f11): a passage between two of the planner's cells, made by cPathPlanner slots 11 and
// 15 (0x1fd250 and its sibling) with operator new. Counted; Release destroys it at a count of 1 or less (sized delete,
// the destructor not virtual). Table 0xda75cc; AddRef is the image's shared 0x1972b0 (++[+0x64]).
//
// Each side has its graph node (mNodes, world/PathPlannerAStar.h) and its own blocked flag, asked of the callback once
// per change (mStale) and otherwise remembered.
class cPortal : public cIGZUnknown {
public:
    static constexpr uint32_t kSize = 0x68;
    static constexpr uint32_t kIid = 0xabfb0f11;

    // 0x204c30 (ret 0x4c, nineteen words): the planner's arguments, two sides, the two nodes empty, both sides stale.
    cPortal(uint32_t objectId, uint32_t id, float x0, float y0, int32_t level0, float angle0, uint32_t extra0,
            const cPortalSideWords &words0, float x1, float y1, int32_t level1, float angle1, uint32_t extra1,
            const cPortalSideWords &words1, float width, bool blocked, bool marked, cPortalBlockedCallback blockedCallback,
            cPortalClosedCallback closedCallback);
    // 0x204d40: the nodes released, the second first.
    ~cPortal();
    cPortal(const cPortal &) = delete;
    cPortal &operator=(const cPortal &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x204f40
    uint32_t AddRef() override;                              // 1 (0x1972b0, shared)
    uint32_t Release() override;                             // 2, 0x204f70

    // 0x204e80 (ret 8): whether the portal is blocked for a walk from `side`; a stale side asks the callback first when
    // the search is an object's.
    bool IsBlocked(cSearchParams *params, bool side);
    // 0x204e70 (ret 4) and 0x204da0 (ret 8): a side closed by a search's step through the portal (0x20ac80).
    bool IsClosed(uint16_t side) { return mClosed[side]; }
    void SetClosed(uint16_t side, bool closed) { mClosed[side] = closed; }
    // 0x204db0 (ret 8): the side of the portal's line a point lies on, 1 where it lies ahead of the midpoint along the
    // portal's direction (side 0 to side 1).
    uint16_t SideOf(float x, float y);
    // 0x204fa0: each side's portal node detached (its links and its hold on the portal dropped), then both released.
    // This breaks the portal <-> node cycle the counts would otherwise keep alive.
    void DetachNodes();
    // 0x204e20 (ret 4; asked for each portal by the planner's PrepareSearch 0x1fec70): the closed callback's answer
    // (cPortalClosedCallback), 0 without a callback or a searching object.
    uint32_t ClosedSides(cSearchParams *params);
    // 0x204f30: both sides' blocked answers must be asked again.
    void MarkStale() { mStale[0] = mStale[1] = true; }
    // 0x204f20 (4 bytes).
    bool IsOneWay() const { return mOneWay; }
    // 0x204ff0 (ret 4; for each link, by the planner's LinkPortalCells 0x203ea0): each side's point, moved by the
    // search's portal point filter if it has one, becomes its node's position where the node strays from it (a node
    // with a fixed position keeps it); when either node strayed, the nodes' links are pruned and the portal is changed.
    void MoveNodesToPoints(cSearchParams *params);

    uint32_t mObjectId = 0;                   // +0x04: the owner AddPortal/AddLink name (RemovePortal 0x203660 matches it)
    uint32_t mId = 0;                         // +0x08 (the planner's running count)
    cPortalSide mSides[2];                    // +0x0c, +0x1c
    fx::CountedRef<cAStarGraphNode> mNodes[2]; // +0x2c, +0x30: each side's portal node (the planner sets them)
    float mWidth = 0.0f;                      // +0x34 (the cost of crossing; the callback may change it)
    bool mBlocked[2] = {};                    // +0x38, +0x39: each side's answer
    bool mStale[2] = {true, true};            // +0x3a, +0x3b: the side's answer must be asked again
    bool mChanged = true;                     // +0x3c: set when a portal node's links change; read by the planner
    bool mClosed[2] = {};                     // +0x3d, +0x3e
    // +0x40, +0x44: each side's link end (the planner's mLinkEndNodes key; 0: the side lies on its level's tree).
    uint32_t mLinkEnds[2] = {};
    cPortalBlockedCallback mBlockedCallback = nullptr; // +0x48
    cPortalClosedCallback mClosedCallback = nullptr; // +0x4c: AddPortal's; null for a link
    cPortalSideWords mSideWords[2];           // +0x50, +0x58
    bool mDefaultBlocked = false;             // +0x60: each side's answer before the callback rewrites it
    // +0x61: AddLink's marked flag: the link is walked from side 0 to side 1 only (ConnectLink 0x200700).
    bool mOneWay = false;
    uint32_t mRefCount = 0;                   // +0x64
};
static_assert(offsetof(cPortal, mObjectId) == 0x04 && offsetof(cPortal, mSides) == 0x0c &&
                  offsetof(cPortal, mNodes) == 0x2c && offsetof(cPortal, mWidth) == 0x34 &&
                  offsetof(cPortal, mBlocked) == 0x38 && offsetof(cPortal, mStale) == 0x3a &&
                  offsetof(cPortal, mChanged) == 0x3c && offsetof(cPortal, mClosed) == 0x3d &&
                  offsetof(cPortal, mLinkEnds) == 0x40 && offsetof(cPortal, mBlockedCallback) == 0x48 &&
                  offsetof(cPortal, mSideWords) == 0x50 && offsetof(cPortal, mDefaultBlocked) == 0x60 &&
                  offsetof(cPortal, mOneWay) == 0x61 && offsetof(cPortal, mRefCount) == 0x64 &&
                  sizeof(cPortal) == cPortal::kSize,
              "cPortal layout");

// The hook entries for code the game calls by RVA (stack paths and the portal's constructor, which the planner calls
// directly): `this` in ecx as the image passes it.
struct cPathAdapters {
    static uint32_t __fastcall PointCount(cIPath *face, void *);
    static cPathPoint *__fastcall PointAt(cIPath *face, void *, uint32_t index);
};
struct cPortalAdapters {
    static cPortal *__fastcall Construct(void *memory, void *, uint32_t objectId, uint32_t id, float x0, float y0,
                                         int32_t level0, float angle0, uint32_t extra0,
                                         const cPortalSideWords *words0, float x1, float y1, int32_t level1,
                                         float angle1, uint32_t extra1, const cPortalSideWords *words1, float width,
                                         bool blocked, bool marked, cPortalBlockedCallback blockedCallback,
                                         cPortalClosedCallback closedCallback);
};

} // namespace nPathPlanner

extern "C" const uint8_t PP_cPath_Constructor;              // 0x204660, the constructor's hook entry
extern "C" const uint8_t PP_cPath_Destructor;               // 0x204790
extern "C" const uint8_t PP_cPathObstacleInfo_Constructor;  // 0x2046c0
