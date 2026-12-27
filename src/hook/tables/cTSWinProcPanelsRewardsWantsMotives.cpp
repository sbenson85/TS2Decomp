// The live mode panel's motives, wants and fears, and rewards sub-panels, with the parts only they use.
#include "hook/hooks.h"
#include "ui/ChildWindows.h"
#include "ui/MotiveSimKinds.h"
#include "ui/cTSWinProcAddToInventoryPanel.h"
#include "ui/cTSWinProcPanelMotives.h"
#include "ui/cTSWinProcPanelRewards.h"
#include "ui/cTSWinProcPanelWantsAndFears.h"
#include "ui/cTSWinProcWantThumbnail.h"

#pragma comment(linker, "/include:??0cTSWinProcPanelMotives@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSWinProcPanelMotives@@UAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcPanelWantsAndFears@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSWinProcPanelWantsAndFears@@UAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcWantThumbnail@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSWinProcWantThumbnail@@UAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcPanelRewards@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSWinProcPanelRewards@@UAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcAddToInventoryPanel@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSWinProcAddToInventoryPanel@@UAE@XZ")

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcPanelMotives_ctor", 0x622706, 32, 0xb39c0547, const_cast<uint8_t *>(&cTSWinProcPanelMotives_Constructor)},
    {"cTSWinProcPanelMotives_dtor", 0x62284a, 32, 0xfeb33044, const_cast<uint8_t *>(&cTSWinProcPanelMotives_Destructor)},
    {"cTSWinProcPanelMotives_DeletingDestructor", 0x62289c, 31, 0xb717e254, reinterpret_cast<void *>(&cTSWinProcPanelMotivesAdapters::DeletingDestructor)},
    {"cTSWinProcPanelMotives_Create", 0x622bee, 32, 0x989ea871, reinterpret_cast<void *>(&cTSWinProcPanelMotives::Create)},
    {"cTSWinProcPanelMotives_QueryInterface", 0x622dfd, 32, 0xea208089, reinterpret_cast<void *>(&cTSWinProcPanelMotivesAdapters::QueryInterface)},
    {"cTSWinProcPanelMotives_DoWinProcMessage", 0x622b6e, 32, 0xd90aa13f, reinterpret_cast<void *>(&cTSWinProcPanelMotivesAdapters::DoWinProcMessage)},
    {"cTSWinProcPanelMotives_OnGenMessage5", 0x623aea, 32, 0xa27912ad, reinterpret_cast<void *>(&cTSWinProcPanelMotivesAdapters::OnGenMessage5)},
    {"cTSWinProcPanelMotives_OnGenMessage6", 0x623f0b, 32, 0x0f9c32e0, reinterpret_cast<void *>(&cTSWinProcPanelMotivesAdapters::OnGenMessage6)},
    {"cTSWinProcPanelMotives_UnidentifiedPanel10", 0x623223, 32, 0x182f9c4b, reinterpret_cast<void *>(&cTSWinProcPanelMotivesAdapters::SetWantsShown)},
    {"cTSWinProcPanelMotives_AddBar", 0x6228bb, 32, 0x2c6e7297, MemberAddress<&cTSWinProcPanelMotives::AddBar>()},
    {"cTSWinProcPanelMotives_Refresh", 0x622e65, 32, 0x3001c6ee, MemberAddress<&cTSWinProcPanelMotives::Refresh>()},
    {"IsServo", 0x54b290, 32, 0x6e30d715, reinterpret_cast<void *>(&IsServo)},
    {"IsFamiliarNeighbor", 0x54b330, 32, 0xbeba0f86,
     reinterpret_cast<void *>(&IsFamiliarNeighbor)},
    {"IsFamiliar", 0x54b3e0, 32, 0xde516fd6, reinterpret_cast<void *>(&IsFamiliar)},
    {"cTSWinProcWantThumbnail_ctor", 0x662af4, 32, 0x28527056, const_cast<uint8_t *>(&cTSWinProcWantThumbnail_Constructor)},
    {"cTSWinProcWantThumbnail_dtor", 0x662cef, 32, 0xfc0ec5c3, const_cast<uint8_t *>(&cTSWinProcWantThumbnail_Destructor)},
    {"cTSWinProcWantThumbnail_DeletingDestructor", 0x662e58, 31, 0x4ca6ca78, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::DeletingDestructor)},
    {"cTSWinProcWantThumbnail_QueryInterface", 0x6646f3, 32, 0x35b4f949, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::QueryInterface)},
    {"cTSWinProcWantThumbnail_DoWinProcMessage", 0x663462, 32, 0xb7de7d7c, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::DoWinProcMessage)},
    {"cTSWinProcWantThumbnail_OnGenMessage5", 0x666ff5, 32, 0xa660b309, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::OnGenMessage5)},
    {"cTSWinProcWantThumbnail_OnGenMessage6", 0x6673b3, 32, 0xe5ea6922, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::OnGenMessage6)},
    {"cTSWinProcWantThumbnail_OnCommand", 0x667162, 32, 0xd9c51b2c, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::OnCommand)},
    {"cTSWinProcWantThumbnail_SetWant", 0x664bb9, 32, 0x1f3bd29b, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::SetWant)},
    {"cTSWinProcWantThumbnail_SetLocked", 0x664aeb, 32, 0xe9c01fad, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::SetLocked)},
    {"cTSWinProcWantThumbnail_SetSelected", 0x664b4c, 30, 0x4b0afd6b, reinterpret_cast<void *>(&cTSWinProcWantThumbnailAdapters::SetSelected)},
    {"cTSWinProcWantThumbnail_ShowPicture", 0x664cf7, 32, 0x3c8902f7, MemberAddress<&cTSWinProcWantThumbnail::ShowPicture>()},
    {"cTSWinProcWantThumbnail_ShowButton", 0x663507, 28, 0x5a511163, MemberAddress<&cTSWinProcWantThumbnail::ShowButton>()},
    {"cTSWinProcWantThumbnail_RedrawFrame", 0x664796, 16, 0x98984f92, MemberAddress<&cTSWinProcWantThumbnail::RedrawFrame>()},
    {"cTSWinProcWantThumbnail_StopAnimations", 0x665553, 32, 0x80ad7fbe, MemberAddress<&cTSWinProcWantThumbnail::StopAnimations>()},
    {"cTSWinProcPanelWantsAndFears_ctor", 0x662950, 32, 0xb4da29a1, const_cast<uint8_t *>(&cTSWinProcPanelWantsAndFears_Constructor)},
    {"cTSWinProcPanelWantsAndFears_dtor", 0x662b72, 32, 0x2ca4e073, const_cast<uint8_t *>(&cTSWinProcPanelWantsAndFears_Destructor)},
    {"cTSWinProcPanelWantsAndFears_DeletingDestructor", 0x662e14, 32, 0x2779d8ad, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::DeletingDestructor)},
    {"cTSWinProcPanelWantsAndFears_Create", 0x663523, 32, 0x7f8906fa, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFears::Create)},
    {"cTSWinProcPanelWantsAndFears_QueryInterface", 0x664653, 32, 0x267d1ddf, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::QueryInterface)},
    {"cTSWinProcPanelWantsAndFears_DoWinProcMessage", 0x663113, 32, 0x24e83422, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::DoWinProcMessage)},
    {"cTSWinProcPanelWantsAndFears_OnGenMessage5", 0x666a43, 32, 0xf08bf779, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::OnGenMessage5)},
    {"cTSWinProcPanelWantsAndFears_OnGenMessage6", 0x667313, 32, 0xddcb2964, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::OnGenMessage6)},
    {"cTSWinProcPanelWantsAndFears_UnidentifiedPanel4", 0x6647a6, 32, 0x226a6bf6, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::UnidentifiedPanel4)},
    {"cTSWinProcPanelWantsAndFears_GetSubPanel", 0x662e77, 12, 0x243066d4, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::GetSubPanel)},
    {"cTSWinProcPanelWantsAndFears_SetNeighbor", 0x664b24, 15, 0x25b06c88, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::SetNeighbor)},
    {"cTSWinProcPanelWantsAndFears_UnidentifiedSlot5", 0x664b6a, 13, 0x4da1e607, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::SetPopupBesidePanel)},
    {"cTSWinProcPanelWantsAndFears_UnidentifiedSlot6", 0x664b92, 26, 0xaca3b55c, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::SetScoreIsEmpty)},
    {"cTSWinProcPanelWantsAndFears_UnidentifiedSlot7", 0x664bac, 13, 0x1d9e9d5a, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::SetPopupForOuting)},
    {"cTSWinProcPanelWantsAndFears_Animate", 0x665de6, 32, 0xfd648167, reinterpret_cast<void *>(&cTSWinProcPanelWantsAndFearsAdapters::Animate)},
    {"cTSWinProcPanelWantsAndFears_LayoutFor", 0x663569, 32, 0xf9d5617e, MemberAddress<&cTSWinProcPanelWantsAndFears::LayoutFor>()},
    {"cTSWinProcPanelWantsAndFears_GetLayout", 0x6635f8, 32, 0x6f64f5ea, MemberAddress<&cTSWinProcPanelWantsAndFears::GetLayout>()},
    {"cTSWinProcPanelWantsAndFears_LayoutWindow", 0x6635ad, 32, 0x5d22e1e3, MemberAddress<&cTSWinProcPanelWantsAndFears::LayoutWindow>()},
    {"cTSWinProcPanelWantsAndFears_HideLayout", 0x66384c, 32, 0x71d1ba5c, MemberAddress<&cTSWinProcPanelWantsAndFears::HideLayout>()},
    {"cTSWinProcPanelWantsAndFears_ShowLayout", 0x665144, 32, 0x3126b302, MemberAddress<&cTSWinProcPanelWantsAndFears::ShowLayout>()},
    {"cTSWinProcPanelWantsAndFears_MakeThumbnail", 0x662fcc, 32, 0x4be97e7d, MemberAddress<&cTSWinProcPanelWantsAndFears::MakeThumbnail>()},
    {"cTSWinProcPanelWantsAndFears_Refresh", 0x6656d8, 32, 0x40832ead, MemberAddress<&cTSWinProcPanelWantsAndFears::Refresh>()},
    {"cTSWinProcPanelWantsAndFears_RefreshWant", 0x666802, 32, 0xbc231d8c, MemberAddress<&cTSWinProcPanelWantsAndFears::RefreshWant>()},
    {"cTSWinProcPanelWantsAndFears_RefreshFear", 0x665a41, 32, 0xce58571e, MemberAddress<&cTSWinProcPanelWantsAndFears::RefreshFear>()},
    {"cTSWinProcPanelWantsAndFears_ClearOtherLayouts", 0x662f1e, 32, 0x61d58505, MemberAddress<&cTSWinProcPanelWantsAndFears::ClearOtherLayouts>()},
    {"cTSWinProcPanelWantsAndFears_SelectWant", 0x6652be, 32, 0xccc0241b, MemberAddress<&cTSWinProcPanelWantsAndFears::SelectWant>()},
    {"cTSWinProcPanelWantsAndFears_SelectNothing", 0x6639ae, 8, 0xfc72139b, MemberAddress<&cTSWinProcPanelWantsAndFears::SelectNothing>()},
    {"cTSWinProcPanelWantsAndFears_LockWant", 0x6639b6, 32, 0x285a6575, MemberAddress<&cTSWinProcPanelWantsAndFears::LockWant>()},
    {"cTSWinProcPanelWantsAndFears_UnlockWant", 0x66560d, 32, 0x53735c59, MemberAddress<&cTSWinProcPanelWantsAndFears::UnlockWant>()},
    {"cTSWinProcPanelWantsAndFears_LockLimit", 0x663692, 32, 0xd7c9a562, MemberAddress<&cTSWinProcPanelWantsAndFears::LockLimit>()},
    {"cTSWinProcPanelWantsAndFears_SlotsOf", 0x6636dc, 32, 0x7972cb94, MemberAddress<&cTSWinProcPanelWantsAndFears::SlotsOf>()},
    {"cTSWinProcPanelWantsAndFears_AddLockedSlots", 0x665c16, 32, 0xc4df7a45, MemberAddress<&cTSWinProcPanelWantsAndFears::AddLockedSlots>()},
    {"cTSWinProcPanelWantsAndFears_RemoveLockedSlots", 0x665d21, 32, 0x66cabeed, MemberAddress<&cTSWinProcPanelWantsAndFears::RemoveLockedSlots>()},
    {"cTSWinProcPanelWantsAndFears_UnlockOverLimit", 0x662e83, 32, 0xeafda3d4, MemberAddress<&cTSWinProcPanelWantsAndFears::UnlockOverLimit>()},
    {"WantSlotVisitors_SetFadeTimes", 0x664acc, 31, 0xf06fae9f, reinterpret_cast<void *>(&WantSlotVisitors::SetFadeTimes)},
    {"WantSlotVisitors_Hide", 0x6637f3, 19, 0xc4edaf0e, reinterpret_cast<void *>(&WantSlotVisitors::Hide)},
    {"WantSlotVisitors_HideAtOnce", 0x663806, 32, 0x79dc9cec, reinterpret_cast<void *>(&WantSlotVisitors::HideAtOnce)},
    {"WantSlotVisitors_Show", 0x6650e7, 21, 0x38a15c77, reinterpret_cast<void *>(&WantSlotVisitors::Show)},
    {"WantSlotVisitors_ShowAtOnce", 0x6650fc, 32, 0xb26ee06c, reinterpret_cast<void *>(&WantSlotVisitors::ShowAtOnce)},
    {"cTSWinProcPanelRewards_ctor", 0x667b4e, 32, 0xa0265026, const_cast<uint8_t *>(&cTSWinProcPanelRewards_Constructor)},
    {"cTSWinProcPanelRewards_dtor", 0x6681bd, 32, 0xfa835a37, const_cast<uint8_t *>(&cTSWinProcPanelRewards_Destructor)},
    {"cTSWinProcPanelRewards_DeletingDestructor", 0x6683f2, 31, 0x3f3580b8, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::DeletingDestructor)},
    {"cTSWinProcPanelRewards_Create", 0x669ce1, 32, 0x324575d8, reinterpret_cast<void *>(&cTSWinProcPanelRewards::Create)},
    {"cTSWinProcPanelRewards_QueryInterface", 0x66b790, 32, 0x1bbfde0d, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::QueryInterface)},
    {"cTSWinProcPanelRewards_DoWinProcMessage", 0x669a45, 32, 0xe1db5fca, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::DoWinProcMessage)},
    {"cTSWinProcPanelRewards_OnGenMessage5", 0x66f27d, 32, 0x2341d899, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::OnGenMessage5)},
    {"cTSWinProcPanelRewards_OnGenMessage6", 0x66feb7, 32, 0x2b6af24f, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::OnGenMessage6)},
    {"cTSWinProcPanelRewards_OnCommand", 0x66fbaa, 32, 0x55ae7efa, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::OnCommand)},
    {"cTSWinProcPanelRewards_OnButton", 0x66f68f, 32, 0xa7014f8e, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::OnButton)},
    {"cTSWinProcPanelRewards_UnidentifiedPanel4", 0x66bbd1, 32, 0x07aae50c, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::UnidentifiedPanel4)},
    {"cTSWinProcPanelRewards_SetShown", 0x66e409, 32, 0x6a71fdf8, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::SetShown)},
    {"cTSWinProcPanelRewards_UnidentifiedPanel9", 0x66b456, 32, 0x04c06bd3, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::UnidentifiedPanel9)},
    {"cTSWinProcPanelRewards_UnidentifiedPanel10", 0x66d107, 32, 0xf06e1a72, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::SetWantsShown)},
    {"cTSWinProcPanelRewards_SetEnabled", 0x66d09d, 32, 0x376b61ea, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::SetEnabled)},
    {"cTSWinProcPanelRewards_ShowModeControls", 0x66c239, 32, 0xfdc896e6, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::ShowModeControls)},
    {"cTSWinProcPanelRewards_RefreshModeControls", 0x668ac4, 31, 0xd70225b6, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::RefreshModeControls)},
    {"cTSWinProcPanelRewards_DoMessage", 0x66964e, 32, 0x47706174, reinterpret_cast<void *>(&cTSWinProcPanelRewardsAdapters::DoMessage)},
    {"cTSWinProcPanelRewards_IsEnabled", 0x66a378, 8, 0x9a8df007, MemberAddress<&cTSWinProcPanelRewards::IsEnabled>()},
    {"cTSWinProcPanelRewards_IsModeAvailable", 0x669b39, 32, 0xf8042da8, MemberAddress<&cTSWinProcPanelRewards::IsModeAvailable>()},
    {"cTSWinProcPanelRewards_UpdateUndoButtons", 0x66c11e, 32, 0xdfdfe5ce, MemberAddress<&cTSWinProcPanelRewards::UpdateUndoButtons>()},
    {"cTSWinProcPanelRewards_SetSelectedObject", 0x66c662, 32, 0x88e19a58, MemberAddress<&cTSWinProcPanelRewards::SetSelectedObject>()},
    {"cTSWinProcPanelRewards_EnableAspirationButtons", 0x66c6f0, 32, 0xbbb579ff, MemberAddress<&cTSWinProcPanelRewards::EnableAspirationButtons>()},
    {"cTSWinProcPanelRewards_ShowMode", 0x66c91f, 32, 0x0720b2e3, MemberAddress<&cTSWinProcPanelRewards::ShowMode>()},
    {"cTSWinProcPanelRewards_SetPersonId", 0x66cf89, 32, 0xf0cedf40, MemberAddress<&cTSWinProcPanelRewards::SetPersonId>()},
    {"cTSWinProcPanelRewards_ShowAddToInventory", 0x66e8c5, 32, 0xfec9b138, MemberAddress<&cTSWinProcPanelRewards::ShowAddToInventory>()},
    {"cTSWinProcAddToInventoryPanel_ctor", 0x6676ea, 32, 0x59adb0d0, const_cast<uint8_t *>(&cTSWinProcAddToInventoryPanel_Constructor)},
    {"cTSWinProcAddToInventoryPanel_dtor", 0x667d3e, 32, 0x98009e60, const_cast<uint8_t *>(&cTSWinProcAddToInventoryPanel_Destructor)},
    {"cTSWinProcAddToInventoryPanel_DeletingDestructor", 0x6682ad, 31, 0x06db6a39, reinterpret_cast<void *>(&cTSWinProcAddToInventoryPanelAdapters::DeletingDestructor)},
    {"cTSWinProcAddToInventoryPanel_OnGenMessage5", 0x66ecf6, 32, 0xccc0d58f, reinterpret_cast<void *>(&cTSWinProcAddToInventoryPanelAdapters::OnGenMessage5)},
    {"cTSWinProcAddToInventoryPanel_OnGenMessage6", 0x66fcbf, 29, 0xc2f88066, reinterpret_cast<void *>(&cTSWinProcAddToInventoryPanelAdapters::OnGenMessage6)},
    {"cTSWinProcAddToInventoryPanel_OnButton", 0x66f4dc, 32, 0x406126f7, reinterpret_cast<void *>(&cTSWinProcAddToInventoryPanelAdapters::OnButton)},
    {"cTSWinProcAddToInventoryPanel_ShowObject", 0x66e523, 32, 0x3fcfdcef, reinterpret_cast<void *>(&cTSWinProcAddToInventoryPanelAdapters::ShowObject)},
    {"AttachChildWinProc", 0x741f4e, 32, 0x5ef7e5cc, reinterpret_cast<void *>(&AttachChildWinProc)},
    {"IsChildVisible", 0x935195, 32, 0xa039c5df, reinterpret_cast<void *>(&IsChildVisible)},
};
REGISTER_HOOKS(kHooks);

} // namespace
