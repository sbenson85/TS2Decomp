#include "hook/hooks.h"
#include "rz/StaticGetters.h"

namespace {

// 0x14491b, 0x144897, 0x1adffa and 0x1ae048 moved to COMDirectors (lane EO: the directors in the standalone shape).
const HookSpec kHooks[] = {
    {"StaticGetters_GetDirectorFramework", 0x1ae18d, 12, 0x38ca2de4, reinterpret_cast<void *>(&GZCOM)},
    {"StaticGetters_AcquireWorldDBRef", 0x20dd6f, 32, 0x761338c7, reinterpret_cast<void *>(&AcquireWorldDBRef)},
    {"StaticGetters_GetWorldDB", 0x20e0b2, 32, 0xf042e846, reinterpret_cast<void *>(&GetWorldDB)},
    {"StaticGetters_GetWallPartitions", 0x20de97, 30, 0x8c8be451, reinterpret_cast<void *>(&GetWallPartitions)},
};
REGISTER_HOOKS(kHooks);

} // namespace
