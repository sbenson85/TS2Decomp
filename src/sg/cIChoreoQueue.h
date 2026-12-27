#pragma once
// nGZSceneDBAnim::cIChoreoQueue (lane 261124v, row CH-1): the interface of a scene node's choreography queue
// (sg/cChoreoQueue.h), the extension that holds the node's animation requests (cIChoreoRequest), the handlers that turn
// them into active animations (cIChoreoHandler), the channel outlets that apply the animation to the node's parts
// (cIChannelUberOutlet) and the IK targets read from the node's morph attributes. Interface id 0x1aff3bd4; its
// cIExtension is a virtual base. 85 slots (cChoreoQueue's face table 0xe61ea4), declared in slot order; every name is
// distinct, since MSVC puts a name's overloads together in a table. Names are ours (the RTTI has none), from the bodies
// and their callers (cAnimManager, the choreography utilities, cActiveAnimSkeletal*, ShowPlayingAnimations).
// RVAs are 1.18.0.187.
#include "compgeom/CompGeom.h" // RigidTransform3
#include "gz/cIGZUnknown.h"
#include "sg/SGNodeInterfaces.h"

#include <cstdint>

namespace nGZSceneGraph {
class cIBoneDataExtension;
}

namespace nGZSceneDBAnim {

class cIAnimManager;
class cIChoreoRequest;
class cIChoreoHandler;
class cIChannelUberOutlet;
struct ChoreoFace; // sg/cChoreoHandler.h

// A queue's client (the V4C list): something told each frame the queue's requests are done (slot 2) and of each timer
// wrap (slot 3). Its own vtable at +0 and its vbptr at +4, word 1 the cIGZUnknown it is counted through.
class cIChoreoQueueClient : public virtual cIGZUnknown {
public:
    // UNKNOWN: slots 0 and 1. The queue never calls them, and nothing in the image adds a client that we know of (the
    // queue's add-client slot 21 has no callers), so no body shows what they are.
    virtual void UnidentifiedClientSlot0() = 0;
    virtual void UnidentifiedClientSlot1() = 0;
    virtual void Update(int32_t ticks) = 0;     // 2
    virtual void ShiftTimes(int32_t delta) = 0; // 3
};

class cIChoreoQueue : public virtual nGZSceneGraph::cIExtension {
public:
    static constexpr uint32_t kIid = 0x1aff3bd4;

    // 0: `detach` (the manager and the choreography utilities pass true): the attached faces and the handlers dropped
    // too; always every request deactivated, the outlets, morphs and IK targets cleared and the skeleton dropped.
    virtual void Stop(bool detach) = 0;
    // 1: one step at the timer's ticks; `list` the manager's active list the queue is updated from (0: the requests'
    // list, 1: the raw outlets'). `applyOutlets` applies the outlets, `cancelDone` cancels and removes the done
    // requests (bools in 4-byte argument slots: the original tests their low bytes); `arg3` is not read.
    virtual void Update(int32_t ticks, int32_t list, bool applyOutlets, bool cancelDone, uint32_t arg3) = 0;
    virtual void OnTimerWrap(int32_t delta) = 0;         // 2: every request's, handler's and client's times moved
    virtual void SetManager(cIAnimManager *manager) = 0; // 3: uncounted

    // ---- the attached faces (V28; counted through their vbptr) ----
    virtual ChoreoFace *AttachedAtConst(int32_t index) = 0; // 4
    virtual ChoreoFace *AttachedAt(int32_t index) = 0;      // 5
    virtual void Attach(ChoreoFace *face) = 0;              // 6
    virtual void DetachAt(int32_t index) = 0;               // 7

