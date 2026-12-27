#include "hook/hooks.h"
#include "ts/cTSEnvironmentScoreManager.h"

namespace {

// Slot 4 (0x1a9f00) is a cross-family folded tail-jump to slot 6 already verified in cGZEventReflector; never hook it.
const HookSpec kHooks[] = {
    {"cTSEnvironmentScoreManager_Create", 0x45a650, 32, 0x90526876,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManager::Create)},
    {"cTSEnvironmentScoreManager_QueryInterface", 0x45b560, 32, 0x49ed51d9,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::QueryInterface)},
    {"cTSEnvironmentScoreManager_AddRef", 0x45a3a0, 8, 0xcdb9a844,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::AddRef)},
    {"cTSEnvironmentScoreManager_Release", 0x45b5a0, 23, 0x45c0b58a,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::Release)},
    {"cTSEnvironmentScoreManager_DoMessage", 0x45a3b0, 32, 0x760e9a27,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::DoMessage)},
    {"cTSEnvironmentScoreManager_Shutdown", 0x45b840, 32, 0xcbfa2b12,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::Shutdown)},
    {"cTSEnvironmentScoreManager_LoadObjectScoreCurve", 0x45ad30, 32, 0x49a595eb,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::LoadObjectScoreCurve)},
    {"cTSEnvironmentScoreManager_SetParameter", 0x45b730, 19, 0x05bee20b,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::SetParameter)},
    {"cTSEnvironmentScoreManager_GetEnvironmentScore", 0x45a930, 32, 0x51bdb231,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::GetEnvironmentScore)},
    {"cTSEnvironmentScoreManager_GetRoomId", 0x45a870, 32, 0xb227399d,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::GetRoomId)},
    {"cTSEnvironmentScoreManager_DeletingDestructor", 0x45a290, 32, 0xe98c1d00,
     reinterpret_cast<void *>(&cTSEnvironmentScoreManagerAdapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
