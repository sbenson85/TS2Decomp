#include "hook/hooks.h"
#include "ui/RewardProducts.h"
#include "ui/cTSWinProcAspirationRewardsCatalog.h"
#include "ui/cTSWinProcCareerRewardsCatalog.h"
#include "ui/cTSWinProcWantInfoPopup.h"

#pragma comment(linker, "/include:??0cTSWinProcCareerRewardsCatalog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcAspirationRewardsCatalog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcWantInfoPopup@@QAE@I@Z")

// The rewards panel's two catalogs and the callout of the wants and fears panel: with their constructors every object
// carries our tables. The game's own code also asks which products are career rewards.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcCareerRewardsCatalog_ctor", 0x667862, 32, 0x30a45261,
     const_cast<uint8_t *>(&cTSWinProcCareerRewardsCatalog_Constructor)},
    {"cTSWinProcAspirationRewardsCatalog_ctor", 0x667775, 32, 0xc067be8a,
     const_cast<uint8_t *>(&cTSWinProcAspirationRewardsCatalog_Constructor)},
    {"cTSWinProcWantInfoPopup_ctor", 0x662a86, 32, 0x73162688,
     const_cast<uint8_t *>(&cTSWinProcWantInfoPopup_Constructor)},
    {"IsCareerReward_Selector", 0x777f56, 32, 0xdc011005,
     reinterpret_cast<void *>(static_cast<bool (*)(cITSObjectSelector *)>(&IsCareerReward))},
    {"IsCareerReward_Product", 0x777f79, 32, 0x434839cf,
     reinterpret_cast<void *>(static_cast<bool (*)(cITSProduct *)>(&IsCareerReward))},
    {"IsCareerRewardUnlocked_Product", 0x778103, 32, 0x3caafed4,
     reinterpret_cast<void *>(static_cast<bool (*)(cITSProduct *)>(&IsCareerRewardUnlocked))},
};
REGISTER_HOOKS(kHooks);

} // namespace
