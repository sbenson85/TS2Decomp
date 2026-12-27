#include "hook/hooks.h"
#include "ui/cTSWinProcLivePetPanel.h"

// The live mode panel for a pet: its COM class makes every panel, the rest of the game reaches it through our vtables.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcLivePetPanel_Create", 0x645383, 32, 0x9f26ab5b, reinterpret_cast<void *>(&cTSWinProcLivePetPanel::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
