#include "hook/hooks.h"
#include "ui/cTSWinProcObjectThumbnail.h"
#include "ui/cTSWinProcSelectItemsDialog.h"

#pragma comment(linker, "/include:??0cTSWinProcSelectItemsDialog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcObjectThumbnail@@QAE@XZ")

// The dialog that picks one or several objects from a grid, and the thumbnail in its cells: real classes. SetTarget,
// MarkClosed and SetSpendsFunds are folded with other classes' and not hooked.
namespace {

using CellAdapters = cTSWinProcObjectThumbnailAdapters;
using DialogAdapters = cTSWinProcSelectItemsDialogAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcObjectThumbnail_Constructor", 0x6caadf, 32, 0x9def090f,
     const_cast<uint8_t *>(&cTSWinProcObjectThumbnail_Constructor)},
    {"cTSWinProcObjectThumbnail_Destructor", 0x6cac3b, 32, 0x958afe40,
     const_cast<uint8_t *>(&cTSWinProcObjectThumbnail_Destructor)},
    {"cTSWinProcObjectThumbnail_QueryInterface", 0x6cb254, 32, 0x09bea9d2,
     reinterpret_cast<void *>(&CellAdapters::QueryInterface)},
    {"cTSWinProcObjectThumbnail_DeletingDestructor", 0x6cadb1, 31, 0x8350739b,
     reinterpret_cast<void *>(&CellAdapters::DeletingDestructor)},
    {"cTSWinProcObjectThumbnail_OnGenMessage5", 0x6cbee3, 32, 0xc226faf2,
     reinterpret_cast<void *>(&CellAdapters::OnGenMessage5)},
    {"cTSWinProcObjectThumbnail_OnGenMessage6", 0x6cc449, 32, 0xcfbcced6,
     reinterpret_cast<void *>(&CellAdapters::OnGenMessage6)},
    {"cTSWinProcObjectThumbnail_OnCommand", 0x6cc21e, 32, 0xf9dcfcec,
     reinterpret_cast<void *>(&CellAdapters::OnCommand)},
    {"cTSWinProcObjectThumbnail_SetObjectId", 0x6cb677, 32, 0xc75df4d4,
     reinterpret_cast<void *>(&CellAdapters::SetObjectId)},
    {"cTSWinProcObjectThumbnail_SetSelected", 0x6cb773, 32, 0x2b6c71bb,
     reinterpret_cast<void *>(&CellAdapters::SetSelected)},
    {"cTSWinProcObjectThumbnail_IsSelected", 0x6cb189, 15, 0x39b6dc06,
     reinterpret_cast<void *>(&CellAdapters::IsSelected)},
    {"cTSWinProcObjectThumbnail_SetEnabled", 0x6cb62b, 32, 0xc9bc9d7b,
     reinterpret_cast<void *>(&CellAdapters::SetEnabled)},
    {"cTSWinProcObjectThumbnail_SetFrame", 0x6cb58e, 32, 0x12a0d08a, reinterpret_cast<void *>(&CellAdapters::SetFrame)},
    {"cTSWinProcObjectThumbnail_SetPriceOptions", 0x6cb7b0, 17, 0x062d995e,
     reinterpret_cast<void *>(&CellAdapters::SetPriceOptions)},
    {"cTSWinProcObjectThumbnail_Refresh", 0x6cb311, 32, 0x70ffba7f, reinterpret_cast<void *>(&CellAdapters::Refresh)},
    {"GetObjectPrice", 0x6cb047, 32, 0xe7d40af4, reinterpret_cast<void *>(&GetObjectPrice)},
    {"cTSWinProcSelectItemsDialog_Constructor", 0x6cab36, 32, 0xc51c3cef,
     const_cast<uint8_t *>(&cTSWinProcSelectItemsDialog_Constructor)},
    {"cTSWinProcSelectItemsDialog_Destructor", 0x6caceb, 32, 0xab24acb8,
     const_cast<uint8_t *>(&cTSWinProcSelectItemsDialog_Destructor)},
    {"cTSWinProcSelectItemsDialog_Create", 0x6caf7d, 32, 0xb5a5c709,
     reinterpret_cast<void *>(&cTSWinProcSelectItemsDialog::Create)},
    {"cTSWinProcSelectItemsDialog_QueryInterface", 0x6cb299, 32, 0xa8332394,
     reinterpret_cast<void *>(&DialogAdapters::QueryInterface)},
    {"cTSWinProcSelectItemsDialog_DeletingDestructor", 0x6cadd0, 32, 0x55cc1edd,
     reinterpret_cast<void *>(&DialogAdapters::DeletingDestructor)},
    {"cTSWinProcSelectItemsDialog_OnGenMessage5", 0x6cbfdc, 32, 0x48b09e6d,
     reinterpret_cast<void *>(&DialogAdapters::OnGenMessage5)},
    {"cTSWinProcSelectItemsDialog_OnGenMessage6", 0x6cc48c, 32, 0xea872fdd,
     reinterpret_cast<void *>(&DialogAdapters::OnGenMessage6)},
    {"cTSWinProcSelectItemsDialog_OnCommand", 0x6cc271, 32, 0x0d532af2,
     reinterpret_cast<void *>(&DialogAdapters::OnCommand)},
    {"cTSWinProcSelectItemsDialog_GetItemCount", 0x6cb022, 32, 0xe8e8f6df,
     reinterpret_cast<void *>(&DialogAdapters::GetItemCount)},
    {"cTSWinProcSelectItemsDialog_SetPage", 0x6cb55a, 30, 0xeccaaad7,
     reinterpret_cast<void *>(&DialogAdapters::SetPage)},
    {"cTSWinProcSelectItemsDialog_PopulateCell", 0x6cb7c1, 32, 0xafb21ad7,
     reinterpret_cast<void *>(&DialogAdapters::PopulateCell)},
    {"cTSWinProcSelectItemsDialog_CreateCell", 0x6cae2b, 32, 0x2d53e07d,
     reinterpret_cast<void *>(&DialogAdapters::CreateCell)},
    {"cTSWinProcSelectItemsDialog_OnGridCommand", 0x6cc1e3, 32, 0xe695729f,
     reinterpret_cast<void *>(&DialogAdapters::OnGridCommand)},
    {"cTSWinProcSelectItemsDialog_LoadDialog", 0x6cb0be, 32, 0xddd87645,
     reinterpret_cast<void *>(&DialogAdapters::LoadDialog)},
    {"cTSWinProcSelectItemsDialog_UpdateFunds", 0x6cbcc0, 32, 0x57e2d687,
     reinterpret_cast<void *>(&DialogAdapters::UpdateFunds)},
    {"cTSWinProcSelectItemsDialog_ShowDescription", 0x6cba81, 32, 0x81581572,
     reinterpret_cast<void *>(&DialogAdapters::ShowDescription)},
    {"cTSWinProcSelectItemsDialog_AcceptChoice", 0x6cb1bf, 32, 0x0eaf748c,
     reinterpret_cast<void *>(&DialogAdapters::AcceptChoice)},
    {"cTSWinProcSelectItemsDialog_CancelChoice", 0x6cb198, 32, 0xb0d2a788,
     reinterpret_cast<void *>(&DialogAdapters::CancelChoice)},
    {"cTSWinProcSelectItemsDialog_SetAcceptEnabled", 0x6caf5b, 32, 0xd7cf15ef,
     reinterpret_cast<void *>(&DialogAdapters::SetAcceptEnabled)},
    {"cTSWinProcSelectItemsDialog_Bind", 0x6cb6a6, 32, 0x76b4c49f, reinterpret_cast<void *>(&DialogAdapters::Bind)},
    {"cTSWinProcSelectItemsDialog_Show", 0x6cb8d0, 32, 0x6d0699c2, reinterpret_cast<void *>(&DialogAdapters::Show)},
    {"cTSWinProcSelectItemsDialog_Accept", 0x6cadf2, 26, 0x271fc45d, reinterpret_cast<void *>(&DialogAdapters::Accept)},
    {"cTSWinProcSelectItemsDialog_GetName", 0x6cafc8, 32, 0x96bb8382,
     reinterpret_cast<void *>(&DialogAdapters::GetName)},
    {"cTSWinProcSelectItemsDialog_CanAfford", 0x6cae0c, 31, 0xd8c7ab08,
     MemberAddress<&cTSWinProcSelectItemsDialog::CanAfford>()},
    {"cTSWinProcSelectItemsDialog_ShowRemaining", 0x6cbdc1, 32, 0xb05e2600,
     MemberAddress<&cTSWinProcSelectItemsDialog::ShowRemaining>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
