#include "hook/hooks.h"
#include "ui/cScreenGrabber.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a060db06", 0x60db06, 28, 0x4f99d39a, reinterpret_cast<void *>(&nTSUI::cScreenGrabberAdapters::Construct)},
    {"nTSUI_cScreenGrabber_DestroyLocal", 0x363080, 32, 0x0b629d93,
     reinterpret_cast<void *>(&nTSUI::cScreenGrabberAdapters::DestroyViewerTextureState)},
    {"nTSUI_cScreenGrabber_Create", 0x60de08, 31, 0xa2242726, reinterpret_cast<void *>(&nTSUI::cScreenGrabber::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
