// nTSSG::cPerson's skeleton (lane 261223zzf): the choreography queue set up for it, the poses it stands in, the morphs
// of the body's shape, and the physics of its loose parts. See sg/cPerson.h.
#include "sg/cPerson.h"

#include "game/vtable.h"
#include "rz/cRZString.h"
#include "sg/DetailObject.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandler.h"
#include "sg/cChoreoHandlerLoco.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cICustomChoreoQueue.h"
#include "sg/cIDisplayList.h"
#include "sg/cPersonInternals.h"
#include "sg/cShapeRefNode.h"
#include "ui/cTSWinSimView.h" // ApplyOutfitMorphs

namespace nTSSG {

using namespace person;
using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;

namespace {

constexpr int32_t kRootBone = static_cast<int32_t>(0xe6e97a71); // "root_trans"
constexpr uint32_t kRenderableIid = 0x1c585e30;                 // cIRenderableNode

constexpr int32_t kNoPick = 2;           // MakeRequest's flag: the pose is played as it is
constexpr uint32_t kNoEvent = 0x80000000;
constexpr int32_t kOnceMode = 1;
constexpr uint32_t kUnusedUpdateArg = 2; // Update's last argument, which cChoreoQueue::Update does not read

// How the physics runs (the request's end mode, cChoreoRequest::IsDone).
constexpr uint32_t kRunOn = 1;      // never done by itself
constexpr uint32_t kSettleOnce = 3; // done when it has played

// The animation of `behaviors` started on the skeleton `queue` animates, from now on.
void AttachDynamics(cRZAutoRefCount<nGZSceneDBAnim::cIChoreoRequestAnim> &running, cIChoreoQueue *queue,
                    cIAnimResource *behaviors, uint32_t endMode)
{
    nGZSceneGraph::AttachAnimation(running.AsPPVoid(), queue, /*scene*/ nullptr, /*placement*/ nullptr, behaviors,
                                   /*now*/ 0, /*start*/ 0, /*from*/ 0.0f, /*to*/ 1.0f, endMode, /*rank*/ 2,
                                   /*weight*/ 1.0f, /*blend*/ nullptr, /*mirrored*/ 0, /*loops*/ 1, /*rate*/ 1.0f,
                                   /*angle*/ 0.0f, nullptr, nullptr, /*events*/ nullptr, /*a20*/ 0, /*a21*/ 1);
}

cIChoreoQueue *QueueOf(cIObject *node) { return static_cast<cIChoreoQueue *>(nGZSceneGraph::AnimatedFaceOf(node)); }

} // namespace

int32_t person::QueueTicks(cIChoreoQueue *queue) { return queue->GetManager()->Timer()->GetTicks(); }

// 0x28cd90
void cPerson::EnableRootIKTarget(cIChoreoQueue *queue)
{
    if (queue) queue->SetIKTargetWord(kRootBone, 1);
}

// 0x28ace0
void cPerson::SetUpSkeleton(uint8_t /*wasUnloaded*/, float stretch)
{
    const cRZAutoRefCount<cIChoreoQueue> queue(QueueOf(Node()));
    queue->SetScale(1.0f);
    queue->CollectIKTargets(false);
    EnableRootIKTarget(queue.Get());

    cRZAutoRefCount<cIChoreoHandlerLoco> walking;
    if (queue->FindHandler(cIChoreoHandlerLoco::kIid, walking.AsPPVoid(), 0)) {
        while (walking->EntryCount() != 0) walking->RemoveEntryAt(0);
        walking->SetLocoSet(nullptr);
    }
    if (WalkStylesToLoad()) { // once: every category's styles
        LoadWalkStyles(1);
        WalkStylesToLoad() = false;
    }
    LoadWalkStyles(0);
    nGZSceneGraph::ScaleSkeleton(queue.Get(), stretch, 1);
    queue->RefreshNodes();
    PlayIdlePose();
}

// ---- poses ----
cIChoreoRequest *cPerson::MakePoseRequest(cIChoreoQueue *queue, const char *name, bool report)
{
    int32_t flag = kNoPick;
    nGZSceneDBAnim::ChoreoFace *const made = static_cast<cIAnimatable *>(this)->MakeRequest(
        /*kind*/ 0, queue, /*sim*/ nullptr, /*owner*/ nullptr, /*target*/ nullptr, name, /*resource*/ nullptr,
        /*unusedWord*/ 0, /*offset*/ 0, kOnceMode, /*channel*/ 0, /*fade*/ 1.0f, /*side*/ 0, /*blendFlag*/ 1,
        /*speed*/ 1.0f, &flag, /*facing*/ 0.0f, /*unusedTag*/ 0, kNoEvent, /*fadeIn*/ 0, /*fadeOut*/ 0,
        /*trackFlag*/ 0, /*blendModeOut*/ nullptr, /*typeOut*/ nullptr, report, /*strict*/ 0);
    if (!made) return nullptr;
    return static_cast<cIChoreoRequest *>(made->Base(2));
}

void cPerson::StrikePose(cIChoreoQueue *queue, int32_t ticks, cIChoreoRequest *pose)
{
    queue->Update(ticks, 0, true, false, kUnusedUpdateArg);
    CancelAttachedRequest(As<ifaces::cIChoreoRequest>(pose));
}

// 0x28c300: the pose of the person's animation prefix ("a-", "c-", "p-", a pet's), and when there is none, of its age's
// own. A toddler sits.
void cPerson::PlayIdlePose()
{
    SGLocalString prefix, gender, age;
    AnimNameParts(&prefix.value, &gender.value, &age.value);

    // ORIGINAL-BUG: 0x28c300: a person without the custom choreography queue faults here; every loaded one has it.
    cRZAutoRefCount<cICustomChoreoQueue> queue;
    Node()->FindExtension(cICustomChoreoQueue::kIid, queue.AsPPVoid(), nullptr);
    const int32_t ticks = QueueTicks(queue.Get());

    const auto strike = [&](const SGLocalString &start, bool report) {
        SGLocalString name(start.Text());
        name.value.mString += prefix.Text()[0] == 'p' ? "sitpose-slotrigged" : "pose-neutral-stand";
        cIChoreoRequest *const pose = MakePoseRequest(queue.Get(), name.Text(), report);
        if (pose) StrikePose(queue.Get(), ticks, pose);
        return pose != nullptr;
    };
    const bool hasAge = age.value.Strlen() != 0;
    if (!strike(prefix, /*report*/ !hasAge) && hasAge) strike(age, /*report*/ true);
}

// 0x28c020
void cPerson::PlayNeutralFacePose()
{
    constexpr int16_t kLastToddlerAge = 2;

    cRZAutoRefCount<ifaces::cITSPerson> person;
    QueryEdithObject(kSimPersonIid, person.AsPPVoid()); // ORIGINAL-BUG: 0x28c020: used unchecked
    const char *prefix = "a-";
    switch (DataOf(person.Get(), kSpeciesData)) {
    case 0:
        if (SignedDataOf(person.Get(), kAgeData) <= kLastToddlerAge) prefix = "p-";
        break;
    case 1: prefix = "d-"; break;
    case 2: prefix = "l-"; break;
    case 3: prefix = "f-"; break;
    default: break;
    }
    SGLocalString name(prefix);
    name.value.mString += "neutralFacePose";

    cRZAutoRefCount<cICustomChoreoQueue> queue;
    if (!Node()->FindExtension(cICustomChoreoQueue::kIid, queue.AsPPVoid(), nullptr)) return;
    if (!queue->GetManager() || !queue->GetManager()->Timer()) return;
    if (cIChoreoRequest *const pose = MakePoseRequest(queue.Get(), name.Text(), true))
        StrikePose(queue.Get(), QueueTicks(queue.Get()), pose);
}

// ---- cIPerson: animation ----
// 0x28bf50
void cPerson::ApplyMorphs()
{
    cRZAutoRefCount<cIChoreoQueue> queue;
    Node()->FindExtension(cIChoreoQueue::kIid, queue.AsPPVoid(), nullptr);
    cIPerson *const self = this;
    const int16_t age = SignedDataOf(self->GetSimPerson(), kAgeData);
    const int16_t fitness = SignedDataOf(self->GetSimPerson(), kFitnessData);
    ApplyOutfitMorphs(age, fitness, queue.Get());
}

// 0x28be70
void cPerson::RestartQueue()
{
    cRZAutoRefCount<cIChoreoQueue> queue;
    Node()->FindExtension(cIChoreoQueue::kIid, queue.AsPPVoid(), nullptr);
    if (!queue) return;
    const int32_t ticks = QueueTicks(queue.Get());
    queue->SetOutletMask(0);
    queue->Update(ticks, 0, true, false, kUnusedUpdateArg);
    queue->CancelDone();
}

// 0x28e060
void cPerson::StartDynamics()
{
    cIChoreoQueue *const queue = QueueOf(Node());
    if (!queue) return;
    if (mDynamics) mDynamics->Cancel();
    mDynamics.Assign(nullptr);

    cRZAutoRefCount<cIAnimResource> behaviors;
    if (nGZSceneGraph::MakeDynamicsBehaviors(queue, 0, /*freeze*/ 0, behaviors.AsPPVoid()))
        AttachDynamics(mDynamics, queue, behaviors.Get(), kRunOn);
}

// 0x28f890: the running physics replaced by one frame of a frozen one, which leaves the bones at rest.
void cPerson::StopDynamics()
{
    if (!mDynamics) return;
    if (cIChoreoQueue *const queue = QueueOf(Node())) {
        mDynamics->Cancel();
        cRZAutoRefCount<cIAnimResource> behaviors;
        if (nGZSceneGraph::MakeDynamicsBehaviors(queue, 0, /*freeze*/ 1, behaviors.AsPPVoid())) {
            AttachDynamics(mDynamics, queue, behaviors.Get(), kSettleOnce);
            if (mDynamics) StrikePose(queue, QueueTicks(queue), mDynamics.Get());
        }
    }
    mDynamics.Assign(nullptr);
}

// 0x28cdf0
bool cPerson::IsRendered()
{
    if (!mSkeletonModel) return false;
    if (!mShapeRef) mShapeRef.Assign(nGZSceneGraph::ShapeRefOfNodeOrSubtree(mSkeletonModel.Get()));
    if (!mShapeRef) return false;
    cRZAutoRefCount<nGZSceneGraph::cIRenderableNode> body;
    if (!mShapeRef->QueryInterface(kRenderableIid, body.AsPPVoid())) return false;
    // the renderable node is the shape node itself (sg/cShapeRefNode.h)
    const uint32_t drawnIn = static_cast<nGZSceneGraph::cIShapeRefNode *>(body.Get())->GetDrawFrame();
    return drawnIn + 1 == static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->GetFrame();
}

} // namespace nTSSG
