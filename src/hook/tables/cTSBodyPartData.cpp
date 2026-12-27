#include "hook/hooks.h"
#include "cas/cTSBodyPartData.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSCASCore_cTSBodyPartData_Create", 0xcebbc0, 32, 0xa57affc8, &nTSCASCore::cTSBodyPartData::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
