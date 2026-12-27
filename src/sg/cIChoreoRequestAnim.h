#pragma once
#include "compgeom/CompGeom.h" // RigidTransform3
#include "gz/cIGZUnknown.h"
#include "sg/cIChoreoRequest.h"

#include <cstdint>

// nGZSceneDBAnim::cIChoreoRequestAnim (lane 261124s): the view of a request that plays an animation clip
// (cChoreoRequestAnim, nTSSG::cChoreoRequestAnimFromCamera), on the virtual cIChoreoRequest: its own vtable (11 slots)
// and then its vbptr (words: the cIGZUnknown, the cIChoreoRequest). The choreography handlers ask a kind-1 request for
// it (cChoreoHandlerAnim, cChoreoHandlerIK); the skeletal animation reads its targets (cActiveAnimSkeletal: slots 7, 5),
// the IK update its first target's transform (cActiveAnimIKUpdate: slot 6). RVAs are 1.18.0.187.
//
// The targets are the objects the clip's IK chains reach for, each with a transform; slots 0..1 and 5..7 keep the two
// lists in step.
namespace nGZSceneDBAnim {

class cIChoreoRequestAnim : public virtual cIChoreoRequest {
public:
    static constexpr uint32_t kIid = 0xc9de69ad;

    // 0: the object counted at the end of the targets, its transform (identity when null) at the end of theirs.
    virtual void AddTarget(cIGZUnknown *object, const nGZCompGeom::RigidTransform3 *transform) = 0;
    virtual void RemoveTarget(int32_t index) = 0; // 1: both entries erased (not bounds-checked)
    // 2: the locomotion request a walk's animation follows, not counted (0: none); the IK and skeletal steps turn the
    // channel about the axis when it is set, and give it to the channel (cChannelUber +0xa8).
    virtual void SetLocoRequest(uint32_t value) = 0; // 2
    // 3: when set, Update leaves the time, the progress and the loops alone (only the weight follows the blend).
    virtual void SetHoldTime(bool value) = 0;
    // 4: added to the source's progress when the request follows a source (wrapped into 0..1).
    virtual void SetPhase(float phase) = 0;
    virtual cIGZUnknown *Target(int32_t index) = 0;                                  // 5
    virtual const nGZCompGeom::RigidTransform3 *TargetTransform(int32_t index) = 0;  // 6
    virtual int32_t TargetCount() = 0;                                               // 7
    virtual uint32_t LocoRequest() = 0; // 8
    virtual bool HoldTime() = 0;                                                     // 9
    virtual float Phase() = 0;                                                       // 10
};

} // namespace nGZSceneDBAnim
