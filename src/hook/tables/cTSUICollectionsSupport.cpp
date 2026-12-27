#include "hook/hooks.h"
#include "ui/cTSUICollectionsSupport.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a0721128", 0x721128, 32, 0x81d6ec7a, reinterpret_cast<void *>(&cTSUICollectionsSupportAdapters::Create)},
    {"FUN_a072079e", 0x72079e, 32, 0xf63ecdcf,
     reinterpret_cast<void *>(&cTSUICollectionsSupportAdapters::CompareFragmentPtrs)},
    {"FUN_a0720eac", 0x720eac, 32, 0x621fb811, reinterpret_cast<void *>(&cTSUICollectionsSupport::CompareLayerTypes)},
};
REGISTER_HOOKS(kHooks);

} // namespace
