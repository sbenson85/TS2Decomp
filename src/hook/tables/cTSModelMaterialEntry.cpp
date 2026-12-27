// Hooks for cTSMaterialBase + cTSModelMaterialEntry (src/cas/cTSMaterialBase.cpp, src/cas/cTSModelMaterialEntry.cpp).
// cTSModelMaterialEntryFactory::CreateInstanceByType (0xd05df0) is the sole creation site of cTSModelMaterialEntry
// (and cTSMaterialBase), so hooking it puts our compiler-emitted vtables on every live instance. All constructors,
// destructors, virtual slots, and own setters are in effect through callers and trapped under this hook.
#include "hook/hooks.h"
#include "cas/cTSModelMaterialEntryFactory.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSModelMaterialEntryFactory_CreateInstanceByType", 0xd05df0, 32, 0x70df3c9f,
     reinterpret_cast<void *>(&cTSModelMaterialEntryFactoryAdapters::CreateInstanceByType)},
};
REGISTER_HOOKS(kHooks);

} // namespace
