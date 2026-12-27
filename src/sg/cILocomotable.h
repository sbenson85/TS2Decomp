#pragma once
// nTSSG::cILocomotable (lane 261127a, cluster AN-LOCO-3): the walking object's interface, the fourth virtual base of
// cLocomotable (vbptr word 4; cLocomotable's face at +0x374, vtable 0xdb1c40, 20 slots, each a vtordisp thunk to a body).
// The model answers it for class 0xfa1c39f7, iid 0x5d4f2ed2 (FindModelInterface), counted through its own vbptr word 1.
// Only the slots the bodies here call are named.
//
// Also here: cLocomotable's own primary virtuals after cAnimatable's (slots 44-69 of the primary table 0xdb17ac), the
// way sg/cIAnimatable.h holds cAnimatable's. The slots lane 261127b writes (sg/LocomotableFollow.h) carry its names;
// LocoWalkState is its walk record (0xd4 bytes, the live one at object +0x1a4).
#include "gz/cIGZUnknown.h"
#include "sg/cIAnimatable.h"

#include <cstdint>

namespace nTSSG {

struct LocoWalkState; // sg/LocomotableFollow.h (lane 261127b)
} // namespace nTSSG
namespace nGZSceneGraph {
struct cRigidTransform; // sg/SGNodeInterfaces.h
} // namespace nGZSceneGraph
namespace nTSSG {

// The image's RTTI and cLocomotable's vbtable for this face (0xdb1cb8: aggregate, cIObject, cIAnimatable) make it a
// virtual cIAnimatable.
class cILocomotable : public virtual cIAnimatable {
public:
    static constexpr uint32_t kModelClassId = 0xfa1c39f7; // the class FindModelInterface asks for
    static constexpr uint32_t kIid = 0x5d4f2ed2;

