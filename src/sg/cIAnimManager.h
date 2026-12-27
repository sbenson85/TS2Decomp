#pragma once
// nGZSceneDBAnim::cIAnimManager (lane 261124q, row SDB-2; cIChoreoQueue is in sg/cIChoreoQueue.h). The manager
// (sg/cAnimManager.h) is the extension a scene node keeps for the choreography queues animating under it: it holds the
// queues counted, two "active" lists the queues put themselves on (list 0 and list 1, updated with different arguments),
// a timer it listens to, and the removals and deactivations it defers until its next Flush.
#include "sg/SGNodeInterfaces.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIAnimTimer.h"

#include <cstdint>

namespace nGZSceneGraph {
class cISceneNode;
} // namespace nGZSceneGraph

namespace nGZSceneDBAnim {

class cIAnimManager;

// nGZSceneDBAnim::cIAnimManager (interface id 0x3afeef61; cAnimManager's face at +0x70, vtable 0xe67bac, 19 slots, its
// cIExtension a virtual base). The face is also the timer listener (AnimTimerListener): the timer calls slot 0 with null
// when it goes away and slot 3 when its ticks wrap. Lane 261124m declared slots 0, 1, 13 and 14 from cSceneDBAnimSystem's
// calls; the rest are named from cAnimManager's bodies.
class cIAnimManager : public virtual nGZSceneGraph::cIExtension {
public:
    static constexpr uint32_t kIid = 0x3afeef61;

    virtual void SetTimer(cIAnimTimer *timer) = 0;                      // 0: counted; listens to it
    virtual void Detach() = 0;                                          // 1: every queue removed, the timer and the owner dropped
    virtual void Update(bool applyOutlets, bool cancelDone) = 0;        // 2: the active queues' Update, then Flush
    virtual void OnTimerWrap(int32_t delta) = 0;                        // 3: passed to every queue
    virtual cIChoreoQueue *GetQueueConst(int32_t index) = 0;            // 4
    virtual cIChoreoQueue *GetQueue(int32_t index) = 0;                 // 5
    virtual void AddQueue(cIChoreoQueue *queue) = 0;                    // 6: counted, and the queue told its manager
    virtual void RemoveQueue(cIChoreoQueue *queue) = 0;                 // 7: at the next Flush
    virtual cIChoreoQueue *GetActiveConst(int32_t index, int32_t list) = 0; // 8
    virtual cIChoreoQueue *GetActive(int32_t index, int32_t list) = 0;  // 9
    virtual void Activate(cIChoreoQueue *queue, int32_t list) = 0;      // 10: now (a pending Deactivate cancelled)
    virtual void Deactivate(cIChoreoQueue *queue, int32_t list) = 0;    // 11: at the next Flush
    virtual void Flush() = 0;                                           // 12: the deferred deactivations and removals
    virtual nGZSceneGraph::cISceneNode *GetSceneNode() = 0;             // 13: the owner as a scene node (uncounted), or null
    virtual cIAnimTimer *Timer() = 0;                                   // 14: not counted
    virtual int32_t IndexOfQueue(cIChoreoQueue *queue) = 0;             // 15: or -1
    virtual int32_t QueueCount() = 0;                                   // 16
    virtual int32_t IndexOfActive(cIChoreoQueue *queue, int32_t list) = 0; // 17: or -1
    virtual int32_t ActiveCount(int32_t list) = 0;                      // 18
};

} // namespace nGZSceneDBAnim
