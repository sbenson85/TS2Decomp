#include "hook/hooks.h"
#include "ui/cTSWinProcViewStoryNeighborhoodWelcome.h"

namespace {

using Adapters = nTSUI::cTSWinProcViewStoryNeighborhoodWelcomeAdapters;

// Not hooked: the folded bodies in the vtables (AddRef and Release with their thunks, 0x145520, 0x60f295), which the class
// overrides.
const HookSpec kHooks[] = {
    {"cTSWinProcViewStoryNeighborhoodWelcome_Constructor", 0x611be4, 32, 0x7460d953,
     const_cast<uint8_t *>(&nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_Constructor)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_Destructor", 0x611cc1, 32, 0xe96422fb,
     const_cast<uint8_t *>(&nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_Destructor)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_Create", 0x611f7e, 32, 0x76b34a1f,
     reinterpret_cast<void *>(&nTSUI::cTSWinProcViewStoryNeighborhoodWelcome::Create)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_QueryInterface", 0x61220f, 32, 0x73737e8a,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_DeletingDestructor", 0x611e19, 32, 0x193ae2ef,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_DoWinProcMessage", 0x611f55, 32, 0x7fdc7d89,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_OnGenMessage5", 0x612b77, 12, 0x481cd0ba,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_OnGenMessage6", 0x612c80, 32, 0x328af55a,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_OnCommand", 0x612c62, 30, 0x4bd6fde3,
     reinterpret_cast<void *>(&Adapters::OnCommand)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_Init", 0x611fd6, 32, 0x054e2179,
     reinterpret_cast<void *>(&Adapters::Init)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_Shutdown", 0x612b61, 22, 0x87d70d3e,
     reinterpret_cast<void *>(&Adapters::Shutdown)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_Hide", 0x611fc4, 18, 0x27c438b4,
     reinterpret_cast<void *>(&Adapters::Hide)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_Show", 0x6129a2, 32, 0xd0ddcf28,
     reinterpret_cast<void *>(&Adapters::Show)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_Refresh", 0x61225c, 32, 0xbe67512d,
     reinterpret_cast<void *>(&Adapters::Refresh)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_SelectEntry", 0x61298e, 20, 0x9f31c5e7,
     reinterpret_cast<void *>(&Adapters::SelectEntry)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_DoMessage", 0x611e54, 32, 0x565a8a37,
     reinterpret_cast<void *>(&Adapters::DoMessage)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_Close", 0x611e3b, 25, 0xb08aa4bd,
     reinterpret_cast<void *>(&Adapters::Close)},
    {"cTSWinProcViewStoryNeighborhoodWelcome_OnButton", 0x612b83, 32, 0xfc612d84,
     reinterpret_cast<void *>(&Adapters::OnButton)},
};
REGISTER_HOOKS(kHooks);

} // namespace
