#pragma once
// nGZSceneDBAnim::cChoreoQueue (lane 261124v, row CH-1): a scene node's choreography queue, the extension (type name
// "choreo_queue", class id 0xdaff3bda, interface sg/cIChoreoQueue.h) that holds the node's animation requests and hands
// them to its handlers, applies the channel outlets the handlers' animations write, and keeps the node's IK targets.
// The node's anim manager (sg/cAnimManager.h) updates it while it is on one of the manager's active lists: list 0 while
// it has requests, list 1 while it has raw outlets. RVAs are 1.18.0.187.
//
// The game's object (0x154 bytes) is cExtension's part (src/sg/cExtension.h), then the members below, then:
//   +0x140 vtordisp, +0x144 the virtual base cIExtension (vtable 0xe61e34)
//   +0x148 vtordisp, +0x14c the virtual base cIChoreoQueue (vtable 0xe61ea4, 85 slots; its own vbptr at +0x150)
// The primary vtable 0xe61e0c (the deleting destructor 0x9d2080), the referent's 0xe61e14, the vbtables 0xe61ff8 and
// 0xe62004. Ours is our compiler's class with the same bases (cAnimManager's shape); MSVC 14.40 lays it out the same.
//
// Not a leaf: nTSSG::cCustomChoreoQueue (constructor 0x2bb520, deleting destructor 0x2bb640, QueryInterface 0x2bbd00)
// derives from it, calling the constructor 0x9d1970 (most-derived flag 0) and the destructor 0x9d1e60, and keeps the
// face's table pointing at the image's vtordisp thunks. So the constructor, the destructor and every own face body of 5
// bytes or more are hooked at their RVAs (the face bodies through adapters that find the object from the face, as
// cChoreoHandler's); the bodies folded with other classes' (slots 43, 53, 67, 70, 74, 75, 77, 78, 84) are ours in our
// table and stay unhooked.
//
// The game's bodies call the queue's own slots through the face's table (a subclass could override them; none does), and
// ours keep those calls virtual.
#include "compgeom/CompGeom.h"
#include "sg/SGNodeInterfaces.h"   // cITransformNode
#include "sg/cBoneDataExtension.h" // cIBoneDataExtension
#include "sg/cChoreoHandler.h"     // cIChoreoHandler, ChoreoFaceRef
#include "sg/cExtension.h"
#include "sg/cIChoreoQueue.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace nGZSceneGraph {
class cIDataListItem;
} // namespace nGZSceneGraph

namespace nGZSceneDBAnim {

class cIChannelUberOutlet;
class cIChoreoRequest;

// C4250 ("inherits ... via dominance"): intended, as cAnimManager's.
#pragma warning(push)
#pragma warning(disable : 4250)
class cChoreoQueue : public nGZSceneGraph::cExtension, public virtual cIChoreoQueue {
public:
    static constexpr uint32_t kClassId = 0xdaff3bda;
    static constexpr uint32_t kVersion = 1; // the type-info record's version (0x9d5610)
    static constexpr uint32_t kSize = 0x154;
    static constexpr int32_t kFace = 0x14c; // the cIChoreoQueue face's place
    static constexpr int32_t kNoTick = static_cast<int32_t>(0x80000100);
    // The look-at animation's framework class (+0xd0, slot 77; the IK handler creates its look-at through it):
    // cActiveAnimLookAt's (factory 0xa04dc0) until CollectIKTargets finds the dog's first target, then
    // cActiveAnimLookAtDog's (factory 0xa08c30).
    static constexpr uint32_t kLookAtClass = 0x6a6fd053;
    static constexpr uint32_t kLookAtDogClass = 0x2fa18737;

    // One IK target (the map's value, keyed by the node's tag CRC): CollectIKTargets fills them from the
    // owner's descendants (each a cITransformNode, with its bone_data extension when it has one), the IK handler reads
    // them. Both references are counted: the map's node destructor (0x9d1440) releases the extension, then the node.
    struct IKTarget {
        fx::CountedRef<nGZSceneGraph::cITransformNode> node;          // +0
        fx::CountedRef<nGZSceneGraph::cIBoneDataExtension> boneData; // +4 (released through its virtual cIGZUnknown)
        uint32_t word;                                                 // +8
    };
    using IKTargetMap = std::unordered_map<int32_t, IKTarget>;

