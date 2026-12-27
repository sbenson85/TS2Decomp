#include "ts/SimulatorLuaDataAccess.h"

#include "audio/cTSAudioEvent.h"        // cITSAudioEvent
#include "audio/cTSAudioMusicManager.h" // the player's own radio stations
#include "game/vtable.h"                // As: views what the globals give as the hand-written interfaces
#include "gz/cGZLua5Internals.h"        // ThreadOf
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/StringKeyParser.h" // rzstring::LowerCase
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // FindNodeByName
#include "simantics/SimGeometry.h"
#include "simantics/TreeFrame.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/SimulatorLuaObjects.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cITSSlot.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSSimulatorLuaScriptParser.h" // ScriptContext
#include "world/WorldTileMath.h"

#include <algorithm>
#include <cmath>
#include <optional>

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua::nDataAccess {

namespace {

constexpr uint32_t kMotiveCount = 16;
constexpr int32_t kNeighborQueryCount = 11; // cITSNeighborManager::QueryNeighbor
constexpr int32_t kSimulatorGlobalCount = 60;

cITSPerson *RequiredPerson(cIGZLua5Thread *thread, int16_t id)
{
    cITSPerson *const person = FindPerson(id);
    if (!person) RaiseScriptError(thread, kErrorNotAPerson);
    return person;
}

cITSNeighbor *RequiredNeighbor(cIGZLua5Thread *thread, int16_t id)
{
    cITSNeighbor *const neighbor = FindNeighbor(id);
    if (!neighbor) RaiseScriptError(thread, kErrorNoNeighbor);
    return neighbor;
}

} // namespace

// ---- people and neighbours ----

int __cdecl SetPersonData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const int16_t index = ShortArgument(thread, 2);
    const uint32_t value = thread->ToUnsigned(3);
    RequiredPerson(thread, id)->SetPersonData(index, value, 1);
    return 0;
}

int __cdecl GetPersonData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const int16_t index = ShortArgument(thread, 2);
    thread->PushNumber(static_cast<int16_t>(RequiredPerson(thread, id)->GetPersonData(index, 1)));
    return 1;
}

int __cdecl SetPersonMotive(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const uint32_t motive = thread->ToUnsigned(2);
    const int32_t value = thread->ToInteger(3);
    cITSPerson *const person = RequiredPerson(thread, id);
    if (motive >= kMotiveCount) RaiseScriptError(thread, kErrorBadMotive);
    person->SetMotive(motive, static_cast<float>(value));
    return 0;
}

int __cdecl GetPersonMotive(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const uint32_t motive = thread->ToUnsigned(2);
    cITSPerson *const person = RequiredPerson(thread, id);
    if (motive >= kMotiveCount) RaiseScriptError(thread, kErrorBadMotive);
    thread->PushNumber(static_cast<int32_t>(person->GetMotive(motive)));
    return 1;
}

int __cdecl SetNeighborPersonData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const int16_t index = ShortArgument(thread, 2);
    const uint32_t value = thread->ToUnsigned(3);
    RequiredNeighbor(thread, id)->SetAttribute(index, static_cast<uint16_t>(value));
    return 0;
}

int __cdecl GetNeighborPersonData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const int16_t index = ShortArgument(thread, 2);
    thread->PushNumber(static_cast<int16_t>(RequiredNeighbor(thread, id)->GetAttribute(index)));
    return 1;
}

// ---- objects ----

int __cdecl SetObjectData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const uint32_t index = thread->ToUnsigned(2);
    const uint32_t value = thread->ToUnsigned(3);
    FindRequiredObject(thread, id)->SetAttribute(index, value);
    return 0;
}

int __cdecl GetObjectData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const uint32_t index = thread->ToUnsigned(2);
    thread->PushNumber(static_cast<int16_t>(FindRequiredObject(thread, id)->GetAttribute(index)));
    return 1;
}

int __cdecl GetObjectIdInSlot(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const int16_t index = ShortArgument(thread, 2);
    auto *const slot = static_cast<cITSObjectSlot *>(FindRequiredObject(thread, id)->GetSlot(index));
    if (!slot) RaiseScriptError(thread, kErrorEmptySlot);
    thread->PushNumber(slot->GetOccupantId());
    return 1;
}