    // 0 (0x27f720, ret 0x4c): the live walk set up to follow a route (sg/LocomotableBeginFollow.h, lane 261127r).
    virtual void BeginFollow(uint16_t pose, uint16_t halfBA, uint32_t phaseGuid, float facing, void *routeA, void *routeB,
                             int32_t baseB, int32_t lastB, float heading, float scale, float delay, uint32_t segmentEndTick,
                             float speed, float speed4C, float outBlendAC, float endSpeed, float tailB4, uint16_t halfC0,
                             int16_t leadC2) = 0;
    // 1-5, 10 and 19: lane 261127j (sg/LocomotableSegments.h describes each).
    virtual int32_t FollowOneStep(uint32_t stepArg, uint32_t flag) = 0;            // 1 (0x284550): primary 44, live walk
    virtual uint8_t Advance(int32_t command, const char *text, uint32_t stepArg) = 0; // 2 (0x2829f0): primary 45, live walk
    virtual void CheckCollisions(int32_t tick, const char *name) = 0;            // 3 (0x280db0): people in the walk's way
    virtual uint8_t IsWalking() = 0;   // 4 (0x285c30): primary 46, live walk
    virtual uint8_t IsFollowing() = 0; // 5 (0x285ce0): primary 47, live walk
    // 6 (0x285430, ret 8): the object's position at `time` (three floats to out); returns out.
    virtual float *PositionAt(float *out, int32_t time) = 0;
    // 7 (0x2855c0, ret 8): the same as 6 along the saved walk (+0x278, SaveWalk) instead of the live one.
    virtual float *SavedPositionAt(float *out, int32_t time) = 0;
    // 8 (0x2853b0, ret 8): the live walk's direction at `time`: primary slot 63 DirectionAt(out, walk +0x1a4, time).
    virtual float *DirectionAt(float *out, int32_t time) = 0;
    // 9 (0x2853f0, ret 8): primary slot 63 along the saved walk (+0x278).
    virtual float *SavedDirectionAt(float *out, int32_t time) = 0;
    virtual uint8_t PathPointAt(float *out, float distance) = 0; // 10 (0x284f80): the path point ahead of the request
    // 11-18 (lane 261127y): the live walk's figures, read straight from the record (+0x1a4).
    virtual float WalkLength() = 0; // 11 (0x284f50): the step path's length (its slot 22), 0.0 without one
    virtual float WalkScale() = 0;  // 12 (thunk shared_vf_284f64, body 0x284f70 folded): +0xa4
    virtual uint32_t SegmentEndTick() = 0;  // 13 (thunk shared_vf_284ea7, body 0x284eb0 folded): +0x28
    virtual float StartKey() = 0;   // 14 (0x284ec0): +0x30
    virtual float Speed() = 0;      // 15 (0x284ea0): +0x34
    virtual float EndPhase() = 0;   // 16 (0x284ee0): +0xa8
    virtual float Speed4C() = 0;    // 17 (0x285070): +0x4c
    virtual float EndFacing() = 0;  // 18 (0x284f40): +0x48
    virtual int32_t WalkPhase() = 0; // 19 (0x284ef0): 2 moving, 1 ending, 0 otherwise (+0x34c)
};

// cLocomotable's own primary virtuals (slots 44-69 of 0xdb17ac). Slot numbers in the comments.
class cLocomotableOwnVirtuals : public cAnimatableOwnVirtuals {
public:
    virtual int32_t FollowOneStep(LocoWalkState *walk, uint32_t stepArg, uint32_t flag) = 0; // 44 (0x2839f0)
    virtual uint8_t Advance(LocoWalkState *walk, int32_t command, const char *unused, uint32_t stepArg) = 0; // 45
    virtual uint8_t IsWalking(LocoWalkState *walk) = 0;   // 46 (0x285c20): the record's kind is not 0
    virtual uint8_t IsFollowing(LocoWalkState *walk) = 0; // 47 (0x285c90)
    // 48 (0x2869a0): places the object at a transform (x, y, quaternion at +0xc) on a floor, when it can stand there.
    virtual uint8_t CanPlace(const nGZSceneGraph::cRigidTransform *transform, int32_t level, uint32_t unused,
                             uint32_t checkPerson) = 0;
    virtual void EndStep(LocoWalkState *walk, uint32_t flag, void **targets) = 0; // 49 (0x285d60)
    virtual int32_t EndPose(uint32_t pose, float blend, uint32_t ik, uint32_t skipIfInstant, void *targets) = 0; // 50
    virtual float TurnNotches(float heading, const float *offset, int32_t *notches) = 0;                     // 51
    virtual void MakeWalkRequest(LocoWalkState *walk, void *queue) = 0; // 52 (0x281aa0): on a cIChoreoQueue
    virtual void StopWalk(int32_t mode) = 0; // 53
    virtual void SaveWalk() = 0;             // 54
    virtual void FinishWalk() = 0; // 55 (0x286e10)
    virtual uint8_t LoadWalkStyles(uint8_t allCategories) = 0; // 56 (0x27ec20): sg/LocomotableWalkStyle.h
    // 57 (0x288120, ret 8): the walk style primitive (`sim` the cTSTreeStackElem); sg/LocomotableWalkStyleChange.h.
    virtual uint8_t ChangeWalkStyle(void *sim, const uint8_t *operands) = 0;
    virtual void TakeSegmentFrom08(int32_t tick) = 0; // 58 (0x280c30): the next segment from the queued path +0x08
    virtual void TakeSegmentFrom14(int32_t tick) = 0; // 59 (0x27f600): from +0x14
    virtual void TakeSegmentFrom18(int32_t tick) = 0; // 60 (0x27f4d0): from +0x18
    // 61 (0x285c50, a jump table on the record's kind): the walk is not moving along its path (kinds 1, 2, 3 and 6
    // answer false, every other kind true). cLocomotable::NotAdvancing (sg/cLocomotable.h).
    virtual uint8_t NotAdvancing(LocoWalkState *walk) = 0;
    // 62-67: lane 261127a's (sg/LocomotableMotion.h).
    virtual float *PositionAt(float *out, int32_t time) = 0;                       // 62 (0x285740)
    virtual float *DirectionAt(float *out, LocoWalkState *walk, int32_t time) = 0; // 63 (0x285080)
    virtual double DistanceAt(int32_t time) = 0;                                   // 64 (0x282430): x87, one path unrounded
    virtual uint8_t PointsMeet(const float *a, const float *b, float radius, float *t) = 0; // 65 (0x283830)
    // 66 (0x282c20, ret 20): the first person of this one's category this one's walk runs into between two ticks.
    virtual uint8_t FirstCollision(int32_t time0, int32_t time1, int16_t *outId, int32_t *outTick,
                                   int16_t ignoreId) = 0;
    virtual uint8_t DistanceToObject(int32_t time, int16_t objectId, float *out) = 0; // 67 (0x282a30)
    virtual void FollowAnimationTick(uint8_t quick) = 0; // 68
    virtual void MakeStepEvents() = 0;                  // 69
};

} // namespace nTSSG
