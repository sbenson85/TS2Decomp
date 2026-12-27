#include "ts/SimulatorLuaPeople.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "simantics/cTSInteraction.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/SimulatorLuaHelpers.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSObjectSelector.h"

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua {

namespace {

constexpr uint32_t kMotiveCount = 16;
constexpr uint32_t kAllMembers = 3;                // cITSFamily::CountMembers
constexpr uint32_t kUnidentifiedLotFlag40 = 0x40;  // cITSBaseLotInfo's: set on the lot a family is on, dropped when it loses the lot
constexpr uint32_t kDefinitionCatalogField = 0x29; // cITSObjectDefinition: the instance of the catalog resource

const char kNoInteraction[] = "No interaction at index %d.";
const char kNoSubInteraction[] = "No Sub interaction at index %d.";

cITSFamilyManager *Families() { return As<cITSFamilyManager>(TSGlobals()->GetFamilyManager()); }

cITSLotInfo *CurrentLot()
{
    cITSGameStateController *const controller = GameState();
    return controller ? controller->GetCurrentLotInfo() : nullptr;
}

// A script names the entries of an array of the game by a 16-bit index.
int16_t ToIndex(cIGZLua5Thread *thread, int32_t argument) { return static_cast<int16_t>(thread->ToUnsigned(argument)); }

// The id of the object an interaction is with.
int32_t StackObjectId(cITSInteraction *interaction)
{
    auto *const object = static_cast<cITSObject *>(interaction->GetStackObject());
    // DEVIATION(ub-fix): 0x563072, 0x568058 the original asks an object that is gone for its id.
    return object ? static_cast<int16_t>(object->GetObjectId()) : 0;
}

cITSCatalogResource *CatalogOf(cITSObjectSelector *character) { return As<cITSCatalogResource>(character->GetCatalogResource()); }

int PushCatalogText(lua_State *state, cITSObjectSelector *character, bool (cITSCatalogResource::*get)(cIGZString **))
{
    cRZAutoRefCount<cIGZString> text;
    if (!(CatalogOf(character)->*get)(text.AsOut())) return 0;
    ThreadOf(state)->PushString(text->ToChar());
    return 1;
}

bool SetCatalogText(cITSCatalogResource *catalog, bool (cITSCatalogResource::*set)(const cIGZString *), const char *text)
{
    const cRZString value(text);
    return (catalog->*set)(&value);
}

void SaveCatalog(cITSObjectSelector *character, cITSCatalogResource *catalog)
{
    const auto instance = static_cast<uint32_t>(As<cITSObjectDefinition>(character->GetDefinition())->GetField(kDefinitionCatalogField));
    catalog->Save(character->GetSourceFileRef(), instance);
}

} // namespace

bool cTSLuaFamily::Init(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto id = thread->ToInteger(1);
    mFamily = Families()->GetFamily(id);
    if (!mFamily) RaiseScriptError(thread, kErrorNoFamily);
    return true;
}

int cTSLuaFamily::GetId(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(mFamily->GetFamilyId()));
    return 1;
}

int cTSLuaFamily::GetLotId(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(mFamily->GetHomeLot()));
    return 1;
}

int cTSLuaFamily::GetCurrentLotId(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(mFamily->GetBusinessLot()));
    return 1;
}

int cTSLuaFamily::GetVacationLotId(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(mFamily->GetVacationLot()));
    return 1;
}

int cTSLuaFamily::SetVacationLotId(lua_State *state)
{
    const uint32_t lotId = ThreadOf(state)->ToUnsigned(1);
    const auto oldLotId = static_cast<int32_t>(mFamily->GetVacationLot());
    cITSLotInfo *const lot = CurrentLot();
    mFamily->SetVacationLot(lotId);
    if (lotId == 0) {
        if (lot && lot->GetLotNumber() != oldLotId) {
            auto *const oldLot = static_cast<cITSLotInfo *>(NeighborhoodGroup()->QueryByKey(oldLotId));
            if (oldLot) BaseInfo(oldLot)->ClearFlags(kUnidentifiedLotFlag40);
        }
        mFamily->SetBusinessLot(mFamily->GetHomeLot());
    } else {
        mFamily->SetBusinessLot(lotId);
        if (cITSLotInfo *const newLot = CurrentLot()) BaseInfo(newLot)->MarkChanged(kUnidentifiedLotFlag40);
    }
    return 1; // the argument
}