namespace {

// The two kinds of attributes of an object: its own, and those of the behaviour it shares with others.
struct AttributeAccess {
    int16_t (cITSObject::*count)();
    int16_t (cITSObject::*get)(uint32_t index);
    void (cITSObject::*set)(uint32_t index, uint32_t value);
};
constexpr AttributeAccess kOwnAttributes{&cITSObject::GetOwnerWordCount, &cITSObject::GetOwnerWord, &cITSObject::SetOwnerWord};
constexpr AttributeAccess kSemiAttributes{&cITSObject::GetOwner2WordCount, &cITSObject::GetOwner2Word, &cITSObject::SetOwner2Word};

cITSObject *ObjectWithAttribute(cIGZLua5Thread *thread, const AttributeAccess &access, int16_t id, int16_t index)
{
    cITSObject *const object = FindRequiredObject(thread, id);
    if (index >= (object->*access.count)()) RaiseScriptError(thread, kErrorBadAttribute);
    return object;
}

int SetAttribute(lua_State *state, const AttributeAccess &access)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const int16_t index = ShortArgument(thread, 2);
    const uint32_t value = thread->ToUnsigned(3);
    (ObjectWithAttribute(thread, access, id, index)->*access.set)(static_cast<uint16_t>(index), value);
    return 0;
}

int PushAttribute(lua_State *state, const AttributeAccess &access)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const int16_t index = ShortArgument(thread, 2);
    thread->PushNumber((ObjectWithAttribute(thread, access, id, index)->*access.get)(static_cast<uint16_t>(index)));
    return 1;
}

} // namespace

int __cdecl SetObjectAttribute(lua_State *state) { return SetAttribute(state, kOwnAttributes); }
int __cdecl GetObjectAttribute(lua_State *state) { return PushAttribute(state, kOwnAttributes); }
int __cdecl SetObjectSemiAttribute(lua_State *state) { return SetAttribute(state, kSemiAttributes); }
int __cdecl GetObjectSemiAttribute(lua_State *state) { return PushAttribute(state, kSemiAttributes); }

int __cdecl GetObjectName(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushString(FindRequiredObject(thread, thread->ToUnsigned(1))->GetName());
    return 1;
}

int __cdecl GetNumObjectArrays(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(static_cast<int16_t>(FindRequiredObject(thread, thread->ToUnsigned(1))->GetCinematicTargetCount()));
    return 1;
}

namespace {

// The array of the object that the first two arguments name.
TSObjectWordArray &ArrayArgument(cIGZLua5Thread *thread)
{
    const uint32_t id = thread->ToUnsigned(1);
    const int32_t index = thread->ToInteger(2);
    cITSObject *const object = FindRequiredObject(thread, id);
    if (index < 0 || index >= static_cast<int16_t>(object->GetCinematicTargetCount())) RaiseScriptError(thread, kErrorBadObjectArray);
    TSObjectWordArray *const array = object->GetCinematicTarget(static_cast<int16_t>(index));
    if (!array) RaiseScriptError(thread, kErrorBadObjectArray);
    return *array;
}

} // namespace

int __cdecl GetObjectArrayCopy(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const TSObjectWordArray &array = ArrayArgument(thread);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t key = 1;
    for (const int16_t value : array) SetNumber(thread, table, key++, value);
    return 1;
}

// (The original's array grows by 0x256300.)
int __cdecl SetObjectArray(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    TSObjectWordArray &array = ArrayArgument(thread);
    array.clear();
    thread->PushNil();
    while (thread->Next(3)) {
        array.push_back(static_cast<int16_t>(static_cast<int32_t>(thread->ToNumber(-1))));
        thread->Pop(1);
    }
    return 0;
}

int __cdecl GetObjectGroupID(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObject *const object = FindRequiredObject(thread, thread->ToUnsigned(1));
    thread->PushNumber(static_cast<int32_t>(object->GetUnidentified284()));
    return 1;
}

int __cdecl OverrideTreeTable(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t id = thread->ToUnsigned(1);
    const uint32_t instance = thread->ToUnsigned(2);
    const uint32_t source = thread->ToUnsigned(3);
    const bool force = thread->ToBoolean(4);
    cITSObject *const object = FindRequiredObject(thread, id);
    const bool isAnimated = static_cast<uint8_t>(object->HasActiveAnimationState()) != 0;
    if (isAnimated && force) {
        cITSPerson *const runner = RunningPerson(thread);
        LuaAssert(thread, !runner || !runner->IsInteractingWith(id),
                  "Cannot override tree table for object %d because person running tree has reference to it!", id);
    }
    bool isOverridden = false;
    if (!isAnimated || force)
        isOverridden = object->LoadInteractionTable(static_cast<uint8_t>(instance), static_cast<uint8_t>(source), 1);
    thread->PushBoolean(isOverridden);
    return 1;
}

