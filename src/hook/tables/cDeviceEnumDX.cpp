#include "hook/hooks.h"
#include "gz/cDeviceEnumDX.h"

// cDeviceEnumDX's classes are in effect through callers (cDeviceDX::Init constructs ours); this table holds the
// graphic service holder's constructor, which the original's CanStretchRect reaches.

namespace {

const HookSpec kHooks[] = {
    {"nGZGraphic4_cGraphicServiceHolder_Construct", 0x1773b0, 32, 0x605e4337,
     reinterpret_cast<void *>(&nGZGraphic4::cGraphicServiceHolderAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
