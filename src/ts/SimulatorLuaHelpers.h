#pragma once
#include "gz/cGZLua5Api.h"
#include "gz/cIGZLua5Thread.h"
#include "ts/cTSLuaBinding.h"

#include <cstdint>

class cITSBaseLotInfo;
class cITSGameStateController;
class cITSLotInfo;
class cITSNeighbor;
class cITSNeighborhoodGroupData;
class cITSObject;
class cITSPerson;
namespace ifaces { class GscObjectTable; }

// What the classes a simulator script can make (the SimulatorLua*.h files) and its functions (SimulatorLuaUtilities.h) share:
// reporting an error to the script, handing numbers to it, and finding the objects of the game. RVAs are 1.18.0.187.
namespace nTSSimulatorLua {

// The codes of the errors a script fails with (ScriptContext::errorCode).
enum ScriptErrorCode : uint16_t {
    kErrorBadAttribute = 0x06,
    kErrorBadMotive = 0x1a,
    kErrorNotAPerson = 0x1c,
    kErrorBadDefinitionField = 0x23,
    kErrorNoNeighbor = 0x37,
    kErrorNoInventory = 0x57,
    kErrorBadPropertyIndex = 0x58,
    kErrorBadInventoryKind = 0x59,
    kErrorNoObjectDefinition = 0x7a,
    kErrorNoFamily = 0x9a,
    kErrorAssertion = 0x9b,
};

// Reports the code and raises a script error, which ends the calling function.
void RaiseScriptError(cIGZLua5Thread *thread, ScriptErrorCode code);
// 0x56c1d0 (__cdecl): raises a script error with the message made from `format` unless `ok`.
void __cdecl LuaAssert(cIGZLua5Thread *thread, bool ok, const char *format, ...);

extern const char kNoSuchLot[];                // a lot id
extern const char kNoNeighborhoodForLot[];     // a lot id
extern const char kNoSuchObject[];             // an object id

// table[key] = value, for the table at the stack's `table`.
void SetNumber(cIGZLua5Thread *thread, int32_t table, int32_t key, int32_t value);
void SetNumber(cIGZLua5Thread *thread, int32_t table, const char *key, int32_t value);
void SetString(cIGZLua5Thread *thread, int32_t table, const char *key, const char *value);

// What the globals of the simulator give. Null when there is no such object.
cITSGameStateController *GameState();
cITSNeighborhoodGroupData *NeighborhoodGroup();
ifaces::GscObjectTable *ObjectTable();
cITSNeighbor *FindNeighbor(uint32_t id);
cITSObject *FindObject(uint32_t id);
cITSPerson *FindPerson(uint32_t objectId);

cITSBaseLotInfo *BaseInfo(cITSLotInfo *lot);

// The constructor function of a class: `Class.new(...)` in a script. (cTSLuaWrapper's own constructor, which all of them inherit, is
// 0xb65840.)
template <class T> int __cdecl CreateObject(lua_State *state)
{
    return nTSLua::PushNewObject(new T, T::kClassName, state);
}

} // namespace nTSSimulatorLua
