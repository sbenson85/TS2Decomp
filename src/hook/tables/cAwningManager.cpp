// Hooks for nTSSG::cAwningManager (src/sg/cAwningManager.cpp), lane 261207g: the standalone shape. The factory
// (0x334310, registered by address with the COM director) and the constructor (0x3335a0, called only by the factory)
// build our class, so every manager carries our vtables; its slots, helpers and destructors are reached through those.
#include "hook/hooks.h"
#include "sg/cAwningManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cAwningManager_Construct", 0x3335a0, 32, 0x7491bb4b, reinterpret_cast<void *>(&nTSSG::cAwningManagerAdapters::Construct)},
    {"nTSSG_cAwningManager_Create", 0x334310, 32, 0x0a4f63cc, reinterpret_cast<void *>(&nTSSG::cAwningManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
