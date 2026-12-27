// Differential tests for the Lua bindings the simulator's scripts use (src/ts/cTSLuaBinding.cpp) and their registration
// (src/ts/cTSSimulatorLuaCommands.cpp). How the two sides run: gz_lua5_fixture.h.
//
// The registered functions and methods themselves are not run here (the other ts_simulator_lua_*.cpp run
// those that are ours): both sides must hand the same ones to Lua, under the same names and in the same order:
// ours for every original it stands for (kRegistered).
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cTSSimulatorLuaScriptParser.jsonl):
// - 0xb65d30 (CallMethod): the text of the error (pushed at 0xb65d4c) is not compared: ours is worded differently
//   (DEVIATION(prose)); that there is one, and where, is;
// - 0xb659c0 (RegisterLuaClass) and 0xb65c70 (RegisterLibrary): how often the interpreter's precision is set is not compared:
//   the original asks for the top of the stack where nothing reads it (0xb659d6 and 0xb65c37; 0xb65c83, 0xb65ccc, 0xb65d15).
//
// Functions under test:
//   0x56e280 RegisterSimulatorLibrary, 0x56f980 RegisterLuaCommands, 0x56d210 RegisterBusinessClasses,
//   0x56d940 RegisterInventoryClasses, 0x56df20 RegisterObjectManagerClass, 0xb659c0 RegisterLuaClass, 0xb65c70 RegisterLibrary,
//   0xb64460 LuaUnregister, 0xb64280 LoadScriptResource, 0xb64410 ReadRecordChunk, 0xb65890 ObjectAt, 0xb65970 CollectObject,
//   0xb659a0 DescribeObject, 0xb65d30 CallMethod.
#include "ts_lua_fixture.h"
#include "ts_lua_scripts.h"

#include "gz/cGZPersistResourceManager.h"
#include "rz/cRZString.h"
#include "ts/SimulatorLuaBusiness.h"
#include "ts/SimulatorLuaCommands.h"
#include "ts/SimulatorLuaData.h"
#include "ts/SimulatorLuaDataAccess.h"
#include "ts/SimulatorLuaHelpers.h"
#include "ts/SimulatorLuaInventory.h"
#include "ts/SimulatorLuaNeighborhood.h"
#include "ts/SimulatorLuaObjectManager.h"
#include "ts/SimulatorLuaPeople.h"
#include "ts/SimulatorLuaUI.h"
#include "ts/SimulatorLuaUtilities.h"
#include "ts/SimulatorLuaWorld.h"
#include "ts/cTSLuaBinding.h"
#include "ts/cTSSimulatorLuaCommands.h"

#include <bit>

