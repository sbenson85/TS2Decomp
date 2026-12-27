// nTSSG::cAnimatable's slots with real work (lane 261127f): the animation name builders (sg/AnimatableAnimNames.cpp),
// the fade-in blend (sg/AnimatableMakeBlend.cpp), the event slots, the world placement, the animation lookups, the
// factory and the deleting destructor. Each body is hooked once at its RVA (cIObject 84 at its body 0x270570, not the thunk 0x270566).
#include "hook/hooks.h"
#include "sg/cAnimatableFaces.h"

namespace {
using nTSSG::animatable_faces::cAnimatableAdapters;
template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }
const HookSpec kHooks[] = {
    {"cAnimatable_ParseAnimSpec", 0x26e2a0, 32, 0x434fee46, Fn(&cAnimatableAdapters::ParseAnimSpec)},
    {"cAnimatable_AnimNameParts", 0x26d150, 32, 0x7c0a38c0, Fn(&cAnimatableAdapters::AnimNameParts)},
    {"cAnimatable_InteractionPrefixes", 0x26d320, 32, 0x167aefb2, Fn(&cAnimatableAdapters::InteractionPrefixes)},
    {"cAnimatable_MakeBlend", 0x26e100, 32, 0xa321b109, Fn(&cAnimatableAdapters::MakeBlend)},
    // sg/AnimatableEventSlots.cpp
    {"cAnimatable_QueueEvent", 0x26cae0, 32, 0x9163d988, Fn(&cAnimatableAdapters::QueueEvent)},
    {"cAnimatable_FindActionEvent", 0x26fdd0, 32, 0x07ded7ff, Fn(&cAnimatableAdapters::FindActionEvent)},
    {"cAnimatable_DumpChannels", 0x26faf0, 32, 0x6b6a7b6f, Fn(&cAnimatableAdapters::DumpChannels)},
    {"cAnimatable_SyncPlacement", 0x270570, 32, 0x83c60474, Fn(&cAnimatableAdapters::SyncPlacement)},
    // sg/AnimatablePlacement.cpp
    {"cAnimatable_WorldPosition", 0x270b60, 32, 0x58eac345, Fn(&cAnimatableAdapters::WorldPosition)},
    {"cAnimatable_WorldHeading", 0x2709e0, 32, 0xc2579007, Fn(&cAnimatableAdapters::WorldHeading)},
    // sg/AnimatableAnimLookup.cpp
    {"cAnimatable_LookUpSimAnimation", 0x26fea0, 32, 0x3f799373, Fn(&cAnimatableAdapters::LookUpSimAnimation)},
    {"cAnimatable_LookUpTableAnimation", 0x2702f0, 32, 0xa87559dd, Fn(&cAnimatableAdapters::LookUpTableAnimation)},
    {"cAnimatable_LookUpPersonAnimation", 0x26ec50, 32, 0xbfd3a06a, Fn(&cAnimatableAdapters::LookUpPersonAnimation)},
    {"cAnimatable_AnimTableFor", 0x26e5d0, 32, 0x9f9a0f72, Fn(&cAnimatableAdapters::AnimTableFor)},
    // sg/AnimatableLifetime.cpp
    {"cAnimatable_Create", 0x2705e0, 32, 0xed5aa727, Fn(&cAnimatableAdapters::Create)},
    {"cAnimatable_DeletingDestructor", 0x26be40, 32, 0xd88033bd, Fn(&cAnimatableAdapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);
} // namespace
