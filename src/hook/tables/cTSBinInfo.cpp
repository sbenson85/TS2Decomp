#include "hook/hooks.h"
#include "cas/cTSBinInfo.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSCASCore_cTSBinInfo_Create", 0xb8b2d0, 32, 0xb5868e1a, &nTSCASCore::cTSBinInfo::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
