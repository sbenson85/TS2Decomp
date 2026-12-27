// nGZSceneGraph's animation-channel dump (lane 261111k): 0xae3050. The release build keeps the dump's text building but
// not its output: every line goes into strings on the stack that are dropped at the end of each channel (the sink was
// compiled out). What stays observable is the getters it calls, in order, and the text handed to cRZString::Sprintf.
#include "sg/SGUtilities.h"

#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cIChoreoRequestLoco.h"
#include "sg/cIChoreoRequestLookAt.h"

#include <cstdint>

namespace nGZSceneGraph {

namespace {

constexpr uint32_t kIidTransformNode = 0xe51c10f5; // cITransformNode

using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIChoreoRequestAnim;
using nGZSceneDBAnim::cIChoreoRequestLoco;
using nGZSceneDBAnim::cIChoreoRequestLookAt;

const char *Tag(void *node) { return GetNodeTag(static_cast<cICompositionTreeNode *>(node)); }

} // namespace

// 0xae3050 (lane 261111k)
void DumpAnimationChannels(void *animatable)
{
    cRZString nodeTag;
    nodeTag.Construct();

    // The animated node's tag, and its animation owner's clip (looked up, then dropped).
    auto *const queue = static_cast<nGZSceneDBAnim::cIChoreoQueue *>(animatable);
    if (queue->GetOwner()) {
        cITransformNode *node = nullptr;
        cIObjectGraphNode *const owner = queue->GetOwner();
        if (owner->QueryInterface(kIidTransformNode, reinterpret_cast<void **>(&node))) {
            if (Tag(node)) nodeTag.mString.assign(Tag(node));
            nGZSceneDBAnim::cIAnimManager *animated = nullptr;
            if (node->GetScene()) {
                cISceneNode *const source = node->GetScene();
                if (source->FindExtension(nGZSceneDBAnim::cIAnimManager::kIid, reinterpret_cast<void **>(&animated),
                                          nullptr)) {
                    animated->Timer()->GetTicks();
                }
            }
            if (animated) static_cast<cIGZUnknown *>(animated)->Release();
        }
        if (node) node->Release();
    }

    const int32_t count = queue->RequestCount();
    for (int32_t i = 0; i < count; ++i) {
        cRZString line, piece, channelTag;
        line.Construct();
        piece.Construct();
        channelTag.Construct();

        cIChoreoRequest *const channel = queue->RequestAt(i);
        if (channel) static_cast<cIGZUnknown *>(channel)->AddRef();
        // ORIGINAL-BUG: a null channel is used regardless (its activity, its queries, its release).
        const int active = channel->IsTopLevel() ? 1 : 0;
        line.Sprintf("*** %d [%d] ", i, active);

        cIChoreoRequestAnim *clip = nullptr;
        float weight = 0.0f;
        if (static_cast<cIGZUnknown *>(channel)->QueryInterface(cIChoreoRequestAnim::kIid,
                                                                reinterpret_cast<void **>(&clip))) {
            cIChoreoRequestLookAt *lookAt = nullptr;
            if (static_cast<cIGZUnknown *>(channel)->QueryInterface(cIChoreoRequestLookAt::kIid,
                                                                    reinterpret_cast<void **>(&lookAt))) {
                piece.Sprintf("look_at %s", lookAt->Name());
            } else {
                cRZString name;
                cIChoreoRequest *const player = clip;
                if (player->Animation()) {
                    auto *const animation = static_cast<nGZSceneDBAnim::cIAnimResource *>(player->Animation());
                    name.mString.assign(static_cast<cISGResource *>(animation)->GetName());
                    weight = static_cast<nGZSceneDBAnim::cIAnimResource *>(player->Animation())->Word0AsFloat();
                }
                piece.Sprintf("anim %s", name.ToChar());
            }
            line.Append(piece.ToChar());
            if (clip->TargetCount() && clip->Target(0) && Tag(clip->Target(0)))
                channelTag.mString.assign(Tag(clip->Target(0)));
            if (lookAt) static_cast<cIGZUnknown *>(lookAt)->Release();
        }

        cIChoreoRequestLoco *locomotion = nullptr;
        if (static_cast<cIGZUnknown *>(channel)->QueryInterface(cIChoreoRequestLoco::kIid,
                                                                reinterpret_cast<void **>(&locomotion))) {
            const double second = locomotion->StartPhase();
            const double first = locomotion->DurationMs();
            piece.Sprintf("loco %4.2f %4.2f", first, second);
            line.Append(piece.ToChar());
        }

        // The arguments are fetched last to first, as the original pushes them.
        const char *const tag = channelTag.ToChar();
        const int32_t l = channel->LoopCount();
        const double s = channel->Rate();
        const double w = channel->Weight();
        const int32_t p = static_cast<int32_t>(channel->Rank());
        const double epc = channel->ProgressEnd();
        const double pc = channel->Progress();
        const double dp = channel->AnimTime();
        const int32_t id = channel->StartTick();
        piece.Sprintf(" %d dp:%4.3f/%4.3f pc:%4.2f epc:%4.2f p:%d w:%5.3f s:%4.2f l:%d oo:%s\n", id, dp,
                      static_cast<double>(weight), pc, epc, p, w, s, l, tag);
        line.Append(piece.ToChar());

        if (locomotion) static_cast<cIGZUnknown *>(locomotion)->Release();
        if (clip) static_cast<cIGZUnknown *>(clip)->Release();
        static_cast<cIGZUnknown *>(channel)->Release();
        channelTag.Destruct();
        piece.Destruct();
        line.Destruct();
    }
    nodeTag.Destruct();
}

} // namespace nGZSceneGraph
