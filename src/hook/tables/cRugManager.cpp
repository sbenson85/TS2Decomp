// Hooks for nTSSG::cRugManager (src/sg/cRugManager.cpp), lane 261207a: the standalone shape. The factory (0x319290,
// registered by address with the COM director) and the constructor (0x318830, called only by the factory) build our
// class, so every manager carries our vtables; its slots, helpers and destructors are reached only through those.
#include "hook/hooks.h"
#include "sg/cRugManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cRugManager_Construct", 0x318830, 32, 0x5738861e, reinterpret_cast<void *>(&nTSSG::cRugManagerAdapters::Construct)},
    {"nTSSG_cRugManager_Create", 0x319290, 32, 0xc4d96720, reinterpret_cast<void *>(&nTSSG::cRugManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