namespace {

using namespace luasim;
using nTSLua::ClassMember;
using nTSLua::LibraryFunction;

const std::vector<Code> kReplaced = {
    {0xb65970, reinterpret_cast<const void *>(&nTSLua::CollectObject)},
    {0xb659a0, reinterpret_cast<const void *>(&nTSLua::DescribeObject)},
    {0xb65d30, reinterpret_cast<const void *>(&nTSLua::CallMethod)},
};

// ---- what is registered ----

const void *Address(lua_CFunction function) { return reinterpret_cast<const void *>(function); }
template <class T> const void *MethodAddress(int (T::*method)(lua_State *))
{
    static_assert(sizeof method == sizeof(void *));
    return std::bit_cast<const void *>(method);
}

using namespace nTSSimulatorLua;
const std::vector<Code> kRegistered = {
    {0x5628b0, MethodAddress(&cTSLuaFamily::GetId)},
    {0x5638a0, MethodAddress(&cTSLuaFamily::GetLotId)},
    {0x561ea0, MethodAddress(&cTSLuaFamily::GetCurrentLotId)},
    {0x569480, MethodAddress(&cTSLuaFamily::GetVacationLotId)},
    {0x572420, MethodAddress(&cTSLuaFamily::SetVacationLotId)},
    {0x5628f0, MethodAddress(&cTSLuaFamily::GetName)},
    {0x564410, MethodAddress(&cTSLuaFamily::GetMembers)},
    {0x565610, MethodAddress(&cTSLuaFamily::CountMembers)},
    {0x562af0, MethodAddress(&cTSLuaFamily::GetFunds)},
    {0x5632a0, MethodAddress(&cTSLuaFamily::GetLastSavedFunds)},
    {0x56b760, MethodAddress(&cTSLuaFamily::IsNeighborInFamily)},
    {0x55ec20, MethodAddress(&cTSLuaFamily::AddMemberClothing)},
    {0x56b160, MethodAddress(&cTSLuaFamily::FindFamilyInLot)},
    {0x55fcb0, Address(&CreateObject<cTSLuaFamily>)},
    {0x566bd0, MethodAddress(&cTSLuaPerson::GetPersonData)},
    {0x571320, MethodAddress(&cTSLuaPerson::SetPersonData)},
    {0x5647a0, MethodAddress(&cTSLuaPerson::GetMotive)},
    {0x570d30, MethodAddress(&cTSLuaPerson::SetMotive)},
    {0x562bb0, MethodAddress(&cTSLuaPerson::GetGuid)},
    {0x565550, MethodAddress(&cTSLuaPerson::CountQueuedInteractions)},
    {0x562fb0, MethodAddress(&cTSLuaPerson::GetQueuedInteractionId)},
    {0x563020, MethodAddress(&cTSLuaPerson::GetQueuedInteractionObjectId)},
    {0x55f390, MethodAddress(&cTSLuaPerson::CancelQueuedInteraction)},
    {0x565830, MethodAddress(&cTSLuaPerson::CountSubQueuedInteractions)},
    {0x567f80, MethodAddress(&cTSLuaPerson::GetQueuedSubInteractionId)},
    {0x568000, MethodAddress(&cTSLuaPerson::GetQueuedSubInteractionObjectId)},
    {0x5736c0, MethodAddress(&cTSLuaPerson::UnlockVacationCollectible)},
    {0x5629e0, MethodAddress(&cTSLuaPerson::GetFriendsRequiredForPromotion)},
    {0x563120, MethodAddress(&cTSLuaPerson::IsAccessibleRoom)},
    {0x56baf0, MethodAddress(&cTSLuaPerson::IsQueuedObjectAdvertising)},
    {0x560290, Address(&CreateObject<cTSLuaPerson>)},
    {0x566b80, MethodAddress(&cTSLuaNeighbor::GetPersonData)},
    {0x5712e0, MethodAddress(&cTSLuaNeighbor::SetPersonData)},
    {0x562b70, MethodAddress(&cTSLuaNeighbor::GetGuid)},
    {0x566b20, MethodAddress(&cTSLuaNeighbor::GetOutfitProperty)},
    {0x564970, MethodAddress(&cTSLuaNeighbor::GetName)},
    {0x570da0, MethodAddress(&cTSLuaNeighbor::SetName)},
    {0x568090, MethodAddress(&cTSLuaNeighbor::GetSurname)},
    {0x571d30, MethodAddress(&cTSLuaNeighbor::SetSurname)},
    {0x562a20, MethodAddress(&cTSLuaNeighbor::GetFullName)},
    {0x561470, MethodAddress(&cTSLuaNeighbor::GetBio)},
    {0x5705a0, MethodAddress(&cTSLuaNeighbor::SetBio)},
    {0x55fe50, Address(&CreateObject<cTSLuaNeighbor>)},
    {0x562920, MethodAddress(&cTSLuaObjectDefinition::GetField)},
    {0x5601a0, Address(&CreateObject<cTSLuaObjectDefinition>)},
    {0x571a30, MethodAddress(&cTSLuaLightingManager::SetPlacementRoomLightPercent)},
    {0x55fdd0, Address(&CreateObject<cTSLuaLightingManager>)},
    {0x565650, MethodAddress(&cTSLuaNeighborhoodManager::CountNeighborhoodsOfType)},
    {0x561ee0, MethodAddress(&cTSLuaNeighborhoodManager::GetCurrentNeighborhoodType)},
    {0x565070, MethodAddress(&cTSLuaNeighborhoodManager::GetNeighborhoodType)},
    {0x564ee0, MethodAddress(&cTSLuaNeighborhoodManager::GetNeighborhoodIds)},
    {0x56bce0, MethodAddress(&cTSLuaNeighborhoodManager::IsValidNeighborhood)},
    {0x5639a0, MethodAddress(&cTSLuaNeighborhoodManager::GetLotIdsByNeighborhood)},
    {0x563ba0, MethodAddress(&cTSLuaNeighborhoodManager::GetLotIdsInAllNeighborhoods)},
    {0x564e50, MethodAddress(&cTSLuaNeighborhoodManager::GetNeighborhoodIdFromLotId)},
    {0x567890, MethodAddress(&cTSLuaNeighborhoodManager::GetSeasonOfQuadrant)},
    {0x560000, Address(&CreateObject<cTSLuaNeighborhoodManager>)},
    {0x563ed0, MethodAddress(&cTSLuaNeighborhood::GetLotType)},
    {0x563cd0, MethodAddress(&cTSLuaNeighborhood::GetLotOwner)},
    {0x570bf0, MethodAddress(&cTSLuaNeighborhood::SetLotOwner)},
    {0x563f50, MethodAddress(&cTSLuaNeighborhood::GetLotValue)},
    {0x563c60, MethodAddress(&cTSLuaNeighborhood::GetLotName)},
    {0x56bca0, MethodAddress(&cTSLuaNeighborhood::IsValidLot)},
    {0x5638e0, MethodAddress(&cTSLuaNeighborhood::GetLotIds)},
    {0x563ae0, MethodAddress(&cTSLuaNeighborhood::GetLotIdsInAllNeighborhoods)},
    {0x564dd0, MethodAddress(&cTSLuaNeighborhood::GetNeighborhoodIdFromLotId)},
    {0x56b4f0, MethodAddress(&cTSLuaNeighborhood::IsHobbyFlagSet)},
    {0x5633c0, MethodAddress(&cTSLuaNeighborhood::GetApartmentLinkedFamilies)},
    {0x5634a0, MethodAddress(&cTSLuaNeighborhood::GetApartmentLinkedLots)},
    {0x5632e0, MethodAddress(&cTSLuaNeighborhood::GetApartmentLinkedControlRooms)},
    {0x570510, MethodAddress(&cTSLuaNeighborhood::SetApartmentControlRoom)},
    {0x561400, MethodAddress(&cTSLuaNeighborhood::GetApartmentBaseLot)},
    {0x570430, MethodAddress(&cTSLuaNeighborhood::SetApartmentMaxRent)},
    {0x5704a0, MethodAddress(&cTSLuaNeighborhood::SetApartmentMinRent)},
    {0x5703c0, MethodAddress(&cTSLuaNeighborhood::SetMaxApartments)},
    {0x569ba0, MethodAddress(&cTSLuaNeighborhood::GetWitchLotType)},
    {0x567640, MethodAddress(&cTSLuaNeighborhood::GetRoommateId)},
    {0x571b10, MethodAddress(&cTSLuaNeighborhood::SetRoommateId)},
    {0x573720, MethodAddress(&cTSLuaNeighborhood::UpdateLotClass)},
    {0x56b210, MethodAddress(&cTSLuaNeighborhood::IsApartmentResident)},
    {0x56b1d0, MethodAddress(&cTSLuaNeighborhood::IsApartmentDoor)},
    {0x56bbb0, MethodAddress(&cTSLuaNeighborhood::IsRoommate)},
    {0x56b7d0, MethodAddress(&cTSLuaNeighborhood::IsNeighborsApartment)},
    {0x564820, MethodAddress(&cTSLuaNeighborhood::GetNeighborsApartment)},
    {0x55ff80, Address(&CreateObject<cTSLuaNeighborhood>)},
    {0x5677d0, MethodAddress(&cTSLuaWeatherInfo::GetSeason)},
    {0x571bd0, MethodAddress(&cTSLuaWeatherInfo::SetSeason)},
    {0x567900, MethodAddress(&cTSLuaWeatherInfo::GetSeasonQuadrant)},
    {0x571c60, MethodAddress(&cTSLuaWeatherInfo::SetSeasonQuadrant)},
    {0x567850, MethodAddress(&cTSLuaWeatherInfo::GetSeasonDaysStandard)},
    {0x571c30, MethodAddress(&cTSLuaWeatherInfo::SetSeasonDaysStandard)},
    {0x567810, MethodAddress(&cTSLuaWeatherInfo::GetSeasonDaysAdditional)},
    {0x571c00, MethodAddress(&cTSLuaWeatherInfo::SetSeasonDaysAdditional)},
    {0x566f80, MethodAddress(&cTSLuaWeatherInfo::GetPrecipitationType)},
    {0x5713d0, MethodAddress(&cTSLuaWeatherInfo::SetPrecipitationType)},
    {0x566f40, MethodAddress(&cTSLuaWeatherInfo::GetPrecipitationIntensity)},
    {0x5713a0, MethodAddress(&cTSLuaWeatherInfo::SetPrecipitationIntensity)},
    {0x560fa0, MethodAddress(&cTSLuaWeatherInfo::GetAccumulationLevel)},
    {0x570360, MethodAddress(&cTSLuaWeatherInfo::SetAccumulationLevel)},
    {0x560fe0, MethodAddress(&cTSLuaWeatherInfo::GetAccumulationType)},
    {0x570390, MethodAddress(&cTSLuaWeatherInfo::SetAccumulationType)},
    {0x568ab0, MethodAddress(&cTSLuaWeatherInfo::GetTemperature)},
    {0x5722d0, MethodAddress(&cTSLuaWeatherInfo::SetTemperature)},
    {0x567c50, MethodAddress(&cTSLuaWeatherInfo::GetSkyClarity)},
    {0x571d00, MethodAddress(&cTSLuaWeatherInfo::SetSkyClarity)},
    {0x566f00, MethodAddress(&cTSLuaWeatherInfo::GetPondFrozenState)},
    {0x571370, MethodAddress(&cTSLuaWeatherInfo::SetPondFrozenState)},
    {0x56b330, MethodAddress(&cTSLuaWeatherInfo::IsCameraIndoors)},
    {0x560420, MethodAddress(&cTSLuaDataTables::NewTable)},
    {0x56fdb0, MethodAddress(&cTSLuaDataTables::RemoveTable)},
    {0x55f4c0, MethodAddress(&cTSLuaDataTables::ClearTable)},
    {0x56a2f0, MethodAddress(&cTSLuaDataTables::HasTable)},
    {0x56fb60, MethodAddress(&cTSLuaDataTables::RemoveAll)},
    {0x568400, MethodAddress(&cTSLuaDataTables::GetTableIds)},
    {0x5684f0, MethodAddress(&cTSLuaDataTables::GetTableKeys)},
    {0x5688b0, MethodAddress(&cTSLuaDataTables::GetTableValues)},
    {0x568140, MethodAddress(&cTSLuaDataTables::GetTableCopy)},
    {0x571eb0, MethodAddress(&cTSLuaDataTables::SetTableFromCopy)},
    {0x5687f0, MethodAddress(&cTSLuaDataTables::GetTableValue)},
    {0x572130, MethodAddress(&cTSLuaDataTables::SetTableValue)},
    {0x572200, MethodAddress(&cTSLuaDataTables::SetTableValueAsInt)},
    {0x56fdf0, MethodAddress(&cTSLuaDataTables::RemoveTableValue)},
    {0x56a330, MethodAddress(&cTSLuaDataTables::HasTableValue)},
    {0x5686f0, MethodAddress(&cTSLuaDataTables::GetTableName)},
    {0x571ff0, MethodAddress(&cTSLuaDataTables::SetTableName)},
    {0x5695f0, Address(&GetObjectTableValue)},
    {0x569580, Address(&GetNeighborTableValue)},
    {0x560330, Address(&CreateObject<cTSLuaWeatherInfo>)},
    {0x5600f0, Address(&CreateObject<cTSLuaObjectDataTables>)},
    {0x55fed0, Address(&CreateObject<cTSLuaNeighborDataTables>)},
    {0x567dc0, Address(&GetString)},
    {0x567e90, Address(&GetStringBySelector)},
    {0x5605c0, Address(&CreateObjectGuid)},
    {0x572a70, Address(&SplitObjectGuid)},
    {0x5700e0, Address(&RoundFloat)},
    {0x56b4a0, Address(&IsBitSet)},
    {0x5708b0, Address(&SetBit)},
    {0x55f420, Address(&ClearBit)},
    {0x55f150, Address(&BitwiseAnd)},
    {0x55f1b0, Address(&BitwiseOr)},
    {0x55f210, Address(&BitwiseXOr)},
    {0x55f090, Address(&ShiftLeft)},
    {0x55f0f0, Address(&ShiftRight)},
    {0x573030, Address(&SubscribeMessage)},
    {0x56ce50, Address(&PostScriptMessage)},
    {0x563e40, Address(&GetLotTripInfo)},
    {0x569350, Address(&GetTransitionsEnabled)},
    {0x5677a0, Address(&GetSaveLotEnabled)},
    {0x5620c0, Address(&GetCurrentState)},
    {0x562f70, Address(&GetInstalledEps)},
    {0x56b420, Address(&IsEpInstalled)},
    {0x567110, Address(&GetGameProperty)},
    {0x571580, Address(&SetGameProperty)},
    {0x56c0a0, Address(&LotHasBusiness)},
    {0x55fa20, Address(&CreateBusiness)},
    {0x56fb70, Address(&RemoveBusiness)},
    {0x567340, MethodAddress(&cTSLuaBusinessInfo::GetRank)},
    {0x5719b0, MethodAddress(&cTSLuaBusinessInfo::SetRank)},
    {0x562e40, MethodAddress(&cTSLuaBusinessInfo::GetHighestRank)},
    {0x570940, MethodAddress(&cTSLuaBusinessInfo::SetHighestRank)},
    {0x567380, MethodAddress(&cTSLuaBusinessInfo::GetRemoteIncomeDecay)},
    {0x5719f0, MethodAddress(&cTSLuaBusinessInfo::SetRemoteIncomeDecay)},
    {0x562020, MethodAddress(&cTSLuaBusinessInfo::GetCurrentProfitAndLoss)},
    {0x5612e0, MethodAddress(&cTSLuaBusinessInfo::GetAllProfitAndLoss)},
    {0x569250, MethodAddress(&cTSLuaBusinessInfo::GetTotalProfit)},
    {0x569290, MethodAddress(&cTSLuaBusinessInfo::GetTotals)},
    {0x561020, MethodAddress(&cTSLuaBusinessInfo::GetAllCustomers)},
    {0x5622d0, MethodAddress(&cTSLuaBusinessInfo::GetCustomerIds)},
    {0x562200, MethodAddress(&cTSLuaBusinessInfo::GetCustomer)},
    {0x56b360, MethodAddress(&cTSLuaBusinessInfo::IsCustomer)},
    {0x55eaa0, MethodAddress(&cTSLuaBusinessInfo::AddCustomer)},
    {0x56fcc0, MethodAddress(&cTSLuaBusinessInfo::RemoveCustomer)},
    {0x561180, MethodAddress(&cTSLuaBusinessInfo::GetAllEmployees)},
    {0x562740, MethodAddress(&cTSLuaBusinessInfo::GetEmployeeIds)},
    {0x562670, MethodAddress(&cTSLuaBusinessInfo::GetEmployee)},
    {0x56b460, MethodAddress(&cTSLuaBusinessInfo::IsEmployee)},
    {0x55eb60, MethodAddress(&cTSLuaBusinessInfo::AddEmployee)},
    {0x56fd00, MethodAddress(&cTSLuaBusinessInfo::RemoveEmployee)},
    {0x569b60, MethodAddress(&cTSLuaBusinessInfo::GetWholesaleMultiplier)},
    {0x5725c0, MethodAddress(&cTSLuaBusinessInfo::SetWholesaleMultiplier)},
    {0x561520, MethodAddress(&cTSLuaBusinessInfo::GetFlags)},
    {0x570720, MethodAddress(&cTSLuaBusinessInfo::SetFlags)},
    {0x55fbf0, Address(&CreateObject<cTSLuaBusinessInfo>)},
    {0x562e80, MethodAddress(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::GetHoursInPeriod)},
    {0x570980, MethodAddress(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::SetHoursInPeriod)},
    {0x569650, MethodAddress(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::GetAmount)},
    {0x572510, MethodAddress(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::SetAmount)},
    {0x572a20, MethodAddress(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::SpendAmount)},
    {0x56d1c0, MethodAddress(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::RefundAmount)},
    {0x569210, MethodAddress(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::GetTotalIncome)},
    {0x5691d0, MethodAddress(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::GetTotalExpenses)},
    {0x560310, Address(&cTSLuaBusinessInfo::cTSLuaProfitandLossData::RefuseNew)},
    {0x562ec0, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::GetId)},
    {0x564060, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::GetLoyalty)},
    {0x570c70, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::SetLoyalty)},
    {0x5640b0, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::GetLoyaltyStars)},
    {0x570cd0, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::SetLoyaltyStars)},
    {0x572300, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::SetUsedObjectGuid)},
    {0x569380, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::GetUsedObjectGuid)},
    {0x572390, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::SetUsedServiceId)},
    {0x569400, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::GetUsedServiceId)},
    {0x55efb0, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::AddUsedObjectGuid)},
    {0x56ff40, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::GetUsedObjectGuids)},
    {0x55f020, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::AddUsedServiceId)},
    {0x570010, MethodAddress(&cTSLuaBusinessInfo::cTSLuaCustomerData::GetUsedServiceIds)},
    {0x55fc70, Address(&cTSLuaBusinessInfo::cTSLuaCustomerData::RefuseNew)},
    {0x562f10, MethodAddress(&cTSLuaBusinessInfo::cTSLuaEmployeeData::GetId)},
    {0x5696a0, MethodAddress(&cTSLuaBusinessInfo::cTSLuaEmployeeData::GetWageLevel)},
    {0x572560, MethodAddress(&cTSLuaBusinessInfo::cTSLuaEmployeeData::SetWageLevel)},
    {0x562850, MethodAddress(&cTSLuaBusinessInfo::cTSLuaEmployeeData::GetFairWage)},
    {0x570850, MethodAddress(&cTSLuaBusinessInfo::cTSLuaEmployeeData::SetFairWage)},
    {0x55fc90, Address(&cTSLuaBusinessInfo::cTSLuaEmployeeData::RefuseNew)},
    {0x55ec90, MethodAddress(&cTSLuaInventory::AddToken)},
    {0x55ee10, MethodAddress(&cTSLuaInventory::AddTokenWithCategory)},
    {0x56fea0, MethodAddress(&cTSLuaInventory::RemoveTokensOfGuid)},
    {0x56fe90, MethodAddress(&cTSLuaInventory::RemoveMarkedTokens)},
    {0x5679c0, MethodAddress(&cTSLuaInventory::GetTokens)},
    {0x567a80, MethodAddress(&cTSLuaInventory::GetTokensByGuid)},
    {0x567a40, MethodAddress(&cTSLuaInventory::GetTokensByFlags)},
    {0x569100, MethodAddress(&cTSLuaInventory::GetTokenAtIndex)},
    {0x55f810, MethodAddress(&cTSLuaInventory::CountAllTokens)},
    {0x55f900, MethodAddress(&cTSLuaInventory::CountTokensByGuid)},
    {0x55f890, MethodAddress(&cTSLuaInventory::CountTokensByFlags)},
    {0x560e60, MethodAddress(&cTSLuaInventory::FindToken)},
    {0x55f6c0, MethodAddress(&cTSLuaInventory::CopyToken)},
    {0x55f5c0, MethodAddress(&cTSLuaInventory::CopyCountedToken)},
    {0x568f30, MethodAddress(&cTSLuaInventory::GetTokenArchiveGuids)},
    {0x5679f0, MethodAddress(&cTSLuaInventory::GetTokensByCategory)},
    {0x561c70, MethodAddress(&cTSLuaInventory::GetCountedTokens)},
    {0x561ce0, MethodAddress(&cTSLuaInventory::GetCountedTokensByGuid)},
    {0x561ca0, MethodAddress(&cTSLuaInventory::GetCountedTokensByFlags)},
    {0x560bd0, MethodAddress(&cTSLuaInventory::CreateTokenFromObject)},
    {0x560560, MethodAddress(&cTSLuaInventory::CreateObjectFromToken)},
    {0x55fd30, Address(&CreateObject<cTSLuaInventory>)},
    {0x562b30, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::GetGuid)},
    {0x5629a0, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::GetFlags)},
    {0x570910, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::SetFlag)},
    {0x573180, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::TestFlag)},
    {0x55f480, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::ClearFlag)},
    {0x561710, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::GetCategory)},
    {0x570820, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::SetCategory)},
    {0x55f7d0, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::CountProperties)},
    {0x55f4b0, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::ClearProperties)},
    {0x571500, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::SetProperty)},
    {0x567090, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::GetProperty)},
    {0x56d190, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::PushProperty)},
    {0x56cdf0, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::PopProperty)},
    {0x566fc0, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::GetProperties)},
    {0x571400, MethodAddress(&cTSLuaInventory::cTSLuaInventoryToken::SetProperties)},
    {0x55fdb0, Address(&cTSLuaInventory::cTSLuaInventoryToken::RefuseNew)},

    {0x572720, Address(&nUI::ShowTextNotification)},
    {0x560c30, Address(&nUI::DebugTNS)},
    {0x56b0e0, Address(&nUI::InvalidateSimThumbnail)},
    {0x56cb80, Address(&nUI::OpenProgressDialog)},
    {0x55f500, Address(&nUI::CloseProgressDialog)},
    {0x572600, Address(&nUI::ShowProgressDialogControl)},
    {0x5737d0, Address(&nUI::UpdateSimChooserUI)},
    {0x55e9a0, Address(&nUI::AddActionString)},
    {0x5738a0, Address(&nUI::UpdateSkewerAndPortrait)},
    {0x5646a0, Address(&nWorld::GetMinX)},
    {0x564310, Address(&nWorld::GetMaxX)},
    {0x564720, Address(&nWorld::GetMinY)},
    {0x564390, Address(&nWorld::GetMaxY)},
    {0x563d40, Address(&nWorld::GetLotSizeX)},
    {0x563dc0, Address(&nWorld::GetLotSizeY)},
    {0x56b8c0, Address(&nWorld::IsOnLot)},
    {0x569f90, Address(&nWorld::HasSolidFloor)},
    {0x56a0b0, Address(&nWorld::HasSolidGround)},
    {0x569e90, Address(&nWorld::HasRoof)},
    {0x56b990, Address(&nWorld::IsOutsideForWeather)},
    {0x56b690, Address(&nWorld::IsLocked)},
    {0x569e10, Address(&nWorld::HasDriveway)},
    {0x56a1d0, Address(&nWorld::HasStage)},
    {0x56a260, Address(&nWorld::HasStageAny)},
    {0x56b5a0, Address(&nWorld::IsLoadBearing)},
    {0x5645a0, Address(&nWorld::GetMinTileX)},
    {0x564620, Address(&nWorld::GetMinTileY)},
    {0x564210, Address(&nWorld::GetMaxTileX)},
    {0x564290, Address(&nWorld::GetMaxTileY)},
    {0x565870, Address(&nWorld::GetNumTilesX)},
    {0x5658f0, Address(&nWorld::GetNumTilesY)},
    {0x564520, Address(&nWorld::GetMinLevel)},
    {0x564190, Address(&nWorld::GetMaxLevel)},
    {0x565590, Address(&nWorld::GetNumLevels)},
    {0x566230, Address(&nWorld::GetObjectTile)},
    {0x5662f0, Address(&nWorld::GetObjectTiles)},
    {0x566030, Address(&nWorld::GetObjectLocation)},
    {0x5666e0, Address(&nWorld::GetObjectsOnTile)},
    {0x560c60, Address(&nWorld::FindLocationForObject)},
    {0x568af0, Address(&nWorld::GetTerrainElevationForObject)},
    {0x568bf0, Address(&nWorld::GetTerrainElevationForXY)},
    {0x5699a0, Address(&nWorld::GetWaterElevationForObject)},
    {0x569aa0, Address(&nWorld::GetWaterElevationForXY)},
    {0x56c480, Address(&nWorld::MoveObjectToLocation)},
    {0x56ba70, Address(&nWorld::IsPoolOnTile)},
    {0x56be30, Address(&nWorld::IsWaterOnTile)},
    {0x56b3a0, Address(&nWorld::IsDeckOnTile)},
    {0x56bdb0, Address(&nWorld::IsWaterOnEntireTile)},
    {0x567c90, Address(&nWorld::GetSnowAccumulationLevelOnTile)},
    {0x569840, Address(&nWorld::IsWallBetweenPoints)},
    {0x563200, Address(&nWorld::IsBeachLocation)},
    {0x570b20, Address(&nWorld::SetLotImposterDirty)},
    {0x56c5f0, Address(&nWorld::MoveObjectToWallLocation)},
    {0x55f270, Address(&nWorld::CanMoveObjectToLocation)},
    {0x5674b0, Address(&nWorld::GetRoomOnSideOfWall)},
    {0x565970, Address(&nWorld::GetNumWallSections)},
    {0x568cb0, Address(&nWorld::GetTileOnSideOfWall)},
    {0x5668d0, Address(&nWorld::GetOrientationAwayFromWallSide)},
    {0x5673c0, Address(&nWorld::GetRoomAtLocation)},
    {0x563650, Address(&nWorld::GetLoadBearingRoomAtLocation)},
    {0x563740, Address(&nWorld::IsLoadWallBetweenPoints)},
    {0x560220, Address(&nTSSimulatorLua::CreateObject<cTSLuaObjectManager>)},
    {0x565dc0, MethodAddress(&cTSLuaObjectManager::GetObjectIdFromGuid)},
    {0x566c20, MethodAddress(&cTSLuaObjectManager::GetPersonIdFromGuid)},
    {0x565cc0, MethodAddress(&cTSLuaObjectManager::GetGuidOfObject)},
    {0x565ec0, MethodAddress(&cTSLuaObjectManager::GetObjectIds)},
    {0x564ab0, MethodAddress(&cTSLuaObjectManager::GetNeighborIds)},
    {0x566d30, MethodAddress(&cTSLuaObjectManager::GetPersonIds)},
    {0x573a40, MethodAddress(&cTSLuaObjectManager::IsObject)},
    {0x5739e0, MethodAddress(&cTSLuaObjectManager::IsNeighbor)},
    {0x5625a0, MethodAddress(&cTSLuaObjectManager::GetDistance)},
    {0x5623f0, MethodAddress(&cTSLuaObjectManager::GetDirection)},
    {0x569700, MethodAddress(&cTSLuaObjectManager::IsWallBetween)},
    {0x565be0, MethodAddress(&cTSLuaObjectManager::GetDefinitionGuids)},
    {0x56bd60, MethodAddress(&cTSLuaObjectManager::IsDefinition)},
    {0x5603b0, MethodAddress(&cTSLuaObjectManager::Create)},
    {0x56fd50, MethodAddress(&cTSLuaObjectManager::Remove)},
    {0x5651c0, MethodAddress(&cTSLuaObjectManager::GetRelatedNeighborIds)},
    {0x563580, MethodAddress(&cTSLuaObjectManager::GetLoadBearingRoom)},
    {0x574700, Address(&nTSSimulatorLua::nDataAccess::SetPersonData)},
    {0x573f20, Address(&nTSSimulatorLua::nDataAccess::GetPersonData)},
    {0x574810, Address(&nTSSimulatorLua::nDataAccess::SetPersonMotive)},
    {0x574040, Address(&nTSSimulatorLua::nDataAccess::GetPersonMotive)},
    {0x5743d0, Address(&nTSSimulatorLua::nDataAccess::SetNeighborPersonData)},
    {0x573ac0, Address(&nTSSimulatorLua::nDataAccess::GetNeighborPersonData)},
    {0x574520, Address(&nTSSimulatorLua::nDataAccess::SetObjectData)},
    {0x573c20, Address(&nTSSimulatorLua::nDataAccess::GetObjectData)},
    {0x573d90, Address(&nTSSimulatorLua::nDataAccess::GetObjectIdInSlot)},
    {0x574460, Address(&nTSSimulatorLua::nDataAccess::SetObjectAttribute)},
    {0x573b60, Address(&nTSSimulatorLua::nDataAccess::GetObjectAttribute)},
    {0x574640, Address(&nTSSimulatorLua::nDataAccess::SetObjectSemiAttribute)},
    {0x573e60, Address(&nTSSimulatorLua::nDataAccess::GetObjectSemiAttribute)},
    {0x5745b0, Address(&nTSSimulatorLua::nDataAccess::SetObjectDefinitionField)},
    {0x573cc0, Address(&nTSSimulatorLua::nDataAccess::GetObjectDefinitionField)},
    {0x561640, Address(&nTSSimulatorLua::nDataAccess::GetCatalogName)},
    {0x561570, Address(&nTSSimulatorLua::nDataAccess::GetCatalogDescription)},
    {0x564a20, Address(&nTSSimulatorLua::nDataAccess::GetNeighborData)},
    {0x564bf0, Address(&nTSSimulatorLua::nDataAccess::GetNeighborRelationship)},
    {0x570fe0, Address(&nTSSimulatorLua::nDataAccess::SetNeighborRelationship)},
    {0x564110, Address(&nTSSimulatorLua::nDataAccess::GetMasterSelector)},
    {0x561750, Address(&nTSSimulatorLua::nDataAccess::GetConstant)},
    {0x565330, Address(&nTSSimulatorLua::nDataAccess::GetNumConstants)},
    {0x561980, Address(&nTSSimulatorLua::nDataAccess::GetConstantWithGuid)},
    {0x565420, Address(&nTSSimulatorLua::nDataAccess::GetNumConstantsWithGuid)},
    {0x561ae0, Address(&nTSSimulatorLua::nDataAccess::GetConstantsTableByGuid)},
    {0x567940, Address(&nTSSimulatorLua::nDataAccess::GetSimulatorGlobal)},
    {0x571c90, Address(&nTSSimulatorLua::nDataAccess::SetSimulatorGlobal)},
    {0x566100, Address(&nTSSimulatorLua::nDataAccess::GetObjectName)},
    {0x565a00, Address(&nTSSimulatorLua::nDataAccess::GetNumObjectArrays)},
    {0x565a80, Address(&nTSSimulatorLua::nDataAccess::GetObjectArrayCopy)},
    {0x571170, Address(&nTSSimulatorLua::nDataAccess::SetObjectArray)},
    {0x56cc80, Address(&nTSSimulatorLua::nDataAccess::OverrideTreeTable)},
    {0x565d40, Address(&nTSSimulatorLua::nDataAccess::GetObjectGroupID)},
    {0x562100, Address(&nTSSimulatorLua::nDataAccess::GetCustomStationNames)},
    {0x572af0, Address(&nTSSimulatorLua::nDataAccess::StartSound)},
    {0x571ba0, Address(&nTSSimulatorLua::nCommands::SetScriptReturnValue)},
    {0x567d70, Address(&nTSSimulatorLua::nCommands::GetStackObjectId)},
    {0x567720, Address(&nTSSimulatorLua::nCommands::GetRunningObjectId)},
    {0x567760, Address(&nTSSimulatorLua::nCommands::GetRunningOnObjectId)},
    {0x570760, Address(&nTSSimulatorLua::nCommands::SetCacheable)},
    {0x570790, Address(&nTSSimulatorLua::nCommands::SetCacheableTemps)},
    {0x570140, Address(&nTSSimulatorLua::nCommands::RunTree)},
    {0x570240, Address(&nTSSimulatorLua::nCommands::RunTreeWithGuid)},
    {0x56c880, Address(&nTSSimulatorLua::nCommands::MultiplyAdValues)},
    {0x56c010, Address(&nTSSimulatorLua::nCommands::KissingPointsUnlock)},
    {0x56beb0, Address(&nTSSimulatorLua::nCommands::KissingPointsNumLeft)},
    {0x574950, Address(&nTSSimulatorLua::nCommands::SetLocal)},
    {0x574190, Address(&nTSSimulatorLua::nCommands::GetLocal)},
    {0x5749d0, Address(&nTSSimulatorLua::nCommands::SetTemp)},
    {0x5742b0, Address(&nTSSimulatorLua::nCommands::GetTemp)},
    {0x574a40, Address(&nTSSimulatorLua::nCommands::SetTreeParameter)},
    {0x574330, Address(&nTSSimulatorLua::nCommands::GetTreeParameter)},
    {0x574220, Address(&nTSSimulatorLua::nCommands::GetPrimitiveParameter)},
    {0x56caa0, Address(&nTSSimulatorLua::nCommands::ObjectError)},
    {0x56c9e0, Address(&nTSSimulatorLua::nCommands::ObjectAssert)},
};

