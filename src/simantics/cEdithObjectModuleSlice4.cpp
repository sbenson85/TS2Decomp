// cEdithObjectModule's object removal and the tables it keeps about objects: shutting down, removing one or every object,
// instances by definition, interaction groups, message handlers and object group ids.
#include "simantics/cEdithObjectModule.h"
#include "simantics/cEdithObjectModuleContainers.h"

#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/InteractionTable.h"
#include "ifaces/InteractionTableEntry.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h"
#include "rz/MessageIdSet.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/PrimSpatialHelpers.h"
#include "ts/cITSGlobals.h"

#include <algorithm>
#include <set>

namespace {

using namespace edithmodule;

// ---- other objects ----
// A tree table's slot 8 (cITSTreeTable::GetUnidentified10, cTSTreeTable.h): 0x10 for a table read from a resource, 0 for one
// made empty; only a table answering more than 0 is walked.
class LoadedTreeTableView : public padslots::PadAfter<cIGZUnknown, 5> {
public:
    virtual int32_t GetUnidentified10() = 0; // slot 8
};

// An entry of the +0x1aa0 vector (an object dialog), as removal sees it.
class DialogRemovalView : public padslots::PadAfter<cIGZUnknown, 6> {
public:
    virtual void Accept() = 0; // slot 9: its object is being removed
};
class DialogObjectView : public padslots::PadAfter<DialogRemovalView, 2> {
public:
    virtual ifaces::cTSObject *GetObject() = 0; // slot 12
};

constexpr uint32_t kMessageObjectDeleted = 0x82, kMessageAllObjectsDeleted = 0x84;
constexpr uint32_t kObjectFlagBeingDeleted = 0x40;
constexpr int32_t kObjectKindListed12 = 0x12, kObjectKindListed0d = 0xd;
// Erases the first element equal to `value`, releasing the reference held on it.
bool EraseCounted(CountedVector &counted, const void *value)
{
    const auto found = std::find_if(counted.begin(), counted.end(),
                                    [value](const cRZAutoRefCount<cIGZUnknown> &held) { return held.Get() == value; });
    if (found == counted.end()) return false;
    counted.erase(found);
    return true;
}

template <class T> void EraseFirst(T &container, int16_t value)
{
    const auto found = std::find(container.begin(), container.end(), value);
    if (found != container.end()) container.erase(found);
}

} // namespace

void cEdithObjectModule::Shutdown()
{
    AsContainer<MessageIdSet>(mMessageIds)
        .RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    AsRefVector(mObjectDialogs).Clear();

    if (mInitialized) {
        for (void **at = mObjectsBegin; at != mObjectsEnd; ++at) {
            if (*at) RemoveObject(static_cast<ifaces::cTSObject *>(*at));
        }
        InstancesByGuid &instances = AsContainer<InstancesByGuid>(mInstancesByGuid);
        for (const auto &[guid, objects] : instances) {
            if (!objects) continue;
            objects->ReleaseAndFree();
            delete objects;
        }
        instances.clear();
        // The objects vector: begin, end and capacity follow one another.
        reinterpret_cast<ServiceRefVector &>(mObjectsBegin).Clear();
        AsContainer<ObjectStates>(mObjectStates).clear();
        AsRefVector(mSelectablePersons).Clear();
        mInitialized = 0;
    }

    RemoveAllModules();
    ClearObjectGroups();
    if (cIGZUnknown *const held = mObjectIndexRecord) {
        mObjectIndexRecord = nullptr;
        held->Release();
    }
    AsContainer<OpaqueList>(mUnreadObjects).clear();
}

void cEdithObjectModule::RemoveAllObjects()
{
    AsRefVector(mPersons).Clear();
    AsRefVector(mSelectablePersons).Clear();
    AsRefVector(mObjectsOfKinds0d12).Clear();
    for (const auto &[guid, objects] : AsContainer<InstancesByGuid>(mInstancesByGuid)) {
        if (objects) objects->Clear();
    }

    auto *const server = static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer());
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    ListedObjects &listed = AsContainer<ListedObjects>(mObjectList);
    while (!listed.empty()) {
        const cRZAutoRefCount<ifaces::cTSObject> object(listed.front());
        if (!object) {
            listed.pop_front();
            continue;
        }
        object->RemoveFromContainerSlot(1, 1);
        message->SetType(kMessageObjectDeleted);
        message->SetData1(static_cast<uint32_t>(static_cast<int16_t>(object->GetObjectId())));
        server->MessageSend(message.Get());
        object->SetFlags(kObjectFlagBeingDeleted, 1);
        RemoveObject(object.Get());
    }
    AsContainer<ObjectIdList>(mPendingDeletes).clear();

    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    const auto count = static_cast<int32_t>(definitions->GetSelectorCount());
    for (int32_t i = 0; i < count; ++i) {
        ifaces::cITSObjectSelector *const selector = definitions->GetSelectorAt(i);
        if (selector->IsLoaded()) selector->SetKeepLoaded(false);
    }

    message->SetType(kMessageAllObjectsDeleted);
    message->SetData1(0);
    server->MessageSend(message.Get());
}

