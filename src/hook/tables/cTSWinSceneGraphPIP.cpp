#include "hook/hooks.h"
#include "ui/cTSWinSceneGraphPIP.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinSceneGraphPIP_Create", 0x62a86b, 32, 0x962a2464, reinterpret_cast<void *>(&cTSWinSceneGraphPIP::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
