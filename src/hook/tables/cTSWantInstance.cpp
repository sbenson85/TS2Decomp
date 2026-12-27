#include "hook/hooks.h"
#include "ts/cTSWantInstance.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWantInstance_cTSWantInstance_params", 0x54e2b0, 32, 0x1a28c2f1, reinterpret_cast<void *>(&cTSWantInstanceAdapters::ConstructParams)},
    {"cTSWantInstance_cTSWantInstance_clone", 0x54e3c0, 32, 0xb0e39447, reinterpret_cast<void *>(&cTSWantInstanceAdapters::ConstructClone)},
    {"cTSWantInstance_cTSWantInstance", 0x54e490, 32, 0x4e7ca198, reinterpret_cast<void *>(&cTSWantInstanceAdapters::ConstructDefault)},
    {"cTSWantInstance_Allocate", 0x54e570, 32, 0x0aeced7c, reinterpret_cast<void *>(&cTSWantInstanceAdapters::Allocate)},
    {"WantGetSkillDisplayName", 0x496af0, 32, 0x5462fe63, reinterpret_cast<void *>(&WantGetSkillDisplayName)},
    {"cTSWantInstance_operator_delete", 0x54e5a0, 32, 0xe1639bd8, reinterpret_cast<void *>(&cTSWantInstance::operator delete)},
};
REGISTER_HOOKS(kHooks);

} // namespace
