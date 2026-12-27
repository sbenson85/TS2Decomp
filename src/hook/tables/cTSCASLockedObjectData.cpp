#include "hook/hooks.h"
#include "cas/cTSCASLockedObjectData.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSCASCore_cTSCASLockedObjectData_Create", 0xcff0d0, 32, 0x6167fcd0, &nTSCASCore::cTSCASLockedObjectData::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
