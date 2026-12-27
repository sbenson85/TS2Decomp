#pragma once
// nTSSG::cLocomotable's path-following slots (lane 261127b, cluster AN-LOCO-4): the walk state the object keeps while it
// follows a path, and the primary-vtable bodies that start, step, save and end it. Status: db/status/LocomotableFollow.jsonl,
// hooks: src/hook/tables/LocomotableFollow.cpp, tests: tests/sg_locomotable_follow*.cpp. The class's other slots: the
// face thunks (sg/cLocomotable.h) and lane 261127a's (vf52, vf62-67).
//
// cLocomotable is cAnimatable plus 0x1ac bytes: its faces sit at the cAnimatable offsets + 0x1ac (aggregate +0x354,
// cIObject +0x35c, cIAnimatable +0x368, cILocomotable +0x374), reached through the vbptr at +4 (words 1-4 in that order).
// The cIAnimatable words the walk uses are cAnimatable's +0x144 / +0x148 / +0x14c (its slots 4-6 set them, 24-26 read
// them): the start tick of the running animation, its end tick (0x7fffff00: none) and its speed.
#include "game/owned.h"
#include "sg/cAnimatableFaces.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneDBAnim {
class cIChoreoQueue;
} // namespace nGZSceneDBAnim

namespace nTSSG {

TS2_OWNED_STATIC(const char *, ff9074); // EndPose IK pose name ("current-pose")
inline const char *IkPoseName() { return ts2_rva_ff9074; }

// The walk state (0xd4 bytes): the live one at +0x1a4, the saved copy at +0x278 (SaveWalk, vf54). Word offsets are from
// the record's start; the image addresses them both from the object and, in the slots taking a record, from the record.
struct LocoWalkState {
    // The kinds (mKind): 0 none (IsWalking false), 1 a segment to start (FollowOneStep makes its request), 2 following
    // a path (IsFollowing), 3 the segment's request done (the next segment set up, or the walk ending), 4 ending,
    // 6 stopped by StopWalk (vf53), 7 turning. The stop slot treats 1 and 3 like 2.
    enum : uint32_t {
        kNone = 0, kStartSegment = 1, kFollowing = 2, kSegmentDone = 3, kEnding = 4, kStopped = 6, kTurning = 7
    };

