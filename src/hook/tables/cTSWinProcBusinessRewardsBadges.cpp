#include "hook/hooks.h"
#include "ui/cTSWinProcBadgeGrid.h"
#include "ui/cTSWinProcBadgePopup.h"
#include "ui/cTSWinProcBusinessRewardPopup.h"
#include "ui/cTSWinProcBusinessRewards.h"

#pragma comment(linker, "/include:??0cTSWinProcBusinessRewardPopup@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcBusinessRewards@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcBadgePopup@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcBadgeThumbnail@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcBadgeGrid@@QAE@XZ")

// The business rewards' dialog and the grid of talent badges, each with its popup.
namespace {

using PopupAdapters = cTSWinProcBusinessRewardPopupAdapters;
using RewardsAdapters = cTSWinProcBusinessRewardsAdapters;
using BadgePopupAdapters = cTSWinProcBadgePopupAdapters;
using ThumbnailAdapters = cTSWinProcBadgeThumbnailAdapters;
using GridAdapters = cTSWinProcBadgeGridAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcBusinessRewardPopup_ctor", 0x77c65e, 32, 0x86153e71,
     const_cast<uint8_t *>(&cTSWinProcBusinessRewardPopup_Constructor)},
    {"cTSWinProcBusinessRewardPopup_dtor", 0x77c7a1, 32, 0x3166860a,
     const_cast<uint8_t *>(&cTSWinProcBusinessRewardPopup_Destructor)},
    {"cTSWinProcBusinessRewardPopup_DeletingDestructor", 0x77c924, 32, 0x28b83732,
     reinterpret_cast<void *>(&PopupAdapters::DeletingDestructor)},
    {"cTSWinProcBusinessRewardPopup_SetContent", 0x77da19, 32, 0xc56ca34f,
     reinterpret_cast<void *>(&PopupAdapters::SetContent)},
    {"cTSWinProcBusinessRewards_ctor", 0x77c6b4, 32, 0x4ef59abb,
     const_cast<uint8_t *>(&cTSWinProcBusinessRewards_Constructor)},
    {"cTSWinProcBusinessRewards_dtor", 0x77c826, 32, 0x31d2974b,
     const_cast<uint8_t *>(&cTSWinProcBusinessRewards_Destructor)},
    {"cTSWinProcBusinessRewards_DeletingDestructor", 0x77c946, 32, 0x92a35303,
     reinterpret_cast<void *>(&RewardsAdapters::DeletingDestructor)},
    {"cTSWinProcBusinessRewards_OnGenMessage6", 0x77e1ad, 32, 0xd58c2d9f,
     reinterpret_cast<void *>(&RewardsAdapters::OnGenMessage6)},
    {"cTSWinProcBusinessRewards_OnButtonClick", 0x77e149, 32, 0x86a5338e,
     reinterpret_cast<void *>(&RewardsAdapters::OnButtonClick)},
    {"cTSWinProcBusinessRewards_LoadDialog", 0x77d808, 32, 0x21e8e21c,
     reinterpret_cast<void *>(&RewardsAdapters::LoadDialog)},
    {"cTSWinProcBusinessRewards_ShowModal", 0x77dd26, 32, 0x1162078c,
     reinterpret_cast<void *>(&RewardsAdapters::ShowModal)},
    {"cTSWinProcBusinessRewards_FilterMessage", 0x77d537, 32, 0x9fb150f3,
     reinterpret_cast<void *>(&RewardsAdapters::FilterMessage)},
    {"cTSWinProcBusinessRewards_AcceptRewards", 0x77c968, 32, 0x17194ac2,
     reinterpret_cast<void *>(&RewardsAdapters::AcceptRewards)},
    {"cTSWinProcBusinessRewards_LoadRewards", 0x77cb4a, 32, 0x037ec463,
     reinterpret_cast<void *>(&RewardsAdapters::LoadRewards)},
    {"cTSWinProcBusinessRewards_CreatePanels", 0x77d489, 32, 0x95b8047e,
     reinterpret_cast<void *>(&RewardsAdapters::CreatePanels)},
    {"cTSWinProcBusinessRewards_CreateTrackPanels", 0x77d3c6, 32, 0x67d97767,
     reinterpret_cast<void *>(&RewardsAdapters::CreateTrackPanels)},
    {"cTSWinProcBusinessRewards_UpdatePanels", 0x77de6e, 32, 0x4bbfa98e,
     reinterpret_cast<void *>(&RewardsAdapters::UpdatePanels)},
    {"cTSWinProcBusinessRewards_UpdatePanel", 0x77cf60, 32, 0x77e1352f,
     reinterpret_cast<void *>(&RewardsAdapters::UpdatePanel)},
    {"cTSWinProcBusinessRewards_SetReward", 0x77d8e6, 32, 0x37b30959,
     reinterpret_cast<void *>(&RewardsAdapters::SetReward)},
    {"cTSWinProcBusinessRewards_GetRewardImage", 0x77d7ae, 32, 0x8a4b4191,
     reinterpret_cast<void *>(&RewardsAdapters::GetRewardImage)},
    {"cTSWinProcBusinessRewards_GetRewardTexts", 0x77d6dd, 32, 0x1ad2d5c5,
     reinterpret_cast<void *>(&RewardsAdapters::GetRewardTexts)},
    {"cTSWinProcBusinessRewards_CanChoose", 0x77d969, 32, 0xffec52a7,
     reinterpret_cast<void *>(&RewardsAdapters::CanChoose)},
    {"cTSWinProcBusinessRewards_IsChosen", 0x77d9d1, 32, 0x7ba56166,
     reinterpret_cast<void *>(&RewardsAdapters::IsChosen)},
    {"cTSWinProcBadgePopup_ctor", 0x77e361, 32, 0x7786c14d, const_cast<uint8_t *>(&cTSWinProcBadgePopup_Constructor)},
    {"cTSWinProcBadgePopup_dtor", 0x77e474, 32, 0xd4d64ac6, const_cast<uint8_t *>(&cTSWinProcBadgePopup_Destructor)},
    {"cTSWinProcBadgePopup_DeletingDestructor", 0x77e659, 32, 0x9670fecb,
     reinterpret_cast<void *>(&BadgePopupAdapters::DeletingDestructor)},
    {"cTSWinProcBadgePopup_SetContent", 0x77eb52, 32, 0x9a0d902e,
     reinterpret_cast<void *>(&BadgePopupAdapters::SetContent)},
    {"cTSWinProcBadgeThumbnail_ctor", 0x77e3b7, 32, 0x7dc2706f,
     const_cast<uint8_t *>(&cTSWinProcBadgeThumbnail_Constructor)},
    {"cTSWinProcBadgeThumbnail_dtor", 0x77e4f9, 32, 0x72a3a447,
     const_cast<uint8_t *>(&cTSWinProcBadgeThumbnail_Destructor)},
    {"cTSWinProcBadgeThumbnail_QueryInterface", 0x77e984, 32, 0x05e0f879,
     reinterpret_cast<void *>(&ThumbnailAdapters::QueryInterface)},
    {"cTSWinProcBadgeThumbnail_DeletingDestructor", 0x77e67b, 31, 0x15a50ceb,
     reinterpret_cast<void *>(&ThumbnailAdapters::DeletingDestructor)},
    {"cTSWinProcBadgeThumbnail_OnGenMessage5", 0x77f187, 32, 0x87d75f6b,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnGenMessage5)},
    {"cTSWinProcBadgeThumbnail_OnGenMessage6", 0x77f2e4, 32, 0xf02a277b,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnGenMessage6)},
    {"cTSWinProcBadgeThumbnail_OnCommand", 0x77f26e, 32, 0x47c79c01,
     reinterpret_cast<void *>(&ThumbnailAdapters::OnCommand)},
    {"cTSWinProcBadgeThumbnail_Update", 0x77e9c9, 32, 0x129b1f77, reinterpret_cast<void *>(&ThumbnailAdapters::Update)},
    {"cTSWinProcBadgeGrid_ctor", 0x77e2fa, 32, 0x17bd1533, const_cast<uint8_t *>(&cTSWinProcBadgeGrid_Constructor)},
    {"cTSWinProcBadgeGrid_dtor", 0x77e404, 32, 0x7b84bca4, const_cast<uint8_t *>(&cTSWinProcBadgeGrid_Destructor)},
    {"cTSWinProcBadgeGrid_QueryInterface", 0x77e929, 32, 0x10c8f9c4,
     reinterpret_cast<void *>(&GridAdapters::QueryInterface)},
    {"cTSWinProcBadgeGrid_DeletingDestructor", 0x77e637, 32, 0x0c8f8fb2,
     reinterpret_cast<void *>(&GridAdapters::DeletingDestructor)},
    {"cTSWinProcBadgeGrid_OnGenMessage6", 0x77f2af, 32, 0x330a0512,
     reinterpret_cast<void *>(&GridAdapters::OnGenMessage6)},
    {"cTSWinProcBadgeGrid_OnCommand", 0x77f245, 32, 0x9518ccfa, reinterpret_cast<void *>(&GridAdapters::OnCommand)},
    {"cTSWinProcBadgeGrid_PopulateCell", 0x77ee77, 32, 0xe556217e,
     reinterpret_cast<void *>(&GridAdapters::PopulateCell)},
    {"cTSWinProcBadgeGrid_CreateCell", 0x77e6bf, 32, 0x40d96cfe, reinterpret_cast<void *>(&GridAdapters::CreateCell)},
    {"cTSWinProcBadgeGrid_Attach", 0x77e8fb, 32, 0x73e3347e, reinterpret_cast<void *>(&GridAdapters::Attach)},
    {"cTSWinProcBadgeGrid_SetBadges", 0x77f0ce, 32, 0x6903f96c, reinterpret_cast<void *>(&GridAdapters::SetBadges)},
    {"cTSWinProcBadgeGrid_Clear", 0x77e69a, 32, 0x38ef60df, reinterpret_cast<void *>(&GridAdapters::Clear)},
    {"cTSWinProcBadgeGrid_ShowPopup", 0x77eefc, 32, 0x05a057e6, reinterpret_cast<void *>(&GridAdapters::ShowPopup)},
    {"GetBadgeGuid", 0x77e871, 32, 0x8e453c1c, reinterpret_cast<void *>(&GetBadgeGuid)},
    {"GetBadgeTitle", 0x77e7b6, 32, 0xfb7c0bc9, reinterpret_cast<void *>(&GetBadgeTitle)},
    {"SameBadges", 0x77e5cc, 32, 0x07ce02df, reinterpret_cast<void *>(&GridAdapters::SameBadges)},
};
REGISTER_HOOKS(kHooks);

} // namespace