using RegisterClassFn = void(__cdecl *)(lua_State *, lua_CFunction, const char *, const ClassMember *, uint32_t);
using RegisterLibraryFn = void(__cdecl *)(lua_State *, const char *, const LibraryFunction *, uint32_t);

lua_State *gState = nullptr;
std::vector<const void *> gLibrary; // the global C functions of a new interpreter: the Lua library's own

// Registrations go to this interpreter now.
void Use(const Interpreter &lua)
{
    const difftest::NotCounted quiet;
    gState = lua.L;
    gLibrary.clear();
    lua_pushnil(lua.L);
    while (lua_next(lua.L, LUA_GLOBALSINDEX)) {
        if (const lua_CFunction function = lua_tocfunction(lua.L, -1)) gLibrary.push_back(reinterpret_cast<const void *>(function));
        lua_settop(lua.L, -2);
    }
}

// The functions of the shipped game that do nothing share one body (0x6c6b0) with all others that return 0; ours are one of
// our own.
std::string Registered(const void *code)
{
    const std::string known = FunctionName(code); // the interpreter's own
    if (known.rfind("0x", 0) == 0) return known;
    if (code == reinterpret_cast<const void *>(&LogArguments)) return "log";
    if (std::find(gLibrary.begin(), gLibrary.end(), code) != gLibrary.end()) return known;
    const std::string name = CodeName(code, kRegistered);
    if (gSide == Side::Original) return name == "function 6c6b0" ? "does nothing" : name;
    if (name != "test function") return name;
    // One of ours: it leaves the stack alone and answers no result.
    const int top = lua_gettop(gState);
    const int results = reinterpret_cast<lua_CFunction>(const_cast<void *>(code))(gState);
    return results == 0 && lua_gettop(gState) == top ? "does nothing" : "does something";
}

