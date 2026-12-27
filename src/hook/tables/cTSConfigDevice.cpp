#include "hook/hooks.h"
#include "ts/cTSConfigDevice.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSConfigDeviceSettings_RegistryFor", 0xb6f910, 32, 0x93d365cc,
     reinterpret_cast<void *>(&cTSConfigDeviceSettingsRegistry::RegistryFor)},
    // Also called by 0x64d46f, original code.
    {"cTSConfigDeviceSettings_SetDeviceMode", 0xb6fb30, 32, 0x57cab974,
     reinterpret_cast<void *>(&cTSConfigDeviceSettings::SetDeviceMode)},
    {"cTSConfigDeviceSettings_StartDevice", 0xb6f5e0, 32, 0x747b3d1b,
     MemberAddress(&cTSConfigDeviceSettings::StartDevice)},
};
REGISTER_HOOKS(kHooks);

} // namespace