int cTSLuaFamily::GetName(lua_State *state)
{
    ThreadOf(state)->PushString(mFamily->GetName()->ToChar());
    return 1;
}

int cTSLuaFamily::GetMembers(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    auto *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    thread->NewTable();
    const int32_t table = thread->GetTop();
    const auto memberCount = static_cast<int32_t>(mFamily->CountMembers(kAllMembers));
    int32_t key = 1;
    for (int32_t i = 0; i < memberCount; ++i) {
        auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->FindNeighborByKey(mFamily->GetMemberId(i)));
        if (neighbor && !neighbor->HasKindInfo11()) SetNumber(thread, table, key++, static_cast<int16_t>(neighbor->GetId()));
    }
    return 1;
}

int cTSLuaFamily::CountMembers(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(mFamily->CountMembers(kAllMembers)));
    return 1;
}

int cTSLuaFamily::GetFunds(lua_State *state)
{
    ThreadOf(state)->PushNumber(mFamily->GetFunds());
    return 1;
}

int cTSLuaFamily::GetLastSavedFunds(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(mFamily->GetField70()));
    return 1;
}

int cTSLuaFamily::IsNeighborInFamily(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSNeighbor *const neighbor = FindNeighbor(thread->ToUnsigned(1));
    thread->PushBoolean(neighbor && mFamily->HasMemberId(neighbor->GetPersonDataId()) != 0);
    return 1;
}

int cTSLuaFamily::AddMemberClothing(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSNeighbor *const neighbor = FindNeighbor(thread->ToUnsigned(1));
    if (neighbor) mFamily->ImportLotIntoGroup1(neighbor->GetPersonDataId());
    thread->PushBoolean(neighbor != nullptr);
    return 1;
}

int cTSLuaFamily::FindFamilyInLot(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t lotId = thread->ToInteger(1);
    cITSFamilyManager *const families = Families();
    cITSFamily *const family = families ? families->FindFamilyByBusinessLot(lotId) : nullptr;
    thread->PushNumber(family ? static_cast<int32_t>(family->GetFamilyId()) : -1);
    return 1;
}

bool cTSLuaPerson::Init(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    mPerson = FindPerson(thread->ToUnsigned(1));
    if (!mPerson) RaiseScriptError(thread, kErrorNotAPerson);
    return true;
}

int cTSLuaPerson::PushDescription(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    cITSObject *const sim = mPerson->GetSimObject();
    SetString(thread, table, "Name", sim->GetObjectInfo()->GetNameText());
    SetNumber(thread, table, "Id", static_cast<int16_t>(sim->GetObjectId()));
    SetNumber(thread, table, "GUID", sim->GetObjectInfo()->GetGUID());
    return 1;
}

int cTSLuaPerson::GetPersonData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(static_cast<int16_t>(mPerson->GetPersonData(ToIndex(thread, 1), 1)));
    return 1;
}

int cTSLuaPerson::SetPersonData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t index = ToIndex(thread, 1);
    mPerson->SetPersonData(index, static_cast<uint16_t>(thread->ToUnsigned(2)), 1);
    return 0;
}

int cTSLuaPerson::GetMotive(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t motive = thread->ToUnsigned(1);
    // DEVIATION(ub-fix): 0x5647c3 the original reads the motive before it checks the number.
    if (motive >= kMotiveCount) RaiseScriptError(thread, kErrorBadMotive);
    thread->PushNumber(mPerson->GetMotive(motive));
    return 1;
}

int cTSLuaPerson::SetMotive(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t motive = thread->ToUnsigned(1);
    const auto value = static_cast<float>(thread->ToNumber(2));
    if (motive >= kMotiveCount) RaiseScriptError(thread, kErrorBadMotive);
    mPerson->SetMotive(motive, value);
    return 0;
}

