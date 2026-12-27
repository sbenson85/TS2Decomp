#include "cas/cTSSkinToneEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSSkinToneEntry (standalone shape): ctor 0xb72790 and dtor 0xb72db0 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted 4-face vtables.
// All own virtual slots and adjustor thunks (0xb7bd70, 0xb7bda1, 0xb7bda9, 0xb7bdb1, 0xb798f0, 0xb80f60, 0xb73170,
// 0xb767e0) are referenced only by unused game vtables and are trapped under the ctor hook.
namespace {
using A = nTSCASCore::cTSSkinToneEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSSkinToneEntry_Ctor", 0xb72790, 32, 0x5225fb52, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSSkinToneEntry_Dtor", 0xb72db0, 32, 0xce69c734, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);
} // namespace
