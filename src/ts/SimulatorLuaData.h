#pragma once
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cTSLuaBinding.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSWeatherInfo.h"

#include <cstddef>
#include <cstdint>

class cIGZLua5Thread;

// The data a simulator script can read and change through an instance: the current season and weather, and the data tables of an object
// or of a character of the neighbourhood (cITSDataTables). A method takes its arguments from the stack (1 is the first) and answers the
// number of its results. RVAs are 1.18.0.187.
namespace nTSSimulatorLua {

// Constructor function 0x560330. The setters announce the change, except the temperature's, which is never announced.
class cTSLuaWeatherInfo : public nTSLua::cTSLuaObject {
public:
    static constexpr char kClassName[] = "WeatherInfo";
    static constexpr uint32_t kOriginalVTable = 0xdd6c4c;

    ~cTSLuaWeatherInfo() noexcept override {} // deleting destructor 0x55e930

    // cTSLuaObject.
    bool Init(lua_State *state) override;                                     // 0x56b0a0
    bool Shutdown(lua_State *) override { mWeather = nullptr; return true; }  // folded 0x572920

    int GetSeason(lua_State *state);                 // 0x5677d0
    int SetSeason(lua_State *state);                 // 0x571bd0
    int GetSeasonQuadrant(lua_State *state);         // 0x567900
    int SetSeasonQuadrant(lua_State *state);         // 0x571c60
    int GetSeasonDaysStandard(lua_State *state);     // 0x567850
    int SetSeasonDaysStandard(lua_State *state);     // 0x571c30
    int GetSeasonDaysAdditional(lua_State *state);   // 0x567810
    int SetSeasonDaysAdditional(lua_State *state);   // 0x571c00
    int GetPrecipitationType(lua_State *state);      // 0x566f80
    int SetPrecipitationType(lua_State *state);      // 0x5713d0
    int GetPrecipitationIntensity(lua_State *state); // 0x566f40
    int SetPrecipitationIntensity(lua_State *state); // 0x5713a0
    int GetAccumulationLevel(lua_State *state);      // 0x560fa0
    int SetAccumulationLevel(lua_State *state);      // 0x570360
    int GetAccumulationType(lua_State *state);       // 0x560fe0
    int SetAccumulationType(lua_State *state);       // 0x570390
    int GetTemperature(lua_State *state);            // 0x568ab0
    int SetTemperature(lua_State *state);            // 0x5722d0
    int GetSkyClarity(lua_State *state);             // 0x567c50
    int SetSkyClarity(lua_State *state);             // 0x571d00
    int GetPondFrozenState(lua_State *state);        // 0x566f00
    int SetPondFrozenState(lua_State *state);        // 0x571370
    int IsCameraIndoors(lua_State *state);           // 0x56b330: answers the weather's daytime flag

private:
    cRZAutoRefCount<cITSWeatherInfo> mWeather; // +8
};
static_assert(sizeof(cTSLuaWeatherInfo) == 0xc);

// The tables of something, by number; each maps values to values. The first argument of a method is the table's number, unless it has
// none. A script's number becomes a float as a value and an integer as a key.
class cTSLuaDataTables : public nTSLua::cTSLuaObject {
public:
    ~cTSLuaDataTables() noexcept override {}

