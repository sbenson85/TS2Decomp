#include "hook/hooks.h"
#include "hook/CommandSlotAdapters.h"
#include "gz/LightingCommands.h"
#include "gz/MaterialCommands.h"

namespace {

namespace sg = nGZSceneGraph;

const HookSpec kHooks[] = {
    {"cShaderProgramCommand_ResetSource", 0xad0310, 32, 0xd3103965, MemberAddress(&sg::cShaderProgramCommand::ResetSource)},
    {"ThrowIfNullMaterial", 0xace700, 32, 0x22f470fd, reinterpret_cast<void*>(&sg::ThrowIfNullMaterial)},
    {"cControlCommand_vf4", 0xb3dab0, 32, 0x422b28cc, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cControlCommand>)},
    {"cControlCommand_vf5", 0xb3efc0, 6, 0x11241114, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cControlCommand>)},
    {"cDiffusionParamCommand_vf4", 0xb3db90, 32, 0x301185e2, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cDiffusionParamCommand>)},
    {"cDiffusionParamCommand_vf5", 0xb3efd0, 6, 0x54309ad4, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cDiffusionParamCommand>)},
    {"cEnvironmentShadeCommand_vf4", 0xb3dd60, 32, 0x68c724d5, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cEnvironmentShadeCommand>)},
    {"cEnvironmentShadeCommand_vf5", 0xb3efe0, 6, 0xffd48c53, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cEnvironmentShadeCommand>)},
    {"cFlatShadeCommand_vf4", 0xb3de10, 32, 0x9b4967e5, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cFlatShadeCommand>)},
    {"cFlatShadeCommand_vf5", 0xb3eff0, 6, 0xe27891b5, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cFlatShadeCommand>)},
    {"cFogCommand_vf4", 0xb3df50, 32, 0x96f391a5, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cFogCommand>)},
    {"cLightCommand_vf4", 0xb3dff0, 32, 0x60555a62, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cLightCommand>)},
    {"cLightMapCommand_vf4", 0xb3e1b0, 32, 0x3dbd9f94, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cLightMapCommand>)},
    {"cLightMapCommand_vf5", 0xb3f000, 6, 0xebb20e5d, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cLightMapCommand>)},
    {"cLightingModifiersCommand_vf4", 0xb3e2c0, 32, 0x4d834461, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cLightingModifiersCommand>)},
    {"cLightingModifiersCommand_vf5", 0xb3f010, 6, 0x68c61aeb, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cLightingModifiersCommand>)},
    {"cObjectLightThresholdCommand_vf4", 0xb3e890, 32, 0x25bac103, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cObjectLightThresholdCommand>)},
    {"cObjectLightThresholdCommand_vf5", 0xb3f030, 6, 0xeb224642, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cObjectLightThresholdCommand>)},
    {"cParticleShadeCommand_vf4", 0xb3e8c0, 32, 0x68c724d5, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cParticleShadeCommand>)},
    {"cParticleShadeCommand_vf5", 0xb3f040, 6, 0x97579fdb, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cParticleShadeCommand>)},
    {"cPortalSaturationCommand_vf4", 0xb3e970, 32, 0x25bac103, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cPortalSaturationCommand>)},
    {"cPortalSaturationCommand_vf5", 0xb3f050, 6, 0xba8bc9fc, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cPortalSaturationCommand>)},
    {"cProjectiveShadowStrengthCommand_vf4", 0xb3e9a0, 32, 0x25bac103, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cProjectiveShadowStrengthCommand>)},
    {"cProjectiveShadowStrengthCommand_vf5", 0xb3f060, 6, 0x5bfda52d, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cProjectiveShadowStrengthCommand>)},
    {"cSkylightShadeCommand_vf4", 0xb3e9d0, 32, 0x68c724d5, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cSkylightShadeCommand>)},
    {"cSkylightShadeCommand_vf5", 0xb3f070, 6, 0x4651b8cb, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cSkylightShadeCommand>)},
    {"cTransitionTimesCommand_vf4", 0xb3ebc0, 32, 0x5f6d59c7, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cTransitionTimesCommand>)},
    {"cTransitionTimesCommand_vf5", 0xb3f090, 6, 0x5a54becf, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cTransitionTimesCommand>)},
    {"cUIShadeCommand_vf4", 0xb3ec20, 32, 0x68c724d5, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cUIShadeCommand>)},
    {"cUIShadeCommand_vf5", 0xb3f0a0, 6, 0xa61e87e7, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cUIShadeCommand>)},
    {"cUnlitRoomColorCommand_vf4", 0xb3ecc0, 32, 0x37ab13f6, reinterpret_cast<void *>(&CommandSlotAdapters::Execute<cUnlitRoomColorCommand>)},
    {"cUnlitRoomColorCommand_vf5", 0xb3f0b0, 6, 0x1de91485, reinterpret_cast<void *>(&CommandSlotAdapters::GetName<cUnlitRoomColorCommand>)},
};
REGISTER_HOOKS(kHooks);

} // namespace
