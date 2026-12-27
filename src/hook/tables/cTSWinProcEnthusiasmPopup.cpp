#include "hook/hooks.h"
#include "ui/cTSWinProcEnthusiasmPopup.h"

#pragma comment(linker, "/include:??0cTSWinProcEnthusiasmPopup@@QAE@I@Z")

// The callout of a hobby's enthusiasm: a real class, and the two token helpers the game's enthusiasm thumbnails call too.
namespace {

using Adapters = cTSWinProcEnthusiasmPopupAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcEnthusiasmPopup_Constructor", 0x789fc1, 32, 0x8fd442c6,
     const_cast<uint8_t *>(&cTSWinProcEnthusiasmPopup_Constructor)},
    {"cTSWinProcEnthusiasmPopup_Destructor", 0x78a184, 28, 0x579f4dbe,
     const_cast<uint8_t *>(&cTSWinProcEnthusiasmPopup_Destructor)},
    {"cTSWinProcEnthusiasmPopup_QueryInterface", 0x78afec, 32, 0x1aa61db0,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcEnthusiasmPopup_DeletingDestructor", 0x78a2ff, 32, 0x20310abc,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcEnthusiasmPopup_OnGenMessage5", 0x78b5e3, 32, 0x2000dec0,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcEnthusiasmPopup_GetScriptInstance", 0x78a4a6, 17, 0x8043ee26,
     reinterpret_cast<void *>(&Adapters::GetScriptInstance)},
    {"cTSWinProcEnthusiasmPopup_OnBeforeShow", 0x78a4e6, 32, 0x12e8a5e8,
     reinterpret_cast<void *>(&Adapters::OnBeforeShow)},
    {"FindHobbyToken", 0x54a7c0, 32, 0xaf391c3e, reinterpret_cast<void *>(&FindHobbyToken)},
    {"TokenHasProperty", 0x54b450, 32, 0x811dcfcd, reinterpret_cast<void *>(&TokenHasProperty)},
};
REGISTER_HOOKS(kHooks);

} // namespace
