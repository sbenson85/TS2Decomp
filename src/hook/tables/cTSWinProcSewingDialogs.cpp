#include "hook/hooks.h"
#include "ui/SetRadioButton.h"
#include "ui/cTSWinProcCustomClothingDialog.h"
#include "ui/cTSWinProcSewClothingDialog.h"
#include "ui/cTSWinProcSewClothingGrid.h"
#include "ui/cTSWinProcSewClothingThumbnail.h"

namespace {

using Sew = cTSWinProcSewClothingDialogAdapters;
using Grid = cTSWinProcSewClothingGridAdapters;
using Thumbnail = cTSWinProcSewClothingThumbnailAdapters;
using Custom = cTSWinProcCustomClothingDialogAdapters;

// The sewing machine's two dialogs, and the grid and thumbnails of the first: constructors, destructors, every slot body
// that is the class's own, and helpers. The bodies folded with other classes' (OnCommand of the dialogs 0x62d007, most
// of the grid's and the thumbnail's) are overridden in our tables and not hooked; the STL instantiations they call are
// listed in docs/subsystems/ui-game/appearance-dialogs.md.
const HookSpec kHooks[] = {
    // cTSWinProcSewClothingDialog
    {"cTSWinProcSewClothingDialog_cTSWinProcSewClothingDialog", 0x70fa3a, 32, 0x5eb01b3a,
     const_cast<uint8_t *>(&cTSWinProcSewClothingDialog_Constructor)},
    {"cTSWinProcSewClothingDialog_Destruct", 0x70fc79, 32, 0xa9d875ad,
     const_cast<uint8_t *>(&cTSWinProcSewClothingDialog_Destructor)},
    {"cTSWinProcSewClothingDialog_DeletingDestructor", 0x70fe1e, 32, 0x551d35e0,
     reinterpret_cast<void *>(&Sew::DeletingDestructor)},
    {"cTSWinProcSewClothingDialog_QueryInterface", 0x710b2d, 32, 0xe2526621,
     reinterpret_cast<void *>(&Sew::QueryInterface)},
    {"cTSWinProcSewClothingDialog_OnGenMessage5", 0x711da2, 32, 0x513cfafa,
     reinterpret_cast<void *>(&Sew::OnGenMessage5)},
    {"cTSWinProcSewClothingDialog_OnGenMessage6", 0x71265a, 32, 0x6ef53d9e,
     reinterpret_cast<void *>(&Sew::OnGenMessage6)},
    {"cTSWinProcSewClothingDialog_OnButtonClick", 0x7122f3, 32, 0xda07b4b8,
     reinterpret_cast<void *>(&Sew::OnButtonClick)},
    {"cTSWinProcSewClothingDialog_LoadWindows", 0x7108a7, 32, 0x36ab9c6f, reinterpret_cast<void *>(&Sew::LoadWindows)},
    {"cTSWinProcSewClothingDialog_AcceptChanges", 0x710998, 32, 0x29666dc1,
     reinterpret_cast<void *>(&Sew::AcceptChanges)},
    {"cTSWinProcSewClothingDialog_CancelChanges", 0x710971, 32, 0xb082572e,
     reinterpret_cast<void *>(&Sew::CancelChanges)},
    {"cTSWinProcSewClothingDialog_AgeOrGenderChanged", 0x7109c4, 32, 0x52a6143e,
     reinterpret_cast<void *>(&Sew::AgeOrGenderChanged)},
    {"cTSWinProcSewClothingDialog_ShowTab", 0x7118e5, 32, 0xc08f6a2a, reinterpret_cast<void *>(&Sew::ShowTab)},
    {"cTSWinProcSewClothingDialog_PickDefaultKey", 0x710407, 32, 0x334bf520,
     reinterpret_cast<void *>(&Sew::PickDefaultKey)},
    {"cTSWinProcSewClothingDialog_Dress", 0x70fe98, 32, 0x1efa73f0, reinterpret_cast<void *>(&Sew::Dress)},
    {"cTSWinProcSewClothingDialog_UpdateControls", 0x711a0a, 32, 0xcfc9e00f,
     reinterpret_cast<void *>(&Sew::UpdateControls)},
    {"cTSWinProcSewClothingDialog_LayoutGrid", 0x711917, 32, 0x7c72fde5, reinterpret_cast<void *>(&Sew::LayoutGrid)},
    {"cTSWinProcSewClothingDialog_IsOwned", 0x710885, 27, 0x4abf7ef9, reinterpret_cast<void *>(&Sew::IsOwned)},
    {"cTSWinProcSewClothingDialog_SelectionChanged", 0x710c29, 32, 0x770b57a6,
     reinterpret_cast<void *>(&Sew::SelectionChanged)},
    {"cTSWinProcSewClothingDialog_SetTarget", 0x711059, 20, 0x5ae857bf, reinterpret_cast<void *>(&Sew::SetTarget)},
    {"cTSWinProcSewClothingDialog_Bind", 0x71118d, 32, 0xb40d3da4, reinterpret_cast<void *>(&Sew::Bind)},
    {"cTSWinProcSewClothingDialog_Show", 0x711766, 32, 0x2bace3a5, reinterpret_cast<void *>(&Sew::Show)},
    {"cTSWinProcSewClothingDialog_Accept", 0x70fe81, 23, 0xe5011658, reinterpret_cast<void *>(&Sew::Accept)},
    {"cTSWinProcSewClothingDialog_MarkClosed", 0x71104e, 11, 0xc574a41e, reinterpret_cast<void *>(&Sew::MarkClosed)},
    {"cTSWinProcSewClothingDialog_GetName", 0x71082b, 32, 0x6e1fff86, reinterpret_cast<void *>(&Sew::GetName)},
    {"cTSWinProcSewClothingDialog_StoreChoice", 0x71106d, 32, 0x0fcef411, reinterpret_cast<void *>(&Sew::StoreChoice)},
    {"cTSWinProcSewClothingDialog_FindServoHair", 0x710707, 32, 0xe152bd8e,
     reinterpret_cast<void *>(&Sew::FindServoHair)},
    // cTSWinProcSewClothingGrid
    {"cTSWinProcSewClothingGrid_cTSWinProcSewClothingGrid", 0x70fb5a, 32, 0x079fba9f,
     const_cast<uint8_t *>(&cTSWinProcSewClothingGrid_Constructor)},
    {"cTSWinProcSewClothingGrid_Destruct", 0x70fd50, 32, 0xa8dbc74a,
     const_cast<uint8_t *>(&cTSWinProcSewClothingGrid_Destructor)},
    {"cTSWinProcSewClothingGrid_DeletingDestructor", 0x70fe40, 32, 0x9706097b,
     reinterpret_cast<void *>(&Grid::DeletingDestructor)},
    {"cTSWinProcSewClothingGrid_QueryInterface", 0x710b89, 32, 0x3b646d70,
     reinterpret_cast<void *>(&Grid::QueryInterface)},
    {"cTSWinProcSewClothingGrid_OnGenMessage5", 0x7122c3, 32, 0xaa8b9233,
     reinterpret_cast<void *>(&Grid::OnGenMessage5)},
    {"cTSWinProcSewClothingGrid_OnCommand", 0x712451, 32, 0x4d07a118, reinterpret_cast<void *>(&Grid::OnCommand)},
    {"cTSWinProcSewClothingGrid_PopulateCell", 0x711631, 32, 0x3f4f7584, reinterpret_cast<void *>(&Grid::PopulateCell)},
    {"cTSWinProcSewClothingGrid_CreateCell", 0x71056e, 32, 0x25896201, reinterpret_cast<void *>(&Grid::CreateCell)},
    // cTSWinProcSewClothingThumbnail
    {"cTSWinProcSewClothingThumbnail_cTSWinProcSewClothingThumbnail", 0x70fc23, 32, 0x192f0b72,
     const_cast<uint8_t *>(&cTSWinProcSewClothingThumbnail_Constructor)},
    {"cTSWinProcSewClothingThumbnail_Destruct", 0x70fda7, 32, 0x9f019fa8,
     const_cast<uint8_t *>(&cTSWinProcSewClothingThumbnail_Destructor)},
    {"cTSWinProcSewClothingThumbnail_DeletingDestructor", 0x70fe62, 31, 0xade85308,
     reinterpret_cast<void *>(&Thumbnail::DeletingDestructor)},
    {"cTSWinProcSewClothingThumbnail_QueryInterface", 0x710be4, 32, 0xfcbe52c8,
     reinterpret_cast<void *>(&Thumbnail::QueryInterface)},
    {"cTSWinProcSewClothingThumbnail_Refresh", 0x710d26, 32, 0x1ff630b8, reinterpret_cast<void *>(&Thumbnail::Refresh)},
    // cTSWinProcCustomClothingDialog
    {"cTSWinProcCustomClothingDialog_cTSWinProcCustomClothingDialog", 0x71269e, 32, 0xf732222e,
     const_cast<uint8_t *>(&cTSWinProcCustomClothingDialog_Constructor)},
    {"cTSWinProcCustomClothingDialog_Destruct", 0x7128cd, 32, 0xa51c8dc9,
     const_cast<uint8_t *>(&cTSWinProcCustomClothingDialog_Destructor)},
    {"cTSWinProcCustomClothingDialog_DeletingDestructor", 0x7129c3, 32, 0x8ab68711,
     reinterpret_cast<void *>(&Custom::DeletingDestructor)},
    {"cTSWinProcCustomClothingDialog_QueryInterface", 0x7137c3, 32, 0xe1d6b24f,
     reinterpret_cast<void *>(&Custom::QueryInterface)},
    {"cTSWinProcCustomClothingDialog_DoWinProcMessage", 0x7129fc, 32, 0xb669addf,
     reinterpret_cast<void *>(&Custom::DoWinProcMessage)},
    {"cTSWinProcCustomClothingDialog_OnGenMessage5", 0x71473f, 32, 0xd4923d3c,
     reinterpret_cast<void *>(&Custom::OnGenMessage5)},
    {"cTSWinProcCustomClothingDialog_OnGenMessage6", 0x714ae4, 32, 0xac01c7dd,
     reinterpret_cast<void *>(&Custom::OnGenMessage6)},
    {"cTSWinProcCustomClothingDialog_OnButtonClick", 0x7147bc, 32, 0x9adbd3bd,
     reinterpret_cast<void *>(&Custom::OnButtonClick)},
    {"cTSWinProcCustomClothingDialog_LoadWindows", 0x712ecb, 32, 0x02597583,
     reinterpret_cast<void *>(&Custom::LoadWindows)},
    {"cTSWinProcCustomClothingDialog_AcceptChanges", 0x7134ac, 32, 0x2c1ef5cc,
     reinterpret_cast<void *>(&Custom::AcceptChanges)},
    {"cTSWinProcCustomClothingDialog_CancelChanges", 0x713485, 32, 0x67ca92f1,
     reinterpret_cast<void *>(&Custom::CancelChanges)},
    {"cTSWinProcCustomClothingDialog_SelectSwatch", 0x7134d8, 32, 0x6049ea81,
     reinterpret_cast<void *>(&Custom::SelectSwatch)},
    {"cTSWinProcCustomClothingDialog_IsOwned", 0x712ba6, 27, 0x25072953, reinterpret_cast<void *>(&Custom::IsOwned)},
    {"cTSWinProcCustomClothingDialog_SetTarget", 0x71382a, 20, 0x9d959fca,
     reinterpret_cast<void *>(&Custom::SetTarget)},
    {"cTSWinProcCustomClothingDialog_Bind", 0x714008, 32, 0x54b37f5f, reinterpret_cast<void *>(&Custom::Bind)},
    {"cTSWinProcCustomClothingDialog_Show", 0x714333, 32, 0x2f7f461a, reinterpret_cast<void *>(&Custom::Show)},
    {"cTSWinProcCustomClothingDialog_Accept", 0x7129e5, 23, 0xa4802d28, reinterpret_cast<void *>(&Custom::Accept)},
    {"cTSWinProcCustomClothingDialog_MarkClosed", 0x71381f, 11, 0x4035b4b5,
     reinterpret_cast<void *>(&Custom::MarkClosed)},
    {"cTSWinProcCustomClothingDialog_GetName", 0x712a63, 32, 0x8a61357e, reinterpret_cast<void *>(&Custom::GetName)},
    {"cTSWinProcCustomClothingDialog_Image", 0x712abd, 32, 0xaf96d290, reinterpret_cast<void *>(&Custom::Image)},
    {"cTSWinProcCustomClothingDialog_ShowSwatches", 0x7135c5, 32, 0x023da139,
     reinterpret_cast<void *>(&Custom::ShowSwatches)},
    {"cTSWinProcCustomClothingDialog_TurnPage", 0x712d5a, 32, 0x59c8972e, reinterpret_cast<void *>(&Custom::TurnPage)},
    {"cTSWinProcCustomClothingDialog_UpdateSwatchButtons", 0x71448e, 32, 0x594242ba,
     reinterpret_cast<void *>(&Custom::UpdateSwatchButtons)},
    {"cTSWinProcCustomClothingDialog_MaterialName", 0x712bc1, 32, 0x3b6ecf04,
     reinterpret_cast<void *>(&Custom::MaterialName)},
    {"cTSWinProcCustomClothingDialog_SewOutfit", 0x71383e, 32, 0x2af46e54,
     reinterpret_cast<void *>(&Custom::SewOutfit)},
    // free functions
    {"CreateSewClothingDialog", 0x7106c1, 32, 0x68794791, reinterpret_cast<void *>(&CreateSewClothingDialog)},
    {"CreateCustomClothingDialog", 0x712a1d, 32, 0x42d12117, reinterpret_cast<void *>(&CreateCustomClothingDialog)},
    {"SetRadioButton", 0x5dc81a, 32, 0x50741d71, reinterpret_cast<void *>(&SetRadioButton)},
};

} // namespace

REGISTER_HOOKS(kHooks);
