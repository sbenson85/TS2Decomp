// Hooks for cTSCommonPoolWater (src/sg/cTSCommonPoolWater.cpp), lane 261127t: the standalone shape. The factory (0xcbd760,
// registered by address with the common COM director) and the constructor (0xcbb810, called only by the factory) build
// our class, so every pool water carries our vtables; its slots, QueryInterface, DoMessage, the helpers and the
// destructors are reached only through those (in effect through callers, trapped by tools/callers.py --write-traps).
#include "hook/hooks.h"
#include "sg/cTSCommonPoolWater.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSCommonPoolWater_Construct", 0xcbb810, 32, 0x298a6a42, reinterpret_cast<void *>(&cTSCommonPoolWaterAdapters::Construct)},
    {"cTSCommonPoolWater_Create", 0xcbd760, 32, 0x7b48862b, reinterpret_cast<void *>(&cTSCommonPoolWater::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
