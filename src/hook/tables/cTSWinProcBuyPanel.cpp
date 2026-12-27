// The buy mode's panel of the control panel.
#include "hook/hooks.h"
#include "ui/cTSWinProcBuyPanel.h"

#pragma comment(linker, "/include:??0cTSWinProcBuyPanel@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSWinProcBuyPanel@@UAE@XZ")

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcBuyPanel_ctor", 0x6381cd, 32, 0x67968419, const_cast<uint8_t *>(&cTSWinProcBuyPanel_Constructor)},
    {"cTSWinProcBuyPanel_dtor", 0x638329, 32, 0xdc19f8d2, const_cast<uint8_t *>(&cTSWinProcBuyPanel_Destructor)},
    {"cTSWinProcBuyPanel_DeletingDestructor", 0x638479, 32, 0x7791640f, reinterpret_cast<void *>(&cTSWinProcBuyPanelAdapters::DeletingDestructor)},
    {"cTSWinProcBuyPanel_Create", 0x6397ff, 32, 0xea1d910a, reinterpret_cast<void *>(&cTSWinProcBuyPanel::Create)},
    {"cTSWinProcBuyPanel_QueryInterface", 0x639a34, 32, 0xc3420c16, reinterpret_cast<void *>(&cTSWinProcBuyPanelAdapters::QueryInterface)},
    {"cTSWinProcBuyPanel_OnGenMessage5", 0x63cbbe, 32, 0x5a826650, reinterpret_cast<void *>(&cTSWinProcBuyPanelAdapters::OnGenMessage5)},
    {"cTSWinProcBuyPanel_OnGenMessage6", 0x63d7fc, 32, 0x92682fc4, reinterpret_cast<void *>(&cTSWinProcBuyPanelAdapters::OnGenMessage6)},
    {"cTSWinProcBuyPanel_OnCommand", 0x63d782, 32, 0x8c9d1e65, reinterpret_cast<void *>(&cTSWinProcBuyPanelAdapters::OnCommand)},
    {"cTSWinProcBuyPanel_UnidentifiedPanel3", 0x63849b, 32, 0xfef631ff, reinterpret_cast<void *>(&cTSWinProcBuyPanelAdapters::UnidentifiedPanel3)},
    {"cTSWinProcBuyPanel_UnidentifiedPanel4", 0x639a89, 32, 0x4b1f0af1, reinterpret_cast<void *>(&cTSWinProcBuyPanelAdapters::UnidentifiedPanel4)},
    {"cTSWinProcBuyPanel_DoMessage", 0x63852f, 32, 0xc79f45d6, reinterpret_cast<void *>(&cTSWinProcBuyPanelAdapters::DoMessage)},
    {"cTSWinProcBuyPanel_OnButton", 0x63d07d, 32, 0xcd928ce1, MemberAddress<&cTSWinProcBuyPanel::OnButton>()},
    {"cTSWinProcBuyPanel_OnButtonToggled", 0x63d6fb, 32, 0x66e23fc9, MemberAddress<&cTSWinProcBuyPanel::OnButtonToggled>()},
    {"cTSWinProcBuyPanel_OnProductSelected", 0x639845, 32, 0x59b6413e, MemberAddress<&cTSWinProcBuyPanel::OnProductSelected>()},
    {"cTSWinProcBuyPanel_SelectTool", 0x63a306, 32, 0x6da49ebc, MemberAddress<&cTSWinProcBuyPanel::SelectTool>()},
    {"cTSWinProcBuyPanel_UpdateUndoButtons", 0x639b0d, 32, 0x47426db7, MemberAddress<&cTSWinProcBuyPanel::UpdateUndoButtons>()},
    {"cTSWinProcBuyPanel_SelectTab", 0x639d6d, 32, 0xb7a162a6, MemberAddress<&cTSWinProcBuyPanel::SelectTab>()},
    {"cTSWinProcBuyPanel_ShowFunctionSort", 0x63ad5f, 32, 0x82588c97, MemberAddress<&cTSWinProcBuyPanel::ShowFunctionSort>()},
    {"cTSWinProcBuyPanel_ShowFunctionSubsort", 0x63b215, 32, 0xe2190e9c, MemberAddress<&cTSWinProcBuyPanel::ShowFunctionSubsort>()},
    {"cTSWinProcBuyPanel_ShowRoomSort", 0x63b9ea, 32, 0x158d8493, MemberAddress<&cTSWinProcBuyPanel::ShowRoomSort>()},
    {"cTSWinProcBuyPanel_ShowRoomFunction", 0x63bca2, 32, 0x359163d6, MemberAddress<&cTSWinProcBuyPanel::ShowRoomFunction>()},
    {"cTSWinProcBuyPanel_ShowCommunitySort", 0x63a6c0, 32, 0xbe7df6ea, MemberAddress<&cTSWinProcBuyPanel::ShowCommunitySort>()},
    {"cTSWinProcBuyPanel_ShowCommunityFunction", 0x63a987, 32, 0xde8987f7, MemberAddress<&cTSWinProcBuyPanel::ShowCommunityFunction>()},
    {"cTSWinProcBuyPanel_ShowCollections", 0x63a4ca, 32, 0xc93d6f94, MemberAddress<&cTSWinProcBuyPanel::ShowCollections>()},
    {"cTSWinProcBuyPanel_ShowSelectedCollection", 0x63bf29, 32, 0xe4b90ded, MemberAddress<&cTSWinProcBuyPanel::ShowSelectedCollection>()},
    {"cTSWinProcBuyPanel_UpdateSortButtons", 0x638a59, 32, 0x697d530b, MemberAddress<&cTSWinProcBuyPanel::UpdateSortButtons>()},
    {"cTSWinProcBuyPanel_UpdateSubsortButtons", 0x63c17d, 32, 0x24302b7c, MemberAddress<&cTSWinProcBuyPanel::UpdateSubsortButtons>()},
    {"cTSWinProcBuyPanel_UpdateRoomButtons", 0x63ca62, 32, 0xb7b74b3b, MemberAddress<&cTSWinProcBuyPanel::UpdateRoomButtons>()},
    {"cTSWinProcBuyPanel_UpdateCommunityButtons", 0x63c021, 32, 0xbe5ceb41, MemberAddress<&cTSWinProcBuyPanel::UpdateCommunityButtons>()},
    {"cTSWinProcBuyPanel_SelectButton", 0x63bf80, 32, 0x16cfc016, MemberAddress<&cTSWinProcBuyPanel::SelectButton>()},
    {"cTSWinProcBuyPanel_Layout", 0x639b6a, 32, 0x615cb35c, MemberAddress<&cTSWinProcBuyPanel::Layout>()},
    {"cTSWinProcBuyPanel_FindFunctionSort", 0x639768, 32, 0x181cdb63, MemberAddress<&cTSWinProcBuyPanel::FindFunctionSort>()},
    {"cTSWinProcBuyPanel_FindCommunitySort", 0x6396ad, 32, 0x758459b1, MemberAddress<&cTSWinProcBuyPanel::FindCommunitySort>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
