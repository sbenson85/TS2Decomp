// nTSSG::cAnimatable's overrides of cObject's slots and the request list's Remove (lane 261127l; sg/cAnimatableFaces.h,
// sg/AnimatableObjectSlots.cpp, sg/AnimatableRequestList.cpp). Each body is hooked once at its RVA; the vtordisp thunks
// of cAnimatable, cLocomotable and cPerson that reach it are not hook points.
#include "hook/hooks.h"
#include "sg/cAnimatableFaces.h"

namespace {
using nTSSG::animatable_faces::cAnimatableAdapters;
template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }
const HookSpec kHooks[] = {
    {"cAnimatable_Remove", 0x271c80, 32, 0x03fbca70, Fn(&cAnimatableAdapters::Remove)},
    {"cAnimatable_SetFacing", 0x272570, 32, 0xdee761d4, Fn(&cAnimatableAdapters::SetFacing)},
    {"cAnimatable_PutInContainerSlot", 0x2725c0, 32, 0xdee761d4, Fn(&cAnimatableAdapters::PutInContainerSlot)},
    {"cAnimatable_MoveTo", 0x272fa0, 32, 0xdee761d4, Fn(&cAnimatableAdapters::MoveTo)},
    {"cAnimatable_Activate", 0x272610, 32, 0x64b6db88, Fn(&cAnimatableAdapters::Activate)},
    {"cAnimatable_Detach", 0x273000, 32, 0x475cada9, Fn(&cAnimatableAdapters::Detach)},
    {"cAnimatable_RunPrimitive", 0x273150, 32, 0x3e2a6b3b, Fn(&cAnimatableAdapters::RunPrimitive)},
    {"cAnimatable_OnPostEvent", 0x273e60, 32, 0x1b8de1bf, Fn(&cAnimatableAdapters::OnPostEvent)},
    {"cAnimatable_OnEvent", 0x273f20, 32, 0x8dd03fb2, Fn(&cAnimatableAdapters::OnEvent)},
    {"cAnimatable_EventFraction", 0x273d30, 32, 0x208ec0ce, Fn(&cAnimatableAdapters::EventFraction)},
    {"cAnimatable_ReadFromStream", 0x271dc0, 32, 0x9e46e4b6, Fn(&cAnimatableAdapters::ReadFromStream)},
};
REGISTER_HOOKS(kHooks);
} // namespace
