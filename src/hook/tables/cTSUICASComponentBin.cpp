// nTSUICAS::cTSUICASComponentBin (src/ui/cTSUICASComponentBin.h), Create-a-Sim's panel made of it, and what the two brought
// in of the panels' shared code. The panel of pets, still the game's, derives from the bin: its constructor, destructor and
// slots are called at their RVAs. cTSUICASComponentSimBin is reached through its factory alone. The QueryInterfaces are in
// tables/TSUICAS.cpp; the slots without a row are folded with other classes' (docs/subsystems/ui-game/create-a-sim.md).
#include "hook/hooks.h"
#include "ui/cTSUICASComponentBin.h"
#include "ui/cTSUICASComponentSimBin.h"

using namespace nTSUICAS;

#pragma comment(linker, "/include:??0cTSUICASComponentBin@nTSUICAS@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSUICASComponentBin@nTSUICAS@@UAE@XZ")

namespace {

const HookSpec kHooks[] = {
    // ---- the panel ----
    {"nTSUICAS_cTSUICASComponentBin_Create", 0x5fc8ce, 32, 0x1362e865, reinterpret_cast<void *>(&cTSUICASComponentBin::Create)},
    {"nTSUICAS_cTSUICASComponentBin_cTSUICASComponentBin", 0x5fc01a, 32, 0x575a0aa9,
     const_cast<uint8_t *>(&cTSUICASComponentBin_Constructor)},
    {"nTSUICAS_cTSUICASComponentBin_dtor", 0x5fc0c6, 32, 0x07144908, const_cast<uint8_t *>(&cTSUICASComponentBin_Destructor)},
    {"nTSUICAS_cTSUICASComponentBin_DeletingDestructor", 0x5fc18d, 32, 0x5dcb7b37,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::DeletingDestructor)},
    {"nTSUICAS_cTSUICASComponentBin_SelectOutfit", 0x5fccde, 32, 0x1177d074,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::SelectOutfit)},
    {"nTSUICAS_cTSUICASComponentBin_Accept", 0x5fca39, 32, 0xf8f7dfd0,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::Accept)},
    {"nTSUICAS_cTSUICASComponentBin_Cancel", 0x5fc9e4, 32, 0x305ae5f8,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::Cancel)},
    {"nTSUICAS_cTSUICASComponentBin_Init", 0x5fcb47, 32, 0xb504e465,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::Init)},
    {"nTSUICAS_cTSUICASComponentBin_Shutdown", 0x5fcdd3, 32, 0xa627124e,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::Shutdown)},
    {"nTSUICAS_cTSUICASComponentBin_Open", 0x5fc1af, 32, 0x8f0bd972,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::Open)},
    {"nTSUICAS_cTSUICASComponentBin_Close", 0x5fc857, 32, 0xdb32d38e,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::Close)},
    {"nTSUICAS_cTSUICASComponentBin_NotifyPanels", 0x5fcf79, 32, 0x7d6746ed,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::NotifyPanels)},
    {"nTSUICAS_cTSUICASComponentBin_GetSelectedKey", 0x5fc917, 32, 0x07890d70,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::GetSelectedKey)},
    {"nTSUICAS_cTSUICASComponentBin_SelectItem", 0x5fcd6b, 32, 0x3a9089e2,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::SelectItem)},
    {"nTSUICAS_cTSUICASComponentBin_SetShowsWholeSims", 0x5fcd54, 23, 0xd96daaa1,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::SetShowsWholeSims)},
    {"nTSUICAS_cTSUICASComponentBin_FindOutfit", 0x5fc880, 32, 0x899bd214,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::FindOutfit)},
    {"nTSUICAS_cTSUICASComponentBin_OnPageButton", 0x5fca85, 32, 0x7923a5cb,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::OnPageButton)},
    {"nTSUICAS_cTSUICASComponentBin_OnItemButton", 0x5fcabb, 32, 0x69117583,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::OnItemButton)},
    {"nTSUICAS_cTSUICASComponentBin_UpdateAcceptButton", 0x5fce03, 32, 0x53176351,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::UpdateAcceptButton)},
    {"nTSUICAS_cTSUICASComponentBin_UpdateToggles", 0x5fce2d, 32, 0xa52b70b5,
     reinterpret_cast<void *>(&cTSUICASComponentBinAdapters::UpdateToggles)},
    {"nTSUICAS_cTSUICASComponentSimBin_Create", 0x5f1d5b, 32, 0xf60fa73a,
     reinterpret_cast<void *>(&cTSUICASComponentSimBin::Create)},

    // ---- the panels' free helpers ----
    {"nTSUICAS_CopyHeadOfOutfit", 0x74c6ed, 32, 0x6cd27031, reinterpret_cast<void *>(&CopyHeadOfOutfit)},
    {"nTSUICAS_CreateOutfitThumbnailContext", 0x74ddd5, 32, 0x3d374135,
     reinterpret_cast<void *>(&CreateOutfitThumbnailContext)},
    {"nTSUICAS_GetFragmentTooltip", 0x74e83d, 32, 0x7de75678, reinterpret_cast<void *>(&GetFragmentTooltip)},
    {"nTSUICAS_DescribeFragment", 0xb60ed0, 32, 0xac2acbb1, reinterpret_cast<void *>(&DescribeFragment)},
    {"nTSUICAS_BinTypeName", 0xb60c40, 32, 0x10ace54e, reinterpret_cast<void *>(&BinTypeName)},
    {"nTSUICAS_AppendKey", 0x9ccc5b, 32, 0xde6ca0ae, reinterpret_cast<void *>(&AppendKey)},
    {"nTSUICAS_CustomContentGroup", 0xb5d160, 6, 0x93517cc9, reinterpret_cast<void *>(&CustomContentGroup)},

    // ---- what every panel has (src/ui/cTSUICASComponent.h, src/ui/cTSUIWinHandler.h) ----
    {"nTSUICAS_cTSUICASComponent_SetUpGrid", 0x758817, 32, 0xf5f27313,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::SetUpGrid)},
    {"nTSUICAS_cTSUICASComponent_SetUpCatalog", 0x75855e, 32, 0xf79ce060,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::SetUpCatalog)},
    {"nTSUICAS_cTSUICASComponent_GetEditedSkinTone", 0x7576f7, 14, 0x19c54eae,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::GetEditedSkinTone)},
    {"cTSUIWinHandler_AddTabGroup", 0x755da3, 32, 0xec6d8581, reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::AddTabGroup)},
    {"cTSUIWinHandler_SetButtonHandler", 0x5ebba6, 32, 0x7ea9e12f,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::SetButtonHandler)},
    {"cTSUITabGroup_AddWindowToShow", 0x7459ac, 32, 0x3d440c8a,
     reinterpret_cast<void *>(&cTSUITabGroupAdapters::AddWindowToShow)},
    {"cTSUITabGroup_AddWindowToHide", 0x7459d5, 32, 0x06470d94,
     reinterpret_cast<void *>(&cTSUITabGroupAdapters::AddWindowToHide)},

    // ---- CASItem (src/cas/cTSCASSystem.h) ----
    {"nTSCASCore_CASItem_copy", 0x5f421d, 32, 0x365a6345, reinterpret_cast<void *>(&nTSCASCore::CASItemAdapters::Construct)},
    {"nTSCASCore_CASItem_Assign", 0x5002a0, 32, 0xf8b60cfb, reinterpret_cast<void *>(&nTSCASCore::CASItemAdapters::Assign)},
};
REGISTER_HOOKS(kHooks);

} // namespace