void __cdecl StandRegisterClass(lua_State *state, lua_CFunction constructor, const char *name, const ClassMember *members, uint32_t count)
{
    const difftest::NotCounted quiet;
    Log("class %s, state %d, %u members, new %s", name, state == gState, count, Registered(reinterpret_cast<const void *>(constructor)).c_str());
    for (uint32_t i = 0; i < count; ++i) {
        const ClassMember &member = members[i];
        if (member.kind == ClassMember::kMethod || member.kind == ClassMember::kFunction)
            Log("  %s %d %s", member.name, member.kind, Registered(reinterpret_cast<const void *>(member.function)).c_str());
        else
            Log("  %s %d %x", member.name, member.kind, member.unsignedNumber);
    }
}
void __cdecl StandRegisterLibrary(lua_State *state, const char *name, const LibraryFunction *functions, uint32_t count)
{
    const difftest::NotCounted quiet;
    Log("library %s, state %d", name, state == gState);
    for (uint32_t i = 0; i < count; ++i)
        Log("  %s %s", functions[i].name, Registered(reinterpret_cast<const void *>(functions[i].function)).c_str());
}

struct Recorders {
    shape::StandIn classes{0xb659c0, static_cast<RegisterClassFn>(&nTSLua::RegisterLuaClass), &StandRegisterClass};
    shape::StandIn libraries{0xb65c70, static_cast<RegisterLibraryFn>(&nTSLua::RegisterLibrary), &StandRegisterLibrary};
};

