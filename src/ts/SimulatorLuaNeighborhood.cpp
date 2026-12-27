#include "ts/SimulatorLuaNeighborhood.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "sg/cITSSGSystem.h"
#include "simantics/ServiceRefVector.h"
#include "ts/SimulatorLuaHelpers.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSaveLotController.h" // lotsave::LotGridDistance
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <vector>

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua {

namespace {

constexpr int32_t kDefinitionFieldCount = 0x6c;

constexpr uint32_t kApartmentHouseLotType = 8;
constexpr uint32_t kApartmentLotType = 9;
constexpr uint32_t kWitchLotType = 10;

// The simulator's globals.
constexpr int32_t kGlobalCurrentLot = 10;
constexpr int16_t kGlobalLotClassFlag = 0x3b;

// The object whose constants tune the class of a lot.
constexpr uint32_t kLotClassTuningGuid = 0xcca243b;
constexpr uint32_t kLotClassTuningTable = 0x101b;

// Person data, and what is in it.
constexpr uint32_t kPersonDataType = 0x20;
constexpr uint32_t kPersonDataFamily = 0x3d;
constexpr uint32_t kPersonDataFlags = 0x54;
constexpr int16_t kPersonTypeOfLot = 0;
constexpr int16_t kPersonTypeApartmentResident = 8;
constexpr uint32_t kPersonFlagRoommate = 1u << 11;

// The door of an apartment: an object of this type and function, which keeps in its attributes who lives behind it.
constexpr uint32_t kAttributeObjectType = 0x3b;
constexpr int16_t kObjectTypeApartmentDoor = 0x1a;
constexpr uint32_t kDefinitionFunctionField = 0x4b;
constexpr int32_t kFunctionApartmentDoor = 0xcc;
constexpr uint32_t kDoorFamilyWord = 0xd;
constexpr uint32_t kDoorNeighborWord = 0xf;
constexpr int16_t kDoorWordCount = 0x10;

const char kUnknownKind[] = "unknown";

cITSPerson *PersonArgument(cIGZLua5Thread *thread) { return FindPerson(thread->ToUnsigned(1)); }

bool IsRoommateOfLot(cITSPerson *person) { return (person->GetPersonData(kPersonDataFlags, 1) & kPersonFlagRoommate) != 0; }

bool IsOnApartmentLot()
{
    cITSLotInfo *const lot = GameState()->GetCurrentLotInfo();
    if (!lot) return false; // DEVIATION(ub-fix): 0x56b264, 0x574c78 the original asks the missing lot for its type
    const uint32_t type = BaseInfo(lot)->GetLotType();
    return type == kApartmentHouseLotType || type == kApartmentLotType;
}

int PushLotIds(lua_State *state, cITSNeighborhood *neighborhood)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t key = 0;
    for (auto *lot = static_cast<cITSLotInfo *>(neighborhood->RewindLots()); lot;
         lot = static_cast<cITSLotInfo *>(neighborhood->NextLot()))
        SetNumber(thread, table, ++key, lot->GetLotNumber());
    return 1;
}

int PushAllLotIds(lua_State *state, cITSNeighborhoodGroupData *group)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t key = 0;
    for (auto *lot = reinterpret_cast<cITSLotInfo *>(group->BeginIteration()); lot;
         lot = reinterpret_cast<cITSLotInfo *>(group->Next()))
        SetNumber(thread, table, ++key, lot->GetLotNumber());
    return 1;
}

// The number of the neighbourhood the lot named by the first argument is in.
int PushNeighborhoodOfLot(lua_State *state, cITSNeighborhoodGroupData *group)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t lotId = thread->ToInteger(1);
    auto *const neighborhood = static_cast<cITSNeighborhood *>(group->GetByKey(lotId));
    auto *const info = neighborhood ? static_cast<cITSNeighborhoodInfo *>(neighborhood->GetOwner()) : nullptr;
    LuaAssert(thread, info != nullptr, kNoNeighborhoodForLot, lotId);
    thread->PushNumber(info->GetNumber());
    return 1;
}

cITSNeighborhoodInfo *FindNeighborhoodInfo(uint32_t number)
{
    auto *const manager = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
    return static_cast<cITSNeighborhoodInfo *>(manager->GetById(number));
}

