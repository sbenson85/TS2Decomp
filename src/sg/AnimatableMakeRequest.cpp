// nTSSG::cAnimatable's request maker (lane 261126ag): cIAnimatable slot 0, MakeRequest (0x26bfc0). See
// sg/cIAnimatable.h for what it answers and sg/cAnimatableFaces.h for the face layout.
//
// The phases, in the image's order:
//   1. the animation: `resource`, else looked up by name in the state service (slot 26);
//   2. the queue's owner node (its extension's owner, interface 0xe51c10f5): its transform and tag;
//   3. the animation's answers for the event, the type string, the out flag and the time base;
//   4. a missing animation reported (the effects manager's "uiHeadlineGroup_MissingAnimation" headline);
//   5. the blend: the event fraction, the mode, the track parameters and (with a fade) the blend itself;
//   6. the event queued (slot 1);
//   7. the IK target for an animation that wants one (by object id, a multi-tile object through its host);
//   8. the animation attached to the queue (nGZSceneGraph::AttachAnimation) and the owner told (slot 234).
#include "sg/cAnimatableFaces.h"

#include "game/vtable.h"
#include "gz/cIGZString.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cIChoreoQueue.h"

#include <cstdint>
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIAnimRecord.h"
#include "ifaces/cIAnimResourceConst.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cITSCommonSystem.h"
#include "ifaces/cITSEffectHeadline.h"
#include "ifaces/cITSEffectsManager.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cTSMultiTile.h"
#include "ifaces/cTSMultiTileChain.h"
#include "ifaces/cTSTreeStackElem.h"
#include "sg/cIAnimTimer.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

using namespace playback;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cICompositionTreeNode;

// Interfaces and classes.
constexpr uint32_t kIidTaggedNode = 0xe51c10f5; // the queue owner's composition node
constexpr uint32_t kIidMultiTile = 0x5a6216f6;  // a multi-tile object's host chain
constexpr uint32_t kIidModel = 0xfa1c39f7, kIidModelNode = 0xfa1c39ed;
constexpr uint32_t kClsTrackParams = 0x29d10617, kIidTrackParams = 0x3b4265f2;

// The IK target ids the missing-animation headline is placed at, in order (the queue's IKTargetNode).
constexpr int32_t kHeadlineTargets[] = {int32_t(0xd08f50db), int32_t(0xe6e97a71)};
constexpr char kMissingHeadline[] = "uiHeadlineGroup_MissingAnimation";

// The thrown shorts.
constexpr int16_t kErrorZeroSpeed = 0x7e, kErrorNoObject = 0x17, kErrorNoTarget = 0x62, kErrorNoModel = 0x63,
                  kErrorOtherMissing = 0x64, kErrorTargetsMissing = 0x65;

// The out flag's states.
constexpr int32_t kFlagAsk = 1, kFlagPlain = 2, kFlagWithTarget = 3;
constexpr int32_t kNoBlendMode = 5; // the mode when no blend mode is asked
constexpr float kFullWeight = 1.0f;

// The type string for the request's kind (the jump table 0x26ca60) and its channel; `interactive` is fadeIn or fadeOut.
const char *TypeFor(uint32_t kind, int32_t channel, bool interactive)
{
    if (kind == 0) return interactive ? "int" : "old";
    const uint32_t c = uint32_t(channel);
    switch (kind) {
    case 1:
        return "obj";
    case 2:
        return c < 2 ? "sil" : c < 4 ? "sim" : c < 6 ? "sih" : "siu";
    case 3:
        return c < 1 ? "osl" : c < 3 ? "ovl" : c < 5 ? "ovm" : c < 7 ? "ovh" : "ovu";
    case 5:
        return channel == 2 ? "rsm" : channel == 3 ? "rom" : channel == 5 ? "roh" : "old";
    default:
        return "old";
    }
}

// The animation's answers the event carries: eight bytes (pushed as words) and its part's slot 13 word.
struct AnimationValues {
    uint8_t value[8] = {};
    uint32_t word = 0;
};

AnimationValues ValuesOf(void *animation)
{
    AnimationValues v;
    if (!animation) return v;
    auto *const anim = As<ifaces::cIAnimResourceConst>(animation);
    v.value[0] = static_cast<uint8_t>(anim->CountValidTargets());
    v.value[1] = static_cast<uint8_t>(anim->CountTargetsOfKind(8));
    v.value[2] = static_cast<uint8_t>(anim->CountTargetsOfKind(7));
    v.value[3] = static_cast<uint8_t>(anim->CountTargetsOfKind(9));
    v.value[5] = static_cast<uint8_t>(anim->AnyTargetChainMatches(0));
    v.value[6] = static_cast<uint8_t>(anim->AnyTargetChainMatches(1));
    v.value[7] = static_cast<uint8_t>(anim->AnyTargetChainMatches(2));
    v.value[4] = anim->HeaderFlagBit0();
    // The part is asked for twice: whether there is one, then for it.
    if (anim->RecordFieldCConst())
        v.word = As<ifaces::cIAnimRecord>(anim->RecordFieldCConst())->GetEventCount();
    return v;
}

