#include "hook/hooks.h"
#include "ui/cTSUIActionQueue.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUIActionQueue_Create", 0x6c892f, 32, 0x84267fa0, reinterpret_cast<void *>(&cTSUIActionQueue::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
