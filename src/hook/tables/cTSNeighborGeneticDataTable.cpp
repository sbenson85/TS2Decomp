#include "hook/hooks.h"
#include "ts/cTSNeighborGeneticDataTable.h"

// Standalone shape: the game creates every table through Create (registered with the COM director) or the constructor (the
// persist resource factory), so these two hooks give every table our vtables. The slots are reached only through those and
// have no entry ("in_effect": "callers", trapped); GetGZCLSID is also called directly, by the COM director's constructor.
namespace {
using A = cTSNeighborGeneticDataTableAdapters;

const HookSpec kHooks[] = {
    {"cTSNeighborGeneticDataTable_Create", 0x4f0f30, 32, 0x62cdc1e0, reinterpret_cast<void *>(&cTSNeighborGeneticDataTable::Create)},
    {"cTSNeighborGeneticDataTable_Construct", 0x4f0ac0, 32, 0x8376b845, reinterpret_cast<void *>(&A::Construct)},
    {"cTSNeighborGeneticDataTable_GetGZCLSID", 0x4f0fc0, 6, 0xd67efa07, reinterpret_cast<void *>(&A::GetGZCLSID)},
};
REGISTER_HOOKS(kHooks);
} // namespace
