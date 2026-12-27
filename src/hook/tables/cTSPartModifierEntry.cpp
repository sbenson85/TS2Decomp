#include "cas/cTSPartModifierEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSPartModifierEntry (standalone shape): ctor 0xb72060 and dtor 0xb72a00 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted 4-face vtables.
// All own virtual slots, adjustor thunks, and modifier-only setters/helpers (0xb7baf0, 0xb7bb21, 0xb7bb29, 0xb7bb31,
// 0xb78020, 0xb7f610, 0xb73040, 0xb761f0, 0xb7a6d0, 0xb75dd0, 0xb81990, 0xb817b0, 0xb817c0, 0xb81af0, 0xb81b10,
// 0xb81b40, 0xb81b60) are referenced only by unused game vtables or our own methods and are trapped under the ctor/dtor
// hooks.
namespace {
using A = nTSCASCore::cTSPartModifierEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSPartModifierEntry_Ctor", 0xb72060, 32, 0x475d210e, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSPartModifierEntry_Dtor", 0xb72a00, 32, 0x79dc11ac, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);
} // namespace
