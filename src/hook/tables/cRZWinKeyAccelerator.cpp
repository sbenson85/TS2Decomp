// cRZWinKeyAccelerator (src/ui/cRZWinKeyAccelerator.h) and cRZWinKeyAcceleratorRes (src/ui/cRZWinKeyAcceleratorRes.h).
//
// - cRZWinKeyAccelerator: hooking COM factory 0x92f7ac to Create() puts our compiler vtable on every live instance,
//   making the original constructor (0x96ef85), destructor (0x96efa6), DeleteSelf (0x96efd5), and all 15 own vtable
//   slots unreachable (trapped via traps.py).
// - cGZWinKeyAcceleratorResFactory: hooking the COM factory 0x9b3190 to Create() puts our table on every instance, so
//   slots 9-11 (0x9bd3c0, 0x9bd6f0, 0x9beb10) are trapped via callers.
// - cRZWinKeyAcceleratorRes: made by that factory's CreateResource; its own slot bodies and +4 adjustor thunks are still
//   hooked to qualified adapters; ReadLine (0x9bd4c0) is only called by Read (0x9bd720) and is trapped via callers.
#include "hook/hooks.h"
#include "ui/cGZWinKeyAcceleratorResFactory.h"
#include "ui/cRZWinKeyAccelerator.h"
#include "ui/cRZWinKeyAcceleratorRes.h"

namespace {

using ResA = cRZWinKeyAcceleratorResAdapters;

const HookSpec kHooks[] = {
    {"cRZWinKeyAccelerator_Create", 0x92f7ac, 22, 0x3236b34f,
     reinterpret_cast<void *>(&cRZWinKeyAccelerator::Create)},
    {"cRZWinKeyAcceleratorRes_QueryInterface", 0x9bd640, 32, 0x846d7a71,
     reinterpret_cast<void *>(&ResA::QueryInterface)},
    {"cRZWinKeyAcceleratorRes_Resource_QueryInterface", 0x9bd667, 8, 0x0eada1c2,
     reinterpret_cast<void *>(&ResA::FaceQueryInterface)},
    {"cRZWinKeyAcceleratorRes_RegisterResources", 0x9bd670, 32, 0xfe560a90,
     reinterpret_cast<void *>(&ResA::RegisterResources)},
    {"cRZWinKeyAcceleratorRes_Read", 0x9bd720, 32, 0x5ad1b8ef,
     reinterpret_cast<void *>(&ResA::Read)},
    {"cRZWinKeyAcceleratorRes_GetClassName", 0x9bd490, 19, 0x862979e7,
     reinterpret_cast<void *>(&ResA::GetClassName)},
    {"cRZWinKeyAcceleratorRes_DeletingDestructor", 0x9bd380, 32, 0x10167f2b,
     reinterpret_cast<void *>(&ResA::DeletingDestructor)},
    {"cRZWinKeyAcceleratorRes_Resource_DeletingDestructor", 0x9bd36f, 8, 0xedf316a6,
     reinterpret_cast<void *>(&ResA::FaceDeletingDestructor)},
    {"cGZWinKeyAcceleratorResFactory_Create", 0x9b3190, 32, 0x57f09d8b,
     reinterpret_cast<void *>(&cGZWinKeyAcceleratorResFactory::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
