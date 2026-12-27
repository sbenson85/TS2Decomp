#include "hook/hooks.h"
#include "sg/LocomotableFollow.h"

namespace {

// nTSSG::cLocomotable's path-following slots (src/sg/LocomotableFollow.h). Each body sits in the primary vtables of the
// one class family, cLocomotable's (0xdb183c) and cPerson's (0xdb2408), and nowhere else, so hooking the body changes
// only that family. Slot 46 (IsWalking) is a 13-byte body, hooked over its whole length.
using nTSSG::cLocomotableFollowAdapters;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

const HookSpec kHooks[] = {
    {"nTSSG_cLocomotable_IsWalking", 0x285c20, 13, 0x25560b4d, Fn(&cLocomotableFollowAdapters::IsWalking)},
    {"nTSSG_cLocomotable_IsFollowing", 0x285c90, 32, 0xfe3a52ae, Fn(&cLocomotableFollowAdapters::IsFollowing)},
    {"nTSSG_cLocomotable_TurnNotches", 0x2813a0, 32, 0xcb78a8bf, Fn(&cLocomotableFollowAdapters::TurnNotches)},
    {"nTSSG_cLocomotable_StopWalk", 0x285a60, 32, 0x83f5b398, Fn(&cLocomotableFollowAdapters::StopWalk)},
    {"nTSSG_cLocomotable_SaveWalk", 0x2814e0, 32, 0xd85f8c1e, Fn(&cLocomotableFollowAdapters::SaveWalk)},
    {"nTSSG_cLocomotable_FollowAnimationTick", 0x2811a0, 32, 0x8c318e2b,
     Fn(&cLocomotableFollowAdapters::FollowAnimationTick)},
    {"nTSSG_cLocomotable_MakeStepEvents", 0x281870, 32, 0x74cfe498, Fn(&cLocomotableFollowAdapters::MakeStepEvents)},
    {"nTSSG_cLocomotable_Advance", 0x282730, 32, 0x90922446, Fn(&cLocomotableFollowAdapters::Advance)},
    {"nTSSG_cLocomotable_EndPose", 0x284590, 32, 0xc62d05e6, Fn(&cLocomotableFollowAdapters::EndPose)},
    {"nTSSG_cLocomotable_MakeWalkRequest", 0x281aa0, 32, 0x10891b2e, Fn(&cLocomotableFollowAdapters::MakeWalkRequest)},
    {"nTSSG_cLocomotable_EndStep", 0x285d60, 32, 0xa0c7358a, Fn(&cLocomotableFollowAdapters::EndStep)},
    {"nTSSG_cLocomotable_FollowOneStep", 0x2839f0, 32, 0xc5f1be73, Fn(&cLocomotableFollowAdapters::FollowOneStep)},
};
REGISTER_HOOKS(kHooks);

} // namespace
