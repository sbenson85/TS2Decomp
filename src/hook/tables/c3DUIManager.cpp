// nTSSG::c3DUIManager (lane 261127s): the factory; everything else is in effect through it (src/sg/c3DUIManager.h).
#include "hook/hooks.h"
#include "sg/c3DUIManager.h"

namespace {

const HookSpec kHooks[] = {
    {"c3DUIManager_Create", 0x37ab30, 32, 0x96db9ed6, &nTSSG::c3DUIManager::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
