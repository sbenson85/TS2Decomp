// The Create-a-Sim thumbnail factory (src/ui/cTSUIThumbnailFactoryCAS.h). Only the COM director's factory function is
// called by code of the game's; everything else is reached through the objects it makes and their vtables, which are ours.
#include "hook/hooks.h"
#include "ui/cTSUIThumbnailFactoryCAS.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUIThumbnailFactoryCAS_Create", 0x739616, 32, 0x13cdaa5d, reinterpret_cast<void *>(&cTSUIThumbnailFactoryCAS::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
