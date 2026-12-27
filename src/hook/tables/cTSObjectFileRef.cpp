#include "hook/hooks.h"
#include "ts/cTSObjectFileRef.h"

namespace {

// cTSObjectFileRef (lane 261213m): the COM director's factory is ours, so every file reference the game makes is our
// class with our vtable; the slots of the image's table (0xda6d14) and the helpers only they call (the listing read,
// the directory cache's Forget) are in effect through it.
const HookSpec kHooks[] = {
    {"cTSObjectFileRef_Create", 0x1f2a00, 32, 0x08bd355e, reinterpret_cast<void *>(&cTSObjectFileRef::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