// ---- object definitions ----

int __cdecl SetObjectDefinitionField(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = thread->ToUnsigned(1);
    const uint32_t field = thread->ToUnsigned(2);
    const int32_t value = thread->ToInteger(3);
    auto *const definition = As<cITSObjectDefinition>(FindRequiredDefinition(thread, guid)->GetDefinition());
    definition->SetField(field, value); // a field there is none of is no error here
    return 0;
}

int __cdecl GetObjectDefinitionField(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = thread->ToUnsigned(1);
    const uint32_t field = thread->ToUnsigned(2);
    auto *const definition = As<cITSObjectDefinition>(FindRequiredDefinition(thread, guid)->GetDefinition());
    int32_t value = 0;
    if (!definition->TryGetField(field, &value)) RaiseScriptError(thread, kErrorBadDefinitionField);
    thread->PushNumber(value);
    return 1;
}

namespace {

int PushCatalogText(lua_State *state, bool (cITSObjectSelector::*get)(cIGZString **))
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObjectSelector *const definition = FindRequiredDefinition(thread, thread->ToUnsigned(1));
    cRZAutoRefCount<cIGZString> text;
    if ((definition->*get)(text.AsOut()))
        thread->PushString(text->ToChar());
    else
        thread->PushNil();
    return 1;
}

} // namespace

int __cdecl GetCatalogName(lua_State *state) { return PushCatalogText(state, &cITSObjectSelector::GetCatalogName); }
int __cdecl GetCatalogDescription(lua_State *state) { return PushCatalogText(state, &cITSObjectSelector::GetCatalogText); }

int __cdecl GetMasterSelector(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(FindRequiredDefinition(thread, thread->ToUnsigned(1))->GetMaster()->GetGUID());
    return 1;
}

// ---- neighbours ----

int __cdecl GetNeighborData(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t id = ShortArgument(thread, 1);
    const int16_t query = ShortArgument(thread, 2);
    if (query >= kNeighborQueryCount) RaiseScriptError(thread, kErrorBadNeighborData);
    auto *const manager = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    thread->PushNumber(static_cast<int16_t>(manager->QueryNeighbor(id, query, nullptr)));
    return 1;
}

namespace {

// What one neighbour thinks of another: a row of values in the table of the first.
class Relationship {
public:
    Relationship(cIGZLua5Thread *thread, int16_t from, int16_t to)
        : mThread(thread), mFromId(from), mToId(to), mFrom(RequiredNeighbor(thread, from)), mTo(RequiredNeighbor(thread, to)),
          mTable(static_cast<cITSRelationshipTable *>(mFrom->GetRelationshipTable()))
    {
        if (!mTable) RaiseScriptError(thread, kErrorNoRelationships);
    }

    bool Has(int16_t index) const { return Unsigned(index) < mTable->GetValueCount(mToId); }
    uint32_t Get(int16_t index) const { return mTable->GetValue(mToId, Unsigned(index)); }
    // Makes the row long enough for the value; false when the table did not.
    bool MakeRoom(int16_t index)
    {
        mTable->SetValueCount(mFromId, mToId, Unsigned(index) + 1);
        return mTable->GetValueCount(mToId) >= Unsigned(index);
    }
    void Set(int16_t index, int16_t value)
    {
        if (!mTable->SetValue(mToId, Unsigned(index), Unsigned(value))) RaiseScriptError(mThread, kErrorBadNeighborData);
    }
    void MarkChanged() const
    {
        auto *const manager = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
        manager->MarkFamilyChanged(mFrom);
        manager->MarkFamilyChanged(mTo);
    }

private:
    // As the table takes numbers: a negative index is beyond every row.
    static uint32_t Unsigned(int32_t number) { return static_cast<uint32_t>(number); }

    cIGZLua5Thread *mThread;
    int32_t mFromId, mToId;
    cITSNeighbor *mFrom, *mTo;
    cITSRelationshipTable *mTable;
};

} // namespace

