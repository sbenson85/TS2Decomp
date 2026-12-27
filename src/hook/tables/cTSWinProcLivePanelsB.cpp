// The live mode's panels with who the selected Sim is, in tabs (Simology, and Petology for a pet), and a pet's job
// (docs/subsystems/ui-game/live-mode-panels.md). Hooked are the three factories; the panels in the tabs, their thumbnails
// and all else are reached from these.
#include "hook/hooks.h"
#include "ui/cTSWinProcPanelPetCareer.h"
#include "ui/cTSWinProcPanelPetology.h"
#include "ui/cTSWinProcPanelSimology.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcPanelPetCareer_Create", 0x65aea7, 32, 0xae49d9c6,
     reinterpret_cast<void *>(&cTSWinProcPanelPetCareer::Create)},
    {"cTSWinProcPanelSimology_Create", 0x670718, 32, 0xbb8505ef,
     reinterpret_cast<void *>(&cTSWinProcPanelSimology::Create)},
    {"cTSWinProcPanelPetology_Create", 0x670dc2, 32, 0x37d85dab,
     reinterpret_cast<void *>(&cTSWinProcPanelPetology::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
