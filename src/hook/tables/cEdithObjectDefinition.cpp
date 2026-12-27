#include "hook/hooks.h"
#include "ts/cEdithObjectDefinition.h"

// Standalone shape (docs/standalone-shape.md): the game makes every object definition through the persist factory 0x416180, so
// that hook puts our vtables in every one of them; the other bodies have no entry of their own ("in_effect": "callers").
namespace {

const HookSpec kHooks[] = {
    {"cTSPersistObjectDefinition_Create", 0x416180, 32, 0xc9605e4c,
     reinterpret_cast<void *>(&cTSPersistObjectDefinition::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
