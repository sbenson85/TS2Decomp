#include "hook/hooks.h"
#include "ts/cTSUserToolPlaceLotFromInventory.h"

namespace {

const HookSpec kHooks[] = {
    // cTSUserToolPlaceLotFromInventory (0xdeb0d4 +0, 0xdeb188 +0xe8, 0x12c bytes)
    // Folded QI (0x6ac530), Release stub (0x6ac743 -> 0x60e708), and secondary +0xe8 adjustor thunks
    // (0x6ac55d, 0x6abf81, 0x6ac748, 0x6ace3e, 0x6ad58e, 0x6ad51f) are NOT hooked.
    {"cTSUserToolPlaceLotFromInventory_ctor", 0x6ac8b8, 32, 0x45328228,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::Construct)},
    {"cTSUserToolPlaceLotFromInventory_Create", 0x6acb51, 32, 0x84184042,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventory::Create)},
    {"cTSUserToolPlaceLotFromInventory_dtor", 0x6ac931, 32, 0xd301538f,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::Destruct)},
    {"cTSUserToolPlaceLotFromInventory_vf16", 0x6ac9ab, 32, 0x32498e37,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::DeletingDestructor)},
    {"cTSUserToolPlaceLotFromInventory_vf4", 0x6acca9, 32, 0x680cb57b,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::Init)},
    {"cTSUserToolPlaceLotFromInventory_vf5", 0x6ad52a, 32, 0xbc85f922,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::Shutdown)},
    {"cTSUserToolPlaceLotFromInventory_vf10", 0x6acefa, 32, 0xc51388df,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::UnidentifiedSlot10)},
    {"cTSUserToolPlaceLotFromInventory_vf13", 0x6ad172, 32, 0x1dd41600,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::UnidentifiedSlot13)},
    {"cTSUserToolPlaceLotFromInventory_vf15", 0x6acb86, 6, 0x8067c41a,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::UnidentifiedSlot15)},
    {"cTSUserToolPlaceLotFromInventory_vf29", 0x6acf71, 32, 0xf8389e28,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::OnLeftDown)},
    {"cTSUserToolPlaceLotFromInventory_vf30", 0x6ad047, 32, 0x65258bdc,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::OnLeftUp)},
    {"cTSUserToolPlaceLotFromInventory_vf31", 0x6acfeb, 32, 0x42f75be2,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::OnHoverMove)},
    {"cTSUserToolPlaceLotFromInventory_vf32", 0x6acf99, 32, 0x296ae8ba,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::OnDragMove)},

    // cITSPlaceNewLot (+0xe8 slots 5..8; slot 6 thunk 0x6ad51f -> primary body 0x6ad49d)
    {"cTSUserToolPlaceLotFromInventory_vf232_5", 0x6ad4e0, 32, 0xb4944d81,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::SetLotOrigin)},
    {"cTSUserToolPlaceLotFromInventory_vf232_6", 0x6ad49d, 32, 0xed6e6f02,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::SetLotRotation)},
    {"cTSUserToolPlaceLotFromInventory_vf232_7", 0x6ace49, 32, 0x9053f317,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::CanPlaceNewLot)},
    {"cTSUserToolPlaceLotFromInventory_vf232_8", 0x6ad1ab, 32, 0x39d4b89a,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::PlaceNewLot)},

    // Private helpers
    {"cTSUserToolPlaceLotFromInventory_CreatePreviewLot", 0x6ac9cd, 32, 0xf1a88277,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::CreatePreviewLot)},
    {"cTSUserToolPlaceLotFromInventory_GenerateUniqueLotName", 0x6acb8c, 32, 0x8ea5e078,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::GenerateUniqueLotName)},
    {"cTSUserToolPlaceLotFromInventory_ComputePlacementRect", 0x6acc2a, 32, 0x85e831b2,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::ComputePlacementRect)},
    {"cTSUserToolPlaceLotFromInventory_PlaceInventoryLot", 0x6ad1e1, 32, 0x6759383d,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::PlaceInventoryLot)},
    {"cTSUserToolPlaceLotFromInventory_RemovePreviewLot", 0x6ad470, 32, 0x1503142d,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::RemovePreviewLot)},
    {"cTSUserToolPlaceLotFromInventory_UpdatePlacementPreview", 0x6ad599, 32, 0x4751ae4f,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotFromInventoryAdapters::UpdatePlacementPreview)},
};
REGISTER_HOOKS(kHooks);

} // namespace
