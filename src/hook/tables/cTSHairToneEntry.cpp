#include "cas/cTSHairToneEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSHairToneEntry (standalone shape): ctor 0xb71db0 and dtor 0xb72900 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted 4-face vtables.
// All own virtual slots, adjustor thunks, and hair-tone-only helpers (0xb7b9a0, 0xb7b9d1, 0xb7b9d9, 0xb7b9e1,
// 0xb77070, 0xb7e600, 0xb72f80, 0xb75df0, 0xb81b80) are referenced only by unused game vtables or our own methods
// and are trapped under the ctor hook.
namespace {
using A = nTSCASCore::cTSHairToneEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSHairToneEntry_Ctor", 0xb71db0, 32, 0x99dd67fd, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSHairToneEntry_Dtor", 0xb72900, 32, 0xb4b0974d, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);
} // namespace
