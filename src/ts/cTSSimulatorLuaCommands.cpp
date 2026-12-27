#include "ts/cTSSimulatorLuaCommands.h"

#include "gz/cIGZLua5Thread.h"
#include "ts/SimulatorLuaBusiness.h"
#include "ts/SimulatorLuaCommands.h"
#include "ts/SimulatorLuaData.h"
#include "ts/SimulatorLuaDataAccess.h"
#include "ts/SimulatorLuaHelpers.h" // CreateObject
#include "ts/SimulatorLuaInventory.h"
#include "ts/SimulatorLuaNeighborhood.h"
#include "ts/SimulatorLuaObjectManager.h"
#include "ts/SimulatorLuaPeople.h"
#include "ts/SimulatorLuaUI.h"
#include "ts/SimulatorLuaUtilities.h"
#include "ts/SimulatorLuaWorld.h"
#include "ts/cTSLuaBinding.h"

using nTSLua::ClassMember;
using nTSLua::LibraryFunction;
using nTSLua::ObjectMethod;
using nTSLua::RegisterLuaClass;
using nTSLua::RegisterLibrary;

namespace nTSSimulatorLua {

namespace {

// print and the debug output functions do nothing in the shipped game (the folded 0x6c6b0).
int __cdecl DoNothing(lua_State *) { return 0; }

template <uint32_t N> void RegisterAll(cIGZLua5Thread *thread, const LibraryFunction (&functions)[N])
{
    for (const LibraryFunction &entry : functions) thread->Register(entry.function, entry.name);
}

void RegisterPeopleClasses(lua_State *state)
{
    static const ClassMember kCachedFamily[] = {
        {"getId", &cTSLuaFamily::GetId},
        {"getLotId", &cTSLuaFamily::GetLotId},
        {"getCurrentLotId", &cTSLuaFamily::GetCurrentLotId},
        {"getVacationLotId", &cTSLuaFamily::GetVacationLotId},
        {"setVacationLotId", &cTSLuaFamily::SetVacationLotId},
        {"getName", &cTSLuaFamily::GetName},
        {"getMembers", &cTSLuaFamily::GetMembers},
        {"getNumMembers", &cTSLuaFamily::CountMembers},
        {"getFunds", &cTSLuaFamily::GetFunds},
        {"getLastSavedFunds", &cTSLuaFamily::GetLastSavedFunds},
        {"isNeighborInFamily", &cTSLuaFamily::IsNeighborInFamily},
        {"addMemberClothing", &cTSLuaFamily::AddMemberClothing},
        {"IsAFamilyInThisLot", &cTSLuaFamily::FindFamilyInLot},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaFamily>, cTSLuaFamily::kClassName, kCachedFamily);
    static const ClassMember kCachedPerson[] = {
        {"getPersonData", &cTSLuaPerson::GetPersonData},
        {"setPersonData", &cTSLuaPerson::SetPersonData},
        {"getMotive", &cTSLuaPerson::GetMotive},
        {"setMotive", &cTSLuaPerson::SetMotive},
        {"getGUID", &cTSLuaPerson::GetGuid},
        {"getNumQueuedInteractions", &cTSLuaPerson::CountQueuedInteractions},
        {"getQueuedInteractionId", &cTSLuaPerson::GetQueuedInteractionId},
        {"getQueuedInteractionObjectId", &cTSLuaPerson::GetQueuedInteractionObjectId},
        {"cancelQueuedInteraction", &cTSLuaPerson::CancelQueuedInteraction},
        {"getNumSubQueuedInteractions", &cTSLuaPerson::CountSubQueuedInteractions},
        {"getQueuedSubInteractionId", &cTSLuaPerson::GetQueuedSubInteractionId},
        {"getQueuedSubInteractionObjectId", &cTSLuaPerson::GetQueuedSubInteractionObjectId},
        {"unlockVacationCollectible", &cTSLuaPerson::UnlockVacationCollectible},
        {"getFriendsRequiredForPromtion", &cTSLuaPerson::GetFriendsRequiredForPromotion},
        {"isAccessibleRoom", &cTSLuaPerson::IsAccessibleRoom},
        {"isQueuedObjAdvertisingForX", &cTSLuaPerson::IsQueuedObjectAdvertising},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaPerson>, cTSLuaPerson::kClassName, kCachedPerson);
    static const ClassMember kCachedNeighbor[] = {
        {"getPersonData", &cTSLuaNeighbor::GetPersonData},
        {"setPersonData", &cTSLuaNeighbor::SetPersonData},
        {"getGUID", &cTSLuaNeighbor::GetGuid},
        {"getOutfitProperty", &cTSLuaNeighbor::GetOutfitProperty},
        {"getName", &cTSLuaNeighbor::GetName},
        {"setName", &cTSLuaNeighbor::SetName},
        {"getSurname", &cTSLuaNeighbor::GetSurname},
        {"setSurname", &cTSLuaNeighbor::SetSurname},
        {"getFullName", &cTSLuaNeighbor::GetFullName},
        {"getBio", &cTSLuaNeighbor::GetBio},
        {"setBio", &cTSLuaNeighbor::SetBio},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaNeighbor>, cTSLuaNeighbor::kClassName, kCachedNeighbor);
}

void RegisterNeighborhoodClasses(lua_State *state)
{
    static const ClassMember kObjectDefinition[] = {
        {"getField", &cTSLuaObjectDefinition::GetField},
        {"get32BitField", &cTSLuaObjectDefinition::GetField},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaObjectDefinition>, cTSLuaObjectDefinition::kClassName, kObjectDefinition);
    static const ClassMember kLightingManager[] = {
        {"setPlacementRoomLightPercent", &cTSLuaLightingManager::SetPlacementRoomLightPercent},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaLightingManager>, cTSLuaLightingManager::kClassName, kLightingManager);
    static const ClassMember kNeighborhoodManager[] = {
        {"getNumNeighborhoodsOfType", &cTSLuaNeighborhoodManager::CountNeighborhoodsOfType},
        {"getCurrentNeighborhoodType", &cTSLuaNeighborhoodManager::GetCurrentNeighborhoodType},
        {"getNeighborhoodType", &cTSLuaNeighborhoodManager::GetNeighborhoodType},
        {"getNeighborhoodIds", &cTSLuaNeighborhoodManager::GetNeighborhoodIds},
        {"isValidNeighborhood", &cTSLuaNeighborhoodManager::IsValidNeighborhood},
        {"getLotIdsByNeighborhood", &cTSLuaNeighborhoodManager::GetLotIdsByNeighborhood},
        {"getLotIdsInAllNeighborhoods", &cTSLuaNeighborhoodManager::GetLotIdsInAllNeighborhoods},
        {"getNeighborhoodIdFromLotId", &cTSLuaNeighborhoodManager::GetNeighborhoodIdFromLotId},
        {"getSeasonOfQuadrant", &cTSLuaNeighborhoodManager::GetSeasonOfQuadrant},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaNeighborhoodManager>, cTSLuaNeighborhoodManager::kClassName, kNeighborhoodManager);
    static const ClassMember kNeighborhood[] = {
        {"getLotType", &cTSLuaNeighborhood::GetLotType},
        {"getLotOwner", &cTSLuaNeighborhood::GetLotOwner},
        {"setLotOwner", &cTSLuaNeighborhood::SetLotOwner},
        {"getLotValue", &cTSLuaNeighborhood::GetLotValue},
        {"getLotName", &cTSLuaNeighborhood::GetLotName},
        {"isValidLot", &cTSLuaNeighborhood::IsValidLot},
        {"getLotIds", &cTSLuaNeighborhood::GetLotIds},
        {"getLotIdsInAllNeighborhoods", &cTSLuaNeighborhood::GetLotIdsInAllNeighborhoods},
        {"getNeighborhoodIdFromLotId", &cTSLuaNeighborhood::GetNeighborhoodIdFromLotId},
        {"isHobbyFlagSet", &cTSLuaNeighborhood::IsHobbyFlagSet},
        {"getApartmentLinkedFamilies", &cTSLuaNeighborhood::GetApartmentLinkedFamilies},
        {"getApartmentLinkedLots", &cTSLuaNeighborhood::GetApartmentLinkedLots},
        {"getApartmentLinkedControlRooms", &cTSLuaNeighborhood::GetApartmentLinkedControlRooms},
        {"setAptControlRoom", &cTSLuaNeighborhood::SetApartmentControlRoom},
        {"getAptBaseLot", &cTSLuaNeighborhood::GetApartmentBaseLot},
        {"setAptMaxRent", &cTSLuaNeighborhood::SetApartmentMaxRent},
        {"setAptMinRent", &cTSLuaNeighborhood::SetApartmentMinRent},
        {"setMaxApartments", &cTSLuaNeighborhood::SetMaxApartments},
        {"getWitchLotType", &cTSLuaNeighborhood::GetWitchLotType},
        {"getRoommateId", &cTSLuaNeighborhood::GetRoommateId},
        {"setRoommateId", &cTSLuaNeighborhood::SetRoommateId},
        {"updateLotClass", &cTSLuaNeighborhood::UpdateLotClass},
        {"isApartmentResident", &cTSLuaNeighborhood::IsApartmentResident},
        {"isApartmentDoor", &cTSLuaNeighborhood::IsApartmentDoor},
        {"isRoommate", &cTSLuaNeighborhood::IsRoommate},
        {"isNeighborsApartment", &cTSLuaNeighborhood::IsNeighborsApartment},
        {"getNIDsApartment", &cTSLuaNeighborhood::GetNeighborsApartment},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaNeighborhood>, cTSLuaNeighborhood::kClassName, kNeighborhood);
}

void RegisterDataClasses(lua_State *state)
{
    static const ClassMember kWeatherInfo[] = {
        {"getSeason", &cTSLuaWeatherInfo::GetSeason},
        {"setSeason", &cTSLuaWeatherInfo::SetSeason},
        {"getSeasonQuadrant", &cTSLuaWeatherInfo::GetSeasonQuadrant},
        {"setSeasonQuadrant", &cTSLuaWeatherInfo::SetSeasonQuadrant},
        {"getSeasonDaysStandard", &cTSLuaWeatherInfo::GetSeasonDaysStandard},
        {"setSeasonDaysStandard", &cTSLuaWeatherInfo::SetSeasonDaysStandard},
        {"getSeasonDaysAdditional", &cTSLuaWeatherInfo::GetSeasonDaysAdditional},
        {"setSeasonDaysAdditional", &cTSLuaWeatherInfo::SetSeasonDaysAdditional},
        {"getPrecipitationType", &cTSLuaWeatherInfo::GetPrecipitationType},
        {"setPrecipitationType", &cTSLuaWeatherInfo::SetPrecipitationType},
        {"getPrecipitationIntensity", &cTSLuaWeatherInfo::GetPrecipitationIntensity},
        {"setPrecipitationIntensity", &cTSLuaWeatherInfo::SetPrecipitationIntensity},
        {"getAccumulationLevel", &cTSLuaWeatherInfo::GetAccumulationLevel},
        {"setAccumulationLevel", &cTSLuaWeatherInfo::SetAccumulationLevel},
        {"getAccumulationType", &cTSLuaWeatherInfo::GetAccumulationType},
        {"setAccumulationType", &cTSLuaWeatherInfo::SetAccumulationType},
        {"getTemperature", &cTSLuaWeatherInfo::GetTemperature},
        {"setTemperature", &cTSLuaWeatherInfo::SetTemperature},
        {"getSkyClarity", &cTSLuaWeatherInfo::GetSkyClarity},
        {"setSkyClarity", &cTSLuaWeatherInfo::SetSkyClarity},
        {"getPondFrozenState", &cTSLuaWeatherInfo::GetPondFrozenState},
        {"setPondFrozenState", &cTSLuaWeatherInfo::SetPondFrozenState},
        {"isCameraIndoors", &cTSLuaWeatherInfo::IsCameraIndoors},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaWeatherInfo>, cTSLuaWeatherInfo::kClassName, kWeatherInfo);
    static const ClassMember kObjectDataTable[] = {
        {"newTable", &cTSLuaDataTables::NewTable},
        {"removeTable", &cTSLuaDataTables::RemoveTable},
        {"clearTable", &cTSLuaDataTables::ClearTable},
        {"hasTable", &cTSLuaDataTables::HasTable},
        {"removeAll", &cTSLuaDataTables::RemoveAll},
        {"getTableIds", &cTSLuaDataTables::GetTableIds},
        {"getTableKeys", &cTSLuaDataTables::GetTableKeys},
        {"getTableValues", &cTSLuaDataTables::GetTableValues},
        {"getTableCopy", &cTSLuaDataTables::GetTableCopy},
        {"setTableFromCopy", &cTSLuaDataTables::SetTableFromCopy},
        {"getTableValue", &cTSLuaDataTables::GetTableValue},
        {"setTableValue", &cTSLuaDataTables::SetTableValue},
        {"setTableValueAsInt", &cTSLuaDataTables::SetTableValueAsInt},
        {"removeTableValue", &cTSLuaDataTables::RemoveTableValue},
        {"hasTableValue", &cTSLuaDataTables::HasTableValue},
        {"getTableName", &cTSLuaDataTables::GetTableName},
        {"setTableName", &cTSLuaDataTables::SetTableName},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaObjectDataTables>, cTSLuaObjectDataTables::kClassName, kObjectDataTable);
    static const ClassMember kNeighborDataTable[] = {
        {"newTable", &cTSLuaDataTables::NewTable},
        {"removeTable", &cTSLuaDataTables::RemoveTable},
        {"clearTable", &cTSLuaDataTables::ClearTable},
        {"hasTable", &cTSLuaDataTables::HasTable},
        {"removeAll", &cTSLuaDataTables::RemoveAll},
        {"getTableIds", &cTSLuaDataTables::GetTableIds},
        {"getTableKeys", &cTSLuaDataTables::GetTableKeys},
        {"getTableValues", &cTSLuaDataTables::GetTableValues},
        {"getTableCopy", &cTSLuaDataTables::GetTableCopy},
        {"setTableFromCopy", &cTSLuaDataTables::SetTableFromCopy},
        {"getTableValue", &cTSLuaDataTables::GetTableValue},
        {"setTableValue", &cTSLuaDataTables::SetTableValue},
        {"setTableValueAsInt", &cTSLuaDataTables::SetTableValueAsInt},
        {"removeTableValue", &cTSLuaDataTables::RemoveTableValue},
        {"hasTableValue", &cTSLuaDataTables::HasTableValue},
        {"getTableName", &cTSLuaDataTables::GetTableName},
        {"setTableName", &cTSLuaDataTables::SetTableName},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaNeighborDataTables>, cTSLuaNeighborDataTables::kClassName, kNeighborDataTable);
}

void RegisterLibraries(lua_State *state)
{
    static const LibraryFunction kUILibrary[] = {
        {"ShowTextNotification", &nUI::ShowTextNotification},
        {"DebugTNS", &nUI::DebugTNS},
        {"InvalidateSimThumbnail", &nUI::InvalidateSimThumbnail},
        {"OpenProgressDialog", &nUI::OpenProgressDialog},
        {"CloseProgressDialog", &nUI::CloseProgressDialog},
        {"ShowProgressDialogControl", &nUI::ShowProgressDialogControl},
        {"UpdateSimChooserUI", &nUI::UpdateSimChooserUI},
        {"AddActionString", &nUI::AddActionString},
        {"UpdateSkewerAndPortrait", &nUI::UpdateSkewerAndPortrait},
    };
    RegisterLibrary(state, "nUI", kUILibrary);
    static const LibraryFunction kMessagingLibrary[] = {
        {"SubscribeMessage", &SubscribeMessage},
        {"UnsubscribeMessage", &SubscribeMessage},
        {"PostMessage", &PostScriptMessage},
    };
    RegisterLibrary(state, "nMessaging", kMessagingLibrary);
    static const LibraryFunction kWorldLibrary[] = {
        {"GetMinX", &nWorld::GetMinX},
        {"GetMaxX", &nWorld::GetMaxX},
        {"GetMinY", &nWorld::GetMinY},
        {"GetMaxY", &nWorld::GetMaxY},
        {"GetLotSizeX", &nWorld::GetLotSizeX},
        {"GetLotSizeY", &nWorld::GetLotSizeY},
        {"IsOnLot", &nWorld::IsOnLot},
        {"HasSolidFloor", &nWorld::HasSolidFloor},
        {"HasSolidGround", &nWorld::HasSolidGround},
        {"HasRoof", &nWorld::HasRoof},
        {"IsOutsideForWeather", &nWorld::IsOutsideForWeather},
        {"IsLocked", &nWorld::IsLocked},
        {"HasDriveway", &nWorld::HasDriveway},
        {"HasStage", &nWorld::HasStage},
        {"HasStageAny", &nWorld::HasStageAny},
        {"IsLoadBearing", &nWorld::IsLoadBearing},
        {"GetMinTileX", &nWorld::GetMinTileX},
        {"GetMinTileY", &nWorld::GetMinTileY},
        {"GetMaxTileX", &nWorld::GetMaxTileX},
        {"GetMaxTileY", &nWorld::GetMaxTileY},
        {"GetNumTilesX", &nWorld::GetNumTilesX},
        {"GetNumTilesY", &nWorld::GetNumTilesY},
        {"GetMinLevel", &nWorld::GetMinLevel},
        {"GetMaxLevel", &nWorld::GetMaxLevel},
        {"GetNumLevels", &nWorld::GetNumLevels},
        {"GetObjectTile", &nWorld::GetObjectTile},
        {"GetObjectTiles", &nWorld::GetObjectTiles},
        {"GetObjectLocation", &nWorld::GetObjectLocation},
        {"GetObjectsOnTile", &nWorld::GetObjectsOnTile},
        {"FindLocationForObject", &nWorld::FindLocationForObject},
        {"GetTerrainElevationForObject", &nWorld::GetTerrainElevationForObject},
        {"GetTerrainElevationForXY", &nWorld::GetTerrainElevationForXY},
        {"GetWaterElevationForObject", &nWorld::GetWaterElevationForObject},
        {"GetWaterElevationForXY", &nWorld::GetWaterElevationForXY},
        {"MoveObjectToLocation", &nWorld::MoveObjectToLocation},
        {"IsPoolOnTile", &nWorld::IsPoolOnTile},
        {"IsWaterOnTile", &nWorld::IsWaterOnTile},
        {"IsDeckOnTile", &nWorld::IsDeckOnTile},
        {"IsWaterOnEntireTile", &nWorld::IsWaterOnEntireTile},
        {"GetSnowAccumulationLevelOnTile", &nWorld::GetSnowAccumulationLevelOnTile},
        {"IsWallBetweenPoints", &nWorld::IsWallBetweenPoints},
        {"IsBeachLocation", &nWorld::IsBeachLocation},
        {"SetLotImposterDirty", &nWorld::SetLotImposterDirty},
        {"MoveObjectToWallLocation", &nWorld::MoveObjectToWallLocation},
        {"CanMoveObjectToLocation", &nWorld::CanMoveObjectToLocation},
        {"GetRoomOnSideOfWall", &nWorld::GetRoomOnSideOfWall},
        {"GetNumWallSections", &nWorld::GetNumWallSections},
        {"GetTileOnSideOfWall", &nWorld::GetTileOnSideOfWall},
        {"GetOrientationAwayFromWallSide", &nWorld::GetOrientationAwayFromWallSide},
        {"GetRoomAtLocation", &nWorld::GetRoomAtLocation},
        {"GetLoadBearingRoomAtLocation", &nWorld::GetLoadBearingRoomAtLocation},
        {"IsLoadWallBetweenPoints", &nWorld::IsLoadWallBetweenPoints},
    };
    RegisterLibrary(state, "nWorld", kWorldLibrary);
    static const LibraryFunction kGameStateLibrary[] = {
        {"GetLotTripInfo", &GetLotTripInfo},
        {"GetTransitionsEnabled", &GetTransitionsEnabled},
        {"GetSaveLotEnabled", &GetSaveLotEnabled},
        {"GetCurrentState", &GetCurrentState},
        {"GetInstalledEps", &GetInstalledEps},
        {"IsEPInstalled", &IsEpInstalled},
        {"GetProperty", &GetGameProperty},
        {"SetProperty", &SetGameProperty},
    };
    RegisterLibrary(state, "nGameState", kGameStateLibrary);
    static const LibraryFunction kBusinessLibrary[] = {
        {"LotHasBusiness", &LotHasBusiness},
        {"CreateBusiness", &CreateBusiness},
        {"RemoveBusiness", &RemoveBusiness},
    };
    RegisterLibrary(state, "nBusiness", kBusinessLibrary);
    static const LibraryFunction kDataTableLibrary[] = {
        {"GetObjectTableValue", &GetObjectTableValue},
        {"GetNeighborTableValue", &GetNeighborTableValue},
    };
    RegisterLibrary(state, "nDataTable", kDataTableLibrary);
}

void RegisterUtilities(cIGZLua5Thread *thread)
{
    static const LibraryFunction kUtilities[] = {
        {"DumpLuaStack", &DoNothing},
        {"DebugPrint", &DoNothing},
        {"DebugPrintIf", &DoNothing},
        {"printif", &DoNothing},
        {"GetString", &GetString},
        {"GetStringBySelector", &GetStringBySelector},
        {"CreateObjectGUID", &CreateObjectGuid},
        {"SplitObjectGUID", &SplitObjectGuid},
        {"RoundFloat", &RoundFloat},
        {"IsBitSet", &IsBitSet},
        {"SetBit", &SetBit},
        {"ClearBit", &ClearBit},
        {"BitwiseAnd", &BitwiseAnd},
        {"BitwiseOr", &BitwiseOr},
        {"BitwiseXOr", &BitwiseXOr},
        {"BitShiftLeft", &ShiftLeft},
        {"BitShiftRight", &ShiftRight},
    };
    RegisterAll(thread, kUtilities);
}

void RegisterDataAccess(cIGZLua5Thread *thread)
{
    static const LibraryFunction kDataAccess[] = {
        {"SetPersonData", &nDataAccess::SetPersonData},
        {"GetPersonData", &nDataAccess::GetPersonData},
        {"SetPersonMotive", &nDataAccess::SetPersonMotive},
        {"GetPersonMotive", &nDataAccess::GetPersonMotive},
        {"SetNeighborPersonData", &nDataAccess::SetNeighborPersonData},
        {"GetNeighborPersonData", &nDataAccess::GetNeighborPersonData},
        {"SetObjectData", &nDataAccess::SetObjectData},
        {"GetObjectData", &nDataAccess::GetObjectData},
        {"GetObjectIdInSlot", &nDataAccess::GetObjectIdInSlot},
        {"SetObjectAttribute", &nDataAccess::SetObjectAttribute},
        {"GetObjectAttribute", &nDataAccess::GetObjectAttribute},
        {"SetObjectSemiAttribute", &nDataAccess::SetObjectSemiAttribute},
        {"GetObjectSemiAttribute", &nDataAccess::GetObjectSemiAttribute},
        {"SetObjectDefinitionField", &nDataAccess::SetObjectDefinitionField},
        {"GetObjectDefinitionField", &nDataAccess::GetObjectDefinitionField},
        {"GetCatalogName", &nDataAccess::GetCatalogName},
        {"GetCatalogDescription", &nDataAccess::GetCatalogDescription},
        {"GetNeighborData", &nDataAccess::GetNeighborData},
        {"GetNeighborRelationship", &nDataAccess::GetNeighborRelationship},
        {"SetNeighborRelationship", &nDataAccess::SetNeighborRelationship},
        {"GetMasterSelector", &nDataAccess::GetMasterSelector},
        {"GetConstant", &nDataAccess::GetConstant},
        {"GetNumConstants", &nDataAccess::GetNumConstants},
        {"GetConstantWithGuid", &nDataAccess::GetConstantWithGuid},
        {"GetNumConstantsWithGuid", &nDataAccess::GetNumConstantsWithGuid},
        {"GetConstantsTableByGuid", &nDataAccess::GetConstantsTableByGuid},
        {"GetSimulatorGlobal", &nDataAccess::GetSimulatorGlobal},
        {"SetSimulatorGlobal", &nDataAccess::SetSimulatorGlobal},
        {"GetObjectName", &nDataAccess::GetObjectName},
        {"GetNumObjectArrays", &nDataAccess::GetNumObjectArrays},
        {"GetObjectArrayCopy", &nDataAccess::GetObjectArrayCopy},
        {"SetObjectArray", &nDataAccess::SetObjectArray},
        {"OverrideTreeTable", &nDataAccess::OverrideTreeTable},
        {"GetObjectGroupID", &nDataAccess::GetObjectGroupID},
        {"GetCustomStationNames", &nDataAccess::GetCustomStationNames},
        {"StartSound", &nDataAccess::StartSound},
    };
    RegisterAll(thread, kDataAccess);
}

} // namespace

void __cdecl RegisterBusinessClasses(lua_State *state)
{
    using ProfitAndLossData = cTSLuaBusinessInfo::cTSLuaProfitandLossData;
    using CustomerData = cTSLuaBusinessInfo::cTSLuaCustomerData;
    using EmployeeData = cTSLuaBusinessInfo::cTSLuaEmployeeData;
    static const ClassMember kBusinessInfo[] = {
        {"getRank", &cTSLuaBusinessInfo::GetRank},
        {"setRank", &cTSLuaBusinessInfo::SetRank},
        {"getHighestRank", &cTSLuaBusinessInfo::GetHighestRank},
        {"setHighestRank", &cTSLuaBusinessInfo::SetHighestRank},
        {"getRemoteIncomeDecay", &cTSLuaBusinessInfo::GetRemoteIncomeDecay},
        {"setRemoteIncomeDecay", &cTSLuaBusinessInfo::SetRemoteIncomeDecay},
        {"getCurrentPnLData", &cTSLuaBusinessInfo::GetCurrentProfitAndLoss},
        {"getAllPnLData", &cTSLuaBusinessInfo::GetAllProfitAndLoss},
        {"getTotalProfit", &cTSLuaBusinessInfo::GetTotalProfit},
        {"getTotals", &cTSLuaBusinessInfo::GetTotals},
        {"getAllCustomerData", &cTSLuaBusinessInfo::GetAllCustomers},
        {"getCustomerIds", &cTSLuaBusinessInfo::GetCustomerIds},
        {"getCustomerDataById", &cTSLuaBusinessInfo::GetCustomer},
        {"isCustomer", &cTSLuaBusinessInfo::IsCustomer},
        {"addCustomer", &cTSLuaBusinessInfo::AddCustomer},
        {"removeCustomer", &cTSLuaBusinessInfo::RemoveCustomer},
        {"getAllEmployeeData", &cTSLuaBusinessInfo::GetAllEmployees},
        {"getEmployeeIds", &cTSLuaBusinessInfo::GetEmployeeIds},
        {"getEmployeeDataById", &cTSLuaBusinessInfo::GetEmployee},
        {"isEmployee", &cTSLuaBusinessInfo::IsEmployee},
        {"addEmployee", &cTSLuaBusinessInfo::AddEmployee},
        {"removeEmployee", &cTSLuaBusinessInfo::RemoveEmployee},
        {"getWholesaleMultiplier", &cTSLuaBusinessInfo::GetWholesaleMultiplier},
        {"setWholesaleMultiplier", &cTSLuaBusinessInfo::SetWholesaleMultiplier},
        {"getBusinessFlags", &cTSLuaBusinessInfo::GetFlags},
        {"setBusinessFlags", &cTSLuaBusinessInfo::SetFlags},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaBusinessInfo>, cTSLuaBusinessInfo::kClassName, kBusinessInfo);
    static const ClassMember kProfitAndLossData[] = {
        {"getHoursInPeriod", &ProfitAndLossData::GetHoursInPeriod},
        {"setHoursInPeriod", &ProfitAndLossData::SetHoursInPeriod},
        {"getAmount", &ProfitAndLossData::GetAmount},
        {"setAmount", &ProfitAndLossData::SetAmount},
        {"spendAmount", &ProfitAndLossData::SpendAmount},
        {"refundAmount", &ProfitAndLossData::RefundAmount},
        {"getTotalIncome", &ProfitAndLossData::GetTotalIncome},
        {"getTotalExpenses", &ProfitAndLossData::GetTotalExpenses},
    };
    RegisterLuaClass(state, &ProfitAndLossData::RefuseNew, ProfitAndLossData::kClassName, kProfitAndLossData);
    static const ClassMember kCustomerData[] = {
        {"kNumUsedObjectGUIDs", 10},
        {"kNumUsedServiceIds", 10},
        {"getId", &CustomerData::GetId},
        {"getLoyalty", &CustomerData::GetLoyalty},
        {"setLoyalty", &CustomerData::SetLoyalty},
        {"getLoyaltyStars", &CustomerData::GetLoyaltyStars},
        {"setLoyaltyStars", &CustomerData::SetLoyaltyStars},
        {"setUsedObjectGUID", &CustomerData::SetUsedObjectGuid},
        {"getUsedObjectGUID", &CustomerData::GetUsedObjectGuid},
        {"setUsedServiceId", &CustomerData::SetUsedServiceId},
        {"getUsedServiceId", &CustomerData::GetUsedServiceId},
        {"addUsedObjectGUID", &CustomerData::AddUsedObjectGuid},
        {"returnUsedObjectGUIDs", &CustomerData::GetUsedObjectGuids},
        {"addUsedServiceId", &CustomerData::AddUsedServiceId},
        {"returnUsedServiceIds", &CustomerData::GetUsedServiceIds},
    };
    RegisterLuaClass(state, &CustomerData::RefuseNew, CustomerData::kClassName, kCustomerData);
    static const ClassMember kEmployeeData[] = {
        {"getId", &EmployeeData::GetId},
        {"getWageLevel", &EmployeeData::GetWageLevel},
        {"setWageLevel", &EmployeeData::SetWageLevel},
        {"getFairWage", &EmployeeData::GetFairWage},
        {"setFairWage", &EmployeeData::SetFairWage},
    };
    RegisterLuaClass(state, &EmployeeData::RefuseNew, EmployeeData::kClassName, kEmployeeData);
}

void __cdecl RegisterInventoryClasses(lua_State *state)
{
    using InventoryToken = cTSLuaInventory::cTSLuaInventoryToken;
    static const ClassMember kInventory[] = {
        {"addToken", &cTSLuaInventory::AddToken},
        {"addTokenWithCategory", &cTSLuaInventory::AddTokenWithCategory},
        {"removeTokensOfGUID", &cTSLuaInventory::RemoveTokensOfGuid},
        {"removeTokensMarkedForDeletion", &cTSLuaInventory::RemoveMarkedTokens},
        {"getTokens", &cTSLuaInventory::GetTokens},
        {"getTokensByGUID", &cTSLuaInventory::GetTokensByGuid},
        {"getTokensByFlags", &cTSLuaInventory::GetTokensByFlags},
        {"getTokenAtIndex", &cTSLuaInventory::GetTokenAtIndex},
        {"countTokens", &cTSLuaInventory::CountAllTokens},
        {"countTokensByGUID", &cTSLuaInventory::CountTokensByGuid},
        {"countTokensByFlags", &cTSLuaInventory::CountTokensByFlags},
        {"findToken", &cTSLuaInventory::FindToken},
        {"copyToken", &cTSLuaInventory::CopyToken},
        {"copyCountedToken", &cTSLuaInventory::CopyCountedToken},
        {"getTokenArchiveGUIDS", &cTSLuaInventory::GetTokenArchiveGuids},
        {"getSingularTokens", &cTSLuaInventory::GetTokens},
        {"getSingularTokensByGUID", &cTSLuaInventory::GetTokensByGuid},
        {"getSingularTokensByFlags", &cTSLuaInventory::GetTokensByFlags},
        {"getSingularTokensByCategory", &cTSLuaInventory::GetTokensByCategory},
        {"getCountedTokens", &cTSLuaInventory::GetCountedTokens},
        {"getCountedTokensByGUID", &cTSLuaInventory::GetCountedTokensByGuid},
        {"getCountedTokensByFlags", &cTSLuaInventory::GetCountedTokensByFlags},
        {"createTokenFromObject", &cTSLuaInventory::CreateTokenFromObject},
        {"createObjectFromToken", &cTSLuaInventory::CreateObjectFromToken},
        {"kTypeGlobal", 0},
        {"kTypeLot", 1},
        {"kTypeFamily", 2},
        {"kTypeNeighbor", 3},
        {"kTypeGameWide", 4},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaInventory>, cTSLuaInventory::kClassName, kInventory);
    static const ClassMember kInventoryToken[] = {
        {"getGUID", &InventoryToken::GetGuid},
        {"getFlags", &InventoryToken::GetFlags},
        {"setFlag", &InventoryToken::SetFlag},
        {"testFlag", &InventoryToken::TestFlag},
        {"clearFlag", &InventoryToken::ClearFlag},
        {"getCategory", &InventoryToken::GetCategory},
        {"setCategory", &InventoryToken::SetCategory},
        {"countProperties", &InventoryToken::CountProperties},
        {"clearProperties", &InventoryToken::ClearProperties},
        {"setProperty", &InventoryToken::SetProperty},
        {"getProperty", &InventoryToken::GetProperty},
        {"pushProperty", &InventoryToken::PushProperty},
        {"popProperty", &InventoryToken::PopProperty},
        {"getPropertiesCopy", &InventoryToken::GetProperties},
        {"setProperties", &InventoryToken::SetProperties},
        {"kFlagVisible", 1},
        {"kFlagMemory", 2},
        {"kFlagMarkedForDeletion", 4},
        {"kFlagShopping", 8},
    };
    RegisterLuaClass(state, &InventoryToken::RefuseNew, InventoryToken::kClassName, kInventoryToken);
}

void __cdecl RegisterObjectManagerClass(lua_State *state)
{
    static const ClassMember kObjectManager[] = {
        {"getObjectIdFromGUID", &cTSLuaObjectManager::GetObjectIdFromGuid},
        {"getPersonIdFromGUID", &cTSLuaObjectManager::GetPersonIdFromGuid},
        {"getObjectGUIDFromObjectId", &cTSLuaObjectManager::GetGuidOfObject},
        {"getObjectIds", &cTSLuaObjectManager::GetObjectIds},
        {"getNeighborIds", &cTSLuaObjectManager::GetNeighborIds},
        {"getPersonIds", &cTSLuaObjectManager::GetPersonIds},
        {"verifyObjectId", &cTSLuaObjectManager::IsObject},
        {"verifyNeighborId", &cTSLuaObjectManager::IsNeighbor},
        {"getDistanceBetweenObjects", &cTSLuaObjectManager::GetDistance},
        {"getDirectionToObject", &cTSLuaObjectManager::GetDirection},
        {"isWallBetweenObjects", &cTSLuaObjectManager::IsWallBetween},
        {"getObjectDefinitionGUIDs", &cTSLuaObjectManager::GetDefinitionGuids},
        {"isValidObjectGUID", &cTSLuaObjectManager::IsDefinition},
        {"createNewObject", &cTSLuaObjectManager::Create},
        {"removeObjectInstance", &cTSLuaObjectManager::Remove},
        {"getNeighborsWithRelationship", &cTSLuaObjectManager::GetRelatedNeighborIds},
        {"getLoadBearingRoom", &cTSLuaObjectManager::GetLoadBearingRoom},
        {"kQuery_All", 0},
        {"kQuery_ByGUID", 1},
        {"kQuery_ForPartsofMultiTileObject", 2},
        {"kQuery_ByObjectDataField", 3},
        {"kQuery_ByAccessibleRooms", 4},
        {"kQuery_ByAccessableRooms", 4},
        {"kSpeciesFlag_Human", 1},
        {"kSpeciesFlag_DogLarge", 2},
        {"kSpeciesFlag_DogSmall", 4},
        {"kSpeciesFlag_Cat", 8},
        {"kSpeciesMask_All", 0},
    };
    RegisterLuaClass(state, &CreateObject<cTSLuaObjectManager>, cTSLuaObjectManager::kClassName, kObjectManager);
}

bool __cdecl RegisterSimulatorLibrary(cIGZLua5Thread *thread)
{
    if (!thread) return false;
    lua_State *state = thread->GetLuaState();
    thread->Register(&DoNothing, "print");
    for (const char *name : {"dofile", "loadfile", "loadlib", "loadstring", "require"})
        nTSLua::LuaUnregister(thread, name, LUA_GLOBALSINDEX);
    RegisterUtilities(thread);
    RegisterPeopleClasses(state);
    RegisterNeighborhoodClasses(state);
    RegisterObjectManagerClass(state);
    RegisterInventoryClasses(state);
    RegisterBusinessClasses(state);
    RegisterDataClasses(state);
    RegisterLibraries(state);
    RegisterDataAccess(thread);
    return true;
}

bool __cdecl RegisterLuaCommands(cIGZLua5Thread *thread)
{
    if (!thread) return false;
    static const LibraryFunction kCommands[] = {
        {"SetScriptReturnValue", &nCommands::SetScriptReturnValue},
        {"GetStackObjectId", &nCommands::GetStackObjectId},
        {"GetRunningObjectId", &nCommands::GetRunningObjectId},
        {"GetRunningOnObjectId", &nCommands::GetRunningOnObjectId},
        {"SetCacheable", &nCommands::SetCacheable},
        {"SetCacheableTemps", &nCommands::SetCacheableTemps},
        {"RunTree", &nCommands::RunTree},
        {"RunTreeWithGuid", &nCommands::RunTreeWithGuid},
        {"MultiplyAdValues", &nCommands::MultiplyAdValues},
        {"KissingPointsUnlock", &nCommands::KissingPointsUnlock},
        {"KissingPointsNumLeft", &nCommands::KissingPointsNumLeft},
        {"SetLocal", &nCommands::SetLocal},
        {"GetLocal", &nCommands::GetLocal},
        {"SetTemp", &nCommands::SetTemp},
        {"GetTemp", &nCommands::GetTemp},
        {"SetTreeParameter", &nCommands::SetTreeParameter},
        {"GetTreeParameter", &nCommands::GetTreeParameter},
        {"GetPrimitiveParameter", &nCommands::GetPrimitiveParameter},
        {"IsFlagSet", &IsBitSet},
        {"SetFlag", &SetBit},
        {"ClearFlag", &ClearBit},
        {"ObjectError", &nCommands::ObjectError},
        {"ObjectAssert", &nCommands::ObjectAssert},
    };
    RegisterAll(thread, kCommands);
    return true;
}

} // namespace nTSSimulatorLua
