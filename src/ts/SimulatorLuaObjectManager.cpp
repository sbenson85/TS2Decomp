#include "ts/SimulatorLuaObjectManager.h"

#include "game/vtable.h"         // As: views what the globals give as the hand-written interfaces
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/AutonomyHelpers.h" // DefaultDistance: what a level between two objects adds to their distance
#include "ts/SimulatorLuaObjects.h"
#include "ts/cEdithMTObject.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSRelationshipTable.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <iterator>
#include <vector>

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua {

namespace {

using ObjectVector = std::vector<cITSObject *>;
using PersonVector = std::vector<cITSPerson *>;

// What getObjectIds looks for: the class's kQuery_ constants.
enum ObjectQuery : int32_t {
    kQueryAll = 0,
    kQueryByGuid = 1,
    kQueryPartsOfObject = 2,
    kQueryByObjectData = 3,
    kQueryByAccessibleRooms = 4,
    kQueryCount = 5,
};

// What a script says of the objects it looks for, after the query. No query reads more than two.
struct QueryParameters {
    int32_t values[2]{};
    uint32_t count = 0;
    void Add(int32_t value)
    {
        if (count < std::size(values)) values[count++] = value;
    }
};

constexpr int32_t kPersonKind = 2; // cITSObject::ObjectKind

// Object data (cITSObject::GetAttribute) and person data.
constexpr int32_t kObjectDataCount = 0x72;
constexpr uint16_t kObjectDataRoom = 0x1d;
constexpr uint32_t kObjectDataState = 0x38;
constexpr uint16_t kOutOfWorldStates = 5; // bits 0 and 2: an object with either is not to be used (0x560759; as PrimPerson.h has it)
constexpr uint32_t kPersonDataSpecies = 0xba;

constexpr int32_t kSightWalls = 5; // cIPartitionManager::GraphForKind: the walls that stand between two objects

bool IsOutOfWorld(cITSObject *candidate) { return (candidate->GetAttribute(kObjectDataState) & kOutOfWorldStates) != 0; }

bool IsListed(cITSObject *candidate, bool includeAll)
{
    return candidate && !IsBeingDeleted(candidate) && (includeAll || !IsOutOfWorld(candidate));
}

const ObjectVector &ObjectsOf(cITSObjectSelector *definition)
{
    return *static_cast<const ObjectVector *>(ObjectTable()->GetObjectsOfDefinition(As<ifaces::NbrPersonData>(definition)));
}

const ObjectVector &AllObjects() { return *static_cast<const ObjectVector *>(ObjectTable()->GetAllObjectsVector()); }

int32_t IdOf(cITSObject *found) { return static_cast<int16_t>(found->GetObjectId()); }

cITSNeighborManager *Neighbors() { return As<cITSNeighborManager>(TSGlobals()->GetNeighborManager()); }

// Whether a field of the object's data has the value. An object that leads from one room to another is in both.
bool HasObjectData(cITSObject *candidate, int32_t field, int32_t value)
{
    const auto index = static_cast<uint16_t>(field);
    if (static_cast<int16_t>(candidate->GetAttribute(index)) == value) return true;
    if (index != kObjectDataRoom || !candidate->IsRoutingContainer()) return false;
    uint16_t rooms[2] = {0xffff, 0xffff};
    candidate->RefreshRoutingOwnerPair(&rooms[0], &rooms[1]);
    const auto room = static_cast<uint16_t>(value);
    return rooms[0] == room || rooms[1] == room;
}

// Puts the ids of the objects that `isFound` picks in the table, but for those that are not to be listed.
template <class Predicate>
void ListObjects(cIGZLua5Thread *thread, int32_t table, const ObjectVector &objects, bool includeAll, Predicate isFound)
{
    int32_t key = 1;
    for (cITSObject *const object : objects)
        if (IsListed(object, includeAll) && isFound(object)) SetNumber(thread, table, key++, IdOf(object));
}

// The objects in the rooms the neighbour can walk to from where it is; none when it is not on the lot. (0x55dbc0 and 0x55df20 make and
// destroy the original's set of rooms.)
void ListObjectsNear(cIGZLua5Thread *thread, int32_t table, cITSNeighbor *neighbor, bool includeAll)
{
    const uint32_t handle = neighbor->GetPersonDataId();
    const cRZAutoRefCount<cITSPerson> person(static_cast<cITSPerson *>(ObjectTable()->FindObjectByHandle(handle)));
    if (!person || !person->GetSimObject()->IsAvailable()) return;
    const auto ownRoom = static_cast<int16_t>(person->GetSimObject()->GetOwnerId());
    ReachableRoomSet rooms;
    person->CollectReachableRooms(&rooms, ownRoom);
    ListObjects(thread, table, AllObjects(), includeAll,
                [&](cITSObject *object) { return rooms.contains(static_cast<int16_t>(object->GetOwnerId())); });
}

// 0x560810 (__stdcall): the ids of the objects a query finds, in a new table; every query but that for the parts of an object.
int PushQueriedObjects(cIGZLua5Thread *thread, int32_t query, const QueryParameters &parameters, bool includeAll)
{
    const auto anyObject = [](cITSObject *) { return true; };
    thread->NewTable();
    const int32_t table = thread->GetTop();
    switch (query) {
    case kQueryByGuid: {
        LuaAssert(thread, parameters.count >= 1, "Missing GUID parameter searching for objects.");
        cITSObjectSelector *const definition = FindDefinition(parameters.values[0]);
        if (definition) ListObjects(thread, table, ObjectsOf(definition), includeAll, anyObject);
        break;
    }
    case kQueryByObjectData:
        LuaAssert(thread, parameters.count >= 2, "Invalid number of parameters for this query type: kQuery_ByObjectDataField");
        if (parameters.values[0] >= kObjectDataCount) RaiseScriptError(thread, kErrorBadObjectData);
        ListObjects(thread, table, AllObjects(), includeAll,
                    [&](cITSObject *object) { return HasObjectData(object, parameters.values[0], parameters.values[1]); });
        break;
    case kQueryByAccessibleRooms: {
        LuaAssert(thread, parameters.count >= 1, "Missing Neighbor ID parameter searching for objects by accessible room.");
        cITSNeighbor *const neighbor = FindNeighbor(parameters.values[0]);
        if (!neighbor) RaiseScriptError(thread, kErrorNoNeighbor);
        ListObjectsNear(thread, table, neighbor, includeAll);
        break;
    }
    default:
        ListObjects(thread, table, AllObjects(), includeAll, anyObject);
        break;
    }
    return 1;
}

// The part of a multi-tile object that the object is, null for an object of one tile.
cIEdithMTObject *PartOf(cITSObject *member)
{
    cRZAutoRefCount<cIEdithMTObject> part;
    member->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, part.AsPPVoid());
    return part.Get(); // the object keeps it
}

// 0x560620 (__stdcall): the ids of the parts of a multi-tile object, in a new table.
int PushObjectParts(cIGZLua5Thread *thread, const QueryParameters &parameters, bool includeAll)
{
    LuaAssert(thread, parameters.count >= 1, "Missing object id parameter searching for parts of multi-tile object.");
    thread->NewTable();
    const int32_t table = thread->GetTop();
    const int32_t id = parameters.values[0];
    cITSObject *const object = FindAnyObject(id);
    RequireObject(thread, object, id);
    cIEdithMTObject *const ownPart = PartOf(object);
    LuaAssert(thread, ownPart != nullptr, "Object is not a multi-tile object.");

    int32_t key = 1;
    for (cIEdithMTObject *part = ownPart->GetHost(); part; part = part->GetNextHost()) {
        // DEVIATION(ub-fix): 0x56072e the original does not check that the part has an object.
        cITSObject *const partObject = part->GetMainObject();
        if (IsListed(partObject, includeAll)) SetNumber(thread, table, key++, IdOf(partObject));
    }
    return 1;
}

// A pair of objects a script names in its first two arguments.
struct ObjectPair {
    cITSObject *first, *second;
};
ObjectPair PairArgument(cIGZLua5Thread *thread)
{
    const uint32_t firstId = thread->ToUnsigned(1);
    const uint32_t secondId = thread->ToUnsigned(2);
    const ObjectPair pair{FindAnyObject(firstId), FindAnyObject(secondId)};
    RequireObject(thread, pair.first, firstId);
    RequireObject(thread, pair.second, secondId);
    return pair;
}

// The facing notch that points the way (x, y): one of the four axes within an eighth of a turn, else the diagonal.
int32_t NotchToward(float x, float y)
{
    constexpr float kTangentOfEighth = 0.41421357f; // tan(22.5 degrees)
    const float width = std::fabs(x), depth = std::fabs(y);
    if (width * kTangentOfEighth > depth) return x < 0.0f ? 6 : 2;
    if (depth * kTangentOfEighth > width) return y < 0.0f ? 0 : 4;
    if (x < 0.0f) return y < 0.0f ? 7 : 5;
    return y < 0.0f ? 1 : 3;
}

} // namespace

