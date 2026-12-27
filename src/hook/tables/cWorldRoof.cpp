#include "hook/hooks.h"
#include "world/cWorldRoof.h"

namespace {

// The roof layer is ours from its factory on: every slot runs through our vtables (the folded bodies at 0x20c6f0,
// 0x1674b0, 0x147d00, 0x44c530, 0x1547a0 and 0x18a7a0 only as our overrides).
const HookSpec kHooks[] = {
    {"cWorldRoof_Create", 0x80e5e0, 32, 0x70a385fc, &nTSWorld::cWorldRoofAdapters::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
