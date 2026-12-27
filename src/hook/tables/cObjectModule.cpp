#include "hook/hooks.h"
#include "sg/cObjectModule.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cObjectModule_Create", 0x289680, 32, 0x74fc9d7b, &nTSSG::cObjectModuleAdapters::Create},
    {"nTSSG_cObjectModule_Construct", 0x288ca0, 32, 0x78e09710, const_cast<uint8_t *>(&nTSSG::L261123t_cObjectModule_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
