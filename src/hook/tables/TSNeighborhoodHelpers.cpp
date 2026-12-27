#include "hook/hooks.h"
#include "ts/TSNeighborhoodHelpers.h"

namespace {

// Lane 261216l: neighbourhood load-stack leaf helpers (__cdecl).
const HookSpec kHooks[] = {
    {"ForgetVisitedNeighborhood", 0x4a5570, 32, 0x9cb5f008, reinterpret_cast<void *>(&ForgetVisitedNeighborhood)},
    {"RemoveUnknownGroupResources", 0x4eaa70, 32, 0x12264fba,
     reinterpret_cast<void *>(&RemoveUnknownGroupResources)},
    {"GetLotBusinessInfo", 0x54c930, 32, 0xc85e4dc6, reinterpret_cast<void *>(&GetLotBusinessInfo)},
    {"ComputeBusinessLotValue", 0x54ca20, 32, 0x24030578, reinterpret_cast<void *>(&ComputeBusinessLotValue)},
};
REGISTER_HOOKS(kHooks);

} // namespace