// The state service's time base: its GetAnimTimer object's word-2 virtual base (cIAnimTimer::GetTicks).
int32_t TimeBase()
{
    void *const timer = As<ifaces::cITSSGSystem>(GetCachedStateService())->GetAnimTimer();
    return As<nGZSceneDBAnim::cIAnimTimer>(ThroughVbTable(Bytes(timer) + 4, 2))->GetTicks();
}

// Phase 4: the effects manager's missing-animation headline placed at the queue's first IK target found, else at the
// object.
} // namespace
} // namespace animatable_faces

void cAnimatableMembers::ReportMissingAnimation(nGZSceneDBAnim::cIChoreoQueue *queue)
{
    using animatable_faces::kHeadlineTargets;
    using animatable_faces::kMissingHeadline;
    using playback::PlainRef;
    void *at = queue->IKTargetNode(kHeadlineTargets[0]);
    if (!at) at = queue->IKTargetNode(kHeadlineTargets[1]);
    if (!at) at = Object();
    PlainRef headline;
    auto *const effects = As<ifaces::cITSEffectsManager>(
        As<ifaces::cITSCommonSystem>(GetCachedCommonSystem())->GetEffectsManager());
    if (effects->CreateHeadline(kMissingHeadline, headline.Out())) {
        auto *const h = As<ifaces::cITSEffectHeadline>(headline.p);
        h->SetTarget(2, at);
        h->Start(0);
    }
}

namespace animatable_faces {

// 0x26bfc0
nGZSceneDBAnim::ChoreoFace *__fastcall cAnimatableAdapters::MakeRequest(
    void *face, void *, uint32_t kind, cIChoreoQueue *queue, void *sim, ifaces::cTSObject *owner, int16_t *target,
    const char *animation, void *resource, uint32_t, int32_t offset, int32_t mode, int32_t channel, float fade,
    uint32_t side, uint32_t blendFlag, float speed, int32_t *outFlag, float facing, uint32_t, uint32_t eventId,
    uint32_t fadeIn, uint32_t fadeOut, uint32_t interruptible, int32_t *blendModeOut, cIGZString *typeOut,
    uint32_t reportMissing, uint32_t strict)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    if (speed == 0.0f && uint8_t(strict)) Fail(kErrorZeroSpeed);

    // 1. The animation.
    cRZString name(animation);
    FaceRef anim;
    anim.Reset(resource);
    if (!anim.p) {
        As<ifaces::cITSSGSystem>(GetCachedStateService())->FindAnimation(const_cast<char *>(name.Data()), anim.Out(), 0);
    }

    // 2. The owner node, its transform and tag.
    const void *transform = nullptr;
    nGZSceneGraph::cRigidTransform localTransform{};
    PlainRef node;
    {
        // The queue's extension face (word 1), its owner (cIExtension::GetOwner, slot 18).
        nGZSceneGraph::cIObjectGraphNode *const queueOwner =
            As<nGZSceneGraph::cIExtension>(ThroughVbTable(Bytes(queue) + 4, 1))->GetOwner();
        if (queueOwner->QueryInterface(kIidTaggedNode, node.Out())) {
            localTransform = As<cIObject>(node.p)->GetLocalTransform();
            transform = &localTransform;
        }
    }
    cRZString tag;
    if (node.p && nGZSceneGraph::GetNodeTag(static_cast<cICompositionTreeNode *>(node.p)))
        tag.mString.assign(nGZSceneGraph::GetNodeTag(static_cast<cICompositionTreeNode *>(node.p)));

    // 3. The animation's answers, the type string, the out flag and the time base.
    const AnimationValues values = ValuesOf(anim.p);
    const char *const type = TypeFor(kind, channel, uint8_t(fadeIn) || uint8_t(fadeOut));
    if (typeOut) typeOut->FromChar(type);
    if (*outFlag == kFlagAsk)
        *outFlag = (anim.p && As<ifaces::cIAnimResourceConst>(anim.p)->FindTargetByKindConst(2, 0) != nullptr)
                       ? kFlagWithTarget
                       : kFlagPlain;
    const int32_t timeBase = TimeBase();

    // 4. A missing animation reported.
    const bool missing = !anim.p;
    if (missing && uint8_t(reportMissing) &&
        As<ifaces::cITSSGSystem>(GetCachedStateService())->ShouldReportMissingAnim())
        self->ReportMissingAnimation(queue);