int cTSLuaObjectManager::GetObjectIdFromGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObjectSelector *const definition = FindRequiredDefinition(thread, thread->ToUnsigned(1));
    for (cITSObject *const object : ObjectsOf(definition)) {
        if (!object || IsBeingDeleted(object)) continue;
        thread->PushNumber(IdOf(object));
        return 1;
    }
    thread->PushNumber(0);
    return 1;
}

int cTSLuaObjectManager::GetPersonIdFromGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObjectSelector *const definition = FindRequiredDefinition(thread, thread->ToUnsigned(1));
    for (cITSObject *const object : ObjectsOf(definition)) {
        if (!object || object->ObjectKind() != kPersonKind || IsBeingDeleted(object)) continue;
        thread->PushNumber(IdOf(object));
        return 1;
    }
    thread->PushNumber(0);
    return 1;
}

int cTSLuaObjectManager::GetGuidOfObject(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t id = thread->ToUnsigned(1);
    cITSObject *const object = FindAnyObject(id);
    RequireObject(thread, object, id);
    thread->PushNumber(object->GetObjectInfo()->GetGUID());
    return 1;
}

int cTSLuaObjectManager::GetObjectIds(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t top = thread->GetTop();
    int32_t query = kQueryAll;
    QueryParameters parameters;
    bool includeAll = false;
    int32_t argument = 1;
    if (top > 0 && thread->Type(argument) == LUA_TNUMBER) query = static_cast<int32_t>(thread->ToNumber(argument++));
    for (; argument <= top; ++argument) {
        if (thread->Type(argument) == LUA_TNUMBER) {
            parameters.Add(static_cast<int32_t>(thread->ToNumber(argument)));
            continue;
        }
        if (thread->Type(argument) == LUA_TBOOLEAN) includeAll = thread->ToBoolean(argument);
        break;
    }
    LuaAssert(thread, query < kQueryCount, "Invalid search type for objects.");
    // DEVIATION(ub-fix): 0x565fbd the original looks a negative query up before the start of its table of queries; ours finds all objects.
    return query == kQueryPartsOfObject ? PushObjectParts(thread, parameters, includeAll)
                                        : PushQueriedObjects(thread, query, parameters, includeAll);
}

