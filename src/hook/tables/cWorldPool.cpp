#include "hook/hooks.h"
#include "world/cWorldPool.h"

namespace {

const HookSpec kHooks[] = {
    {"cWorldPool_Create", 0x811220, 32, 0xea6f860b, &nTSWorld::cWorldPoolAdapters::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
