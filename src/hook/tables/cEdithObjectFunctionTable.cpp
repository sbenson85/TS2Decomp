#include "hook/hooks.h"
#include "ts/cEdithObjectFunctionTable.h"

namespace {

// Standalone shape (lane 261219p): Create builds our class (the only creation site, so the class's switch). The game's vtables
// 0xdc4b78 / 0xdc4bac are stored by the original factory alone, so with this hook in no table carries them: the slot bodies
// (and the function-element slots, since elements live by value in the table) have no entries and are trapped under
// Hooks.cEdithObjectFunctionTable_Create=1 ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cEdithObjectFunctionTable_Create", 0x437bc0, 32, 0x2ff894bd, reinterpret_cast<void *>(&cEdithObjectFunctionTable::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