// The interpreter's global functions, by name.
void LogGlobalFunctions(const Interpreter &lua)
{
    std::vector<std::string> lines;
    lua_pushnil(lua.L);
    while (lua_next(lua.L, LUA_GLOBALSINDEX)) {
        std::string line = std::string(lua_tostring(lua.L, -2)) + " ";
        line += lua_type(lua.L, -1) == LUA_TFUNCTION ? Registered(reinterpret_cast<const void *>(lua_tocfunction(lua.L, -1))) : ValueAt(lua.L, -1);
        lines.push_back(line);
        lua_settop(lua.L, -2);
    }
    std::sort(lines.begin(), lines.end());
    for (const std::string &line : lines) Log("global %s", line.c_str());
}

using RegisterFn = bool(__cdecl *)(cIGZLua5Thread *);
using RegisterStateFn = void(__cdecl *)(lua_State *);

DIFF_TEST(SimulatorLua_RegisterLibrary, 0x56e280)
{
    World world(ctx);
    const Recorders recorders;
    Compare(world, "simulator library", [&](World &) {
        const RegisterFn library = OfSide<RegisterFn>(0x56e280, &nTSSimulatorLua::RegisterSimulatorLibrary);
        Interpreter lua;
        Use(lua);
        Log("no thread %d", library(nullptr));
        Log("answers %d", library(lua.main));
        lua.Stack("stack");
        LogGlobalFunctions(lua);
        Log("again %d", library(lua.main));
    });
}