    // 5. The blend.
    int32_t request = 0;
    float blend = 0.0f;
    FaceRef blendOut;
    FaceRef params;
    if (!missing) {
        blend = self->Primary()->EventFraction(As<nGZSceneDBAnim::cIAnimResource>(anim.p), speed, int32_t(eventId));
        int32_t blendMode = kNoBlendMode;
        if (blendModeOut && kind) {
            blendMode =
                self->Primary()->BlendMode(int32_t(kind), As<nGZSceneDBAnim::cIAnimResource>(anim.p));
            *blendModeOut = blendMode;
        }
        cIGZCOM *const framework = GZCOM();
        void **const paramsInto = params.Out();
        framework->GetClassObject(kClsTrackParams, kIidTrackParams, paramsInto);
        if (fade > 0.0f) {
            void **const blendInto = blendOut.Out();
            request = self->Primary()->MakeBlend(timeBase, offset, blendMode,
                As<nGZSceneDBAnim::cIAnimResource>(anim.p), blend, kFullWeight, fade,
                                                 blendFlag, speed, fadeIn, fadeOut, blendInto);
        }
    }

    // 6. The event: the sim's stack words (slots 5, 9, 14) first, then the tag's text.
    int32_t x = 0, y = 0, z = 0;
    if (sim) {
        auto *const frame = As<ifaces::cTSTreeStackElem>(sim);
        z = static_cast<int16_t>(frame->GetWord1a());
        y = static_cast<int16_t>(frame->GetTreeId());
        x = frame->GetNodeIndex();
    }
    const int32_t start = request + timeBase;
    const char *const tagText = tag.Data();
    self->Animatable()->QueueEvent(animation, tagText, As<ifaces::cTSTreeStackElem>(sim), owner, start, 0, !missing,
        speed >= 0.0f, side, type,
                                   *outFlag, fadeIn, fadeOut, interruptible, 1, values.value[0], values.value[1],
                                   values.value[2], values.value[3], values.value[4], values.value[5], values.value[6],
                                   values.value[7], values.word, 0, 0, -1, x, y, z);

    // 7. The IK target.
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    FaceRef made;
    if (!anim.p) return nullptr;
    {
        FaceRef ik;
        bool check = true;
        if (As<ifaces::cIAnimResourceConst>(anim.p)->AnyTargetChainMatches(2)) {
            check = false;
            if (target && *target) {
                ifaces::cTSObject *object = static_cast<ifaces::cTSObject *>(objects->FindObject(int32_t(*target)));
                if (!object) {
                    if (uint8_t(strict)) Fail(kErrorNoObject);
                } else {
                    if (object->ForwardsPrimitives()) {
                        // A multi-tile object: the model is its host's (the host chain's slot 6, then slot 11).
                        PlainRef multiTile;
                        object->QueryInterface(kIidMultiTile, multiTile.Out());
                        object = As<ifaces::cTSMultiTile>(multiTile.p)->GetHostChain()->GetHostObject();
                    }
                    void **const ikInto = ik.Out();
                    if (object->FindModelInterface(kIidModel, kIidModelNode, ikInto))
                        check = true;
                    else if (uint8_t(strict))
                        Fail(kErrorNoModel);
                }
            } else if (uint8_t(strict)) {
                Fail(kErrorNoTarget);
            }
        } else if (target) {
            *target = 0;
        }
        if (check && uint8_t(strict)) {
            // ORIGINAL-BUG: CanFindIKTargets does not always write `missingOther`; the image then reads the top byte of
            // its `strict` argument's stack word, which this reproduces.
            bool missingOther = (strict >> 24) != 0;
            if (!nGZSceneGraph::CanFindIKTargets(queue, static_cast<cICompositionTreeNode *>(ik.p),
                                                 static_cast<nGZSceneDBAnim::cIAnimResourceConst *>(anim.p),
                                                 uint8_t(side) != 0, &missingOther))
                Fail(missingOther ? kErrorOtherMissing : kErrorTargetsMissing);
        }

        // 8. The animation attached. (The image picks mode 3 and blend flag 1 for a missing animation here; it never
        // gets this far without one.)
        nGZSceneGraph::cICompositionTreeNode *const nodeTarget =
            node.p ? static_cast<cICompositionTreeNode *>(node.p)->GetParent() : nullptr;
        void **const into = made.Out();
        nGZSceneGraph::AttachAnimation(into, queue, ik.p, nullptr, anim.p, timeBase, start, blend, kFullWeight,
                                       uint32_t(mode), uint32_t(channel), fade, blendOut.p, side, blendFlag, speed,
                                       facing, static_cast<const nGZCompGeom::RigidTransform3 *>(transform), nodeTarget,
                                       params.p, 0, 1);
        if (owner) owner->SetWalkPending(1);
    }
    return static_cast<nGZSceneDBAnim::ChoreoFace *>(made.p);
}

} // namespace animatable_faces
} // namespace nTSSG
