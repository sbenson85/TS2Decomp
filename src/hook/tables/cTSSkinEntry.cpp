#include "cas/cTSSkinEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSSkinEntry (standalone shape): ctor 0xb72640 and dtor 0xb72d10 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) and unreplaced callers (0x71383e, 0xb9ac90, 0xba3e40) construct
// every instance with our compiler-emitted 4-face vtables. Non-virtual helpers with unreplaced callers
// (AddMaterialOverride 0xb73ff0, SetCategory 0xb81790, SetResourceKey 0xb81a90) are hooked directly. All own virtual
// slots and adjustor thunks (0xb7bcc0, 0xb7bcf1, 0xb7bcf9, 0xb7bd01, 0xb78fd0, 0xb80400, 0xb73120, 0xb76570,
// 0xb7af80, 0xb7aae0) are referenced only by unused game vtables and are trapped under the ctor hook.
namespace {
using A = nTSCASCore::cTSSkinEntryAdapters;
using C = nTSCASCore::cTSSkinEntry;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSSkinEntry_Ctor", 0xb72640, 32, 0x3a7c2aa7, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSSkinEntry_Dtor", 0xb72d10, 32, 0x13516873, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSCASCore_cTSSkinEntry_AddMaterialOverride", 0xb73ff0, 32, 0x63a0640d, MemberAddress<&C::AddMaterialOverride>()},
    {"nTSCASCore_cTSSkinEntry_SetCategory", 0xb81790, 15, 0xfa37f2c4, MemberAddress<&C::SetCategory>()},
    {"nTSCASCore_cTSSkinEntry_SetResourceKey", 0xb81a90, 17, 0x5bf9eac5, MemberAddress<&C::SetResourceKey>()},
};
REGISTER_HOOKS(kHooks);
} // namespace