ServiceRefVector *cEdithObjectModule::GetObjectsOfDefinition(ifaces::cITSObjectSelector *definition)
{
    const auto guid = static_cast<int32_t>(definition->GetGUID());
    InstancesByGuid &instances = AsContainer<InstancesByGuid>(mInstancesByGuid);
    const auto found = instances.find(guid);
    if (found != instances.end()) return found->second;
    auto *const added = new ServiceRefVector{};
    instances[guid] = added;
    return added;
}

// Slot 48 (0x428240). The game's build splits it: 0x428259 is the body after the life stage test.
uint32_t cEdithObjectModule::GetInteractionGroups(uint32_t functionMask, int32_t lifeStage,
                                                  InteractionRangeList *outRanges)
{
    if (lifeStage >= static_cast<int32_t>(kLifeStageCount)) return 0;
    outRanges->clear();
    uint32_t count = 0;
    for (uint32_t function = 0; function < kObjectFunctionCount; ++function) {
        if (!(functionMask & (1u << function))) continue;
        const InteractionGroup &group = AsContainer<InteractionGroup>(mInteractionGroups[lifeStage][function]);
        outRanges->push_back(InteractionRange(group.begin(), group.end()));
        count += static_cast<uint32_t>(group.size());
    }
    return count;
}

void cEdithObjectModule::RegisterMessageHandler(ifaces::cTSObject *object, uint32_t messageId,
                                                const cIGZString *treeName)
{
    if (AsContainer<MessageIdSet>(mMessageIds).insert(messageId).second) {
        static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())
            ->AddNotification(As<ifaces::cIGZMessageTarget2>(static_cast<cIGZMessageTarget2 *>(this)), messageId);
    }
    HandlersByObject &handlers = AsContainer<HandlersByMessage>(mMessageHandlers)[messageId];
    cIGZString &name = handlers[static_cast<int16_t>(object->GetObjectId())];
    name = *treeName;
    AsContainer<MessageIdsByObject>(mObjectMessageIds)[static_cast<int16_t>(object->GetObjectId())].insert(messageId);
}

void cEdithObjectModule::UnregisterMessageHandler(ifaces::cTSObject *object, uint32_t messageId)
{
    const int32_t id = static_cast<int16_t>(object->GetObjectId());
    MessageIdsByObject &byObject = AsContainer<MessageIdsByObject>(mObjectMessageIds);
    const auto registered = byObject.find(id);
    if (registered == byObject.end()) return;
    const auto message = registered->second.find(messageId);
    if (message == registered->second.end()) return;

    HandlersByMessage &byMessage = AsContainer<HandlersByMessage>(mMessageHandlers);
    const auto handlers = byMessage.find(messageId);
    if (handlers != byMessage.end()) {
        handlers->second.erase(id);
        if (handlers->second.empty()) byMessage.erase(handlers);
    }
    registered->second.erase(message);
}

void cEdithObjectModule::RemoveObjectMessageHandlers(ifaces::cTSObject *object)
{
    const int32_t id = static_cast<int16_t>(object->GetObjectId());
    MessageIdsByObject &byObject = AsContainer<MessageIdsByObject>(mObjectMessageIds);
    const auto registered = byObject.find(id);
    if (registered == byObject.end()) return;

    HandlersByMessage &byMessage = AsContainer<HandlersByMessage>(mMessageHandlers);
    for (const uint32_t messageId : registered->second) {
        const auto handlers = byMessage.find(messageId);
        if (handlers == byMessage.end()) continue;
        handlers->second.erase(id);
        if (handlers->second.empty()) byMessage.erase(handlers);
    }
    byObject.erase(registered);
}

void cEdithObjectModule::CopyUnidentified1A44Entries(ServiceRefVector *outEntries)
{
    ServiceRefVector &entries = AsRefVector(mLotChangeBlockers);
    if (outEntries != &entries) outEntries->AssignCounted(entries.mFirst, entries.Size());
}

uint32_t cEdithObjectModule::GetTileWallMask(const uint8_t *tileBytes, int32_t direction)
{
    return primspatial::SpatialChecks::GetTileWallMask(tileBytes, direction);
}

int32_t cEdithObjectModule::CreateObjectGroup()
{
    const cRZAutoRefCount<cITSObjectGroup> group(new cTSObjectGroup);
    ObjectGroupMap &groups = AsContainer<ObjectGroupMap>(mObjectGroupsById);
    int32_t id = 0;
    for (auto entry = groups.begin(); entry != groups.end() && entry->first <= id; ++entry) ++id;
    groups[id] = group;
    return id;
}

