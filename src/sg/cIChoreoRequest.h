#pragma once
#include "compgeom/CompGeom.h" // RigidTransform3
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// nGZSceneDBAnim::cIChoreoRequest (lane 261124s): a choreography request's interface, the face every request class
// (cChoreoRequest and its subclasses cChoreoRequestAnim, ...Loco, ...LookAt, nTSSG::cChoreoRequestAnimFromCamera) puts
// after its members, on the virtual cIGZUnknown: its own vtable (64 slots) and then its vbptr. The active animations hold
// it as their owner (cIActiveAnim slot 12) and ask it for the request's times, its animation and its event handler; the
// choreography queue and its handlers start, update and end it. RVAs are 1.18.0.187.
//
// The slots are named and typed from the base's bodies (cChoreoRequest's face, vtable 0xe620dc: the field each reads or
// writes is the base layout's, sg/cChoreoRequest.h) and from their callers (cActiveAnimEvent, cActiveAnimLoco,
// cActiveAnimLookAt, cChoreoHandler*). Slots 27, 36, 37 and 38 are each subclass's own (_purecall in the base's table).
//
// The request's state (slot 30) only rises (slot 7): 0 new, 1 started (its start tick reached), 2 running (its blend's
// fade-out point placed), 3 done.
namespace nGZSceneDBAnim {

class cIBlendFunction2;

class cIChoreoRequest : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5aff30d6;
    // The tick sentinels: no start (StartTick, CurrentTick) and no end (EndTick, SyncTick).
    static constexpr int32_t kNoTick = int32_t(0x80000100), kNoEnd = 0x7fffff00;
    // Unnamed: a member named State ahead of the virtual State() would move that slot to the front of MSVC's vtable
    // (it orders a table by each name's first declaration).
    enum : int32_t { kNew = 0, kStarted = 1, kRunning = 2, kDone = 3 };