DIFF_TEST(SimulatorLua_RegisterCommands, 0x56f980)
{
    World world(ctx);
    Compare(world, "tree script commands", [&](World &) {
        const RegisterFn commands = OfSide<RegisterFn>(0x56f980, &nTSSimulatorLua::RegisterLuaCommands);
        Interpreter lua;
        Use(lua);
        Log("no thread %d", commands(nullptr));
        Log("answers %d", commands(lua.main));
        lua.Stack("stack");
        LogGlobalFunctions(lua);
    });
}

DIFF_TEST(SimulatorLua_RegisterClassGroups, 0x56d210)
{
    World world(ctx);
    const Recorders recorders;
    Compare(world, "class groups", [&](World &) {
        Interpreter lua;
        Use(lua);
        for (int i = 0; i < 2; ++i) { // (the tables are made once)
            OfSide<RegisterStateFn>(0x56d210, &nTSSimulatorLua::RegisterBusinessClasses)(lua.L);
            OfSide<RegisterStateFn>(0x56d940, &nTSSimulatorLua::RegisterInventoryClasses)(lua.L);
            OfSide<RegisterStateFn>(0x56df20, &nTSSimulatorLua::RegisterObjectManagerClass)(lua.L);
        }
    });
}

// ---- classes and libraries ----

