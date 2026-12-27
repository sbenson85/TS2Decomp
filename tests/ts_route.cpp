// cTSRoute (lane 261213a, world-lot WL-P2c1) differential tests against the original image.
//
// Five tests covering lifecycle, all 125 non-deferred vtable slots (vtable 0xdcd95c), Init (0x4e1cb0),
// FillPortalWaypoint (0x4e44c0), and folded shared_vf_* overrides through our compiler-emitted vtable:
//   TSRoute_Lifecycle (0x4e4010 Create, 0x4e0c30 ~cTSRoute, 0x4e0e10 DeletingDestructor, 0x4e5e10 QueryInterface,
//     0x4e0e80 AddRef, 0x4e5e40 Release, 0x4e5210 InitRoute, 0x4e1cb0 Initialize):
//     - Verifies factory layout, vtable via vtpair::IsTableOf, QI/AddRef/Release refcounting & teardown order,
//       deleting dtor flags=0 (in-place on aligned storage) and flags=1 (via Release), and Initialize with null and
//       non-null actor (QI 0x5a69d3d5 false/true), destObj, goalObj, routingSlot (null preserves existing), world DB
//       room lookups, and container resets.
//   TSRoute_AccessorsAndMap (0x4e8060, 0x4e51a0, 0x4e5d90, 0x4e5180, 0x4e5190, 0x4e7e60, 0x4e7dc0, 0x4e7da0,
//     0x4e7e40, 0x4e7de0, 0x4e7e00, 0x4e7e20, 0x4e41b0, 0x4e7d60, 0x4e41a0, 0x4e7d40, 0x4e42c0, 0x4e7e70, 0x4e41e0,
//     0x4e7d80, 0x4e57d0, 0x4e5810, 0x4e80d0, 0x4e80c0, 0x4e80f0, 0x4e20a0, 0x4e4400, 0x4e0e40, 0x4e5200, 0x4e41c0,
//     0x4e1be0, 0x4e5e60, 0x4e51e0, 0x4e80a0, 0x229f50, 0x41c600, 0x4e80b0, 0x1f9ac0, 0x4e7e90, 0x4e8020, 0x20c6d0,
//     0x20c6e0, 0x409890, 0x4e80e0, 0x4e4430, 0x4e7ee0, 0x3bdbc0, 0x4e7d30, 0x4e4190, 0x4e7d20, 0x4e4180, 0x4e7f30,
//     0x4e5020, 0x4e7f20, 0x4e5010, 0x4e7ec0, 0x4e42f0, 0x4e7eb0, 0x4e42e0, 0x4e7f50, 0x4e5030, 0x4e4420, 0x4e8040,
//     0x4e8050):
//     - Exercises every getter/setter slot (including folded shared_vf_* overrides and <5B leaves), goal vector
//       add/get/clear/select/clear-selected, SetAttachedObject refcount transitions, and std::map<int16_t,
//       SimFixedPoint> insert/overwrite/lookup.
//   TSRoute_GoalsAndQueries (0x4e1ad0 vf7, 0x4e8100 vf8, 0x4e8280 comparator, 0x4e24f0 vf9, 0x4e33c0 vf10,
//     0x4e3390 vf11, 0x4e5570 vf72, 0x4e54f0 vf73, 0x4e5300 vf74):
//     - Exercises SortGoals (0..40 goals across insertion-sort and introsort), PickRandomBestGoalIndex (0/1/multi
//       candidates with null and non-null cITSSimSystem::GetRandom), ComputeGoalHeading (null/equal/unequal pos),
//       PlanPath/TestPlanPath (null planner + real PlanPathImpl pathfinding), and IsPersonAtSeatGoal/ContainerGoal/StandingGoal.
//   TSRoute_PathAndPortals (0x4e1c40 vf13, 0x4e82a0 vf14, 0x4e2730 vf15, 0x4e57e0 vf16, 0x4e52a0 vf17,
//     0x4e5240 vf18, 0x4e26e0 vf19, 0x4e2680 vf20, 0x4e2620 vf21, 0x4e0e90 vf22, 0x4e4310 vf23, 0x4e2590 vf24,
//     0x4e4350 vf25, 0x4e41f0 vf28, 0x4e4440 vf29, 0x4e5d70 vf59, 0x4e2420 vf60, 0x4e44c0 FillPortalWaypoint):
//     - Exercises every path/segment/portal query, out-param nullability, ShouldRecompute caching & distance boundary,
//       AdvanceSegment portal/end stops, GetSegmentTarget portal vs goal-object slot lookup, and FillPortalWaypoint.
//   TSRoute_Serialize (0x4e5820 vf121 Read, 0x4e6140 vf122 Write):
//     - Exercises Read versions 1/2/3, custom slot (<0, COM create null & non-null, all approach/facing arms),
//       goal-object slot (0..999), and object-table slot (>=1000); Write with null/non-null objects, slot in goal
//       object, slot in object module, and custom inline slot (-1).
//
// Narrowings (docs/verification.md):
//   - Original does not null-check out pointers, stream pointers, mDestObject in ComputeGoalHeading (0x4e2511),
//     mGoalObject in GetSegmentTarget (0x4e247c) / Read (0x4e5b14), or person in vf72/vf74; tests supply valid
//     non-null pointers for these contracts.
//   - Slot 4 (BuildGoals 0x4e0f10) and all WL-P2c2 pathfinding helpers (0x4e20d0, 0x4e32e0, 0x4e3450, etc.) are
//     implemented in src/ts/cTSRoutePlan.cpp and tested in detail in tests/ts_route_plan.cpp.
#include "difftest.h"
#include "free_recorder.h"
#include "lotfx.h"
#include "shape.h"
#include "vt_pairs.h"

#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/cRZRandom.h"
#include "ts/cTSRoute.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSSimSystem.h"
#include "world/PathPlannerPath.h"
#include "world/WorldService.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cTSRoute_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSRoute_vftable=??_7cTSRoute@@6B@")

#define ROUTE_CHECK(cond)                                                 \
    do {                                                                  \
        if (!(cond)) {                                                    \
            ctx.Fail("check failed at line %d: %s", __LINE__, #cond);     \
            return;                                                       \
        }                                                                 \
    } while (0)

#define ROUTE_EQ(a, b)                                                    \
    do {                                                                  \
        if (!((a) == (b))) {                                              \
            ctx.Fail("mismatch at line %d: %s != %s", __LINE__, #a, #b);  \
            return;                                                       \
        }                                                                 \
    } while (0)

namespace {

const vtpair::Entry kRoutePairs[] = {
    {"cTSRoute", cTSRoute::kVTable, [] { return static_cast<const void *>(&ts2_cTSRoute_vftable); }},
};
REGISTER_VT_PAIRS(kRoutePairs);

constexpr uint32_t kUnknownIid = 0x00000001;
constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kRoutingSlotClsid = 0xfba4da54;
constexpr uint32_t kRoutingSlotIid = 0xfba4da4f;
constexpr uint32_t kSingletonCCell = 0x10cc290; // GetCachedSingletonC()

using CreateRouteFn = cTSRoute *(__cdecl *)();
using DeletingDtorRouteFn = cTSRoute *(__fastcall *)(cTSRoute *, void *, uint32_t);
using FillPortalFn = uint8_t(__cdecl *)(nPathPlanner::cIPath *, int32_t, cTSRoutePortalEndpoint *, int32_t);

uint32_t ReadVTableWord(const void *obj)
{
    uint32_t word = 0;
    std::memcpy(&word, obj, sizeof(word));
    return word;
}

// A planned path point with the fields the route reads.
nPathPlanner::cPathPoint MakePathPoint(float x, float y, int16_t level, int32_t kind, int16_t portalType,
                                       int16_t portalObjId, uint16_t flags, int16_t portalSlot)
{
    nPathPlanner::cPathPoint pt{};
    pt.x = x;
    pt.y = y;
    pt.mLevel = static_cast<uint16_t>(level);
    pt.mKind = static_cast<nPathPlanner::cPathPoint::eKind>(kind);
    pt.mSideWords.mFirst =
        static_cast<uint32_t>(static_cast<uint16_t>(portalType)) |
        (static_cast<uint32_t>(static_cast<uint16_t>(portalObjId)) << 16);
    pt.mSideWords.mSecond =
        static_cast<uint32_t>(flags) | (static_cast<uint32_t>(static_cast<uint16_t>(portalSlot)) << 16);
    return pt;
}

// Simple recording COM object for refcount/release-order verification.
struct FakeUnknown : cIGZUnknown {
    std::string mTag;
    int32_t mRefs = 100;
    std::vector<std::string> *mLog = nullptr;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid == kUnknownIid) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        if (mLog) mLog->push_back("AddRef:" + mTag);
        return static_cast<uint32_t>(++mRefs);
    }
    uint32_t Release() override
    {
        if (mLog) mLog->push_back("Release:" + mTag);
        return static_cast<uint32_t>(--mRefs);
    }
};

// Fake nPathPlanner::cIPath for path/segment/portal tests.
struct FakePath : nPathPlanner::cIPath {
    int32_t mRefs = 100;
    std::vector<nPathPlanner::cPathPoint> mPoints;
    std::vector<std::string> *mLog = nullptr;
    std::string mTag = "path";

    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid == kUnknownIid || riid == nPathPlanner::cIPath::kIid) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        if (mLog) mLog->push_back("AddRef:" + mTag);
        return static_cast<uint32_t>(++mRefs);
    }
    uint32_t Release() override
    {
        if (mLog) mLog->push_back("Release:" + mTag);
        return static_cast<uint32_t>(--mRefs);
    }
    uint32_t PointCount() override { return static_cast<uint32_t>(mPoints.size()); }
    nPathPlanner::cPathPoint *PointAt(uint32_t index) override { return &mPoints[index]; }
    float Length(uint32_t first, uint32_t last) override
    {
        if (first >= mPoints.size() || last >= mPoints.size() || first >= last) return 0.0f;
        float sum = 0.0f;
        for (uint32_t i = first; i < last; ++i) {
            const float dx = mPoints[i + 1].x - mPoints[i].x;
            const float dy = mPoints[i + 1].y - mPoints[i].y;
            sum += std::sqrt(dx * dx + dy * dy);
        }
        return sum;
    }
};

// Minimal fake cITSSimSystem exposing GetRandom() at slot 55.
struct FakeSimSystem {
    void *mSelfVTable = nullptr;
    void *mVTable[78] = {};
    cRZRandom mRng{};

    static cRZRandom *__fastcall GetRandomThunk(FakeSimSystem *self, void *) { return &self->mRng; }