    // 0x9d3030 (__cdecl): the COM director's factory for kClassId: a new queue (count 0), as its cIExtension (reached
    // through the cIChoreoQueue face's vbptr).
    static cIGZUnknown *__cdecl Create();

    cChoreoQueue(); // 0x9d1970 (ret 4: the most-derived flag)
    cChoreoQueue(const cChoreoQueue &) = delete;
    cChoreoQueue &operator=(const cChoreoQueue &) = delete;
    ~cChoreoQueue() override; // 0x9d1e60 (deleting 0x9d2080): Stop(true) first, then the members

    // ---- the referent face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override;   // 0x9d40a0: kIid, else cExtension's
    void Read(ifaces::cIGZPersistReader *reader) override;    // slot 3, shared 0x300a0: nothing (a queue is not saved)
    cPersistTypeInfo GetTypeInfo() override;                  // 0x9d5610: {"cChoreoQueue", kClassId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override;   // slot 5, shared 0x300a0: nothing

    // ---- cIExtension ----
    nGZSceneGraph::cIExtension *Clone() override; // 15: folded `return 0`: a queue is never cloned
    bool IsKindOf(uint32_t iid) override;         // 23: 0x9d54f0
    const char *GetTypeName() override;           // 25: 0x9d3000, "choreo_queue"

