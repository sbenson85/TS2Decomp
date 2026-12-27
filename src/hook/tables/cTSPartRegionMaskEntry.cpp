#include "cas/cTSPartRegionMaskEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSPartRegionMaskEntry (standalone shape): ctor 0xb721c0 and dtor 0xb72ab0 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted 4-face vtables.
// All own virtual slots and adjustor thunks (0xb7bb90, 0xb7bbc1, 0xb7bbc9, 0xb7bbd1, 0xb78820, 0xb730a0, 0xb763e0) are
// referenced only by unused game vtables and are trapped under the ctor hook. Shared ReadFromPropertySet (0xb7fd40) is
// trapped under both cTSPartNeutralEntry's ctor hook and this ctor hook.
namespace {
using A = nTSCASCore::cTSPartRegionMaskEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSPartRegionMaskEntry_Ctor", 0xb721c0, 32, 0xbb139e28, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSPartRegionMaskEntry_Dtor", 0xb72ab0, 32, 0x2498c9bb, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);
} // namespace
