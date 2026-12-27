#include "hook/hooks.h"
#include "sg/cTSConfigMaterialSettings.h"

namespace {

using C = cTSConfigMaterialSettings;

const HookSpec kHooks[] = {
    // The class: its only maker (cTSSGSystem's ReadShaderOptions 0x24ebd0, ours) news ours; an object built through
    // the original constructor is ours too (the destructors 0xb39950 / 0xb39970 and DoMessage 0xb39990 are in effect
    // through our vtables).
    {"cTSConfigMaterialSettings_Construct", 0xb39920, 32, 0xe330d692,
     const_cast<uint8_t *>(&cTSConfigMaterialSettings_Constructor)},
    {"cTSConfigMaterialSettings_Init", 0xb39d50, 32, 0x0d0129cd, MemberAddress<&C::Init>()},
    {"cTSConfigMaterialSettings_ReparseShaders", 0xb3a2d0, 32, 0xaecc7695, MemberAddress<&C::ReparseShaders>()},
    {"cTSConfigMaterialSettings_SetReduceBoneWeights", 0xb3a380, 32, 0xcb22ea21, MemberAddress<&C::SetReduceBoneWeights>()},
    {"cTSConfigMaterialSettings_SetBumpMapping", 0xb3a3d0, 32, 0x49e585af, MemberAddress<&C::SetBumpMapping>()},
    {"cTSConfigMaterialSettings_SetCausticsEnabled", 0xb3a410, 32, 0x75707ed1, MemberAddress<&C::SetCausticsEnabled>()},
    {"cTSConfigMaterialSettings_SetFlagSkinnedObjects", 0xb3a450, 32, 0xd7d3d5c4, MemberAddress<&C::SetFlagSkinnedObjects>()},
    {"cTSConfigMaterialSettings_SetGPUCompositing", 0xb3a490, 32, 0x4b1cddc9, MemberAddress<&C::SetGPUCompositing>()},
    {"cTSConfigMaterialSettings_SetMorph", 0xb3a4e0, 32, 0xba54a72e, MemberAddress<&C::SetMorph>()},
    {"cTSConfigMaterialSettings_SetRaiseLightSnowFF", 0xb3a530, 32, 0x5aad5e78, MemberAddress<&C::SetRaiseLightSnowFF>()},
    {"cTSConfigMaterialSettings_SetSimpleTerrain", 0xb3a580, 32, 0x8aec585e, MemberAddress<&C::SetSimpleTerrain>()},
    {"cTSConfigMaterialSettings_SetSpecHighlights", 0xb3a5c0, 32, 0xc29d9820, MemberAddress<&C::SetSpecHighlights>()},
    {"cTSConfigMaterialSettings_SetUseLODs", 0xb3a610, 32, 0xe37824a2, MemberAddress<&C::SetUseLODs>()},
    {"cTSConfigMaterialSettings_SetUsePS30", 0xb3a660, 32, 0x8d02e5ad, MemberAddress<&C::SetUsePS30>()},
    {"cTSConfigMaterialSettings_SetUseShaders", 0xb3a6b0, 32, 0x8b502a9f, MemberAddress<&C::SetUseShaders>()},
    {"cTSConfigMaterialSettings_SetVS2LoopsFunctional", 0xb3a700, 32, 0xf3c7aea2, MemberAddress<&C::SetVS2LoopsFunctional>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