cITSNeighborhood *FindNeighborhood(cITSNeighborhoodInfo *info)
{
    return static_cast<cITSNeighborhood *>(NeighborhoodGroup()->GetById(info->AsPersistResource()->GetGroup()));
}

int32_t LotClassTuning(int32_t index, int16_t fallback)
{
    LookupObjectBconValue(kLotClassTuningGuid, kLotClassTuningTable, index, &fallback);
    return fallback;
}

// A text of the witches' lots, as the game writes it for a lot's name.
cRZString WitchLotName(uint16_t entry)
{
    constexpr uint16_t kTable = 0xdf;
    constexpr uint32_t kGroup = 0x7f3a262a;
    cTSString format;
    format.Construct(kTable, entry, kGroup, cTSString::kStringTableType);
    cRZString name;
    name.Sprintf(format.mString.ToChar());
    return name;
}

} // namespace

bool cTSLuaObjectDefinition::Init(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = thread->ToUnsigned(1);
    auto *const selector = static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
    if (!selector) RaiseScriptError(thread, kErrorNoObjectDefinition);
    mDefinition = As<cITSObjectDefinition>(selector->GetDefinition());
    return true;
}

int cTSLuaObjectDefinition::PushDescription(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t value = 0; // a field the definition does not have repeats the one before it
    for (int32_t field = 0; field < kDefinitionFieldCount; ++field) {
        mDefinition->TryGetField(field, &value);
        SetNumber(thread, table, field + 1, value);
    }
    return 1;
}

int cTSLuaObjectDefinition::GetField(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    int32_t value = 0;
    if (!mDefinition->TryGetField(thread->ToUnsigned(1), &value)) RaiseScriptError(thread, kErrorBadDefinitionField);
    thread->PushNumber(value);
    return 1;
}

bool cTSLuaLightingManager::Init(lua_State *)
{
    auto *const sceneGraph = CachedService<nTSSG::cITSSGSystem, ts2_rva_10cc458, 0x9a353ce8, 0xfa353cdb>();
    mLighting = static_cast<nTSSG::cILightingManager *>(sceneGraph->GetLightingManager());
    return true;
}

int cTSLuaLightingManager::SetPlacementRoomLightPercent(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto placementRoom = static_cast<int16_t>(thread->ToUnsigned(1));
    const auto percent = static_cast<uint16_t>(thread->ToUnsigned(2));
    // The rooms objects are placed in are numbered apart from the rooms that are lit: a tile tells which one this is.
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    const worldmath::TileQuadrant tile = partitions->RandomTile(placementRoom, 2);
    const auto litRoom = static_cast<uint16_t>(partitions->GetRoomAtTile(&tile, 0, true));
    mLighting->SetLotValue(litRoom, percent);
    thread->PushBoolean(true);
    return 1;
}

bool cTSLuaNeighborhoodManager::Init(lua_State *)
{
    mManager = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
    mKinds["primary"] = 1;
    mKinds["university"] = 2;
    mKinds["downtown"] = 3;
    mKinds["suburb"] = 4;
    mKinds["asia"] = 5;
    mKinds["mountains"] = 6;
    mKinds["tropics"] = 7;
    return true;
}

const char *cTSLuaNeighborhoodManager::TypeName(cITSNeighborhoodInfo *info) const
{
    if (!info) return kUnknownKind;
    const uint32_t kind = info->GetKind();
    for (const auto &[name, value] : mKinds)
        if (value == kind) return name.c_str();
    return kUnknownKind;
}

int cTSLuaNeighborhoodManager::CountNeighborhoodsOfType(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const std::string type = thread->ToString(1);
    int32_t number = -1;
    if (thread->GetTop() > 1 && thread->Type(2) == LUA_TNUMBER) number = static_cast<int32_t>(thread->ToNumber(2));
    int32_t count = 0;
    if (cITSNeighborhoodInfo *const info = GameState()->GetNeighborhoodInfo()) {
        const auto found = mKinds.find(type);
        const uint32_t kind = found != mKinds.end() ? found->second : 0;
        count = mManager->CountNamed(info->GetFilePrefix()->ToChar(), static_cast<int32_t>(kind), number);
    }
    thread->PushNumber(count);
    return 1;
}

int cTSLuaNeighborhoodManager::GetCurrentNeighborhoodType(lua_State *state)
{
    ThreadOf(state)->PushString(TypeName(GameState()->GetNeighborhoodInfo()));
    return 1;
}

