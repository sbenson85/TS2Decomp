#include "hook/hooks.h"
#include "sg/AnimatableReach.h"

namespace {
using nTSSG::cAnimatableReachBodies;
template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }
const HookSpec kHooks[] = {
    {"nTSSG_cAnimatable_Reach", 0x27aae0, 32, 0x4f5d168a, Fn(&cAnimatableReachBodies::Reach)},
};
REGISTER_HOOKS(kHooks);
} // namespace
