#include "hook/hooks.h"
#include "sg/cObjectMessages.h"

namespace {

using nTSSG::cObjectMessagesBodies;

template <class F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

// nTSSG::cObject's after-primitive body (lane 261126k; src/sg/cObjectMessages.h).
const HookSpec kHooks[] = {
    {"nTSSG_cObject_AfterPrimitive", 0x2601d0, 32, 0x153ce0de, Fn(&cObjectMessagesBodies::AfterPrimitive)},
};
REGISTER_HOOKS(kHooks);

} // namespace
