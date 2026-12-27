#include "hook/hooks.h"
#include "ts/cTSLoadLotController.h"

namespace {

using A = cTSLoadLotControllerAdapters;

// cTSLoadLotController (0x90 bytes, vtable 0xe99f1c). The constructor 0xc423c9 is hooked so every controller built
// by the game carries our vtable; non-folded vtable slots are hooked here. Internal methods (~cTSLoadLotController
// 0xc42483, Step 0xc42992, StartLoadLot 0xc44b8c) are retired behind in_effect: "callers" + trap_table.cpp.
// Folded slots (QueryInterface 0xc3e271, AddRef 0x148fb0, Release 0x2c1150, Init 0xc3de9a) are never hooked.
const HookSpec kHooks[] = {
    {"cTSLoadLotController_Construct", 0xc423c9, 32, 0x78ab339e, reinterpret_cast<void *>(&A::Construct)},
    {"cTSLoadLotController_DeletingDestructor", 0xc42608, 32, 0x1a8cddcd,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSLoadLotController_DoMessage", 0xc42b90, 32, 0xaffe6ea2, reinterpret_cast<void *>(&A::DoMessage)},
    {"cTSLoadLotController_Shutdown", 0xc44ae0, 32, 0x6379bbeb, reinterpret_cast<void *>(&A::Shutdown)},
};
REGISTER_HOOKS(kHooks);

} // namespace
