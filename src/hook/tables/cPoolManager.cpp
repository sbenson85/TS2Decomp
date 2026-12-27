// Hooks for nTSSG::cPoolManager (src/sg/cPoolManager.cpp), lane 261207h: the factory (0x30c060, registered by address
// with the COM director) and the constructor build our class, so every manager and filter carries our vtables.
#include "hook/hooks.h"
#include "sg/cPoolManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cPoolManager_Construct", 0x30ba30, 32, 0xc4806439, reinterpret_cast<void *>(&nTSSG::cPoolManagerAdapters::Construct)},
    {"nTSSG_cPoolManager_Create", 0x30c060, 32, 0x29cd7b7b, reinterpret_cast<void *>(&nTSSG::cPoolManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
