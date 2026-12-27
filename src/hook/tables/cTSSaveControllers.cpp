#include "hook/hooks.h"
#include "ts/cTSLotInfo.h" // LookupObjectBconValue
#include "ts/cTSSaveLotController.h"
#include "ts/cTSSaveNeighborhoodController.h"

namespace {

using Lot = cTSSaveLotControllerAdapters;
using Hood = cTSSaveNeighborhoodControllerAdapters;

// cTSSaveLotController (0x58 bytes, vtable 0xe99fd4) and cTSSaveNeighborhoodController (0x34 bytes, vtable
// 0xe9a094). The constructors are hooked, so every controller the game builds carries our vtables. The folded slots
// (QueryInterface 0xc3e271, AddRef 0x148fb0, Release 0x2c1150, Init 0xc3de9a, the neighbourhood's Shutdown 0xc3fcfc)
// are never hooked. 0xc4933f is a second copy of LookupObjectBconValue (0x54a290).
const HookSpec kHooks[] = {
    {"cTSSaveLotController_Construct", 0xc44e9b, 32, 0x332fc8a4, reinterpret_cast<void *>(&Lot::Construct)},
    {"cTSSaveLotController_Destruct", 0xc44f20, 32, 0x991c440f, reinterpret_cast<void *>(&Lot::Destruct)},
    {"cTSSaveLotController_DeletingDestructor", 0xc45062, 31, 0xd5aef68f,
     reinterpret_cast<void *>(&Lot::DeletingDestructor)},
    {"cTSSaveLotController_DoMessage", 0xc4539f, 32, 0x09ee3c2f, reinterpret_cast<void *>(&Lot::DoMessage)},
    {"cTSSaveLotController_Shutdown", 0xc46a21, 32, 0x3b8acd3a, reinterpret_cast<void *>(&Lot::Shutdown)},
    {"cTSSaveLotController_StartSave", 0xc46aa2, 32, 0x4edfa021, reinterpret_cast<void *>(&Lot::StartSave)},
    {"cTSSaveLotController_Advance", 0xc45168, 32, 0x21bcde0f, reinterpret_cast<void *>(&Lot::Advance)},
    {"cTSSaveLotController_Step", 0xc45a3d, 32, 0x145aad83, reinterpret_cast<void *>(&Lot::Step)},
    {"cTSSaveLotController_PostValue", 0xc45577, 32, 0xef0141cf, reinterpret_cast<void *>(&Lot::PostValue)},
    {"cTSSaveLotController_SaveConnectedLots", 0xc45081, 32, 0x354e4330,
     reinterpret_cast<void *>(&Lot::SaveConnectedLots)},
    {"cTSSaveLotController_ComputeLotValue", 0xc45601, 32, 0xa1b7eea6,
     reinterpret_cast<void *>(&Lot::ComputeLotValue)},
    {"cTSSaveLotController_SaveDialogButtons", 0xc45a03, 32, 0x1aaeae31,
     reinterpret_cast<void *>(&Lot::SaveDialogButtons)},
    {"LotGridDistance", 0xc49409, 32, 0x5e43e3e3, reinterpret_cast<void *>(&lotsave::LotGridDistance)},
    {"IsUnoccupiedUnownedLot", 0xc494b9, 32, 0xf540931f,
     reinterpret_cast<void *>(&lotsave::IsUnoccupiedUnownedLot)},
    {"AdjustLotClassValue", 0xc4950e, 32, 0x8e1fde9e, reinterpret_cast<void *>(&lotsave::AdjustLotClassValue)},
    {"UpdateLotClassFlags", 0xc4969c, 32, 0xaf7e3beb, reinterpret_cast<void *>(&lotsave::UpdateLotClassFlags)},
    {"LookupObjectBconValue_c4933f", 0xc4933f, 32, 0x2969de4b,
     reinterpret_cast<void *>(&LookupObjectBconValue)},
    {"cTSSaveNeighborhoodController_Construct", 0xc485fe, 32, 0x689a98dc,
     reinterpret_cast<void *>(&Hood::Construct)},
    {"cTSSaveNeighborhoodController_Destruct", 0xc48675, 32, 0x18735789, reinterpret_cast<void *>(&Hood::Destruct)},
    {"cTSSaveNeighborhoodController_DeletingDestructor", 0xc486ee, 31, 0xe6eca95a,
     reinterpret_cast<void *>(&Hood::DeletingDestructor)},
    {"cTSSaveNeighborhoodController_DoMessage", 0xc4885e, 32, 0x566580f7,
     reinterpret_cast<void *>(&Hood::DoMessage)},
    {"cTSSaveNeighborhoodController_GameStateController", 0xc489bc, 26, 0xf7b940ae,
     reinterpret_cast<void *>(&Hood::GameStateController)},
    {"cTSSaveNeighborhoodController_IsSaving", 0xc489d6, 18, 0xc6df144c, reinterpret_cast<void *>(&Hood::IsSaving)},
    {"cTSSaveNeighborhoodController_StartSave", 0xc48dca, 32, 0x8a0d996b,
     reinterpret_cast<void *>(&Hood::StartSave)},
    {"cTSSaveNeighborhoodController_Advance", 0xc4870d, 32, 0xc5cd524d, reinterpret_cast<void *>(&Hood::Advance)},
    {"cTSSaveNeighborhoodController_Step", 0xc489e8, 32, 0x53b1a16d, reinterpret_cast<void *>(&Hood::Step)},
};
REGISTER_HOOKS(kHooks);

} // namespace
