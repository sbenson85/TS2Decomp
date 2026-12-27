#include "cas/cTSPartNeutralEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSPartNeutralEntry (standalone shape): ctor 0xb72150 and dtor 0xb72a90 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted 4-face vtables.
// All own virtual slots and adjustor thunks (0xb7bb40, 0xb7bb71, 0xb7bb79, 0xb7bb81, 0xb78700, 0xb73070, 0xb76360) are
// referenced only by unused game vtables and are trapped under the ctor hook. Shared ReadFromPropertySet (0xb7fd40) is
// trapped under both this ctor hook and cTSPartRegionMaskEntry's ctor hook.
namespace {
using A = nTSCASCore::cTSPartNeutralEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSPartNeutralEntry_Ctor", 0xb72150, 32, 0x5a6130cb, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSPartNeutralEntry_Dtor", 0xb72a90, 32, 0x190a0378, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);
} // namespace