    // ---- cIChoreoQueue (bodies take this = the face, +0x14c) ----
    void Stop(bool detach) override;                                                          // 0: 0x9d5390
    void Update(int32_t ticks, int32_t list, bool applyOutlets, bool cancelDone, uint32_t arg3) override; // 1: 0x9d2a00
    void OnTimerWrap(int32_t delta) override;                                                 // 2: 0x9d5530
    void SetManager(cIAnimManager *manager) override;                                         // 3: 0x9d4d40
    ChoreoFace *AttachedAtConst(int32_t index) override;                                      // 4: 0x9d2fd0
    ChoreoFace *AttachedAt(int32_t index) override;                                           // 5: 0x9d2fd0
    void Attach(ChoreoFace *face) override;                                                   // 6: 0x9d2820
    void DetachAt(int32_t index) override;                                                    // 7: 0x9d47c0
    cIChoreoRequest *RequestAtConst(int32_t index) override;                                  // 8: 0x9d2f10
    cIChoreoRequest *RequestAt(int32_t index) override;                                       // 9: 0x9d2f10
    void AddRequest(cIChoreoRequest *request) override;                                       // 10: 0x9d23f0
    void DeactivateAll() override;                                                            // 11: 0x9d4220
    void RemoveCancelled() override;                                                          // 12: 0x9d4990
    void CancelDone() override;                                                               // 13: 0x9d3d30
    void CancelAllButLatestDone() override;                                                   // 14: 0x9d3d70
    cIChoreoHandler *HandlerAtConst(int32_t index) override;                                  // 15: 0x9d2ef0
    cIChoreoHandler *HandlerAt(int32_t index) override;                                       // 16: 0x9d2ef0
    void AddHandler(cIChoreoHandler *handler) override;                                       // 17: 0x9d22d0
    void RemoveHandlerAt(int32_t index) override;                                             // 18: 0x9d46c0
    cIChoreoQueueClient *ClientAtConst(int32_t index) override;                               // 19: 0x9d2eb0
    cIChoreoQueueClient *ClientAt(int32_t index) override;                                    // 20: 0x9d2eb0
    void AddClient(cIChoreoQueueClient *client) override;                                     // 21: 0x9d20b0
    void RemoveClientAt(int32_t index) override;                                              // 22: 0x9d44c0
    cIChannelUberOutlet *QueuedAtConst(int32_t index) override;                               // 23: 0x9d2ed0
    cIChannelUberOutlet *QueuedAt(int32_t index) override;                                    // 24: 0x9d2ed0
    void AddQueued(cIChannelUberOutlet *outlet) override;                                     // 25: 0x9d2170
    void RemoveQueuedAt(int32_t index) override;                                              // 26: 0x9d45a0
    void ClearQueued(bool removeExtensions) override;                                         // 27: 0x9d4110
    void InsertRaw(cIChannelUberOutlet *outlet) override;                                     // 28: 0x9d28e0
    void EraseRaw(cIChannelUberOutlet *outlet) override;                                      // 29: 0x9d48a0
    void SetSkipFlag(int32_t flag) override;                                                  // 30: 0x9d4dc0
    void SetScale(float value) override;                                                    // 31: 0x9d5350
    void SetMorphWeight(const char *name, float weight, bool applyToIKObjects) override;      // 32: 0x9d4de0
    void RemoveMorph(const char *name) override;                                              // 33: 0x9d4bd0
    void ClearMorphs() override;                                                              // 34: 0x9d4460
    void RefreshNodes() override;                                                             // 35: 0x9d3b00
    void SetTransforms(const nGZCompGeom::RigidTransform3 *local,
                       const nGZCompGeom::RigidTransform3 *world) override;                   // 36: 0x9d3a90
    void PlaceSkeletonAt(const nGZCompGeom::RigidTransform3 *world) override;                 // 37: 0x9d56c0
    void SetBillboard(uint8_t on) override;                                                   // 38: 0x9d4c50
    void SetEnabled(uint8_t on) override;                                                     // 39: 0x9d5370
    void CollectIKTargets(bool includeOwner) override;                                        // 40: 0x9d3260
    void ClearIKTargets() override;                                                           // 41: 0x9d2f30
    void SetIKTargetWord(int32_t id, uint32_t word) override;                                 // 42: 0x9d4d60
    void SetOutletMask(uint32_t mask) override;                                               // 43: shared 0x326070
    uint32_t OutletMask() override;                                                           // 44: 0x9d30c0 (4 bytes)
    nGZSceneGraph::cICompositionTreeNode *FirstIKTarget(nGZSceneGraph::cIBoneDataExtension **outBoneData) override; // 45: 0x9d2d40
    nGZSceneGraph::cICompositionTreeNode *NextIKTarget(nGZSceneGraph::cIBoneDataExtension **outBoneData) override; // 46: 0x9d3ec0
    nGZSceneGraph::cICompositionTreeNode *IKTargetFullConst(int32_t id, nGZSceneGraph::cIBoneDataExtension **outBoneData,
                                                            uint32_t *outWord) override;      // 47: 0x9d2e40
    nGZSceneGraph::cICompositionTreeNode *IKTargetPairConst(int32_t id,
                                                            nGZSceneGraph::cIBoneDataExtension **outBoneData) override; // 48: 0x9d2de0
    nGZSceneGraph::cICompositionTreeNode *IKTargetNodeConst(int32_t id) override;             // 49: 0x9d2d90
    nGZSceneGraph::cICompositionTreeNode *IKTargetFull(int32_t id, nGZSceneGraph::cIBoneDataExtension **outBoneData,
                                                       uint32_t *outWord) override;           // 50: 0x9d2e40
    nGZSceneGraph::cICompositionTreeNode *IKTargetPair(int32_t id,
                                                       nGZSceneGraph::cIBoneDataExtension **outBoneData) override; // 51: 0x9d2de0
    nGZSceneGraph::cICompositionTreeNode *IKTargetNode(int32_t id) override;                  // 52: 0x9d2d90
    cIGZUnknown *IKObjectAt(int32_t index) override;                                          // 53: shared 0x9d3e10
    cIAnimManager *GetManager() override;                                                     // 54: 0x9d29f0
    int32_t IndexOfAttached(ChoreoFace *face) override;                                       // 55: 0x9d3220
    int32_t AttachedCount() override;                                                         // 56: 0x9d3fa0
    int32_t IndexOfRequest(cIChoreoRequest *request) override;                                // 57: 0x9d31d0
    int32_t RequestCount() override;                                                          // 58: 0x9d3f80
    bool FindHandler(uint32_t iid, void **out, int32_t start) override;                       // 59: 0x9d4010
    int32_t IndexOfHandler(cIChoreoHandler *handler) override;                                // 60: 0x9d3190
    int32_t HandlerCount() override;                                                          // 61: 0x9d3f60
    int32_t IndexOfClient(cIChoreoQueueClient *client) override;                              // 62: 0x9d3110
    int32_t ClientCount() override;                                                           // 63: 0x9d3f20
    int32_t IndexOfQueued(cIChannelUberOutlet *outlet) override;                              // 64: 0x9d3150
    int32_t QueuedCount() override;                                                           // 65: 0x9d3f40
    int32_t SkipFlag() override;                                                              // 66: 0x9d3e00
    float Scale() override;                                                                 // 67: shared 0x284f70
    bool MorphWeight(const char *name, float *out) override;                                  // 68: 0x9d3e30
    uint32_t MorphCount() override;                                                           // 69: 0x9d3fe0
    int32_t IKObjectCount() override;                                                         // 70: shared 0x9d3fc0
    nGZCompGeom::RigidTransform3 *LocalTransform() override;                                  // 71: 0x9d4000
    nGZCompGeom::RigidTransform3 *WorldTransform() override;                                  // 72: 0x9d30d0
    bool HasSkeleton() override;                                                              // 73: 0x9d3d00
    nGZSceneGraph::cICompositionTreeNode *Skeleton() override;                                // 74: shared
    nGZSceneGraph::cITransformNode *RootRot() override;                                       // 75: shared
    nGZCompGeom::RigidTransform3 *HeadLocalTransform() override;                                     // 76: 0x9d3e80
    uint32_t LookAtClassId() override;                                                        // 77: shared
    uint32_t IKVectorCount() override;                                                        // 78: shared
    float *VectorAt(int32_t index) override;                                                  // 79: 0x9d3e90
    uint8_t Billboard() override;                                                             // 80: 0x9d29e0
    uint8_t Enabled() override;                                                               // 81: 0x9d3d20
    uint32_t IKTargetCount() override;                                                        // 82: 0x9d3f10 (4 bytes)
    bool HasNoIKTargets() override;                                                           // 83: 0x9d3ce0
    int32_t Tick() override;                                                                  // 84: shared 0x7d8120

