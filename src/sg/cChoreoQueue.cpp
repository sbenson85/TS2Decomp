// nGZSceneDBAnim::cChoreoQueue (lane 261124v, row CH-1). Layout and the hook decision: src/sg/cChoreoQueue.h.
#include "sg/cChoreoQueue.h"

#include "game/original.h"
#include "sg/SGUtilities.h"
#include "sg/cChannelUberOutlet.h" // cIChannelUberOutlet
#include "sg/cChoreoHandlerIK.h"   // cIChoreoHandlerIK
#include "sg/cDataListItem.h"      // cIDataListItem
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "misc/Quaternion.h"
#include "sg/SGLocalString.h"
#include "sg/cAnimResourceConst.h"   // cIAnimResource
#include "sg/cBoneDataExtension.h"   // cIBoneDataExtension
#include "sg/cDataListExtension.h"   // cIDataListExtension
#include "sg/cIAnimTimer.h"
#include "sg/cSGResource.h"          // cISGResource
#include "sg/cSceneGraphSystem.h"    // cISceneNodeIterator
#include "simantics/SimGeometry.h"   // RotateByQuaternion
#include "rz/StaticGetters.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <new>
#include <cstring>
#include <iterator>

#pragma comment(linker, "/alternatename:_AN_cChoreoQueue_Constructor=??0cChoreoQueue@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

using nGZCompGeom::RigidTransform3;
using nGZSceneGraph::cExtension;
using nGZSceneGraph::cIBoneDataExtension;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cITransformNode;

static_assert(sizeof(cChoreoQueue) == cChoreoQueue::kSize, "cChoreoQueue size (the factory allocates 0x154)");
static_assert(sizeof(cChoreoQueue::IKTargetMap) == 0x20, "the IK target map (the image's 0x20-byte unordered_map)");

namespace {

// The IK target the skeleton is found by (RefreshNodes) and the IK handler's interface (Update).
constexpr int32_t kSkeletonTarget = static_cast<int32_t>(0xe6e97a71);
// The billboard text output's name (the game's string at 0x1062834; ours, the same text).
constexpr char kBillboardName[] = "AnimBillboard";

RigidTransform3 FromNodeTransform(const nGZSceneGraph::cRigidTransform &t)
{
    RigidTransform3 out;
    static_assert(sizeof(out) == sizeof(t.mValues));
    std::memcpy(&out, t.mValues, sizeof(out));
    return out;
}

RigidTransform3 Identity() { return RigidTransform3{{0, 0, 0}, {0, 0, 0, 1.0f}}; }

math::Quaternion RotationOf(const nGZSceneGraph::cRigidTransform &t)
{
    return math::Quaternion{t.mValues[3], t.mValues[4], t.mValues[5], t.mValues[6]};
}

// A transform's rotation words (x, y, z, w) as a quaternion.
math::Quaternion QuaternionOf(const float (&rotation)[4])
{
    return math::Quaternion{rotation[0], rotation[1], rotation[2], rotation[3]};
}

// QueryInterface into a typed pointer: the face `asked` answers for `iid` (counted; the caller releases it whenever it
// is set, whatever the answer), and whether it answered.
template <typename T, typename Unknown> bool QueryAs(Unknown *asked, uint32_t iid, T **out)
{
    void *raw = nullptr;
    const bool answered = asked->QueryInterface(iid, &raw);
    *out = static_cast<T *>(raw);
    return answered;
}

// The IK objects' morph data lists and their entries (CollectIKTargets, SetMorphWeight).
constexpr char kMorphBase[] = "IKTargetMorphBase";
constexpr char kMorphDelta[] = "IKTargetMorphDelta";
constexpr char kMorphTranslation[] = "IKTargetMorphBoneTranslation";
constexpr char kMorphRotation[] = "IKTargetMorphBoneRotation";
constexpr float kPi = 3.14159274f;     // 0x40490fdb
constexpr float kTwoPi = 6.28318548f;  // 0x40c90fdb

// CollectIKTargets: the head transform's target, and the two sets of targets whose rotations become the vectors (the
// dog's set, chosen by its first target's presence, with the dog's look-at class).
constexpr int32_t kOriginTarget = 0x42cd1793;
constexpr int32_t kFirstSet[3] = {0x28f99d36, 0x2c388081, 0x217ba658};
constexpr int32_t kSecondSet[4] = {static_cast<int32_t>(0xe446cac7), static_cast<int32_t>(0xe087d770),
                                   static_cast<int32_t>(0xedc4f1a9), 0x1a9f50fd};
constexpr uint32_t kEulerOrder = 0x1020100;
// PlaceSkeletonAt: the target turned with the skeleton.
constexpr int32_t kTurnedTarget = static_cast<int32_t>(0xedb8021a);

// A tree walk's iterators (MakeIterator44's result): the cursor and both ends, each counted.
struct NodeRange {
    nGZSceneGraph::cISceneNodeIterator *mCursor = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mBegin = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() const { return mCursor->IsEqual(mEnd); }
    cICompositionTreeNode *Item() const { return mCursor->Get(); }
};

// A request's placement object (slot 21's, held as its cIGZUnknown): always a composition tree node, the anchor's, the
// parent's or the object's own (cAnimatable's rebind and request paths), whose world transform the original reads
// through it directly. cIGZUnknown is a non-virtual base of the node interfaces, so this is a plain downcast.
cICompositionTreeNode *PlacementNode(cIChoreoRequest *request)
{
    return static_cast<cICompositionTreeNode *>(request->AttachNode());
}

} // namespace

// 0x9d3030: new and the constructor (most-derived), answered as the cIExtension.
cIGZUnknown *__cdecl cChoreoQueue::Create()
{
    cChoreoQueue *const queue = new cChoreoQueue;
    cIExtension *const extension = static_cast<cIChoreoQueue *>(queue);
    return extension;
}

// 0x9d1970: cExtension's part (0xa3b7d0), then the members (the initialisers in the header); the cursor last, at the
// empty map's begin.
cChoreoQueue::cChoreoQueue() { mCursor = mIKTargets.begin(); }

// 0x9d1e60: Stop(true) (the queue's own, direct), then the members in reverse and cExtension's part.
cChoreoQueue::~cChoreoQueue() { cChoreoQueue::Stop(true); }

// ---- the referent face ----

// 0x9d40a0 (ret 8): a null out answers false; kIid the cIChoreoQueue face, counted; anything else cExtension's.
bool cChoreoQueue::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIChoreoQueue::kIid) return cExtension::QueryInterface(iid, out);
    *out = static_cast<cIChoreoQueue *>(this);
    cExtension::AddRef();
    return true;
}

// The table's Read and Write are the shared `ret 4` (0x300a0): a queue reads and writes nothing.
void cChoreoQueue::Read(ifaces::cIGZPersistReader *) {}
void cChoreoQueue::Write(ifaces::cIGZPersistWriter *) {}

