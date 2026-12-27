#pragma once
#include "ts/SimulatorLuaHelpers.h"

#include <cstdint>

class cIGZLua5Thread;
class cITSObject;
class cITSObjectSelector;

// What the object manager of the scripts (SimulatorLuaObjectManager.h), their data access functions (SimulatorLuaDataAccess.h) and
// their commands (SimulatorLuaCommands.h) share: finding objects and object definitions, and the errors about them.
namespace nTSSimulatorLua {

// More of the codes a script fails with.
constexpr ScriptErrorCode kErrorBadTemp{0x02};
constexpr ScriptErrorCode kErrorBadObjectData{0x07};
constexpr ScriptErrorCode kErrorBadTreeParameter{0x08};
constexpr ScriptErrorCode kErrorBadNeighborData{0x14}; // also: a relationship that cannot be set
constexpr ScriptErrorCode kErrorEmptySlot{0x1b};
constexpr ScriptErrorCode kErrorBadConstant{0x2e};
constexpr ScriptErrorCode kErrorBadLocal{0x33};
constexpr ScriptErrorCode kErrorBadGlobal{0x3f};
constexpr ScriptErrorCode kErrorNoRelationships{0x68};
constexpr ScriptErrorCode kErrorBadObjectArray{0x6c};
constexpr ScriptErrorCode kErrorBadArgumentCount{0x9f};
constexpr ScriptErrorCode kErrorNoInteraction{0xa0}; // no interaction whose advertisements are being weighed

// The object with the id (raw table lookup, including objects being deleted); FindObject in SimulatorLuaHelpers.h passes over those a script has no business with.
cITSObject *FindAnyObject(uint32_t id);
// Raises a script error unless there is the object / the definition.
void RequireObject(cIGZLua5Thread *thread, const cITSObject *object, uint32_t id);
cITSObject *FindRequiredObject(cIGZLua5Thread *thread, uint32_t id); // of the usable ones
cITSObjectSelector *FindDefinition(uint32_t guid);
cITSObjectSelector *FindRequiredDefinition(cIGZLua5Thread *thread, uint32_t guid);

bool IsBeingDeleted(cITSObject *candidate);

// Whom the script runs for, and the person that is (null for an object of another kind, or a script no object runs).
struct ScriptContext;
ScriptContext &ContextOf(cIGZLua5Thread *thread);
cITSPerson *RunningPerson(cIGZLua5Thread *thread);

// An argument that is a number of 16 bits, as ids and the indexes and values of the game's data are.
int16_t ShortArgument(cIGZLua5Thread *thread, int32_t argument);

} // namespace nTSSimulatorLua
