#include "hook/hooks.h"
#include "ts/cTSLoadNeighborhoodController.h"

namespace {

using A = cTSLoadNeighborhoodControllerAdapters;

// cTSLoadNeighborhoodController (0x4c bytes, vtable 0xe9a05c). The constructor 0xc46be5 is hooked, so every controller
// the game builds carries our vtable. ApplyNeighborhoodWeather 0xc49442 is hooked because the unreplaced 0xc3671c also
// calls it. Everything else is reached only through our vtable or our own calls and is retired behind
// in_effect: "callers" (trap_table.cpp). The folded vtable slots (QueryInterface 0xc3e271, AddRef 0x148fb0,
// Release 0x2c1150, Init 0xc3de9a, Shutdown 0xc3fcfc) are shared with other classes and are never hooked.
const HookSpec kHooks[] = {
    {"cTSLoadNeighborhoodController_Construct", 0xc46be5, 32, 0xf64af2b0, reinterpret_cast<void *>(&A::Construct)},
    {"cTSLoadNeighborhoodController_ApplyNeighborhoodWeather", 0xc49442, 32, 0x6511b29e,
     reinterpret_cast<void *>(&cTSLoadNeighborhoodController::ApplyNeighborhoodWeather)},
};
REGISTER_HOOKS(kHooks);

} // namespace