int cTSLuaObjectManager::GetNeighborIds(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    uint32_t mask = 0;
    if (thread->GetTop() > 0 && thread->Type(1) == LUA_TNUMBER) mask = static_cast<uint32_t>(static_cast<int64_t>(thread->ToNumber(1)));
    thread->NewTable();
    const int32_t table = thread->GetTop();
    cITSNeighborManager *const manager = Neighbors();
    if (!manager) return 1;
    NeighborIdVector ids;
    manager->GetNeighborIds(&ids, mask, false);
    int32_t key = 1;
    for (const uint32_t id : ids) SetNumber(thread, table, key++, static_cast<int32_t>(id));
    return 1;
}

int cTSLuaObjectManager::GetPersonIds(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t top = thread->GetTop();
    bool includeAll = false;
    uint32_t speciesMask = 0;
    if (top > 0 && thread->Type(1) == LUA_TBOOLEAN) includeAll = thread->ToBoolean(1);
    if (top > 1 && thread->Type(2) == LUA_TNUMBER) speciesMask = static_cast<uint32_t>(static_cast<int64_t>(thread->ToNumber(2)));
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t key = 1;
    for (cITSPerson *const person : *static_cast<const PersonVector *>(ObjectTable()->GetPersonsVector())) {
        if (!person) continue;
        cITSObject *const object = person->GetSimObject();
        if (!IsListed(object, includeAll)) continue;
        if (speciesMask != 0) {
            const uint32_t species = person->GetPersonData(kPersonDataSpecies, 1) & 0x1f;
            if (!(speciesMask & (1u << species))) continue;
        }
        SetNumber(thread, table, key++, IdOf(object));
    }
    return 1;
}

