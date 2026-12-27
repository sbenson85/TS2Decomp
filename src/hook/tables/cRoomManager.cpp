#include "hook/hooks.h"
#include "world/cRoomManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSWorld_cRoomManager_cRoomManager", 0x80a2d0, 32, 0x97e2de19, reinterpret_cast<void *>(&nTSWorld::cRoomManagerAdapters::Construct)},
    {"nTSWorld_cRoomManager_Create", 0x80b820, 32, 0x0978216a, reinterpret_cast<void *>(&nTSWorld::cRoomManager::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