// Leaves the precision each call ran at out of the comparison (narrowed: the top of the file). What is left at the end of the
// scenario is still compared.
struct PrecisionNotCompared {
    ~PrecisionNotCompared()
    {
        const difftest::NotCounted quiet;
        std::erase_if(gLog, [](const std::string &line) { return line.rfind("precision ", 0) == 0; });
    }
};

// An object scripts hold.
struct Thing : nTSLua::cTSLuaObject {
    bool Init(lua_State *) override { return true; }
    bool Shutdown(lua_State *state) override
    {
        const difftest::NotCounted quiet;
        Log("Shutdown, state %d, count %u", state == gState, mRefCount);
        return true;
    }
    int value = 0;
};
Thing *gThing = nullptr;

// Things.new(...): an instance holding gThing, as the constructors of the simulator's classes make one.
int __cdecl NewThing(lua_State *state)
{
    const difftest::NotCounted quiet;
    Log("new %s", StackOf(state).c_str());
    gThing->AddRef();
    lua_settop(state, 0);
    *static_cast<nTSLua::cTSLuaObject **>(lua_newuserdata(state, 4)) = gThing;
    lua_pushstring(state, "Things");
    lua_gettable(state, LUA_GLOBALSINDEX);
    lua_getmetatable(state, -1);
    lua_setmetatable(state, 1);
    lua_settop(state, 1);
    return 1;
}
int __fastcall ThingMethod(nTSLua::cTSLuaObject *object, void *, lua_State *state)
{
    const difftest::NotCounted quiet;
    Log("method: of it %d, %s", object == gThing, StackOf(state).c_str());
    lua_pushnumber(state, 12);
    lua_pushstring(state, "answer");
    return 2;
}
int __cdecl ThingFunction(lua_State *state)
{
    const difftest::NotCounted quiet;
    Log("function: %s", StackOf(state).c_str());
    return 0;
}

const ClassMember *Members(uint32_t &count)
{
    static ClassMember members[] = {
        {"method", reinterpret_cast<nTSLua::ObjectMethod>(&ThingMethod)},
        {"call", &ThingFunction},
        {"small", 7u},
        {"huge", 0xfffffff0u},
        {"least", int32_t(0x80000000)},
        {"minus", -7},
        {"half", 0.5f},
        {"tenth", 0.1f},
        {"yes", true},
        {"no", false},
        {"skipped", 1u},
        {"small", 8u}, // the later wins
    };
    members[10].kind = static_cast<ClassMember::Kind>(6);
    count = uint32_t(std::size(members));
    return members;
}

struct ThingClass {
    explicit ThingClass(const Interpreter &lua)
    {
        Use(lua);
        thing = new Thing;
        thing->AddRef();
        gThing = thing;
        uint32_t count;
        const ClassMember *const members = Members(count);
        OfSide<RegisterClassFn>(0xb659c0, static_cast<RegisterClassFn>(&nTSLua::RegisterLuaClass))(lua.L, &NewThing, "Things", members, count);
        lua.Stack("registered");
    }
    ~ThingClass()
    {
        Log("thing's count %u", thing->Release());
        gThing = nullptr;
    }
    Thing *thing;
};

DIFF_TEST(TSLua_RegisterClass, 0xb659c0)
{
    World world(ctx);
    Compare(world, "class", [&](World &) {
        const PrecisionNotCompared narrowed;
        Interpreter lua;
        ThingClass things(lua);
        lua.Run("log(Things.small, Things.huge, Things.least, Things.minus, Things.half, Things.tenth, Things.yes, Things.no, rawget(Things, 'skipped'))");
        lua.Run("log(Things.missing)"); // an error: the class is its own metatable's __index
        lua.Run("log(type(Things.method), Things.call, Things.new, getmetatable(Things) == Things)");
        // The metatable itself, under the lock.
        lua.main->PushString("Things");
        lua.main->GetTable(LUA_GLOBALSINDEX);
        lua.main->GetMetatable(1);
        for (const char *key : {"__metatable", "__index", "__gc", "__tostring", "__newindex", "new"}) {
            lua.main->PushString(key);
            lua.main->RawGet(2);
            Log("%s: the class %d, %s %s", key, lua.main->RawEqual(-1, 1), lua.main->TypeName(lua.main->Type(-1)),
                lua.main->Type(-1) == LUA_TFUNCTION ? CodeName(reinterpret_cast<const void *>(lua.main->ToCFunction(-1)), kReplaced).c_str() : "");
            lua.main->Pop(1);
        }
        lua.main->SetTop(0);
        // Registered again, the class is a new table.
        lua.Run("old = Things");
        uint32_t count;
        const ClassMember *const members = Members(count);
        OfSide<RegisterClassFn>(0xb659c0, static_cast<RegisterClassFn>(&nTSLua::RegisterLuaClass))(lua.L, &NewThing, "Things", members, 1);
        lua.Run("log(old == Things, type(Things.method), rawget(Things, 'small'))");
        OfSide<RegisterClassFn>(0xb659c0, static_cast<RegisterClassFn>(&nTSLua::RegisterLuaClass))(lua.L, &NewThing, "Empty", nullptr, 0);
        lua.Run("log(rawget(Empty, 'small'), Empty.new)");
    });
}

