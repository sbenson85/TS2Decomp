#include "hook/hooks.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolUndoableDeckFoundation_Create", 0x6bc864, 32, 0x8f749d51,
     reinterpret_cast<void *>(&cTSUserToolUndoableDeckFoundation::Create)},
    {"cTSUserToolUndoableDeckFoundation_PriceOf", 0x6bc7c0, 32, 0xf999c832,
     reinterpret_cast<void *>(&cTSUserToolUndoableDeckFoundation::PriceOf)},
};
REGISTER_HOOKS(kHooks);

} // namespace
