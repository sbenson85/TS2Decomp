// Hooks for nTSSG::cRoofManager (src/sg/cRoofManager.cpp), lane 261208x: the standalone shape, as cAwningManager. The
// factory (0x313030, registered by address with the COM director) and the constructor (0x3115a0, called only by the
// factory) build our class, so every manager carries our vtables.
#include "hook/hooks.h"
#include "sg/cRoofManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cRoofManager_Construct", 0x3115a0, 32, 0x1500b8bc, reinterpret_cast<void *>(&nTSSG::cRoofManagerAdapters::Construct)},
    {"nTSSG_cRoofManager_Create", 0x313030, 32, 0xf69ba2f1, reinterpret_cast<void *>(&nTSSG::cRoofManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
