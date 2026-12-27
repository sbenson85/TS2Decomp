// cTSUIServiceManager (lane KM; UI setup & service getters lane 261219ah, src/ui/cTSUIServiceManager.h):
// the COM director factory (class 0xebd09b02), the 6 UI setup helpers, their internal helpers, and the 5
// service-getter wrappers they call.
#include "hook/hooks.h"
#include "ui/cTSUIServiceManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUIServiceManager_Create", 0x73f8af, 32, 0xa2497c04, reinterpret_cast<void *>(&cTSUIServiceManager::Create)},
    {"cTSUIServiceManager_SetUpUIControls", 0x7408f4, 32, 0xa1e497fe,
     reinterpret_cast<void *>(&cTSUIServiceManager::Adapters::SetUpUIControls)},
    {"cTSUIServiceManager_SetUpFontsAndImages", 0x7406c1, 32, 0xa3337e11,
     reinterpret_cast<void *>(&cTSUIServiceManager::SetUpFontsAndImages)},
    {"cTSUIServiceManager_SetUpMainWindow", 0x740c99, 32, 0x77b4f1a0,
     reinterpret_cast<void *>(&cTSUIServiceManager::SetUpMainWindow)},
    {"cTSUIServiceManager_SetUpToolTipManager", 0x7436b1, 32, 0x8433cf4a,
     reinterpret_cast<void *>(&cTSUIServiceManager::SetUpToolTipManager)},
    {"cTSUIServiceManager_LoadCursors", 0x73ffae, 32, 0x303e9dd9,
     reinterpret_cast<void *>(&cTSUIServiceManager::LoadCursors)},
    {"cTSUIServiceManager_LoadFontStyles", 0x740422, 32, 0x7f90bcb3,
     reinterpret_cast<void *>(&cTSUIServiceManager::Adapters::LoadFontStyles)},
    {"cTSUIServiceManager_LoadControlImage", 0x73f91c, 32, 0x4009f968,
     reinterpret_cast<void *>(&cTSUIServiceManager::LoadControlImage)},
    {"cTSUIServiceManager_LoadCursorFile", 0x73fbc4, 32, 0x854572ac,
     reinterpret_cast<void *>(&cTSUIServiceManager::Adapters::LoadCursorFile)},
    {"cTSUIServiceManager_FontAliasCallback", 0x73faea, 18, 0xc68ca82a,
     reinterpret_cast<void *>(&cTSUIServiceManager::FontAliasCallback)},
    {"cTSUIServiceManager_AddFontAlias", 0x73facf, 27, 0x22f73d56,
     reinterpret_cast<void *>(&cTSUIServiceManager::AddFontAlias)},
    {"cTSUIServiceManager_FontStyleCallback", 0x73fbb2, 18, 0x16c8ab44,
     reinterpret_cast<void *>(&cTSUIServiceManager::FontStyleCallback)},
    {"cTSUIServiceManager_AddFontStyleEntry", 0x73fafc, 32, 0xb08244c0,
     reinterpret_cast<void *>(&cTSUIServiceManager::AddFontStyleEntry)},
    {"GetCachedWinCtrlMgr", 0x20e05c, 32, 0xb527a1a6, reinterpret_cast<void *>(&GetCachedWinCtrlMgr)},
    {"AcquireViewService", 0x18ae10, 32, 0x74d20d9e, reinterpret_cast<void *>(&AcquireViewService)},
    {"AcquireFontSysService", 0x20db1f, 32, 0xa0d8baba, reinterpret_cast<void *>(&AcquireFontSysService)},
    {"AcquireWinProcMgrService", 0x20dbfd, 32, 0x8fbccb1c, reinterpret_cast<void *>(&AcquireWinProcMgrService)},
    {"AcquireSettingsService", 0x1cbaf3, 32, 0xbfaaeed7, reinterpret_cast<void *>(&AcquireSettingsService)},
    {"GetCachedFontSysService", 0x9c59ad, 32, 0x2db8e0bc, reinterpret_cast<void *>(&GetCachedFontSysService)},
    {"ParseFontStyleDefinition", 0xb824b0, 32, 0xb76fa344, reinterpret_cast<void *>(&ParseFontStyleDefinition)},
};
REGISTER_HOOKS(kHooks);

} // namespace