    virtual bool Read(ifaces::cIGZIStream *stream) = 0;  // 0: the saved fields (version 7)
    virtual bool Write(ifaces::cIGZOStream *stream) = 0; // 1
    virtual void Update(int32_t now) = 0;         // 2: started, synced and ended against `now`; CurrentTick = now
    // 3: Update, then the node's event handler (Node's slot 59 FindHandler, iid 0xc8ebf854) advances the animation it
    // made for this request to `now`.
    virtual void UpdateEvents(int32_t now) = 0;
    virtual void ShiftTimes(int32_t delta) = 0;   // 4: StartTick, CurrentTick, EndTick, SyncTick (unless sentinels)
    virtual void SetNode(void *node) = 0;         // 5: uncounted
    virtual void Cancel() = 0;                    // 6: cancelled; weight 0, the blend dropped
    // 7: StateWasSet; the state raised to `state` (EndTick = tick when that is kDone); `notify`: UpdateEvents(tick).
    virtual void SetState(int32_t tick, int32_t state, uint32_t notify) = 0;
    virtual void SetSource(void *source) = 0;     // 8: counted (a face: through its vbptr's cIGZUnknown)
    virtual void SetAnimation(void *animation) = 0; // 9: counted (a cIAnimResource face)
    virtual void SetStartTick(int32_t tick) = 0;  // 10
    virtual void SetProgress(float value) = 0;    // 11
    virtual void SetProgressEnd(float value) = 0; // 12
    virtual void SetEndMode(int32_t mode) = 0;    // 13: how IsDone decides (2..5)
    virtual void SetRank(uint32_t value) = 0;   // 14
    virtual void SetWeight(float weight) = 0;     // 15
    virtual void SetBlend(cIBlendFunction2 *blend) = 0; // 16: counted
    virtual void SetMirrored(bool value) = 0;       // 17
    virtual void SetLoopCount(int32_t count) = 0; // 18: -1 forever
    virtual void SetRate(float rate) = 0;         // 19
    virtual void SetAngle(float value) = 0;     // 20
    // 21: the first transform copied, `object` held counted (its own vtable: a plain cIGZUnknown).
    virtual void SetAttachment(const nGZCompGeom::RigidTransform3 *transform, cIGZUnknown *object) = 0;
    virtual void SetPlacedTransform(const nGZCompGeom::RigidTransform3 *transform) = 0; // 22
    virtual void SetSkeletonLocalTransform(const nGZCompGeom::RigidTransform3 *transform) = 0; // 23
    virtual void SetEventHandler(void *handler) = 0; // 24: counted (a face)
    // 25: false for the animations a walk runs inside itself (cLocoCycle), true (the default) for a request of its
    // own. Streamed; the event handlers queue it with each event and DumpAnimationChannels prints it.
    virtual void SetTopLevel(bool value) = 0; // 25
    // 26: the animation time (where in its animation the request is; the subclasses' Update moves it).
    virtual void SetAnimTime(float time) = 0;
    virtual uint32_t Kind() = 0;                  // 27: each subclass's own
    // 28 (slot 5's): the scene node the request plays on. Its callers use one face of it for both the node's slots
    // (cActiveAnimLookAt: 52, 66, 73, 75, 76, 81; cActiveAnimLoco: 67, 77) and its choreography handlers (cActiveAnimEvent:
    // 56 the count, 4 one, 59 FindHandler), so it stays untyped until that class is declared.
    virtual void *Node() = 0;
    virtual bool IsCancelled() = 0;               // 29
    virtual int32_t State() = 0;                  // 30
    virtual bool StateWasSet() = 0;               // 31: set by every SetState
    virtual bool IsRunning() = 0;                 // 32: State() == kRunning
    virtual void *Source() = 0;                   // 33
    virtual void *Animation() = 0;                // 34
    virtual int32_t StartTick() = 0;              // 35
    virtual int32_t EndTickEstimate(bool forever) = 0; // 36: each subclass's own
    virtual int32_t TicksToTime(float time) = 0;  // 37: each subclass's own
    virtual int32_t DurationTicks(bool forever) = 0; // 38: each subclass's own
    virtual int32_t CurrentTick() = 0;            // 39: the last Update's `now`
    virtual float Progress() = 0;                 // 40
    virtual double ProgressEnd() = 0; // 41: x87 st(0) return; callers like cActiveAnimEvent consume 53-bit st(0) directly
    virtual int32_t EndMode() = 0;                // 42
    // Highest rank wins (cAnimatableFaces.cpp:89-90).
    virtual uint32_t Rank() = 0;                // 43
    virtual float Weight() = 0;                   // 44
    virtual cIBlendFunction2 *Blend() = 0;        // 45
    virtual bool IsMirrored() = 0;                    // 46
    virtual int32_t LoopCount() = 0;              // 47
    virtual bool Repeats() = 0;                   // 48: LoopCount() as unsigned above 1 (so -1 repeats)
    virtual float Rate() = 0;                     // 49
    // The IK angle (cActiveAnimIKUpdate.cpp:351).
    virtual float Angle() = 0;                  // 50
    virtual const nGZCompGeom::RigidTransform3 *AttachTransform() = 0; // 51
    virtual cIGZUnknown *AttachNode() = 0;          // 52: slot 21's object
    // Placed and skeleton-local transforms are set in cChoreoQueue::AddRequest (cChoreoQueue.cpp:282-285, 628-631).
    virtual const nGZCompGeom::RigidTransform3 *PlacedTransform() = 0; // 53
    virtual const nGZCompGeom::RigidTransform3 *SkeletonLocalTransform() = 0; // 54
    virtual void *EventHandler() = 0;             // 55
    virtual bool HasStarted() = 0;                // 56: Update reached StartTick
    virtual bool IsSynced() = 0;                  // 57: Update placed the blend's fade-out (SyncTick, SyncedStartTime)
    virtual int32_t SyncTick() = 0;               // 58
    virtual float SyncedStartTime() = 0;          // 59
    virtual bool IsDone() = 0;                    // 60: by EndMode; done sets EndTick = CurrentTick when it had none
    virtual bool IsTopLevel() = 0;                    // 61
    virtual float AnimTime() = 0;                 // 62: the active animations' current time
    virtual int32_t EndTick() = 0;                // 63
};

} // namespace nGZSceneDBAnim
