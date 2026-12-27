// nTSSG::cAnimatable's request carrying and update bodies (lane 261127q; sg/cAnimatableFaces.h). Each body is hooked
// once at its RVA; the vtordisp thunks of cAnimatable, cLocomotable and cPerson that reach it are not hook points.
#include "hook/hooks.h"
#include "sg/cAnimatableFaces.h"

namespace {
using nTSSG::animatable_faces::cAnimatableAdapters;
template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }
const HookSpec kHooks[] = {
    // sg/AnimatableCarry.cpp: cIAnimatable 9 (thunks 0x274c15, 0x287fbb, 0x28fb54).
    {"cAnimatable_CarryOutTransfer", 0x274c20, 32, 0x1947568c, Fn(&cAnimatableAdapters::CarryOutTransfer)},
    // sg/AnimatableUpdate.cpp: aggregate 14 (thunk 0x272674).
    {"cAnimatable_UpdateRequests", 0x272680, 32, 0xff2ced23, Fn(&cAnimatableAdapters::UpdateRequests)},
    // sg/AnimatableRebind.cpp: primary 19, shared_vf_ by cAnimatable, cLocomotable and cPerson only (its 3 references are
    // their vtables' slot 19, all one family: the single-family audit of docs/verification.md holds).
    {"cAnimatable_RebindRequests", 0x270fb0, 32, 0xf8ed4734, Fn(&cAnimatableAdapters::RebindRequests)},
    // sg/AnimatablePreload.cpp: cIAnimatable 13 (thunks 0x26dec0, 0x27f4b9, 0x28afaf).
    {"cAnimatable_PreloadAnimation", 0x26ded0, 32, 0x3f0ad52d, Fn(&cAnimatableAdapters::PreloadAnimation)},
};
REGISTER_HOOKS(kHooks);
} // namespace