int cTSLuaPerson::GetGuid(lua_State *state)
{
    cITSObject *const sim = mPerson->GetSimObject();
    ThreadOf(state)->PushNumber(sim->GetObjectInfo()->GetGUID());
    return 1;
}

int cTSLuaPerson::CountQueuedInteractions(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int16_t>(mPerson->GetPendingCount()));
    return 1;
}

int cTSLuaPerson::GetQueuedInteractionId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t place = ToIndex(thread, 1);
    cITSInteraction *const interaction = mPerson->GetPendingAt(place);
    LuaAssert(thread, interaction != nullptr, kNoInteraction, place);
    thread->PushNumber(interaction->GetInteractionIndex());
    return 1;
}

int cTSLuaPerson::GetQueuedInteractionObjectId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t place = ToIndex(thread, 1);
    cITSInteraction *const interaction = mPerson->GetPendingAt(place);
    LuaAssert(thread, interaction != nullptr, kNoInteraction, place);
    thread->PushNumber(StackObjectId(interaction));
    return 1;
}

int cTSLuaPerson::CancelQueuedInteraction(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t place = ToIndex(thread, 1);
    cITSInteraction *const interaction = mPerson->GetPendingAt(place);
    LuaAssert(thread, interaction != nullptr, kNoInteraction, place);
    thread->PushNumber(mPerson->CancelInteraction(interaction->GetSerial()));
    return 1;
}

int cTSLuaPerson::CountSubQueuedInteractions(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int16_t>(mPerson->GetActionQueueCount()));
    return 1;
}

int cTSLuaPerson::GetQueuedSubInteractionId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t place = ToIndex(thread, 1);
    cITSInteraction *const interaction = mPerson->GetActionAt(place);
    LuaAssert(thread, interaction != nullptr, kNoSubInteraction, place);
    thread->PushNumber(interaction->GetInteractionIndex());
    return 1;
}

int cTSLuaPerson::GetQueuedSubInteractionObjectId(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t place = ToIndex(thread, 1);
    cITSInteraction *const interaction = mPerson->GetActionAt(place);
    LuaAssert(thread, interaction != nullptr, kNoSubInteraction, place);
    thread->PushNumber(StackObjectId(interaction));
    return 1;
}

int cTSLuaPerson::UnlockVacationCollectible(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    mPerson->SetExtraBit(thread->ToUnsigned(1) - 1);
    thread->PushBoolean(true);
    return 1;
}

int cTSLuaPerson::GetFriendsRequiredForPromotion(lua_State *state)
{
    ThreadOf(state)->PushNumber(mPerson->GetAdjustedNextLinkedConstant1003());
    return 1;
}

int cTSLuaPerson::IsAccessibleRoom(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto room = static_cast<int32_t>(thread->ToNumber(1));
    ReachableRoomSet rooms;
    const auto ownRoom = static_cast<int16_t>(mPerson->GetSimObject()->GetOwnerId());
    thread->PushBoolean(mPerson->CollectReachableRooms(&rooms, ownRoom) && rooms.contains(room));
    return 1;
}

int cTSLuaPerson::IsQueuedObjectAdvertising(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto motive = static_cast<int32_t>(thread->ToNumber(1));
    const auto count = static_cast<int16_t>(mPerson->GetPendingCount());
    bool advertises = false;
    for (int32_t i = 0; i < count && !advertises; ++i) {
        cITSInteraction *const interaction = mPerson->GetPendingAt(i);
        if (!interaction) continue;
        auto *const entry = static_cast<cITSTreeTableEntry *>(interaction->GetTableEntry());
        advertises = entry->HasAdvertisement(motive, mPerson->GetAgeCategory());
    }
    thread->PushBoolean(advertises);
    return 1;
}

cITSObjectSelector *cTSLuaNeighbor::Character() const { return static_cast<cITSObjectSelector *>(mNeighbor->GetPersonData()); }

