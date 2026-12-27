#include "hook/hooks.h"
#include "ts/cTSInteractionContainer.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSInteractionContainer_Create", 0x450b00, 32, 0x3ae304cb, reinterpret_cast<void *>(&cTSInteractionContainer::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
