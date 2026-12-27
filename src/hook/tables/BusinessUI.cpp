#include "hook/hooks.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/CASComponentList.h"
#include "ui/cTSUISimViewCtrl.h"
#include "ui/cTSUISkillsCtrl.h"
#include "ui/cTSWinProcDressEmployeeDialog.h"
#include "ui/cTSWinProcHireEmployeesDialog.h"
#include "ui/cTSWinProcManageBusiness.h"

// ts2core is a static library: name the constructors so their objects (with their /alternatename: aliases) are pulled in.
#pragma comment(linker, "/include:??0cTSUISkillsCtrl@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSUISimViewCtrl@@QAE@XZ")

// The windows of a Sim's own business. The three COM factories make every hire and dress dialog and every business window
// (and these make the grids, thumbnails and panels in them), so all of their own bodies are in effect through them and
// trapped. The rest are the helpers the game's other windows call too, those of the sim editor (0x7c71ce...) among them.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcHireEmployeesDialog_Create", 0x6ec66a, 32, 0xebcdf675,
     reinterpret_cast<void *>(&cTSWinProcHireEmployeesDialog::Create)},
    {"cTSWinProcDressEmployeeDialog_Create", 0x6ef5e2, 32, 0xd9a7d0c8,
     reinterpret_cast<void *>(&cTSWinProcDressEmployeeDialog::Create)},
    {"cTSWinProcManageBusiness_Create", 0x6f2701, 32, 0x0b0a0060,
     reinterpret_cast<void *>(&cTSWinProcManageBusiness::Create)},
    {"business_ui_CurrentLotNumber", 0x54a3a0, 17, 0x7bd69513,
     reinterpret_cast<void *>(&business_ui::CurrentLotNumber)},
    {"business_ui_GetJobTitle", 0x54ced0, 32, 0xd367b57a, reinterpret_cast<void *>(&business_ui::GetJobTitle)},
    {"business_ui_PriceLevelFactor", 0x54d1c0, 32, 0x80bb42c4,
     reinterpret_cast<void *>(&business_ui::PriceLevelFactor)},
    {"business_ui_FairWageOfPerson", 0x54d400, 32, 0x6b678489,
     reinterpret_cast<void *>(&business_ui::FairWageOfPerson)},
    {"cTSUISkillsCtrl_ctor", 0x7c34ea, 32, 0x9d9db355, const_cast<uint8_t *>(&cTSUISkillsCtrl_Constructor)},
    {"cTSUISkillsCtrl_dtor", 0x7c3514, 32, 0xfd7e517b, const_cast<uint8_t *>(&cTSUISkillsCtrl_Destructor)},
    {"cTSUISkillsCtrl_Attach", 0x7c3574, 32, 0x2480a755, reinterpret_cast<void *>(&cTSUISkillsCtrlAdapters::Attach)},
    {"cTSUISkillsCtrl_Clear", 0x7c36e5, 32, 0x9bc00e9b, reinterpret_cast<void *>(&cTSUISkillsCtrlAdapters::Clear)},
    {"cTSUISkillsCtrl_Detach", 0x7c371c, 28, 0x0ec56325, reinterpret_cast<void *>(&cTSUISkillsCtrlAdapters::Detach)},
    {"cTSUISkillsCtrl_ShowNeighbor", 0x7c3738, 32, 0x4167d1c5,
     reinterpret_cast<void *>(&cTSUISkillsCtrlAdapters::ShowNeighbor)},
    {"cTSUISkillsCtrl_ShowPerson", 0x7c3789, 32, 0xb901c8a1,
     reinterpret_cast<void *>(&cTSUISkillsCtrlAdapters::ShowPerson)},
    {"CASComponentList_Get", 0x7c3bb4, 32, 0x252a1d17, reinterpret_cast<void *>(&CASComponentListAdapters::Get)},
    {"CASComponentList_Add", 0x7c3d1e, 32, 0x8a355d7a, reinterpret_cast<void *>(&CASComponentListAdapters::Add)},
    {"CASComponentList_Init", 0x7c3ed4, 32, 0x6da97d43, reinterpret_cast<void *>(&CASComponentListAdapters::Init)},
    {"cTSUISimViewCtrl_ctor", 0x7c3f02, 32, 0x84d25682, const_cast<uint8_t *>(&cTSUISimViewCtrl_Constructor)},
    {"cTSUISimViewCtrl_dtor", 0x7c3f2c, 32, 0x90184689, const_cast<uint8_t *>(&cTSUISimViewCtrl_Destructor)},
    {"cTSUISimViewCtrl_Attach", 0x7c3fa1, 32, 0x98e0007e, reinterpret_cast<void *>(&cTSUISimViewCtrlAdapters::Attach)},
    {"cTSUISimViewCtrl_SetOutfit", 0x7c405d, 15, 0xe8b5abcc,
     reinterpret_cast<void *>(&cTSUISimViewCtrlAdapters::SetOutfit)},
    {"cTSUISimViewCtrl_Detach", 0x7c406c, 25, 0xb7cd6af5, reinterpret_cast<void *>(&cTSUISimViewCtrlAdapters::Detach)},
    {"cTSUISimViewCtrl_Update", 0x7c4085, 32, 0x2684fdda, reinterpret_cast<void *>(&cTSUISimViewCtrlAdapters::Update)},
};
REGISTER_HOOKS(kHooks);

} // namespace