    uint32_t mKind;                         // +0x00
    void *mSteps;                           // +0x04 counted (vbptr word 1): cIPath; void * for GetClassObject out-param
    void *mPrimaryContinuation;             // +0x08 counted; not kept by SaveWalk (the saved one released)
    void *mRefPath1;                       // +0x0c counted; with mRefPath2 drawn as ribbons beside the walk's path (MakeLocomotionRequest's refPath1)
    void *mRefPath2;                       // +0x10 counted; refPath2
    void *mSecondaryContinuation;           // +0x14 counted; not kept by SaveWalk (the saved one released)
    void *mTertiaryContinuation;            // +0x18 (SaveWalk leaves it)
    void *mRequest;                         // +0x1c counted: cIChoreoRequestLoco; void * for MakeLocomotionRequest out-param
    void *mStepEvents;                      // +0x20 cIEventKeyList; void * for GetClassObject out-param; not copied by SaveWalk
    int32_t mTick;                          // +0x24 the walk's tick
    uint32_t mSegmentEndTick;               // +0x28
    float mDelay;                           // +0x2c below 0: the walk follows the running animation (FollowAnimationTick)
    float mStartKey;                        // +0x30 the request's start key (cIChoreoRequestLoco slot 26), kept by FollowOneStep
    float mSpeed;                           // +0x34 the running animation's speed, as cIAnimatable slot 26 answered; EndStep sets it
                                            //       to 0.5 after a walk from speed 0, to 0 when it was 1 or more
    float mHeadingValues[4];                // +0x38 [0..1] handed to MakeLocomotionRequest; EndStep sets all four to -99
    float mEndFacing;                       // +0x48 the angle of the notch the walk ended facing (EndStep, live walk)
    float mDurationMs;                      // +0x4c MakeWalkRequest blends from it to mStride (its change relative to mStride sets
                                            //       the blend lengths); cleared when the walk follows the animation (mDelay below 0
                                            //       or NaN)
    float mStride;                          // +0x50 the step length (a step event's lead: 0.42 of it)
    float mBlock[20];                       // +0x54 handed whole to MakeLocomotionRequest (its a21)
    float mScale;                           // +0xa4
    float mEndPhase;                        // +0xa8 the request's end phase (cIChoreoRequestLoco slot 31), kept by MakeWalkRequest
    float mOutBlendScale;                   // +0xac 0 or more: the request blends out (its length scaled, mOutBlendTail its tail)
    float mEndSpeed;                        // +0xb0 the walk's end counterpart of mSpeed (BeginFollow's endSpeed; the request's endPhase)
    float mOutBlendTail;                    // +0xb4
    uint16_t mPose;                         // +0xb8 the pose index (EndPose's first argument)
    uint16_t mPhaseCode;                    // +0xba MakeWalkRequest's phase message's short 0x60
    uint32_t mPhaseGuid;                    // +0xbc its int 0xa4
    uint16_t mPhaseFlags;                   // +0xc0 its short 0x62; not 0: MakeWalkRequest sends the phase message
    int16_t mPhaseLead;                     // +0xc2 the phase event's lead (path units or blend time) before the walk's end
    float mLeadLength;                      // +0xc4 at most 0.25: FollowOneStep's short leads (25 and 5 ticks, not 70 and 100)
    int32_t mStopMode;                      // +0xc8 how the walk was stopped (StopWalk's mode, EndWalk's second argument)
    int32_t mResumeTick;                    // +0xcc 0x80000100: none
    uint16_t mBlockerId;                    // +0xd0 the object id that blocked or met the walker (0: none, so an ended walk is done)
    uint16_t mPaddingD2;                    // +0xd2 alignment: SaveWalk (0x2814e0) copies the words up to it
};
static_assert(sizeof(LocoWalkState) == 0xd4);
static_assert(offsetof(LocoWalkState, mTick) == 0x24 && offsetof(LocoWalkState, mStride) == 0x50);
static_assert(offsetof(LocoWalkState, mScale) == 0xa4 && offsetof(LocoWalkState, mResumeTick) == 0xcc);

struct cLocomotableMembers {
    static constexpr uint32_t kAnimatableFace = 0x368; // the cIAnimatable face (vbptr word 3)

    cAnimatableMembers mAnimatable;                         // +0
    uint8_t mAnimatableTail[0x1a4 - sizeof(cAnimatableMembers)];
    LocoWalkState mWalk;                                    // +0x1a4 the live walk
    LocoWalkState mSaved;                                   // +0x278 the saved walk (SaveWalk)
    uint32_t mSavedKind;                                    // +0x34c the kind StopWalk last set (6)

