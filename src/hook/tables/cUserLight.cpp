#include "hook/hooks.h"
#include "sg/cUserLight.h"

namespace {

// The user light's constructor (our compiler's, by its /alternatename name in src/sg/cUserLight.cpp): cTSSGSystemShaders'
// NewUserLight calls ours directly and Clone is ours, so the hook is for any other caller; the game's vtables of the
// class are stored by nothing that runs.
const HookSpec kHooks[] = {
    {"nTSSG_cUserLight_Construct", 0x3a42f0, 32, 0x1ce5396f, const_cast<uint8_t *>(&cUserLight_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
