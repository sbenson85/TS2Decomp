#include "hook/hooks.h"
#include "ui/cTSWinProcAspirationScorePopup.h"
#include "ui/cTSWinProcInfluenceScorePopup.h"
#include "ui/cTSWinProcLTAScorePopup.h"
#include "ui/cTSWinProcMoodPopup.h"

#pragma comment(linker, "/include:??0cTSWinProcAspirationScorePopup@@QAE@I@Z")
#pragma comment(linker, "/include:??0cTSWinProcInfluenceScorePopup@@QAE@I@Z")
#pragma comment(linker, "/include:??0cTSWinProcLTAScorePopup@@QAE@I@Z")
#pragma comment(linker, "/include:??0cTSWinProcMoodPopup@@QAE@I@Z")

// The callouts over the live panel's bars: with their constructors every object carries our tables.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcAspirationScorePopup_ctor", 0x759871, 32, 0xb1b75189, const_cast<uint8_t *>(&cTSWinProcAspirationScorePopup_Constructor)},
    {"cTSWinProcInfluenceScorePopup_ctor", 0x7598b1, 32, 0x00ecb9a0, const_cast<uint8_t *>(&cTSWinProcInfluenceScorePopup_Constructor)},
    {"cTSWinProcLTAScorePopup_ctor", 0x7598f1, 32, 0x81aea8d3, const_cast<uint8_t *>(&cTSWinProcLTAScorePopup_Constructor)},
    {"cTSWinProcMoodPopup_ctor", 0x759962, 32, 0xcb124ffb, const_cast<uint8_t *>(&cTSWinProcMoodPopup_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
