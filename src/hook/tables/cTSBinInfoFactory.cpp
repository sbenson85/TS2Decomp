#include "cas/cTSBinInfoFactory.h"
#include "hook/hooks.h"

namespace {

// nTSCASCore::cTSBinInfoFactory Read / Write / CreateInstance2 (src/cas/cTSBinInfoFactory.cpp).
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSBinInfoFactory_Read", 0xb8ddb0, 32, 0xd8e83559, &nTSCASCore::cTSBinInfoFactoryAdapters::Read},
    {"nTSCASCore_cTSBinInfoFactory_Write", 0xb90e10, 32, 0x0fc051ef, &nTSCASCore::cTSBinInfoFactoryAdapters::Write},
    {"nTSCASCore_cTSBinInfoFactory_CreateInstance2", 0xb89520, 32, 0x0a0c5304,
     &nTSCASCore::cTSBinInfoFactoryAdapters::CreateInstance2},
};
REGISTER_HOOKS(kHooks);

} // namespace
