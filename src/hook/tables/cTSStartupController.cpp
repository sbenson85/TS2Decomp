#include "hook/hooks.h"
#include "ts/cTSStartupController.h"

namespace {

using A = cTSStartupControllerAdapters;

// cTSStartupController (0x110 bytes, vtable 0xe99bb4). The game builds it only at 0xc39589 through this constructor, so
// every controller carries our vtable: DoMessage 0xc3db7c, the destructors 0xc3d2f4 / 0xc3d1d9, Start 0xc4218a and Step
// 0xc3d316 are reached through it alone and are trapped instead of hooked, and so are the state machine 0xc3fd0a, which only
// Step calls, and its content steps with cManifestXMLHandler. The other slots are folded bodies.
const HookSpec kHooks[] = {
    {"cTSStartupController_Construct", 0xc3d078, 32, 0x2c0cf292, reinterpret_cast<void *>(&A::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
