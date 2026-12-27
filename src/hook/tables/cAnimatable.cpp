#include "hook/hooks.h"
#include "sg/cAnimatable.h"

namespace {

// nTSSG::cAnimatable's construction (lane 261127v): the constructor and destructor are ours (the factory 0x2705e0 and
// the deleting destructor 0x26be40 are hooked by AnimatableSlots.cpp), so every cAnimatable the game makes has our
// vtables. cLocomotable and cPerson (still the game's) construct and destroy their cAnimatable part through these two
// hooks, with the most-derived flag 0. The four small bodies below are hooked for those classes' tables, which still
// hold the game's entries. Not hook points: the vtordisp and adjustor thunks of the virtual-base faces (our compiler
// emits its own), the adjustor 0x272f80 (aggregate slot 8, cObject's PlaceAndApply), and SetWalkEndPhase 0x274900
// (cIAnimatable 6: reached through the thunk 0x2748ea, which cDiffusionLightExtension's table shares, so the body is
// folded with that class's).
const HookSpec kHooks[] = {
    {"nTSSG_cAnimatable_Construct", 0x26b9d0, 32, 0xaa309ab6, const_cast<uint8_t *>(&cAnimatable_Constructor)},
    {"nTSSG_cAnimatable_Destruct", 0x26bc80, 32, 0x31ce6569, const_cast<uint8_t *>(&cAnimatable_Destructor)},
    {"nTSSG_cAnimatable_SetUnidentified144", 0x2748e0, 10, 0x75e4ad23, reinterpret_cast<void *>(&nTSSG::cAnimatableClassAdapters::SetUnidentified144)},
    {"nTSSG_cAnimatable_SetUnidentified148", 0x2748c0, 10, 0xfa863a74, reinterpret_cast<void *>(&nTSSG::cAnimatableClassAdapters::SetLastSyncTick)},
    {"nTSSG_cAnimatable_LastAnimationName", 0x274090, 9, 0xb52e2631, reinterpret_cast<void *>(&nTSSG::cAnimatableClassAdapters::LastAnimationName)},
    {"nTSSG_cAnimatable_Primary20", 0x2741c0, 27, 0xfac60255, reinterpret_cast<void *>(&nTSSG::cAnimatableClassAdapters::CancelAttachedRequest)},
};
REGISTER_HOOKS(kHooks);

} // namespace
