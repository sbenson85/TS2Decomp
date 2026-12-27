#include "cas/cTSMeshOverlayEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSMeshOverlayEntry (standalone shape): ctor 0xb71e40 and dtor 0xb72980 are hooked via placement-new /
// direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted 4-face vtables.
// FindOrAddResourceKey (0xb7ae80) is hooked for the 10 other unreplaced CAS classes that call it. All own virtual
// slots, adjustor thunks, and mesh-overlay-only setters/helpers (0xb7b9f0, 0xb7ba21, 0xb7ba29, 0xb7ba31, 0xb77240,
// 0xb7e730, 0xb72fb0, 0xb75e80, 0xb74900, 0xb82180, 0xb7af00, 0xb7af10, 0xb7af20, 0xb73f30, 0xb81780, 0xb81a50,
// 0xb81a70, 0xb81c90, 0xb81cc0) are referenced only by unused game vtables or our own methods and are trapped under
// the ctor/dtor hooks.
namespace {
using A = nTSCASCore::cTSMeshOverlayEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSMeshOverlayEntry_Ctor", 0xb71e40, 32, 0x34b1b885, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSMeshOverlayEntry_Dtor", 0xb72980, 32, 0x2c2d70f1, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSCASCore_FindOrAddResourceKey", 0xb7ae80, 32, 0xbdc2111a,
     reinterpret_cast<void *>(&nTSCASCore::FindOrAddResourceKey)},
};
REGISTER_HOOKS(kHooks);
} // namespace