// 0x9d5610 (hidden out): {"cChoreoQueue" (a new counted cRZString), the class id, version 1}.
cPersistTypeInfo cChoreoQueue::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cChoreoQueue");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// ---- cIExtension ----

cIExtension *cChoreoQueue::Clone() { return nullptr; }

// 0x9d54f0 (ret 4): kIid, else cExtension's.
bool cChoreoQueue::IsKindOf(uint32_t iid)
{
    if (iid == cIChoreoQueue::kIid) return true;
    return cExtension::IsKindOf(iid);
}

// 0x9d3000.
const char *cChoreoQueue::GetTypeName() { return "choreo_queue"; }

// ---- cIChoreoQueue: stepping ----

// 0x9d5390 (ret 4).
void cChoreoQueue::Stop(bool detach)
{
    if (detach)
        while (AttachedCount()) DetachAt(0);
    DeactivateAll();
    if (detach)
        while (HandlerCount()) RemoveHandlerAt(0);
    ClearQueued(true);
    ClearMorphs();
    ClearIKTargets();
    mSkeleton.Reset();
    mRootRot.Reset();
}

// 0x9d2a00 (ret 0x14). On list 1 (the raw outlets' list) a queue with no raw outlets does nothing. The handlers are
// updated until a pass adds no request (a handler's Update may add one); the done check (when the mask is set) is the
// first request saying it is done.
void cChoreoQueue::Update(int32_t ticks, int32_t list, bool applyOutlets, bool cancelDone, uint32_t)
{
    if (list != 0 && mRaw.empty()) return;
    if (!mRequests.empty()) {
        fx::CountedRef<cIChoreoHandler> *const handlersBegin = mHandlers.data();
        fx::CountedRef<cIChoreoHandler> *const handlersEnd = handlersBegin + mHandlers.size();
        size_t count = mRequests.size();
        size_t before;
        do {
            for (auto *h = handlersBegin; h != handlersEnd; ++h) (*h)->Update(ticks);
            before = count;
            count = mRequests.size();
        } while (before < count);

        bool done = mOutletMask == 0;
        if (!done) {
            for (auto &request : mRequests) {
                done = request->IsDone();
                if (done) break;
            }
        }
        if (list == 0) {
            for (size_t i = 0; i < mRequests.size(); ++i) mRequests[i]->Update(ticks);
            if (mEnabled && done) {
                fx::CountedRef<cIChoreoQueueClient> *const clientsBegin = mClients.data();
                fx::CountedRef<cIChoreoQueueClient> *const clientsEnd = clientsBegin + mClients.size();
                for (auto *c = clientsBegin; c != clientsEnd; ++c) (*c)->Update(ticks);
            }
        }
        if (applyOutlets && mEnabled) {
            void *handler = nullptr;
            const bool hasIK = FindHandler(cIChoreoHandlerIK::kIid, &handler, 0);
            cIChoreoHandlerIK *const ik = static_cast<cIChoreoHandlerIK *>(handler);
            if (hasIK) ik->ResetUnowned();
            if (list == 0) {
                for (auto &outlet : mQueued)
                    if (done || (reinterpret_cast<uintptr_t>(outlet->Binding()) & mOutletMask) == mOutletMask)
                        outlet->Apply(static_cast<uint32_t>(ticks));
            } else {
                for (cIChannelUberOutlet *outlet : mRaw)
                    if (done || (reinterpret_cast<uintptr_t>(outlet->Binding()) & mOutletMask) == mOutletMask)
                        outlet->Apply(static_cast<uint32_t>(ticks));
            }
            if (ik) static_cast<cIGZUnknown *>(ik)->Release();
        }
        if (cancelDone) {
            for (auto &request : mRequests)
                if (request->IsDone()) request->Cancel();
            RemoveCancelled();
        }
    }
    if (mBillboard && list == 0) {
        cICompositionTreeNode *node = nullptr;
        if (QueryAs(GetOwner(), cICompositionTreeNode::kIid, &node))
            nGZSceneGraph::ShowPlayingAnimations(node, kBillboardName);
        if (node) node->Release();
    }
}

// 0x9d5530 (ret 4): every request's, handler's and client's times moved, and the tick unless unset.
void cChoreoQueue::OnTimerWrap(int32_t delta)
{
    for (int32_t i = 0; i < RequestCount(); ++i) RequestAt(i)->ShiftTimes(delta);
    for (int32_t i = 0; i < HandlerCount(); ++i) HandlerAt(i)->ShiftTimes(delta);
    for (auto &client : mClients) client->ShiftTimes(delta);
    if (mTick != kNoTick) mTick += delta;
}

void cChoreoQueue::SetManager(cIAnimManager *manager) { mManager = manager; } // 0x9d4d40

// ---- the attached faces ----

ChoreoFace *cChoreoQueue::AttachedAtConst(int32_t index) { return mAttached[index].Get(); }
ChoreoFace *cChoreoQueue::AttachedAt(int32_t index) { return mAttached[index].Get(); }
void cChoreoQueue::Attach(ChoreoFace *face) { mAttached.push_back(ChoreoFaceRef(face)); } // 0x9d2820
void cChoreoQueue::DetachAt(int32_t index) { mAttached.erase(mAttached.begin() + index); } // 0x9d47c0

// ---- the requests ----

cIChoreoRequest *cChoreoQueue::RequestAtConst(int32_t index) { return mRequests[index].Get(); }
cIChoreoRequest *cChoreoQueue::RequestAt(int32_t index) { return mRequests[index].Get(); }

// 0x9d23f0 (ret 4). With a skeleton and a request object, the request's placement is carried into the node's frame:
// slot 22 gets the request's transform followed by its object's world transform, then the node's inverse world
// transform; slot 23 the node's skeleton-local transform followed by that, then the skeleton's inverse. The first
// request activates the queue on the manager's list 0.
void cChoreoQueue::AddRequest(cIChoreoRequest *request)
{
    if (HasSkeleton() && request->AttachNode()) {
        cITransformNode *node = nullptr;
        if (QueryAs(GetOwner(), cITransformNode::kIid, &node)) {
            RigidTransform3 inverseWorld = FromNodeTransform(node->GetWorldTransform());
            inverseWorld.Invert();
            const RigidTransform3 skeletonLocal = FromNodeTransform(mSkeleton->GetLocalTransform());
            RigidTransform3 inverseSkeleton = skeletonLocal;
            inverseSkeleton.Invert();
            RigidTransform3 placed = *request->AttachTransform();
            const RigidTransform3 objectWorld =
                FromNodeTransform(PlacementNode(request)->GetWorldTransform());
            placed.Compose(&objectWorld)->Compose(&inverseWorld);
            request->SetPlacedTransform(&placed);
            RigidTransform3 local = skeletonLocal;
            local.Compose(&placed)->Compose(&inverseSkeleton);
            request->SetSkeletonLocalTransform(&local);
        }
        if (node) node->Release();
    }
    if (mRequests.empty() && GetManager()) GetManager()->Activate(Face(), 0);
    mRequests.push_back(fx::CountedRef<cIChoreoRequest>(request)); // a counted temporary, released before SetNode
    request->SetNode(Face());
    const int32_t handlers = HandlerCount();
    for (int32_t i = 0; i < handlers; ++i) HandlerAt(i)->Handle(request, true);
}