    // ---- the requests (V34) ----
    virtual cIChoreoRequest *RequestAtConst(int32_t index) = 0; // 8
    virtual cIChoreoRequest *RequestAt(int32_t index) = 0;      // 9
    // 10: placed relative to the node (when the queue has a skeleton and the request an object), activated on list 0
    // when it is the first, counted, given the queue as its node and handed to every handler.
    virtual void AddRequest(cIChoreoRequest *request) = 0;
    virtual void DeactivateAll() = 0;          // 11: every request ended with the handlers and dropped
    virtual void RemoveCancelled() = 0;        // 12: the cancelled requests ended and dropped
    virtual void CancelDone() = 0;             // 13
    virtual void CancelAllButLatestDone() = 0; // 14: of the done ones, all but the one with the latest start tick

    // ---- the handlers (V40, ordered by Kind) ----
    virtual cIChoreoHandler *HandlerAtConst(int32_t index) = 0; // 15
    virtual cIChoreoHandler *HandlerAt(int32_t index) = 0;      // 16
    virtual void AddHandler(cIChoreoHandler *handler) = 0;      // 17: after the last of a lower or equal kind
    virtual void RemoveHandlerAt(int32_t index) = 0;            // 18

    // ---- the clients (V4C) ----
    virtual cIChoreoQueueClient *ClientAtConst(int32_t index) = 0; // 19
    virtual cIChoreoQueueClient *ClientAt(int32_t index) = 0;      // 20
    virtual void AddClient(cIChoreoQueueClient *client) = 0;       // 21
    virtual void RemoveClientAt(int32_t index) = 0;                // 22

    // ---- the queued outlets (V58, ordered by node depth) and the raw outlets (V64, uncounted) ----
    virtual cIChannelUberOutlet *QueuedAtConst(int32_t index) = 0; // 23
    virtual cIChannelUberOutlet *QueuedAt(int32_t index) = 0;      // 24
    virtual void AddQueued(cIChannelUberOutlet *outlet) = 0;       // 25
    virtual void RemoveQueuedAt(int32_t index) = 0;                // 26
    virtual void ClearQueued(bool removeExtensions) = 0;           // 27
    virtual void InsertRaw(cIChannelUberOutlet *outlet) = 0;       // 28
    virtual void EraseRaw(cIChannelUberOutlet *outlet) = 0;        // 29

    // ---- settings, morphs, transforms ----
    virtual void SetSkipFlag(int32_t flag) = 0;  // 30: FindNodeByName's skip flag
    virtual void SetScale(float value) = 0;    // 31
    virtual void SetMorphWeight(const char *name, float weight, bool applyToIKObjects) = 0; // 32: and the IK objects posed
    virtual void RemoveMorph(const char *name) = 0; // 33
    virtual void ClearMorphs() = 0;              // 34
    virtual void RefreshNodes() = 0;             // 35: the skeleton, its root_rot and the node's transforms
    virtual void SetTransforms(const nGZCompGeom::RigidTransform3 *local,
                               const nGZCompGeom::RigidTransform3 *world) = 0; // 36
    virtual void PlaceSkeletonAt(const nGZCompGeom::RigidTransform3 *world) = 0; // 37: the skeleton moved, requests re-placed
    virtual void SetBillboard(uint8_t on) = 0;   // 38: the "AnimBillboard" text output made or removed
    virtual void SetEnabled(uint8_t on) = 0;     // 39
    virtual void CollectIKTargets(bool includeOwner) = 0; // 40: the IK targets and objects from the owner's tree
    virtual void ClearIKTargets() = 0;           // 41