bool cTSLuaNeighbor::Init(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    mNeighbor = FindNeighbor(thread->ToUnsigned(1));
    if (!mNeighbor) RaiseScriptError(thread, kErrorNoNeighbor);
    return true;
}

int cTSLuaNeighbor::PushDescription(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    SetString(thread, table, "Name", Character()->GetNameText());
    cRZString fullName;
    mNeighbor->BuildDisplayName(&fullName);
    SetString(thread, table, "FullName", fullName.ToChar());
    SetNumber(thread, table, "Id", static_cast<int16_t>(mNeighbor->GetId()));
    SetNumber(thread, table, "GUID", static_cast<int32_t>(mNeighbor->GetPersonDataId()));
    return 1;
}

int cTSLuaNeighbor::GetPersonData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(static_cast<int16_t>(mNeighbor->GetAttribute(ToIndex(thread, 1))));
    return 1;
}

int cTSLuaNeighbor::SetPersonData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t index = ToIndex(thread, 1);
    mNeighbor->SetAttribute(index, static_cast<uint16_t>(thread->ToUnsigned(2)));
    return 0;
}

int cTSLuaNeighbor::GetGuid(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(mNeighbor->GetPersonDataId()));
    return 1;
}

int cTSLuaNeighbor::GetOutfitProperty(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto outfit = static_cast<uint16_t>(thread->ToUnsigned(1));
    const auto property = static_cast<uint16_t>(thread->ToUnsigned(2));
    thread->PushNumber(static_cast<int16_t>(mNeighbor->GetScore(outfit, property)));
    return 1;
}

int cTSLuaNeighbor::GetName(lua_State *state) { return PushCatalogText(state, Character(), &cITSCatalogResource::GetName); }

int cTSLuaNeighbor::GetSurname(lua_State *state)
{
    return PushCatalogText(state, Character(), &cITSCatalogResource::GetFamilyName);
}

int cTSLuaNeighbor::GetBio(lua_State *state) { return PushCatalogText(state, Character(), &cITSCatalogResource::GetDescription); }

int cTSLuaNeighbor::SetName(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const char *const name = thread->ToString(1);
    cITSObjectSelector *const character = Character();
    LuaAssert(thread, character->IsPlacementFlagSet(), "Cannot set name on a non-user character!");
    cITSCatalogResource *const catalog = CatalogOf(character);
    LuaAssert(thread, SetCatalogText(catalog, &cITSCatalogResource::SetName, name), "Unable to set name for neighbor!");

    cRZString resourceName;
    character->GetDisplayName(&resourceName);
    resourceName.Append(" - ");
    resourceName.Append(name);
    character->SetNameText(resourceName.ToChar());
    SaveCatalog(character, catalog);
    return 0;
}

int cTSLuaNeighbor::SetSurname(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const char *const surname = thread->ToString(1);
    cITSObjectSelector *const character = Character();
    LuaAssert(thread, character->IsPlacementFlagSet(), "Cannot set surname on a non-user character!");
    cITSCatalogResource *const catalog = CatalogOf(character);
    LuaAssert(thread, SetCatalogText(catalog, &cITSCatalogResource::SetFamilyName, surname), "Unable to set surname for neighbor!");
    SaveCatalog(character, catalog);
    return 0;
}

int cTSLuaNeighbor::SetBio(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const char *const bio = thread->ToString(1);
    cITSObjectSelector *const character = Character();
    LuaAssert(thread, character->IsPlacementFlagSet(), "Cannot set bio on a non-user character!");
    cITSCatalogResource *const catalog = CatalogOf(character);
    LuaAssert(thread, SetCatalogText(catalog, &cITSCatalogResource::SetDescription, bio), "Unable to set bio for neighbor!");
    SaveCatalog(character, catalog);
    return 0;
}

int cTSLuaNeighbor::GetFullName(lua_State *state)
{
    cRZString fullName;
    mNeighbor->BuildDisplayName(&fullName);
    ThreadOf(state)->PushString(fullName.ToChar());
    return 1;
}

} // namespace nTSSimulatorLua
