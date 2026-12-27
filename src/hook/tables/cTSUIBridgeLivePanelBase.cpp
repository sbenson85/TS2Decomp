// The UI bridge, the live mode panels' base class and what the two are made of: the relationship info, the season wheel
// with its buttons, and the zodiac names.
#include "hook/hooks.h"
#include "ts/ZodiacNames.h"
#include "ui/LivePanelHelpers.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIBridgeRelationshipInfo.h"
#include "ui/cTSUIMultiButton.h"
#include "ui/cTSWinProcLivePanelBase.h"
#include "ui/cTSWinProcSeasonProgressionCtrl.h"

#pragma comment(linker, "/include:??0cTSUIBridge@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSUIBridgeRelationshipInfo@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSUIMultiButton@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSUISeasonMultiButton@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcSeasonProgressionCtrl@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcLivePanelBase@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSUIBridge@@UAE@XZ")
#pragma comment(linker, "/include:??1cTSUIBridgeRelationshipInfo@@UAE@XZ")
#pragma comment(linker, "/include:??1cTSUIMultiButton@@UAE@XZ")
#pragma comment(linker, "/include:??1cTSWinProcSeasonProgressionCtrl@@UAE@XZ")
#pragma comment(linker, "/include:??1cTSWinProcLivePanelBase@@UAE@XZ")

