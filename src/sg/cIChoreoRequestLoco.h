#pragma once
#include "sg/cBlendFunction2.h" // cIBlendFunction2
#include "sg/cIChoreoRequest.h"

#include <cstdint>

namespace nGZSceneGraph {
class cICompositionTreeNode;
}

// nGZSceneDBAnim::cIChoreoRequestLoco (lane 261125a): the view of a walk request (cChoreoRequestLoco), on the virtual
// cIChoreoRequest: its own vtable (39 slots) and then its vbptr (words: the cIGZUnknown, the cIChoreoRequest). The
// locomotion helpers fill one in for a walk along a path (MakeLocomotionRequest 0xae2280), the locomotion handler plays
// it (cChoreoHandlerLoco) and the locomotion animation reads it as it runs and plans the walk's end from it
// (cActiveAnimLoco). RVAs are 1.18.0.187.
//
// The callers outside this class still reach it through the generated ifaces::cIChoreoRequestLoco (the same slots):
// its SetState is SetLocoState here, its SetBlend SetSpeedBlend.
namespace nGZSceneDBAnim {

class cIChoreoRequestLoco : public virtual cIChoreoRequest {
public:
    static constexpr uint32_t kIid = 0xdc1d0085;

    // The locomotion animation's states (LocoState): 1 a turn in place, 2 and 3 headings set from outside (the path's
    // own not asked), 5 a blend toward the end, 6 started.
    enum : uint32_t { kTurnInPlace = 1 };

    virtual void SetPath(void *path) = 0;                       // 0: a cIPath face, counted through its vbptr word 1
    virtual void SetStartHeading(float heading) = 0;            // 1
    virtual void SetEndHeading(float heading) = 0;              // 2
    virtual void SetTurn(float turn) = 0;                       // 3
    virtual void SetLocoState(uint32_t state) = 0;              // 4
    virtual void SetDurationMs(float ms) = 0;                   // 5: the speed (per ms) as ms / 1000
    virtual void SetSpeed(float speed) = 0;                     // 6: the speed and its size
    virtual void SetSpeedBlend(cIBlendFunction2 *blend) = 0;    // 7: counted through its cIGZUnknown
    virtual void SetStartKey(float key) = 0;                    // 8
    virtual void SetStartPhase(float phase) = 0;                // 9
    virtual void SetEndKey(float key) = 0;                      // 10
    virtual void SetStartWeight(float weight) = 0;              // 11
    virtual void SetTurnTicks(int32_t ticks) = 0;               // 12: a turn in place's length
    virtual void SetEndPhase(float phase) = 0;                  // 13
    virtual void SetSlotWeight(int32_t index, float weight) = 0; // 14: index 0..19, unchecked
    virtual void SetObjectCC(cIGZUnknown *object) = 0;          // 15: counted
    // 16: the debug display's node (counted); the one it replaces is taken out of its parent first.
    virtual void SetDisplayNode(nGZSceneGraph::cICompositionTreeNode *node) = 0;
    // 17: the walk brought to an end at `tick` (once more round the path at most).
    virtual void EndWalk(int32_t tick, bool toEndPose, bool addStill) = 0;
    virtual void *Path() = 0;                                   // 18
    virtual float StartHeading() = 0;                           // 19
    virtual float EndHeading() = 0;                             // 20
    virtual float Turn() = 0;                                   // 21
    virtual uint32_t LocoState() = 0;                           // 22
    virtual double DurationMs() = 0;                            // 23: the speed times 1000, unrounded (st0)
    virtual float Speed() = 0;                                  // 24
    virtual cIBlendFunction2 *SpeedBlend() = 0;                 // 25
    virtual float StartKey() = 0;                               // 26
    virtual float StartPhase() = 0;                             // 27
    virtual float StartWeight() = 0;                            // 28
    virtual int32_t TurnTicks() = 0;                            // 29
    virtual float EndKey() = 0;                                 // 30
    virtual float EndPhase() = 0;                               // 31
    virtual float SlotWeight(int32_t index) = 0;                // 32
    virtual cIGZUnknown *ObjectCC() = 0;                        // 33
    virtual nGZSceneGraph::cICompositionTreeNode *DisplayNode() = 0; // 34
    virtual float *Position() = 0;                              // 35: Update's point on the path (3 floats)
    virtual float Heading() = 0;                                // 36: Update's heading
    virtual float FinalHeading() = 0;                           // 37: the heading at the end (Update's)
    // 38: the path's turn (its slot 21) at the request's time, or with `smooth` the mean of nine samples just before
    // it, each held to [-limit, limit]; 0 without a path.
    virtual float PathTurn(bool smooth, float limit) = 0;
};

} // namespace nGZSceneDBAnim
