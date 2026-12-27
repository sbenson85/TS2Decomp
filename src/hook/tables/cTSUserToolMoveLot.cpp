#include "hook/hooks.h"
#include "ts/cTSUserToolMoveLot.h"

namespace {

const HookSpec kHooks[] = {
    // cTSUserToolMoveLot (0xdeb1d4, 0x12c bytes)
    {"cTSUserToolMoveLot_ctor", 0x6ad636, 32, 0x09e1ca4f,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::Construct)},
    {"cTSUserToolMoveLot_Create", 0x6adc40, 32, 0x491eac03,
     reinterpret_cast<void *>(&cTSUserToolMoveLot::Create)},
    {"cTSUserToolMoveLot_dtor", 0x6ad685, 32, 0xc5d097ac,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::Destruct)},
    {"cTSUserToolMoveLot_vf16", 0x6ad6de, 32, 0x3af15965,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::DeletingDestructor)},
    {"cTSUserToolMoveLot_vf4", 0x6adcfd, 25, 0x07463ed8,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::Init)},
    {"cTSUserToolMoveLot_vf5", 0x6adff4, 32, 0xafbaca9f,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::Shutdown)},
    {"cTSUserToolMoveLot_vf10", 0x6ade02, 32, 0xd61d8cee,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::UnidentifiedSlot10)},
    {"cTSUserToolMoveLot_vf15", 0x6adc75, 6, 0xe1ba8d15,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::UnidentifiedSlot15)},
    {"cTSUserToolMoveLot_vf17", 0x6adec8, 32, 0x9c33c867,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::OnMouseEventInternal)},

    // Private helpers
    {"cTSUserToolMoveLot_OnLeftDown", 0x6ad700, 32, 0xd48e3946,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::OnLeftDown)},
    {"cTSUserToolMoveLot_OnMouseMove", 0x6ad759, 32, 0x98085ec8,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::OnMouseMove)},
    {"cTSUserToolMoveLot_OnLeftUp", 0x6ad86a, 32, 0x54e57b21,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::OnLeftUp)},
    {"cTSUserToolMoveLot_RefreshPreview", 0x6adb89, 32, 0x9c433393,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::RefreshPreview)},
    {"cTSUserToolMoveLot_ComputeTargetRect", 0x6adc7b, 32, 0x7f40a875,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::ComputeTargetRect)},
    {"cTSUserToolMoveLot_CanPlaceRotatedLot", 0x6add16, 32, 0x33acc401,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::CanPlaceRotatedLot)},
    {"cTSUserToolMoveLot_IsLotMovable", 0x6adddd, 32, 0xe2ac8ca3,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::IsLotMovable)},
    {"cTSUserToolMoveLot_PostCurrentLotState", 0x6adf03, 32, 0x5539d03c,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::PostCurrentLotState)},
    {"cTSUserToolMoveLot_UpdateRotationDrag", 0x6adf57, 32, 0x418e6199,
     reinterpret_cast<void *>(&cTSUserToolMoveLotAdapters::UpdateRotationDrag)},
};
REGISTER_HOOKS(kHooks);

} // namespace
