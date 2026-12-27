#include "hook/hooks.h"
#include "ui/cTSMainToolbar.h"

namespace {

// The creator is the class's switch: registered by address by the cTSUICOMDirector constructor, the only place the game
// makes one; the constructor (its only caller) is hooked too. With them on every toolbar carries our vtables; the slots,
// the helpers and the destructor have no entry: only the game's vtables and each other reach their originals, trapped under
// Hooks.cTSMainToolbar_Construct=1 ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cTSMainToolbar_Create", 0x61e0e9, 32, 0x9f887161, reinterpret_cast<void *>(&cTSMainToolbar::Create)},
    {"cTSMainToolbar_Construct", 0x619068, 32, 0x8a1cc189, reinterpret_cast<void *>(&cTSMainToolbarAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
