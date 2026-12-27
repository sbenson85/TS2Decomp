#include "hook/hooks.h"
#include "ui/cTSWinPersonHead.h"

// The factory makes our class with our vtables: the game's own slots, constructor and destructor are reached by nothing.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinPersonHead_Create", 0x5c2686, 32, 0x6bf9a233, reinterpret_cast<void *>(&cTSWinPersonHead::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