// 0x9d4220: every request (last first) ended with each handler, unplaced and dropped; the queue off both lists.
void cChoreoQueue::DeactivateAll()
{
    const int32_t handlers = HandlerCount();
    const int32_t requests = RequestCount();
    for (int32_t i = requests - 1; i >= 0; --i) {
        cIChoreoRequest *const request = RequestAt(i);
        for (int32_t h = 0; static_cast<uint32_t>(h) < static_cast<uint32_t>(handlers); ++h)
            HandlerAt(h)->Handle(request, false);
        request->SetNode(nullptr);
        const RigidTransform3 identity = Identity();
        request->SetAttachment(&identity, nullptr);
    }
    mRequests.clear();
    if (requests > 0 && GetManager()) {
        if (GetManager()->IndexOfActive(Face(), 1) != -1) GetManager()->Deactivate(Face(), 1);
        if (GetManager()->IndexOfActive(Face(), 0) != -1) GetManager()->Deactivate(Face(), 0);
    }
}

// 0x9d4990: the cancelled requests (last first) ended with each handler, unplaced and dropped; the queue off list 0
// when none are left.
void cChoreoQueue::RemoveCancelled()
{
    const int32_t handlers = HandlerCount();
    const int32_t requests = RequestCount();
    for (int32_t i = requests - 1; i >= 0; --i) {
        cIChoreoRequest *const request = RequestAt(i);
        if (!request->IsCancelled()) continue;
        for (int32_t h = 0; static_cast<uint32_t>(h) < static_cast<uint32_t>(handlers); ++h)
            HandlerAt(h)->Handle(request, false);
        request->SetNode(nullptr);
        const RigidTransform3 identity = Identity();
        request->SetAttachment(&identity, nullptr);
        mRequests.erase(mRequests.begin() + i);
    }
    if (mRequests.empty() && requests > 0 && GetManager()) GetManager()->Deactivate(Face(), 0);
}

// 0x9d3d30.
void cChoreoQueue::CancelDone()
{
    for (auto &request : mRequests)
        if (request->IsDone()) request->Cancel();
}

// 0x9d3d70: of the done, uncancelled requests, the one with the latest start tick kept (the first of equal ones).
void cChoreoQueue::CancelAllButLatestDone()
{
    cIChoreoRequest *kept = nullptr;
    int32_t keptTick = 0;
    for (auto &counted : mRequests) {
        cIChoreoRequest *const request = counted.Get();
        if (!request->IsDone() || request->IsCancelled()) continue;
        if (!kept) {
            kept = request;
            keptTick = request->StartTick();
        } else if (request->StartTick() > keptTick) {
            kept->Cancel();
            kept = request;
            keptTick = request->StartTick();
        } else {
            request->Cancel();
        }
    }
}

// ---- the handlers ----

cIChoreoHandler *cChoreoQueue::HandlerAtConst(int32_t index) { return mHandlers[index].Get(); }
cIChoreoHandler *cChoreoQueue::HandlerAt(int32_t index) { return mHandlers[index].Get(); }

// 0x9d22d0 (ret 4): after the last handler of a lower or equal kind; told its owner (the face).
void cChoreoQueue::AddHandler(cIChoreoHandler *handler)
{
    const uint32_t kind = handler->Kind();
    int32_t i = HandlerCount();
    while (i > 0 && HandlerAt(i - 1)->Kind() > kind) --i;
    mHandlers.insert(mHandlers.begin() + i, fx::CountedRef<cIChoreoHandler>(handler));
    handler->SetOwner(Face());
}

// 0x9d46c0 (ret 4).
void cChoreoQueue::RemoveHandlerAt(int32_t index)
{
    HandlerAt(index)->SetOwner(nullptr);
    mHandlers.erase(mHandlers.begin() + index);
}

// ---- the clients ----

cIChoreoQueueClient *cChoreoQueue::ClientAtConst(int32_t index) { return mClients[index].Get(); }
cIChoreoQueueClient *cChoreoQueue::ClientAt(int32_t index) { return mClients[index].Get(); }
void cChoreoQueue::AddClient(cIChoreoQueueClient *client) // 0x9d20b0
{
    mClients.push_back(fx::CountedRef<cIChoreoQueueClient>(client));
}
void cChoreoQueue::RemoveClientAt(int32_t index) { mClients.erase(mClients.begin() + index); } // 0x9d44c0

// ---- the outlets ----

cIChannelUberOutlet *cChoreoQueue::QueuedAtConst(int32_t index) { return mQueued[index].Get(); }
cIChannelUberOutlet *cChoreoQueue::QueuedAt(int32_t index) { return mQueued[index].Get(); }

// 0x9d2170 (ret 4): after the last outlet of a lower or equal depth; a flagged one before the outlets of its own depth.
// The outlet is tagged with the face.
void cChoreoQueue::AddQueued(cIChannelUberOutlet *outlet)
{
    const uint32_t depth = outlet->GetNodeDepth();
    int32_t i = QueuedCount();
    while (i > 0 && depth < QueuedAt(i - 1)->GetNodeDepth()) --i;
    if (outlet->Flag() && i > 0)
        while (i > 0 && QueuedAt(i - 1)->GetNodeDepth() == depth) --i;
    mQueued.insert(mQueued.begin() + i, fx::CountedRef<cIChannelUberOutlet>(outlet));
    outlet->SetTag(Face());
}

// 0x9d45a0 (ret 4): off the raw list too, untagged, dropped.
void cChoreoQueue::RemoveQueuedAt(int32_t index)
{
    cIChannelUberOutlet *const outlet = QueuedAt(index);
    EraseRaw(outlet);
    outlet->SetTag(nullptr);
    mQueued.erase(mQueued.begin() + index);
}

// 0x9d4110 (ret 4): the raw list emptied, then every queued outlet removed (first first); with `removeExtensions`,
// each outlet's extension also taken off its owner first.
void cChoreoQueue::ClearQueued(bool removeExtensions)
{
    mRaw.clear();
    while (QueuedCount()) {
        if (removeExtensions && QueuedAt(0)->GetExtension()->GetOwner()) {
            cIChannelUberOutlet *const outlet = QueuedAt(0);
            nGZSceneGraph::cIObjectGraphNode *const owner = QueuedAt(0)->GetExtension()->GetOwner();
            owner->RemoveExtension(outlet->GetExtension());
        }
        RemoveQueuedAt(0);
    }
}

