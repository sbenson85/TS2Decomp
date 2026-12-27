#include "hook/hooks.h"
#include "ts/PersonOnLot.h"

namespace {

const HookSpec kHooks[] = {
    {"PersonOnLot_FindPersonOnLot", 0x54a160, 32, 0x03842539, reinterpret_cast<void *>(&FindPersonOnLot)},
    {"PersonOnLot_IsWitch", 0x54b420, 32, 0x2b7ab1ee, reinterpret_cast<void *>(&IsWitch)},
};
REGISTER_HOOKS(kHooks);

} // namespace
