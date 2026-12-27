// nTSSG::cAnimatable's stream writer, request readers and writers and the remaining small slots (lane 261127n;
// sg/cAnimatableFaces.h, sg/AnimatableRequestStream.cpp). Each body is hooked once at its RVA; the vtordisp thunks of
// cAnimatable, cLocomotable and cPerson that reach the cIAnimatable and cIObject bodies are not hook points.
#include "hook/hooks.h"
#include "sg/cAnimatableFaces.h"

namespace {
using nTSSG::animatable_faces::cAnimatableAdapters;
template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }
const HookSpec kHooks[] = {
    {"cAnimatable_WriteToStream", 0x274520, 32, 0x6d102b96, Fn(&cAnimatableAdapters::WriteToStream)},
    {"cAnimatable_ReadRequest", 0x275640, 32, 0x9e52626c, Fn(&cAnimatableAdapters::ReadRequest)},
    {"cAnimatable_WriteRequest", 0x275df0, 32, 0x552e766f, Fn(&cAnimatableAdapters::WriteRequest)},
    {"cAnimatable_ReadLookAtRequest", 0x275890, 32, 0xe6736ccc, Fn(&cAnimatableAdapters::ReadLookAtRequest)},
    {"cAnimatable_WriteLookAtRequest", 0x275f80, 32, 0x1d25755f, Fn(&cAnimatableAdapters::WriteLookAtRequest)},
    {"cAnimatable_ReadListedRequest", 0x2753d0, 32, 0x80da7273, Fn(&cAnimatableAdapters::ReadListedRequest)},
    {"cAnimatable_WriteListedRequest", 0x275a80, 32, 0xf34d91df, Fn(&cAnimatableAdapters::WriteListedRequest)},
    // sg/AnimatableSmallSlots.cpp (the persist face's QueryInterface takes every face's adjustor thunk: 0x274128,
    // 0x274130, 0x274138, 0x2740a7, 0x2740b5 are not hook points).
    {"cAnimatable_QueryInterface", 0x2740d0, 32, 0xf8e7346d, Fn(&cAnimatableAdapters::QueryInterface)},
    {"cAnimatable_GetTypeInfo", 0x2751a0, 18, 0x8bffa6da, Fn(&cAnimatableAdapters::GetTypeInfo)},
    {"cAnimatable_IsKindOf", 0x274bc0, 32, 0x2c37eec4, Fn(&cAnimatableAdapters::IsKindOf)},
    {"cAnimatable_RefreshQueueNodes", 0x274200, 32, 0xaff3fdcf, Fn(&cAnimatableAdapters::RefreshQueueNodes)},
    {"cAnimatable_SendEvent", 0x276060, 32, 0xd1cfc90a, Fn(&cAnimatableAdapters::SendEvent)},
    {"cAnimatable_SetEventListener", 0x274860, 32, 0x5a657ef4, Fn(&cAnimatableAdapters::SetEventListener)},
    {"cAnimatable_SetLastAnimation", 0x274970, 32, 0xb99a4914, Fn(&cAnimatableAdapters::SetLastAnimation)},
    {"cAnimatable_PredictAnimation", 0x2752d0, 32, 0x384798a9, Fn(&cAnimatableAdapters::PredictAnimation)},
    {"cAnimatable_AnimationKeyFor", 0x2751f0, 32, 0x1ba83553, Fn(&cAnimatableAdapters::AnimationKeyFor)},
};
REGISTER_HOOKS(kHooks);
} // namespace
