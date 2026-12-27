#include "ts/SimulatorLuaData.h"

#include "gz/cGZLua5Internals.h" // ThreadOf
#include "gz/cIGZLua5Thread.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/SimulatorLuaHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua {

namespace {

constexpr uint8_t kAnnounce = 1; // cITSWeatherInfo's setters: tell the game of the change

int PushInteger(lua_State *state, uint32_t value)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(value));
    return 1;
}

int PushBoolean(cIGZLua5Thread *thread, bool value)
{
    thread->PushBoolean(value);
    return 1;
}

uint32_t FirstArgument(lua_State *state) { return ThreadOf(state)->ToUnsigned(1); }

int32_t TableArgument(cIGZLua5Thread *thread) { return static_cast<int32_t>(thread->ToUnsigned(1)); }

DataTableValue ReadKey(cIGZLua5Thread *thread, int32_t index)
{
    DataTableValue key;
    ReadTableValue(thread, index, &key, NumberKind::kInt);
    return key;
}

// The entries of the script's table at `index`: numbers are integers as keys and floats as values. A value of a type a table does not take
// raises an error with the entries read so far still here, as in the original: MSVC's longjmp destroys them.
DataTableMap ReadEntries(cIGZLua5Thread *thread, int32_t index)
{
    const int32_t top = thread->GetTop();
    // DEVIATION(ub-fix): 0x562d38 the original keeps an index from the top, which means the walk's own key once that is pushed: a table
    // within a table walks whatever pointer is left in that stack slot instead of the nested table.
    const int32_t table = index < 0 ? top + 1 + index : index;
    DataTableMap entries;
    thread->PushNil();
    while (thread->Next(table)) {
        DataTableValue value;
        ReadTableValue(thread, -1, &value, NumberKind::kFloat);
        entries[ReadKey(thread, -2)] = value;
        thread->Pop(1); // the value; Next takes the key
    }
    return entries;
}

// A new script table with the entries.
void PushEntries(cIGZLua5Thread *thread, const DataTableMap &entries)
{
    thread->NewTable();
    const int32_t table = thread->GetTop();
    for (const auto &[key, value] : entries) {
        PushTableValue(thread, key);
        PushTableValue(thread, value);
        thread->RawSet(table);
    }
}

cITSDataTables *TablesOf(cITSNeighbor *neighbor)
{
    constexpr uint8_t kCreate = 1;
    return neighbor->GetRecord(kCreate);
}

cITSObject *ObjectArgument(cIGZLua5Thread *thread)
{
    const uint32_t id = thread->ToUnsigned(1);
    cITSObject *const object = FindObject(id);
    LuaAssert(thread, object != nullptr, kNoSuchObject, id);
    return object;
}

cITSNeighbor *NeighborArgument(cIGZLua5Thread *thread)
{
    cITSNeighbor *const neighbor = FindNeighbor(thread->ToUnsigned(1));
    if (!neighbor) RaiseScriptError(thread, kErrorNoNeighbor);
    return neighbor;
}

} // namespace

bool __cdecl ReadTableValue(cIGZLua5Thread *thread, int32_t index, DataTableValue *out, NumberKind numbers)
{
    const int32_t type = thread->Type(index);
    switch (type) {
    case LUA_TBOOLEAN: out->SetBool(thread->ToBoolean(index)); return true;
    case LUA_TNUMBER:
        switch (numbers) {
        case NumberKind::kInt: out->SetInt(static_cast<int32_t>(thread->ToUnsigned(index))); break;
        case NumberKind::kUint: out->SetUint(static_cast<uint32_t>(thread->ToInteger(index))); break;
        default: out->SetFloat(static_cast<float>(thread->ToNumber(index))); break;
        }
        return true;
    case LUA_TSTRING: out->SetString(thread->ToString(index)); return true;
    case LUA_TTABLE: {
        const DataTableMap entries = ReadEntries(thread, index);
        out->SetTable(&entries);
        return true;
    }
    default:
        LuaAssert(thread, false, "Unsupported type for data table! Index: %d == %s.", index, thread->TypeName(type));
        return false;
    }
}

int __cdecl PushTableValue(cIGZLua5Thread *thread, const DataTableValue &value)
{
    switch (value.GetKind()) {
    case DataTableValue::kFloat: thread->PushNumber(value.AsFloat()); return 1;
    case DataTableValue::kInt: thread->PushNumber(value.AsInt()); return 1;
    case DataTableValue::kUint: thread->PushNumber(static_cast<uint32_t>(value.AsInt())); return 1;
    case DataTableValue::kBool: thread->PushBoolean(value.AsFlagByte() != 0); return 1;
    case DataTableValue::kString: thread->PushString(value.GetString()); return 1;
    case DataTableValue::kTable: PushEntries(thread, *value.GetTable()); return 1;
    }
    LuaAssert(thread, false, "Unsupported type for data table! %d", value.GetKind());
    return 0;
}

