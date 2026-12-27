#include "cas/cTSSkinFactory.h"
#include "hook/hooks.h"

// nTSCASCore::cTSSkinEntryFactory: slots 4 (CreateInstanceByType), 5 (Read) and 6 (Write). Its other slots are bodies the
// linker folded across unrelated classes (not hooked): with cTSSkinCatalog::Init ours, every factory has our vtables.
namespace {
using A = nTSCASCore::cTSSkinEntryFactoryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSSkinEntryFactory_CreateInstance_2", 0xb76970, 32, 0x9baf5b02,
     reinterpret_cast<void *>(&A::CreateInstanceByType)},
    {"nTSCASCore_cTSSkinEntryFactory_Read", 0xb7e360, 32, 0xcd7bfdbd, reinterpret_cast<void *>(&A::Read)},
    {"nTSCASCore_cTSSkinEntryFactory_Write", 0xb821d0, 32, 0x4dcaee17, reinterpret_cast<void *>(&A::Write)},
};
REGISTER_HOOKS(kHooks);
} // namespace
