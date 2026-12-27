// cTSObjectGroup (lane 261218za, src/ts/cTSObjectGroup.h): hook the constructor 0x5499b0 so objects built by
// cEdithObjectModule (0x4266a0, 0x42a770) carry our compiler vtable; all other slots are vtable-only and trapped.
#include "hook/hooks.h"
#include "ts/cTSObjectGroup.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSObjectGroup_Construct", 0x5499b0, 32, 0x3a966c69, reinterpret_cast<void *>(&cTSObjectGroupAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
