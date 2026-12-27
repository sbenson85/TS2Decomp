#include "hook/hooks.h"
#include "sg/AnimatableLookAt.h"

namespace {

using nTSSG::cAnimatableLookAtBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cAnimatable's look-at primitive (primary slot 33; lane 261126z).
const HookSpec kHooks[] = {
    {"nTSSG_cAnimatable_StartLookAt", 0x279630, 32, 0x6b612faa, Fn(&cAnimatableLookAtBodies::StartLookAt)},
};
REGISTER_HOOKS(kHooks);

} // namespace
