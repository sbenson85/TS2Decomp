#include "hook/hooks.h"
#include "ts/cTSPersistResourceFactoryNeighborGeneticDataTable.h"

// Standalone shape (docs/standalone-shape.md): the game creates the factory only through 0x4f0f90 (registered by address in
// the cTSSimCOMDirector constructor), so this hook gives every factory our vtable. The other functions are reached only
// through the game's vtable: trapped under this hook ("in_effect": "callers").
namespace {

// 37 bytes, referenced only by address, so not in db/functions.jsonl: CRC computed by hand (hookcrc.py checks it).
const HookSpec kHooks[] = {
    {"cTSPersistResourceFactoryNeighborGeneticDataTable_Create", 0x4f0f90, 32, 0x559b7989, reinterpret_cast<void *>(&cTSPersistResourceFactoryNeighborGeneticDataTable::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
