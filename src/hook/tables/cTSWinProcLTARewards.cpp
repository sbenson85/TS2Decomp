#include "hook/hooks.h"
#include "ui/cTSWinProcLTARewardPopup.h"
#include "ui/cTSWinProcLTARewards.h"
#include "ui/cTSWinProcSecondaryAspirationChooser.h"

#pragma comment(linker, "/include:??0cTSWinProcLTARewardPopup@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcLTARewards@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcSecondaryAspirationChooser@@QAE@PAVcITSNeighbor@@@Z")

// The lifetime aspiration benefits' dialog with its popup, and the chooser of the secondary aspiration it opens.
namespace {

using PopupAdapters = cTSWinProcLTARewardPopupAdapters;
using RewardsAdapters = cTSWinProcLTARewardsAdapters;
using ChooserAdapters = cTSWinProcSecondaryAspirationChooserAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcLTARewardPopup_ctor", 0x786029, 32, 0x14ecac27,
     const_cast<uint8_t *>(&cTSWinProcLTARewardPopup_Constructor)},
    {"cTSWinProcLTARewardPopup_dtor", 0x78617e, 32, 0x53d46c59,
     const_cast<uint8_t *>(&cTSWinProcLTARewardPopup_Destructor)},
    {"cTSWinProcLTARewardPopup_DeletingDestructor", 0x786343, 32, 0x6c3c889d,
     reinterpret_cast<void *>(&PopupAdapters::DeletingDestructor)},
    {"cTSWinProcLTARewardPopup_SetContent", 0x787a7a, 32, 0xba7bab29,
     reinterpret_cast<void *>(&PopupAdapters::SetContent)},
    {"cTSWinProcLTARewards_ctor", 0x78607f, 32, 0x194a05b5, const_cast<uint8_t *>(&cTSWinProcLTARewards_Constructor)},
    {"cTSWinProcLTARewards_dtor", 0x786203, 32, 0x26e028de, const_cast<uint8_t *>(&cTSWinProcLTARewards_Destructor)},
    {"cTSWinProcLTARewards_DeletingDestructor", 0x786365, 32, 0x7f5286e1,
     reinterpret_cast<void *>(&RewardsAdapters::DeletingDestructor)},
    {"cTSWinProcLTARewards_OnGenMessage6", 0x788039, 32, 0x2a3ed256,
     reinterpret_cast<void *>(&RewardsAdapters::OnGenMessage6)},
    {"cTSWinProcLTARewards_OnButtonClick", 0x787fce, 32, 0x63ccd108,
     reinterpret_cast<void *>(&RewardsAdapters::OnButtonClick)},
    {"cTSWinProcLTARewards_LoadDialog", 0x78757a, 32, 0x3317eaa9,
     reinterpret_cast<void *>(&RewardsAdapters::LoadDialog)},
    {"cTSWinProcLTARewards_ShowModal", 0x787d93, 32, 0xa2ead8b7,
     reinterpret_cast<void *>(&RewardsAdapters::ShowModal)},
    {"cTSWinProcLTARewards_FilterMessage", 0x7870dd, 32, 0xdc2619f9,
     reinterpret_cast<void *>(&RewardsAdapters::FilterMessage)},
    {"cTSWinProcLTARewards_AcceptRewards", 0x786387, 32, 0x1ad11d5d,
     reinterpret_cast<void *>(&RewardsAdapters::AcceptRewards)},
    {"cTSWinProcLTARewards_CancelRewards", 0x7864ee, 32, 0x10add0e7,
     reinterpret_cast<void *>(&RewardsAdapters::CancelRewards)},
    {"cTSWinProcLTARewards_LoadRewards", 0x786537, 32, 0xa498249b,
     reinterpret_cast<void *>(&RewardsAdapters::LoadRewards)},
    {"cTSWinProcLTARewards_CreatePanels", 0x78702f, 32, 0x0c78ba34,
     reinterpret_cast<void *>(&RewardsAdapters::CreatePanels)},
    {"cTSWinProcLTARewards_CreateTrackPanels", 0x786f6c, 32, 0x2cd07aed,
     reinterpret_cast<void *>(&RewardsAdapters::CreateTrackPanels)},
    {"cTSWinProcLTARewards_UpdatePanels", 0x787ef3, 32, 0xcef3c1d9,
     reinterpret_cast<void *>(&RewardsAdapters::UpdatePanels)},
    {"cTSWinProcLTARewards_UpdatePanel", 0x786b06, 32, 0x4126e6f0,
     reinterpret_cast<void *>(&RewardsAdapters::UpdatePanel)},
    {"cTSWinProcLTARewards_SetReward", 0x787650, 32, 0xe40d3dcf,
     reinterpret_cast<void *>(&RewardsAdapters::SetReward)},
    {"cTSWinProcLTARewards_GetAspirationIndex", 0x78730c, 32, 0x239e012a,
     reinterpret_cast<void *>(&RewardsAdapters::GetAspirationIndex)},
    {"cTSWinProcLTARewards_GetRewardIndex", 0x787345, 32, 0x251c39de,
     reinterpret_cast<void *>(&RewardsAdapters::GetRewardIndex)},
    {"cTSWinProcLTARewards_GetRewardImage", 0x7874e9, 32, 0xa0e4db18,
     reinterpret_cast<void *>(&RewardsAdapters::GetRewardImage)},
    {"cTSWinProcLTARewards_GetRewardTexts", 0x7873dc, 32, 0x02f30b44,
     reinterpret_cast<void *>(&RewardsAdapters::GetRewardTexts)},
    {"cTSWinProcLTARewards_CanChoose", 0x78798f, 32, 0x2260524d,
     reinterpret_cast<void *>(&RewardsAdapters::CanChoose)},
    {"cTSWinProcSecondaryAspirationChooser_ctor", 0x7d659e, 32, 0x94cf76d7,
     const_cast<uint8_t *>(&cTSWinProcSecondaryAspirationChooser_Constructor)},
    {"cTSWinProcSecondaryAspirationChooser_dtor", 0x7d665a, 32, 0xa57a3189,
     const_cast<uint8_t *>(&cTSWinProcSecondaryAspirationChooser_Destructor)},
    {"cTSWinProcSecondaryAspirationChooser_DeletingDestructor", 0x7d67d5, 32, 0x13843a7d,
     reinterpret_cast<void *>(&ChooserAdapters::DeletingDestructor)},
    {"cTSWinProcSecondaryAspirationChooser_QueryInterface", 0x7d6eba, 32, 0x2e100dd4,
     reinterpret_cast<void *>(&ChooserAdapters::QueryInterface)},
    {"cTSWinProcSecondaryAspirationChooser_OnGenMessage5", 0x7d74be, 32, 0x1fc665af,
     reinterpret_cast<void *>(&ChooserAdapters::OnGenMessage5)},
    {"cTSWinProcSecondaryAspirationChooser_OnCommand", 0x7d7d0b, 32, 0x4e573c51,
     reinterpret_cast<void *>(&ChooserAdapters::OnCommand)},
    {"cTSWinProcSecondaryAspirationChooser_OnTick", 0x7d7d2f, 32, 0x70549fdf,
     reinterpret_cast<void *>(&ChooserAdapters::OnTick)},
    {"cTSWinProcSecondaryAspirationChooser_GetScriptInstance", 0x7d6de1, 6, 0xd6b5f0a6,
     reinterpret_cast<void *>(&ChooserAdapters::GetScriptInstance)},
    {"cTSWinProcSecondaryAspirationChooser_OnCommandId", 0x7d6de7, 32, 0x6857ce89,
     reinterpret_cast<void *>(&ChooserAdapters::OnCommandId)},
    {"cTSWinProcSecondaryAspirationChooser_OnCommandA", 0x7d6e88, 32, 0xb4b463aa,
     reinterpret_cast<void *>(&ChooserAdapters::OnCommandA)},
    {"cTSWinProcSecondaryAspirationChooser_FilterMessage", 0x7d691f, 32, 0xa3ca1245,
     reinterpret_cast<void *>(&ChooserAdapters::FilterMessage)},
    {"cTSWinProcSecondaryAspirationChooser_UpdateAcceptButton", 0x7d7462, 32, 0x5eb716c4,
     reinterpret_cast<void *>(&ChooserAdapters::UpdateAcceptButton)},
    {"cTSWinProcSecondaryAspirationChooser_ShowAspiration", 0x7d6f07, 32, 0x9497a411,
     reinterpret_cast<void *>(&ChooserAdapters::ShowAspiration)},
    {"cTSWinProcSecondaryAspirationChooser_ShowBenefits", 0x7d67f7, 32, 0xa5fe6847,
     reinterpret_cast<void *>(&ChooserAdapters::ShowBenefits)},
    {"cTSWinProcSecondaryAspirationChooser_GetAspirationIndex", 0x7d6c02, 32, 0x5007060c,
     reinterpret_cast<void *>(&ChooserAdapters::GetAspirationIndex)},
    {"cTSWinProcSecondaryAspirationChooser_ShowBenefit", 0x7d6c3a, 32, 0xe2fa575c,
     reinterpret_cast<void *>(&ChooserAdapters::ShowBenefit)},
};
REGISTER_HOOKS(kHooks);

} // namespace
