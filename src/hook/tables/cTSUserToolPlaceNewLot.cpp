#include "hook/hooks.h"
#include "ts/cTSUserToolPlaceNewLot.h"

namespace {

const HookSpec kHooks[] = {
    // cTSUserToolPlaceNewLot (0xdeafa0 +0, 0xdeb054 +0xe8, 0x130 bytes)
    // Folded QI (0x6ac530), Release stub (0x6ac743), secondary adjustor thunks (0x6ac55d, 0x6abf81, 0x6ac748,
    // 0x6ac068, 0x6ac7d2), and folded GetPlacementRect (0x6abfc7, cGZWinOutline::vf15) are NOT hooked.
    {"cTSUserToolPlaceNewLot_ctor", 0x6abee3, 32, 0x3fa2122e,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::Construct)},
    {"cTSUserToolPlaceNewLot_Create", 0x6abf8c, 32, 0x7b3e3e23,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLot::Create)},
    {"cTSUserToolPlaceNewLot_dtor", 0x6abf3f, 32, 0x30b4db4b,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::Destruct)},
    {"cTSUserToolPlaceNewLot_vf16", 0x6abf5f, 32, 0x80ce25e8,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::DeletingDestructor)},
    {"cTSUserToolPlaceNewLot_vf4", 0x6abfdc, 32, 0xfd3a2a63,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::Init)},
    {"cTSUserToolPlaceNewLot_vf5", 0x6ac795, 32, 0xd6002bd5,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::Shutdown)},
    {"cTSUserToolPlaceNewLot_vf10", 0x6ac10d, 32, 0x8ea4a771,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::UnidentifiedSlot10)},
    {"cTSUserToolPlaceNewLot_vf15", 0x6abfc1, 6, 0x747696c4,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::UnidentifiedSlot15)},
    {"cTSUserToolPlaceNewLot_vf29", 0x6ac182, 31, 0x397858ad,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::OnLeftDown)},
    {"cTSUserToolPlaceNewLot_vf30", 0x6ac238, 32, 0x65a5bd5d,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::OnLeftUp)},
    {"cTSUserToolPlaceNewLot_vf31", 0x6ac1ee, 32, 0x509f8444,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::OnHoverMove)},
    {"cTSUserToolPlaceNewLot_vf32", 0x6ac1a1, 32, 0x5029ee71,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::OnDragMove)},

    // cITSPlaceNewLot (+0xe8 slots 5..8)
    {"cTSUserToolPlaceNewLot_vf232_5", 0x6ac753, 32, 0x489de6f5,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::SetLotOrigin)},
    {"cTSUserToolPlaceNewLot_vf232_6", 0x6ac775, 32, 0x1717b145,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::SetLotRotation)},
    {"cTSUserToolPlaceNewLot_vf232_7", 0x6ac073, 32, 0x1d92fe7d,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::CanPlaceNewLot)},
    {"cTSUserToolPlaceNewLot_vf232_8", 0x6ac317, 32, 0x0bb47eb5,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::PlaceNewLot)},

    // Helpers
    {"cTSUserToolPlaceNewLot_LoadSmoothingTunables", 0x6ac568, 32, 0x5102a0d3,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLot::LoadSmoothingTunables)},
    {"cTSUserToolPlaceNewLot_UpdatePlacementPreview", 0x6ac7dd, 32, 0xfa8f89a3,
     reinterpret_cast<void *>(&cTSUserToolPlaceNewLotAdapters::UpdatePlacementPreview)},
};
REGISTER_HOOKS(kHooks);

} // namespace
