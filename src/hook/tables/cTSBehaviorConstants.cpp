#include "hook/hooks.h"
#include "simantics/cTSBehaviorConstants.h"

namespace {

// Standalone shape (lane 261219p): Create builds our class (the only creation site, so the class's switch). The game's vtables
// 0xdc90f4 / 0xdc9138 are stored by the original factory alone, so with this hook in no object carries them: the slot bodies
// have no entries and are trapped under Hooks.cTSBehaviorConstants_Create=1 ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cTSBehaviorConstants_Create", 0x469ef0, 32, 0xfda68083, reinterpret_cast<void *>(&cTSBehaviorConstants::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
