// Hooks for nTSSG::cApplyUserLightState (src/sg/cApplyUserLightState.h): the constructor, which builds ours. Only
// nTSSG::cUserLightCommand's slot 4 (0x3a5460) constructs the class, so only our objects, with our vtable, exist: the
// image's template constructors, destructors and slot bodies are in effect through this hook.
#include "hook/hooks.h"
#include "sg/cApplyUserLightState.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cApplyUserLightState_Construct", 0x3a4060, 32, 0xa0c6e6b9,
     const_cast<uint8_t *>(&cApplyUserLightState_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