int cTSLuaObjectManager::IsObject(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObject *const object = FindAnyObject(thread->ToUnsigned(1));
    thread->PushBoolean(object && !IsBeingDeleted(object));
    return 1;
}

int cTSLuaObjectManager::IsNeighbor(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t id = thread->ToInteger(1);
    cITSNeighborManager *const manager = Neighbors();
    thread->PushBoolean(manager && manager->GetNeighbor(id, false));
    return 1;
}

int cTSLuaObjectManager::GetDistance(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const ObjectPair pair = PairArgument(thread);
    thread->PushNumber(pair.first->GetDistanceScale(As<ifaces::cTSObject>(pair.second), autonomy_tuning::DefaultDistance()));
    return 1;
}

int cTSLuaObjectManager::GetDirection(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const ObjectPair pair = PairArgument(thread);
    // Positions are (y, x) in 65536ths of a tile.
    constexpr float kTile = 1.0f / 65536.0f;
    const int32_t *const to = pair.second->GetFixedPosition();
    const int32_t *const from = pair.first->GetFixedPosition();
    const float x = static_cast<float>(to[1]) * kTile - static_cast<float>(from[1]) * kTile;
    const float y = static_cast<float>(to[0]) * kTile - static_cast<float>(from[0]) * kTile;
    thread->PushNumber(NotchToward(x, y));
    return 1;
}

int cTSLuaObjectManager::IsWallBetween(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const ObjectPair pair = PairArgument(thread);
    bool isBetween = false;
    if (nTSWorld::cIWallGraph *const walls = worldsvc::CachedWorldDB()->GetPartitions()->GraphForKind(kSightWalls)) {
        float first[3], second[3];
        const float *const secondPosition = pair.second->GetDefinitionKey(second);
        const float *const firstPosition = pair.first->GetDefinitionKey(first);
        isBetween = walls->AnyWallCrosses(firstPosition, secondPosition, nullptr, nullptr, nullptr);
    }
    thread->PushBoolean(isBetween);
    return 1;
}

int cTSLuaObjectManager::GetDefinitionGuids(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    const auto count = static_cast<int32_t>(definitions->GetSelectorCount());
    for (int32_t i = 0; i < count; ++i) {
        auto *const definition = As<cITSObjectSelector>(definitions->GetSelectorAt(i));
        const uint32_t guid = definition ? definition->GetGUID() : 0;
        thread->PushNumber(i + 1);
        thread->PushNumber(guid);
        thread->RawSet(table);
    }
    return 1;
}

int cTSLuaObjectManager::IsDefinition(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushBoolean(FindDefinition(thread->ToUnsigned(1)) != nullptr);
    return 1;
}

int cTSLuaObjectManager::Create(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObjectSelector *const definition = FindDefinition(thread->ToUnsigned(1));
    thread->PushNumber(static_cast<int16_t>(ObjectTable()->CreateObject(definition, 0, 0, 0)));
    return 1;
}

int cTSLuaObjectManager::Remove(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    ObjectTable()->DeleteObject(thread->ToUnsigned(1));
    thread->PushNumber(1);
    return 1;
}

int cTSLuaObjectManager::GetRelatedNeighborIds(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t id = thread->ToInteger(1);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    cITSNeighborManager *const manager = Neighbors();
    if (!manager) return 1;
    auto *const neighbor = static_cast<cITSNeighbor *>(manager->GetNeighbor(id, true));
    if (!neighbor) return 1;
    auto *const relationships = static_cast<cITSRelationshipTable *>(neighbor->GetRelationshipTable());
    LuaAssert(thread, relationships != nullptr, "RelationshipMatrix Missing: %d", id);
    NeighborIdVector others;
    manager->GetNeighborIds(&others, 0, false);
    int32_t key = 1;
    for (const uint32_t other : others)
        if (relationships->GetValueCount(other) != 0) SetNumber(thread, table, key++, static_cast<int32_t>(other));
    return 1;
}

int cTSLuaObjectManager::GetLoadBearingRoom(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t id = thread->ToUnsigned(1);
    cITSObject *const object = FindAnyObject(id);
    // DEVIATION(ub-fix): 0x5635bc the original asks an object there is none of for its position.
    RequireObject(thread, object, id);
    float position[3];
    object->GetWorldPosition(position);
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    thread->PushNumber(static_cast<int16_t>(partitions->GetRoomAtPosition(position, 1, true)));
    return 1;
}

} // namespace nTSSimulatorLua