    // The faces through the vbptr (words 2 and 3).
    uint8_t *ObjectFace() { return Face(2); }
    uint8_t *AnimatableFace() { return Face(3); }
    uint8_t *Face(int word);
};
static_assert(offsetof(cLocomotableMembers, mWalk) == 0x1a4 && offsetof(cLocomotableMembers, mSaved) == 0x278);
static_assert(offsetof(cLocomotableMembers, mSavedKind) == 0x34c);

// Hook glue: primary-vtable __fastcall adapters (this in ecx, edx unused) for cLocomotable's path-following slots.
struct cLocomotableFollowAdapters {
    // 46 (0x285c20): the record holds a walk (its kind is not 0).
    static uint8_t __fastcall IsWalking(cLocomotableMembers *self, void *, LocoWalkState *walk);
    // 47 (0x285c90): the record holds a walk that follows a path (slot 46, then kind 2).
    static uint8_t __fastcall IsFollowing(cLocomotableMembers *self, void *, LocoWalkState *walk);
    // 51 (0x2813a0): the length of `offset` (3 floats), and in `notches` how many 45-degree turns its heading is from
    // `heading` (the angle wrapped into [-pi, pi], then counted off in steps of pi/4 beyond 2pi/9 either way).
    static float __fastcall TurnNotches(cLocomotableMembers *self, void *, float heading, const float *offset,
                                        int32_t *notches);
    // 53 (0x285a60): the live walk stopped when it follows a path: the request ended at the walk's tick (EndWalk with
    // `mode` 2 asking for the end pose) or, with no duration, set to state 3; then kind 6 and the mode kept.
    static void __fastcall StopWalk(cLocomotableMembers *self, void *, int32_t mode);
    // 54 (0x2814e0): the live walk copied into the saved one (references counted, the step events moved).
    static void __fastcall SaveWalk(cLocomotableMembers *self, void *);
    // 68 (0x2811a0): the walk's tick (and speed) brought in line with the running animation's, `quick` choosing the
    // narrower window; then the animation's start and end ticks cleared (cIAnimatable slots 4 and 5).
    static void __fastcall FollowAnimationTick(cLocomotableMembers *self, void *, uint8_t quick);
    // 69 (0x281870): the step events rebuilt from the path's steps: one "nodeindex" event per step with a node.
    static void __fastcall MakeStepEvents(cLocomotableMembers *self, void *);
    // 45 (0x282730): the walk record `walk` advanced by `command` (0 continue, 1 end in a pose, else stop); true while
    // it goes on. `unused` is not read.
    static uint8_t __fastcall Advance(cLocomotableMembers *self, void *, LocoWalkState *walk, int32_t command,
                                      const char *unused, uint32_t stepArg);
    // 50 (0x284590): the end pose: a request for the object's last (or, for pose 0, second-to-last) handler's
    // animation, with an IK "current pose" request first when `ik`; the request's end tick when `ik`, else 0x80000100
    // (the request queued on the object instead).
    static int32_t __fastcall EndPose(cLocomotableMembers *self, void *, uint32_t pose, float blend, uint32_t ik,
                                      uint32_t skipIfInstant, void *targets);
    // 52 (0x281aa0, lane 261127e): the walk's choreography request made on `queue` for its path:
    // the speed-change blend and the source blend built from the walk's values, the request made
    // (MakeLocomotionRequest, into walk->mRequest), its "follow path" event queued on the object; then, with a
    // request, its end phase kept, a phase message pushed (when mPhaseFlags is set and the walk has no continuations) and
    // the owner told a walk is pending. ORIGINAL-BUG: the path (mSteps) must be set (the original reads it unchecked).
    static void __fastcall MakeWalkRequest(cLocomotableMembers *self, void *, LocoWalkState *walk,
                                           nGZSceneDBAnim::cIChoreoQueue *queue);
    // 49 (0x285d60, lane 261127e): the walk in `walk` ended. With no walk only the IK targets are made (into *targets
    // when given). Else: the "follow path" event queued at the walk's end tick; for the live walk once its request
    // has started, the object placed where the walk ended, facing the nearest notch (KillLocomotion events and a
    // facing change on the owner when the placement check refuses it); the IK targets made; the walk's references
    // dropped and its request ended (state 3 unless done, `flag` passed on) and handed to slot 20; the walk's values
    // reset.
    static void __fastcall EndStep(cLocomotableMembers *self, void *, LocoWalkState *walk, uint32_t flag,
                                   void **targets);
    // 44 (0x2839f0, lane 261127e): the walk in `walk` stepped at the object's queue tick, kind by kind until its kind
    // stops changing (2: it goes on) or it ends (4 ending, 7 turning: Advance with the stop mode; 1 when it ended
    // done, 0 blocked). Each pass: kind 1 makes the segment's request and follows it (2); 2 and 6 wait for the request
    // (then 3, 7); 3 sets up the next segment (1) or ends (4). With a request the queue's loco handler is updated and
    // the request's values kept; for the live walk once it started, its placement checked (0 and an end in a pose
    // when refused) and, once synced, the animation window set and the walk replanned from the path's end when it
    // can stand there (1 when that leaves no segment). 0 also with no walk, no person face or a walk ended on
    // starting.
    static int32_t __fastcall FollowOneStep(cLocomotableMembers *self, void *, LocoWalkState *walk,
                                            uint32_t stepArg, uint32_t flag);
};

} // namespace nTSSG
