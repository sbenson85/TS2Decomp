#include "hook/hooks.h"
#include "ts/cTSNHoodOccupant.h"

namespace {

using A = cTSNHoodOccupantAdapters;

const HookSpec kHooks[] = {
    {"cTSNHoodOccupant_ComputeProductTransformedBounds", 0x559390, 32, 0xc3750b10,
     reinterpret_cast<void *>(&ComputeProductTransformedBounds)},
    {"cTSNHoodOccupant_ComputeProductHeight", 0x558f80, 32, 0xeaa43e60,
     reinterpret_cast<void *>(&ComputeProductHeight)},
    {"cTSNHoodOccupant_Destruct", 0x558ae0, 7, 0xd45b6da4, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSNHoodOccupant_DeletingDestructor", 0x558bf0, 32, 0x9f337935, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSNHoodOccupant_QueryInterface", 0x559dd0, 32, 0xe76d3fc1, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSNHoodOccupant_Release", 0x55a530, 23, 0xecbef5b2, reinterpret_cast<void *>(&A::Release)},
    {"cTSNHoodOccupant_SetPosition", 0x55a5f0, 32, 0x71a9cf18, reinterpret_cast<void *>(&A::SetPosition)},
    {"cTSNHoodOccupant_GetPosition", 0x5598c0, 22, 0x7840df65, reinterpret_cast<void *>(&A::GetPosition)},
    {"cTSNHoodOccupant_GetBounds", 0x5597a0, 32, 0xad30b782, reinterpret_cast<void *>(&A::GetBounds)},
    {"cTSNHoodOccupant_GetTileBounds", 0x559ac0, 32, 0x983d2605, reinterpret_cast<void *>(&A::GetTileBounds)},
    {"cTSNHoodOccupant_IntersectsBounds", 0x559c90, 32, 0xd8270e1d, reinterpret_cast<void *>(&A::IntersectsBounds)},
    {"cTSNHoodOccupant_Write", 0x55a840, 32, 0x7e16eb4e, reinterpret_cast<void *>(&A::Write)},
    {"cTSNHoodOccupant_Read", 0x55a0a0, 32, 0x70e6f2b6, reinterpret_cast<void *>(&A::Read)},
};
REGISTER_HOOKS(kHooks);

} // namespace
