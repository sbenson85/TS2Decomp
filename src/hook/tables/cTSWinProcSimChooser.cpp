#include "hook/hooks.h"
#include "ui/cTSWinProcSimChooser.h"
#include "ui/cTSWinProcSimChooserThumbnail.h"

namespace {

using C = cTSWinProcSimChooserAdapters;
using T = cTSWinProcSimChooserThumbnailAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcSimChooser_cTSWinProcSimChooser", 0x62f450, 32, 0x9ef4c492,
     const_cast<uint8_t *>(&cTSWinProcSimChooser_Constructor)},
    {"cTSWinProcSimChooser_Destruct", 0x62f60a, 32, 0x2e48e372,
     const_cast<uint8_t *>(&cTSWinProcSimChooser_Destructor)},
    {"cTSWinProcSimChooser_vf5", 0x62f7b4, 31, 0xfb632292, reinterpret_cast<void *>(&C::DeletingDestructor)},
    {"cTSWinProcSimChooser_Create", 0x62f9bc, 32, 0x0a1a274f, reinterpret_cast<void *>(&cTSWinProcSimChooser::Create)},
    {"cTSWinProcSimChooser_QueryInterface", 0x62fc70, 32, 0x05c01825, reinterpret_cast<void *>(&C::QueryInterface)},
    {"cTSWinProcSimChooser_vf3", 0x62f94e, 32, 0x9c3b0b0c, reinterpret_cast<void *>(&C::DoWinProcMessage)},
    {"cTSWinProcSimChooser_vf6", 0x6318e0, 32, 0xe6a1d05c, reinterpret_cast<void *>(&C::OnGenMessage5)},
    {"cTSWinProcSimChooser_vf7", 0x631d9e, 32, 0xdef945f4, reinterpret_cast<void *>(&C::OnGenMessage6)},
    {"cTSWinProcSimChooser_vf8_3", 0x62fc50, 16, 0x1931ac96, reinterpret_cast<void *>(&C::HasOthers)},
    {"cTSWinProcSimChooser_vf8_4", 0x6300de, 18, 0xf29f9169, reinterpret_cast<void *>(&C::Show)},
    {"cTSWinProcSimChooser_vf8_5", 0x62fc60, 16, 0x88b96725, reinterpret_cast<void *>(&C::Hide)},
    {"cTSWinProcSimChooser_vf8_6", 0x62fdeb, 32, 0x21ac79a0, reinterpret_cast<void *>(&C::Layout)},
    {"cTSWinProcSimChooser_vf8_7", 0x62fd11, 32, 0x43e0d56f, reinterpret_cast<void *>(&C::Update)},
    {"cTSWinProcSimChooser_vf8_9", 0x62f7f5, 32, 0x19f26b88, reinterpret_cast<void *>(&C::AttachTo)},
    {"cTSWinProcSimChooser_vf8_10", 0x62f823, 32, 0x8aa29ac9, reinterpret_cast<void *>(&C::Detach)},
    {"cTSWinProcSimChooser_ListSims", 0x62fb0f, 32, 0xf7724767, reinterpret_cast<void *>(&C::ListSims)},
    {"cTSWinProcSimChooser_CountCells", 0x62fafb, 20, 0xfddfb6c4, reinterpret_cast<void *>(&C::CountCells)},
    {"cTSWinProcSimChooser_SetCellCount", 0x62fe17, 32, 0xbadcb087, reinterpret_cast<void *>(&C::SetCellCount)},
    {"cTSWinProcSimChooser_GetCellScript", 0x62fc3b, 21, 0xf14711bd, reinterpret_cast<void *>(&C::GetCellScript)},
    {"cTSWinProcSimChooser_ShowSims", 0x63181b, 32, 0xeec04620, reinterpret_cast<void *>(&C::ShowSims)},
    {"cTSWinProcSimChooser_Arrange", 0x631389, 32, 0xda982bfd, reinterpret_cast<void *>(&C::Arrange)},
    {"cTSWinProcSimChooser_ArrangePanels", 0x6301d5, 32, 0x821761bb, reinterpret_cast<void *>(&C::ArrangePanels)},
    {"cTSWinProcSimChooser_GetSkewerHeight", 0x62fa45, 32, 0xca987f95, reinterpret_cast<void *>(&C::GetSkewerHeight)},
    {"cTSWinProcSimChooser_ShowPanel", 0x6300f0, 32, 0xa4c54c00, reinterpret_cast<void *>(&C::ShowPanel)},
    {"cTSWinProcSimChooser_PlaceCells", 0x6316fe, 32, 0x066a5923, reinterpret_cast<void *>(&C::PlaceCells)},
    {"cTSWinProcSimChooser_NextOverflowPlace", 0x6315a0, 32, 0x6a233d8a,
     reinterpret_cast<void *>(&C::NextOverflowPlace)},
    {"cTSWinProcSimChooser_ReadProperty", 0x744a9d, 32, 0xe52d2985, reinterpret_cast<void *>(&C::ReadProperty)},
    {"cTSWinProcSimChooserThumbnail_cTSWinProcSimChooserThumbnail", 0x62f518, 32, 0x9021e46f,
     const_cast<uint8_t *>(&cTSWinProcSimChooserThumbnail_Constructor)},
    {"cTSWinProcSimChooserThumbnail_Destruct", 0x62f692, 32, 0xbda615d6,
     const_cast<uint8_t *>(&cTSWinProcSimChooserThumbnail_Destructor)},
    {"cTSWinProcSimChooserThumbnail_vf5", 0x62f7d3, 32, 0xa357608f, reinterpret_cast<void *>(&T::DeletingDestructor)},
    {"cTSWinProcSimChooserThumbnail_Create", 0x62f9f9, 32, 0x598dcbc3,
     reinterpret_cast<void *>(&cTSWinProcSimChooserThumbnail::Create)},
    {"cTSWinProcSimChooserThumbnail_QueryInterface", 0x62fcb5, 32, 0x810839f0,
     reinterpret_cast<void *>(&T::QueryInterface)},
    {"cTSWinProcSimChooserThumbnail_vf3", 0x62f987, 32, 0xc17f996e, reinterpret_cast<void *>(&T::DoWinProcMessage)},
    {"cTSWinProcSimChooserThumbnail_vf6", 0x631a41, 32, 0xfa9c98e4, reinterpret_cast<void *>(&T::OnGenMessage5)},
    {"cTSWinProcSimChooserThumbnail_vf7", 0x631e01, 32, 0xee9e530d, reinterpret_cast<void *>(&T::OnGenMessage6)},
    {"cTSWinProcSimChooserThumbnail_vf13", 0x631d6e, 32, 0x48d05ebf, reinterpret_cast<void *>(&T::OnCommand)},
    {"cTSWinProcSimChooserThumbnail_vf24", 0x631e6f, 32, 0x560f68fb, reinterpret_cast<void *>(&T::OnTick)},
    {"cTSWinProcSimChooserThumbnail_vf25", 0x631c47, 32, 0x84e510d8, reinterpret_cast<void *>(&T::OnButtonClick)},
    {"cTSWinProcSimChooserThumbnail_vf26", 0x631cf4, 32, 0x3f17e558, reinterpret_cast<void *>(&T::OnButtonRightClick)},
    {"cTSWinProcSimChooserThumbnail_vf8_3", 0x62fffc, 32, 0x718c8707, reinterpret_cast<void *>(&T::SetSim)},
    {"cTSWinProcSimChooserThumbnail_vf8_6", 0x63009e, 32, 0x20b3649b, reinterpret_cast<void *>(&T::SetSelected)},
    {"cTSWinProcSimChooserThumbnail_DoMessage", 0x62f84e, 32, 0xdcfa086b, reinterpret_cast<void *>(&T::DoMessage)},
    {"cTSWinProcSimChooserThumbnail_UpdateAspiration", 0x630114, 32, 0x1070f6b0,
     reinterpret_cast<void *>(&T::UpdateAspiration)},
    {"cTSWinProcSimChooserThumbnail_UpdateMood", 0x63145b, 32, 0xb8585ead, reinterpret_cast<void *>(&T::UpdateMood)},
    {"cTSWinProcSimChooserThumbnail_UpdateSelected", 0x63163d, 32, 0xa3e4e552,
     reinterpret_cast<void *>(&T::UpdateSelected)},
    {"cTSWinProcSimChooserThumbnail_UpdateStatus", 0x6302c5, 32, 0x6f3f17b5,
     reinterpret_cast<void *>(&T::UpdateStatus)},
};
REGISTER_HOOKS(kHooks);

} // namespace
