// The Create-a-Sim thumbnail factory's descriptions of pictures (src/ui/cTSUIThumbnailFactoryCASContext.h). Only the COM
// director's factory function is called by code of the game's; everything else is reached through the objects it makes and
// their vtable, which is ours.
#include "hook/hooks.h"
#include "ui/cTSUIThumbnailFactoryCASContext.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUIThumbnailFactoryCASContext_Create", 0x739656, 32, 0xff80862b,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryCASContext::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
