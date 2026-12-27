// nTSSG::cAnimatable's side-face bodies (sg/cAnimatableFaces.h). Each body is hooked once at its RVA; the vtordisp
// thunks of cAnimatable, cLocomotable and cPerson that reach it are not hook points.
#include "hook/hooks.h"
#include "sg/cAnimatableFaces.h"

namespace {
using nTSSG::animatable_faces::cAnimatableAdapters;
template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }
const HookSpec kHooks[] = {
    {"cAnimatable_ObjectRemoved", 0x272210, 32, 0xa893c74c, Fn(&cAnimatableAdapters::ObjectRemoved)},
    {"cAnimatable_BestRequest", 0x26d630, 32, 0x9a6945c3, Fn(&cAnimatableAdapters::BestRequest)},
    {"cAnimatable_HasPendingRequestForBetty", 0x2718e0, 32, 0x03e68dd8,
     Fn(&cAnimatableAdapters::HasPendingRequestForBetty)},
    {"cAnimatable_ResetOptions", 0x270ca0, 32, 0xb60615b5, Fn(&cAnimatableAdapters::ResetOptions)},
    {"cAnimatable_LoadModel", 0x26dca0, 32, 0x61312d39, Fn(&cAnimatableAdapters::LoadModel)},
    {"cAnimatable_ResetRootTransform", 0x274250, 32, 0x8826b2e7, Fn(&cAnimatableAdapters::ResetRootTransform)},
    {"cAnimatable_MakeRequest", 0x26bfc0, 32, 0xa28b1214, Fn(&cAnimatableAdapters::MakeRequest)},
    {"cAnimatable_RestoreRequest", 0x273830, 32, 0xb0f03b14, Fn(&cAnimatableAdapters::RestoreRequest)},
    {"cAnimatable_ClearRequests", 0x271c00, 32, 0xff635208, Fn(&cAnimatableAdapters::ClearRequests)},
};
REGISTER_HOOKS(kHooks);
} // namespace
