// The shared cheats (src/ts/TSCheatCommon.h): the two functions that register them. The commands they make carry our
// vtables, so their slots are reached only through those.
#include "hook/hooks.h"
#include "ts/TSCheatCommon.h"

namespace {

const HookSpec kHooks[] = {
    {"RegisterCommonCheats", 0xcaf930, 32, 0x3ae29c14, reinterpret_cast<void *>(&RegisterCommonCheats)},
    {"RegisterMetricsCheats", 0xcafe80, 32, 0x3d8da5ff, reinterpret_cast<void *>(&RegisterMetricsCheats)},
};
REGISTER_HOOKS(kHooks);

} // namespace
