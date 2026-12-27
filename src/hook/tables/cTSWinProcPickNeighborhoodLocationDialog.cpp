#include "hook/hooks.h"
#include "ui/cTSWinProcPickNeighborhoodLocationDialog.h"

namespace {

using A = cTSWinProcPickNeighborhoodLocationDialogAdapters;

// The dialog whole: constructor, destructors, factory, every slot body of its own on all faces and its helpers. The bodies
// folded with other classes' are overridden in our tables and not hooked: 0x1474b0 (slot 26), 0x1f9910 (+8, slot 3),
// 0x5b1920 and 0x5b1910 (+0xc, slots 7 and 12). Neither is 0x6e57f0, std::vector::insert.
const HookSpec kHooks[] = {
    {"cTSWinProcPickNeighborhoodLocationDialog_Construct", 0x6e2e52, 32, 0xf190e44d,
     const_cast<uint8_t *>(&cTSWinProcPickNeighborhoodLocationDialog_Constructor)},
    {"cTSWinProcPickNeighborhoodLocationDialog_Destruct", 0x6e2fd8, 32, 0x3e53b9da,
     const_cast<uint8_t *>(&cTSWinProcPickNeighborhoodLocationDialog_Destructor)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf5", 0x6e324c, 32, 0xb2e9baed,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcPickNeighborhoodLocationDialog_Create", 0x6e4b15, 32, 0xdb39f11c,
     reinterpret_cast<void *>(&cTSWinProcPickNeighborhoodLocationDialog::Create)},
    {"cTSWinProcPickNeighborhoodLocationDialog_QueryInterface", 0x6e526b, 32, 0x72397f50,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf6", 0x6e59f6, 32, 0x5384fd30,
     reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf7", 0x6e628d, 32, 0xcd24efae,
     reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf13", 0x6e6056, 32, 0x97e51dc0,
     reinterpret_cast<void *>(&A::OnCommand)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf25", 0x6e6026, 32, 0x00a0cf38,
     reinterpret_cast<void *>(&A::OnButtonClick)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf27", 0x6e4d3b, 32, 0xc57aedcc,
     reinterpret_cast<void *>(&A::LoadWindow)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf28", 0x6e4f59, 32, 0x135f3d3d,
     reinterpret_cast<void *>(&A::AcceptLocation)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf29", 0x6e4f32, 32, 0x0cf1603b,
     reinterpret_cast<void *>(&A::CancelChoice)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf12_5", 0x6e52d2, 20, 0x98914d13,
     reinterpret_cast<void *>(&A::SetTarget)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf12_6", 0x6e52e6, 32, 0x87171f74, reinterpret_cast<void *>(&A::Bind)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf12_8", 0x6e563d, 32, 0x8e54665f, reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf12_9", 0x6e326e, 23, 0x29ed6a7c, reinterpret_cast<void *>(&A::Accept)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf12_10", 0x6e52c7, 11, 0x257f15aa,
     reinterpret_cast<void *>(&A::MarkClosed)},
    {"cTSWinProcPickNeighborhoodLocationDialog_vf12_11", 0x6e4cbf, 32, 0x5742260c,
     reinterpret_cast<void *>(&A::GetName)},
    {"cTSWinProcPickNeighborhoodLocationDialog_ShowPicture", 0x6e33b2, 32, 0xb370c631,
     reinterpret_cast<void *>(&A::ShowPicture)},
    {"cTSWinProcPickNeighborhoodLocationDialog_ShowLot", 0x6e363d, 32, 0x6cdf5237,
     reinterpret_cast<void *>(&A::ShowLot)},
    {"cTSWinProcPickNeighborhoodLocationDialog_ShowNeighborhood", 0x6e392a, 32, 0xda4e705c,
     reinterpret_cast<void *>(&A::ShowNeighborhood)},
    {"cTSWinProcPickNeighborhoodLocationDialog_FillLots", 0x6e3b7c, 32, 0x18c2e03c,
     reinterpret_cast<void *>(&A::FillLots)},
    {"cTSWinProcPickNeighborhoodLocationDialog_FillNeighborhoods", 0x6e4550, 32, 0x227ac54e,
     reinterpret_cast<void *>(&A::FillNeighborhoods)},
    {"cTSWinProcPickNeighborhoodLocationDialog_SetUpListBox", 0x6e4b5b, 32, 0xc8f45b66,
     reinterpret_cast<void *>(&A::SetUpListBox)},
    {"cTSWinProcPickNeighborhoodLocationDialog_HasHobbyMembership", 0x6e3285, 32, 0xe0b919f9,
     reinterpret_cast<void *>(&A::HasHobbyMembership)},
    {"cTSWinProcPickNeighborhoodLocationDialog_IsWitchNeighbor", 0x6e3399, 25, 0x965e4a10,
     reinterpret_cast<void *>(&A::IsWitchNeighbor)},
    {"cTSWinProcPickNeighborhoodLocationDialog_HobbyLotFlag", 0x6e4d19, 32, 0xd79d4bef,
     reinterpret_cast<void *>(&A::HobbyLotFlag)},
    {"cTSWinProcPickNeighborhoodLocationDialog_IsFamilysLot", 0x6e4e94, 32, 0x60097b26,
     reinterpret_cast<void *>(&A::IsFamilysLot)},
    {"cTSWinProcPickNeighborhoodLocationDialog_CompareRows", 0x6e4e61, 32, 0x76a87e92,
     reinterpret_cast<void *>(&cTSWinProcPickNeighborhoodLocationDialog::CompareRows)},
};
REGISTER_HOOKS(kHooks);

} // namespace