// 0x9d28e0 (ret 4): uncounted, after the last raw outlet of a lower or equal depth; nothing when already there. The
// first activates the queue on the manager's list 1.
void cChoreoQueue::InsertRaw(cIChannelUberOutlet *outlet)
{
    const size_t count = mRaw.size();
    size_t place = 0;
    if (mManager && count == 0) {
        mManager->Activate(Face(), 1);
        outlet->GetNodeDepth(); // the game reads it and drops it
    } else {
        const uint32_t depth = outlet->GetNodeDepth();
        for (size_t i = count; i > 0; --i) {
            cIChannelUberOutlet *const other = mRaw[i - 1];
            if (other == outlet) return;
            if (depth >= other->GetNodeDepth() && place == 0) place = i;
        }
    }
    mRaw.insert(mRaw.begin() + place, outlet);
}

// 0x9d48a0 (ret 4): the last match dropped; the queue off list 1 when none are left.
void cChoreoQueue::EraseRaw(cIChannelUberOutlet *outlet)
{
    size_t i = mRaw.size();
    while (i > 0 && mRaw[i - 1] != outlet) --i;
    if (i == 0) return;
    mRaw.erase(mRaw.begin() + (i - 1));
    if (mManager && mRaw.empty() && mManager->IndexOfActive(Face(), 1) != -1) mManager->Deactivate(Face(), 1);
}

// ---- settings, morphs, transforms ----

void cChoreoQueue::SetSkipFlag(int32_t flag) { mSkipFlag = flag; } // 0x9d4dc0
void cChoreoQueue::SetScale(float value) { mScale = value; }  // 0x9d5350

// 0x9d4de0 (ret 0xc): the named weight set in the morph list (made, as an empty list, on the first weight; a new item
// for a new name). With `applyToIKObjects`, every IK object (CollectIKTargets: a target with both morph data lists) is
// posed from its "IKTargetMorphDelta" lists: each delta whose morph name has a weight here (MorphWeight, through the
// face; it overwrites `weight`) adds its translation scaled by the weight and turns by its rotation's angle scaled by
// the weight. An object with at least one delta read is then given its "IKTargetMorphBase" rotation followed by the
// accumulated turn, and the base translation plus the accumulated translation turned by the base rotation.
void cChoreoQueue::SetMorphWeight(const char *name, float weight, bool applyToIKObjects)
{
    if (!mMorphs.Get()) {
        cIGZCOM *const framework = GZCOM();
        mMorphs.Reset();
        framework->GetClassObject(nGZSceneGraph::cDataListItem::kClassId,
                                                       nGZSceneGraph::cIDataListItem::kIid, mMorphs.Address());
        mMorphs->MakeList();
    }
    const int32_t index = mMorphs->FindByName(name);
    if (index == -1) {
        fx::CountedRef<nGZSceneGraph::cIDataListItem> item;
        cIGZCOM *const framework = GZCOM();
        item.Reset();
        framework->GetClassObject(nGZSceneGraph::cDataListItem::kClassId,
                                                       nGZSceneGraph::cIDataListItem::kIid, item.Address());
        item->SetName(name);
        item->SetFloat32(weight);
        mMorphs->AddItem(item.Get());
    } else {
        mMorphs->GetItem(index)->SetFloat32(weight);
    }
    if (!applyToIKObjects) return;

    nTSSG::SGLocalString morphName;
    fx::CountedRef<cITransformNode> *const end = mIKObjects.data() + mIKObjects.size();
    for (fx::CountedRef<cITransformNode> *object = mIKObjects.data(); object != end; ++object) {
        float translation[3] = {0, 0, 0};
        float rotation[4] = {0, 0, 0, 1.0f};
        bool posed = false;
        for (nGZSceneGraph::cIDataListExtension *delta = nGZSceneGraph::FindDataList(object->Get(), kMorphDelta, nullptr);
             delta; delta = nGZSceneGraph::FindDataList(object->Get(), kMorphDelta, delta)) {
            if (!delta->GetString("IKTargetMorphName", morphName.value.AsInterface()) ||
                !MorphWeight(morphName.Text(), &weight))
                continue;
            float move[3] = {0, 0, 0};
            if (delta->GetVector3(kMorphTranslation, move)) {
                posed = true;
                for (int i = 0; i < 3; ++i) translation[i] = move[i] * weight + translation[i];
            }
            float turn[4] = {0, 0, 0, 1.0f};
            if (delta->GetQuaternion(kMorphRotation, turn)) {
                posed = true;
                // The turn's angle (as the half angle of its w, taken to (-pi, pi]), scaled by the weight.
                float angle = 0.0f;
                if (turn[3] > -1.0f && 1.0f > turn[3]) {
                    angle = static_cast<float>(std::acos(static_cast<double>(turn[3])));
                    if (angle > kPi) angle -= kTwoPi;
                }
                const float sine = static_cast<float>(std::sin(static_cast<double>(angle)));
                angle *= weight;
                const float cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
                float scale = static_cast<float>(std::sin(static_cast<double>(angle)));
                if (sine != 0.0f) scale /= sine;
                const float scaled[4] = {turn[0] * scale, turn[1] * scale, turn[2] * scale, cosine};
                float product[4];
                nGZSceneGraph::QuatMultiply(product, rotation, scaled);
                std::memcpy(rotation, product, sizeof(rotation));
            }
        }
        if (!posed) continue;
        nGZSceneGraph::cIDataListExtension *const base = nGZSceneGraph::FindDataList(object->Get(), kMorphBase, nullptr);
        if (!base) continue;
        math::Quaternion baseRotation{0, 0, 0, 1.0f};
        if (base->GetQuaternion(kMorphRotation, &baseRotation.x)) {
            math::Quaternion posedRotation{rotation[0], rotation[1], rotation[2], rotation[3]};
            posedRotation.PreMultiplyNormalised(&baseRotation);
            (*object)->SetRotation(&posedRotation.x);
        }
        float baseTranslation[3] = {0, 0, 0};
        if (base->GetVector3(kMorphTranslation, baseTranslation)) {
            float turned[3] = {translation[0], translation[1], translation[2]};
            simgeom::RotateByQuaternion(turned, &baseRotation.x);
            const float placed[3] = {baseTranslation[0] + turned[0], baseTranslation[1] + turned[1],
                                     baseTranslation[2] + turned[2]};
            (*object)->SetTranslation(placed);
        }
    }
}

// 0x9d4bd0 (ret 4): the named weight removed; the list dropped when it is empty.
void cChoreoQueue::RemoveMorph(const char *name)
{
    if (mMorphs.Get()) {
        const int32_t index = mMorphs->FindByName(name);
        if (index != -1) mMorphs->RemoveAt(index);
    }
    if (MorphCount() == 0) mMorphs.Reset();
}

