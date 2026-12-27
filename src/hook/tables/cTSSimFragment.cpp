#include "hook/hooks.h"
#include "cas/cTSSimFragment.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSCASCore_cTSSimFragment_Create", 0xb8b2f0, 32, 0x31f57ae3, &nTSCASCore::cTSSimFragment::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
