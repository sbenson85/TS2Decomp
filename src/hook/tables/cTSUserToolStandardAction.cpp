#include "hook/hooks.h"
#include "ts/cTSUserToolStandardAction.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolStandardAction_Create", 0x68be6a, 32, 0x5b7c2ffa, reinterpret_cast<void *>(&cTSUserToolStandardAction::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
