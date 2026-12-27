#include "hook/hooks.h"
#include "ts/cTSMemorySimulator.h"

// Standalone shape (docs/standalone-shape.md): the game makes the simulator through the factory 0x4993d0, and only its
// methods make the memory definitions and instances, so that hook puts our vtables in all three; the other bodies have no
// entry of their own ("in_effect": "callers").
namespace {

const HookSpec kHooks[] = {
    {"cTSMemorySimulator_Create", 0x4993d0, 32, 0xe1950d06, reinterpret_cast<void *>(&cTSMemorySimulator::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
