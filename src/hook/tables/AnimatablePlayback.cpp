#include "hook/hooks.h"
#include "sg/AnimatablePlayback.h"

namespace {

// nTSSG::cAnimatable's playback slots (src/sg/AnimatablePlayback.h). Each body sits in the three vtables of the one
// class family (0xdb0da4, 0xdb183c, 0xdb2408) and nowhere else, so hooking the body changes only that family.
using nTSSG::cAnimatablePlaybackBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

const HookSpec kHooks[] = {
    {"nTSSG_cAnimatable_StopTrack", 0x26be70, 32, 0xf68f6a52, Fn(&cAnimatablePlaybackBodies::StopTrack)},
    {"nTSSG_cAnimatable_StopAnimations", 0x278b30, 32, 0xa6ac88b3, Fn(&cAnimatablePlaybackBodies::StopAnimations)},
    {"nTSSG_cAnimatable_PlayAnimation", 0x277cf0, 32, 0x8aac75c3, Fn(&cAnimatablePlaybackBodies::PlayAnimation)},
};
REGISTER_HOOKS(kHooks);

} // namespace