// 0x9d4460: every weight removed (last first), the list dropped.
void cChoreoQueue::ClearMorphs()
{
    if (!mMorphs.Get()) return;
    for (int32_t i = static_cast<int32_t>(mMorphs->GetCount()) - 1; i >= 0; --i) mMorphs->RemoveAt(i);
    mMorphs.Reset();
}

// 0x9d3b00: the skeleton (the node of IK target 0xe6e97a71) and its "root_rot" (none: no skeleton), and the node's
// transforms, read again from the owner's transform node.
void cChoreoQueue::RefreshNodes()
{
    if (!GetOwner()) return;
    cITransformNode *node = nullptr;
    if (QueryAs(GetOwner(), cITransformNode::kIid, &node)) {
        mSkeleton.Assign(IKTargetNode(kSkeletonTarget));
        if (mSkeleton.Get()) {
            mRootRot.Assign(nGZSceneGraph::FindNodeByName("root_rot", mSkeleton.Get(), mSkipFlag));
            if (!mRootRot.Get()) mSkeleton.Reset();
        }
        mLocal = FromNodeTransform(node->GetLocalTransform());
        mWorld = FromNodeTransform(node->GetWorldTransform());
    }
    if (node) node->Release();
}

// 0x9d3a90 (ret 8).
void cChoreoQueue::SetTransforms(const RigidTransform3 *local, const RigidTransform3 *world)
{
    RefreshNodes();
    mLocal = *local;
    mWorld = *world;
}

// 0x9d56c0 (ret 4): with a skeleton, the skeleton placed so that it stands at `world` while the node stays where it
// is: every request with an object placed again in the node's frame (as AddRequest places it), the skeleton moved by
// `world` followed by the node's inverse world transform, IK target 0xedb8021a's node and "root_rot" turned with it;
// then the node's transforms and the manager's timer's ticks recorded.
void cChoreoQueue::PlaceSkeletonAt(const RigidTransform3 *world)
{
    if (!GetOwner()) return;
    cITransformNode *node = nullptr;
    if (QueryAs(GetOwner(), cITransformNode::kIid, &node) && HasSkeleton()) {
        const RigidTransform3 nodeWorld = FromNodeTransform(node->GetWorldTransform());
        RigidTransform3 inverseWorld = nodeWorld;
        inverseWorld.Invert();
        const RigidTransform3 skeletonLocal = FromNodeTransform(mSkeleton->GetLocalTransform());
        RigidTransform3 inverseSkeleton = skeletonLocal;
        inverseSkeleton.Invert();
        const uint32_t requests = static_cast<uint32_t>(RequestCount());
        for (uint32_t i = 0; i < requests; ++i) {
            cIChoreoRequest *const request = RequestAt(static_cast<int32_t>(i));
            // The animation's name, read and dropped (a removed trace's leftover).
            if (request->Animation())
                static_cast<nGZSceneGraph::cISGResource *>(static_cast<cIAnimResource *>(request->Animation()))->GetName();
            if (!request->AttachNode()) continue;
            RigidTransform3 placed = *request->AttachTransform();
            const RigidTransform3 objectWorld =
                FromNodeTransform(PlacementNode(request)->GetWorldTransform());
            placed.Compose(&objectWorld)->Compose(&inverseWorld);
            request->SetPlacedTransform(&placed);
            RigidTransform3 local = skeletonLocal;
            local.Compose(&placed)->Compose(&inverseSkeleton);
            request->SetSkeletonLocalTransform(&local);
        }
        RigidTransform3 move = *world;
        move.Compose(&inverseWorld);
        RigidTransform3 skeleton = skeletonLocal;
        skeleton.Compose(&move);
        static_cast<cITransformNode *>(mSkeleton.Get())->SetTranslation(&skeleton.translation.x);
        if (cICompositionTreeNode *const target = IKTargetNode(kTurnedTarget)) {
            math::Quaternion turned = RotationOf(target->GetLocalTransform());
            const math::Quaternion moveRotation = QuaternionOf(move.rotation);
            turned.PreMultiplyNormalised(&moveRotation);
            static_cast<cITransformNode *>(target)->SetRotation(&turned.x);
        }
        RigidTransform3 skeletonMove = skeletonLocal;
        skeletonMove.Compose(&move)->Compose(&inverseSkeleton);
        math::Quaternion rootRotation = RotationOf(mRootRot->GetLocalTransform());
        const math::Quaternion skeletonRotation = QuaternionOf(skeletonMove.rotation);
        rootRotation.PreMultiplyNormalised(&skeletonRotation);
        mRootRot->SetRotation(&rootRotation.x);
        mLocal = FromNodeTransform(node->GetLocalTransform());
        mWorld = nodeWorld;
        mTick = mManager->Timer()->GetTicks();
    }
    if (node) node->Release();
}

// 0x9d4c50 (ret 4): the owner's "AnimBillboard" text output made (3 units up, 256 x 64, red, size 11) or removed.
void cChoreoQueue::SetBillboard(uint8_t on)
{
    mBillboard = on;
    cICompositionTreeNode *node = nullptr;
    if (QueryAs(GetOwner(), cICompositionTreeNode::kIid, &node)) {
        if (mBillboard == 1) {
            const float translation[3] = {0.0f, 0.0f, 3.0f};
            const float colour[4] = {1.0f, 0.0f, 0.0f, 0.0f};
            nGZSceneGraph::MakeBillboardTextOutput(node, translation, kBillboardName, 0x100, 0x40, colour, 0xb);
        } else {
            nGZSceneGraph::RemoveBillboardTextOutput(node, kBillboardName);
        }
    }
    if (node) node->Release();
}

void cChoreoQueue::SetEnabled(uint8_t on) { mEnabled = on; } // 0x9d5370