int cTSLuaNeighborhoodManager::GetNeighborhoodType(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushString(TypeName(static_cast<cITSNeighborhoodInfo *>(mManager->GetById(thread->ToUnsigned(1)))));
    return 1;
}

int cTSLuaNeighborhoodManager::GetNeighborhoodIds(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    cITSNeighborhoodInfo *const current = GameState()->GetNeighborhoodInfo();
    if (!current) return 1;
    const char *const prefix = current->GetFilePrefix()->ToChar();
    int32_t key = 1;
    SetNumber(thread, table, key, static_cast<cITSNeighborhoodInfo *>(mManager->GetByName(prefix))->GetNumber());
    ServiceRefVector others{};
    mManager->GetNamedList(prefix, &others);
    for (uint32_t i = 0; i < others.Size(); ++i)
        SetNumber(thread, table, ++key, static_cast<cITSNeighborhoodInfo *>(others.mFirst[i])->GetNumber());
    others.ReleaseAndFree();
    return 1;
}

int cTSLuaNeighborhoodManager::IsValidNeighborhood(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSNeighborhoodInfo *const info = FindNeighborhoodInfo(thread->ToUnsigned(1));
    thread->PushBoolean(info && FindNeighborhood(info) != nullptr);
    return 1;
}

int cTSLuaNeighborhoodManager::GetLotIdsByNeighborhood(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = thread->ToUnsigned(1);
    cITSNeighborhoodInfo *const info = FindNeighborhoodInfo(number);
    LuaAssert(thread, info != nullptr, "No neighborhood info found for id: %d", number);
    cITSNeighborhood *const neighborhood = FindNeighborhood(info);
    LuaAssert(thread, neighborhood != nullptr, "No neighborhood found for id: %d", number);
    return PushLotIds(state, neighborhood);
}

int cTSLuaNeighborhoodManager::GetLotIdsInAllNeighborhoods(lua_State *state) { return PushAllLotIds(state, NeighborhoodGroup()); }

int cTSLuaNeighborhoodManager::GetNeighborhoodIdFromLotId(lua_State *state)
{
    return PushNeighborhoodOfLot(state, NeighborhoodGroup());
}

int cTSLuaNeighborhoodManager::GetSeasonOfQuadrant(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    auto *const info = static_cast<cITSNeighborhoodInfo *>(mManager->GetById(thread->ToUnsigned(1)));
    thread->PushNumber(info ? info->GetSlotValue(thread->ToUnsigned(2)) : -1);
    return 1;
}

bool cTSLuaNeighborhood::Init(lua_State *)
{
    mNeighborhood = TSGlobals()->GetNeighborhood();
    mGroup = static_cast<cITSNeighborhoodGroupData *>(mNeighborhood->GetSecondOwner());
    return true;
}

cITSLotInfo *cTSLuaNeighborhood::LotArgument(cIGZLua5Thread *thread) const
{
    const int32_t lotId = thread->ToInteger(1);
    auto *const lot = static_cast<cITSLotInfo *>(mGroup->QueryByKey(lotId));
    LuaAssert(thread, lot != nullptr, kNoSuchLot, lotId);
    return lot;
}

int cTSLuaNeighborhood::PushConnections(lua_State *state, int32_t (cITSLotInfo::*get)(int32_t index)) const
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSLotInfo *const lot = LotArgument(thread);
    const int32_t count = lot->GetConnectionCount();
    thread->NewTable();
    const int32_t table = thread->GetTop();
    for (int32_t i = 0; i < count; ++i) SetNumber(thread, table, i, (lot->*get)(i));
    return 1;
}

int cTSLuaNeighborhood::GetLotType(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(LotArgument(thread)->GetLotType());
    return 1;
}

int cTSLuaNeighborhood::GetLotOwner(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(LotArgument(thread)->GetUnidentified4C());
    return 1;
}

int cTSLuaNeighborhood::SetLotOwner(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    LotArgument(thread)->SetUnidentified4C(thread->ToInteger(2));
    mGroup->MarkDirtyByKey(thread->ToInteger(1));
    return 0;
}

