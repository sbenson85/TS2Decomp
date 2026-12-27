#include "hook/hooks.h"
#include "rz/ServiceGetters.h"
#include "sg/cSC4Importer.h"
#include "sg/cTSConfigMaterialSettings.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemHelpers.h"
#include "world/WorldHeights.h"

namespace {

using nTSSG::cTSSGSystem;
using Behavior = nGZEvent::cAbstractBehaviorTypeMT<nTSSG::cITSSGSystem, nTSSG::cTSSGSystemBehaviorTraits>;

// The virtual slots of the three faces (0xdae264, 0xdae3f8, 0xdae40c) are in effect through their callers: the only
// code that builds a cTSSGSystem is ours (Construct, the TSSG director's only call), so every object carries our
// tables. Their status rows are `in_effect: "callers"`, trapped on Hooks.nTSSG_cTSSGSystem_Construct.
const HookSpec kHooks[] = {
    // Lane KE: the constructor (its only caller, the TSSG director's OnStart, is ours and builds through the adapter) and
    // the destructor (its only caller, slot 88, is ours).
    {"nTSSG_cTSSGSystem_Construct", 0x246110, 32, 0xe69db470, reinterpret_cast<void *>(&nTSSG::cTSSGSystemAdapters::Construct)},
    {"nTSSG_cTSSGSystem_Destruct", 0x246f00, 32, 0x59ccc038, reinterpret_cast<void *>(&nTSSG::cTSSGSystemAdapters::Destruct)},
    {"nTSSG_cTSSGSystem_EventRegistry", 0x253de0, 32, 0x092f0acb, reinterpret_cast<void *>(&nTSSG::cTSSGSystemBehaviorTraits::RegistryFor)},
    {"FUN_a0248790", 0x248790, 32, 0x76ef9af3, reinterpret_cast<void *>(&Behavior::GetEventManager)},
    {"nTSSG_cTSSGSystem_CreateManagers", 0x24d260, 32, 0x487f9254, MemberAddress<&cTSSGSystem::CreateManagers>()},
    {"FUN_a0248c80", 0x248c80, 32, 0xb684173a, MemberAddress<&cTSSGSystem::CreateOverlay>()},
    {"FUN_a0248720", 0x248720, 32, 0x82f58fa3, MemberAddress<&cTSSGSystem::ReadLotTunables>()},
    {"FUN_a0254dc0", 0x254dc0, 32, 0xb85c9994, MemberAddress<&cTSSGSystem::SetLevelRange>()},
    {"FUN_a02556a0", 0x2556a0, 32, 0xda9a0e00, MemberAddress<&cTSSGSystem::ReloadMaterials>()},
    {"FUN_a024b160", 0x24b160, 32, 0x073b70a6, MemberAddress<&cTSSGSystem::RefreshMaterials>()},
    {"FUN_a0247fd0", 0x247fd0, 32, 0xc9b085e0, MemberAddress<&cTSSGSystem::TouchEntry>()},
    {"FUN_a0248f90", 0x248f90, 32, 0x1b8de1bf, MemberAddress<&cTSSGSystem::AddProceduralAnimations>()},
    {"FUN_a024a280", 0x24a280, 32, 0x3ccc9510, MemberAddress<&cTSSGSystem::AddProceduralAnimation>()},
    {"FUN_a024f4e0", 0x24f4e0, 32, 0xdf12b50f, MemberAddress<&cTSSGSystem::ReleaseManagers>()},
    {"FUN_a0255150", 0x255150, 27, 0xf31d5ad1, reinterpret_cast<void *>(&cTSSGSystem::UnregisterExpressionFunction)},
    {"FUN_a0255170", 0x255170, 32, 0xd9171f90, reinterpret_cast<void *>(&cTSSGSystem::UnregisterCommands)},
    {"nTSSG_cTSSGSystem_ReadShaderOptions", 0x24ebd0, 32, 0x2a135ef3, MemberAddress<&cTSSGSystem::ReadShaderOptions>()},
    {"nTSSG_cTSSGSystem_SetUpLights", 0x24c980, 32, 0x315dbc82, MemberAddress<&cTSSGSystem::SetUpLights>()},
    {"nTSSG_cTSSGSystem_SetInsideObjectOnlyOnSelectedSimLevel", 0x254490, 32, 0x3fbd478e, reinterpret_cast<void *>(&cTSSGSystem::SetInsideObjectOnlyOnSelectedSimLevel)},
    {"nTSSG_cTSSGSystem_ReparseChangedFiles", 0x24ab50, 32, 0x4c4620ba, MemberAddress<&cTSSGSystem::ReparseChangedFiles>()},
    {"nTSSG_cTSSGSystem_RunSceneFiles", 0x24bdd0, 15, 0x8e4cd7ea, MemberAddress<&cTSSGSystem::RunSceneFiles>()},
    {"nTSSG_cTSSGSystem_ResetScenePartition", 0x248cd0, 32, 0x6456c966, MemberAddress<&cTSSGSystem::ResetScenePartition>()},
    {"nTSSG_cTSSGSystem_RefreshWorldSize", 0x254eb0, 32, 0xe5c1cf43, MemberAddress<&cTSSGSystem::RefreshWorldSize>()},
    {"nTSSG_AcquireAnimSystemRef", 0x20dc47, 32, 0x669dccfe, reinterpret_cast<void *>(&nTSSG::AcquireAnimSystemRef)},
    {"nTSSG_GetCachedAnimSystem", 0x20dd94, 32, 0x5d86c68d, reinterpret_cast<void *>(&nTSSG::GetCachedAnimSystem)},
    {"nTSSG_RemoveEffectsExtension", 0xb3c2b0, 32, 0xa5d4f69e, reinterpret_cast<void *>(&nTSSG::RemoveEffectsExtension)},
    // TS2-Extender hooks 0x24a1e0 (its cheat hook); not a compatibility target while we reimplement (CLAUDE.md).
    {"nTSSG_ExecuteCheatCommand", 0x24a1e0, 32, 0x56b61107, reinterpret_cast<void *>(&nTSSG::ExecuteCheatCommand)},
    {"nTSSG_SendStandardMessage", 0x254bd0, 32, 0x3252e938, reinterpret_cast<void *>(&nTSSG::SendStandardMessage)},
    {"nTSSG_RefreshNhoodShaders", 0x24b870, 32, 0xcc655b01, reinterpret_cast<void *>(&nTSSG::RefreshNhoodShaders)},
    {"nTSSG_BuildClockAnimation", 0x3a27f0, 32, 0xdd2ddf08, reinterpret_cast<void *>(&nTSSG::BuildClockAnimation)},
    {"nTSSG_BuildPlatformAnimation", 0x3a25e0, 32, 0x279f5f99, reinterpret_cast<void *>(&nTSSG::BuildPlatformAnimation)},
    // Lane 261213o: PostLoadLot (PreloadConfigAssets), SC4 importer, service/parser/world helpers.
    {"GetCachedMaterialManager", 0x20de7c, 27, 0xe8f3ad0b, reinterpret_cast<void *>(&GetCachedMaterialManager)},
    {"GetSoundRendererService", 0x20db8e, 32, 0xdf746823, reinterpret_cast<void *>(&GetSoundRendererService)},
    {"GetCachedSoundProbe", 0x9c5b7e, 32, 0xaea5f928, reinterpret_cast<void *>(&GetCachedSoundProbe)},
    {"GetCachedCameraControllerManager", 0xb38ef0, 27, 0x8ac92913, reinterpret_cast<void *>(&GetCachedCameraControllerManager)},
    {"GetCachedCheatSystem", 0xb38f10, 32, 0x8d58c25d, reinterpret_cast<void *>(&GetCachedCheatSystem)},
    {"cTSConfigMaterialSettings_Shutdown", 0xb3a740, 32, 0x2949c783, MemberAddress<&cTSConfigMaterialSettings::Shutdown>()},
    {"cPackedResourceParserSource_Construct", 0xb3a7c0, 32, 0x7a424c04, reinterpret_cast<void *>(&nTSCommon::cPackedResourceParserSourceAdapters::Construct)},
    {"nTSSG_RegisterMaterialSettingsProperties", 0xb3bbd0, 32, 0xff039456, reinterpret_cast<void *>(&nTSSG::RegisterMaterialSettingsProperties)},
    {"nTSSG_RegisterCheatIfTestingEnabled", 0xb39640, 32, 0x4d6a2765, reinterpret_cast<void *>(&nTSSG::RegisterCheatIfTestingEnabled)},
    {"nTSSG_cTSSGSystem_PreloadConfigAssets", 0x252490, 32, 0x3dcd8421, MemberAddress<&cTSSGSystem::PreloadConfigAssets>()},
    {"nTSSG_RegisterEffectsExpressionFunctions", 0x253ec0, 32, 0xea1774a0, reinterpret_cast<void *>(&nTSSG::RegisterEffectsExpressionFunctions)},
    {"nTSSG_RegisterMaterialParserExtensions", 0x253f80, 32, 0xab2dd9c6, reinterpret_cast<void *>(&nTSSG::RegisterMaterialParserExtensions)},
    {"nTSSG_RegisterUserLightCommand", 0x3a5de0, 32, 0x82f81b1f, reinterpret_cast<void *>(&nTSSG::RegisterUserLightCommand)},
    {"nTSSG_UnregisterUserLightCommand", 0x3a65a0, 27, 0x541ee556, reinterpret_cast<void *>(&nTSSG::UnregisterUserLightCommand)},
    {"nTSSG_RegisterTSSGCheats", 0x3a18b0, 32, 0x1bb45c8b, reinterpret_cast<void *>(&nTSSG::RegisterTSSGCheats)},
    {"nTSSG_DumpAnimTrackRecordsToString", 0x274a50, 32, 0x30d2b97f, reinterpret_cast<void *>(&nTSSG::DumpAnimTrackRecordsToString)},
    {"WorldUtils_IsPointOutside", 0x7e2180, 32, 0x7e2faf04, reinterpret_cast<void *>(&worldheights::IsPointOutside)},
    {"nTSSG_cSC4Importer_Construct", 0x3a6a30, 32, 0x7399e6e1, reinterpret_cast<void *>(&nTSSG::cSC4ImporterAdapters::Construct)},
    {"nTSSG_cSC4Importer_Destruct", 0x3a6b10, 32, 0x192d1f85, reinterpret_cast<void *>(&nTSSG::cSC4ImporterAdapters::Destruct)},
    {"nTSSG_cSC4Importer_Close", 0x3a7500, 32, 0xd5102e20, MemberAddress<&nTSSG::cSC4Importer::Close>()},
    {"nTSSG_cSC4Importer_ReadSubfileCount", 0x3a7ac0, 32, 0x4f1be7d7, MemberAddress<&nTSSG::cSC4Importer::ReadSubfileCount>()},
    {"nTSSG_cSC4Importer_ResetTerrainSize", 0x3a8610, 32, 0x8b5d76db, MemberAddress<&nTSSG::cSC4Importer::ResetTerrainSize>()},
    {"nTSSG_cSC4Importer_IsCurrent", 0x3a8660, 32, 0xa251495a, MemberAddress<&nTSSG::cSC4Importer::IsCurrent>()},
    {"nTSSG_cSC4Importer_Open", 0x3a8690, 32, 0xa61e09e6, MemberAddress<&nTSSG::cSC4Importer::Open>()},
    {"nTSSG_cSC4Importer_AcquireNeighborhoodRefs", 0x3a8720, 32, 0x76b4fc39, MemberAddress<&nTSSG::cSC4Importer::AcquireNeighborhoodRefs>()},
    {"nTSSG_cSC4Importer_LoadFlora", 0x3a87f0, 32, 0x72b86bb1, MemberAddress<&nTSSG::cSC4Importer::LoadFlora>()},
    {"nTSSG_cSC4Importer_ReadFloraRecord", 0x3a8950, 32, 0x3145d2a1, MemberAddress<&nTSSG::cSC4Importer::ReadFloraRecord>()},
    {"nTSSG_cSC4Importer_ReadHeader", 0x3a8a00, 32, 0xf7ff9317, reinterpret_cast<void *>(&nTSSG::cSC4Importer::ReadHeader)},
    {"nTSSG_cSC4Importer_LoadTerrain", 0x3a92c0, 32, 0xb9f34140, MemberAddress<&nTSSG::cSC4Importer::LoadTerrain>()},
    {"nTSSG_cSC4Importer_SkipRecordHeader", 0x3a9530, 32, 0x8b2ca61c, MemberAddress<&nTSSG::cSC4Importer::SkipRecordHeader>()},
    {"nTSSG_cSC4Importer_ConvertPosition", 0x3a96a0, 32, 0x936230b9, MemberAddress<&nTSSG::cSC4Importer::ConvertPosition>()},
    {"nTSSG_cSC4Importer_InitRoadPieces", 0x3a7c00, 32, 0x110d3b87, MemberAddress<&nTSSG::cSC4Importer::InitRoadPieces>()},
    {"nTSSG_cSC4Importer_LoadTerrainHeights", 0x3a9310, 32, 0xfb2211d3, MemberAddress<&nTSSG::cSC4Importer::LoadTerrainHeights>()},
    {"nTSSG_cSC4Importer_SkipRecordEntry", 0x3a95e0, 32, 0x2470dc3a, MemberAddress<&nTSSG::cSC4Importer::SkipRecordEntry>()},
    {"nTSSG_cSC4Importer_ScaleHeight", 0x3a75a0, 13, 0xbeaf815b, MemberAddress<&nTSSG::cSC4Importer::ScaleHeight>()},
    {"nTSSG_cSC4Importer_ToTerrainVertex", 0x3a75b0, 29, 0xd444aa83, MemberAddress<&nTSSG::cSC4Importer::ToTerrainVertex>()},
    {"nTSSG_cSC4Importer_ReadNetworkTile", 0x3a8a70, 32, 0xb952b547, MemberAddress<&nTSSG::cSC4Importer::ReadNetworkTile>()},
    {"nTSSG_cSC4Importer_ReadModelNetworkTile", 0x3a8f90, 32, 0x1e515760, MemberAddress<&nTSSG::cSC4Importer::ReadModelNetworkTile>()},
    {"nTSSG_cSC4Importer_ReadPrebuiltNetworkTile", 0x3a94c0, 32, 0xdeba5eb1, MemberAddress<&nTSSG::cSC4Importer::ReadPrebuiltNetworkTile>()},
    {"nTSSG_cSC4Importer_LoadNetworkTiles", 0x3a90b0, 32, 0x84e5bd29, MemberAddress<&nTSSG::cSC4Importer::LoadNetworkTiles>()},
    {"nTSSG_cSC4Importer_ReadModelNetworkTiles", 0x3a7040, 32, 0xbed84075, MemberAddress<&nTSSG::cSC4Importer::ReadModelNetworkTiles>()},
    {"nTSSG_cSC4Importer_ReadPrebuiltNetworkTiles", 0x3a7360, 32, 0x77d5cb11, MemberAddress<&nTSSG::cSC4Importer::ReadPrebuiltNetworkTiles>()},
    {"nTSSG_cSC4Importer_LoadModelNetworkTiles", 0x3a87c0, 32, 0x90a710b5, MemberAddress<&nTSSG::cSC4Importer::LoadModelNetworkTiles>()},
    {"nTSSG_cSC4Importer_PlaceRoads", 0x3a7220, 32, 0x975359d2, MemberAddress<&nTSSG::cSC4Importer::PlaceRoads>()},
    {"nTSSG_cSC4Importer_PlaceModelRoads", 0x3a71e0, 32, 0x975359d2, MemberAddress<&nTSSG::cSC4Importer::PlaceModelRoads>()},
    {"nTSSG_cSC4Importer_PlaceRoadPieces", 0x3a7950, 32, 0x34d0c2bd, MemberAddress<&nTSSG::cSC4Importer::PlaceRoadPieces>()},
    {"nTSSG_cSC4Importer_PlaceRoadPiece", 0x3a8430, 32, 0x395ce0ab, MemberAddress<&nTSSG::cSC4Importer::PlaceRoadPiece>()},
    {"nTSSG_cSC4Importer_PlaceRoadProp", 0x3a7260, 32, 0xc2330d0d, MemberAddress<&nTSSG::cSC4Importer::PlaceRoadProp>()},
    {"nTSSG_cSC4Importer_PlaceModelRoad", 0x3a75d0, 32, 0x8fbb726a, MemberAddress<&nTSSG::cSC4Importer::PlaceModelRoad>()},
    {"nTSSG_cSC4Importer_PlaceFlora", 0x3a6bf0, 32, 0x577ce846, MemberAddress<&nTSSG::cSC4Importer::PlaceFlora>()},
    {"nTSSG_cSC4Importer_DecodeConnections", 0x3a7540, 32, 0xd0e961a3, reinterpret_cast<void *>(&nTSSG::cSC4Importer::DecodeConnections)},
    {"nTSSG_SC4NetworkTile_Construct", 0x3a69a0, 32, 0xc4cddc73, reinterpret_cast<void *>(&nTSSG::cSC4ImporterAdapters::ConstructTile)},
    {"nTSSG_SC4NetworkTile_Copy", 0x3a67f0, 32, 0x9134cf2f, reinterpret_cast<void *>(&nTSSG::cSC4ImporterAdapters::CopyTile)},
    {"nTSSG_SC4NetworkTile_Destruct", 0x3a6b00, 11, 0x3b46cbbf, reinterpret_cast<void *>(&nTSSG::cSC4ImporterAdapters::DestructTile)},
    {"cPackedResourceParserSource_Destructor", 0xb3a800, 20, 0x1c308c7a, reinterpret_cast<void *>(&nTSCommon::cPackedResourceParserSourceAdapters::Destructor)},
    {"cPackedResourceParserSource_DeletingDestructor", 0xb3a820, 32, 0xac7ce78a, reinterpret_cast<void *>(&nTSCommon::cPackedResourceParserSourceAdapters::DeletingDestructor)},
    {"cPackedResourceParserSource_AcceptsPath", 0xb3ab60, 31, 0x95d333c0, reinterpret_cast<void *>(&nTSCommon::cPackedResourceParserSourceAdapters::AcceptsPath)},
    {"cPackedResourceParserSource_Exists", 0xb3a840, 32, 0xb632af64, reinterpret_cast<void *>(&nTSCommon::cPackedResourceParserSourceAdapters::Exists)},
    {"cPackedResourceParserSource_ReadFile", 0xb3aa20, 32, 0xad30a63d, reinterpret_cast<void *>(&nTSCommon::cPackedResourceParserSourceAdapters::ReadFile)},
    {"cPackedResourceParserSource_ResolvePath", 0xb3ab80, 32, 0xcdf9c6da, reinterpret_cast<void *>(&nTSCommon::cPackedResourceParserSourceAdapters::ResolvePath)},
    {"cPackedResourceParserSource_MakeKey", 0xb3a8c0, 32, 0x6befb821, reinterpret_cast<void *>(&nTSCommon::cPackedResourceParserSourceAdapters::MakeKey)},
    {"nTSSG_cTSSGSystem_LightLinkCallback", 0x255780, 32, 0xb2d9ab81, reinterpret_cast<void *>(&cTSSGSystem::LightLinkCallback)},
    {"cUserLightCommand_vf4", 0x3a5460, 32, 0x731e5ea1, MemberAddress(&nTSSG::cUserLightCommand::Execute)},
    {"cEdithShapeColorCommand_vf4", 0x24a140, 32, 0x8e1f28f2, MemberAddress(&nTSSG::cEdithShapeColorCommand::Execute)},
};
REGISTER_HOOKS(kHooks);

} // namespace
