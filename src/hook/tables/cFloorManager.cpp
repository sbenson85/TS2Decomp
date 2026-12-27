// Hooks for nTSSG::cFloorManager (src/sg/cFloorManager.cpp), lane 261209b: the standalone shape. The factory
// (0x30ef90, registered by address with the COM director) and the constructor (0x30db70, called only by the factory)
// build our class, so every manager carries our vtables; its slots, helpers and destructors are reached through those.
// The class id getter (0x30eff0) is hooked on its own: it is called directly by the COM registration.
#include "hook/hooks.h"
#include "sg/cFloorManager.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cFloorManager_Construct", 0x30db70, 32, 0x52de58bf, reinterpret_cast<void *>(&nTSSG::cFloorManagerAdapters::Construct)},
    {"nTSSG_cFloorManager_Create", 0x30ef90, 32, 0xa25537ad, reinterpret_cast<void *>(&nTSSG::cFloorManager::Create)},
    {"nTSSG_cFloorManager_ClassId", 0x30eff0, 6, 0xea8890ef, reinterpret_cast<void *>(&nTSSG::FloorManagerClassId)},
    {"nTSSG_SetReflectionFloorsEnabled", 0x3adf40, 32, 0x1b8e65ae, reinterpret_cast<void *>(&nTSSG::SetReflectionFloorsEnabled)},
    {"nTSSG_ConfigureReflectionFloors", 0x3adf80, 32, 0xe55c4b58, reinterpret_cast<void *>(&nTSSG::ConfigureReflectionFloors)},
};
REGISTER_HOOKS(kHooks);

} // namespace
