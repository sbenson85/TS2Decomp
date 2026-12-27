// nTSSG::cAnimatable's fade-in blend for a new request (lane 261127f): its own primary slot 24 (sg/cIAnimatable.h,
// cAnimatableOwnVirtuals), called by MakeRequest (sg/AnimatableMakeRequest.cpp) with `this` the object.
#include "sg/cAnimatableFaces.h"

#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIChoreoRequest.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

constexpr int32_t kBlendOverKind = 5; // the mode whose running kind-5 request is blended out first
constexpr int32_t kToRest = 2;        // StartControllerBlend's mode
constexpr int32_t kBlendSum = 0;      // MakeAnimationBlend's mode: the blend times add up
constexpr float kMinimumTime = 0.001f;

} // namespace

// 0x26e100 (primary 24)
int32_t __fastcall cAnimatableAdapters::MakeBlend(void *object, void *, int32_t timeBase, int32_t offset, int32_t mode,
                                                  void *animation, float start, float end, float hold, uint32_t loops,
                                                  float speed, uint32_t fadeIn, uint32_t fadeOut, void **blendOut)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    bool blendOver = false;
    nGZSceneDBAnim::cIChoreoRequest *running = nullptr;
    if (mode == kBlendOverKind) {
        cIAnimRequest *const top = self->Animatable()->TopRequest(kBlendOverKind);
        if (top && top->GetChoreoRequest() && top->GetChoreoRequest()->Animation()) {
            blendOver = top->GetBlendOut();
            running = top->GetChoreoRequest();
        }
    }

    const float outTime = uint8_t(fadeOut) ? playback::kShortFade : 0.0f;
    const float inTime = uint8_t(fadeIn) ? playback::kShortFade : 0.0f;
    if (blendOver && uint8_t(fadeIn)) {
        const float at = float(offset);
        if (running->IsRunning() || at + inTime >= float(running->DurationTicks(false)))
            nGZSceneGraph::StartControllerBlend(uint32_t(timeBase), running, kToRest, inTime, 0, at);
    }
    nGZSceneGraph::MakeAnimationBlend(blendOut, animation, speed, int32_t(loops), start, end, kBlendSum, inTime,
                                      outTime, kMinimumTime, hold, kMinimumTime);
    return offset;
}

} // namespace animatable_faces
} // namespace nTSSG