int cTSLuaNeighborhood::GetLotValue(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t lotId = thread->ToInteger(1);
    auto *const simulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
    int32_t value = 0;
    if (simulator->GetGlobal(kGlobalCurrentLot) == lotId) {
        value = simulator->GetLotValue(true);
    } else {
        LotArgument(thread);
        auto *const neighborhood = static_cast<cITSNeighborhood *>(mGroup->GetByKey(lotId));
        LuaAssert(thread, neighborhood != nullptr, kNoNeighborhoodForLot, lotId);
        uint8_t ignoredFlagA = 0;
        uint8_t ignoredFlagB = 0;
        const bool known = neighborhood->GetLotValue(lotId, &value, &ignoredFlagA, &ignoredFlagB, true) != 0;
        LuaAssert(thread, known, "Unable to get lot value for lot %d!", lotId);
    }
    thread->PushNumber(value);
    return 1;
}

int cTSLuaNeighborhood::GetLotName(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushString(static_cast<cIGZString *>(LotArgument(thread)->GetBaseName())->ToChar());
    return 1;
}

int cTSLuaNeighborhood::IsValidLot(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushBoolean(mGroup->QueryByKey(thread->ToInteger(1)) != nullptr);
    return 1;
}

int cTSLuaNeighborhood::GetLotIds(lua_State *state) { return PushLotIds(state, mNeighborhood.Get()); }

int cTSLuaNeighborhood::GetLotIdsInAllNeighborhoods(lua_State *state) { return PushAllLotIds(state, mGroup.Get()); }

int cTSLuaNeighborhood::GetNeighborhoodIdFromLotId(lua_State *state) { return PushNeighborhoodOfLot(state, mGroup.Get()); }

int cTSLuaNeighborhood::IsHobbyFlagSet(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t flag = 1u << ((thread->ToUnsigned(2) - 1) & 31);
    thread->PushBoolean((BaseInfo(LotArgument(thread))->GetExtraFlags() & flag) != 0);
    return 1;
}

int cTSLuaNeighborhood::GetApartmentLinkedFamilies(lua_State *state)
{
    return PushConnections(state, &cITSLotInfo::GetConnectionUnidentified1);
}

int cTSLuaNeighborhood::GetApartmentLinkedLots(lua_State *state)
{
    return PushConnections(state, &cITSLotInfo::GetConnectionUnidentified0);
}

int cTSLuaNeighborhood::GetApartmentLinkedControlRooms(lua_State *state)
{
    return PushConnections(state, &cITSLotInfo::GetConnectionUnidentified2);
}

int cTSLuaNeighborhood::GetRoommateId(lua_State *state)
{
    return PushConnections(state, &cITSLotInfo::GetConnectionUnidentified3);
}

int cTSLuaNeighborhood::SetApartmentControlRoom(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto apartment = static_cast<int16_t>(thread->ToUnsigned(2));
    const auto room = static_cast<int16_t>(thread->ToUnsigned(3));
    thread->PushBoolean(LotArgument(thread)->SetConnectionUnidentified2(apartment, room) != 0);
    return 1;
}

int cTSLuaNeighborhood::SetRoommateId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto apartment = static_cast<int16_t>(thread->ToUnsigned(2));
    const auto neighborId = static_cast<int16_t>(thread->ToUnsigned(3));
    thread->PushBoolean(LotArgument(thread)->SetConnectionUnidentified3(apartment, neighborId) != 0);
    return 1;
}

int cTSLuaNeighborhood::GetApartmentBaseLot(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(LotArgument(thread)->GetLotId());
    return 1;
}

// The functions below that push nothing answer 1 all the same: the script gets its last argument back.
int cTSLuaNeighborhood::SetApartmentMaxRent(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    LotArgument(thread)->SetBaseRentHigh(thread->ToUnsigned(2));
    return 1;
}

int cTSLuaNeighborhood::SetApartmentMinRent(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    LotArgument(thread)->SetBaseRentLow(thread->ToUnsigned(2));
    return 1;
}

int cTSLuaNeighborhood::SetMaxApartments(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    LotArgument(thread)->SetBaseApartmentCount(static_cast<uint8_t>(thread->ToUnsigned(2)));
    return 1;
}

