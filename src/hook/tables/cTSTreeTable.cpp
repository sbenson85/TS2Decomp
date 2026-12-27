#include "hook/hooks.h"
#include "simantics/cTSTreeTable.h"

// Standalone shape (docs/standalone-shape.md): the game makes tables through 0x432820 (registered by address in the
// simulation's COM directory) and in the factory's slot 4 0x431f10 (ours with cTSPersistResourceFactoryTreeTable_Create), the
// only callers of the constructor 0x430c40. With both hooks on every table carries our vtables: the slots and the two
// helpers of WriteTo are trapped ("in_effect": "callers").
namespace {

const HookSpec kHooks[] = {
    {"cTSTreeTable_Create", 0x432820, 32, 0x094bbec9, reinterpret_cast<void *>(&cTSTreeTable::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