int __cdecl GetNeighborRelationship(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t top = thread->GetTop();
    const int16_t from = ShortArgument(thread, 1);
    const int16_t to = ShortArgument(thread, 2);
    const int16_t index = ShortArgument(thread, 3);
    const bool create = top > 3 && thread->ToBoolean(4);
    Relationship relationship(thread, from, to);
    if (create && !relationship.Has(index)) {
        if (!relationship.MakeRoom(index)) return 0;
        relationship.Set(index, 0);
    }
    if (relationship.Has(index))
        thread->PushNumber(relationship.Get(index));
    else
        thread->PushBoolean(false);
    return 1;
}

int __cdecl SetNeighborRelationship(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t from = ShortArgument(thread, 1);
    const int16_t to = ShortArgument(thread, 2);
    const int16_t index = ShortArgument(thread, 3);
    const int16_t value = ShortArgument(thread, 4);
    Relationship relationship(thread, from, to);
    if (!relationship.Has(index) && !relationship.MakeRoom(index)) return 0;
    relationship.Set(index, value);
    relationship.MarkChanged();
    return 0;
}

// ---- constants and globals ----

namespace {

// The table of constants of a behaviour, null for none.
cRZAutoRefCount<cITSBehaviorConstants> FindConstants(cITSBehavior *behavior, uint32_t table)
{
    cRZAutoRefCount<cITSBehaviorConstants> constants;
    if (behavior) behavior->GetConstants(table, cITSBehaviorConstants::kIid, constants.AsPPVoid());
    return constants;
}

std::optional<int32_t> CountConstants(cITSBehavior *behavior, uint32_t table)
{
    const cRZAutoRefCount<cITSBehaviorConstants> constants = FindConstants(behavior, table);
    if (!constants) return std::nullopt;
    return static_cast<int32_t>(constants->GetCount());
}

std::optional<int32_t> ReadConstant(cITSBehavior *behavior, uint32_t table, int32_t index)
{
    const cRZAutoRefCount<cITSBehaviorConstants> constants = FindConstants(behavior, table);
    if (!constants || index < 0 || index >= static_cast<int32_t>(constants->GetCount())) return std::nullopt;
    return constants->GetConstant(index);
}

int PushOrRaise(cIGZLua5Thread *thread, std::optional<int32_t> number)
{
    if (!number) RaiseScriptError(thread, kErrorBadConstant);
    thread->PushNumber(*number);
    return 1;
}

// Pushes a table of all the constants. False when there are none to look at.
bool PushConstants(cIGZLua5Thread *thread, cITSBehavior *behavior, uint32_t tableId)
{
    const cRZAutoRefCount<cITSBehaviorConstants> constants = FindConstants(behavior, tableId);
    if (!constants) return false;
    thread->NewTable();
    const int32_t table = thread->GetTop();
    const auto count = static_cast<int32_t>(constants->GetCount());
    for (int32_t i = 0; i < count; ++i) SetNumber(thread, table, i + 1, constants->GetConstant(i));
    return true;
}

// The behaviour whose tree runs the script.
cITSBehavior *RunningBehavior(cIGZLua5Thread *thread)
{
    cITSTreeStackElem *const frame = ContextOf(thread).frame.Get();
    // DEVIATION(ub-fix): 0x56179d, 0x56536d the original asks for the behaviour of a script no tree runs too; ours finds no constants.
    return frame ? static_cast<cITSBehavior *>(frame->GetOwner()) : nullptr;
}

} // namespace

int __cdecl GetConstant(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t table = thread->ToUnsigned(1);
    const int32_t index = thread->ToInteger(2);
    return PushOrRaise(thread, ReadConstant(RunningBehavior(thread), table, index));
}

int __cdecl GetNumConstants(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t table = thread->ToUnsigned(1);
    return PushOrRaise(thread, CountConstants(RunningBehavior(thread), table));
}

int __cdecl GetConstantWithGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = thread->ToUnsigned(1);
    const uint32_t table = thread->ToUnsigned(2);
    const int32_t index = thread->ToInteger(3);
    return PushOrRaise(thread, ReadConstant(FindRequiredDefinition(thread, guid)->GetBehavior(), table, index));
}

int __cdecl GetNumConstantsWithGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = thread->ToUnsigned(1);
    const uint32_t table = thread->ToUnsigned(2);
    return PushOrRaise(thread, CountConstants(FindRequiredDefinition(thread, guid)->GetBehavior(), table));
}

