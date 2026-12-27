#include "hook/hooks.h"
#include "ui/cTSUIPanelOptionsNeighborhoodName.h"

namespace {

using N = cTSUIPanelOptionsNeighborhoodNameAdapters;

const HookSpec kHooks[] = {
    {"cTSUIPanelOptionsNeighborhoodName_cTSUIPanelOptionsNeighborhoodName", 0x62e171, 32, 0xf715f5e3,
     const_cast<uint8_t *>(&cTSUIPanelOptionsNeighborhoodName_Constructor)},
    {"cTSUIPanelOptionsNeighborhoodName_Destruct", 0x62e27a, 32, 0xbf4ed49b,
     const_cast<uint8_t *>(&cTSUIPanelOptionsNeighborhoodName_Destructor)},
    {"cTSUIPanelOptionsNeighborhoodName_vf4_5", 0x62e359, 31, 0x6957eb7e,
     reinterpret_cast<void *>(&N::DeletingDestructor)},
    {"cTSUIPanelOptionsNeighborhoodName_Create", 0x62e568, 32, 0x02444232,
     reinterpret_cast<void *>(&cTSUIPanelOptionsNeighborhoodName::Create)},
    {"cTSUIPanelOptionsNeighborhoodName_QueryInterface", 0x62e61d, 32, 0xfc838dae,
     reinterpret_cast<void *>(&N::QueryInterface)},
    {"cTSUIPanelOptionsNeighborhoodName_vf4", 0x62e5d3, 32, 0xcbf89045, reinterpret_cast<void *>(&N::LoadWindow)},
    {"cTSUIPanelOptionsNeighborhoodName_vf5", 0x62ea44, 32, 0xee0b4ed5,
     reinterpret_cast<void *>(&N::SetUnidentified29)},
    {"cTSUIPanelOptionsNeighborhoodName_vf6", 0x62ea1f, 32, 0x24944f74,
     reinterpret_cast<void *>(&N::SetUnidentified28)},
    {"cTSUIPanelOptionsNeighborhoodName_vf7", 0x62ec0f, 32, 0x8ca2b0c7, reinterpret_cast<void *>(&N::Show)},
    {"cTSUIPanelOptionsNeighborhoodName_vf8", 0x62e5a0, 32, 0x5127a1d7, reinterpret_cast<void *>(&N::Hide)},
    {"cTSUIPanelOptionsNeighborhoodName_vf10", 0x62f0cc, 32, 0x7ab686d7, reinterpret_cast<void *>(&N::OnButtonClick)},
    {"cTSUIPanelOptionsNeighborhoodName_vf4_6", 0x62edea, 32, 0xbf2ffcdd, reinterpret_cast<void *>(&N::OnGenMessage5)},
    {"cTSUIPanelOptionsNeighborhoodName_vf4_7", 0x62f379, 32, 0x0df9f5cf, reinterpret_cast<void *>(&N::OnGenMessage6)},
    {"cTSUIPanelOptionsNeighborhoodName_vf4_13", 0x62f355, 32, 0x1da23479, reinterpret_cast<void *>(&N::OnCommand)},
    {"cTSUIPanelOptionsNeighborhoodName_DoMessage", 0x62e42a, 32, 0x0b71a90e, reinterpret_cast<void *>(&N::DoMessage)},
    {"cTSUIPanelOptionsNeighborhoodName_CanChangeNeighborhood", 0x62e52d, 32, 0xc9d9acab,
     reinterpret_cast<void *>(&cTSUIPanelOptionsNeighborhoodName::CanChangeNeighborhood)},
    {"cTSUIPanelOptionsNeighborhoodName_MeasureName", 0x62e380, 32, 0xe862be77,
     reinterpret_cast<void *>(&N::MeasureName)},
    {"cTSUIPanelOptionsNeighborhoodName_UpdateName", 0x62e66f, 32, 0xba8697ca,
     reinterpret_cast<void *>(&N::UpdateName)},
    {"cTSUIPanelOptionsNeighborhoodName_MoveToPlace", 0x62e9d1, 32, 0xd7f59c62,
     reinterpret_cast<void *>(&N::MoveToPlace)},
    {"cTSUIPanelOptionsNeighborhoodName_ShowChooser", 0x62ea69, 32, 0x6ca34600,
     reinterpret_cast<void *>(&N::ShowChooser)},
};
REGISTER_HOOKS(kHooks);

} // namespace
