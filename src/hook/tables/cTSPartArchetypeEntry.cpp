#include "cas/cTSPartArchetypeEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSPartArchetypeEntry (standalone shape): ctor 0xb71f60 and dtor 0xb729c0 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted 4-face vtables.
// All own virtual slots and adjustor thunks (0xb7ba40, 0xb7ba71, 0xb7ba79, 0xb7ba81, 0xb77cd0, 0xb7f2a0, 0xb72fe0,
// 0xb760d0) are referenced only by unused game vtables and are trapped under the ctor/dtor hooks.
namespace {
using A = nTSCASCore::cTSPartArchetypeEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSPartArchetypeEntry_Ctor", 0xb71f60, 32, 0xbbf6a598, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSPartArchetypeEntry_Dtor", 0xb729c0, 32, 0xe2769160, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);
} // namespace
