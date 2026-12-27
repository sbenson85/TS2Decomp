#include "cas/cTSPartBodyOptionEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSPartBodyOptionEntry (standalone shape): ctor 0xb71ff0 and dtor 0xb729e0 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted 4-face vtables.
// All own virtual slots and adjustor thunks (0xb7ba90, 0xb7bad8, 0xb7bae0, 0xb7bae8, 0xb77e60, 0xb7f4c0, 0xb73010,
// 0xb76160) are referenced only by unused game vtables and are trapped under the ctor/dtor hooks.
namespace {
using A = nTSCASCore::cTSPartBodyOptionEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSPartBodyOptionEntry_Ctor", 0xb71ff0, 32, 0x0fbe350d, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSPartBodyOptionEntry_Dtor", 0xb729e0, 32, 0x9940ac33, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);
} // namespace