namespace {

const HookSpec kHooks[] = {
    {"cTSUIBridge_ctor", 0x616633, 32, 0x9d4d28eb, const_cast<uint8_t *>(&cTSUIBridge_Constructor)},
    {"cTSUIBridge_dtor", 0x6167a9, 32, 0x5cfa8544, const_cast<uint8_t *>(&cTSUIBridge_Destructor)},
    {"cTSUIBridge_DeletingDestructor", 0x61681f, 31, 0x92111cbf, reinterpret_cast<void *>(&cTSUIBridgeAdapters::DeletingDestructor)},
    {"cTSUIBridge_Create", 0x61757c, 32, 0x9966c733, reinterpret_cast<void *>(&cTSUIBridge::Create)},
    {"cTSUIBridge_QueryInterface", 0x6180d3, 32, 0xdd1e21f5, reinterpret_cast<void *>(&cTSUIBridgeAdapters::QueryInterface)},
    {"cTSUIBridge_Release", 0x618149, 21, 0xc4100b40, reinterpret_cast<void *>(&cTSUIBridgeAdapters::Release)},
    {"cTSUIBridge_Init", 0x617902, 32, 0x48f60562, reinterpret_cast<void *>(&cTSUIBridgeAdapters::Init)},
    {"cTSUIBridge_Shutdown", 0x6181f6, 32, 0xa625780d, reinterpret_cast<void *>(&cTSUIBridgeAdapters::Shutdown)},
    {"cTSUIBridge_SendCommand", 0x617bfa, 32, 0x4ff4a5c8, reinterpret_cast<void *>(&cTSUIBridgeAdapters::SendCommand)},
    {"cTSUIBridge_DoInteraction", 0x618009, 32, 0x803e4dbc, reinterpret_cast<void *>(&cTSUIBridgeAdapters::DoInteraction)},
    {"cTSUIBridge_GetSimSpeed", 0x61825c, 32, 0x10087ce6, reinterpret_cast<void *>(&cTSUIBridgeAdapters::GetSimSpeed)},
    {"cTSUIBridge_SelectPerson", 0x6181ad, 32, 0x5f45ea78, reinterpret_cast<void *>(&cTSUIBridgeAdapters::SelectPerson)},
    {"cTSUIBridge_GetSelectedPerson", 0x6178b7, 29, 0x045053a1, reinterpret_cast<void *>(&cTSUIBridgeAdapters::GetSelectedPerson)},
    {"cTSUIBridge_ListPersonsOnLot", 0x617859, 32, 0x3a8463b8, reinterpret_cast<void *>(&cTSUIBridgeAdapters::ListPersonsOnLot)},
    {"cTSUIBridge_FindPerson", 0x617755, 29, 0x0a3f20b0, reinterpret_cast<void *>(&cTSUIBridgeAdapters::FindPerson)},
    {"cTSUIBridge_ListRelationships", 0x617772, 32, 0x85467e83, reinterpret_cast<void *>(&cTSUIBridgeAdapters::ListRelationships)},
    {"cTSUIBridge_GetRelationshipInfo", 0x616c34, 32, 0x669e5a72, reinterpret_cast<void *>(&cTSUIBridgeAdapters::GetRelationshipInfo)},
    {"cTSUIBridge_CountAcquaintances", 0x61764a, 32, 0xb690bd42, reinterpret_cast<void *>(&cTSUIBridgeAdapters::CountAcquaintances)},
    {"cTSUIBridge_ListFamilyOnLot", 0x616860, 32, 0xf337a7bd, reinterpret_cast<void *>(&cTSUIBridgeAdapters::ListFamilyOnLot)},
    {"cTSUIBridge_CreateInteractions", 0x616a2d, 32, 0x16839fde, reinterpret_cast<void *>(&cTSUIBridgeAdapters::CreateInteractions)},
    {"cTSUIBridge_ListInteractions", 0x616930, 32, 0x85c7a8b5, reinterpret_cast<void *>(&cTSUIBridgeAdapters::ListInteractions)},
    {"cTSUIBridge_HasInteractions", 0x617e12, 32, 0x09d4ef67, reinterpret_cast<void *>(&cTSUIBridgeAdapters::HasInteractions)},
    {"cTSUIBridge_GetZodiacSignName", 0x6178d4, 32, 0xceabca9c, reinterpret_cast<void *>(&cTSUIBridgeAdapters::GetZodiacSignName)},
    {"cTSUIBridge_DoMessage", 0x616cb4, 32, 0x007df081, reinterpret_cast<void *>(&cTSUIBridgeAdapters::DoMessage)},
    {"cTSUIBridge_IsSelectedPerson", 0x617b75, 32, 0xe947862a, MemberAddress<&cTSUIBridge::IsSelectedPerson>()},
    {"cTSUIBridge_FindKnownNeighbors", 0x6182a4, 32, 0xdcd32426, MemberAddress<&cTSUIBridge::FindKnownNeighbors>()},
    {"cTSUIBridgeRelationshipInfo_ctor", 0x61675b, 32, 0xf6d8b5ba, const_cast<uint8_t *>(&cTSUIBridgeRelationshipInfo_Constructor)},
    {"cTSUIBridgeRelationshipInfo_dtor", 0x6167ed, 32, 0x07e3d30d, const_cast<uint8_t *>(&cTSUIBridgeRelationshipInfo_Destructor)},
    {"cTSUIBridgeRelationshipInfo_DeletingDestructor", 0x61683e, 32, 0x04e9438b, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::DeletingDestructor)},
    {"cTSUIBridgeRelationshipInfo_QueryInterface", 0x61811d, 32, 0x7c9ebaaa, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::QueryInterface)},
    {"cTSUIBridgeRelationshipInfo_Release", 0x618166, 24, 0xe1f98e1d, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::Release)},
    {"cTSUIBridgeRelationshipInfo_Load", 0x617996, 32, 0x8840c14e, MemberAddress<&cTSUIBridgeRelationshipInfo::Load>()},
    {"cTSUIBridgeRelationshipInfo_Reset", 0x61817e, 32, 0xf19355b3, MemberAddress<&cTSUIBridgeRelationshipInfo::Reset>()},
    {"cTSUIBridgeRelationshipInfo_IsFriend", 0x6175eb, 9, 0xb58ccfef, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsFriend)},
    {"cTSUIBridgeRelationshipInfo_UnidentifiedFlag12", 0x617639, 9, 0x7038e700, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsPetFriend)},
    {"cTSUIBridgeRelationshipInfo_IsEnemy", 0x6175d9, 9, 0xa7396001, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsEnemy)},
    {"cTSUIBridgeRelationshipInfo_IsBestFriend", 0x6175ca, 9, 0x0d30a88a, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsBestFriend)},
    {"cTSUIBridgeRelationshipInfo_UnidentifiedFlag13", 0x617630, 9, 0xc8848065, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsPetBestFriend)},
    {"cTSUIBridgeRelationshipInfo_IsInLove", 0x617642, 8, 0x965e0c41, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsInLove)},
    {"cTSUIBridgeRelationshipInfo_IsEngaged", 0x6175e2, 9, 0x90e79033, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsEngaged)},
    {"cTSUIBridgeRelationshipInfo_IsMarried", 0x61760c, 9, 0x285bf756, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsMarried)},
    {"cTSUIBridgeRelationshipInfo_HasCrush", 0x6175d3, 6, 0x601893fa, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::HasCrush)},
    {"cTSUIBridgeRelationshipInfo_IsGoingSteady", 0x6175f4, 9, 0x1f850764, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsGoingSteady)},
    {"cTSUIBridgeRelationshipInfo_IsUnknown", 0x6175fd, 11, 0x2325f119, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsUnknown)},
    {"cTSUIBridgeRelationshipInfo_UnidentifiedFlag11", 0x61761e, 9, 0xedefdfb9, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsMine)},
    {"cTSUIBridgeRelationshipInfo_UnidentifiedFlag10", 0x617615, 9, 0x5553b8dc, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsMaster)},
    {"cTSUIBridgeRelationshipInfo_UnidentifiedFlag9", 0x617627, 9, 0x47e61732, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsPackMate)},
    {"cTSUIBridgeRelationshipInfo_IsValue9Bit0Set", 0x6175c4, 6, 0xa5acbb15, reinterpret_cast<void *>(&cTSUIBridgeRelationshipInfoAdapters::IsBestFriendForever)},
    {"GetZodiacSignName", 0xc0c42e, 32, 0xbd5e10a1, reinterpret_cast<void *>(&GetZodiacSignName)},
    {"LoadZodiacSignNames", 0xc0c466, 32, 0xf1ecec49, reinterpret_cast<void *>(&LoadZodiacSignNames)},
    {"cTSUIMultiButton_ctor", 0x7dc581, 25, 0xe815a5d7, const_cast<uint8_t *>(&cTSUIMultiButton_Constructor)},
    {"cTSUIMultiButton_dtor", 0x7dc59a, 14, 0x58fbce3f, const_cast<uint8_t *>(&cTSUIMultiButton_Destructor)},
    {"cTSUIMultiButton_DeletingDestructor", 0x7d45fa, 31, 0xec86f806, reinterpret_cast<void *>(&cTSUIMultiButtonAdapters::DeletingDestructor)},
    {"cTSUIMultiButton_Attach", 0x7dc6c4, 32, 0xce2d5a21, MemberAddress<&cTSUIMultiButton::Attach>()},
    {"cTSUIMultiButton_GetButtonId", 0x7dc5a8, 32, 0xe4521128, MemberAddress<&cTSUIMultiButton::GetButtonId>()},
    {"cTSUIMultiButton_IndexOfButton", 0x7dc5dc, 32, 0x3e6d7991, MemberAddress<&cTSUIMultiButton::IndexOfButton>()},
    {"cTSUIMultiButton_GetOnButtonId", 0x7dc61c, 32, 0xafa374c7, MemberAddress<&cTSUIMultiButton::GetOnButtonId>()},
    {"cTSUIMultiButton_GetShownButtonId", 0x7dc66b, 32, 0x3c7264de, MemberAddress<&cTSUIMultiButton::GetShownButtonId>()},
    {"cTSUIMultiButton_IsOn", 0x7dc7a7, 12, 0x4f5f9659, MemberAddress<&cTSUIMultiButton::IsOn>()},
    {"cTSUIMultiButton_SetOn", 0x7dc7b3, 32, 0xf1b357fe, MemberAddress<&cTSUIMultiButton::SetOn>()},
    {"cTSUIMultiButton_Show", 0x7dc821, 32, 0xc1d5adaf, MemberAddress<&cTSUIMultiButton::Show>()},
    {"cTSUISeasonMultiButton_ctor", 0x7d44fe, 24, 0xf277dfbb, const_cast<uint8_t *>(&cTSUISeasonMultiButton_Constructor)},
    {"cTSUISeasonMultiButton_Attach", 0x7dc8c7, 24, 0x6b0fc6d0, MemberAddress<&cTSUISeasonMultiButton::Attach>()},
    {"cTSUISeasonMultiButton_GetSeason", 0x7dc88f, 32, 0xb4247d30, MemberAddress<&cTSUISeasonMultiButton::GetSeason>()},
    {"cTSUISeasonMultiButton_SetSeason", 0x7dc8f5, 32, 0x8b19f41b, MemberAddress<&cTSUISeasonMultiButton::SetSeason>()},
    {"cTSWinProcSeasonProgressionCtrl_ctor", 0x7d4516, 32, 0xe148f4ac, const_cast<uint8_t *>(&cTSWinProcSeasonProgressionCtrl_Constructor)},
    {"cTSWinProcSeasonProgressionCtrl_dtor", 0x7d458c, 32, 0x3c5a9e86, const_cast<uint8_t *>(&cTSWinProcSeasonProgressionCtrl_Destructor)},
    {"cTSWinProcSeasonProgressionCtrl_DeletingDestructor", 0x7d4619, 31, 0x83a39fc9, reinterpret_cast<void *>(&cTSWinProcSeasonProgressionCtrlAdapters::DeletingDestructor)},
    {"cTSWinProcSeasonProgressionCtrl_Attach", 0x7d4638, 32, 0xdcffc7dc, MemberAddress<&cTSWinProcSeasonProgressionCtrl::Attach>()},
    {"cTSWinProcSeasonProgressionCtrl_Refresh", 0x7d465a, 32, 0x378cfd44, MemberAddress<&cTSWinProcSeasonProgressionCtrl::Refresh>()},
    {"cTSWinProcSeasonProgressionCtrl_SetQuadrant", 0x7d4c2e, 32, 0x5abc3397, MemberAddress<&cTSWinProcSeasonProgressionCtrl::SetQuadrant>()},
    {"cTSWinProcSeasonProgressionCtrl_SetSeason", 0x7d4bf4, 32, 0x38bb5bad, MemberAddress<&cTSWinProcSeasonProgressionCtrl::SetSeason>()},
    {"cTSWinProcSeasonProgressionCtrl_SetDaysLeft", 0x7d4b48, 32, 0x5cfc0be0, MemberAddress<&cTSWinProcSeasonProgressionCtrl::SetDaysLeft>()},
    {"cTSWinProcSeasonProgressionCtrl_SetProgress", 0x7d4b25, 32, 0xb225b3e5, MemberAddress<&cTSWinProcSeasonProgressionCtrl::SetProgress>()},
    {"cTSWinProcSeasonProgressionCtrl_UpdateProgressImages", 0x7d4c62, 32, 0xfdc43b7a, MemberAddress<&cTSWinProcSeasonProgressionCtrl::UpdateProgressImages>()},
    {"cTSWinProcSeasonProgressionCtrl_UpdateProgressImage", 0x7d4c9c, 32, 0x167fcd64, MemberAddress<&cTSWinProcSeasonProgressionCtrl::UpdateProgressImage>()},
    {"cTSWinProcSeasonProgressionCtrl_UpdateTooltips", 0x7d47be, 32, 0x9d30ec8d, MemberAddress<&cTSWinProcSeasonProgressionCtrl::UpdateTooltips>()},
    {"cTSWinProcSeasonProgressionCtrl_OnGenMessage5", 0x7d4dc0, 32, 0x3fc3fe25, reinterpret_cast<void *>(&cTSWinProcSeasonProgressionCtrlAdapters::OnGenMessage5)},
    {"cTSWinProcSeasonProgressionCtrl_OnGenMessage6", 0x7d4e6e, 32, 0x1898e63a, reinterpret_cast<void *>(&cTSWinProcSeasonProgressionCtrlAdapters::OnGenMessage6)},
    {"cTSWinProcSeasonProgressionCtrl_OnCommand", 0x7d4e52, 28, 0xd07c1fa3, reinterpret_cast<void *>(&cTSWinProcSeasonProgressionCtrlAdapters::OnCommand)},
    {"cTSWinProcLivePanelBase_ctor", 0x778514, 32, 0x87170c5a, const_cast<uint8_t *>(&cTSWinProcLivePanelBase_Constructor)},
    {"cTSWinProcLivePanelBase_dtor", 0x63e7dc, 32, 0x1dd48015, const_cast<uint8_t *>(&cTSWinProcLivePanelBase_Destructor)},
    {"cTSWinProcLivePanelBase_DeletingDestructor", 0x778665, 32, 0x78b5272b, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::DeletingDestructor)},
    {"cTSWinProcLivePanelBase_QueryInterface", 0x778d46, 32, 0x45baccba, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::QueryInterface)},
    {"cTSWinProcLivePanelBase_DoWinProcMessage", 0x77889e, 32, 0x53f34aa1, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::DoWinProcMessage)},
    {"cTSWinProcLivePanelBase_OnGenMessage5", 0x77920c, 32, 0xe6983151, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::OnGenMessage5)},
    {"cTSWinProcLivePanelBase_OnGenMessage6", 0x779525, 32, 0x3176668c, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::OnGenMessage6)},
    {"cTSWinProcLivePanelBase_OnTick", 0x779776, 32, 0xd534dd33, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::OnTick)},
    {"cTSWinProcLivePanelBase_OnButtonClick", 0x77943c, 32, 0xe9fe4aa0, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::OnButtonClick)},
    {"cTSWinProcLivePanelBase_UpdateSpeedButtons", 0x779676, 32, 0x23a65679, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::UpdateSpeedButtons)},
    {"cTSWinProcLivePanelBase_UpdateSelectedPerson", 0x7795a2, 32, 0x49c05c34, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::UpdateSelectedPerson)},
    {"cTSWinProcLivePanelBase_UpdateSeason", 0x778b77, 32, 0x1d661027, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::UpdateSeason)},
    {"cTSWinProcLivePanelBase_UpdateSeasonQuadrant", 0x778ca6, 32, 0xf8cafefb, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::UpdateSeasonQuadrant)},
    {"cTSWinProcLivePanelBase_UpdateSeasonDays", 0x778bf7, 32, 0xcbb4f3e9, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::UpdateSeasonDays)},
    {"cTSWinProcLivePanelBase_UnidentifiedPanel9", 0x778d1e, 32, 0x8fbdd88d, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::UnidentifiedPanel9)},
    {"cTSWinProcLivePanelBase_DoMessage", 0x7786ed, 32, 0x499c2790, reinterpret_cast<void *>(&cTSWinProcLivePanelBaseAdapters::DoMessage)},
    {"cTSWinProcLivePanelBase_ListenForMessage", 0x778687, 8, 0xbd30502c, MemberAddress<&cTSWinProcLivePanelBase::ListenForMessage>()},
    {"cTSWinProcLivePanelBase_ListenForWindowMessage", 0x77868f, 8, 0x03d6b3ca, MemberAddress<&cTSWinProcLivePanelBase::ListenForWindowMessage>()},
    {"cTSWinProcLivePanelBase_AddPanel", 0x778697, 32, 0x4095afe0, MemberAddress<&cTSWinProcLivePanelBase::AddPanel>()},
    {"cTSWinProcLivePanelBase_GetPanelEntry", 0x778aac, 32, 0x3c049595, MemberAddress<&cTSWinProcLivePanelBase::GetPanelEntry>()},
    {"cTSWinProcLivePanelBase_GetOpenPanel", 0x778983, 32, 0xebd123a0, MemberAddress<&cTSWinProcLivePanelBase::GetOpenPanel>()},
    {"cTSWinProcLivePanelBase_GetOpenPanelWindow", 0x778a18, 32, 0xc0b60548, MemberAddress<&cTSWinProcLivePanelBase::GetOpenPanelWindow>()},
    {"cTSWinProcLivePanelBase_MakeAgeBar", 0x63edcb, 22, 0xf47a54a9, MemberAddress<&cTSWinProcLivePanelBase::MakeAgeBar>()},
    {"cTSWinProcLivePanelBase_SetOpenPanel", 0x778daa, 32, 0x0cd1f820, MemberAddress<&cTSWinProcLivePanelBase::SetOpenPanel>()},
    {"cTSWinProcLivePanelBase_SetLastOpenPanel", 0x778dca, 32, 0x2d38e704, MemberAddress<&cTSWinProcLivePanelBase::SetLastOpenPanel>()},
    {"cTSWinProcLivePanelBase_KeepOpenPanel", 0x7786e4, 9, 0x4babd2cc, MemberAddress<&cTSWinProcLivePanelBase::KeepOpenPanel>()},
    {"cTSWinProcLivePanelBase_CreateSeasonWheel", 0x778acf, 32, 0x4335db12, MemberAddress<&cTSWinProcLivePanelBase::CreateSeasonWheel>()},
    {"cTSWinProcLivePanelBase_RefreshSeasonWheel", 0x779200, 12, 0x2fef629f, MemberAddress<&cTSWinProcLivePanelBase::RefreshSeasonWheel>()},
    {"cTSWinProcLivePanelBase_UpdateCaption", 0x778dea, 32, 0x3347b166, MemberAddress<&cTSWinProcLivePanelBase::UpdateCaption>()},
    {"SetChildUserData", 0x9352b0, 32, 0xdeba7d21, reinterpret_cast<void *>(&SetChildUserData)},
    {"LivePanelHelper_SetStopwatchMode", 0x1c981d, 14, 0xaf13e13b, reinterpret_cast<void *>(&LivePanelHelperAdapters::SetStopwatchMode)},
    {"LivePanelHelper_ConstructNotificationHelp", 0x6225c9, 32, 0x845e08e5, reinterpret_cast<void *>(&LivePanelHelperAdapters::ConstructNotificationHelp)},
};
REGISTER_HOOKS(kHooks);

} // namespace