void cEdithObjectModule::RemoveObjectGroup(int32_t id) { AsContainer<ObjectGroupMap>(mObjectGroupsById).erase(id); }

void cEdithObjectModule::RemoveObject(ifaces::cTSObject *object)
{
    const cRZAutoRefCount<ifaces::cTSObject> held(object);
    const auto number = static_cast<int16_t>(object->GetObjectId());
    void *&slot = mObjectsBegin[number - 1];
    if (slot != object) return;
    slot = nullptr;
    object->Release();

    EraseFirst(AsContainer<ObjectIdList>(mPendingDeletes), number);
    EraseFirst(AsContainer<ObjectIdList>(mFlaggedForDelete), number);
    AsContainer<ListedObjects>(mObjectList).remove(object);

    {
        cRZAutoRefCount<ifaces::cITSPerson> person;
        object->QueryInterface(kPersonIid, person.AsPPVoid());
        CountedVector &persons = AsContainer<CountedVector>(mPersons);
        if (person && EraseCounted(persons, person.Get())) UpdateSelectablePersons();
    }
    const int32_t kind = object->ObjectKind();
    if (kind == kObjectKindListed12 || kind == kObjectKindListed0d) {
        EraseCounted(AsContainer<CountedVector>(mObjectsOfKinds0d12), object);
    }

    RemoveFromInteractionGroups(object, nullptr);
    for (const uint32_t index : kGroupedFunctions) {
        ObjectGroup &group = mObjectGroupsBegin[index];
        const auto found = group.find(cRZAutoRefCount<ifaces::cTSObject>(object));
        if (found != group.end()) group.erase(found);
    }

    void **const entriesEnd = mLotChangeBlockers.mEnd;
    if (std::find(mLotChangeBlockers.mBegin, entriesEnd, static_cast<void *>(object)) != entriesEnd) {
        do {
            RemoveUnidentified1A44Entry(reinterpret_cast<cIGZUnknown *>(object));
        } while (std::find(mLotChangeBlockers.mBegin, mLotChangeBlockers.mEnd, static_cast<void *>(object)) !=
                 mLotChangeBlockers.mEnd);
    }

    const auto guid =
        static_cast<int32_t>(As<ifaces::cITSObjectSelector>(object->GetObjectInfo())->GetGUID());
    InstancesByGuid &instances = AsContainer<InstancesByGuid>(mInstancesByGuid);
    const auto found = instances.find(guid);
    if (found != instances.end()) EraseCounted(AsContainer<CountedVector>(*found->second), object);

    // The id is read here and not used.
    object->GetObjectId();
    for (cIQueuedObjectDialog **entry = mObjectDialogs.mBegin, **const end = mObjectDialogs.mEnd;
         entry != end; ++entry) {
        auto *const dialog = As<DialogObjectView>(*entry);
        if (dialog->GetObject() && dialog->GetObject() == object) dialog->Accept();
    }

    RemoveObjectMessageHandlers(object);
    RemoveTSObjectFromModules(object);
    object->Detach();

    const int32_t groupIndex = object->GetGroupIndex();
    if (groupIndex == -1) return;
    if (cITSObjectGroup *const group = As<cITSObjectGroup>(FindObjectGroupById(groupIndex))) {
        group->RemoveMember(static_cast<int16_t>(object->GetObjectId()));
        if (group->GetMemberCount() == 0) RemoveObjectGroup(groupIndex);
    }
}

void cEdithObjectModule::RemoveFromInteractionGroups(ifaces::cTSObject *object, ifaces::InteractionTable *extraTable)
{
    std::set<ifaces::InteractionTable *> tables;
    const auto add = [&tables](ifaces::InteractionTable *table) {
        if (table && As<LoadedTreeTableView>(table)->GetUnidentified10() > 0) tables.insert(table);
    };
    add(extraTable);
    add(object->GetInteractionTable(0));
    add(static_cast<ifaces::InteractionTable *>(
        As<ifaces::cITSObjectSelector>(object->GetObjectInfo())->GetTreeTable(false)));

    for (ifaces::InteractionTable *const table : tables) {
        const int32_t count = table->GetEntryCount();
        for (int32_t position = 0; position < count; ++position) {
            ifaces::InteractionTableEntry *const entry = table->GetEntryAt(position);
            for (uint32_t lifeStage = 0; lifeStage < kLifeStageCount; ++lifeStage) {
                for (uint32_t function = 0; function < kObjectFunctionCount; ++function) {
                    if (!entry->ProvidesFunction(function, lifeStage)) continue;
                    InteractionGroup &group = AsContainer<InteractionGroup>(mInteractionGroups[lifeStage][function]);
                    const cRZAutoRefCount<ifaces::cTSObject> key(object);
                    const auto found = group.find(key);
                    if (found != group.end()) group.erase(found);
                }
            }
        }
    }
}
