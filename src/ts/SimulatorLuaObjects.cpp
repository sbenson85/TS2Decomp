#include "ts/SimulatorLuaObjects.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulatorLuaScriptParser.h" // ScriptContext

namespace nTSSimulatorLua {

namespace {

constexpr uint32_t kFlagToBeDeleted = 0x10000;
constexpr uint32_t kFlagBeingDeleted = 0x20000;

} // namespace

cITSObject *FindAnyObject(uint32_t id)
{
    return static_cast<cITSObject *>(ObjectTable()->FindObject(static_cast<int32_t>(id)));
}

void RequireObject(cIGZLua5Thread *thread, const cITSObject *object, uint32_t id)
{
    LuaAssert(thread, object != nullptr, "Could not find object: %d", id);
}

cITSObject *FindRequiredObject(cIGZLua5Thread *thread, uint32_t id)
{
    cITSObject *const object = FindObject(id);
    RequireObject(thread, object, id);
    return object;
}

cITSObjectSelector *FindDefinition(uint32_t guid)
{
    return static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
}

cITSObjectSelector *FindRequiredDefinition(cIGZLua5Thread *thread, uint32_t guid)
{
    cITSObjectSelector *const definition = FindDefinition(guid);
    if (!definition) RaiseScriptError(thread, kErrorNoObjectDefinition);
    return definition;
}

bool IsBeingDeleted(cITSObject *candidate)
{
    return candidate->TestFlags(kFlagToBeDeleted) || candidate->TestFlags(kFlagBeingDeleted);
}

ScriptContext &ContextOf(cIGZLua5Thread *thread) { return *static_cast<ScriptContext *>(thread->GetUserData()); }

cITSPerson *RunningPerson(cIGZLua5Thread *thread)
{
    cRZAutoRefCount<cITSPerson> person;
    // DEVIATION(ub-fix): 0x56c911, 0x56cd39 the original asks for the person of a script no object runs too.
    if (cITSObject *const object = ContextOf(thread).object.Get()) object->QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    return person.Get(); // the object keeps it
}

int16_t ShortArgument(cIGZLua5Thread *thread, int32_t argument) { return static_cast<int16_t>(thread->ToUnsigned(argument)); }

} // namespace nTSSimulatorLua