    // The face as the requests, handlers and outlets are told it (the game passes `this` adjusted to +0x14c).
    cIChoreoQueue *Face() { return static_cast<cIChoreoQueue *>(this); }

    cIAnimManager *mManager = nullptr;                                     // +0x18 uncounted (slot 3)
    int32_t mSkipFlag = -1;                                                // +0x1c FindNodeByName's skip flag
    float mScale = 1.0f;                                                 // +0x20
    fx::CountedRef<nGZSceneGraph::cIDataListItem> mMorphs;                 // +0x24 the morph weights (a data list)
    std::vector<ChoreoFaceRef> mAttached;                                  // +0x28
    std::vector<fx::CountedRef<cIChoreoRequest>> mRequests;                // +0x34
    std::vector<fx::CountedRef<cIChoreoHandler>> mHandlers;                // +0x40 ordered by Kind
    std::vector<fx::CountedRef<cIChoreoQueueClient>> mClients;             // +0x4c
    std::vector<fx::CountedRef<cIChannelUberOutlet>> mQueued;              // +0x58 ordered by node depth
    std::vector<cIChannelUberOutlet *> mRaw;                               // +0x64 ordered by node depth, uncounted
    uint8_t mBillboard = 0;                                                // +0x70
    uint8_t mEnabled = 1;                                                  // +0x71
    nGZCompGeom::RigidTransform3 mLocal{{0, 0, 0}, {0, 0, 0, 1.0f}};       // +0x74 the node's local transform
    nGZCompGeom::RigidTransform3 mWorld{{0, 0, 0}, {0, 0, 0, 1.0f}};       // +0x90 the node's world transform
    fx::CountedRef<nGZSceneGraph::cICompositionTreeNode> mSkeleton;        // +0xac IK target 0xe6e97a71's node
    fx::CountedRef<nGZSceneGraph::cITransformNode> mRootRot;               // +0xb0 its "root_rot"
    nGZCompGeom::RigidTransform3 mHeadLocalTransform{{0, 0, 0}, {0, 0, 0, 1.0f}}; // +0xb4
    uint32_t mLookAtClassId = kLookAtClass;                                // +0xd0
    uint32_t mIKVectorCount = 0;                                           // +0xd4 the vectors CollectIKTargets read
    float mVectors[4][3] = {};                                             // +0xd8 IK target rotations as Euler angles
    IKTargetMap mIKTargets;                                                // +0x108
    uint32_t mOutletMask = 0;                                              // +0x128 (Update: the outlets' binding mask)
    std::vector<fx::CountedRef<nGZSceneGraph::cITransformNode>> mIKObjects; // +0x12c the targets with morph data lists
    // +0x138 First/NextIKTarget's place. Meaningful only within one walk (SGUtilitiesIK's First..Next loop, which
    // nothing interleaves with CollectIKTargets' inserts); a later walk starts again at First.
    IKTargetMap::iterator mCursor;
    int32_t mTick = kNoTick;                                               // +0x13c
};
#pragma warning(pop)

static_assert(offsetof(cChoreoQueue, mManager) == 0x18 && offsetof(cChoreoQueue, mMorphs) == 0x24 &&
                  offsetof(cChoreoQueue, mAttached) == 0x28 && offsetof(cChoreoQueue, mRaw) == 0x64 &&
                  offsetof(cChoreoQueue, mBillboard) == 0x70 && offsetof(cChoreoQueue, mLocal) == 0x74 &&
                  offsetof(cChoreoQueue, mSkeleton) == 0xac && offsetof(cChoreoQueue, mHeadLocalTransform) == 0xb4 &&
                  offsetof(cChoreoQueue, mVectors) == 0xd8 && offsetof(cChoreoQueue, mIKTargets) == 0x108 &&
                  offsetof(cChoreoQueue, mOutletMask) == 0x128 && offsetof(cChoreoQueue, mIKObjects) == 0x12c &&
                  offsetof(cChoreoQueue, mCursor) == 0x138 && offsetof(cChoreoQueue, mTick) == 0x13c,
              "cChoreoQueue layout");

// The hook entries' targets: the image's entry points (the subclass's direct calls, and the bodies behind the image's
// vtordisp thunks, this = the face), each the class's member called qualified (no dispatch).
struct cChoreoQueueAdapters {
    static void __fastcall Destruct(cChoreoQueue *self, void *);
    static cChoreoQueue *__fastcall DeletingDestructor(cChoreoQueue *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *referent, void *, uint32_t iid, void **out);
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *referent, void *, cPersistTypeInfo *out);
    static bool __fastcall IsKindOf(void *extension, void *, uint32_t iid);
    static const char *__fastcall GetTypeName(void *extension, void *);
    static uint32_t __fastcall ClassId(void *, void *);

