#include "hook/hooks.h"
#include "ts/cEdithObjectTypeAttribute.h"

namespace {

// Standalone shape (lane 261201n): Create builds our class (the only creation site, so the class's switch). The game's vtable
// 0xdc4a3c is stored by the original Create alone, so with this hook in no object carries it: the slot bodies have no entries
// and are trapped under Hooks.cEdithObjectTypeAttribute_Create=1 ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cEdithObjectTypeAttribute_Create", 0x436130, 32, 0xcd84a2aa, reinterpret_cast<void *>(&cEdithObjectTypeAttribute::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
