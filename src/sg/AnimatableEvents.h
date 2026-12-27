#pragma once
// The animatable object's events for an animation, as the event handlers queue them (cCustomEventHandler2 0x2b83c0,
// cEventHandlerReach 0x2ba2a0). The object is the cIAnimatable face a request's node owner answers for iid 0x5d4f2bc3
// (cAnimatable's QueryInterface 0x2740d0: its third virtual base; its table 0xdb10c0 at cAnimatable +444). Its slots:
//   1  (30 words, body 0x26cae0 ret 0x78): QueueEvent, the arguments QueueAnimEvent passes
//   18 (request, body 0x26d550): AnimRequestFor, the child animation request whose GetChoreoRequest is `request`
// The event's last 21 words are the animation request's values read for the call, then constants, the event's code,
// whether the state was set, -1 and the request's triple (cIAnimRequest slot 58).
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimatable.h"
#include "sg/cIChoreoRequest.h"

#include <cstdint>

namespace nTSSG {

// QueueAnimEvent's stateWasSet when it is the request's StateWasSet(), read after the triple as the image does.
constexpr uint32_t kStateFromRequest = 0xffffffffu;

// Queues the object's event for `animation` (the object's animation request for `request`): its name, the node's tag,
// the tick and priority, 1, the two flags, then the animation's values, `first`, the code and whether the state was set.
// The calls are made in the image's order: the triple (asked of the object again), StateWasSet, then the animation's
// slots 41, 46, 45, 32, 30 and 29.
inline void QueueAnimEvent(cIAnimatable *animatable, cIAnimRequest *animation, nGZSceneDBAnim::cIChoreoRequest *request,
                           const char *tagText, int32_t tick, int32_t priority, bool forward, bool mirrored,
                           bool first, uint32_t code, uint32_t stateWasSet)
{
    int32_t nodeIndex = 0, treeId = 0, onObjectId = 0;
    if (cIAnimRequest *const at = animatable->AnimRequestFor(request)) at->GetTreeFrame(&nodeIndex, &treeId, &onObjectId);
    if (stateWasSet == kStateFromRequest) stateWasSet = request->StateWasSet();
    const bool interruptible = animation->GetInterruptible();
    const bool blendOut = animation->GetBlendOut();
    const bool blendIn = animation->GetBlendIn();
    const int32_t animType = animation->GetAnimType();
    const char *const tag = animation->GetTag();
    const char *const name = animation->GetAnimName();
    animatable->QueueEvent(name, tagText, nullptr, nullptr, tick, priority, 1u, static_cast<uint32_t>(forward),
                           static_cast<uint32_t>(mirrored), tag, animType, static_cast<uint32_t>(blendIn),
                           static_cast<uint32_t>(blendOut), static_cast<uint32_t>(interruptible), static_cast<uint32_t>(first),
                           0u, 0u, 0u, 0u, 1u, 1u, 1u, 1u, 0u, code, stateWasSet, -1, nodeIndex, treeId, onObjectId);
}

} // namespace nTSSG