int __cdecl GetConstantsTableByGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = thread->ToUnsigned(1);
    const uint32_t table = thread->ToUnsigned(2);
    if (!PushConstants(thread, FindRequiredDefinition(thread, guid)->GetBehavior(), table)) RaiseScriptError(thread, kErrorBadConstant);
    return 1;
}

namespace {

cITSSimulator *Simulator() { return static_cast<cITSSimulator *>(TSGlobals()->GetSimulator()); }

void RequireGlobal(cIGZLua5Thread *thread, int32_t index)
{
    if (index < 0 || index >= kSimulatorGlobalCount) RaiseScriptError(thread, kErrorBadGlobal);
}

} // namespace

int __cdecl GetSimulatorGlobal(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t index = thread->ToInteger(1);
    RequireGlobal(thread, index);
    thread->PushNumber(Simulator()->GetGlobal(index));
    return 1;
}

int __cdecl SetSimulatorGlobal(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t index = thread->ToInteger(1);
    const uint32_t value = thread->ToUnsigned(2);
    RequireGlobal(thread, index);
    Simulator()->SetGlobal(static_cast<int16_t>(index), static_cast<int16_t>(value));
    return 0;
}

// ---- sounds ----

int __cdecl GetCustomStationNames(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    cRZAutoRefCount<cITSAudioMusicManager> music;
    QueryServiceInto<kAudioMusicManagerServiceId, kAudioMusicManagerIid>(music.AsPPVoid());
    if (!music) return 1;
    cITSAudioCustomPlaylistManager *const stations = music->GetPlaylistManager();
    if (!stations) return 1;
    const cITSAudioCustomPlaylistManager::PlaylistVector &playlists = *stations->GetPlaylists();
    const int32_t table = thread->GetTop();
    int32_t key = 1;
    for (const CustomPlaylist *const playlist : playlists) {
        thread->PushNumber(key++);
        thread->PushString(playlist->name->ToChar());
        thread->RawSet(table);
    }
    return 1;
}