int cTSLuaNeighborhood::GetWitchLotType(lua_State *state)
{
    constexpr uint16_t kGoodWitchesLot = 0x10; // entries of the string table
    constexpr uint16_t kBadWitchesLot = 0x11;
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t lotId = As<cITSGameStateController>(TSGlobals()->GetGameStateController())->CurrentLot()->GetLotNumber();
    auto *const lot = static_cast<cITSLotInfo *>(mGroup->QueryByKey(lotId));
    LuaAssert(thread, lot != nullptr, kNoSuchLot, lotId);
    int32_t type = 0;
    if (lot->GetLotType() == kWitchLotType) {
        const cIGZString &name = *BaseInfo(lot)->GetName();
        if (WitchLotName(kGoodWitchesLot).CompareTo(name, true) == 0)
            type = 1;
        else if (WitchLotName(kBadWitchesLot).CompareTo(name, true) == 0)
            type = 2;
    }
    thread->PushNumber(type);
    return 1;
}

uint32_t cTSLuaNeighborhood::SmoothedLotClass(uint32_t lotClass, int32_t x, int32_t y) const
{
    const int32_t range = LotClassTuning(0xc, 0); // squared, as LotGridDistance
    // ORIGINAL-BUG: 0x56c331 the percentage is divided as a whole number, so below 100 it changes nothing.
    const int32_t weight = LotClassTuning(6, 1) / 100;

    std::vector<uint32_t, GZServiceAllocator<uint32_t>> lotIds;
    GameState()->SendToUnidentifiedListener(reinterpret_cast<uint32_t>(&lotIds)); // the listener fills it
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    uint32_t sum = 0;
    uint32_t count = 1; // ORIGINAL-BUG: 0x56c32a one more than there are lots in the sum
    for (const uint32_t lotId : lotIds) {
        auto *const lot = static_cast<cITSLotInfo *>(neighborhood->GetLot(static_cast<int32_t>(lotId)));
        int32_t lotX = 0;
        int32_t lotY = 0;
        lot->GetOrigin(&lotX, &lotY);
        if (static_cast<int32_t>(lotsave::LotGridDistance(x, y, lotX, lotY)) >= range) continue;
        sum += BaseInfo(lot)->GetLotClass();
        ++count;
    }
    return lotClass - static_cast<int16_t>((lotClass - sum / count) * weight);
}

void cTSLuaNeighborhood::MarkLotClass(cITSLotInfo *lot, uint32_t lotClass) const
{
    constexpr uint32_t kLowClassFlag = 0x1000;
    constexpr uint32_t kMiddleClassFlag = 0x2000;
    constexpr uint32_t kHighClassFlag = 0x4000;
    const auto highFrom = static_cast<uint32_t>(LotClassTuning(1, 0) * LotClassTuning(4, 1));
    const auto middleFrom = static_cast<uint32_t>(LotClassTuning(0, 0) * LotClassTuning(3, 1));

    cITSBaseLotInfo *const base = BaseInfo(lot);
    base->ClearFlags(kHighClassFlag);
    base->ClearFlags(kMiddleClassFlag);
    base->ClearFlags(kLowClassFlag);
    const uint32_t flag = lotClass < middleFrom ? kLowClassFlag : lotClass < highFrom ? kMiddleClassFlag : kHighClassFlag;
    base->MarkChanged(flag);
    static_cast<cITSSimulator *>(TSGlobals()->GetSimulator())->SetGlobal(kGlobalLotClassFlag, static_cast<int16_t>(flag));
}

int cTSLuaNeighborhood::UpdateLotClass(lua_State *state)
{
    cITSLotInfo *const lot = LotArgument(ThreadOf(state));
    const uint32_t oldClass = BaseInfo(lot)->GetLotClass();
    int32_t x = 0;
    int32_t y = 0;
    lot->GetOrigin(&x, &y);
    const uint32_t newClass = SmoothedLotClass(oldClass, x, y);
    BaseInfo(lot)->SetLotClass(newClass, false);
    MarkLotClass(lot, newClass);
    return 1;
}

int cTSLuaNeighborhood::IsApartmentResident(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSPerson *const person = IsOnApartmentLot() ? PersonArgument(thread) : nullptr;
    thread->PushBoolean(person && static_cast<int16_t>(person->GetPersonData(kPersonDataType, 1)) == kPersonTypeApartmentResident);
    return 1;
}

int cTSLuaNeighborhood::IsApartmentDoor(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushBoolean(IsDoorOfApartment(thread->ToUnsigned(1)));
    return 1;
}

int cTSLuaNeighborhood::IsRoommate(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSPerson *const person = PersonArgument(thread);
    thread->PushBoolean(person && static_cast<int16_t>(person->GetPersonData(kPersonDataType, 1)) == kPersonTypeOfLot &&
                        IsRoommateOfLot(person));
    return 1;
}

