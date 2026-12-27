// Hooks for nTSSG::cFenceManager (src/sg/cFenceManager.cpp), lanes 261211r + 261211t (WL-F2): standalone shape.
// The factory (0x307bb0, registered by address with the COM director) and constructor (0x3049f0, called only by the
// factory) build our class so every manager carries our vtables; all slots, helpers, destructors, and
// cFenceDataExtension instances are reached through those. The class id getter (0x307c10) is hooked directly.
#include "hook/hooks.h"
#include "sg/cFenceManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cFenceManager_cFenceManager", 0x3049f0, 32, 0xbe7d2479,
     reinterpret_cast<void *>(&nTSSG::cFenceManagerAdapters::Construct)},
    {"nTSSG_cFenceManager_Create", 0x307bb0, 32, 0x80233701, reinterpret_cast<void *>(&nTSSG::cFenceManager::Create)},
    {"nTSSG_cFenceManager_ClassId", 0x307c10, 6, 0x64ee1dac, reinterpret_cast<void *>(&nTSSG::FenceManagerClassId)},
};
REGISTER_HOOKS(kHooks);

} // namespace