namespace {

constexpr uint32_t kAudioEventClass = 0xcbc79579;  // the director's audio event class
constexpr uint32_t kPlayEvent = 0xcbc78960;        // the event id
constexpr uint32_t kSoundMessageType = 0xcc1533b9; // the message the event is sent as
constexpr uint32_t kSkeletonClass = 0xfa1c39f7, kSkeletonIid = 0xfa1c39ed; // cITSObject::QueryModelInterface
constexpr int32_t kNoSearchFlag = 0xf;             // FindNodeByName: branches with this flag are not searched

// The event's keys.
enum : uint32_t {
    kNameKey = 0x2bcb73fc, kRoomKey = 0x0c683d79, kLevelKey = 0x0c683d7d, kObjectIdKey = 0xabd5d0a2,
    kPersonData3aKey = 0xabd5ce41, kPersonData41Key = 0x8bd5ce44, kPersonData58Key = 0x2bd5ce4d,
    kPositionKey = 0xabcb73f3, kDirectionKey = 0xcbcb73f8,
};

// The person data the event has with it, and that which says a sound is not to come from below the ground.
constexpr uint32_t kPersonField3a = 0x3a, kPersonField41 = 0x41, kPersonField58 = 0x58, kGroundedField = 0x40;

// Where a sound comes from, and which way.
struct SoundPlace {
    float position[3]{};
    float direction[3]{};
};

// An object: where it stands, the way it faces (notch n is n eighths of a turn).
SoundPlace PlaceOf(cITSObject *source)
{
    SoundPlace place;
    const int32_t level = source->GetCategory();
    float made[3];
    std::copy_n(worldmath::FixedToPosition(made, source->GetFixedPosition(), level), 3, place.position);
    const float angle = static_cast<float>(source->GetFacingNotch()) * 3.14159265f * 0.25f;
    place.direction[0] = -static_cast<float>(std::sin(static_cast<double>(angle)));
    place.direction[1] = static_cast<float>(std::cos(static_cast<double>(angle)));
    return place;
}

// The model's reference, released through its virtual base when the scope ends.
struct SkeletonRef {
    RZAutoRef mRef{nullptr};
    SkeletonRef() = default;
    SkeletonRef(const SkeletonRef &) = delete;
    ~SkeletonRef() noexcept { mRef.ReleaseVirtualBase(); }
};

// A person: where the root joint of the skeleton is and the way it turns the up axis; for a model without that joint, the model's
// own place and its forward axis.
// ORIGINAL-BUG: 0x572dd7 the original scales the position by whatever is on the stack, and sends just that for a person without a
// model; ours sends the position, and zeros without a model.
SoundPlace PlaceOf(cITSObject *source, cITSPerson *person)
{
    SoundPlace place;
    SkeletonRef skeleton;
    if (source->QueryModelInterface(kSkeletonClass, kSkeletonIid, &skeleton.mRef.mObject)) {
        auto *const root = static_cast<nGZSceneGraph::cICompositionTreeNode *>(skeleton.mRef.mObject);
        nGZSceneGraph::cICompositionTreeNode *node = nGZSceneGraph::FindNodeByName("root_rot", root, kNoSearchFlag);
        place.direction[node ? 2 : 1] = 1.0f;
        if (!node) node = root;
        const nGZSceneGraph::cRigidTransform placement = node->GetWorldTransform();
        std::copy_n(placement.Translation(), 3, place.position);
        simgeom::RotateByQuaternion(place.direction, placement.Rotation());
    }
    float &height = place.position[2];
    if (static_cast<int16_t>(person->GetPersonData(kGroundedField, 1)) != 0 && !(height > 0.0f)) height = 0.0f;
    return place;
}

void SetPersonFields(cITSAudioEvent *event, cITSPerson *person)
{
    constexpr struct { uint32_t field, key; } kFields[] = {
        {kPersonField3a, kPersonData3aKey}, {kPersonField41, kPersonData41Key}, {kPersonField58, kPersonData58Key}};
    for (const auto &[field, key] : kFields)
        event->SetUint32(key, static_cast<uint32_t>(static_cast<int16_t>(person->GetPersonData(field, 1))));
}

// Sends the event that plays the sound for the object. False when the object is a person who is not there.
bool SendSound(int16_t id, const cRZString &name)
{
    cRZAutoRefCount<cITSAudioEvent> event;
    GZCOM()->GetClassObject(kAudioEventClass, cITSAudioEvent::kIid, event.AsPPVoid());
    const cRZAutoRefCount<cITSObject> object(FindAnyObject(id));
    // DEVIATION(ub-fix): 0x572c11, 0x572c23 the original does not check that there are an event and an object.
    if (!event || !object) return true;
    event->AsMessage()->SetIGZUnknown(object.Get());
    event->SetUint32(kRoomKey, static_cast<uint32_t>(static_cast<int16_t>(object->GetOwnerId())));
    event->SetSint32(kLevelKey, object->GetCategory() - 1);

    cRZAutoRefCount<cITSPerson> person;
    SoundPlace place;
    if (object->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) {
        if (!object->IsAvailable()) return false;
        SetPersonFields(event.Get(), person.Get());
        place = PlaceOf(object.Get(), person.Get());
    } else {
        place = PlaceOf(object.Get());
    }
    event->SetVector3(kPositionKey, place.position);
    event->SetVector3(kDirectionKey, place.direction);
    event->SetText(kNameKey, &name);
    event->SetUint32(kObjectIdKey, static_cast<uint32_t>(id));
    event->SetEventId(kPlayEvent);

    cRZAutoRefCount<cIGZMessage2> message;
    event->QueryInterface(cIGZMessage2::kIid, message.AsPPVoid());
    message->SetType(kSoundMessageType);
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessageSend(message.Get());
    return true;
}

} // namespace

int __cdecl StartSound(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const bool hasSound = GetCachedSoundProbe() != nullptr;
    const int16_t id = ShortArgument(thread, 1);
    cRZString name(thread->ToString(2));
    rzstring::LowerCase(name);
    // ORIGINAL-BUG: 0x572cde nothing is pushed for a person who is not there: the script gets the name of the sound.
    if (hasSound && !SendSound(id, name)) return 1;
    thread->PushBoolean(true);
    return 1;
}

} // namespace nTSSimulatorLua::nDataAccess

int16_t *__fastcall ObjectWordArrayAdapters::EmplaceReallocate(TSObjectWordArray *array, void *, int16_t *where, const int16_t *value)
{
    return &*array->emplace(array->begin() + (where - array->data()), *value);
}
