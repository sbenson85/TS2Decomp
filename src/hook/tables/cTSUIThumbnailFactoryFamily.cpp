#include "hook/hooks.h"
#include "ui/cTSUIThumbnailFactoryFamily.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUIThumbnailFactoryFamily_Create", 0x730850, 32, 0x56bea0db, reinterpret_cast<void *>(&cTSUIThumbnailFactoryFamily::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
