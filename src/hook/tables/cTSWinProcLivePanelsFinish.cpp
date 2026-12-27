// The live mode's sell, interests and satisfaction panels, and the days of the week of the career panels
// (docs/subsystems/ui-game/live-mode-panels.md). Only the panels' factories are hooked; all else is reached from these and
// from the factories of the panels that have an interests panel or a days of the week control
// (src/hook/tables/cTSWinProcLivePanelsB.cpp).
#include "hook/hooks.h"
#include "ui/cTSWinProcPanelInterests.h"
#include "ui/cTSWinProcPanelSatisfaction.h"
#include "ui/cTSWinProcSellPanel.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcSellPanel_Create", 0x63d9ae, 32, 0x12406cb8, reinterpret_cast<void *>(&cTSWinProcSellPanel::Create)},
    {"cTSWinProcPanelInterests_Create", 0x661eb4, 32, 0xbc06cc62, reinterpret_cast<void *>(&cTSWinProcPanelInterests::Create)},
    {"cTSWinProcPanelSatisfaction_Create", 0x67149d, 32, 0x2e39f309,
     reinterpret_cast<void *>(&cTSWinProcPanelSatisfaction::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
