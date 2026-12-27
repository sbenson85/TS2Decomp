#include "hook/hooks.h"
#include "world/TSWorld.h"
#include "world/cWorldTerrain.h"

namespace {

// cWorldDB's QueryInterface, GetGZCLSID and slots 32 / 42 are members of nTSWorld::cWorldDB (src/world/cWorldDB.h, lane JC),
// in effect through its constructor hook.
const HookSpec kHooks[] = {
    {"nTSWorld_cWorldTerrain_QueryInterface", 0x8032e0, 32, 0x8ff0bf76, reinterpret_cast<void *>(&nTSWorld::cWorldTerrain::QueryInterfaceEntry)},
    {"nTSWorld_cWorldTerrain_GetGZCLSID", 0x801ff0, 6, 0x5b406db0, reinterpret_cast<void *>(&tsworld::WorldTerrainGetGZCLSID)},
};
REGISTER_HOOKS(kHooks);

} // namespace
