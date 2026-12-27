#pragma once
// nTSSG::cLocomotable's walk segments, placement and the cILocomotable face (lane 261127j, cluster AN-LOCO-3): taking
// the next segment of a walk (primary slots 58-60), finishing one (55), placing the walker where its walk put it (48,
// CanPlace), the collision check the walk runs (cILocomotable slot 3), cLocomotable's ResetOptions (cIObject slot 77)
// and the cILocomotable face's forwarding bodies (slots 1, 2, 4-10 and 19). Hooks: src/hook/tables/LocomotableSegments.cpp,
// tests: tests/sg_locomotable_segments.cpp, status: db/status/LocomotableSegments.jsonl.
//
// The walk records are lane 261127b's LocoWalkState (sg/LocomotableFollow.h): the live one at object +0x1a4, the saved
// one (SaveWalk) at +0x278. The segment slots move one of the walk's three queued paths (+0x08, +0x14, +0x18) into its
// current path (+0x04).
#include "sg/LocomotableFollow.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cILocomotable.h"

#include <cstdint>

namespace nTSSG {

// The hooks' entry points (thiscall bodies as __fastcall, edx unused). The face bodies take the cILocomotable face
// (object + 0x374: each face slot is a vtordisp thunk to the body, which reads the object at fixed offsets back).
struct cLocomotableSegmentsBodies {
    static constexpr uint32_t kLocomotableFace = 0x374; // the cILocomotable face's place (vbptr word 4)
    static constexpr uint32_t kObjectFace = 0x35c;      // the cIObject face's (vbptr word 2)

    // ---- cILocomotable (the face, object + 0x374) ----
    // 1 (0x284550, ret 8): primary slot 44 FollowOneStep on the live walk.
    static int32_t __fastcall FaceFollowOneStep(void *face, void *, uint32_t stepArg, uint32_t flag);
    // 2 (0x2829f0, ret 12): primary slot 45 Advance on the live walk.
    static uint8_t __fastcall FaceAdvance(void *face, void *, int32_t command, const char *text, uint32_t stepArg);
    // 3 (0x280db0, ret 8): the walk's look ahead for people in its way. On a live walk that has a request (not a turn in
    // place, LocoState 1), a path with way points and a request not done: from the request's current tick (at least its
    // start), in steps of 50 / speed ticks (speed the stride or the request's per-ms speed, whichever is larger; 200
    // ticks at 0.01 or below; at least 1), up to about ten steps ahead of the queue's clock (no further than the
    // request's end), each interval tested by FirstCollision (slot 66, the last person passed ignored). A person met at
    // the start tick who is moving away (DistanceToObject growing over the interval) is passed; any other meeting ends
    // the look. The person met (its id to the walk's +0xd0) is told (0x287b10), the walk stopped (StopWalk(2)) and,
    // when the request is done or the meeting is closer than its remaining ticks plus two steps, the walk advanced with
    // command 1 and the text "CollisionCheck-" + `name`. `tick` is not read.
    static void __fastcall CheckCollisions(void *face, void *, int32_t tick, const char *name);
    // 4 (0x285c30) and 5 (0x285ce0): primary slots 46 IsWalking and 47 IsFollowing on the live walk.
    static uint8_t __fastcall FaceIsWalking(void *face, void *);
    static uint8_t __fastcall FaceIsFollowing(void *face, void *);
    // 6 (0x285430, ret 8): the object's position at `time`: on a walk whose path has a length that is not 0 (NaN
    // counts as not 0), the path's point at DistanceAt(time) (primary 64) carried into the parent's world frame
    // (identity without a parent); otherwise the object's own world translation. Three floats to out; returns out.
    static float *__fastcall FacePositionAt(void *face, void *, float *out, int32_t time);
    // 7 (0x2855c0, ret 8): the same along the saved walk's path (the distance still DistanceAt's, of the live walk).
    static float *__fastcall FaceSavedPositionAt(void *face, void *, float *out, int32_t time);
    // 8 (0x2853b0) and 9 (0x2853f0), ret 8: primary slot 63 DirectionAt on the live and the saved walk; return out.
    static float *__fastcall FaceDirectionAt(void *face, void *, float *out, int32_t time);
    static float *__fastcall FaceSavedDirectionAt(void *face, void *, float *out, int32_t time);
    // 10 (0x284f80, ret 8): the live walk's path point `distance` ahead (held to at least 0) of where its request is
    // (the request's progress times the path's length; none without a request), at most the path's end. False (out
    // untouched) unless walking on a path with way points.
    static uint8_t __fastcall PathPointAt(void *face, void *, float *out, float distance);
    // 19 (0x284ef0): the phase the last StopWalk left (+0x34c): 2 for kinds 1, 2, 3 and 6 (moving), 1 for 4 (ending),
    // 0 otherwise.
    static int32_t __fastcall WalkPhase(void *face, void *);

    // ---- primary ----
    // 48 (0x2869a0, ret 16): places the object at `transform` (position x, y and a rotation quaternion at +0xc) on
    // floor `level` when it can stand there: ObjectPlacement::ValidatePosition at (x, y, level - 1) (mode 4 for a person
    // (cITSPerson IsPetCode19To50 or IsPetCodeAbove50) asked with `checkPerson` and walking with LocoState 1). When it cannot but is
    // available and cannot stand where its definition puts it either, it is placed anyway (true). Placing: the object's
    // "LocoPlace" events around a placement change (position, then the facing notch of the quaternion's heading).
    // Not placed: the snap test's first report with code 0xc names an object in the way: its id to the walk's +0xd0 and
    // told (0x287b10); false. `unused` is not read.
    static uint8_t __fastcall CanPlace(cLocomotableMembers *self, void *, const nGZSceneGraph::cRigidTransform *transform,
                                       int32_t level,
                                       uint32_t unused, uint32_t checkPerson);
    // 55 (0x286e10): the live walk finished: its end tick, start key, speed (the speed blend's last end in ms, or the
    // per-ms speed) and progress end kept from the request, every reference dropped, the step events cleared, the kind
    // 0 and the phase 4 (ending).
    static void __fastcall FinishWalk(cLocomotableMembers *self, void *);
    // 58 (0x280c30), 59 (0x27f600) and 60 (0x27f4d0), ret 4: the next segment at `tick` from the queued path at +0x08,
    // +0x14 or +0x18 (dropped there): the request dropped, the walk's timing reset, the facings shifted along, the path
    // prepared (cIPath slot 6) and, for 58 and 59, the step events made (slot 69). 60 also drops the saved walk's +0x18.
    static void __fastcall TakeSegmentFrom08(cLocomotableMembers *self, void *, int32_t tick);
    static void __fastcall TakeSegmentFrom14(cLocomotableMembers *self, void *, int32_t tick);
    static void __fastcall TakeSegmentFrom18(cLocomotableMembers *self, void *, int32_t tick);

    // ---- cIObject (object + 0x35c) ----
    // 77 (0x285940): cAnimatable's ResetOptions, then a locomotion choreography handler (class 0x7c152dc7) added to the
    // object's queue.
    static void __fastcall ResetOptions(void *face, void *);

    // 0x287b10 (cdecl): tells the owner's current route (its routing aggregate's CurrentRoute) the object `id` in the
    // way (cITSRoute::SetBlockingObjectId, which keeps the low 16 bits).
    static void __cdecl TellBlocker(cLocomotableMembers *self, uint32_t id);
};

} // namespace nTSSG
