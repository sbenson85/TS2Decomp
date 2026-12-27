#include "hook/hooks.h"
#include "ts/cTSProductInfo.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSProductInfo_RunningProduct", 0xb39350, 6, 0x18b61d83, reinterpret_cast<void *>(&cTSProductInfo::RunningProduct)},
    {"cTSProductInfo_RunningProductMask", 0xb39360, 6, 0x46b277df,
     reinterpret_cast<void *>(&cTSProductInfo::RunningProductMask)},
};
REGISTER_HOOKS(kHooks);

} // namespace
