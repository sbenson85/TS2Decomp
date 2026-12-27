#include "hook/hooks.h"
#include "ui/cTSUIMode.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUIModePauseHold_Construct", 0x61942b, 23, 0xd2da6369, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructPauseHold)},
    {"SetBuildModeDisplay", 0x620f67, 32, 0x6278b0f5, reinterpret_cast<void *>(&cTSUIModeAdapters::SetBuildModeDisplay)},
    {"cTSUIModeBuild_Construct", 0x619442, 32, 0x623936b8, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructBuild)},
    {"cTSUIModeBuy_Construct", 0x6194e1, 32, 0x016dfe7c, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructBuy)},
    {"cTSUIModeReward_Construct", 0x619f86, 32, 0x31544324, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructReward)},
    {"cTSUIModeOptions_Construct", 0x619e26, 32, 0x0dcc6a51, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructOptions)},
    {"cTSUIModeNeighborhood_Construct", 0x619c09, 32, 0x51be63ee, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructNeighborhood)},
    {"cTSUIModePainting_Construct", 0x619ee4, 32, 0x357e68dd, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructPainting)},
    {"cTSUIModeCAS_Construct", 0x6195a1, 32, 0x9e8a427e, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructCAS)},
    {"cTSUIModeLive_Construct", 0x619a89, 32, 0xf8e815f8, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructLive)},
    {"cTSUIModeNone_Construct", 0x619c9d, 32, 0xb5ef44b4, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructNone)},
    {"cTSUIModeCinematic_Construct", 0x619778, 32, 0x4a2daf0e, reinterpret_cast<void *>(&cTSUIModeAdapters::ConstructCinematic)},
    {"cTSUIModeToolHolder_ReleaseTool", 0x62056c, 32, 0xe1a274a2, reinterpret_cast<void *>(&cTSUIModeAdapters::ReleaseTool)},
    {"cTSUIModeToolHolder_SelectTool", 0x61b75f, 32, 0x097cd451, reinterpret_cast<void *>(&cTSUIModeAdapters::SelectTool)},
    {"cTSUIModeReward_ReleaseTool", 0x620643, 32, 0x2f4de942, reinterpret_cast<void *>(&cTSUIModeAdapters::ReleaseRewardTool)},
    {"cTSUIModeReward_SelectTool", 0x61b843, 32, 0x66f0243c, reinterpret_cast<void *>(&cTSUIModeAdapters::SelectRewardTool)},
    {"cTSUIModeAlbum_vf0", 0x61aaa8, 31, 0x708a9656, reinterpret_cast<void *>(&cTSUIModeAdapters::DeleteAlbum)},
};
REGISTER_HOOKS(kHooks);

} // namespace
