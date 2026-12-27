#include "ts/SimulatorLuaHelpers.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "ifaces/GscObjectTable.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulatorLuaScriptParser.h" // ScriptContext

#include <cstdarg>
#include <cstdio>

namespace nTSSimulatorLua {

const char kNoSuchLot[] = "Lot with id %d does not exist!";
const char kNoNeighborhoodForLot[] = "Unable to find associated neighborhood for lot %d!";
const char kNoSuchObject[] = "Could not find object: %d";

namespace {

void SetErrorCode(cIGZLua5Thread *thread, ScriptErrorCode code)
{
    static_cast<ScriptContext *>(thread->GetUserData())->errorCode = code;
}

} // namespace

void RaiseScriptError(cIGZLua5Thread *thread, ScriptErrorCode code)
{
    SetErrorCode(thread, code);
    thread->Error("Object Error running script!");
}

void __cdecl LuaAssert(cIGZLua5Thread *thread, bool ok, const char *format, ...)
{
    if (ok) return;
    char message[0x800];
    va_list arguments;
    va_start(arguments, format);
    // DEVIATION(ub-fix): 0x56c217 the original leaves a message that fills the buffer without its end (the old _vsnprintf).
    std::vsnprintf(message, sizeof message, format, arguments);
    va_end(arguments);
    SetErrorCode(thread, kErrorAssertion);
    thread->Error(message);
}

void SetNumber(cIGZLua5Thread *thread, int32_t table, int32_t key, int32_t value)
{
    thread->PushNumber(key);
    thread->PushNumber(value);
    thread->RawSet(table);
}

void SetNumber(cIGZLua5Thread *thread, int32_t table, const char *key, int32_t value)
{
    thread->PushString(key);
    thread->PushNumber(value);
    thread->RawSet(table);
}

void SetString(cIGZLua5Thread *thread, int32_t table, const char *key, const char *value)
{
    thread->PushString(key);
    thread->PushString(value);
    thread->RawSet(table);
}

cITSGameStateController *GameState() { return As<cITSGameStateController>(GetGameStateController()); }

cITSNeighborhoodGroupData *NeighborhoodGroup()
{
    return static_cast<cITSNeighborhoodGroupData *>(TSGlobals()->GetUnidentified34());
}

ifaces::GscObjectTable *ObjectTable() { return TSGlobals()->GetObjectTable(); }

cITSNeighbor *FindNeighbor(uint32_t id)
{
    auto *const manager = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    return static_cast<cITSNeighbor *>(manager->GetNeighbor(static_cast<int32_t>(id), true));
}

cITSObject *FindObject(uint32_t id) { return As<cITSObject>(ObjectTable()->GetObjectById(static_cast<int32_t>(id))); }

cITSPerson *FindPerson(uint32_t objectId)
{
    cITSObject *const object = FindObject(objectId);
    if (!object) return nullptr;
    cRZAutoRefCount<cITSPerson> person;
    object->QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    return person.Get(); // the object table keeps it
}

cITSBaseLotInfo *BaseInfo(cITSLotInfo *lot) { return static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()); }

} // namespace nTSSimulatorLua
