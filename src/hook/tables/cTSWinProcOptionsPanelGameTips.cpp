#include "hook/hooks.h"
#include "ui/cTSWinProcOptionsPanelGameTips.h"

#pragma comment(linker, "/include:??0cTSWinProcOptionsPanelGameTips@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcGameTipsGrid@@QAE@PAVcIGZWinGen@ifaces@@@Z")

namespace {

using Adapters = cTSWinProcOptionsPanelGameTipsAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcGameTipsGrid_ctor", 0x77bf7a, 32, 0xd174ea6a,
     const_cast<uint8_t *>(&cTSWinProcGameTipsGrid_Constructor)},
    {"cTSWinProcGameTipsGrid_SetTips", 0x77c326, 28, 0x12163334, MemberAddress<&cTSWinProcGameTipsGrid::SetTips>()},
    {"cTSWinProcGameTipsGrid_GetSelectedTip", 0x77c143, 32, 0xea25d005,
     MemberAddress<&cTSWinProcGameTipsGrid::GetSelectedTip>()},
    {"cTSWinProcOptionsPanelGameTips_ctor", 0x654716, 32, 0x835bf55f,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelGameTips_Constructor)},
    {"cTSWinProcOptionsPanelGameTips_dtor", 0x6547c0, 32, 0x1816c134,
     const_cast<uint8_t *>(&cTSWinProcOptionsPanelGameTips_Destructor)},
    {"cTSWinProcOptionsPanelGameTips_DeletingDestructor", 0x654866, 31, 0x2667fe0d,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcOptionsPanelGameTips_Create", 0x6548c3, 32, 0x122be821,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanelGameTips::Create)},
    {"cTSWinProcOptionsPanelGameTips_QueryInterface", 0x654aa1, 32, 0x6bfb44ea,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcOptionsPanelGameTips_DoWinProcMessage", 0x6548a1, 32, 0x30b75775,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcOptionsPanelGameTips_OnGenMessage5", 0x654e0e, 32, 0xda15c376,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcOptionsPanelGameTips_OnGenMessage6", 0x65503c, 32, 0xb045798b,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcOptionsPanelGameTips_OnCommand", 0x655018, 32, 0x99d357dd,
     reinterpret_cast<void *>(&Adapters::OnCommand)},
    {"cTSWinProcOptionsPanelGameTips_Update", 0x654af6, 30, 0x7feff1e5,
     reinterpret_cast<void *>(&Adapters::Update)},
    {"cTSWinProcOptionsPanelGameTips_ResetGameTips", 0x654b14, 32, 0x90436812,
     reinterpret_cast<void *>(&cTSWinProcOptionsPanelGameTips::ResetGameTips)},
    {"cTSWinProcOptionsPanelGameTips_IsTipsLoaded", 0x654a1f, 8, 0xd8f22177,
     reinterpret_cast<void *>(&Adapters::IsTipsLoaded)},
    {"cTSWinProcOptionsPanelGameTips_IsCategoryAvailable", 0x654a27, 32, 0x46f15dfa,
     reinterpret_cast<void *>(&Adapters::IsCategoryAvailable)},
    {"cTSWinProcOptionsPanelGameTips_HandleButtonClick", 0x654a47, 32, 0x9ce4102a,
     reinterpret_cast<void *>(&Adapters::HandleButtonClick)},
    {"cTSWinProcOptionsPanelGameTips_SelectCategory", 0x654a81, 27, 0xd22bcc6a,
     reinterpret_cast<void *>(&Adapters::SelectCategory)},
    {"cTSWinProcOptionsPanelGameTips_LoadTips", 0x654906, 32, 0xb533e232,
     reinterpret_cast<void *>(&Adapters::LoadTips)},
    {"cTSWinProcOptionsPanelGameTips_UpdateCategoryButtons", 0x654c19, 32, 0xbc8fecfb,
     reinterpret_cast<void *>(&Adapters::UpdateCategoryButtons)},
    {"cTSWinProcOptionsPanelGameTips_ApplySelectedCategory", 0x654c6a, 32, 0xbfc8119e,
     reinterpret_cast<void *>(&Adapters::ApplySelectedCategory)},
    {"cTSWinProcOptionsPanelGameTips_RefreshSelectedTip", 0x654ca8, 32, 0xe528b226,
     reinterpret_cast<void *>(&Adapters::RefreshSelectedTip)},
};
REGISTER_HOOKS(kHooks);

} // namespace
