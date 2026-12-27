#include "hook/hooks.h"
#include "ui/ElideText.h"
#include "ui/UINameText.h"
#include "ui/cTSWinProcMajorDescriptionPopup.h"
#include "ui/cTSWinProcPanelJob.h"

#pragma comment(linker, "/include:??0cTSWinProcPanelJob@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcMajorDescriptionPopup@@QAE@I@Z")

// The live mode panel with the selected Sim's career, the popup about a major, and the texts they show.
namespace {

using PanelAdapters = cTSWinProcPanelJobAdapters;
using PopupAdapters = cTSWinProcMajorDescriptionPopupAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcPanelJob_ctor", 0x6550a4, 32, 0xc7f1162e, const_cast<uint8_t *>(&cTSWinProcPanelJob_Constructor)},
    {"cTSWinProcPanelJob_dtor", 0x6551dd, 32, 0x41ee1b60, const_cast<uint8_t *>(&cTSWinProcPanelJob_Destructor)},
    {"cTSWinProcPanelJob_DeletingDestructor", 0x655352, 32, 0x4ea9c58e,
     reinterpret_cast<void *>(&PanelAdapters::DeletingDestructor)},
    {"cTSWinProcPanelJob_QueryInterface", 0x655ce9, 32, 0xdeaff087,
     reinterpret_cast<void *>(&PanelAdapters::QueryInterface)},
    {"cTSWinProcPanelJob_DoWinProcMessage", 0x655488, 32, 0x4e63f65c,
     reinterpret_cast<void *>(&PanelAdapters::DoWinProcMessage)},
    {"cTSWinProcPanelJob_OnGenMessage5", 0x659dfb, 32, 0x5a4654a0,
     reinterpret_cast<void *>(&PanelAdapters::OnGenMessage5)},
    {"cTSWinProcPanelJob_OnGenMessage6", 0x65a3be, 32, 0x56c5d038,
     reinterpret_cast<void *>(&PanelAdapters::OnGenMessage6)},
    {"cTSWinProcPanelJob_OnCommand", 0x65a361, 32, 0x54133df1, reinterpret_cast<void *>(&PanelAdapters::OnCommand)},
    {"cTSWinProcPanelJob_OnButtonClicked", 0x65a15d, 32, 0xf8be1487,
     reinterpret_cast<void *>(&PanelAdapters::OnButtonClicked)},
    {"cTSWinProcPanelJob_ShowSelectedSim", 0x65a60e, 32, 0xc22f9702,
     reinterpret_cast<void *>(&PanelAdapters::ShowSelectedSim)},
    {"cTSWinProcPanelJob_SetLook", 0x655d5d, 32, 0x2dfc5fad, reinterpret_cast<void *>(&PanelAdapters::SetLook)},
    {"cTSWinProcPanelJob_SetShowsCustomText", 0x659d30, 27, 0x4ede10cf,
     reinterpret_cast<void *>(&PanelAdapters::SetShowsCustomText)},
    {"cTSWinProcPanelJob_SetCustomText", 0x655e01, 32, 0x2149f051,
     reinterpret_cast<void *>(&PanelAdapters::SetCustomText)},
    {"cTSWinProcPanelJob_DoMessage", 0x655374, 32, 0xdcb65c7d, reinterpret_cast<void *>(&PanelAdapters::DoMessage)},
    {"cTSWinProcPanelJob_ShowSim", 0x65a64f, 32, 0x12ec1bc3, reinterpret_cast<void *>(&PanelAdapters::ShowSim)},
    {"cTSWinProcPanelJob_ShowTeen", 0x6599d3, 32, 0x94736225, reinterpret_cast<void *>(&PanelAdapters::ShowTeen)},
    {"cTSWinProcPanelJob_ShowPensioner", 0x657f64, 32, 0x4bcfde49,
     reinterpret_cast<void *>(&PanelAdapters::ShowPensioner)},
    {"cTSWinProcPanelJob_ShowStudent", 0x659d4b, 32, 0x40b72fe4, reinterpret_cast<void *>(&PanelAdapters::ShowStudent)},
    {"cTSWinProcPanelJob_ShowStudies", 0x655e2b, 32, 0x33d82730, reinterpret_cast<void *>(&PanelAdapters::ShowStudies)},
    {"cTSWinProcPanelJob_ShowSchool", 0x6590eb, 32, 0xa3be0b07, reinterpret_cast<void *>(&PanelAdapters::ShowSchool)},
    {"cTSWinProcPanelJob_ShowJob", 0x6581ca, 32, 0x366941bb, reinterpret_cast<void *>(&PanelAdapters::ShowJob)},
    {"cTSWinProcPanelJob_ShowPension", 0x658f06, 32, 0x3a30fa73, reinterpret_cast<void *>(&PanelAdapters::ShowPension)},
    {"cTSWinProcPanelJob_UpdateSkills", 0x65a98d, 32, 0xae93643c,
     reinterpret_cast<void *>(&PanelAdapters::UpdateSkills)},
    {"cTSWinProcPanelJob_UpdateBadges", 0x65a48e, 32, 0xef67edd2,
     reinterpret_cast<void *>(&PanelAdapters::UpdateBadges)},
    {"cTSWinProcPanelJob_ShowMajorDescription", 0x658d8c, 32, 0x5700b1ae,
     reinterpret_cast<void *>(&PanelAdapters::ShowMajorDescription)},
    {"cTSWinProcPanelJob_HideMajorDescription", 0x6556d9, 20, 0x8ec6ef06,
     reinterpret_cast<void *>(&PanelAdapters::HideMajorDescription)},
    {"cTSWinProcPanelJob_ShowWorkDays", 0x657d17, 32, 0xbf1a6f33,
     reinterpret_cast<void *>(&cTSWinProcPanelJob::ShowWorkDays)},
    {"cTSWinProcPanelJob_Create", 0x655682, 32, 0xd32417fd, reinterpret_cast<void *>(&cTSWinProcPanelJob::Create)},
    {"cTSWinProcPanelJob_GetClassId", 0x6556c2, 6, 0x244dc597,
     reinterpret_cast<void *>(&cTSWinProcPanelJob::GetClassId)},
    {"cTSWinProcMajorDescriptionPopup_ctor", 0x655064, 32, 0x776406de,
     const_cast<uint8_t *>(&cTSWinProcMajorDescriptionPopup_Constructor)},
    {"cTSWinProcMajorDescriptionPopup_dtor", 0x6551c1, 28, 0x9cabe29b,
     const_cast<uint8_t *>(&cTSWinProcMajorDescriptionPopup_Destructor)},
    {"cTSWinProcMajorDescriptionPopup_DeletingDestructor", 0x655330, 32, 0xf153e723,
     reinterpret_cast<void *>(&PopupAdapters::DeletingDestructor)},
    {"cTSWinProcMajorDescriptionPopup_QueryInterface", 0x655c96, 32, 0x2b8823b4,
     reinterpret_cast<void *>(&PopupAdapters::QueryInterface)},
    {"cTSWinProcMajorDescriptionPopup_GetScriptInstance", 0x6556c8, 17, 0xad805d8b,
     reinterpret_cast<void *>(&PopupAdapters::GetScriptInstance)},
    {"cTSWinProcMajorDescriptionPopup_OnBeforeShow", 0x6556ed, 32, 0x3aa10eba,
     reinterpret_cast<void *>(&PopupAdapters::OnBeforeShow)},
    {"ui_text_GetWeekdayLetter", 0x74311f, 32, 0x0dde6c99, reinterpret_cast<void *>(&ui_text::GetWeekdayLetter)},
    {"ui_text_FormatMajorName", 0x722428, 32, 0xca6c464c, reinterpret_cast<void *>(&ui_text::FormatMajorName)},
    {"ui_text_SetElidedCaption", 0x7446ac, 32, 0x64db82ae, reinterpret_cast<void *>(&ui_text::SetElidedCaption)},
};
REGISTER_HOOKS(kHooks);

} // namespace
