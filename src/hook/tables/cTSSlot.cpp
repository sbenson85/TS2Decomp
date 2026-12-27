#include "hook/hooks.h"
#include "ts/cTSSlot.h"

namespace {
const HookSpec kHooks[] = {
    {"cTSObjectSlot_Create", 0x4db030, 32, 0xabe9bd07, reinterpret_cast<void *>(&cTSObjectSlot::Create)},
    {"cTSRoutingSlot_Create", 0x4db160, 32, 0xd49bfbc7, reinterpret_cast<void *>(&cTSRoutingSlot::Create)},
    {"cTSTargetSlot_Create", 0x4db380, 32, 0x026fe893, reinterpret_cast<void *>(&cTSTargetSlot::Create)},
};
REGISTER_HOOKS(kHooks);
}