    FakeSimSystem()
    {
        mSelfVTable = mVTable;
        mVTable[55] = reinterpret_cast<void *>(&GetRandomThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

// Fake cIWorldDB + cIPartitionManager for Initialize room lookup.
struct FakePartitions {
    void *mSelfVTable = nullptr;
    void *mVTable[90] = {};

    static int16_t __fastcall GetRoomAtPositionThunk(FakePartitions *, void *, const float *pos, uint32_t, uint32_t)
    {
        return static_cast<int16_t>(static_cast<int>(pos[0]) * 10 + static_cast<int>(pos[1]));
    }

    FakePartitions()
    {
        mSelfVTable = mVTable;
        mVTable[80] = reinterpret_cast<void *>(&GetRoomAtPositionThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeWorldDB {
    void *mSelfVTable = nullptr;
    void *mVTable[101] = {};
    FakePartitions mPartitions;

    static void *__fastcall GetPartitionsThunk(FakeWorldDB *s, void *) { return s->mPartitions.AsIface(); }

    FakeWorldDB()
    {
        mSelfVTable = mVTable;
        mVTable[39] = reinterpret_cast<void *>(&GetPartitionsThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

// Fake cTSObject + cITSPerson + ObjectModule via slot tables (clean, no lotfx slot collisions).
struct FakePersonFace {
    void *mSelfVTable = nullptr;
    void *mVTable[16] = {};
    void *mSimObject = nullptr;
    int16_t mData0 = 0;
    int16_t mData44 = 0;
    int32_t mRefs = 100;
    std::vector<std::string> *mLog = nullptr;
    std::string mTag = "personFace";

    static uint32_t __fastcall AddRefThunk(FakePersonFace *s, void *)
    {
        if (s->mLog) s->mLog->push_back("AddRef:" + s->mTag);
        return static_cast<uint32_t>(++s->mRefs);
    }
    static uint32_t __fastcall ReleaseThunk(FakePersonFace *s, void *)
    {
        if (s->mLog) s->mLog->push_back("Release:" + s->mTag);
        return static_cast<uint32_t>(--s->mRefs);
    }
    static void *__fastcall GetSimObjectThunk(FakePersonFace *s, void *) { return s->mSimObject; }
    static uint16_t __fastcall GetPersonDataThunk(FakePersonFace *s, void *, uint32_t idx, uint32_t /*flag*/)
    {
        if (idx == 0x44) return static_cast<uint16_t>(s->mData44);
        if (idx == 0) return static_cast<uint16_t>(s->mData0);
        return 0;
    }

    FakePersonFace()
    {
        mSelfVTable = mVTable;
        mVTable[1] = reinterpret_cast<void *>(&AddRefThunk);
        mVTable[2] = reinterpret_cast<void *>(&ReleaseThunk);
        mVTable[8] = reinterpret_cast<void *>(&GetSimObjectThunk);
        mVTable[10] = reinterpret_cast<void *>(&GetPersonDataThunk);
    }
    cIGZUnknown *AsUnknown() { return reinterpret_cast<cIGZUnknown *>(&mSelfVTable); }
};

struct FakeObjectModule {
    void *mSelfVTable = nullptr;
    void *mVTable[64] = {};
    std::vector<cIGZUnknown *> mRoutingSlots;
    std::map<int32_t, cIGZUnknown *> mObjectsById;

    static void *__fastcall FindObjectThunk(FakeObjectModule *s, void *, int32_t id)
    {
        auto it = s->mObjectsById.find(id);
        return it == s->mObjectsById.end() ? nullptr : it->second;
    }
    static void *__fastcall GetRoutingSlotsThunk(FakeObjectModule *s, void *) { return &s->mRoutingSlots; }

    FakeObjectModule()
    {
        mSelfVTable = mVTable;
        mVTable[29] = reinterpret_cast<void *>(&FindObjectThunk);
        mVTable[52] = reinterpret_cast<void *>(&GetRoutingSlotsThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

struct FakeTSObject {
    void *mSelfVTable = nullptr;
    void *mVTable[260] = {};
    int32_t mRefs = 100;
    uint16_t mObjectId = 0;
    int16_t mAttr1 = 0;
    int16_t mAttr2 = 0;
    SimFixedPoint mFixedPos{0, 0};
    int16_t mLevel = 0;
    float mWorldPos[3] = {0.0f, 0.0f, 0.0f};
    uint16_t mOwnerId = 0;
    int16_t mContainerId = 0;
    bool mHasSlotFlag1A = false;
    cIGZUnknown *mLinkedObj = nullptr;
    FakePersonFace *mPersonFace = nullptr;
    FakeObjectModule *mModule = nullptr;
    bool mIsAvailable = false;
    bool mHasLinkedObject = false;
    int32_t mSlotFacing = 0;
    float mSlotWorldOffset[2] = {0.0f, 0.0f};
    int16_t mFindRoutingSlotIdx = 1;
    void *mContainerSlotEntry = nullptr;
    std::vector<cIGZUnknown *> mRoutingSlots;
    std::vector<std::string> *mLog = nullptr;
    std::string mTag;

    static bool __fastcall QIThunk(FakeTSObject *s, void *, uint32_t riid, void **out)
    {
        if (riid == kPersonIid && s->mPersonFace) {
            *out = s->mPersonFace->AsUnknown();
            FakePersonFace::AddRefThunk(s->mPersonFace, nullptr);
            return true;
        }
        return false;
    }
    static uint32_t __fastcall AddRefThunk(FakeTSObject *s, void *)
    {
        if (s->mLog) s->mLog->push_back("AddRef:" + s->mTag);
        return static_cast<uint32_t>(++s->mRefs);
    }
    static uint32_t __fastcall ReleaseThunk(FakeTSObject *s, void *)
    {
        if (s->mLog) s->mLog->push_back("Release:" + s->mTag);
        return static_cast<uint32_t>(--s->mRefs);
    }
    static uint16_t __fastcall GetAttrThunk(FakeTSObject *s, void *, uint32_t idx)
    {
        if (idx == 1) return static_cast<uint16_t>(s->mAttr1);
        if (idx == 2) return static_cast<uint16_t>(s->mAttr2);
        return 0;
    }
    static void *__fastcall GetFixedPosThunk(FakeTSObject *s, void *) { return &s->mFixedPos; }
    static void __fastcall CopyFixedPosThunk(FakeTSObject *s, void *, SimFixedPoint *out) { *out = s->mFixedPos; }
    static int16_t __fastcall GetLevelThunk(FakeTSObject *s, void *) { return s->mLevel; }
    static void *__fastcall GetWorldPosThunk(FakeTSObject *s, void *, float *out)
    {
        out[0] = s->mWorldPos[0];
        out[1] = s->mWorldPos[1];
        out[2] = s->mWorldPos[2];
        return out;
    }
    static uint16_t __fastcall GetObjectIdThunk(FakeTSObject *s, void *) { return s->mObjectId; }
    static void *__fastcall GetObjectModuleThunk(FakeTSObject *s, void *)
    {
        return s->mModule ? s->mModule->AsIface() : nullptr;
    }
    static void *__fastcall GetLinkedObjThunk(FakeTSObject *s, void *) { return s->mLinkedObj; }
    static uint8_t __fastcall HasLinkedObjThunk(FakeTSObject *s, void *) { return s->mHasLinkedObject ? 1 : 0; }
    static int16_t __fastcall GetContainerIdThunk(FakeTSObject *s, void *) { return s->mContainerId; }
    static void *__fastcall GetSlotThunk(FakeTSObject *s, void *, int32_t) { return s->mContainerSlotEntry; }
    static float *__fastcall GetSlotWorldOffsetThunk(FakeTSObject *s, void *, float *out, void *, int32_t, float)
    {
        out[0] = s->mSlotWorldOffset[0];
        out[1] = s->mSlotWorldOffset[1];
        return out;
    }
    static int32_t __fastcall GetSlotFacingThunk(FakeTSObject *s, void *, void *, uint32_t) { return s->mSlotFacing; }
    static bool __fastcall HasSlotFlag1AThunk(FakeTSObject *s, void *) { return s->mHasSlotFlag1A; }
    static uint16_t __fastcall GetOwnerIdThunk(FakeTSObject *s, void *) { return s->mOwnerId; }
    static uint8_t __fastcall IsAvailableThunk(FakeTSObject *s, void *) { return s->mIsAvailable ? 1 : 0; }
    static int16_t __fastcall FindRoutingSlotIdxThunk(FakeTSObject *s, void *, void *) { return s->mFindRoutingSlotIdx; }
    static uint32_t __fastcall GetRoutingSlotCountThunk(FakeTSObject *s, void *)
    {
        return static_cast<uint32_t>(s->mRoutingSlots.size());
    }
    static void *__fastcall GetRoutingSlotThunk(FakeTSObject *s, void *, uint32_t idx)
    {
        return idx < s->mRoutingSlots.size() ? s->mRoutingSlots[idx] : nullptr;
    }

    FakeTSObject()
    {
        mSelfVTable = mVTable;
        mVTable[0] = reinterpret_cast<void *>(&QIThunk);
        mVTable[1] = reinterpret_cast<void *>(&AddRefThunk);
        mVTable[2] = reinterpret_cast<void *>(&ReleaseThunk);
        mVTable[13] = reinterpret_cast<void *>(&GetAttrThunk);
        mVTable[33] = reinterpret_cast<void *>(&GetFixedPosThunk);
        mVTable[34] = reinterpret_cast<void *>(&CopyFixedPosThunk);
        mVTable[36] = reinterpret_cast<void *>(&GetLevelThunk);
        mVTable[41] = reinterpret_cast<void *>(&GetWorldPosThunk);
        mVTable[42] = reinterpret_cast<void *>(&GetWorldPosThunk);
        mVTable[47] = reinterpret_cast<void *>(&GetObjectIdThunk);
        mVTable[63] = reinterpret_cast<void *>(&GetObjectModuleThunk);
        mVTable[68] = reinterpret_cast<void *>(&GetSlotThunk);
        mVTable[71] = reinterpret_cast<void *>(&GetLinkedObjThunk);
        mVTable[72] = reinterpret_cast<void *>(&HasLinkedObjThunk);
        mVTable[73] = reinterpret_cast<void *>(&GetContainerIdThunk);
        mVTable[83] = reinterpret_cast<void *>(&GetSlotWorldOffsetThunk);
        mVTable[84] = reinterpret_cast<void *>(&GetSlotFacingThunk);
        mVTable[123] = reinterpret_cast<void *>(&HasSlotFlag1AThunk);
        mVTable[131] = reinterpret_cast<void *>(&GetOwnerIdThunk);
        mVTable[188] = reinterpret_cast<void *>(&IsAvailableThunk);
        mVTable[231] = reinterpret_cast<void *>(&FindRoutingSlotIdxThunk);
        mVTable[250] = reinterpret_cast<void *>(&GetRoutingSlotCountThunk);
        mVTable[251] = reinterpret_cast<void *>(&GetRoutingSlotThunk);
    }
    cIGZUnknown *AsUnknown() { return reinterpret_cast<cIGZUnknown *>(&mSelfVTable); }
};

// Fake cITSSlot (+0 face) exposing GetFlags() at slot 8.
struct FakeSlotData {
    void *mSelfVTable = nullptr;
    void *mVTable[12] = {};
    uint32_t mFlags = 0;

    static uint32_t __fastcall GetFlagsThunk(FakeSlotData *s, void *) { return s->mFlags; }
    FakeSlotData()
    {
        mSelfVTable = mVTable;
        mVTable[8] = reinterpret_cast<void *>(&GetFlagsThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

// Fake cITSObjectSlot exposing GetOccupantId() at slot 4.
struct FakeContainerSlotEntry {
    void *mSelfVTable = nullptr;
    void *mVTable[8] = {};
    int16_t mOccupantId = 0;

    static int16_t __fastcall GetOccupantIdThunk(FakeContainerSlotEntry *s, void *) { return s->mOccupantId; }
    FakeContainerSlotEntry()
    {
        mSelfVTable = mVTable;
        mVTable[4] = reinterpret_cast<void *>(&GetOccupantIdThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

// Fake cITSRoutingSlot (+0x20 face) for Read/Write/ComputeGoalHeading tests.
struct FakeRoutingSlot {
    void *mSelfVTable = nullptr;
    void *mVTable[64] = {};
    FakeSlotData mSlotData;
    int32_t mRefs = 100;
    bool mFlag4000 = false;
    bool mFlag8000 = false;
    bool mAllowsAny = false;
    bool mIsFacingToward = false;
    bool mIsContainerSlot = false;
    bool mUsesWorldOrientation = false;
    bool mUsesFixedPosition = false;
    bool mIgnoresActorRadius = false;
    bool mNegatesActorRadius = false;
    bool mRandomizesScore = false;
    uint8_t mDirMask = 0;
    float mMinDist = 0.0f;
    float mDesiredDist = 0.0f;
    float mMaxDist = 0.0f;
    int32_t mFacing = 0;
    int32_t mParamIdx = -1;
    int32_t mParamVal = -1;
    std::vector<std::string> *mLog = nullptr;
    std::string mTag = "rslot";

    static uint32_t __fastcall AddRefThunk(FakeRoutingSlot *s, void *)
    {
        if (s->mLog) s->mLog->push_back("AddRef:" + s->mTag);
        return static_cast<uint32_t>(++s->mRefs);
    }
    static uint32_t __fastcall ReleaseThunk(FakeRoutingSlot *s, void *)
    {
        if (s->mLog) s->mLog->push_back("Release:" + s->mTag);
        return static_cast<uint32_t>(--s->mRefs);
    }
    static void *__fastcall GetSlotDataThunk(FakeRoutingSlot *s, void *) { return s->mSlotData.AsIface(); }
    static bool __fastcall AllowsAnyThunk(FakeRoutingSlot *s, void *) { return s->mAllowsAny; }
    static uint32_t __fastcall IsFacingTowardThunk(FakeRoutingSlot *s, void *) { return s->mIsFacingToward ? 1u : 0u; }
    static bool __fastcall NegatesRadiusThunk(FakeRoutingSlot *s, void *) { return s->mNegatesActorRadius; }
    static bool __fastcall NoRadiusThunk(FakeRoutingSlot *s, void *) { return s->mIgnoresActorRadius; }
    static bool __fastcall RandomizesScoreThunk(FakeRoutingSlot *s, void *) { return s->mRandomizesScore; }
    static bool __fastcall UsesFixedPosThunk(FakeRoutingSlot *s, void *) { return s->mUsesFixedPosition; }
    static bool __fastcall IsContainerSlotThunk(FakeRoutingSlot *s, void *) { return s->mIsContainerSlot; }
    static bool __fastcall UsesWorldOrientThunk(FakeRoutingSlot *s, void *) { return s->mUsesWorldOrientation; }
    static void __fastcall ClearDirsThunk(FakeRoutingSlot *s, void *)
    {
        s->mDirMask = 0;
        s->mAllowsAny = true;
    }
    static bool __fastcall HasDirThunk(FakeRoutingSlot *s, void *, int32_t d)
    {
        return (d >= 0 && d < 8) && ((s->mDirMask & (1u << d)) != 0);
    }
    static void __fastcall AddDirThunk(FakeRoutingSlot *s, void *, int32_t d)
    {
        if (d >= 0 && d < 8) s->mDirMask = static_cast<uint8_t>(s->mDirMask | (1u << d));
    }
    static bool __fastcall IsFacingAnyThunk(FakeRoutingSlot *s, void *) { return s->mFacing == -3; }
    static void __fastcall SetFacingAnyThunk(FakeRoutingSlot *s, void *) { s->mFacing = -3; }
    static bool __fastcall IsFacingAwayThunk(FakeRoutingSlot *s, void *) { return s->mFacing == -2; }
    static void __fastcall SetFacingAwayThunk(FakeRoutingSlot *s, void *) { s->mFacing = -2; }
    static int32_t __fastcall GetFacingThunk(FakeRoutingSlot *s, void *) { return s->mFacing; }
    static void __fastcall SetFacingThunk(FakeRoutingSlot *s, void *, int32_t dir) { s->mFacing = dir; }
    static void __fastcall SetFlag4000Thunk(FakeRoutingSlot *s, void *, bool v) { s->mFlag4000 = v; }
    static bool __fastcall GetFlag4000Thunk(FakeRoutingSlot *s, void *) { return s->mFlag4000; }
    static void __fastcall SetFlag8000Thunk(FakeRoutingSlot *s, void *, bool v) { s->mFlag8000 = v; }
    static bool __fastcall GetFlag8000Thunk(FakeRoutingSlot *s, void *) { return s->mFlag8000; }
    static float __fastcall GetDesiredDistThunk(FakeRoutingSlot *s, void *) { return s->mDesiredDist; }
    static void __fastcall SetDistancesThunk(FakeRoutingSlot *s, void *, float a, float b, float c)
    {
        s->mMinDist = a;
        s->mDesiredDist = b;
        s->mMaxDist = c;
    }
    static void __fastcall SetSlotParamThunk(FakeRoutingSlot *s, void *, int32_t idx, int32_t val)
    {
        s->mParamIdx = idx;
        s->mParamVal = val;
    }

    FakeRoutingSlot()
    {
        mSelfVTable = mVTable;
        mVTable[1] = reinterpret_cast<void *>(&AddRefThunk);
        mVTable[2] = reinterpret_cast<void *>(&ReleaseThunk);
        mVTable[3] = reinterpret_cast<void *>(&GetSlotDataThunk);
        mVTable[5] = reinterpret_cast<void *>(&AllowsAnyThunk);
        mVTable[6] = reinterpret_cast<void *>(&ClearDirsThunk);
        mVTable[7] = reinterpret_cast<void *>(&HasDirThunk);
        mVTable[8] = reinterpret_cast<void *>(&AddDirThunk);
        mVTable[9] = reinterpret_cast<void *>(&IsFacingAnyThunk);
        mVTable[10] = reinterpret_cast<void *>(&SetFacingAnyThunk);
        mVTable[11] = reinterpret_cast<void *>(&IsFacingAwayThunk);
        mVTable[12] = reinterpret_cast<void *>(&SetFacingAwayThunk);
        mVTable[13] = reinterpret_cast<void *>(&IsFacingTowardThunk);
        mVTable[15] = reinterpret_cast<void *>(&GetFacingThunk);
        mVTable[16] = reinterpret_cast<void *>(&SetFacingThunk);
        mVTable[23] = reinterpret_cast<void *>(&NegatesRadiusThunk);
        mVTable[25] = reinterpret_cast<void *>(&NoRadiusThunk);
        mVTable[30] = reinterpret_cast<void *>(&RandomizesScoreThunk);
        mVTable[33] = reinterpret_cast<void *>(&SetFlag4000Thunk);
        mVTable[34] = reinterpret_cast<void *>(&GetFlag4000Thunk);
        mVTable[35] = reinterpret_cast<void *>(&SetFlag8000Thunk);
        mVTable[36] = reinterpret_cast<void *>(&GetFlag8000Thunk);
        mVTable[40] = reinterpret_cast<void *>(&UsesFixedPosThunk);
        mVTable[45] = reinterpret_cast<void *>(&IsContainerSlotThunk);
        mVTable[47] = reinterpret_cast<void *>(&GetDesiredDistThunk);
        mVTable[52] = reinterpret_cast<void *>(&SetDistancesThunk);
        mVTable[55] = reinterpret_cast<void *>(&SetSlotParamThunk);
        mVTable[59] = reinterpret_cast<void *>(&UsesWorldOrientThunk);
    }
    cIGZUnknown *AsUnknown() { return reinterpret_cast<cIGZUnknown *>(&mSelfVTable); }
};

// Simple in-memory cIGZIStream / cIGZOStream pair for Read/Write differential tests.
struct MemOutStream : cIGZOStream {
    std::vector<uint8_t> mBytes;

    template <typename T> uint32_t Push(T v)
    {
        const size_t off = mBytes.size();
        mBytes.resize(off + sizeof(T));
        std::memcpy(mBytes.data() + off, &v, sizeof(T));
        return 1;
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Flush() override { return 1; }
    uint32_t SetSint8(int8_t v) override { return Push(v); }
    uint32_t SetUint8(uint8_t v) override { return Push(v); }
    uint32_t SetSint16(int16_t v) override { return Push(v); }
    uint32_t SetUint16(uint16_t v) override { return Push(v); }
    uint32_t SetSint32(int32_t v) override { return Push(v); }
    uint32_t SetUint32(uint32_t v) override { return Push(v); }
    uint32_t SetSint64(int64_t v) override { return Push(v); }
    uint32_t SetUint64(uint64_t v) override { return Push(v); }
    uint32_t SetFloat32(float v) override { return Push(v); }
    uint32_t SetFloat64(double v) override { return Push(v); }
    uint8_t SetRZCharStr(const char *) override { return 1; }
    uint32_t SetGZStr(const cIGZString *) override { return 1; }
    uint32_t SetGZSerializable(cIGZSerializable *) override { return 1; }
    uint32_t SetVoid(const void *d, uint32_t n) override
    {
        const auto *p = static_cast<const uint8_t *>(d);
        mBytes.insert(mBytes.end(), p, p + n);
        return 1;
    }
    uint32_t GetError() override { return 0; }
    void *SetOwner(cIGZVariant *) override { return nullptr; }
    cIGZVariant *GetOwner() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override
    {
        mBytes.clear();
        return true;
    }
};

struct MemInStream : cIGZIStream {
    std::vector<uint8_t> mBytes;
    size_t mPos = 0;

    template <typename T> bool Pop(T *out)
    {
        if (mPos + sizeof(T) > mBytes.size()) return false;
        std::memcpy(out, mBytes.data() + mPos, sizeof(T));
        mPos += sizeof(T);
        return true;
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Skip(uint32_t n) override
    {
        mPos += n;
        return 1;
    }
    bool GetSint8(int8_t *v) override { return Pop(v); }
    bool GetUint8(uint8_t *v) override { return Pop(v); }
    bool GetSint16(int16_t *v) override { return Pop(v); }
    bool GetUint16(uint16_t *v) override { return Pop(v); }
    bool GetSint32(int32_t *v) override { return Pop(v); }
    bool GetUint32(uint32_t *v) override { return Pop(v); }
    bool GetSint64(int64_t *v) override { return Pop(v); }
    bool GetUint64(uint64_t *v) override { return Pop(v); }
    bool GetFloat32(float *v) override { return Pop(v); }
    bool GetFloat64(double *v) override { return Pop(v); }
    uint8_t GetRZCharStr(char *, uint32_t) override { return 1; }
    uint8_t GetGZStr(cIGZString *) override { return 1; }
    uint32_t GetGZSerializable(cIGZSerializable *) override { return 1; }
    uint32_t GetVoid(void *d, uint32_t n) override
    {
        if (mPos + n > mBytes.size()) return 0;
        std::memcpy(d, mBytes.data() + mPos, n);
        mPos += n;
        return 1;
    }
    uint32_t GetError() override { return 0; }
    void *SetOwner(cIGZVariant *) override { return nullptr; }
    cIGZVariant *GetOwner() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override
    {
        mPos = 0;
        return true;
    }
};

// Custom GetClassObject handler for GZCOM()->GetClassObject(kRoutingSlotClsid, kRoutingSlotIid, &out).
cIGZUnknown *gProvidedRoutingSlot = nullptr;

uint32_t CustomClassObject(svcfx::Obj *, uint32_t *a)
{
    cIGZUnknown *result = nullptr;
    uint32_t ok = 0;
    if (a[0] == kRoutingSlotClsid && a[1] == kRoutingSlotIid && gProvidedRoutingSlot) {
        gProvidedRoutingSlot->AddRef();
        result = gProvidedRoutingSlot;
        ok = 1;
    }
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(a[2])), &result, sizeof(result));
    return ok;
}

// Compare every observable field of two cTSRoute instances.
// Compares all 11 defined fields of cTSRouteGoal (skipping named UNKNOWN field mUnidentified0A at +0x0a, which is left
// uninitialized on the stack by the original in AddSeatedSlotGoal 0x4e2250 / AddRoutingSlotGoals 0x4e46f0 /
// OnRadialSearchSample 0x4e7ad0).
bool CompareGoal(const cTSRouteGoal &ga, const cTSRouteGoal &gb)
{
    return ga.mPosition.mX == gb.mPosition.mX && ga.mPosition.mY == gb.mPosition.mY && ga.mLevel == gb.mLevel &&
           ga.mScore == gb.mScore && ga.mSeatObjectId == gb.mSeatObjectId && ga.mFacingNotch == gb.mFacingNotch &&
           ga.mSlotIndex == gb.mSlotIndex && ga.mContainerId == gb.mContainerId &&
           ga.mContainerSlot == gb.mContainerSlot && ga.mSelected == gb.mSelected && ga.mExcluded == gb.mExcluded;
}

// Note: original factory 0x4e4010 and Initialize 0x4e1cb0 do not write mAttachedObjectParam (+0xb0), so it is only
// compared when `checkAttachedParam` is true (after SetAttachedObject has been called on both sides).
void CompareRoutes(difftest::Context &ctx, const cTSRoute &a, const cTSRoute &b, bool checkAttachedParam = false)
{
    ROUTE_EQ(a.mRoutingSlot.Get(), b.mRoutingSlot.Get());
    ROUTE_EQ(a.mActor.Get(), b.mActor.Get());
    ROUTE_EQ(a.mGoalObject.Get(), b.mGoalObject.Get());
    ROUTE_EQ(a.mDestObject.Get(), b.mDestObject.Get());
    ROUTE_EQ(a.mSelectedGoalIndex, b.mSelectedGoalIndex);
    ROUTE_EQ(a.mStepState, b.mStepState);
    ROUTE_EQ(a.mStepTries, b.mStepTries);
    ROUTE_EQ(a.mStepAsideBlockerId, b.mStepAsideBlockerId);
    ROUTE_EQ(a.mBlockedAnimationCount, b.mBlockedAnimationCount);
    ROUTE_EQ(a.mWaitStartTick, b.mWaitStartTick);
    ROUTE_EQ(a.mWaitAnimationCount, b.mWaitAnimationCount);
    ROUTE_EQ(a.mDestPosition.mX, b.mDestPosition.mX);
    ROUTE_EQ(a.mDestPosition.mY, b.mDestPosition.mY);
    ROUTE_EQ(a.mOriginPosition.mX, b.mOriginPosition.mX);
    ROUTE_EQ(a.mOriginPosition.mY, b.mOriginPosition.mY);
    ROUTE_EQ(a.mSegmentStartFacing, b.mSegmentStartFacing);
    ROUTE_EQ(a.mStartFacing, b.mStartFacing);
    ROUTE_EQ(a.mStartSpeed, b.mStartSpeed);
    ROUTE_EQ(a.mLastCheckDistance, b.mLastCheckDistance);
    ROUTE_EQ(a.mLastCheckParam, b.mLastCheckParam);
    ROUTE_EQ(a.mLastCheckSegmentStart, b.mLastCheckSegmentStart);
    ROUTE_EQ(a.mLastCheckOwnerId, b.mLastCheckOwnerId);
    ROUTE_EQ(a.mDestRoom, b.mDestRoom);
    ROUTE_EQ(a.mGoalRoom, b.mGoalRoom);
    ROUTE_EQ(a.mHasStepped, b.mHasStepped);
    ROUTE_EQ(a.mAttachedObject.Get(), b.mAttachedObject.Get());
    ROUTE_EQ(a.mAttachedRouteSucceeded, b.mAttachedRouteSucceeded);
    ROUTE_EQ(a.mStatus, b.mStatus);
    ROUTE_EQ(a.mBlockingObjectId, b.mBlockingObjectId);
    ROUTE_EQ(a.mWalkGait, b.mWalkGait);
    ROUTE_EQ(std::memcmp(a.mReplanTreeArgs, b.mReplanTreeArgs, sizeof(a.mReplanTreeArgs)), 0);
    ROUTE_EQ(std::memcmp(a.mProgressTreeArgs, b.mProgressTreeArgs, sizeof(a.mProgressTreeArgs)), 0);
    ROUTE_EQ(a.mStartTreeHasRun, b.mStartTreeHasRun);
    ROUTE_EQ(a.mEndTreeHasRun, b.mEndTreeHasRun);
    ROUTE_EQ(a.mJoinsWalk, b.mJoinsWalk);
    if (checkAttachedParam) {
        ROUTE_EQ(a.mAttachedObjectParam, b.mAttachedObjectParam);
    }
    ROUTE_EQ(a.mMaxGoals, b.mMaxGoals);
    ROUTE_EQ(a.mMaxGoalSamples, b.mMaxGoalSamples);
    ROUTE_EQ(a.mRefCount, b.mRefCount);
    ROUTE_EQ(a.mRunningTreeId, b.mRunningTreeId);
    ROUTE_EQ(a.mRunningStackObjectId, b.mRunningStackObjectId);
    ROUTE_EQ(a.mRunningOnObjectId, b.mRunningOnObjectId);
    ROUTE_EQ(a.mRunningNodeIndex, b.mRunningNodeIndex);
    ROUTE_EQ(a.mGoals.size(), b.mGoals.size());
    for (size_t i = 0; i < a.mGoals.size(); ++i) {
        ROUTE_CHECK(CompareGoal(a.mGoals[i], b.mGoals[i]));
    }
    ROUTE_EQ(a.mPath.Get(), b.mPath.Get());
    ROUTE_EQ(a.mSegmentStart, b.mSegmentStart);
    ROUTE_EQ(a.mSegmentEnd, b.mSegmentEnd);
    ROUTE_EQ(a.mSegmentFraction, b.mSegmentFraction);
    ROUTE_EQ(a.mSegmentStartKey, b.mSegmentStartKey);
    ROUTE_EQ(a.mSegmentEndTick, b.mSegmentEndTick);
    ROUTE_EQ(a.mSegmentSpeed, b.mSegmentSpeed);
    ROUTE_EQ(a.mSegmentBlendFromSpeed, b.mSegmentBlendFromSpeed);
    ROUTE_EQ(a.mSegmentEndKey, b.mSegmentEndKey);
    ROUTE_EQ(a.mSegmentEndSpeed, b.mSegmentEndSpeed);
    ROUTE_EQ(a.mSegmentEndBlend, b.mSegmentEndBlend);
    ROUTE_EQ(a.mWalkStartKey, b.mWalkStartKey);
    ROUTE_EQ(a.mWalkSpeed, b.mWalkSpeed);
    ROUTE_EQ(a.mWalkBlendFromSpeed, b.mWalkBlendFromSpeed);
    ROUTE_EQ(a.mWalkEndFacing, b.mWalkEndFacing);
    ROUTE_EQ(a.mWalkSegmentEndTick, b.mWalkSegmentEndTick);
    ROUTE_EQ(a.mHasSegment, b.mHasSegment);
    ROUTE_EQ(a.mIsIntermediateRoute, b.mIsIntermediateRoute);
    ROUTE_EQ(a.mIsStepAsideRoute, b.mIsStepAsideRoute);
    ROUTE_EQ(a.mIgnoresPeople, b.mIgnoresPeople);
    ROUTE_EQ(a.mResumesLoadedWalk, b.mResumesLoadedWalk);
    ROUTE_EQ(a.mStepAsideCount, b.mStepAsideCount);
    ROUTE_EQ(a.mBlockedTreeQueued, b.mBlockedTreeQueued);
    ROUTE_EQ(a.mActorPersonData44, b.mActorPersonData44);
    ROUTE_EQ(a.mLookAheadMarkerId, b.mLookAheadMarkerId);
    ROUTE_EQ(a.mStartTag, b.mStartTag);
    ROUTE_EQ(a.mStartSeatId, b.mStartSeatId);
    ROUTE_EQ(a.mCurrentPointIndex, b.mCurrentPointIndex);
    ROUTE_EQ(a.mIgnoresWalls, b.mIgnoresWalls);
    ROUTE_EQ(a.mObjectMap.size(), b.mObjectMap.size());
    for (const auto &kv : a.mObjectMap) {
        auto it = b.mObjectMap.find(kv.first);
        ROUTE_CHECK(it != b.mObjectMap.end());
        ROUTE_EQ(kv.second.mX, it->second.mX);
        ROUTE_EQ(kv.second.mY, it->second.mY);
    }
}

// Minimal fake cITSRouteManager for end-to-end PlanPath/TestPlanPath tests.
struct FakeRouteManager {
    void *mSelfVTable = nullptr;
    void *mVTable[40] = {};
    bool mFindPathReturn = false;
    int mCalls = 0;
    bool mHadOutPath = false;
    void *mLastOutInfo = nullptr;
    nPathPlanner::cIPath *mAssignPath = nullptr;
    int32_t mChosenStart = 0;
    int32_t mChosenGoal = 0;

    static bool __fastcall FindPathThunk(FakeRouteManager *s, void *, uint32_t,
                                         const std::vector<nPathPlanner::RouteGoal> *, uint32_t, uint32_t,
                                         uint32_t outPathAddr, uint32_t outStartAddr, uint32_t outGoalAddr, uint32_t,
                                         uint32_t outInfoAddr)
    {
        ++s->mCalls;
        void *rawOutPath = reinterpret_cast<void *>(static_cast<uintptr_t>(outPathAddr));
        auto **outPath = static_cast<nPathPlanner::cIPath **>(rawOutPath);
        s->mHadOutPath = (outPath != nullptr);
        s->mLastOutInfo = reinterpret_cast<void *>(outInfoAddr);
        if (outStartAddr) *reinterpret_cast<int32_t *>(outStartAddr) = s->mChosenStart;
        if (outGoalAddr) *reinterpret_cast<int32_t *>(outGoalAddr) = s->mChosenGoal;
        if (s->mFindPathReturn && outPath && s->mAssignPath) {
            s->mAssignPath->AddRef();
            *outPath = s->mAssignPath;
        }
        return s->mFindPathReturn;
    }

    FakeRouteManager()
    {
        mSelfVTable = mVTable;
        mVTable[35] = reinterpret_cast<void *>(&FindPathThunk);
    }
    void *AsIface() { return &mSelfVTable; }
};

} // namespace

// Lifecycle: Create (0x4e4010), ~cTSRoute (0x4e0c30), DeletingDestructor (0x4e0e10), QueryInterface (0x4e5e10),
// AddRef (0x4e0e80), Release (0x4e5e40), InitRoute (0x4e5210), Initialize (0x4e1cb0).
DIFF_TEST(TSRoute_Lifecycle, 0x4e4010)
{
    lotfx::Scope scope;
    lotfx::Build();
    FakeWorldDB fakeWorld;
    scope.globals.Set(worldsvc::kWorldDbCell, fakeWorld.AsIface());

    auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();
    ROUTE_CHECK(orig != nullptr);
    ROUTE_CHECK(ours != nullptr);
    ROUTE_CHECK(vtpair::IsTableOf(ReadVTableWord(orig), vtpair::Side::Original, cTSRoute::kVTable));
    ROUTE_CHECK(vtpair::IsTableOf(ReadVTableWord(ours), vtpair::Side::Ours, cTSRoute::kVTable));
    CompareRoutes(ctx, *orig, *ours);

    // QueryInterface (0x4e5e10)
    const uint32_t iids[] = {0, kUnknownIid, 2, cITSRoute::kIid, cTSRoute::kClassId, 0xffffffffu};
    for (uint32_t iid : iids) {
        void *oOut = reinterpret_cast<void *>(static_cast<uintptr_t>(0xdeadbeef));
        void *uOut = reinterpret_cast<void *>(static_cast<uintptr_t>(0xdeadbeef));
        const bool oOk = orig->QueryInterface(iid, &oOut);
        const bool uOk = ours->QueryInterface(iid, &uOut);
        ROUTE_EQ(oOk, uOk);
        if (oOk) {
            ROUTE_EQ(oOut, static_cast<void *>(orig));
            ROUTE_EQ(uOut, static_cast<void *>(ours));
        } else {
            ROUTE_EQ(oOut, reinterpret_cast<void *>(static_cast<uintptr_t>(0xdeadbeef)));
            ROUTE_EQ(uOut, reinterpret_cast<void *>(static_cast<uintptr_t>(0xdeadbeef)));
        }
        ROUTE_EQ(orig->mRefCount, ours->mRefCount);
    }

    // AddRef (0x4e0e80) & Release (0x4e5e40)
    ROUTE_EQ(orig->AddRef(), ours->AddRef());
    ROUTE_EQ(orig->Release(), ours->Release());
    ROUTE_EQ(orig->Release(), ours->Release());

    // InitRoute (0x4e5210) -> Initialize (0x4e1cb0)
    std::vector<std::string> oLog, uLog;
    FakePersonFace oPersonFace, uPersonFace;
    oPersonFace.mData44 = 0x1234;
    uPersonFace.mData44 = 0x1234;
    oPersonFace.mLog = &oLog;
    uPersonFace.mLog = &uLog;

    FakeTSObject oActor, uActor, oDest, uDest, oGoal, uGoal;
    oActor.mTag = uActor.mTag = "actor";
    oDest.mTag = uDest.mTag = "dest";
    oGoal.mTag = uGoal.mTag = "goal";
    oActor.mLog = oDest.mLog = oGoal.mLog = &oLog;
    uActor.mLog = uDest.mLog = uGoal.mLog = &uLog;
    oActor.mPersonFace = &oPersonFace;
    uActor.mPersonFace = &uPersonFace;
    oDest.mFixedPos = uDest.mFixedPos = {0x12345, 0x67890};
    oDest.mWorldPos[0] = uDest.mWorldPos[0] = 2.5f;
    oDest.mWorldPos[1] = uDest.mWorldPos[1] = 3.5f;
    oGoal.mWorldPos[0] = uGoal.mWorldPos[0] = 4.5f;
    oGoal.mWorldPos[1] = uGoal.mWorldPos[1] = 5.5f;

    FakeRoutingSlot oSlot, uSlot;
    oSlot.mTag = uSlot.mTag = "slot";
    oSlot.mLog = &oLog;
    uSlot.mLog = &uLog;

    FakeUnknown oAttach, uAttach;
    oAttach.mTag = uAttach.mTag = "attach";
    oAttach.mLog = &oLog;
    uAttach.mLog = &uLog;
    FakePath oPath, uPath;
    oPath.mLog = &oLog;
    uPath.mLog = &uLog;

    orig->SetAttachedObject(&oAttach, 77);
    ours->SetAttachedObject(&uAttach, 77);
    SimFixedPoint entry{11, 22};
    orig->SetObjectMapEntry(5, &entry);
    ours->SetObjectMapEntry(5, &entry);
    orig->mPath.Assign(&oPath);
    ours->mPath.Assign(&uPath);

    oLog.clear();
    uLog.clear();
    ROUTE_EQ(orig->InitRoute(oActor.AsUnknown(), oDest.AsUnknown(), oGoal.AsUnknown(), oSlot.AsUnknown(), 1, 0, 1),
             ours->InitRoute(uActor.AsUnknown(), uDest.AsUnknown(), uGoal.AsUnknown(), uSlot.AsUnknown(), 1, 0, 1));
    ROUTE_EQ(oLog.size(), uLog.size());
    for (size_t i = 0; i < oLog.size(); ++i) ROUTE_EQ(oLog[i], uLog[i]);
    ROUTE_EQ(orig->mActorPersonData44, ours->mActorPersonData44);
    ROUTE_EQ(orig->mDestRoom, ours->mDestRoom);
    ROUTE_EQ(orig->mGoalRoom, ours->mGoalRoom);
    ROUTE_EQ(orig->mOriginPosition.mX, ours->mOriginPosition.mX);
    ROUTE_EQ(orig->mOriginPosition.mY, ours->mOriginPosition.mY);
    ROUTE_EQ(orig->mDestPosition.mX, ours->mDestPosition.mX);
    ROUTE_EQ(orig->mDestPosition.mY, ours->mDestPosition.mY);
    ROUTE_EQ(orig->mObjectMap.size(), ours->mObjectMap.size());
    ROUTE_EQ(orig->mIsIntermediateRoute, ours->mIsIntermediateRoute);
    ROUTE_EQ(orig->mIgnoresPeople, ours->mIgnoresPeople);
    ROUTE_EQ(orig->mIgnoresWalls, ours->mIgnoresWalls);

    // Passing null routingSlot preserves existing mRoutingSlot; actor without person face yields 0.
    oActor.mPersonFace = nullptr;
    uActor.mPersonFace = nullptr;
    ROUTE_EQ(orig->InitRoute(oActor.AsUnknown(), nullptr, nullptr, nullptr, 0, 1, 0),
             ours->InitRoute(uActor.AsUnknown(), nullptr, nullptr, nullptr, 0, 1, 0));
    ROUTE_EQ(orig->GetRoutingSlot(), oSlot.AsUnknown());
    ROUTE_EQ(ours->GetRoutingSlot(), uSlot.AsUnknown());
    ROUTE_EQ(orig->mActorPersonData44, static_cast<uint16_t>(0));
    ROUTE_EQ(ours->mActorPersonData44, static_cast<uint16_t>(0));

    // Attach all 6 counted refs + goals + map entries, then Release to 0 and verify exact teardown & free.
    orig->SetAttachedObject(&oAttach, 99);
    ours->SetAttachedObject(&uAttach, 99);
    orig->mPath.Assign(&oPath);
    ours->mPath.Assign(&uPath);
    orig->mGoalObject.Assign(oGoal.AsUnknown());
    ours->mGoalObject.Assign(uGoal.AsUnknown());
    orig->mDestObject.Assign(oDest.AsUnknown());
    ours->mDestObject.Assign(uDest.AsUnknown());
    cTSRouteGoal g{};
    g.mScore = 4.5f;
    orig->AddGoal(&g);
    ours->AddGoal(&g);
    orig->SetObjectMapEntry(12, &entry);
    ours->SetObjectMapEntry(12, &entry);

    oLog.clear();
    uLog.clear();
    size_t oFrees = 0, uFrees = 0;
    {
        difftest::FreeRecorder rec;
        ROUTE_EQ(orig->Release(), 0u);
        oFrees = rec.Count();
    }
    {
        difftest::FreeRecorder rec;
        ROUTE_EQ(ours->Release(), 0u);
        uFrees = rec.Count();
    }
    ROUTE_EQ(oLog.size(), uLog.size());
    for (size_t i = 0; i < oLog.size(); ++i) ROUTE_EQ(oLog[i], uLog[i]);
    ROUTE_CHECK(oFrees > 0);
    ROUTE_EQ(oFrees, uFrees);

    // Deleting destructor flags=0 (in-place destroy without freeing) on aligned placement storage:
    // compare our slot 123 against original 0x4e0e10 with identical container contents.
    alignas(cTSRoute) uint8_t origStorage[sizeof(cTSRoute)];
    auto *origPlaced = ::new (origStorage) cTSRoute();
    origPlaced->SetObjectMapEntry(3, &entry);
    origPlaced->AddGoal(&g);
    auto origDtorSlot = ctx.Original<DeletingDtorRouteFn>(0x4e0e10);
    size_t origPlaceFrees = 0;
    {
        difftest::FreeRecorder rec;
        cTSRoute *ret = origDtorSlot(origPlaced, nullptr, 0);
        ROUTE_EQ(ret, origPlaced);
        origPlaceFrees = rec.Count();
    }

    alignas(cTSRoute) uint8_t storage[sizeof(cTSRoute)];
    auto *placed = ::new (storage) cTSRoute();
    placed->SetObjectMapEntry(3, &entry);
    placed->AddGoal(&g);
    void *const *vtablePtr = nullptr;
    std::memcpy(&vtablePtr, placed, sizeof(vtablePtr));
    auto dtorSlot = reinterpret_cast<DeletingDtorRouteFn>(vtablePtr[123]);
    size_t placeFrees = 0;
    {
        difftest::FreeRecorder rec;
        cTSRoute *ret = dtorSlot(placed, nullptr, 0);
        ROUTE_EQ(ret, placed);
        placeFrees = rec.Count();
    }
    // Container buffers (map sentinel + node + vector) are freed, but NOT the object storage itself.
    ROUTE_CHECK(origPlaceFrees > 0);
    ROUTE_EQ(origPlaceFrees, placeFrees);
}

// All trivial, folded, container, and map accessors across slots 5..125.
DIFF_TEST(TSRoute_AccessorsAndMap, 0x4e8060)
{
    lotfx::Scope scope;
    lotfx::Build();
    auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();

    // Slots 5 & 6: SetRunningElement / GetRunningElement
    orig->SetRunningElement(-12, 0xabcd, 345, -678);
    ours->SetRunningElement(-12, 0xabcd, 345, -678);
    int16_t oa = 0, oc = 0, od = 0, ua = 0, uc = 0, ud = 0;
    uint16_t ob = 0, ub = 0;
    orig->GetRunningElement(&oa, &ob, &oc, &od);
    ours->GetRunningElement(&ua, &ub, &uc, &ud);
    ROUTE_EQ(oa, ua);
    ROUTE_EQ(ob, ub);
    ROUTE_EQ(oc, uc);
    ROUTE_EQ(od, ud);

    // Slots 12, 26, 27, 124, 125
    ROUTE_EQ(orig->GetPath(), ours->GetPath());
    orig->SetUnidentified126(1234);
    ours->SetUnidentified126(1234);
    orig->SetUnidentified128(-567);
    ours->SetUnidentified128(-567);
    ROUTE_EQ(orig->GetUnidentified126(), ours->GetUnidentified126());
    ROUTE_EQ(orig->GetUnidentified128(), ours->GetUnidentified128());

    // Slots 30..58
    orig->SetWalkGait(-42);
    ours->SetWalkGait(-42);
    orig->SetSegmentFraction(0.375f);
    ours->SetSegmentFraction(0.375f);
    orig->SetSegmentStartKey(1.25f);
    ours->SetSegmentStartKey(1.25f);
    orig->SetSegmentEndTick(0x13572468u);
    ours->SetSegmentEndTick(0x13572468u);
    orig->SetSegmentSpeed(2.5f);
    ours->SetSegmentSpeed(2.5f);
    orig->SetSegmentBlendFromSpeed(3.5f);
    ours->SetSegmentBlendFromSpeed(3.5f);
    orig->SetSegmentEndKey(4.5f);
    ours->SetSegmentEndKey(4.5f);
    orig->SetSegmentEndSpeed(5.5f);
    ours->SetSegmentEndSpeed(5.5f);
    orig->SetSegmentEndBlend(6.5f);
    ours->SetSegmentEndBlend(6.5f);
    orig->SetWalkStartKey(7.25f);
    ours->SetWalkStartKey(7.25f);
    orig->SetWalkSpeed(8.25f);
    ours->SetWalkSpeed(8.25f);
    orig->SetWalkBlendFromSpeed(9.25f);
    ours->SetWalkBlendFromSpeed(9.25f);
    orig->SetWalkEndFacing(10.25f);
    ours->SetWalkEndFacing(10.25f);
    ROUTE_EQ(orig->GetWalkStartKey(), ours->GetWalkStartKey());
    ROUTE_EQ(orig->GetWalkSpeed(), ours->GetWalkSpeed());
    ROUTE_EQ(orig->GetWalkBlendFromSpeed(), ours->GetWalkBlendFromSpeed());
    ROUTE_EQ(orig->GetWalkEndFacing(), ours->GetWalkEndFacing());
    orig->SetWalkSegmentEndTick(-98765);
    ours->SetWalkSegmentEndTick(-98765);
    ROUTE_EQ(orig->GetWalkSegmentEndTick(), ours->GetWalkSegmentEndTick());
    orig->SetResumesLoadedWalk(1);
    ours->SetResumesLoadedWalk(1);
    ROUTE_EQ(orig->GetResumesLoadedWalk(), ours->GetResumesLoadedWalk());
    ROUTE_EQ(orig->IsIntermediateRoute(), ours->IsIntermediateRoute());
    orig->SetIsStepAsideRoute(1);
    ours->SetIsStepAsideRoute(1);
    ROUTE_EQ(orig->IsStepAsideRoute(), ours->IsStepAsideRoute());
    orig->SetStepAsideCount(0xfeedfaceu);
    ours->SetStepAsideCount(0xfeedfaceu);
    ROUTE_EQ(orig->GetStepAsideCount(), ours->GetStepAsideCount());
    orig->SetBlockedTreeQueued(1);
    ours->SetBlockedTreeQueued(1);
    ROUTE_EQ(orig->GetBlockedTreeQueued(), ours->GetBlockedTreeQueued());
    orig->IncrementPointIndex();
    ours->IncrementPointIndex();
    orig->IncrementPointIndex();
    ours->IncrementPointIndex();
    ROUTE_EQ(orig->mCurrentPointIndex, ours->mCurrentPointIndex);

    // Slots 61..68: goals vector & selection
    ROUTE_EQ(orig->GetGoalCount(), 0);
    ROUTE_EQ(ours->GetGoalCount(), 0);
    ROUTE_EQ(orig->HasSelectedGoal(), ours->HasSelectedGoal());
    for (int i = 0; i < 10; ++i) {
        cTSRouteGoal g{};
        g.mPosition = {i * 100, i * 200};
        g.mScore = static_cast<float>(i) + 0.5f;
        g.mSlotIndex = static_cast<int16_t>(i);
        orig->AddGoal(&g);
        ours->AddGoal(&g);
    }
    ROUTE_EQ(orig->GetGoalCount(), ours->GetGoalCount());
    ROUTE_EQ(orig->GetGoal(4)->mScore, ours->GetGoal(4)->mScore);
    orig->SetSelectedGoalIndex(4);
    ours->SetSelectedGoalIndex(4);
    ROUTE_EQ(orig->HasSelectedGoal(), ours->HasSelectedGoal());
    ROUTE_EQ(orig->GetSelectedGoal()->mSlotIndex, ours->GetSelectedGoal()->mSlotIndex);
    orig->ClearSelectedGoal();
    ours->ClearSelectedGoal();
    ROUTE_EQ(orig->HasSelectedGoal(), ours->HasSelectedGoal());
    ROUTE_EQ(orig->GetGoal(4)->mScore, 0.0f);
    ROUTE_EQ(ours->GetGoal(4)->mScore, 0.0f);
    orig->SetSelectedGoalIndex(99);
    ours->SetSelectedGoalIndex(99);
    orig->ClearSelectedGoal();
    ours->ClearSelectedGoal();
    ROUTE_EQ(orig->mSelectedGoalIndex, -1);
    ROUTE_EQ(ours->mSelectedGoalIndex, -1);
    orig->SetSelectedGoalIndex(-5);
    ours->SetSelectedGoalIndex(-5);
    orig->ClearSelectedGoal();
    ours->ClearSelectedGoal();
    ROUTE_EQ(orig->mSelectedGoalIndex, -1);
    ROUTE_EQ(ours->mSelectedGoalIndex, -1);
    orig->ClearGoals();
    ours->ClearGoals();
    ROUTE_EQ(orig->GetGoalCount(), 0);
    ROUTE_EQ(ours->GetGoalCount(), 0);

    // Slots 69..71, 75..120
    ROUTE_EQ(orig->GetRoutingSlot(), ours->GetRoutingSlot());
    ROUTE_EQ(orig->GetGoalObject(), ours->GetGoalObject());
    ROUTE_EQ(orig->GetDestObject(), ours->GetDestObject());

    orig->SetStepState(-77);
    ours->SetStepState(-77);
    ROUTE_EQ(orig->GetStepState(), ours->GetStepState());
    orig->SetStepTries(0x11223344u);
    ours->SetStepTries(0x11223344u);
    ROUTE_EQ(orig->GetStepTries(), ours->GetStepTries());
    orig->SetStepAsideBlockerId(0x5566u);
    ours->SetStepAsideBlockerId(0x5566u);
    ROUTE_EQ(orig->GetStepAsideBlockerId(), ours->GetStepAsideBlockerId());
    orig->SetBlockedAnimationCount(0x7788u);
    ours->SetBlockedAnimationCount(0x7788u);
    ROUTE_EQ(orig->GetBlockedAnimationCount(), ours->GetBlockedAnimationCount());
    orig->SetWaitStartTick(0x99aabbccu);
    ours->SetWaitStartTick(0x99aabbccu);
    ROUTE_EQ(orig->GetWaitStartTick(), ours->GetWaitStartTick());
    orig->SetWaitAnimationCount(0xddeeff00u);
    ours->SetWaitAnimationCount(0xddeeff00u);
    ROUTE_EQ(orig->GetWaitAnimationCount(), ours->GetWaitAnimationCount());

    SimFixedPoint dp{1234, -5678}, op{9876, -5432};
    orig->SetDestPosition(&dp);
    ours->SetDestPosition(&dp);
    orig->SetOriginPosition(&op);
    ours->SetOriginPosition(&op);
    ROUTE_EQ(orig->GetDestPosition()->mX, ours->GetDestPosition()->mX);
    ROUTE_EQ(orig->GetDestPosition()->mY, ours->GetDestPosition()->mY);
    ROUTE_EQ(orig->GetOriginPosition()->mX, ours->GetOriginPosition()->mX);
    ROUTE_EQ(orig->GetOriginPosition()->mY, ours->GetOriginPosition()->mY);

    orig->SetSegmentStartFacing(11.5f);
    ours->SetSegmentStartFacing(11.5f);
    orig->SetUnidentified40(12.5f);
    ours->SetUnidentified40(12.5f);
    orig->SetUnidentified44(13.5f);
    ours->SetUnidentified44(13.5f);
    ROUTE_EQ(orig->GetSegmentStartFacing(), ours->GetSegmentStartFacing());
    ROUTE_EQ(orig->GetUnidentified40(), ours->GetUnidentified40());
    ROUTE_EQ(orig->GetUnidentified44(), ours->GetUnidentified44());

    orig->SetHasStepped(0);
    ours->SetHasStepped(0);
    ROUTE_EQ(orig->GetHasStepped(), ours->GetHasStepped());
    ROUTE_EQ(orig->GetDefaultConstant3(), 3.0f);
    ROUTE_EQ(ours->GetDefaultConstant3(), 3.0f);

    // Slots 98..100: SetAttachedObject refcount transitions
    FakeUnknown objA, objB;
    objA.mRefs = 10;
    objB.mRefs = 20;
    orig->SetAttachedObject(&objA, 111);
    ours->SetAttachedObject(&objA, 111);
    ROUTE_EQ(orig->GetAttachedObject(), ours->GetAttachedObject());
    ROUTE_EQ(orig->GetAttachedObjectParam(), ours->GetAttachedObjectParam());
    const int32_t refsBefore = objA.mRefs;
    orig->SetAttachedObject(&objA, 222);
    ours->SetAttachedObject(&objA, 222);
    ROUTE_EQ(objA.mRefs, refsBefore);
    ROUTE_EQ(orig->GetAttachedObjectParam(), 222u);
    ROUTE_EQ(ours->GetAttachedObjectParam(), 222u);
    orig->SetAttachedObject(&objB, 333);
    ours->SetAttachedObject(&objB, 333);
    orig->SetAttachedObject(nullptr, 444);
    ours->SetAttachedObject(nullptr, 444);
    ROUTE_EQ(objA.mRefs, 10);
    ROUTE_EQ(objB.mRefs, 20);

    orig->SetAttachedRouteSucceeded(1);
    ours->SetAttachedRouteSucceeded(1);
    ROUTE_EQ(orig->GetAttachedRouteSucceeded(), ours->GetAttachedRouteSucceeded());
    orig->SetStatus(0x42424242u);
    ours->SetStatus(0x42424242u);
    ROUTE_EQ(orig->GetStatus(), ours->GetStatus());
    orig->SetBlockingObjectId(0x1337u);
    ours->SetBlockingObjectId(0x1337u);
    ROUTE_EQ(orig->GetBlockingObjectId(), ours->GetBlockingObjectId());
    orig->SetStartTreeHasRun(1);
    ours->SetStartTreeHasRun(1);
    ROUTE_EQ(orig->GetStartTreeHasRun(), ours->GetStartTreeHasRun());
    orig->SetEndTreeHasRun(1);
    ours->SetEndTreeHasRun(1);
    ROUTE_EQ(orig->GetEndTreeHasRun(), ours->GetEndTreeHasRun());
    orig->SetJoinsWalk(1);
    ours->SetJoinsWalk(1);
    ROUTE_EQ(orig->GetJoinsWalk(), ours->GetJoinsWalk());
    orig->SetLookAheadMarkerId(-321);
    ours->SetLookAheadMarkerId(-321);
    ROUTE_EQ(orig->GetLookAheadMarkerId(), ours->GetLookAheadMarkerId());

    // Slots 117 & 118: mObjectMap
    SimFixedPoint e1{10, 20}, e2{30, 40}, e3{50, 60};
    orig->SetObjectMapEntry(-5, &e1);
    ours->SetObjectMapEntry(-5, &e1);
    orig->SetObjectMapEntry(10, &e2);
    ours->SetObjectMapEntry(10, &e2);
    orig->SetObjectMapEntry(-5, &e3);
    ours->SetObjectMapEntry(-5, &e3);
    SimFixedPoint oOut{99, 99}, uOut{99, 99};
    ROUTE_EQ(orig->GetObjectMapEntry(-5, &oOut), ours->GetObjectMapEntry(-5, &uOut));
    ROUTE_EQ(oOut.mX, uOut.mX);
    ROUTE_EQ(oOut.mY, uOut.mY);
    ROUTE_EQ(orig->GetObjectMapEntry(10, &oOut), ours->GetObjectMapEntry(10, &uOut));
    ROUTE_EQ(oOut.mX, uOut.mX);
    ROUTE_EQ(oOut.mY, uOut.mY);
    oOut = uOut = {77, 88};
    ROUTE_EQ(orig->GetObjectMapEntry(99, &oOut), ours->GetObjectMapEntry(99, &uOut));
    ROUTE_EQ(oOut.mX, 77);
    ROUTE_EQ(uOut.mX, 77);

    // Slots 119 & 120: the two tree argument buffers inside the route
    ROUTE_EQ(reinterpret_cast<uintptr_t>(orig->GetReplanTreeArgs()) - reinterpret_cast<uintptr_t>(orig), 0x6cu);
    ROUTE_EQ(reinterpret_cast<uintptr_t>(ours->GetReplanTreeArgs()) - reinterpret_cast<uintptr_t>(ours), 0x6cu);
    ROUTE_EQ(reinterpret_cast<uintptr_t>(orig->GetProgressTreeArgs()) - reinterpret_cast<uintptr_t>(orig), 0x8cu);
    ROUTE_EQ(reinterpret_cast<uintptr_t>(ours->GetProgressTreeArgs()) - reinterpret_cast<uintptr_t>(ours), 0x8cu);

    CompareRoutes(ctx, *orig, *ours, true);
    orig->Release();
    ours->Release();
}

// Goals & queries: vf7 (0x4e1ad0), vf8 (0x4e8100), vf9 (0x4e24f0), vf10 (0x4e33c0), vf11 (0x4e3390),
// vf72 (0x4e5570), vf73 (0x4e54f0), vf74 (0x4e5300).
DIFF_TEST(TSRoute_GoalsAndQueries, 0x4e8100)
{
    lotfx::Scope scope;
    lotfx::Build();
    auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();

    // vf8 SortGoals: empty, 1, 5, 40 goals
    orig->SortGoals();
    ours->SortGoals();
    for (int count : {1, 5, 40}) {
        orig->ClearGoals();
        ours->ClearGoals();
        for (int i = 0; i < count; ++i) {
            cTSRouteGoal g{};
            g.mScore = static_cast<float>((i * 17) % 41) - 10.0f;
            g.mSlotIndex = static_cast<int16_t>(i);
            orig->AddGoal(&g);
            ours->AddGoal(&g);
        }
        orig->SortGoals();
        ours->SortGoals();
        CompareRoutes(ctx, *orig, *ours);
    }

    // vf7 PickRandomBestGoalIndex (calls original 0x4e20d0 on both sides)
    FakeTSObject goalObj;
    goalObj.mLevel = 2;
    orig->mGoalObject.Assign(goalObj.AsUnknown());
    ours->mGoalObject.Assign(goalObj.AsUnknown());
    orig->ClearGoals();
    ours->ClearGoals();
    ROUTE_EQ(orig->PickRandomBestGoalIndex(), ours->PickRandomBestGoalIndex());

    cTSRouteGoal g0{}, g1{};
    g0.mScore = 10.0f;
    g1.mScore = 5.0f;
    orig->AddGoal(&g0);
    ours->AddGoal(&g0);
    orig->AddGoal(&g1);
    ours->AddGoal(&g1);
    ROUTE_EQ(orig->PickRandomBestGoalIndex(), ours->PickRandomBestGoalIndex());

    orig->mGoals[1].mScore = 9.5f;
    ours->mGoals[1].mScore = 9.5f;
    scope.globals.Set(kSingletonCCell, nullptr);
    ROUTE_EQ(orig->PickRandomBestGoalIndex(), -1);
    ROUTE_EQ(ours->PickRandomBestGoalIndex(), -1);
    FakeSimSystem fakeSim;
    scope.globals.Set(kSingletonCCell, fakeSim.AsIface());
    fakeSim.mRng.Seed(12345u);
    const int32_t oPick = orig->PickRandomBestGoalIndex();
    fakeSim.mRng.Seed(12345u);
    const int32_t uPick = ours->PickRandomBestGoalIndex();
    ROUTE_EQ(oPick, uPick);

    // vf9 ComputeGoalHeading (0x4e24f0) end-to-end through ComputeGoalFacing (0x4e32e0)
    {
        cTSRouteGoal goal{};
        goal.mPosition = {0x10000, 0x20000};
        goal.mSlotIndex = 3;
        ROUTE_EQ(orig->ComputeGoalHeading(&goal), -1);
        ROUTE_EQ(ours->ComputeGoalHeading(&goal), -1);
        FakeTSObject actor, dest;
        actor.mObjectId = 1;
        dest.mFixedPos = {0x10000, 0x20000};
        goalObj.mAttr1 = 2;
        FakeRoutingSlot slot;
        slot.mIsFacingToward = true;
        orig->mActor.Assign(actor.AsUnknown());
        ours->mActor.Assign(actor.AsUnknown());
        orig->mDestObject.Assign(dest.AsUnknown());
        ours->mDestObject.Assign(dest.AsUnknown());
        orig->mRoutingSlot.Assign(slot.AsUnknown());
        ours->mRoutingSlot.Assign(slot.AsUnknown());
        const int32_t oH1 = orig->ComputeGoalHeading(&goal);
        const int32_t uH1 = ours->ComputeGoalHeading(&goal);
        ROUTE_EQ(oH1, uH1);
        ROUTE_EQ(uH1, 2);
        goal.mPosition = {0x30000, 0x20000};
        const int32_t oH2 = orig->ComputeGoalHeading(&goal);
        const int32_t uH2 = ours->ComputeGoalHeading(&goal);
        ROUTE_EQ(oH2, uH2);
        orig->mGoalObject.Reset();
        ours->mGoalObject.Reset();
        ROUTE_EQ(orig->ComputeGoalHeading(&goal), -1);
        ROUTE_EQ(ours->ComputeGoalHeading(&goal), -1);
    }

    // vf10 PlanPath (0x4e33c0) & vf11 TestPlanPath (0x4e3390) end-to-end through PlanPathImpl (0x4e3450)
    {
        FakeTSObject planGoal, planDest, planActor;
        FakeContainerSlotEntry slotEntry;
        planGoal.mIsAvailable = true;
        planGoal.mLevel = 1;
        planGoal.mObjectId = 10;
        planGoal.mFindRoutingSlotIdx = 1;
        planGoal.mContainerSlotEntry = slotEntry.AsIface();
        planDest.mLevel = 1;
        planDest.mFixedPos = {0x20000, 0x30000};
        planActor.mObjectId = 42;
        FakeRoutingSlot planSlot;
        planSlot.mIsContainerSlot = true;
        orig->mActor.Assign(planActor.AsUnknown());
        ours->mActor.Assign(planActor.AsUnknown());
        orig->mDestObject.Assign(planDest.AsUnknown());
        ours->mDestObject.Assign(planDest.AsUnknown());
        orig->mGoalObject.Assign(planGoal.AsUnknown());
        ours->mGoalObject.Assign(planGoal.AsUnknown());
        orig->mRoutingSlot.Assign(planSlot.AsUnknown());
        ours->mRoutingSlot.Assign(planSlot.AsUnknown());

        FakeRouteManager routeMgr;
        scope.globals.Set(0x10cc2b8u, routeMgr.AsIface());

        FakePath p1, p2;
        orig->mPath.Assign(&p1);
        ours->mPath.Assign(&p1);
        orig->mHasSegment = ours->mHasSegment = 1;
        orig->mCurrentPointIndex = ours->mCurrentPointIndex = 3;
        orig->mSegmentStart = ours->mSegmentStart = 1;
        orig->mSegmentEnd = ours->mSegmentEnd = 2;
        orig->mSegmentFraction = ours->mSegmentFraction = 0.5f;
        ROUTE_EQ(orig->PlanPath(nullptr), false);
        ROUTE_EQ(ours->PlanPath(nullptr), false);
        CompareRoutes(ctx, *orig, *ours);
        ROUTE_EQ(orig->TestPlanPath(nullptr, nullptr), false);
        ROUTE_EQ(ours->TestPlanPath(nullptr, nullptr), false);

        int dummyInfo = 0;
        for (bool rv : {false, true}) {
            routeMgr.mCalls = 0;
            routeMgr.mFindPathReturn = rv;
            routeMgr.mAssignPath = &p2;
            const bool oPlan = orig->PlanPath(planGoal.AsUnknown());
            const int oCalls = routeMgr.mCalls;
            const bool oHadOut = routeMgr.mHadOutPath;
            void *const oInfo = routeMgr.mLastOutInfo;

            routeMgr.mCalls = 0;
            const bool uPlan = ours->PlanPath(planGoal.AsUnknown());
            ROUTE_EQ(oPlan, uPlan);
            ROUTE_EQ(orig->GetPath(), ours->GetPath());
            ROUTE_EQ(oCalls, routeMgr.mCalls);
            ROUTE_EQ(oHadOut, routeMgr.mHadOutPath);
            ROUTE_EQ(oInfo, routeMgr.mLastOutInfo);
            CompareRoutes(ctx, *orig, *ours);

            routeMgr.mCalls = 0;
            const bool oTest = orig->TestPlanPath(planGoal.AsUnknown(), &dummyInfo);
            const int oTCalls = routeMgr.mCalls;
            const bool oTHadOut = routeMgr.mHadOutPath;
            void *const oTInfo = routeMgr.mLastOutInfo;

            routeMgr.mCalls = 0;
            const bool uTest = ours->TestPlanPath(planGoal.AsUnknown(), &dummyInfo);
            ROUTE_EQ(oTest, uTest);
            ROUTE_EQ(oTCalls, routeMgr.mCalls);
            ROUTE_EQ(oTHadOut, routeMgr.mHadOutPath);
            ROUTE_EQ(oTInfo, routeMgr.mLastOutInfo);
            CompareRoutes(ctx, *orig, *ours);
        }
    }

    // vf72 IsPersonAtSeatGoal, vf73 IsPersonAtContainerGoal, vf74 IsPersonAtStandingGoal
    FakeObjectModule objTable;
    FakeTSObject seatObj, simObj;
    seatObj.mHasSlotFlag1A = true;
    simObj.mLinkedObj = seatObj.AsUnknown();
    simObj.mContainerId = 77;
    simObj.mFixedPos = {0x1000, 0x2000};
    simObj.mLevel = 1;
    simObj.mAttr2 = 55;
    objTable.mObjectsById[55] = seatObj.AsUnknown();

    FakePersonFace personFace;
    personFace.mSimObject = simObj.AsUnknown();
    personFace.mData0 = 1;

    lotfx::F(lotfx::kApp).Set(26, 0, svcfx::P(objTable.AsIface()));

    orig->ClearGoals();
    ours->ClearGoals();
    cTSRouteGoal ga{}, gb{}, gc{};
    ga.mExcluded = 1;
    ga.mSelected = 1;
    ga.mSeatObjectId = 55;
    ga.mContainerId = 77;
    gb.mSelected = 1;
    gb.mScore = 8.0f;
    gb.mPosition = {0x1000, 0x2000};
    gb.mLevel = 1;
    gb.mSeatObjectId = 55;
    gb.mContainerId = 77;
    gc.mSelected = 1;
    gc.mScore = 8.5f;
    orig->AddGoal(&ga);
    ours->AddGoal(&ga);
    orig->AddGoal(&gb);
    ours->AddGoal(&gb);
    orig->AddGoal(&gc);
    ours->AddGoal(&gc);

    ROUTE_EQ(orig->IsPersonAtSeatGoal(personFace.AsUnknown(), false),
             ours->IsPersonAtSeatGoal(personFace.AsUnknown(), false));
    ROUTE_EQ(orig->IsPersonAtSeatGoal(personFace.AsUnknown(), true),
             ours->IsPersonAtSeatGoal(personFace.AsUnknown(), true));
    ROUTE_EQ(orig->mSelectedGoalIndex, ours->mSelectedGoalIndex);
    seatObj.mHasSlotFlag1A = false;
    ROUTE_EQ(orig->IsPersonAtSeatGoal(personFace.AsUnknown(), true),
             ours->IsPersonAtSeatGoal(personFace.AsUnknown(), true));

    ROUTE_EQ(orig->IsPersonAtContainerGoal(nullptr, true), ours->IsPersonAtContainerGoal(nullptr, true));
    ROUTE_EQ(orig->IsPersonAtContainerGoal(personFace.AsUnknown(), false),
             ours->IsPersonAtContainerGoal(personFace.AsUnknown(), false));
    ROUTE_EQ(orig->IsPersonAtContainerGoal(personFace.AsUnknown(), true),
             ours->IsPersonAtContainerGoal(personFace.AsUnknown(), true));
    simObj.mContainerId = 99;
    ROUTE_EQ(orig->IsPersonAtContainerGoal(personFace.AsUnknown(), true),
             ours->IsPersonAtContainerGoal(personFace.AsUnknown(), true));

    simObj.mContainerId = 77;
    ROUTE_EQ(orig->IsPersonAtStandingGoal(personFace.AsUnknown(), true),
             ours->IsPersonAtStandingGoal(personFace.AsUnknown(), true));
    orig->mGoals[1].mContainerId = 0;
    ours->mGoals[1].mContainerId = 0;
    ROUTE_EQ(orig->IsPersonAtStandingGoal(personFace.AsUnknown(), false),
             ours->IsPersonAtStandingGoal(personFace.AsUnknown(), false));
    orig->mGoals[1].mSeatObjectId = 0;
    ours->mGoals[1].mSeatObjectId = 0;
    simObj.mAttr2 = 0;
    personFace.mData0 = 0;
    ROUTE_EQ(orig->IsPersonAtStandingGoal(personFace.AsUnknown(), true),
             ours->IsPersonAtStandingGoal(personFace.AsUnknown(), true));
    orig->mGoals[2].mScore = 10.0f;
    ours->mGoals[2].mScore = 10.0f;
    ROUTE_EQ(orig->IsPersonAtStandingGoal(personFace.AsUnknown(), true),
             ours->IsPersonAtStandingGoal(personFace.AsUnknown(), true));

    orig->Release();
    ours->Release();
}

// Path, segment, and portal queries (slots 13..25, 28, 29, 59, 60, and FillPortalWaypoint 0x4e44c0).
DIFF_TEST(TSRoute_PathAndPortals, 0x4e44c0)
{
    lotfx::Scope scope;
    lotfx::Build();
    auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    auto origFill = ctx.Original<FillPortalFn>(0x4e44c0);
    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();

    ROUTE_EQ(orig->GetTotalPathLength(), 0.0f);
    ROUTE_EQ(ours->GetTotalPathLength(), 0.0f);
    ROUTE_EQ(orig->GetRemainingPathLength(), 0.0f);
    ROUTE_EQ(ours->GetRemainingPathLength(), 0.0f);
    ROUTE_EQ(orig->GetPathPointCount(), 0u);
    ROUTE_EQ(ours->GetPathPointCount(), 0u);
    ROUTE_EQ(orig->HasRemainingPoints(0), false);
    ROUTE_EQ(ours->HasRemainingPoints(0), false);
    ROUTE_EQ(orig->IsPortalEntryAtOffset(0), false);
    ROUTE_EQ(ours->IsPortalEntryAtOffset(0), false);
    ROUTE_EQ(orig->IsAtPortalExit(), false);
    ROUTE_EQ(ours->IsAtPortalExit(), false);
    ROUTE_EQ(orig->StartsWithPortalType3(), false);
    ROUTE_EQ(ours->StartsWithPortalType3(), false);
    ROUTE_EQ(orig->HasPortalFlag1AtOffset(0), false);
    ROUTE_EQ(ours->HasPortalFlag1AtOffset(0), false);
    ROUTE_EQ(orig->HasPortalFlag2AtOffset(0), false);
    ROUTE_EQ(ours->HasPortalFlag2AtOffset(0), false);
    cTSRoutePointMeta oMeta{}, uMeta{};
    ROUTE_EQ(orig->GetCurrentPointMeta(&oMeta), false);
    ROUTE_EQ(ours->GetCurrentPointMeta(&uMeta), false);
    uint32_t os = 0, oe = 0, us = 0, ue = 0;
    ROUTE_EQ(orig->AdvanceSegment(&os, &oe, true), false);
    ROUTE_EQ(ours->AdvanceSegment(&us, &ue, true), false);
    ROUTE_EQ(orig->GetSegmentState(&os, &oe, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                                   nullptr),
             false);
    ROUTE_EQ(ours->GetSegmentState(&us, &ue, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                                   nullptr),
             false);
    int16_t oObjId = 99, uObjId = 99, oSlot = 99, uSlot = 99;
    ROUTE_EQ(orig->GetSegmentTarget(&oObjId, &oSlot), false);
    ROUTE_EQ(ours->GetSegmentTarget(&uObjId, &uSlot), false);
    ROUTE_EQ(oObjId, 0);
    ROUTE_EQ(uObjId, 0);

    FakePath path;
    // 1-point and 2-point boundary checks for GetTotalPathLength (PointCount() > 1)
    path.mPoints.push_back(MakePathPoint(0.0f, 0.0f, 0, 1, 3, 101, 0, 1));
    orig->mPath.Assign(&path);
    ours->mPath.Assign(&path);
    ROUTE_EQ(orig->GetTotalPathLength(), 0.0f);
    ROUTE_EQ(ours->GetTotalPathLength(), 0.0f);
    path.mPoints.push_back(MakePathPoint(3.0f, 4.0f, 0, 1, 2, 102, 3, 2));
    ROUTE_EQ(orig->GetTotalPathLength(), ours->GetTotalPathLength());
    ROUTE_EQ(ours->GetTotalPathLength(), 5.0f);
    path.mPoints.push_back(MakePathPoint(3.0f, 8.0f, 1, 2, 2, 102, 0, 2));
    path.mPoints.push_back(MakePathPoint(6.0f, 8.0f, 1, 3, 5, 103, 1, 4));
    path.mPoints.push_back(MakePathPoint(6.0f, 12.0f, 1, 4, 5, 103, 2, 4));

    ROUTE_EQ(orig->GetPathPointCount(), ours->GetPathPointCount());
    ROUTE_EQ(orig->GetTotalPathLength(), ours->GetTotalPathLength());
    ROUTE_EQ(orig->StartsWithPortalType3(), ours->StartsWithPortalType3());

    for (int idx : {-1, 0, 1, 2, 3, 4, 5}) {
        for (int kind : {1, 2, 3, 4}) {
            cTSRoutePortalEndpoint oEp{}, uEp{};
            const bool oOk = origFill(&path, idx, &oEp, kind) != 0;
            const bool uOk = cTSRoute::FillPortalWaypoint(&path, idx, &uEp, kind);
            ROUTE_EQ(oOk, uOk);
            ROUTE_EQ(std::memcmp(&oEp, &uEp, sizeof(oEp)), 0);
        }
    }
    cTSRoutePortalEndpoint dummyEp{};
    ROUTE_EQ(origFill(nullptr, 0, &dummyEp, 1) != 0, false);
    ROUTE_EQ(cTSRoute::FillPortalWaypoint(nullptr, 0, &dummyEp, 1), false);

    ROUTE_EQ(orig->AdvanceSegment(&os, &oe, true), ours->AdvanceSegment(&us, &ue, true));
    ROUTE_EQ(os, us);
    ROUTE_EQ(oe, ue);
    orig->SetSegmentFraction(0.25f);
    ours->SetSegmentFraction(0.25f);
    ROUTE_EQ(orig->GetRemainingPathLength(), ours->GetRemainingPathLength());

    int16_t o6a = 0, u6a = 0;
    float oE0 = 0, oE4 = 0, oEC = 0, oF0 = 0, oF4 = 0, oF8 = 0, oFC = 0;
    float uE0 = 0, uE4 = 0, uEC = 0, uF0 = 0, uF4 = 0, uF8 = 0, uFC = 0;
    uint32_t oE8 = 0, uE8 = 0;
    ROUTE_EQ(orig->GetSegmentState(&os, &oe, &o6a, &oE0, &oE4, &oE8, &oEC, &oF0, &oF4, &oF8, &oFC),
             ours->GetSegmentState(&us, &ue, &u6a, &uE0, &uE4, &uE8, &uEC, &uF0, &uF4, &uF8, &uFC));
    ROUTE_EQ(oE0, uE0);
    ROUTE_EQ(oF4, uF4);

    ROUTE_EQ(orig->GetSegmentTarget(&oObjId, &oSlot), ours->GetSegmentTarget(&uObjId, &uSlot));
    ROUTE_EQ(oObjId, uObjId);
    ROUTE_EQ(oSlot, uSlot);

    ROUTE_EQ(orig->HasRemainingPoints(0), ours->HasRemainingPoints(0));
    ROUTE_EQ(orig->HasRemainingPoints(4), ours->HasRemainingPoints(4));
    ROUTE_EQ(orig->IsPortalEntryAtOffset(0), ours->IsPortalEntryAtOffset(0));
    ROUTE_EQ(orig->IsPortalEntryAtOffset(1), ours->IsPortalEntryAtOffset(1));
    ROUTE_EQ(orig->HasPortalFlag1AtOffset(0), ours->HasPortalFlag1AtOffset(0));
    ROUTE_EQ(orig->HasPortalFlag2AtOffset(0), ours->HasPortalFlag2AtOffset(0));
    ROUTE_EQ(orig->HasPortalFlag1AtOffset(-1), ours->HasPortalFlag1AtOffset(-1));
    ROUTE_EQ(orig->HasPortalFlag2AtOffset(-1), ours->HasPortalFlag2AtOffset(-1));

    cTSRoutePortalPair oPair{}, uPair{};
    ROUTE_EQ(orig->GetPortalPairAtOffset(&oPair, 0), ours->GetPortalPairAtOffset(&uPair, 0));
    ROUTE_EQ(std::memcmp(&oPair, &uPair, sizeof(oPair)), 0);
    ROUTE_EQ(orig->GetPortalPairAtOffset(&oPair, 2), ours->GetPortalPairAtOffset(&uPair, 2));

    for (int idx : {1, 3, 2}) {
        oPair = {};
        uPair = {};
        ROUTE_EQ(orig->GetPortalPairAtIndex(idx, &oPair), ours->GetPortalPairAtIndex(idx, &uPair));
        ROUTE_EQ(std::memcmp(&oPair, &uPair, sizeof(oPair)), 0);
    }

    orig->IncrementPointIndex();
    ours->IncrementPointIndex();
    ROUTE_EQ(orig->IsAtPortalExit(), ours->IsAtPortalExit());
    ROUTE_EQ(orig->GetCurrentPointMeta(&oMeta), ours->GetCurrentPointMeta(&uMeta));
    ROUTE_EQ(oMeta.mPortalTypeAndObject, uMeta.mPortalTypeAndObject);
    ROUTE_EQ(oMeta.mPortalFlagsAndSlot, uMeta.mPortalFlagsAndSlot);

    FakeTSObject goalObj;
    FakeRoutingSlot slotA, slotB;
    goalObj.mObjectId = 222;
    goalObj.mRoutingSlots.push_back(slotA.AsUnknown());
    goalObj.mRoutingSlots.push_back(slotB.AsUnknown());
    orig->mGoalObject.Assign(goalObj.AsUnknown());
    ours->mGoalObject.Assign(goalObj.AsUnknown());
    orig->mRoutingSlot.Assign(slotB.AsUnknown());
    ours->mRoutingSlot.Assign(slotB.AsUnknown());
    ROUTE_EQ(orig->AdvanceSegment(&os, &oe, false), ours->AdvanceSegment(&us, &ue, false));
    ROUTE_EQ(os, us);
    ROUTE_EQ(oe, ue);
    ROUTE_EQ(orig->GetSegmentTarget(&oObjId, &oSlot), ours->GetSegmentTarget(&uObjId, &uSlot));
    ROUTE_EQ(oObjId, uObjId);
    ROUTE_EQ(oSlot, uSlot);

    ROUTE_EQ(orig->ShouldRecompute(1, 5.0f, false), false);
    ROUTE_EQ(ours->ShouldRecompute(1, 5.0f, false), false);
    FakeTSObject actor;
    actor.mOwnerId = 7;
    orig->mActor.Assign(actor.AsUnknown());
    ours->mActor.Assign(actor.AsUnknown());
    ROUTE_EQ(orig->ShouldRecompute(1, 5.0f, false), ours->ShouldRecompute(1, 5.0f, false));
    ROUTE_EQ(orig->ShouldRecompute(1, 5.5f, false), ours->ShouldRecompute(1, 5.5f, false));
    ROUTE_EQ(orig->ShouldRecompute(1, 6.5f, false), ours->ShouldRecompute(1, 6.5f, false));
    ROUTE_EQ(orig->ShouldRecompute(1, 6.5f, true), ours->ShouldRecompute(1, 6.5f, true));
    ROUTE_EQ(orig->ShouldRecompute(2, 6.5f, false), ours->ShouldRecompute(2, 6.5f, false));
    actor.mOwnerId = 8;
    ROUTE_EQ(orig->ShouldRecompute(2, 6.5f, false), ours->ShouldRecompute(2, 6.5f, false));

    orig->ClearPath();
    ours->ClearPath();
    CompareRoutes(ctx, *orig, *ours);

    orig->Release();
    ours->Release();
}

// Serialization: Read (0x4e5820, slot 121) and Write (0x4e6140, slot 122).
DIFF_TEST(TSRoute_Serialize, 0x4e5820)
{
    lotfx::Scope scope;
    lotfx::Build();
    auto origCreate = ctx.Original<CreateRouteFn>(0x4e4010);
    cTSRoute *orig = origCreate();
    cTSRoute *ours = cTSRoute::Create();

    FakeObjectModule objTable;
    FakeTSObject actor, goalObj, destObj;
    actor.mObjectId = 10;
    goalObj.mObjectId = 20;
    destObj.mObjectId = 30;
    goalObj.mModule = &objTable;

    FakeRoutingSlot goalSlot0, goalSlot1, modSlot0, customSlot;
    goalObj.mRoutingSlots = {goalSlot0.AsUnknown(), goalSlot1.AsUnknown()};
    objTable.mRoutingSlots = {modSlot0.AsUnknown()};
    objTable.mObjectsById[10] = actor.AsUnknown();
    objTable.mObjectsById[20] = goalObj.AsUnknown();
    objTable.mObjectsById[30] = destObj.AsUnknown();
    lotfx::F(lotfx::kApp).Set(26, 0, svcfx::P(objTable.AsIface()));
    lotfx::F(lotfx::kFramework).Set(3, "ddp", 0, &CustomClassObject);

    for (int mode = 0; mode < 4; ++mode) {
        orig->mActor.Assign(mode == 3 ? nullptr : actor.AsUnknown());
        ours->mActor.Assign(mode == 3 ? nullptr : actor.AsUnknown());
        orig->mGoalObject.Assign(mode == 3 ? nullptr : goalObj.AsUnknown());
        ours->mGoalObject.Assign(mode == 3 ? nullptr : goalObj.AsUnknown());
        orig->mDestObject.Assign(mode == 3 ? nullptr : destObj.AsUnknown());
        ours->mDestObject.Assign(mode == 3 ? nullptr : destObj.AsUnknown());
        if (mode == 0) {
            orig->mRoutingSlot.Assign(goalSlot1.AsUnknown());
            ours->mRoutingSlot.Assign(goalSlot1.AsUnknown());
        } else if (mode == 1) {
            orig->mRoutingSlot.Assign(modSlot0.AsUnknown());
            ours->mRoutingSlot.Assign(modSlot0.AsUnknown());
        } else if (mode == 2) {
            customSlot.mFlag4000 = true;
            customSlot.mFlag8000 = true;
            customSlot.mAllowsAny = false;
            customSlot.mDirMask = 0x5au;
            customSlot.mDesiredDist = 2.25f;
            customSlot.mFacing = 3;
            orig->mRoutingSlot.Assign(customSlot.AsUnknown());
            ours->mRoutingSlot.Assign(customSlot.AsUnknown());
        } else {
            orig->mRoutingSlot.Reset();
            ours->mRoutingSlot.Reset();
        }
        orig->SetLookAheadMarkerId(static_cast<int16_t>(100 + mode));
        ours->SetLookAheadMarkerId(static_cast<int16_t>(100 + mode));
        orig->SetStartTreeHasRun(static_cast<uint8_t>(mode & 1));
        ours->SetStartTreeHasRun(static_cast<uint8_t>(mode & 1));
        orig->SetEndTreeHasRun(static_cast<uint8_t>((mode >> 1) & 1));
        ours->SetEndTreeHasRun(static_cast<uint8_t>((mode >> 1) & 1));
        orig->SetWalkStartKey(1.5f + mode);
        ours->SetWalkStartKey(1.5f + mode);
        orig->SetWalkSpeed(2.5f + mode);
        ours->SetWalkSpeed(2.5f + mode);
        orig->SetWalkBlendFromSpeed(3.5f + mode);
        ours->SetWalkBlendFromSpeed(3.5f + mode);
        orig->SetWalkEndFacing(4.5f + mode);
        ours->SetWalkEndFacing(4.5f + mode);
        orig->SetWalkSegmentEndTick(500 + mode);
        ours->SetWalkSegmentEndTick(500 + mode);
        orig->SetRunningElement(1, 2, 3, 4);
        ours->SetRunningElement(1, 2, 3, 4);

        MemOutStream oOut, uOut;
        ROUTE_EQ(orig->Write(&oOut), ours->Write(&uOut));
        ROUTE_EQ(oOut.mBytes.size(), uOut.mBytes.size());
        ROUTE_EQ(std::memcmp(oOut.mBytes.data(), uOut.mBytes.data(), oOut.mBytes.size()), 0);

        FakeRoutingSlot oCreated, uCreated;
        MemInStream oIn, uIn;
        oIn.mBytes = oOut.mBytes;
        uIn.mBytes = uOut.mBytes;
        gProvidedRoutingSlot = (mode == 2) ? oCreated.AsUnknown() : nullptr;
        const uint32_t oRd = orig->Read(&oIn);
        gProvidedRoutingSlot = (mode == 2) ? uCreated.AsUnknown() : nullptr;
        const uint32_t uRd = ours->Read(&uIn);
        gProvidedRoutingSlot = nullptr;
        ROUTE_EQ(oRd, uRd);
        ROUTE_EQ(oIn.mPos, uIn.mPos);
        if (mode == 2) {
            ROUTE_EQ(oCreated.mFlag4000, uCreated.mFlag4000);
            ROUTE_EQ(oCreated.mFlag8000, uCreated.mFlag8000);
            ROUTE_EQ(oCreated.mAllowsAny, uCreated.mAllowsAny);
            ROUTE_EQ(oCreated.mDirMask, uCreated.mDirMask);
            ROUTE_EQ(oCreated.mDesiredDist, uCreated.mDesiredDist);
            ROUTE_EQ(oCreated.mFacing, uCreated.mFacing);
            ROUTE_EQ(oCreated.mParamIdx, uCreated.mParamIdx);
            ROUTE_EQ(oCreated.mParamVal, uCreated.mParamVal);
            orig->mRoutingSlot.Reset();
            ours->mRoutingSlot.Reset();
        }
        CompareRoutes(ctx, *orig, *ours);
    }

    for (uint32_t ver : {1u, 2u}) {
        for (int arm = 0; arm < 2; ++arm) {
            MemOutStream buf;
            buf.SetUint32(ver);
            buf.SetSint16(10);
            buf.SetSint16(20);
            buf.SetSint16(30);
            buf.SetSint16(-1);
            buf.SetUint8(1);
            buf.SetUint8(0);
            buf.SetUint8(arm == 0 ? 1 : 0);
            buf.SetUint8(0x05);
            buf.SetFloat32(1.75f);
            buf.SetUint8(arm == 0 ? 1 : 0);
            buf.SetUint8(arm == 1 ? 1 : 0);
            buf.SetSint8(2);
            buf.SetSint16(77);
            if (ver >= 2) {
                buf.SetUint8(1);
                buf.SetUint8(0);
                buf.SetFloat32(1.0f);
                buf.SetFloat32(2.0f);
                buf.SetFloat32(3.0f);
                buf.SetFloat32(4.0f);
                buf.SetSint32(999);
            }
            FakeRoutingSlot oCr, uCr;
            MemInStream oIn, uIn;
            oIn.mBytes = buf.mBytes;
            uIn.mBytes = buf.mBytes;
            gProvidedRoutingSlot = oCr.AsUnknown();
            ROUTE_EQ(orig->Read(&oIn), 1u);
            gProvidedRoutingSlot = uCr.AsUnknown();
            ROUTE_EQ(ours->Read(&uIn), 1u);
            gProvidedRoutingSlot = nullptr;
            ROUTE_EQ(oCr.mAllowsAny, uCr.mAllowsAny);
            ROUTE_EQ(oCr.mFacing, uCr.mFacing);
            orig->mRoutingSlot.Reset();
            ours->mRoutingSlot.Reset();
            CompareRoutes(ctx, *orig, *ours);
        }
    }

    orig->Release();
    ours->Release();
}