// 0x9d3260 (ret 4): the owner's tree walked (the owner itself only with `includeOwner`): every transform node with a
// tag is the IK target of its tag's CRC (with its bone data extension, word 0; an existing target's node and bone data
// replaced), and one with both morph data lists is also an IK object (appended, so a second call adds it again). Then
// the head transform is target 0x42cd1793's local transform (identity without it) and the vectors are the Euler angles
// of either the 0x28f99d36 set (D0 set to 0x2fa18737) or the 0xe446cac7 set, D4 counting the targets found.
void cChoreoQueue::CollectIKTargets(bool includeOwner)
{
    if (GetOwner()) {
        cICompositionTreeNode *owner = nullptr;
        if (QueryAs(GetOwner(), cICompositionTreeNode::kIid, &owner)) {
            fx::CountedRef<cITransformNode> node;
            NodeRange range;
            owner->MakeIterator44(&range, 0, nullptr);
            while (!range.AtEnd()) {
                if (static_cast<void *>(range.mCursor->Get()) != static_cast<void *>(owner) || includeOwner) {
                    cICompositionTreeNode *const item = range.Item();
                    node.Reset();
                    if (QueryAs(item, cITransformNode::kIid, node.Address())) {
                        fx::CountedRef<cIBoneDataExtension> bone;
                        void *boneData = nullptr;
                        range.Item()->FindExtension(cIBoneDataExtension::kIid, &boneData, nullptr);
                        *bone.Address() = static_cast<cIBoneDataExtension *>(boneData); // counted
                        if (const char *const tag = nGZSceneGraph::GetNodeTag(node.Get())) {
                            const int32_t id = static_cast<int32_t>(nGZSceneGraph::NameCrc(tag));
                            const IKTargetMap::iterator found = mIKTargets.find(id);
                            if (found == mIKTargets.end()) {
                                const IKTarget target{node, bone, 0};
                                const IKTargetMap::value_type entry(id, target);
                                mIKTargets.insert(entry);
                            } else {
                                found->second.node = node;
                                found->second.boneData = bone;
                                found->second.word = 0;
                            }
                            if (nGZSceneGraph::FindDataList(node.Get(), kMorphBase, nullptr) &&
                                nGZSceneGraph::FindDataList(node.Get(), kMorphDelta, nullptr))
                                mIKObjects.push_back(node);
                        }
                    }
                }
                range.mCursor->Next();
            }
        }
        if (owner) owner->Release();
    }
    mHeadLocalTransform = Identity();
    for (float(&vector)[3] : mVectors) std::fill(std::begin(vector), std::end(vector), 0.0f);
    if (cICompositionTreeNode *const origin = IKTargetNode(kOriginTarget))
        mHeadLocalTransform = FromNodeTransform(origin->GetLocalTransform());
    mIKVectorCount = 0;
    // Each target's local rotation as Euler angles into its vector, counted.
    const auto read = [this](cICompositionTreeNode *target, float *vector) {
        if (!target) return;
        const nGZSceneGraph::cRigidTransform local = target->GetLocalTransform();
        float euler[4];
        nGZSceneGraph::QuatToEuler(euler, local.mValues + 3, kEulerOrder);
        std::copy_n(euler, 3, vector);
        ++mIKVectorCount;
    };
    if (cICompositionTreeNode *const first = IKTargetNode(kFirstSet[0])) {
        mLookAtClassId = kLookAtDogClass;
        read(first, mVectors[0]);
        read(IKTargetNode(kFirstSet[1]), mVectors[1]);
        read(IKTargetNode(kFirstSet[2]), mVectors[2]);
    } else {
        for (int i = 0; i < 4; ++i) read(IKTargetNode(kSecondSet[i]), mVectors[i]);
    }
}

// 0x9d2f30: the targets and their objects dropped, the cursor at the (empty) start.
void cChoreoQueue::ClearIKTargets()
{
    mIKTargets.clear();
    mIKObjects.clear();
    mCursor = mIKTargets.begin();
}

// ---- the IK targets ----

void cChoreoQueue::SetIKTargetWord(int32_t id, uint32_t word) // 0x9d4d60
{
    const auto found = mIKTargets.find(id);
    if (found != mIKTargets.end()) found->second.word = word;
}

void cChoreoQueue::SetOutletMask(uint32_t mask) { mOutletMask = mask; }
uint32_t cChoreoQueue::OutletMask() { return mOutletMask; }

// 0x9d2d40 (ret 4): the cursor at the start; its target, or null (and null bone data) at the end.
cICompositionTreeNode *cChoreoQueue::FirstIKTarget(cIBoneDataExtension **outBoneData)
{
    mCursor = mIKTargets.begin();
    if (mCursor == mIKTargets.end()) {
        *outBoneData = nullptr;
        return nullptr;
    }
    *outBoneData = mCursor->second.boneData.Get();
    return mCursor->second.node.Get();
}

// 0x9d3ec0 (ret 4): the cursor moved on (unless at the end); the same answer.
cICompositionTreeNode *cChoreoQueue::NextIKTarget(cIBoneDataExtension **outBoneData)
{
    if (mCursor != mIKTargets.end()) ++mCursor;
    if (mCursor == mIKTargets.end()) {
        *outBoneData = nullptr;
        return nullptr;
    }
    *outBoneData = mCursor->second.boneData.Get();
    return mCursor->second.node.Get();
}

// 0x9d2e40 (ret 0xc): a miss nulls the bone data and leaves the word.
cICompositionTreeNode *cChoreoQueue::IKTargetFull(int32_t id, cIBoneDataExtension **outBoneData,
                                                   uint32_t *outWord)
{
    const auto found = mIKTargets.find(id);
    if (found == mIKTargets.end()) {
        *outBoneData = nullptr;
        return nullptr;
    }
    *outBoneData = found->second.boneData.Get();
    *outWord = found->second.word;
    return found->second.node.Get();
}
cICompositionTreeNode *cChoreoQueue::IKTargetFullConst(int32_t id, cIBoneDataExtension **outBoneData,
                                                        uint32_t *outWord)
{
    return cChoreoQueue::IKTargetFull(id, outBoneData, outWord);
}

// 0x9d2de0 (ret 8).
cICompositionTreeNode *cChoreoQueue::IKTargetPair(int32_t id, cIBoneDataExtension **outBoneData)
{
    const auto found = mIKTargets.find(id);
    if (found == mIKTargets.end()) {
        *outBoneData = nullptr;
        return nullptr;
    }
    *outBoneData = found->second.boneData.Get();
    return found->second.node.Get();
}
cICompositionTreeNode *cChoreoQueue::IKTargetPairConst(int32_t id, cIBoneDataExtension **outBoneData)
{
    return cChoreoQueue::IKTargetPair(id, outBoneData);
}

// 0x9d2d90 (ret 4).
cICompositionTreeNode *cChoreoQueue::IKTargetNode(int32_t id)
{
    const auto found = mIKTargets.find(id);
    return found == mIKTargets.end() ? nullptr : found->second.node.Get();
}
cICompositionTreeNode *cChoreoQueue::IKTargetNodeConst(int32_t id) { return cChoreoQueue::IKTargetNode(id); }

cIGZUnknown *cChoreoQueue::IKObjectAt(int32_t index) { return mIKObjects[index].Get(); }

// ---- getters ----

cIAnimManager *cChoreoQueue::GetManager() { return mManager; }

namespace {
template <typename List, typename T> int32_t IndexIn(const List &list, int32_t count, const T *item)
{
    for (uint32_t i = 0; i < static_cast<uint32_t>(count); ++i)
        if (list[i].Get() == item) return static_cast<int32_t>(i);
    return -1;
}
} // namespace

int32_t cChoreoQueue::IndexOfAttached(ChoreoFace *face) // 0x9d3220
{
    return IndexIn(mAttached, static_cast<int32_t>(mAttached.size()), face);
}
int32_t cChoreoQueue::AttachedCount() { return static_cast<int32_t>(mAttached.size()); }
// 0x9d31d0: over RequestCount (the queue's own slot) entries.
int32_t cChoreoQueue::IndexOfRequest(cIChoreoRequest *request) { return IndexIn(mRequests, RequestCount(), request); }
int32_t cChoreoQueue::RequestCount() { return static_cast<int32_t>(mRequests.size()); }