DIFF_TEST(TSLua_Methods, 0xb65d30)
{
    World world(ctx);
    Compare(world, "instances", [&](World &) {
        const PrecisionNotCompared narrowed;
        Interpreter lua;
        const ThingClass things(lua);
        lua.Run("thing = Things.new(1, 'two') log(thing:method()) log(thing:method(3, nil, 'four'))");
        lua.Run("log(thing.method(thing, 5)) log('[' .. tostring(thing) .. ']', thing.small)");
        lua.Run("thing.call(6) Things.new()");
        Log("thing's count %u", things.thing->mRefCount);
        lua.lua5->SetGCThreshold(0); // collects the second
        Log("thing's count %u", things.thing->mRefCount);
        lua.Run("thing = nil");
        lua.lua5->SetGCThreshold(0);
        Log("thing's count %u", things.thing->mRefCount);
        lua.lua5->SetGCThreshold(100000);
        lua.Run("last = Things.new()"); // collected when the interpreter closes, before the thing goes
        lua.lua5->Close();
    });
    Compare(world, "not an instance", [&](World &) {
        const PrecisionNotCompared narrowed;
        Interpreter lua(0x3e, false);
        lua.lua5->SetErrorHandler([](cIGZLua5Thread *, int32_t error, const char *message) { Log("error %d, a text %d", error, message && *message); }, false);
        const ThingClass things(lua);
        for (const char *script : {"Things.method()", "Things.method(1)", "Things:method()", "Things.method('text', thing)"})
            Log("DoString %d", lua.main->DoString(script)), lua.main->SetTop(0);
    });
    Compare(world, "called directly", [&](World &) {
        const PrecisionNotCompared narrowed;
        Interpreter lua;
        const ThingClass things(lua);
        lua.main->PushNumber(1);
        *static_cast<nTSLua::cTSLuaObject **>(lua.main->NewUserData(4)) = things.thing;
        using ObjectAtFn = nTSLua::cTSLuaObject *(__cdecl *)(lua_State *, int32_t);
        for (const int index : {2, -1})
            Log("ObjectAt(%d): it %d", index, OfSide<ObjectAtFn>(0xb65890, &nTSLua::ObjectAt)(lua.L, index) == things.thing);
        Log("DescribeObject %d %s", OfSide<lua_CFunction>(0xb659a0, &nTSLua::DescribeObject)(lua.L), StackOf(lua.L).c_str());
        lua.main->SetTop(2);
        lua.main->Remove(1);
        things.thing->AddRef();
        Log("CollectObject %d, count %u, %s", OfSide<lua_CFunction>(0xb65970, &nTSLua::CollectObject)(lua.L), things.thing->mRefCount, StackOf(lua.L).c_str());
    });
}

DIFF_TEST(TSLua_RegisterLibrary, 0xb65c70)
{
    World world(ctx);
    Compare(world, "library", [&](World &) {
        const PrecisionNotCompared narrowed;
        const LibraryFunction functions[] = {{"first", &ThingFunction}, {"second", &LogArguments}, {"first", &LogArguments}};
        const auto library = OfSide<RegisterLibraryFn>(0xb65c70, static_cast<RegisterLibraryFn>(&nTSLua::RegisterLibrary));
        Interpreter lua;
        library(lua.L, "nTools", functions, 3);
        lua.Stack("registered");
        lua.Run("nTools.first(1) nTools.second(2)");
        library(lua.L, "nTools", functions, 1); // a new table
        lua.Run("nTools.first(1) log(nTools.second)");
        library(lua.L, "nNothing", nullptr, 0);
        lua.Run("log(nNothing, nNothing.first)");
    });
    Compare(world, "removing", [&](World &) {
        using UnregisterFn = void(__cdecl *)(cIGZLua5Thread *, const char *, int32_t);
        const auto unregister = OfSide<UnregisterFn>(0xb64460, &nTSLua::LuaUnregister);
        Interpreter lua;
        lua.Run("value = 1 tools = {hammer = 1, saw = 2}");
        for (const char *name : {"value", "value", "nothing", "string"}) unregister(lua.main, name, LUA_GLOBALSINDEX);
        lua.main->PushString("tools");
        lua.main->GetTable(LUA_GLOBALSINDEX);
        unregister(lua.main, "saw", 1);
        lua.Stack("stack");
        lua.Run("log(value, string, tools.hammer, tools.saw)");
    });
}

// ---- script resources ----

using LoadScriptFn = bool(__cdecl *)(const cGZPersistResourceKey &, cIGZPersistDBSegment *, cIGZLua5Thread *, cIGZString *);

DIFF_TEST(TSLua_LoadScriptResource, 0xb64280)
{
    World world(ctx);
    ScriptResources resources(ctx);
    const std::string longScript = "log('start') --" + std::string(2000, '-') + "\nlog('end')";
    const std::string exactly = "log('exact') --" + std::string(0x200 - 15, 'x');
    resources.Add({1, 2, 3, 0}, "short", "log('short', ...) return 1");
    resources.Add({1, 2, 4, 0}, "a script with a name longer than a small string", longScript);
    resources.Add({1, 2, 5, 0}, "exact", exactly);
    resources.Add({1, 2, 6, 0}, "empty", "");
    resources.Add({1, 2, 7, 0}, "wrong", "this is not Lua");
    resources.Add({1, 2, 8, 0}, "", "log('no name')");
    resources.Add({1, 2, 9, 0}, "no stream", "log('never')");
    resources.streamless = 9;
    Compare(world, "script resources", [&](World &) {
        const auto load = OfSide<LoadScriptFn>(0xb64280, &nTSLua::LoadScriptResource);
        Interpreter lua;
        resources.Begin();
        for (const bool fromSegment : {true, false}) {
            for (uint32_t instance = 2; instance < 10; ++instance) {
                for (const bool named : {true, false}) {
                    const cGZPersistResourceKey key{1, 2, instance, 0};
                    cRZString name("before");
                    const bool loaded = load(key, fromSegment ? resources.Segment() : nullptr, lua.main, named ? &name : nullptr);
                    Log("%x: %d '%s' %s", instance, loaded, name.ToChar(), StackOf(lua.L).c_str());
                    if (loaded) Log("runs %d", lua.main->PCall(0, 0, 0, true));
                    lua.main->SetTop(0);
                }
            }
        }
        resources.LogOpen();
    });
}

DIFF_TEST(TSLua_ReadRecordChunk, 0xb64410)
{
    World world(ctx);
    ScriptResources resources(ctx);
    Compare(world, "chunks", [&](World &) {
        resources.Begin();
        for (const uint32_t size : {0u, 1u, 0x1ffu, 0x200u, 0x201u, 0x400u, 0x7a5u}) {
            struct Reader {
                void *record;
                char buffer[0x200];
            } reader;
            std::memset(reader.buffer, '.', sizeof reader.buffer);
            Record record(resources, "", std::string(size, 'a'), false);
            for (uint32_t i = 0; i < size; ++i) record.data[i] = char('a' + i % 23);
            reader.record = &record;
            const auto read = OfSide<lua_Chunkreader>(0xb64410, &nTSLua::ReadRecordChunk);
            for (;;) {
                size_t length = 0xdead;
                const char *const chunk = read(nullptr, &reader, &length);
                Log("%u: %s of %x: '%.*s'", size, !chunk ? "nothing" : chunk == reader.buffer ? "the buffer" : "elsewhere", unsigned(length),
                    chunk ? int(length) : 0, chunk ? chunk : "");
                if (!chunk) break;
            }
        }
    });
}

} // namespace
