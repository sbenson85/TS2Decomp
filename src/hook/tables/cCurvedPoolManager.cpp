// Hooks for nTSSG::cCurvedPoolManager (src/sg/cCurvedPoolManager.cpp), lane 261207b: the standalone shape. The factory
// (0x32b8d0, registered by address with the COM director) and the constructor (0x32a960, called only by the factory)
// build our class, so every manager carries our vtables; its slots, helpers and destructors are reached only through
// those.
#include "hook/hooks.h"
#include "sg/cCurvedPoolManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cCurvedPoolManager_Construct", 0x32a960, 32, 0x1b2082ce, reinterpret_cast<void *>(&nTSSG::cCurvedPoolManagerAdapters::Construct)},
    {"nTSSG_cCurvedPoolManager_CreateWall", 0x32ae20, 32, 0xce559d29, reinterpret_cast<void *>(&nTSSG::cCurvedPoolManagerAdapters::CreateWall)},
    {"nTSSG_cCurvedPoolManager_Create", 0x32b8d0, 32, 0xbef64b0c, reinterpret_cast<void *>(&nTSSG::cCurvedPoolManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