// 0x9d4010 (ret 0xc): the first handler from `start` whose cIGZUnknown answers `iid`.
bool cChoreoQueue::FindHandler(uint32_t iid, void **out, int32_t start)
{
    for (int32_t i = start; i < HandlerCount(); ++i)
        if (static_cast<cIGZUnknown *>(HandlerAt(i))->QueryInterface(iid, out)) return true;
    return false;
}

int32_t cChoreoQueue::IndexOfHandler(cIChoreoHandler *handler) // 0x9d3190
{
    return IndexIn(mHandlers, static_cast<int32_t>(mHandlers.size()), handler);
}
int32_t cChoreoQueue::HandlerCount() { return static_cast<int32_t>(mHandlers.size()); }
int32_t cChoreoQueue::IndexOfClient(cIChoreoQueueClient *client) // 0x9d3110
{
    return IndexIn(mClients, static_cast<int32_t>(mClients.size()), client);
}
int32_t cChoreoQueue::ClientCount() { return static_cast<int32_t>(mClients.size()); }
int32_t cChoreoQueue::IndexOfQueued(cIChannelUberOutlet *outlet) // 0x9d3150
{
    return IndexIn(mQueued, static_cast<int32_t>(mQueued.size()), outlet);
}
int32_t cChoreoQueue::QueuedCount() { return static_cast<int32_t>(mQueued.size()); }
int32_t cChoreoQueue::SkipFlag() { return mSkipFlag; }
float cChoreoQueue::Scale() { return mScale; }

// 0x9d3e30 (ret 8): the named weight, false when there is none (out untouched).
bool cChoreoQueue::MorphWeight(const char *name, float *out)
{
    if (!mMorphs.Get()) return false;
    const int32_t index = mMorphs->FindByName(name);
    if (index == -1) return false;
    *out = mMorphs->GetItem(index)->GetFloat32();
    return true;
}

uint32_t cChoreoQueue::MorphCount() { return mMorphs.Get() ? mMorphs->GetCount() : 0; } // 0x9d3fe0
int32_t cChoreoQueue::IKObjectCount() { return static_cast<int32_t>(mIKObjects.size()); }
RigidTransform3 *cChoreoQueue::LocalTransform() { return &mLocal; }
RigidTransform3 *cChoreoQueue::WorldTransform() { return &mWorld; }
bool cChoreoQueue::HasSkeleton() { return mSkeleton.Get() != nullptr; }
cICompositionTreeNode *cChoreoQueue::Skeleton() { return mSkeleton.Get(); }
cITransformNode *cChoreoQueue::RootRot() { return mRootRot.Get(); }
RigidTransform3 *cChoreoQueue::HeadLocalTransform() { return &mHeadLocalTransform; }
uint32_t cChoreoQueue::LookAtClassId() { return mLookAtClassId; }
uint32_t cChoreoQueue::IKVectorCount() { return mIKVectorCount; }
float *cChoreoQueue::VectorAt(int32_t index) { return mVectors[index]; }
uint8_t cChoreoQueue::Billboard() { return mBillboard; }
uint8_t cChoreoQueue::Enabled() { return mEnabled; }
uint32_t cChoreoQueue::IKTargetCount() { return static_cast<uint32_t>(mIKTargets.size()); }
bool cChoreoQueue::HasNoIKTargets() { return mIKTargets.empty(); }
int32_t cChoreoQueue::Tick() { return mTick; }

// ---- the adapters ----

namespace {
// The referent face (cExtension's cIGZPersistSerializableReferent, +0xc) is a non-virtual base, so the compiler finds
// the object from it. The test compares the face's place with the image's ("referent").
cChoreoQueue *FromReferent(void *referent)
{
    auto *const face = static_cast<cIGZPersistSerializableReferent *>(referent);
    return static_cast<cChoreoQueue *>(static_cast<cExtension *>(face));
}

// The hook-adapter ABI for the two virtual bases. The image's vtordisp thunks deliver `this` as the virtual base's face
// at its place in a complete cChoreoQueue (the thunk's vtordisp adjustment corrects for a derived class's layout), and
// C++ has no cast from a virtual base back to the derived class, so the adapters step back by the face's fixed place.
// Stepping back by bytes out of a virtual-base subobject is defined by MSVC's layout, not by standard C++ (std::launder
// only marks the result as the object there): the virtual bases after the members, each behind its vtordisp word
// (cIExtension at 0x144 behind 0x140, cIChoreoQueue at 0x14c behind 0x148). Only these adapters rely on it; our own
// code reaches the object through ordinary virtual calls. The static_asserts below only tie the literals to each other
// and to the size; the places themselves are checked at run time by the test, which compares both faces' places with
// the image's ("query queue face", the class's extension offset) and calls these adapters as the hook bodies.
constexpr int32_t kExtensionFace = 0x144;
static_assert(cChoreoQueue::kFace == 0x14c && cChoreoQueue::kFace == int32_t(cChoreoQueue::kSize) - 8,
              "cIChoreoQueue: the last virtual base, behind its vtordisp");
static_assert(kExtensionFace == cChoreoQueue::kFace - 8, "cIExtension: the first virtual base, behind its vtordisp");

template <int32_t Place> cChoreoQueue *FromVirtualBaseFace(void *face)
{
    return std::launder(reinterpret_cast<cChoreoQueue *>(static_cast<std::byte *>(face) - Place));
}
cChoreoQueue *FromFace(void *face) { return FromVirtualBaseFace<cChoreoQueue::kFace>(face); }
cChoreoQueue *FromExtension(void *extension) { return FromVirtualBaseFace<kExtensionFace>(extension); }
} // namespace

using A = cChoreoQueueAdapters;