    // ---- the IK targets (an unordered map id -> {node, object, word}) ----
    virtual void SetIKTargetWord(int32_t id, uint32_t word) = 0; // 42: when present
    virtual void SetOutletMask(uint32_t mask) = 0;               // 43 (shared 0x326070)
    virtual uint32_t OutletMask() = 0;                           // 44
    // Each IK target lookup answers the target's node and sets its bone data extension (both uncounted; null when absent).
    virtual nGZSceneGraph::cICompositionTreeNode *
    FirstIKTarget(nGZSceneGraph::cIBoneDataExtension **outBoneData) = 0; // 45: the cursor reset
    virtual nGZSceneGraph::cICompositionTreeNode *NextIKTarget(nGZSceneGraph::cIBoneDataExtension **outBoneData) = 0; // 46
    virtual nGZSceneGraph::cICompositionTreeNode *
    IKTargetFullConst(int32_t id, nGZSceneGraph::cIBoneDataExtension **outBoneData, uint32_t *outWord) = 0; // 47
    virtual nGZSceneGraph::cICompositionTreeNode *
    IKTargetPairConst(int32_t id, nGZSceneGraph::cIBoneDataExtension **outBoneData) = 0;  // 48
    virtual nGZSceneGraph::cICompositionTreeNode *IKTargetNodeConst(int32_t id) = 0; // 49
    virtual nGZSceneGraph::cICompositionTreeNode *
    IKTargetFull(int32_t id, nGZSceneGraph::cIBoneDataExtension **outBoneData, uint32_t *outWord) = 0; // 50
    virtual nGZSceneGraph::cICompositionTreeNode *
    IKTargetPair(int32_t id, nGZSceneGraph::cIBoneDataExtension **outBoneData) = 0; // 51
    virtual nGZSceneGraph::cICompositionTreeNode *IKTargetNode(int32_t id) = 0;                   // 52
    virtual cIGZUnknown *IKObjectAt(int32_t index) = 0; // 53 (shared): V12C

    // ---- getters ----
    virtual cIAnimManager *GetManager() = 0;                 // 54
    virtual int32_t IndexOfAttached(ChoreoFace *face) = 0;   // 55: -1 when absent
    virtual int32_t AttachedCount() = 0;                     // 56
    virtual int32_t IndexOfRequest(cIChoreoRequest *request) = 0; // 57
    virtual int32_t RequestCount() = 0;                      // 58
    // 59: the first handler from `start` whose cIGZUnknown answers `iid` (counted into *out).
    virtual bool FindHandler(uint32_t iid, void **out, int32_t start) = 0;
    virtual int32_t IndexOfHandler(cIChoreoHandler *handler) = 0;   // 60
    virtual int32_t HandlerCount() = 0;                             // 61
    virtual int32_t IndexOfClient(cIChoreoQueueClient *client) = 0; // 62
    virtual int32_t ClientCount() = 0;                              // 63
    virtual int32_t IndexOfQueued(cIChannelUberOutlet *outlet) = 0; // 64
    virtual int32_t QueuedCount() = 0;                              // 65
    virtual int32_t SkipFlag() = 0;                                 // 66
    virtual float Scale() = 0;                                    // 67 (shared 0x284f70)
    virtual bool MorphWeight(const char *name, float *out) = 0;     // 68
    virtual uint32_t MorphCount() = 0;                              // 69
    virtual int32_t IKObjectCount() = 0;                            // 70 (shared)
    virtual nGZCompGeom::RigidTransform3 *LocalTransform() = 0;     // 71: the node's, at the last RefreshNodes
    virtual nGZCompGeom::RigidTransform3 *WorldTransform() = 0;     // 72
    virtual bool HasSkeleton() = 0;                                 // 73
    virtual nGZSceneGraph::cICompositionTreeNode *Skeleton() = 0;   // 74 (shared)
    virtual nGZSceneGraph::cITransformNode *RootRot() = 0;          // 75 (shared)
    virtual nGZCompGeom::RigidTransform3 *HeadLocalTransform() = 0;        // 76
    virtual uint32_t LookAtClassId() = 0;                           // 77 (shared): the look-at animation's class
    virtual uint32_t IKVectorCount() = 0;                           // 78 (shared): how many vectors 79 has filled
    virtual float *VectorAt(int32_t index) = 0;                     // 79: one of four 3-float vectors
    virtual uint8_t Billboard() = 0;                                // 80
    virtual uint8_t Enabled() = 0;                                  // 81
    virtual uint32_t IKTargetCount() = 0;                           // 82
    virtual bool HasNoIKTargets() = 0;                              // 83
    virtual int32_t Tick() = 0;                                     // 84 (shared 0x7d8120)
};

} // namespace nGZSceneDBAnim
