#include "hook/hooks.h"
#include "simantics/cTSPersistResourceFactoryTreeTable.h"

// Standalone shape (docs/standalone-shape.md): the game creates the factory only through 0x4327f0 (registered by address in the
// simulation's COM directory), so this hook gives every factory our vtable. Slots 0-3 are folded with other factories; 4-7 are
// trapped ("in_effect": "callers").
namespace {

const HookSpec kHooks[] = {
    {"cTSPersistResourceFactoryTreeTable_Create", 0x4327f0, 32, 0x8c9c3e69, reinterpret_cast<void *>(&cTSPersistResourceFactoryTreeTable::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
