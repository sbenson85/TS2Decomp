#include "cas/cTSTextureOverlayEntry.h"
#include "hook/hooks.h"

// nTSCASCore::cTSTextureOverlayEntry (standalone shape): ctor 0xb727f0 and dtor 0xb72e30 are hooked via
// placement-new / direct-dtor adapters so the factory (0xb76970) constructs every instance with our compiler-emitted
// 4-face vtables. All own virtual slots, adjustor thunks, and texture-overlay-only helpers (0xb7bdc0, 0xb7bdf1,
// 0xb7bdf9, 0xb7be01, 0xb79a10, 0xb81020, 0xb731a0, 0xb76860, 0xb817a0) are referenced only by unused game vtables or
// our own methods and are trapped under the ctor hook.
namespace {
using A = nTSCASCore::cTSTextureOverlayEntryAdapters;
const HookSpec kHooks[] = {
    {"nTSCASCore_cTSTextureOverlayEntry_Ctor", 0xb727f0, 32, 0xe2d9fbb2, reinterpret_cast<void *>(&A::Construct)},
    {"nTSCASCore_cTSTextureOverlayEntry_Dtor", 0xb72e30, 32, 0xfe9b59c5, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);
} // namespace