int __cdecl PushValueOfTable(cIGZLua5Thread *thread, cITSDataTables *tables, int32_t firstArgument)
{
    const auto table = static_cast<int32_t>(thread->ToUnsigned(firstArgument));
    const DataTableValue key = ReadKey(thread, firstArgument + 1);
    DataTableValue value;
    if (tables->GetValue(table, key, &value)) return PushTableValue(thread, value);
    thread->PushNil();
    return 1;
}

int __cdecl GetObjectTableValue(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    return PushValueOfTable(thread, ObjectArgument(thread)->GetDataTables(), 2);
}

int __cdecl GetNeighborTableValue(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    return PushValueOfTable(thread, TablesOf(NeighborArgument(thread)), 2);
}

// ---- cTSLuaWeatherInfo ----

bool cTSLuaWeatherInfo::Init(lua_State *)
{
    mWeather = static_cast<cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo());
    return true;
}

int cTSLuaWeatherInfo::GetSeason(lua_State *state) { return PushInteger(state, mWeather->GetSeason()); }

int cTSLuaWeatherInfo::SetSeason(lua_State *state)
{
    mWeather->SetSeason(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetSeasonQuadrant(lua_State *state) { return PushInteger(state, mWeather->GetSeasonQuadrant()); }

int cTSLuaWeatherInfo::SetSeasonQuadrant(lua_State *state)
{
    mWeather->SetSeasonQuadrant(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetSeasonDaysStandard(lua_State *state) { return PushInteger(state, mWeather->GetSeasonDaysStandard()); }

int cTSLuaWeatherInfo::SetSeasonDaysStandard(lua_State *state)
{
    mWeather->SetSeasonDaysStandard(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetSeasonDaysAdditional(lua_State *state) { return PushInteger(state, mWeather->GetSeasonDaysAdditional()); }

int cTSLuaWeatherInfo::SetSeasonDaysAdditional(lua_State *state)
{
    mWeather->SetSeasonDaysAdditional(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetPrecipitationType(lua_State *state) { return PushInteger(state, mWeather->GetPrecipitationType()); }

int cTSLuaWeatherInfo::SetPrecipitationType(lua_State *state)
{
    mWeather->SetPrecipitationType(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetPrecipitationIntensity(lua_State *state) { return PushInteger(state, mWeather->GetPrecipitationIntensity()); }

int cTSLuaWeatherInfo::SetPrecipitationIntensity(lua_State *state)
{
    mWeather->SetPrecipitationIntensity(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetAccumulationLevel(lua_State *state) { return PushInteger(state, mWeather->GetAccumulationLevel()); }

int cTSLuaWeatherInfo::SetAccumulationLevel(lua_State *state)
{
    mWeather->SetAccumulationLevel(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetAccumulationType(lua_State *state) { return PushInteger(state, mWeather->GetAccumulationType()); }

int cTSLuaWeatherInfo::SetAccumulationType(lua_State *state)
{
    mWeather->SetAccumulationType(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetTemperature(lua_State *state)
{
    ThreadOf(state)->PushNumber(mWeather->GetTemperature());
    return 1;
}

int cTSLuaWeatherInfo::SetTemperature(lua_State *state)
{
    mWeather->SetTemperature(static_cast<int32_t>(FirstArgument(state)));
    return 0;
}

int cTSLuaWeatherInfo::GetSkyClarity(lua_State *state) { return PushInteger(state, mWeather->GetSkyClarity()); }

int cTSLuaWeatherInfo::SetSkyClarity(lua_State *state)
{
    mWeather->SetSkyClarity(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::GetPondFrozenState(lua_State *state) { return PushInteger(state, mWeather->GetPondFrozenState()); }

int cTSLuaWeatherInfo::SetPondFrozenState(lua_State *state)
{
    mWeather->SetPondFrozenState(FirstArgument(state), kAnnounce);
    return 0;
}

int cTSLuaWeatherInfo::IsCameraIndoors(lua_State *state) { return PushBoolean(ThreadOf(state), mWeather->GetDaytime() != 0); }

// ---- cTSLuaDataTables ----

void cTSLuaDataTables::AssertTable(cIGZLua5Thread *thread, bool found, int32_t table)
{
    LuaAssert(thread, found, "Table with id %d does not exist for %s", table, GetOwnerText());
}

const DataTableMap &cTSLuaDataTables::EntriesOf(cIGZLua5Thread *thread, int32_t table)
{
    const cITSDataTables::Entries *const entries = mTables->GetEntries(table);
    AssertTable(thread, entries != nullptr, table);
    return *reinterpret_cast<const DataTableMap *>(entries); // cITSDataTables::Entries is a view of one
}

int cTSLuaDataTables::NewTable(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    cRZString name(thread->ToString(2));
    const bool added = mTables->AddTable(table, &name);
    LuaAssert(thread, added, "Unable to create a new data table with id %d for %s--table already exists!", table, GetOwnerText());
    return 0;
}

int cTSLuaDataTables::RemoveTable(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    return PushBoolean(thread, mTables->RemoveTable(TableArgument(thread)));
}

int cTSLuaDataTables::ClearTable(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    return PushBoolean(thread, mTables->ClearTable(TableArgument(thread)));
}

int cTSLuaDataTables::HasTable(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    return PushBoolean(thread, mTables->HasTable(TableArgument(thread)));
}

int cTSLuaDataTables::RemoveAll(lua_State *)
{
    mTables->Clear();
    return 0;
}

int cTSLuaDataTables::GetTableIds(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t result = thread->GetTop();
    cITSDataTables::TableIds ids;
    mTables->GetTableIds(&ids);
    int32_t position = 0;
    for (const int32_t id : ids) SetNumber(thread, result, ++position, id);
    return 1;
}

int cTSLuaDataTables::GetTableKeys(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    thread->NewTable();
    const int32_t result = thread->GetTop();
    int32_t position = 0;
    for (const auto &[key, value] : EntriesOf(thread, table)) {
        thread->PushNumber(++position);
        PushTableValue(thread, key);
        thread->RawSet(result);
    }
    return 1;
}

int cTSLuaDataTables::GetTableValues(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    thread->NewTable();
    const int32_t result = thread->GetTop();
    int32_t position = 0;
    for (const auto &[key, value] : EntriesOf(thread, table)) {
        thread->PushNumber(++position);
        PushTableValue(thread, value);
        thread->RawSet(result);
    }
    return 1;
}

int cTSLuaDataTables::GetTableCopy(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    thread->NewTable();
    const int32_t result = thread->GetTop();
    for (const auto &[key, value] : EntriesOf(thread, table)) {
        PushTableValue(thread, key);
        PushTableValue(thread, value);
        thread->RawSet(result);
    }
    return 1;
}

int cTSLuaDataTables::SetTableFromCopy(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    const DataTableMap entries = ReadEntries(thread, 2);
    AssertTable(thread, mTables->SetTable(table, &entries), table);
    return 0;
}

int cTSLuaDataTables::GetTableValue(lua_State *state) { return PushValueOfTable(ThreadOf(state), mTables.Get(), 1); }

int cTSLuaDataTables::SetTableValue(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    const DataTableValue key = ReadKey(thread, 2);
    DataTableValue value;
    ReadTableValue(thread, 3, &value, NumberKind::kFloat);
    AssertTable(thread, mTables->SetValue(table, key, value), table);
    return 0;
}

int cTSLuaDataTables::SetTableValueAsInt(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    const DataTableValue key = ReadKey(thread, 2);
    DataTableValue value;
    ReadTableValue(thread, 3, &value, NumberKind::kInt);
    AssertTable(thread, mTables->SetValue(table, key, value), table);
    return 0;
}

int cTSLuaDataTables::RemoveTableValue(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    AssertTable(thread, mTables->RemoveEntry(table, ReadKey(thread, 2)), table);
    return 0;
}

int cTSLuaDataTables::HasTableValue(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    return PushBoolean(thread, mTables->HasEntry(table, ReadKey(thread, 2)));
}

int cTSLuaDataTables::GetTableName(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    cRZString name;
    AssertTable(thread, mTables->GetName(table, &name), table);
    thread->PushString(name.ToChar());
    return 1;
}

int cTSLuaDataTables::SetTableName(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t table = TableArgument(thread);
    cRZString name(thread->ToString(2));
    AssertTable(thread, mTables->SetName(table, &name), table);
    return 0;
}

// ---- cTSLuaObjectDataTables ----

bool cTSLuaObjectDataTables::Init(lua_State *state)
{
    mObject = ObjectArgument(ThreadOf(state));
    mTables = mObject->GetDataTables();
    mOwnerText.Sprintf("%s (%d)", mObject->GetName(), static_cast<int16_t>(mObject->GetObjectId()));
    return true;
}

bool cTSLuaObjectDataTables::Shutdown(lua_State *)
{
    mObject = nullptr;
    mTables = nullptr;
    return true;
}

// ---- cTSLuaNeighborDataTables ----

bool cTSLuaNeighborDataTables::Init(lua_State *state)
{
    mNeighbor = NeighborArgument(ThreadOf(state));
    mTables = TablesOf(mNeighbor.Get());
    auto *const character = static_cast<cITSObjectSelector *>(mNeighbor->GetPersonData());
    mOwnerText.Sprintf("%s (%d)", character->GetNameText(), static_cast<int16_t>(mNeighbor->GetId()));
    return true;
}

bool cTSLuaNeighborDataTables::Shutdown(lua_State *)
{
    mNeighbor = nullptr;
    mTables = nullptr;
    return true;
}

} // namespace nTSSimulatorLua
