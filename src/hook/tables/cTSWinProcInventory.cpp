#include "hook/hooks.h"
#include "ui/ObjectRewards.h"
#include "ui/UIImageGray.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"
#include "ui/cTSWinProcInventory.h"
#include "ui/cTSWinProcInventoryPopup.h"

#pragma comment(linker, "/include:??0cTSWinProcGridThumbnail@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcGrid2@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcInventoryPanelBase@@QAE@PAVcITSWinProcPanelRewards@@@Z")
#pragma comment(linker, "/include:??0cTSWinProcInventory@@QAE@PAVcITSWinProcPanelRewards@@@Z")
#pragma comment(linker, "/include:??0cTSWinProcInventoryPopup@@QAE@I@Z")

// The grid of a sim's inventory in the rewards panel, its base classes, its callout, and the helpers they were the first
// to need.
namespace {

using GridThumbnailAdapters = cTSWinProcGridThumbnailAdapters;
using PanelBaseAdapters = cTSWinProcInventoryPanelBaseAdapters;
using InventoryAdapters = cTSWinProcInventoryAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcGridThumbnail_ctor", 0x601bcb, 32, 0xaaabb7e2,
     const_cast<uint8_t *>(&cTSWinProcGridThumbnail_Constructor)},
    {"cTSWinProcGridThumbnail_dtor", 0x601da0, 32, 0x4d42e22f,
     const_cast<uint8_t *>(&cTSWinProcGridThumbnail_Destructor)},
    {"cTSWinProcGridThumbnail_OnGenMessage5", 0x75dd0a, 32, 0x661d564e,
     reinterpret_cast<void *>(&GridThumbnailAdapters::OnGenMessage5)},
    {"cTSWinProcGridThumbnail_OnGenMessage6", 0x75de32, 32, 0x328d7505,
     reinterpret_cast<void *>(&GridThumbnailAdapters::OnGenMessage6)},
    {"cTSWinProcGridThumbnail_OnCommand", 0x75dd91, 32, 0x50a666bc,
     reinterpret_cast<void *>(&GridThumbnailAdapters::OnCommand)},
    {"cTSWinProcGridThumbnail_SetTooltip", 0x75dcea, 32, 0xc48506ce,
     reinterpret_cast<void *>(&GridThumbnailAdapters::SetTooltip)},
    {"cTSWinProcGrid2_ctor", 0x601ba5, 32, 0xce0f404a, const_cast<uint8_t *>(&cTSWinProcGrid2_Constructor)},
    {"cTSWinProcGrid2_CreateCell", 0x746c48, 32, 0x004e3a3f,
     reinterpret_cast<void *>(&cTSWinProcGrid2Adapters::CreateCell)},
    {"ui_image_ConvertToGray", 0x742865, 32, 0xbfdff064, reinterpret_cast<void *>(&ui_image::ConvertToGray)},
    {"IsAspirationReward_Object", 0x777e55, 32, 0xe36c23f8,
     reinterpret_cast<void *>(static_cast<bool (*)(cITSObject *)>(&IsAspirationReward))},
    {"IsAspirationReward_Selector", 0x777e7b, 32, 0x64bd7760,
     reinterpret_cast<void *>(static_cast<bool (*)(cITSObjectSelector *)>(&IsAspirationReward))},
    {"cTSWinProcInventoryPanelBase_ctor", 0x667a38, 32, 0xa2fc19b3,
     const_cast<uint8_t *>(&cTSWinProcInventoryPanelBase_Constructor)},
    {"cTSWinProcInventoryPanelBase_dtor", 0x6680f2, 23, 0x37562626,
     const_cast<uint8_t *>(&cTSWinProcInventoryPanelBase_Destructor)},
    {"cTSWinProcInventoryPanelBase_QueryInterface", 0x66b6cf, 32, 0x02439232,
     reinterpret_cast<void *>(&PanelBaseAdapters::QueryInterface)},
    {"cTSWinProcInventoryPanelBase_DoWinProcMessage", 0x669a0c, 32, 0x5dccc08b,
     reinterpret_cast<void *>(&PanelBaseAdapters::DoWinProcMessage)},
    {"cTSWinProcInventoryPanelBase_OnGenMessage5", 0x66f08e, 32, 0xb5f08a32,
     reinterpret_cast<void *>(&PanelBaseAdapters::OnGenMessage5)},
    {"cTSWinProcInventoryPanelBase_OnGenMessage6", 0x66fe34, 32, 0x49bc57b5,
     reinterpret_cast<void *>(&PanelBaseAdapters::OnGenMessage6)},
    {"cTSWinProcInventoryPanelBase_OnSizeChanged", 0x66ff36, 11, 0xf2319241,
     reinterpret_cast<void *>(&PanelBaseAdapters::OnSizeChanged)},
    {"cTSWinProcInventoryPanelBase_SetItemsEnabled", 0x66d090, 13, 0x0ae576a4,
     reinterpret_cast<void *>(&PanelBaseAdapters::SetItemsEnabled)},
    {"cTSWinProcInventoryPanelBase_IsEmpty", 0x66a36c, 12, 0x19de0bcc,
     reinterpret_cast<void *>(&PanelBaseAdapters::IsEmpty)},
    {"cTSWinProcInventoryPanelBase_GetPersonId", 0x669646, 8, 0x25e80321,
     reinterpret_cast<void *>(&PanelBaseAdapters::GetPersonId)},
    {"cTSWinProcInventoryPanelBase_SetPersonId", 0x66d714, 15, 0x511bb24c,
     reinterpret_cast<void *>(&PanelBaseAdapters::SetPersonId)},
    {"cTSWinProcInventoryPanelBase_GetPerson", 0x6695c3, 32, 0x1c61c89c,
     reinterpret_cast<void *>(&PanelBaseAdapters::GetPerson)},
    {"cTSWinProcInventoryPanelBase_GetInventory", 0x669d9f, 32, 0xc6d7007f,
     reinterpret_cast<void *>(&PanelBaseAdapters::GetInventory)},
    {"cTSWinProcInventoryPanelBase_IsItemLocked", 0x66a38b, 13, 0x02636304,
     reinterpret_cast<void *>(&PanelBaseAdapters::IsItemLocked)},
    {"cTSWinProcInventoryPanelBase_IsItemUsable", 0x66a398, 9, 0x5b909f9f,
     reinterpret_cast<void *>(&PanelBaseAdapters::IsItemUsable)},
    {"cTSWinProcInventoryPanelBase_RecheckWants", 0x66b82e, 32, 0x563f50ab,
     reinterpret_cast<void *>(&PanelBaseAdapters::RecheckWants)},
    {"cTSWinProcInventoryPanelBase_LoadItemObject", 0x669307, 30, 0x8e36c1c9,
     reinterpret_cast<void *>(&PanelBaseAdapters::LoadItemObject)},
    {"cTSWinProcInventory_ctor", 0x667902, 32, 0xf5f88ef6, const_cast<uint8_t *>(&cTSWinProcInventory_Constructor)},
    {"cTSWinProcInventory_dtor", 0x667fe3, 32, 0x995d539b, const_cast<uint8_t *>(&cTSWinProcInventory_Destructor)},
    {"cTSWinProcInventory_QueryInterface", 0x66b63d, 32, 0x8293c65e,
     reinterpret_cast<void *>(&InventoryAdapters::QueryInterface)},
    {"cTSWinProcInventory_OnGenMessage6", 0x66fdae, 32, 0xcbc81d26,
     reinterpret_cast<void *>(&InventoryAdapters::OnGenMessage6)},
    {"cTSWinProcInventory_GetItemCount", 0x669e64, 16, 0x98bcb565,
     reinterpret_cast<void *>(&InventoryAdapters::GetItemCount)},
    {"cTSWinProcInventory_PopulateCell", 0x66e0a3, 32, 0xfdcc6fe7,
     reinterpret_cast<void *>(&InventoryAdapters::PopulateCell)},
    {"cTSWinProcInventory_HideCell", 0x66a30e, 32, 0x2c46c97f, reinterpret_cast<void *>(&InventoryAdapters::HideCell)},
    {"cTSWinProcInventory_OnGridCommand", 0x66f513, 32, 0x15465a57,
     reinterpret_cast<void *>(&InventoryAdapters::OnGridCommand)},
    {"cTSWinProcInventory_OnItemSelected", 0x66ff41, 32, 0xbd2daf4a,
     reinterpret_cast<void *>(&InventoryAdapters::OnItemSelected)},
    {"cTSWinProcInventory_CreateThumbnail", 0x66955f, 32, 0xb7e7c049,
     reinterpret_cast<void *>(&InventoryAdapters::CreateThumbnail)},
    {"cTSWinProcInventory_SetOpen", 0x66d723, 32, 0xe54cd99d, reinterpret_cast<void *>(&InventoryAdapters::SetOpen)},
    {"cTSWinProcInventory_SetItemTaken", 0x66a81e, 32, 0x484a819d,
     reinterpret_cast<void *>(&InventoryAdapters::SetItemTaken)},
    {"cTSWinProcInventory_DeleteItemObject", 0x668ae3, 32, 0xe2da1be3,
     reinterpret_cast<void *>(&InventoryAdapters::DeleteItemObject)},
    {"cTSWinProcInventory_ResetItems", 0x66908f, 32, 0x2df77b19,
     reinterpret_cast<void *>(&InventoryAdapters::ResetItems)},
    {"cTSWinProcInventory_Open", 0x66aec2, 32, 0x260b18a9, reinterpret_cast<void *>(&InventoryAdapters::Open)},
    {"cTSWinProcInventory_Close", 0x66ae33, 32, 0x8ae1422e, reinterpret_cast<void *>(&InventoryAdapters::Close)},
    {"cTSWinProcInventory_ReleaseItems", 0x668ed5, 32, 0xab7d0783,
     reinterpret_cast<void *>(&InventoryAdapters::ReleaseItems)},
    {"cTSWinProcInventory_AppendItem", 0x668433, 32, 0x0c47c34a,
     reinterpret_cast<void *>(&InventoryAdapters::AppendItem)},
    {"cTSWinProcInventoryPopup_ctor", 0x783d64, 32, 0xf6f513f8,
     const_cast<uint8_t *>(&cTSWinProcInventoryPopup_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