int cTSLuaNeighborhood::IsNeighborsApartment(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t neighborId = thread->ToUnsigned(1);
    const uint32_t objectId = thread->ToUnsigned(2);
    cITSNeighbor *const neighbor = IsDoorOfApartment(objectId) ? FindNeighbor(neighborId) : nullptr;
    bool isTheirs = false;
    if (neighbor) {
        auto *const door = As<cITSObject>(ObjectTable()->GetObjectById(static_cast<int32_t>(objectId)));
        LuaAssert(thread, door != nullptr, "Could not find object: %d", objectId);
        if (door->GetOwnerWordCount() <= kDoorWordCount) RaiseScriptError(thread, kErrorBadAttribute);
        isTheirs = IsApartmentOf(door, neighbor);
    }
    thread->PushBoolean(isTheirs);
    return 1;
}

int cTSLuaNeighborhood::GetNeighborsApartment(lua_State *state)
{
    struct ObjectVector { // the object table's
        cITSObject **begin;
        cITSObject **end;
    };
    // An object that is being deleted, or is about to be (cTSObjectSlice13a.cpp), is passed over (0x5648aa, 0x5648bc:
    // cITSObject::TestFlags).
    constexpr uint32_t kDeletedFlags[] = {0x10000, 0x20000};
    cIGZLua5Thread *const thread = ThreadOf(state);
    int32_t doorId = 0;
    if (cITSNeighbor *const neighbor = FindNeighbor(thread->ToUnsigned(1))) {
        const ObjectVector objects = *static_cast<const ObjectVector *>(ObjectTable()->GetAllObjectsVector());
        for (cITSObject **entry = objects.begin; entry != objects.end && doorId == 0; ++entry) {
            cITSObject *const object = *entry;
            if (!object || object->TestFlags(kDeletedFlags[0]) || object->TestFlags(kDeletedFlags[1])) continue;
            if (static_cast<int16_t>(object->GetAttribute(kAttributeObjectType)) != kObjectTypeApartmentDoor) continue;
            const auto id = static_cast<int16_t>(object->GetObjectId());
            if (IsDoorOfApartment(id) && IsApartmentOf(object, neighbor)) doorId = id;
        }
    }
    thread->PushNumber(doorId);
    return 1;
}

bool cTSLuaNeighborhood::IsDoorOfApartment(uint32_t objectId) const
{
    if (!IsOnApartmentLot()) return false;
    auto *const object = static_cast<cITSObject *>(ObjectTable()->FindObject(static_cast<int32_t>(objectId)));
    if (!object) return false;
    auto *const definition = As<cITSObjectDefinition>(object->GetObjectInfo()->GetDefinition());
    return definition && static_cast<int16_t>(object->GetAttribute(kAttributeObjectType)) == kObjectTypeApartmentDoor &&
           definition->GetField(kDefinitionFunctionField) == kFunctionApartmentDoor;
}

bool cTSLuaNeighborhood::IsApartmentOf(cITSObject *door, cITSNeighbor *neighbor) const
{
    // A person on the lot knows best; one who is not there is asked for in the neighbourhood.
    auto *const person = static_cast<cITSPerson *>(ObjectTable()->FindObjectByHandle(neighbor->GetPersonDataId()));
    const auto familyId = static_cast<int16_t>(person ? person->GetPersonData(kPersonDataFamily, 1)
                                                      : neighbor->GetAttribute(kPersonDataFamily));
    const auto neighborId = static_cast<int16_t>(person ? person->GetSimRow() : neighbor->GetId());
    constexpr auto kFirstSharedFamily = static_cast<int16_t>(cTSFamily::kMaxFamilyId); // townies' and the like: many live apart

    if (door->GetOwnerWordCount() >= kDoorWordCount && door->GetOwnerWord(kDoorFamilyWord) == familyId)
        return familyId < kFirstSharedFamily || door->GetOwnerWord(kDoorNeighborWord) == neighborId;
    // A roommate lives with a family that is not theirs.
    return person && IsRoommateOfLot(person) && door->GetOwnerWord(kDoorFamilyWord) < kFirstSharedFamily &&
           door->GetOwnerWord(kDoorNeighborWord) == neighborId;
}

} // namespace nTSSimulatorLua
