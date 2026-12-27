#include "hook/hooks.h"
#include "sg/AnimatableStartAnimation.h"

// nTSSG::cAnimatable primary slots 29 and 31 (lane 261126ae). TS2-Extender's RequestAnimationError patches 0x2766de,
// inside slot 29: not a compatibility target while we reimplement (CLAUDE.md, Compatibility).
namespace {

using nTSSG::cAnimatableStartAnimationBodies;
template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

const HookSpec kHooks[] = {
    {"nTSSG_cAnimatable_vf29", 0x276090, 32, 0x05f4b99c, Fn(&cAnimatableStartAnimationBodies::StartNamedAnimation)},
    {"nTSSG_cAnimatable_vf31", 0x276ed0, 32, 0x3c73307a, Fn(&cAnimatableStartAnimationBodies::StartKeyedAnimation)},
};
REGISTER_HOOKS(kHooks);

} // namespace
