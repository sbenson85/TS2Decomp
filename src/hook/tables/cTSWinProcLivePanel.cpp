#include "hook/hooks.h"
#include "ui/cTSWinProcLivePanel.h"

// The live mode panel for a Sim: its COM class makes every panel, the rest of the game reaches it through our vtables.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcLivePanel_Create", 0x63f0fb, 32, 0xd1a95d98, reinterpret_cast<void *>(&cTSWinProcLivePanel::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
