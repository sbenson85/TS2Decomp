#include "hook/hooks.h"
#include "app/FileSystemService.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSConfigurationManagerCommands.h"
#include "ts/cTSConfigurationManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSConfigurationManager_Create", 0xcd0360, 32, 0x58ed1afb, reinterpret_cast<void *>(&cTSConfigurationManager::Create)},
    {"cTSConfigurationManager_SetCurrentDevice", 0x7c4ff0, 13, 0x63d6ebcf, reinterpret_cast<void *>(&cTSConfigurationManagerAdapters::SetCurrentDevice)},
    {"CachedFileSystem", 0x9c59d9, 32, 0xf4f92374, reinterpret_cast<void *>(&CachedFileSystem)},
    {"ScopedRef_AcquireFileSystemRef", 0x20dafa, 32, 0x0d8a83a3, MemberAddress(&ScopedRef::AcquireFileSystemRef)},
    {"RegisterDeviceCapFunctions", 0xcb9200, 32, 0xa89fc669, reinterpret_cast<void *>(&tsconfig::RegisterDeviceCapFunctions)},
    {"DisplayFacts_Construct", 0xccdd80, 32, 0x18d37b61, reinterpret_cast<void *>(&cTSConfigurationManagerAdapters::ConstructDisplayFacts)},
    {"DisplayFacts_Destroy", 0xcce590, 32, 0x98494a58, reinterpret_cast<void *>(&cTSConfigurationManagerAdapters::DestroyDisplayFacts)},
    {"DisplayFacts_Read", 0xcd03d0, 32, 0x8c496b3a, MemberAddress(&tsconfig::DisplayFacts::Read)},
    {"ConfigDevice_ApplicationControlsAntialiasing", 0xcd1b60, 32, 0xe4ad9f2a, reinterpret_cast<void *>(&tsconfig::ApplicationControlsAntialiasing)},
    {"cTSConfigurationManager_DetectProcessor", 0xcd0600, 32, 0x5a5ed4ae, MemberAddress(&tsconfig::Device::DetectProcessor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
