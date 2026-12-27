#include "hook/hooks.h"
#include "ui/ClothingDialogShared.h"
#include "ui/SkinThumbnail.h"
#include "ui/cTSWinProcClothingDialog.h"
#include "ui/cTSWinProcClothingGrid.h"
#include "ui/cTSWinProcClothingPurchaseDialog.h"
#include "ui/cTSWinProcClothingThumbnail.h"

namespace {

using Dialog = cTSWinProcClothingDialogAdapters;
using Purchase = cTSWinProcClothingPurchaseDialogAdapters;
using Grid = cTSWinProcClothingGridAdapters;
using Thumbnail = cTSWinProcClothingThumbnailAdapters;

// The dresser's dialog, the clothing shop's, and the shop's grids and thumbnails: constructors, destructors, every slot
// body that is the class's own, and helpers. The bodies folded with other classes' (slot 30 of the first 0x1b9a50,
// OnCommand of the second 0x62d007, EnableAccept 0x6d0869, and most of the grid's and the thumbnail's) are overridden in
// our tables and not hooked; the STL instantiations they call are listed in docs/subsystems/ui-game.md.
const HookSpec kHooks[] = {
    // cTSWinProcClothingDialog
    {"cTSWinProcClothingDialog_cTSWinProcClothingDialog", 0x6cd575, 32, 0x7a53bd6f,
     const_cast<uint8_t *>(&cTSWinProcClothingDialog_Constructor)},
    {"cTSWinProcClothingDialog_Destruct", 0x6cd689, 32, 0x9300568d,
     const_cast<uint8_t *>(&cTSWinProcClothingDialog_Destructor)},
    {"cTSWinProcClothingDialog_DeletingDestructor", 0x6cd758, 32, 0xe30fc273,
     reinterpret_cast<void *>(&Dialog::DeletingDestructor)},
    {"cTSWinProcClothingDialog_QueryInterface", 0x6ce013, 32, 0x6ece51ae,
     reinterpret_cast<void *>(&Dialog::QueryInterface)},
    // TS2-Extender patches this one (ClothingDialogOnAttach); its patch then has no effect.
    {"cTSWinProcClothingDialog_OnGenMessage5", 0x6cf346, 32, 0x0a461b0f,
     reinterpret_cast<void *>(&Dialog::OnGenMessage5)},
    {"cTSWinProcClothingDialog_OnGenMessage6", 0x6cf8c1, 32, 0x452483c5,
     reinterpret_cast<void *>(&Dialog::OnGenMessage6)},
    {"cTSWinProcClothingDialog_OnCommand", 0x6cf831, 32, 0x3ebd3453, reinterpret_cast<void *>(&Dialog::OnCommand)},
    {"cTSWinProcClothingDialog_GetItemCount", 0x6cdc49, 32, 0xf3448fbb,
     reinterpret_cast<void *>(&Dialog::GetItemCount)},
    {"cTSWinProcClothingDialog_PopulateCell", 0x6cf0c8, 32, 0x0f29f0e6,
     reinterpret_cast<void *>(&Dialog::PopulateCell)},
    {"cTSWinProcClothingDialog_CreateCell", 0x6cda49, 32, 0x40841798, reinterpret_cast<void *>(&Dialog::CreateCell)},
    {"cTSWinProcClothingDialog_OnGridCommand", 0x6cf759, 32, 0xd45b22ad,
     reinterpret_cast<void *>(&Dialog::OnGridCommand)},
    {"cTSWinProcClothingDialog_Dress", 0x6cd797, 32, 0x3ecb20ac, reinterpret_cast<void *>(&Dialog::Dress)},
    {"cTSWinProcClothingDialog_LoadWindows", 0x6cdc8d, 32, 0xb0abd333, reinterpret_cast<void *>(&Dialog::LoadWindows)},
    {"cTSWinProcClothingDialog_AcceptChanges", 0x6cdd9e, 32, 0xffeb884d,
     reinterpret_cast<void *>(&Dialog::AcceptChanges)},
    // TS2-Extender patches this one (ClothingDialogOnCancel); its patch then has no effect.
    {"cTSWinProcClothingDialog_CancelChanges", 0x6cdd5a, 32, 0x0e84e7f8,
     reinterpret_cast<void *>(&Dialog::CancelChanges)},
    {"cTSWinProcClothingDialog_UpdateLayout", 0x6ce08b, 32, 0x5de8143d,
     reinterpret_cast<void *>(&Dialog::UpdateLayout)},
    {"cTSWinProcClothingDialog_SetTarget", 0x6ce6c0, 20, 0x803a90fa, reinterpret_cast<void *>(&Dialog::SetTarget)},
    {"cTSWinProcClothingDialog_Bind", 0x6ce6d4, 32, 0x436b6dca, reinterpret_cast<void *>(&Dialog::Bind)},
    // TS2-Extender patches 0x6cf20a, inside this function (ClothingDialogSetState); its patch then has no effect.
    {"cTSWinProcClothingDialog_Show", 0x6cf1c4, 32, 0x2f4835ce, reinterpret_cast<void *>(&Dialog::Show)},
    {"cTSWinProcClothingDialog_Accept", 0x6cd77a, 29, 0xd78adcee, reinterpret_cast<void *>(&Dialog::Accept)},
    {"cTSWinProcClothingDialog_MarkClosed", 0x6ce20b, 11, 0xeacab464, reinterpret_cast<void *>(&Dialog::MarkClosed)},
    {"cTSWinProcClothingDialog_GetName", 0x6cdbef, 32, 0x5046ce34, reinterpret_cast<void *>(&Dialog::GetName)},
    {"cTSWinProcClothingDialog_StorePlan", 0x6ce216, 32, 0xb617dc45, reinterpret_cast<void *>(&Dialog::StorePlan)},
    // cTSWinProcClothingPurchaseDialog
    {"cTSWinProcClothingPurchaseDialog_cTSWinProcClothingPurchaseDialog", 0x6cfc16, 32, 0x73f36c3d,
     const_cast<uint8_t *>(&cTSWinProcClothingPurchaseDialog_Constructor)},
    {"cTSWinProcClothingPurchaseDialog_Destruct", 0x6cfe0b, 32, 0x96aacf9d,
     const_cast<uint8_t *>(&cTSWinProcClothingPurchaseDialog_Destructor)},
    {"cTSWinProcClothingPurchaseDialog_DeletingDestructor", 0x6cffc8, 32, 0x9fb9469a,
     reinterpret_cast<void *>(&Purchase::DeletingDestructor)},
    {"cTSWinProcClothingPurchaseDialog_QueryInterface", 0x6d10b3, 32, 0xb9ac7fb4,
     reinterpret_cast<void *>(&Purchase::QueryInterface)},
    {"cTSWinProcClothingPurchaseDialog_OnGenMessage5", 0x6d2e9f, 32, 0x2e46a9c3,
     reinterpret_cast<void *>(&Purchase::OnGenMessage5)},
    {"cTSWinProcClothingPurchaseDialog_OnGenMessage6", 0x6d3967, 32, 0xd8e93f51,
     reinterpret_cast<void *>(&Purchase::OnGenMessage6)},
    {"cTSWinProcClothingPurchaseDialog_OnButtonClick", 0x6d34f8, 32, 0x0061db39,
     reinterpret_cast<void *>(&Purchase::OnButtonClick)},
    {"cTSWinProcClothingPurchaseDialog_LoadWindows", 0x6d0aff, 32, 0xf46a358a,
     reinterpret_cast<void *>(&Purchase::LoadWindows)},
    {"cTSWinProcClothingPurchaseDialog_AcceptChanges", 0x6d0e01, 32, 0x6c806613,
     reinterpret_cast<void *>(&Purchase::AcceptChanges)},
    {"cTSWinProcClothingPurchaseDialog_CancelChanges", 0x6d0dda, 32, 0xdf1757b2,
     reinterpret_cast<void *>(&Purchase::CancelChanges)},
    {"cTSWinProcClothingPurchaseDialog_AddToCart", 0x6d0ca1, 32, 0x3c2f1827,
     reinterpret_cast<void *>(&Purchase::AddToCart)},
    {"cTSWinProcClothingPurchaseDialog_RemoveFromCart", 0x6d0e3d, 32, 0x435686cf,
     reinterpret_cast<void *>(&Purchase::RemoveFromCart)},
    {"cTSWinProcClothingPurchaseDialog_AgeOrGenderChanged", 0x6d0eef, 32, 0x06e3745c,
     reinterpret_cast<void *>(&Purchase::AgeOrGenderChanged)},
    {"cTSWinProcClothingPurchaseDialog_ShowTab", 0x6d263e, 32, 0x98b57f49,
     reinterpret_cast<void *>(&Purchase::ShowTab)},
    {"cTSWinProcClothingPurchaseDialog_PickDefaultKey", 0x6d05a8, 32, 0x9d8476dc,
     reinterpret_cast<void *>(&Purchase::PickDefaultKey)},
    {"cTSWinProcClothingPurchaseDialog_Dress", 0x6d004c, 32, 0x5dec7d19, reinterpret_cast<void *>(&Purchase::Dress)},
    // TS2-Extender patches 0x6d292c, inside this function (CalculateBuyPartVisibility); its patch then has no effect.
    {"cTSWinProcClothingPurchaseDialog_UpdateControls", 0x6d27cf, 32, 0xda00ac1c,
     reinterpret_cast<void *>(&Purchase::UpdateControls)},
    {"cTSWinProcClothingPurchaseDialog_LayoutCurrentGrid", 0x6d2695, 32, 0x73e1004d,
     reinterpret_cast<void *>(&Purchase::LayoutCurrentGrid)},
    {"cTSWinProcClothingPurchaseDialog_GetPrice", 0x6d0a4e, 11, 0xe50e5ce0,
     reinterpret_cast<void *>(&Purchase::GetPrice)},
    {"cTSWinProcClothingPurchaseDialog_IsInCart", 0x6d0a18, 11, 0xb266e9c5,
     reinterpret_cast<void *>(&Purchase::IsInCart)},
    {"cTSWinProcClothingPurchaseDialog_IsOwned", 0x6d0a23, 27, 0xa054bc12,
     reinterpret_cast<void *>(&Purchase::IsOwned)},
    {"cTSWinProcClothingPurchaseDialog_SelectionChanged", 0x6d1419, 32, 0x914894f4,
     reinterpret_cast<void *>(&Purchase::SelectionChanged)},
    {"cTSWinProcClothingPurchaseDialog_SetTarget", 0x6d1cb2, 20, 0xf6c90f74,
     reinterpret_cast<void *>(&Purchase::SetTarget)},
    {"cTSWinProcClothingPurchaseDialog_Bind", 0x6d1d4f, 32, 0x3a064f62, reinterpret_cast<void *>(&Purchase::Bind)},
    {"cTSWinProcClothingPurchaseDialog_Show", 0x6d24bc, 32, 0x49b07eb5, reinterpret_cast<void *>(&Purchase::Show)},
    {"cTSWinProcClothingPurchaseDialog_Accept", 0x6d0009, 23, 0x9e25d494, reinterpret_cast<void *>(&Purchase::Accept)},
    {"cTSWinProcClothingPurchaseDialog_MarkClosed", 0x6d18b9, 11, 0x509dc6d4,
     reinterpret_cast<void *>(&Purchase::MarkClosed)},
    {"cTSWinProcClothingPurchaseDialog_GetName", 0x6d09be, 32, 0x79fa8afc,
     reinterpret_cast<void *>(&Purchase::GetName)},
    {"cTSWinProcClothingPurchaseDialog_GetTotal", 0x6d0a8d, 18, 0xfb55e406,
     reinterpret_cast<void *>(&Purchase::GetTotal)},
    {"cTSWinProcClothingPurchaseDialog_LoadPlan", 0x6d0bd8, 32, 0xe6ee0ef9,
     reinterpret_cast<void *>(&Purchase::LoadPlan)},
    {"cTSWinProcClothingPurchaseDialog_StorePlan", 0x6d18c4, 32, 0x2aaaf423,
     reinterpret_cast<void *>(&Purchase::StorePlan)},
    {"cTSWinProcClothingPurchaseDialog_Buy", 0x6d1907, 32, 0xe0caf3b0, reinterpret_cast<void *>(&Purchase::Buy)},
    {"cTSWinProcClothingPurchaseDialog_UpdateStock", 0x6d2d04, 32, 0xc3f13d99,
     reinterpret_cast<void *>(&Purchase::UpdateStock)},
    // cTSWinProcClothingGrid
    {"cTSWinProcClothingGrid_cTSWinProcClothingGrid", 0x6cfb4d, 32, 0xc6e19d6f,
     const_cast<uint8_t *>(&cTSWinProcClothingGrid_Constructor)},
    {"cTSWinProcClothingGrid_Destruct", 0x6cfdb4, 32, 0x9dd4eeae,
     const_cast<uint8_t *>(&cTSWinProcClothingGrid_Destructor)},
    {"cTSWinProcClothingGrid_DeletingDestructor", 0x6cffa6, 32, 0xd539d447,
     reinterpret_cast<void *>(&Grid::DeletingDestructor)},
    {"cTSWinProcClothingGrid_QueryInterface", 0x6d1058, 32, 0xf928379b,
     reinterpret_cast<void *>(&Grid::QueryInterface)},
    {"cTSWinProcClothingGrid_OnCommand", 0x6d36b7, 32, 0xa52fc91d, reinterpret_cast<void *>(&Grid::OnCommand)},
    {"cTSWinProcClothingGrid_PopulateCell", 0x6d2387, 32, 0xcb62815c, reinterpret_cast<void *>(&Grid::PopulateCell)},
    {"cTSWinProcClothingGrid_CreateCell", 0x6d0716, 32, 0xacc991e4, reinterpret_cast<void *>(&Grid::CreateCell)},
    // cTSWinProcClothingThumbnail
    {"cTSWinProcClothingThumbnail_cTSWinProcClothingThumbnail", 0x6cfd5e, 32, 0x7c53d05b,
     const_cast<uint8_t *>(&cTSWinProcClothingThumbnail_Constructor)},
    {"cTSWinProcClothingThumbnail_Destruct", 0x6cff2f, 32, 0xa91ec138,
     const_cast<uint8_t *>(&cTSWinProcClothingThumbnail_Destructor)},
    {"cTSWinProcClothingThumbnail_DeletingDestructor", 0x6cffea, 31, 0x034635ac,
     reinterpret_cast<void *>(&Thumbnail::DeletingDestructor)},
    {"cTSWinProcClothingThumbnail_QueryInterface", 0x6d110f, 32, 0x62ad59b9,
     reinterpret_cast<void *>(&Thumbnail::QueryInterface)},
    {"cTSWinProcClothingThumbnail_Refresh", 0x6d151f, 32, 0x338d1e21, reinterpret_cast<void *>(&Thumbnail::Refresh)},
    // free functions
    {"CreateClothingPurchaseDialog", 0x6d0886, 32, 0xf913da76, reinterpret_cast<void *>(&CreateClothingPurchaseDialog)},
    {"OutfitCategoryOfIndex", 0x23f55f, 32, 0x8682b49b, reinterpret_cast<void *>(&OutfitCategoryOfIndex)},
    {"SetUserDataOfTreeVisitor", 0x7447d3, 32, 0x2a193ee3, reinterpret_cast<void *>(&SetUserDataOfTreeVisitor)},
    {"SetUserDataOfTree", 0x744802, 32, 0x06cf89cf, reinterpret_cast<void *>(&SetUserDataOfTree)},
    {"SimKindName", 0x74c3f1, 32, 0xa853eabb, reinterpret_cast<void *>(&SimKindName)},
    {"SkinThumbnailId", 0x74c53e, 32, 0x26f713b1, reinterpret_cast<void *>(&SkinThumbnailId)},
    {"TonedSkinThumbnailId", 0x74c609, 32, 0xa42f1430, reinterpret_cast<void *>(&TonedSkinThumbnailId)},
    {"FirstOutfitCategory", 0x74d599, 24, 0xe2b4bb1a, reinterpret_cast<void *>(&FirstOutfitCategory)},
    {"GetSkinThumbnail", 0x74e41b, 32, 0xbafcf270, reinterpret_cast<void *>(&GetSkinThumbnail)},
    {"CreateSkinThumbnailContext", 0x74e4bf, 32, 0x990df34e, reinterpret_cast<void *>(&CreateSkinThumbnailContext)},
    {"cTSWinProcClothingDialog_Create", 0x6cdba6, 32, 0x99ba00dc,
     reinterpret_cast<void *>(&cTSWinProcClothingDialog::Create)},
};

} // namespace

REGISTER_HOOKS(kHooks);