    static void __fastcall Stop(void *face, void *, bool detach);
    static void __fastcall Update(void *face, void *, int32_t ticks, int32_t list, bool applyOutlets,
                                  bool cancelDone, uint32_t arg3);
    static void __fastcall OnTimerWrap(void *face, void *, int32_t delta);
    static void __fastcall SetManager(void *face, void *, cIAnimManager *manager);
    static ChoreoFace *__fastcall AttachedAt(void *face, void *, int32_t index);
    static void __fastcall Attach(void *face, void *, ChoreoFace *attached);
    static void __fastcall DetachAt(void *face, void *, int32_t index);
    static cIChoreoRequest *__fastcall RequestAt(void *face, void *, int32_t index);
    static void __fastcall AddRequest(void *face, void *, cIChoreoRequest *request);
    static void __fastcall DeactivateAll(void *face, void *);
    static void __fastcall RemoveCancelled(void *face, void *);
    static void __fastcall CancelDone(void *face, void *);
    static void __fastcall CancelAllButLatestDone(void *face, void *);
    static cIChoreoHandler *__fastcall HandlerAt(void *face, void *, int32_t index);
    static void __fastcall AddHandler(void *face, void *, cIChoreoHandler *handler);
    static void __fastcall RemoveHandlerAt(void *face, void *, int32_t index);
    static cIChoreoQueueClient *__fastcall ClientAt(void *face, void *, int32_t index);
    static void __fastcall AddClient(void *face, void *, cIChoreoQueueClient *client);
    static void __fastcall RemoveClientAt(void *face, void *, int32_t index);
    static cIChannelUberOutlet *__fastcall QueuedAt(void *face, void *, int32_t index);
    static void __fastcall AddQueued(void *face, void *, cIChannelUberOutlet *outlet);
    static void __fastcall RemoveQueuedAt(void *face, void *, int32_t index);
    static void __fastcall ClearQueued(void *face, void *, bool removeExtensions);
    static void __fastcall InsertRaw(void *face, void *, cIChannelUberOutlet *outlet);
    static void __fastcall EraseRaw(void *face, void *, cIChannelUberOutlet *outlet);
    static void __fastcall SetSkipFlag(void *face, void *, int32_t flag);
    static void __fastcall SetScale(void *face, void *, float value);
    static void __fastcall SetMorphWeight(void *face, void *, const char *name, float weight, bool applyToIKObjects);
    static void __fastcall RemoveMorph(void *face, void *, const char *name);
    static void __fastcall ClearMorphs(void *face, void *);
    static void __fastcall RefreshNodes(void *face, void *);
    static void __fastcall SetTransforms(void *face, void *, const nGZCompGeom::RigidTransform3 *local,
                                         const nGZCompGeom::RigidTransform3 *world);
    static void __fastcall PlaceSkeletonAt(void *face, void *, const nGZCompGeom::RigidTransform3 *world);
    static void __fastcall SetBillboard(void *face, void *, uint8_t on);
    static void __fastcall SetEnabled(void *face, void *, uint8_t on);
    static void __fastcall CollectIKTargets(void *face, void *, bool includeOwner);
    static void __fastcall ClearIKTargets(void *face, void *);
    static void __fastcall SetIKTargetWord(void *face, void *, int32_t id, uint32_t word);
    static nGZSceneGraph::cICompositionTreeNode *__fastcall FirstIKTarget(void *face, void *,
                                                                          nGZSceneGraph::cIBoneDataExtension **outBoneData);
    static nGZSceneGraph::cICompositionTreeNode *__fastcall NextIKTarget(void *face, void *,
                                                                         nGZSceneGraph::cIBoneDataExtension **outBoneData);
    static nGZSceneGraph::cICompositionTreeNode *__fastcall IKTargetFull(void *face, void *, int32_t id,
                                                                         nGZSceneGraph::cIBoneDataExtension **outBoneData,
                                                                         uint32_t *outWord);
    static nGZSceneGraph::cICompositionTreeNode *__fastcall IKTargetPair(void *face, void *, int32_t id,
                                                                         nGZSceneGraph::cIBoneDataExtension **outBoneData);
    static nGZSceneGraph::cICompositionTreeNode *__fastcall IKTargetNode(void *face, void *, int32_t id);
    static cIAnimManager *__fastcall GetManager(void *face, void *);
    static int32_t __fastcall IndexOfAttached(void *face, void *, ChoreoFace *attached);
    static int32_t __fastcall AttachedCount(void *face, void *);
    static int32_t __fastcall IndexOfRequest(void *face, void *, cIChoreoRequest *request);
    static int32_t __fastcall RequestCount(void *face, void *);
    static bool __fastcall FindHandler(void *face, void *, uint32_t iid, void **out, int32_t start);
    static int32_t __fastcall IndexOfHandler(void *face, void *, cIChoreoHandler *handler);
    static int32_t __fastcall HandlerCount(void *face, void *);
    static int32_t __fastcall IndexOfClient(void *face, void *, cIChoreoQueueClient *client);
    static int32_t __fastcall ClientCount(void *face, void *);
    static int32_t __fastcall IndexOfQueued(void *face, void *, cIChannelUberOutlet *outlet);
    static int32_t __fastcall QueuedCount(void *face, void *);
    static int32_t __fastcall SkipFlag(void *face, void *);
    static bool __fastcall MorphWeight(void *face, void *, const char *name, float *out);
    static uint32_t __fastcall MorphCount(void *face, void *);
    static nGZCompGeom::RigidTransform3 *__fastcall LocalTransform(void *face, void *);
    static nGZCompGeom::RigidTransform3 *__fastcall WorldTransform(void *face, void *);
    static bool __fastcall HasSkeleton(void *face, void *);
    static nGZCompGeom::RigidTransform3 *__fastcall HeadLocalTransform(void *face, void *);
    static float *__fastcall VectorAt(void *face, void *, int32_t index);
    static uint8_t __fastcall Billboard(void *face, void *);
    static uint8_t __fastcall Enabled(void *face, void *);
    static bool __fastcall HasNoIKTargets(void *face, void *);
};

// The compiler's constructor (`??0cChoreoQueue@nGZSceneDBAnim@@QAE@XZ`, ret 4 with the most-derived flag): the hook on
// 0x9d1970.
extern "C" const uint8_t AN_cChoreoQueue_Constructor;

} // namespace nGZSceneDBAnim
