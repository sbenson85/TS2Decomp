#include "cas/cTSSkinMaterialOverride.h"
#include "hook/hooks.h"

// nTSCASCore::cTSSkinMaterialOverride (standalone shape): ctor 0xb72730 and dtor 0xb72d50 are hooked via placement-new
// / direct-dtor adapters so every instance in the game carries our compiler-emitted vtable. CopyFrom (0xb76790) and
// SetSubset (0xb81cf0) remain hooked for unreplaced CAS/material callers. All own virtual slots (0xb7bd40, 0xb740d0,
// 0xb81510, 0xb73150) are referenced only by the unused game vtable 0xe89b78 and are trapped under the ctor/dtor hooks.
namespace {
using nTSCASCore::cTSSkinMaterialOverride;
using A = nTSCASCore::cTSSkinMaterialOverrideAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSSkinMaterialOverride_Ctor", 0xb72730, 32, 0x8ec4f038, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSSkinMaterialOverride_Dtor", 0xb72d50, 32, 0x8307929a, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSCASCore_cTSSkinMaterialOverride_CopyFrom", 0xb76790, 32, 0x23e68ba6,
     MemberAddress<&cTSSkinMaterialOverride::CopyFrom>()},
    {"nTSCASCore_cTSSkinMaterialOverride_SetSubset", 0xb81cf0, 32, 0x298b0ab7,
     MemberAddress<&cTSSkinMaterialOverride::SetSubset>()},
};
REGISTER_HOOKS(kHooks);
} // namespace
