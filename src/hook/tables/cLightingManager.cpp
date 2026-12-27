#include "gz/LightingCommands.h"
#include "hook/hooks.h"
#include "hook/CommandSlotAdapters.h"
#include "sg/LightAttributeCommands.h"
#include "sg/cLightingManager.h"
#include "sg/cLightingParserState.h"

#include <new>

namespace {

// A default constructor's entry: this in ecx (a dummy edx), returned.
template <class T> void *__fastcall PlacementNew(void *self, int) { return ::new (self) T(); }
// A destructor's entry: this in ecx (a dummy edx). The qualified call runs this class's destructor, not a virtual one.
template <class T> void __fastcall Destroy(T *self, void *) { self->T::~T(); }

// cLightingManager's slots (both faces) are not hooked: the constructor above gives every manager our tables, and
// the image's slot bodies are trapped (status rows in_effect "callers").

const HookSpec kHooks[] = {
    {"nTSSG_cLightingManager_EvaluateAmbient", 0x2d6740, 32, 0x046299f3, MemberAddress<&nTSSG::cLightingManager::EvaluateAmbient>()},
    {"nTSSG_cLightingManager_EvaluateAmbientScaled", 0x2d66f0, 32, 0x3dbb8222, MemberAddress<&nTSSG::cLightingManager::EvaluateAmbientScaled>()},
    {"nTSSG_cLightingManager_TerrainNormal", 0x2e3280, 32, 0x777fea67, MemberAddress<&nTSSG::cLightingManager::TerrainNormal>()},
    {"nTSSG_cLightingManager_TerrainHeight", 0x2e3640, 32, 0xbbcd8f1e, MemberAddress<&nTSSG::cLightingManager::TerrainHeight>()},
    {"nTSSG_cSunHeightMap_HeightAbove", 0x2e2aa0, 32, 0x80877cc9, MemberAddress(&nTSSG::cSunHeightMap::HeightAbove)},
    {"nTSSG_cSunHeightMap_Blend", 0x2d1600, 32, 0x8d8aa02d, MemberAddress(&nTSSG::cSunHeightMap::Blend)},
    {"nTSSG_cLightingManager_FindLightSet", 0x2d6b80, 32, 0xd095f855, MemberAddress<&nTSSG::cLightingManager::FindLightSet>()},
    {"nTSSG_cLightingManager_OrderSegment", 0x2e3120, 32, 0xda4e6ba0, reinterpret_cast<void *>(&nTSSG::cLightingManager::OrderSegment)},
    {"nTSSG_cLightingManager_EdgeNormal", 0x2e56b0, 32, 0x55f43167, reinterpret_cast<void *>(&nTSSG::cLightingManager::EdgeNormal)},
    {"nTSSG_cLightingManager_FaceKind", 0x2d79f0, 32, 0xf443eb38, reinterpret_cast<void *>(&nTSSG::cLightingManager::FaceKind)},
    {"nTSSG_cLightingManager_SumOfSix", 0x2daee0, 32, 0x13cf4f84, reinterpret_cast<void *>(&nTSSG::cLightingManager::SumOfSix)},
    {"nTSSG_cLightingManager_AverageOfSix", 0x2dae80, 32, 0x339ba62e, reinterpret_cast<void *>(&nTSSG::cLightingManager::AverageOfSix)},
    {"nTSSG_cLightingManager_AddFlatQuad", 0x2d6500, 32, 0xfde1f929, reinterpret_cast<void *>(&nTSSG::cLightingManager::AddFlatQuad)},
    {"nTSSG_cLightingManager_AddFlatTriangle", 0x2d6230, 32, 0x38ba1dd1, reinterpret_cast<void *>(&nTSSG::cLightingManager::AddFlatTriangle)},
    {"nTSSG_cLightingManager_LightQuad", 0x2dcc40, 32, 0x1761a9db, MemberAddress<&nTSSG::cLightingManager::LightQuad>()},
    {"nTSSG_cLightingManager_LightTriangle", 0x2db070, 32, 0x8f531e3d, MemberAddress<&nTSSG::cLightingManager::LightTriangle>()},
    {"nTSSG_cLightingManager_EvaluateAmbientShaded", 0x2d74b0, 32, 0xc78afab6, MemberAddress<&nTSSG::cLightingManager::EvaluateAmbientShaded>()},
    {"nTSSG_cLightingManager_LightQuadShadowMask", 0x2dd1b0, 32, 0x26f49a37, MemberAddress<&nTSSG::cLightingManager::LightQuadShadowMask>()},
    {"nTSSG_cLightingManager_LightTriangleShadowMask", 0x2db640, 32, 0x3031505a, MemberAddress<&nTSSG::cLightingManager::LightTriangleShadowMask>()},
    {"nTSSG_cLightingManager_LightQuadSunShaded", 0x2ddb80, 32, 0x015a1bdf, MemberAddress<&nTSSG::cLightingManager::LightQuadSunShaded>()},
    {"nTSSG_cLightingManager_LightTriangleSunShaded", 0x2dc0e0, 32, 0x19eee5a3, MemberAddress<&nTSSG::cLightingManager::LightTriangleSunShaded>()},
    {"nTSSG_cLightingManager_AddSkyLight", 0x2d7ad0, 32, 0x4538fa27, MemberAddress<&nTSSG::cLightingManager::AddSkyLight>()},
    {"nTSSG_cLightingManager_SegmentLess", 0x257cf0, 32, 0x7d1eb996, reinterpret_cast<void *>(&nTSSG::cLightingManager::SegmentLess)},
    {"nTSSG_cLightingManager_LightWallShaded", 0x2de610, 32, 0x486b7e97, MemberAddress<&nTSSG::cLightingManager::LightWallShaded>()},
    // Lane 261108h (scenegraph LG3).
    {"nTSSG_cLightingManager_CurrentSet", 0x2d37c0, 32, 0x02c90c1d, MemberAddress<&nTSSG::cLightingManager::CurrentSet>()},
    {"nTSSG_cLightingManager_LargestOfSix", 0x2dedb0, 32, 0xd9226b14, reinterpret_cast<void *>(&nTSSG::cLightingManager::LargestOfSix)},
    {"nTSSG_cLightingManager_LargestOfFour", 0x2def70, 32, 0xe5453b8f, reinterpret_cast<void *>(&nTSSG::cLightingManager::LargestOfFour)},
    {"nTSSG_cLightingManager_SmallestOfSix", 0x2df0a0, 32, 0xd9226b14, reinterpret_cast<void *>(&nTSSG::cLightingManager::SmallestOfSix)},
    {"nTSSG_cLightingManager_RemoveBuiltLights", 0x2dff00, 32, 0x0653081b, MemberAddress<&nTSSG::cLightingManager::RemoveBuiltLights>()},
    {"nTSSG_cLightingManager_RemoveSampleLights", 0x2dffd0, 32, 0x6dcea171, MemberAddress<&nTSSG::cLightingManager::RemoveSampleLights>()},
    {"nTSSG_cLightingManager_EvaluateLerpLights", 0x2dfc80, 32, 0xd85bed24, MemberAddress<&nTSSG::cLightingManager::EvaluateLerpLights>()},
    {"nTSSG_cLightingManager_RefreshPortalObjects", 0x2d2830, 32, 0xe9305301, MemberAddress<&nTSSG::cLightingManager::RefreshPortalObjects>()},
    {"nTSSG_cLightingManager_RelightSceneObjects", 0x2e4b50, 32, 0x73ad7256, MemberAddress<&nTSSG::cLightingManager::RelightSceneObjects>()},
    {"nTSSG_cLightingManager_RebuildSunHeights", 0x2e4300, 32, 0x7b6e8175, MemberAddress<&nTSSG::cLightingManager::RebuildSunHeights>()},
    {"nTSSG_cSkySample_Clear", 0x2e0210, 32, 0x5eebeb4f, MemberAddress(&nTSSG::cSkySample::Clear)},
    {"nTSSG_cLightingManager_SamplePortals", 0x2d8b40, 32, 0x89de5ed8, MemberAddress<&nTSSG::cLightingManager::SamplePortals>()},
    {"nTSSG_cLightingManager_AddPortalRecords", 0x2d88b0, 32, 0x8a86138f, MemberAddress<&nTSSG::cLightingManager::AddPortalRecords>()},
    {"nTSSG_cLightingManager_WallCorners", 0x2d8120, 32, 0xb98d5168, reinterpret_cast<void *>(&nTSSG::cLightingManager::WallCorners)},
    {"nTSSG_cLightingManager_SampleRoomTiles", 0x2d8410, 32, 0x5d530681, MemberAddress<&nTSSG::cLightingManager::SampleRoomTiles>()},
    {"nTSSG_cLightingManager_SampleWallPortals", 0x2d8e00, 32, 0x008eaf88, MemberAddress<&nTSSG::cLightingManager::SampleWallPortals>()},
    {"nTSSG_cLightingManager_CreateConfigLight", 0x2ccec0, 32, 0xbcdd048a, MemberAddress<&nTSSG::cLightingManager::CreateConfigLight>()},
    {"nTSSG_cLightingManager_CreateAmbientLight", 0x2ccf10, 32, 0xf4bd06a9, MemberAddress<&nTSSG::cLightingManager::CreateAmbientLight>()},
    {"nTSSG_cLightingManager_CreateBounceLight", 0x2ce130, 32, 0x910a9ec4, MemberAddress<&nTSSG::cLightingManager::CreateBounceLight>()},
    {"nTSSG_cLightingManager_CreateMinSideLight", 0x2ceee0, 32, 0xd8502c8c, MemberAddress<&nTSSG::cLightingManager::CreateMinSideLight>()},
    {"nTSSG_cLightingManager_CurvedPoolEdges", 0x2d94a0, 32, 0xbb021b1b, reinterpret_cast<void *>(&nTSSG::cLightingManager::CurvedPoolEdges)},
    {"nTSSG_cLightingManager_BlendLotEdges", 0x2da3b0, 32, 0xca60cfd8, MemberAddress<&nTSSG::cLightingManager::BlendLotEdges>()},
    {"nTSSG_cLightingManager_ShadePortals", 0x2d71f0, 32, 0xe828dc80, MemberAddress<&nTSSG::cLightingManager::ShadePortals>()},
    {"nTSSG_cLightingManager_PortalColors", 0x2d6c10, 32, 0x328e48bf, MemberAddress<&nTSSG::cLightingManager::PortalColors>()},
    {"nTSSG_cLightingManager_BuildPortalLights", 0x2e0480, 32, 0xf12b31e6, MemberAddress<&nTSSG::cLightingManager::BuildPortalLights>()},
    {"nTSSG_cLightingManager_ApplyPortalLights", 0x2e1c30, 32, 0x18651b5d, MemberAddress<&nTSSG::cLightingManager::ApplyPortalLights>()},
    {"nTSSG_cLightingManager_BuildSunHeightMapLights", 0x2cfd60, 32, 0x3acdbe06, MemberAddress<&nTSSG::cLightingManager::BuildSunHeightMapLights>()},
    {"nTSSG_cLightingManager_BuildRoomLights", 0x2d0250, 32, 0x72e37c99, MemberAddress<&nTSSG::cLightingManager::BuildRoomLights>()},
    {"nTSSG_cLightingManager_BuildFlatOutdoorLights", 0x2e1560, 32, 0xc0558ea0, MemberAddress<&nTSSG::cLightingManager::BuildFlatOutdoorLights>()},
    {"nTSSG_cPortalLight_Construct", 0x3c37b0, 32, 0x382b8c9c, MemberAddress(&nTSSG::cPortalLight::Construct)},
    {"nTSSG_cPortalLight_PlaceCorners", 0x3c3a70, 32, 0x30e22659, MemberAddress(&nTSSG::cPortalLight::PlaceCorners)},
    {"nTSSG_cPortalLight_FillFromExtension", 0x3c3870, 32, 0xcf06c661, MemberAddress(&nTSSG::cPortalLight::FillFromExtension)},
    {"nTSSG_cPortalRecord_Construct", 0x2cada0, 32, 0x9b93cf1d, MemberAddress(&nTSSG::cPortalRecord::Construct)},
    {"nTSSG_cLightingManager_BuildRoomPortals", 0x2d50f0, 32, 0x27e12965, MemberAddress<&nTSSG::cLightingManager::BuildRoomPortals>()},
    {"nTSSG_cLightingManager_AddRoomPortal", 0x2d5430, 32, 0xa3c465a8, MemberAddress<&nTSSG::cLightingManager::AddRoomPortal>()},
    {"nTSSG_SkySampleKey", 0x3a97d0, 17, 0x7f4ffb3e, reinterpret_cast<void *>(&nTSSG::SkySampleKey)},
    {"nTSSG_cLightingManager_BuildSunShadowTexture", 0x2d2a70, 32, 0xa4a17ed4, MemberAddress<&nTSSG::cLightingManager::BuildSunShadowTexture>()},
    {"nTSSG_cLightingManager_RebuildStep", 0x2d3a50, 32, 0xdbbfc0eb, MemberAddress<&nTSSG::cLightingManager::RebuildStep>()},
    {"nTSSG_cLightingManager_RebuildAll", 0x2d4010, 32, 0x357db638, MemberAddress<&nTSSG::cLightingManager::RebuildAll>()},
    {"nTSSG_cLightingManager_ApplyLightSet", 0x2d0730, 32, 0x9a708510, MemberAddress<&nTSSG::cLightingManager::ApplyLightSet>()},
    {"nTSSG_cLightingManager_ReadRoomSettings", 0x2e3710, 32, 0xc62f4454, MemberAddress<&nTSSG::cLightingManager::ReadRoomSettings>()},
    {"nTSSG_cLightingManager_SelectTimeOfDayLightSet", 0x2e4480, 32, 0x9a3e75f0, MemberAddress<&nTSSG::cLightingManager::SelectTimeOfDayLightSet>()},
    {"nTSSG_cLightingManager_SelectHoodLightSet", 0x2e10a0, 32, 0x2a5ecd33, MemberAddress<&nTSSG::cLightingManager::SelectHoodLightSet>()},
    {"nTSSG_cLightingManager_SetSkyMode", 0x2e29f0, 32, 0x0faf0259, MemberAddress<&nTSSG::cLightingManager::SetSkyMode>()},
    {"SetSkyboxCubeTexture", 0x2dfe10, 32, 0x10298795, reinterpret_cast<void *>(&nTSSG::cLightingManager::SetSkyboxCubeTexture)},
    {"nTSSG_cLightingManager_ReadLightingResources", 0x2d0ae0, 32, 0x55e0a6e3, MemberAddress<&nTSSG::cLightingManager::ReadLightingResources>()},
    // Construction and destruction (lane 261110t, LG3f).
    {"nTSSG_cLightingManager_ctor", 0x2ca6f0, 32, 0xa4bf1187, reinterpret_cast<void *>(&PlacementNew<nTSSG::cLightingManager>)},
    {"nTSSG_cLightingManager_dtor", 0x2cb800, 32, 0x82bd9aa5, reinterpret_cast<void *>(&Destroy<nTSSG::cLightingManager>)},
    {"nTSSG_cLightingManager_Create", 0x2d83a0, 32, 0xc9d88bf3, reinterpret_cast<void *>(&nTSSG::cLightingManager::Create)},
    {"cLightSettingsBlock_ctor", 0xb3d240, 32, 0x274e7130, reinterpret_cast<void *>(&PlacementNew<nTSSG::cLightSettingsBlock>)},
    {"cLightSettingsBlock_dtor", 0x2cbbb0, 32, 0x37ac5435, reinterpret_cast<void *>(&Destroy<nTSSG::cLightSettingsBlock>)},
    {"nTSSG_cSunHeightMap_dtor", 0x2cb6c0, 32, 0x1caed722, reinterpret_cast<void *>(&Destroy<nTSSG::cSunHeightMap>)},
    {"LightingState_ctor", 0xb3cfb0, 32, 0x5801fa05, MemberAddress(&LightingState::Construct)},
    {"LightingValues_Light_ctor", 0xb3cdb0, 32, 0xdc60db05, reinterpret_cast<void *>(&PlacementNew<LightingValues::Light>)},
    {"LightingValues_Diffusion_ctor", 0xb3cdf0, 32, 0x41d3813c, reinterpret_cast<void *>(&PlacementNew<LightingValues::Diffusion>)},
    {"LightingValues_Modifier_ctor", 0xb3ce50, 30, 0x258fbef5, reinterpret_cast<void *>(&PlacementNew<LightingValues::Modifier>)},
    {"FUN_a0b3ce70", 0xb3ce70, 32, 0x4ae42da3, const_cast<uint8_t *>(&AN_cTSLightingParserState_Constructor)},
    // The objects' lights (lane 261110w, LG3h).
    {"nTSSG_StringsEqual", 0x2e59d0, 32, 0x142a2935, reinterpret_cast<void *>(&nTSSG::StringsEqual)},
    {"nTSSG_cExtensionSearch_ctor", 0x2ca590, 32, 0xde42b2ba, MemberAddress(&nTSSG::cExtensionSearch::Construct)},
    // The light set's nodes and ambient map (lane 261111n).
    {"nTSSG_BuildLightSetNodes", 0xb3f770, 32, 0x5368b25c, nTSSG::BuildLightSetNodes},
    {"nTSSG_AppendLightSetNodes", 0xb3f7f0, 32, 0xb327a083, nTSSG::AppendLightSetNodes},
    {"nTSSG_LoadAmbientMapImage", 0xb409f0, 32, 0x61d2e960, nTSSG::LoadAmbientMapImage},
};
REGISTER_HOOKS(kHooks);

} // namespace