    int NewTable(lua_State *state);           // 0x560420: name
    int RemoveTable(lua_State *state);        // 0x56fdb0: whether there was one
    int ClearTable(lua_State *state);         // 0x55f4c0: the same
    int HasTable(lua_State *state);           // 0x56a2f0
    int RemoveAll(lua_State *state);          // 0x56fb60: no arguments
    int GetTableIds(lua_State *state);        // 0x568400: no arguments; {number, ...}
    int GetTableKeys(lua_State *state);       // 0x5684f0: {key, ...}
    int GetTableValues(lua_State *state);     // 0x5688b0: {value, ...}, in the order of the keys
    int GetTableCopy(lua_State *state);       // 0x568140: {[key] = value, ...}
    int SetTableFromCopy(lua_State *state);   // 0x571eb0: such a table, for the entries there were
    int GetTableValue(lua_State *state);      // 0x5687f0: key; nil without an entry
    int SetTableValue(lua_State *state);      // 0x572130: key, value
    int SetTableValueAsInt(lua_State *state); // 0x572200: the same, a number kept as an integer
    int RemoveTableValue(lua_State *state);   // 0x56fdf0: key
    int HasTableValue(lua_State *state);      // 0x56a330: key
    int GetTableName(lua_State *state);       // 0x5686f0
    int SetTableName(lua_State *state);       // 0x571ff0: name

protected:
    // Whose tables these are, for the errors: its name and id.
    virtual const char *GetOwnerText() = 0; // slot 12

    cRZAutoRefCount<cITSDataTables> mTables; // +8

private:
    const DataTableMap &EntriesOf(cIGZLua5Thread *thread, int32_t table);
    void AssertTable(cIGZLua5Thread *thread, bool found, int32_t table);
};

// Constructor function 0x5600f0.
class cTSLuaObjectDataTables : public cTSLuaDataTables {
public:
    static constexpr char kClassName[] = "ObjectDataTable";
    static constexpr uint32_t kOriginalVTable = 0xdd6f28;

    ~cTSLuaObjectDataTables() noexcept override {} // deleting destructor 0x55e6e0

    // cTSLuaObject.
    bool Init(lua_State *state) override;     // 0x56ae30: the object's id
    bool Shutdown(lua_State *state) override; // folded 0x5729a0

protected:
    const char *GetOwnerText() override { return mOwnerText.ToChar(); } // folded 0x5623e0

private:
    cRZAutoRefCount<cITSObject> mObject; // +0xc
    cRZString mOwnerText;                // +0x10
};
static_assert(sizeof(cTSLuaObjectDataTables) == 0x30);

// Constructor function 0x55fed0.
class cTSLuaNeighborDataTables : public cTSLuaDataTables {
public:
    static constexpr char kClassName[] = "NeighborDataTable";
    static constexpr uint32_t kOriginalVTable = 0xdd7074;

    ~cTSLuaNeighborDataTables() noexcept override {} // deleting destructor 0x55e520

    // cTSLuaObject.
    bool Init(lua_State *state) override;     // 0x56a810: the neighbour's id
    bool Shutdown(lua_State *state) override; // folded 0x5729a0

protected:
    const char *GetOwnerText() override { return mOwnerText.ToChar(); } // folded 0x5623e0

private:
    cRZAutoRefCount<cITSNeighbor> mNeighbor; // +0xc
    cRZString mOwnerText;                    // +0x10
};
static_assert(sizeof(cTSLuaNeighborDataTables) == 0x30);

// What a number of a script becomes in a data table.
enum class NumberKind : int32_t { kFloat = 0, kInt = 1, kUint = 2 };

// 0x562c00 (__cdecl): the script's value at `index`, a table with all it holds. Raises a script error for a function and the like.
bool __cdecl ReadTableValue(cIGZLua5Thread *thread, int32_t index, DataTableValue *out, NumberKind numbers);
// 0x56d040 (__cdecl): leaves the value on the stack, a table as a new one; answers 1.
int __cdecl PushTableValue(cIGZLua5Thread *thread, const DataTableValue &value);
// 0x5694c0 (__cdecl): the entry of the table and the key given by the arguments from `firstArgument` on, or nil; answers 1.
int __cdecl PushValueOfTable(cIGZLua5Thread *thread, cITSDataTables *tables, int32_t firstArgument);

// The library nDataTable: an entry of a table without an instance.
int __cdecl GetObjectTableValue(lua_State *state);   // 0x5695f0: object id, table, key
int __cdecl GetNeighborTableValue(lua_State *state); // 0x569580: neighbour id, table, key

} // namespace nTSSimulatorLua
