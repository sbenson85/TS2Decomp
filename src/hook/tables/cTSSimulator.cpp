#include "hook/hooks.h"
#include "ts/cTSSimulator.h"

// cTSSimulator in the standalone shape (docs/standalone-shape.md): the factory 0x480870 builds our class, so the game
// reaches our slots through our own vtables and the original slot bodies, constructor and members are unreachable
// (in_effect "callers", trapped). MakeBusinessInfoKey also serves cTSNeighborhoodLots. Folded bodies shared with other
// classes are not hooked (db/status/cTSSimulator.jsonl).
namespace {

const HookSpec kHooks[] = {
    {"cTSSimulator_Create", 0x480870, 32, 0x6015fd56, reinterpret_cast<void *>(&cTSSimulator::Create)},
    {"MakeBusinessInfoKey", 0x54c9e0, 32, 0x93c3912d, reinterpret_cast<void *>(&MakeBusinessInfoKey)},
};

} // namespace

REGISTER_HOOKS(kHooks);