void __fastcall A::Destruct(cChoreoQueue *self, void *) { [[msvc::forceinline_calls]] self->cChoreoQueue::~cChoreoQueue(); }
cChoreoQueue *__fastcall A::DeletingDestructor(cChoreoQueue *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoQueue::~cChoreoQueue();
    if (flags & 1) ::operator delete(self, cChoreoQueue::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *referent, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromReferent(referent)->cChoreoQueue::QueryInterface(iid, out);
}
cPersistTypeInfo *__fastcall A::GetTypeInfo(void *referent, void *, cPersistTypeInfo *out)
{
    [[msvc::forceinline_calls]] *out = FromReferent(referent)->cChoreoQueue::GetTypeInfo();
    return out;
}
bool __fastcall A::IsKindOf(void *extension, void *, uint32_t iid)
{
    [[msvc::forceinline_calls]] return FromExtension(extension)->cChoreoQueue::IsKindOf(iid);
}
const char *__fastcall A::GetTypeName(void *extension, void *)
{
    [[msvc::forceinline_calls]] return FromExtension(extension)->cChoreoQueue::GetTypeName();
}
uint32_t __fastcall A::ClassId(void *, void *) { return cChoreoQueue::kClassId; }

#define CQ_ADAPT(Ret, Name, Params, Args)                                                                              \
    Ret __fastcall A::Name(void *face, void * CQ_UNPAREN Params)                                                       \
    {                                                                                                                  \
        [[msvc::forceinline_calls]] return FromFace(face)->cChoreoQueue::Name Args;                                    \
    }
#define CQ_UNPAREN(...) __VA_ARGS__

CQ_ADAPT(void, Stop, (, bool detach), (detach))
CQ_ADAPT(void, Update, (, int32_t ticks, int32_t list, bool applyOutlets, bool cancelDone, uint32_t arg3),
         (ticks, list, applyOutlets, cancelDone, arg3))
CQ_ADAPT(void, OnTimerWrap, (, int32_t delta), (delta))
CQ_ADAPT(void, SetManager, (, cIAnimManager *manager), (manager))
CQ_ADAPT(ChoreoFace *, AttachedAt, (, int32_t index), (index))
CQ_ADAPT(void, Attach, (, ChoreoFace *attached), (attached))
CQ_ADAPT(void, DetachAt, (, int32_t index), (index))
CQ_ADAPT(cIChoreoRequest *, RequestAt, (, int32_t index), (index))
CQ_ADAPT(void, AddRequest, (, cIChoreoRequest *request), (request))
CQ_ADAPT(void, DeactivateAll, (), ())
CQ_ADAPT(void, RemoveCancelled, (), ())
CQ_ADAPT(void, CancelDone, (), ())
CQ_ADAPT(void, CancelAllButLatestDone, (), ())
CQ_ADAPT(cIChoreoHandler *, HandlerAt, (, int32_t index), (index))
CQ_ADAPT(void, AddHandler, (, cIChoreoHandler *handler), (handler))
CQ_ADAPT(void, RemoveHandlerAt, (, int32_t index), (index))
CQ_ADAPT(cIChoreoQueueClient *, ClientAt, (, int32_t index), (index))
CQ_ADAPT(void, AddClient, (, cIChoreoQueueClient *client), (client))
CQ_ADAPT(void, RemoveClientAt, (, int32_t index), (index))
CQ_ADAPT(cIChannelUberOutlet *, QueuedAt, (, int32_t index), (index))
CQ_ADAPT(void, AddQueued, (, cIChannelUberOutlet *outlet), (outlet))
CQ_ADAPT(void, RemoveQueuedAt, (, int32_t index), (index))
CQ_ADAPT(void, ClearQueued, (, bool removeExtensions), (removeExtensions))
CQ_ADAPT(void, InsertRaw, (, cIChannelUberOutlet *outlet), (outlet))
CQ_ADAPT(void, EraseRaw, (, cIChannelUberOutlet *outlet), (outlet))
CQ_ADAPT(void, SetSkipFlag, (, int32_t flag), (flag))
CQ_ADAPT(void, SetScale, (, float value), (value))
CQ_ADAPT(void, SetMorphWeight, (, const char *name, float weight, bool applyToIKObjects),
         (name, weight, applyToIKObjects))
CQ_ADAPT(void, RemoveMorph, (, const char *name), (name))
CQ_ADAPT(void, ClearMorphs, (), ())
CQ_ADAPT(void, RefreshNodes, (), ())
CQ_ADAPT(void, SetTransforms, (, const RigidTransform3 *local, const RigidTransform3 *world), (local, world))
CQ_ADAPT(void, PlaceSkeletonAt, (, const RigidTransform3 *world), (world))
CQ_ADAPT(void, SetBillboard, (, uint8_t on), (on))
CQ_ADAPT(void, SetEnabled, (, uint8_t on), (on))
CQ_ADAPT(void, CollectIKTargets, (, bool includeOwner), (includeOwner))
CQ_ADAPT(void, ClearIKTargets, (), ())
CQ_ADAPT(void, SetIKTargetWord, (, int32_t id, uint32_t word), (id, word))
CQ_ADAPT(cICompositionTreeNode *, FirstIKTarget, (, cIBoneDataExtension **outBoneData), (outBoneData))
CQ_ADAPT(cICompositionTreeNode *, NextIKTarget, (, cIBoneDataExtension **outBoneData), (outBoneData))
CQ_ADAPT(cICompositionTreeNode *, IKTargetFull, (, int32_t id, cIBoneDataExtension **outBoneData, uint32_t *outWord),
         (id, outBoneData, outWord))
CQ_ADAPT(cICompositionTreeNode *, IKTargetPair, (, int32_t id, cIBoneDataExtension **outBoneData), (id, outBoneData))
CQ_ADAPT(cICompositionTreeNode *, IKTargetNode, (, int32_t id), (id))
CQ_ADAPT(cIAnimManager *, GetManager, (), ())
CQ_ADAPT(int32_t, IndexOfAttached, (, ChoreoFace *attached), (attached))
CQ_ADAPT(int32_t, AttachedCount, (), ())
CQ_ADAPT(int32_t, IndexOfRequest, (, cIChoreoRequest *request), (request))
CQ_ADAPT(int32_t, RequestCount, (), ())
CQ_ADAPT(bool, FindHandler, (, uint32_t iid, void **out, int32_t start), (iid, out, start))
CQ_ADAPT(int32_t, IndexOfHandler, (, cIChoreoHandler *handler), (handler))
CQ_ADAPT(int32_t, HandlerCount, (), ())
CQ_ADAPT(int32_t, IndexOfClient, (, cIChoreoQueueClient *client), (client))
CQ_ADAPT(int32_t, ClientCount, (), ())
CQ_ADAPT(int32_t, IndexOfQueued, (, cIChannelUberOutlet *outlet), (outlet))
CQ_ADAPT(int32_t, QueuedCount, (), ())
CQ_ADAPT(int32_t, SkipFlag, (), ())
CQ_ADAPT(bool, MorphWeight, (, const char *name, float *out), (name, out))
CQ_ADAPT(uint32_t, MorphCount, (), ())
CQ_ADAPT(RigidTransform3 *, LocalTransform, (), ())
CQ_ADAPT(RigidTransform3 *, WorldTransform, (), ())
CQ_ADAPT(bool, HasSkeleton, (), ())
CQ_ADAPT(RigidTransform3 *, HeadLocalTransform, (), ())
CQ_ADAPT(float *, VectorAt, (, int32_t index), (index))
CQ_ADAPT(uint8_t, Billboard, (), ())
CQ_ADAPT(uint8_t, Enabled, (), ())
CQ_ADAPT(bool, HasNoIKTargets, (), ())

#undef CQ_ADAPT
#undef CQ_UNPAREN

} // namespace nGZSceneDBAnim
