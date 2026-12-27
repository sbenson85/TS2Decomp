// cEdithObjectModule: the life of an object, from the definition it is made of to its removal, and the steps that load a
// lot's objects.
#include "simantics/cEdithObjectModule.h"

#include "audio/cTSAudioEvent.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZIStream.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/InteractionTable.h"
#include "ifaces/InteractionTableEntry.h"
#include "ifaces/SoundProbe.h"
#include "ifaces/cIEdithObjectFunction.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZUnknownList.h"
#include "sg/cObject.h"
#include "sg/cObjectModel.h"
#include "sg/cRugManager.h"
#include "sg/cTerrainCutoutObjectManager.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithMTObject.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cITSSlot.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSSimSystem.h"

#include <algorithm>
#include <iterator>
#include <list>
#include <set>
#include <vector>

namespace {

using ifaces::cITSObjectDefinition;

// ---- the object definition table's slots ifaces::GscObjectDefTable has no name for ----
class DefTableDebugView : public padslots::PadAfter<cIGZUnknown, 8> {
public:
    virtual uint32_t GetSelectorSlotCount() = 0; // slot 11: how many slot 13 can be asked for
};
class DefTableIndexView : public padslots::PadAfter<DefTableDebugView, 5> {
public:
    virtual cITSObjectSelector *FindBySaveIndex(int32_t saveIndex) = 0; // slot 17: a definition of the lot's save
    virtual cITSObjectSelector *GetLotObject() = 0;               // slot 18, 0x4d3360: may be null
    virtual cITSObjectSelector *GetPortalAt(uint32_t index) = 0; // slot 19, 0x4d3b30: null past the end
};
class DefTablePartsView : public padslots::PadAfter<DefTableIndexView, 1> {
public:
    virtual cITSObjectSelector *GetFirstPart(cITSObjectSelector *lead) = 0; // slot 21
};
class DefTableNextPartView : public padslots::PadAfter<DefTablePartsView, 1> {
public:
    virtual cITSObjectSelector *GetNextPart(cITSObjectSelector *lead, int32_t index) = 0; // slot 23
};
class DefTableLoadView : public padslots::PadAfter<DefTableNextPartView, 8> {
public:
    virtual void BeginLoad(void *fileRef) = 0; // slot 32
};
class DefTableEndView : public padslots::PadAfter<DefTableLoadView, 1> {
public:
    virtual void EndLoad() = 0; // slot 34 (a save ends with it too)
};
// What a save records about a definition, to go by when the definition is gone.
class SavedDefinitionTypeView : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual int32_t GetObjectType() = 0; // slot 6
};
class SavedDefinitionView : public padslots::PadAfter<SavedDefinitionTypeView, 1> {
public:
    virtual uint32_t GetGUID() = 0; // slot 8
    // UNKNOWN: what the saved bits mean; the one use is LoadObjectIndex passing them to InitializeObject (0x42eb07).
    virtual uint32_t GetInitializeFlags() = 0; // slot 9
};
class DefTableView : public padslots::PadAfter<DefTableEndView, 1> {
public:
    virtual SavedDefinitionView *FindSavedDefinition(int32_t saveIndex) = 0; // slot 36
};

// An interaction table's slot 8 (cITSTreeTable::GetUnidentified10, cTSTreeTable.h): 0x10 for a table read from a resource, 0
// for one made empty; only a table answering more than 0 is walked.
class InteractionTableView : public padslots::PadAfter<cIGZUnknown, 5> {
public:
    virtual int32_t GetUnidentified10() = 0; // slot 8
};

// ---- constants ----
constexpr uint32_t kObjectIid = 0x9b25d761;
constexpr uint32_t kModelClassId = 0xfa1c39f7;
constexpr uint32_t kAudioEventClassId = 0xcbc79579, kEventObjectDeleted = 0x2dcae8ef, kEventObjectId = 0xac5b5b4f;
constexpr uint32_t kStreamRecordIid = 0x3b2271c0, kObjectRecordType = 0x4f626a4d; // 'ObjM'
constexpr uint32_t kObjectIndexInstance = 1, kObjectGroupsInstance = 2;

constexpr uint32_t kMessageObjectDeleting = 0x82, kMessageObjectDeleted = 0x83, kMessageObjectCreated = 0x8f;

// cITSObject flags (slots 25 and 26).
constexpr uint32_t kFlagRemoving = 0x40;           // its removal has started (DestroyObject)
constexpr uint32_t kFlagInUse = 0x80;     // in use: set once created or loaded; frames resume only with it
constexpr uint32_t kFlagDeleteRequested = 0x1000; // its delete was asked for and is not immediate
constexpr uint32_t kFlagToBeDeleted = 0x10000;
constexpr uint32_t kFlagBeingDeleted = 0x20000;
// Secondary flag (slots 29 and 30) of the objects listed at +0x1a5c.
constexpr uint32_t kSecondaryFlagDeleteWhenAllowed = 1;
// Object state flag (slot 74) every new object gets.
constexpr uint32_t kStateFlagNew = 1;

// cITSObject::ObjectKind answers.
constexpr int32_t kObjectKindListed12 = 0x12, kObjectKindListed0d = 0xd, kObjectKindRug = 0x13;
// Entry tree and object event 3: something in the object's slots is about to go.
constexpr uint32_t kEventSlottedObjectRemoved = 3;

// Object attributes: the number of the object (of the lead part), and its value, at first the definition's price.
constexpr uint32_t kAttributeLeadId = 0x13, kAttributeValue = 0x29;

// Definition fields.
constexpr uint32_t kFieldInteractionGroup = 8, kFieldObjectType = 9, kFieldPrice = 0x12;
// Definition field 9, the object type. Slot 15 makes persons of all three (the inventory
// manager, src/ts/cTSInventoryManager.cpp, calls 0x10 a Sim type and 0x11 a template).
constexpr int32_t kTypePerson = 2, kTypeSimType = 0x10, kTypeTemplate = 0x11;
// Slot 15 makes no plain object of a single-tile definition of these types (switch at 0x425999). 8 and 9 are the portals
// (src/sg/cObjectShadowSetup.cpp).
// UNKNOWN: what 10 and 0xc are; the switch at 0x425999 is all that tells them apart, and nothing in src/ names them.
constexpr int32_t kTypesWithoutObject[] = {8, 9, 10, 0xc};

// InitializeObject's bit for an object whose definition is not the one it was saved with.
constexpr uint32_t kInitializeSavedDefinitionGone = 4;

constexpr int32_t kGlobalSelectedPerson = 3;

// ---- the module's containers ----
using ObjectRef = cRZAutoRefCount<cITSObject>;
using PartRef = cRZAutoRefCount<cIEdithMTObject>;
using PersonRef = cRZAutoRefCount<cITSPerson>;
using RecordRef = cRZAutoRefCount<cITSPersistDBRecord>;
using ListedObjects = std::list<cITSObject *, GZServiceAllocator<cITSObject *>>;
using ObjectIdList = std::vector<int16_t>;

// The header declares these members by their layouts; they are the standard containers.
template <class Container, class Layout> Container &AsContainer(Layout &layout)
{
    static_assert(sizeof(Container) == sizeof(Layout), "container layout");
    return reinterpret_cast<Container &>(layout);
}

struct ByAddress {
    bool operator()(const ObjectRef &a, const ObjectRef &b) const { return a.Get() < b.Get(); }
};
using ObjectSet = std::set<ObjectRef, ByAddress>;

// The scene model of an object, released through its virtual base.
struct ModelRef {
    RZAutoRef ref{};
    explicit ModelRef(cITSObject *object)
    {
        object->QueryComponent(kModelClassId, nTSSG::cIObject::kIid, &ref.mObject);
    }
    ModelRef(const ModelRef &) = delete;
    ModelRef &operator=(const ModelRef &) = delete;
    ~ModelRef()
    {
        if (ref.mObject) ref.ReleaseVirtualBase();
    }
    nTSSG::cIObject *Get() const { return static_cast<nTSSG::cIObject *>(ref.mObject); }
};

// ---- helpers ----
ifaces::cITSPersistSystem *PersistSystem()
{
    return static_cast<ifaces::cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

DefTableView *Definitions() { return As<DefTableView>(TSGlobals()->GetObjectDefTable()); }
// The definition of the placeholder for an object whose own is gone, and its counterpart for a person.
cITSObjectSelector *PlaceholderSelector()
{
    return As<cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->GetXmtoSelector());
}
cITSObjectSelector *TransientPersonSelector()
{
    return As<cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->GetTransientPersonSelector());
}

// Object numbers are 16 bits, handed around in wider words.
uint32_t SignExtended(uint32_t number) { return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(number))); }

cITSObject *ObjectNumbered(cEdithObjectModule *module, uint32_t number)
{
    return As<cITSObject>(module->FindObject(static_cast<int16_t>(number)));
}

// The object that holds `simObject` in one of its slots, or null.
cITSObject *HolderOf(cITSObject *simObject) { return As<cITSObject>(simObject->GetLinkedObject()); }

bool IsBeingDeleted(cITSObject *simObject)
{
    return simObject->TestFlags(kFlagBeingDeleted) || simObject->TestFlags(kFlagToBeDeleted);
}

int32_t ObjectTypeOf(cITSObject *simObject) { return simObject->GetAttributeTable()->GetField(kFieldObjectType); }

// Whether an object of this definition only stands in for another: the placeholder and transient person definitions, and
// object types 0x10 and 0x11.
bool IsStandIn(cITSObjectSelector *selector, cITSObjectDefinition *definition)
{
    if (selector == PlaceholderSelector() || selector == TransientPersonSelector()) return true;
    if (!definition) return false;
    const int32_t type = definition->GetField(kFieldObjectType);
    return type == kTypeSimType || type == kTypeTemplate;
}

// The object of the lead part of the multi-tile object `part` belongs to.
cITSObject *LeadObjectOf(cITSObject *part)
{
    PartRef face;
    part->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, face.AsPPVoid());
    return face->GetHost()->GetMainObject();
}

void SendModuleMessage(cRZMessage2Standard *message)
{
    static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
}

// Sends message `type` about the object with number `number`.
void SendNumberMessage(uint32_t type, uint32_t number)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    message->SetData1(SignExtended(number));
    SendModuleMessage(message.Get());
}

// ---- creating ----
void MarkCreated(cEdithObjectModule *module, cITSObject *object)
{
    object->SetFlags(kFlagInUse, 1);
    module->SetObjectStateFlags(static_cast<int16_t>(object->GetObjectId()), kStateFlagNew, true);
}

int16_t CreateSingleTileObject(cEdithObjectModule *module, cITSObjectSelector *selector, uint32_t argument, bool keepData)
{
    ObjectRef object;
    module->CreateObjectInterface(kObjectIid, object.AsPPVoid(), selector, nullptr);
    if (!object) return 0;
    const int16_t number = module->AddObject(object.Get(), 0);
    if (number == 0) return 0;
    object->InitializeObject(argument);
    object->SetAttribute(kAttributeLeadId, static_cast<uint16_t>(number));
    object->LoadOrQueueModel();
    object->StampCreationDate();
    if (!keepData) {
        object->ResetObjectData(1, 1, 1, 0);
        object->SetAttribute(kAttributeValue, static_cast<uint16_t>(selector->GetDefinition()->GetField(kFieldPrice)));
    }
    MarkCreated(module, object.Get());
    return number;
}

// One part of a multi-tile object, numbered and joined to `lead` (null: it is the lead); null when that failed.
PartRef CreatePart(cEdithObjectModule *module, cITSObjectSelector *selector, cIEdithMTObject *lead, uint32_t argument)
{
    ObjectRef object;
    PartRef part;
    module->CreateObjectInterface(kObjectIid, object.AsPPVoid(), selector, nullptr);
    if (!object || !object->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, part.AsPPVoid())) return PartRef();
    part->JoinGroup(lead, false);
    if (module->AddObject(part->GetMainObject(), 0) == 0) return PartRef();
    part->GetMainObject()->InitializeObject(argument);
    part->GetMainObject()->LoadOrQueueModel();
    part->GetMainObject()->StampCreationDate();
    return part;
}

int16_t CreateMultiTileObject(cEdithObjectModule *module, cITSObjectSelector *selector, uint32_t argument, bool keepData)
{
    DefTableView *const definitions = Definitions();
    PartRef lead;
    bool failed = false;
    int32_t index = 0;
    for (cITSObjectSelector *part = definitions->GetFirstPart(selector); part;
         part = definitions->GetNextPart(selector, index++)) {
        // The lead part's own definition comes up again among the rest.
        if (lead && lead->GetMainObject()->GetObjectInfo() == part) continue;
        const PartRef made = CreatePart(module, part, lead.Get(), argument);
        if (!made) failed = true;
        else if (!lead) lead = made;
    }
    if (!lead) return 0;
    cITSObject *const object = lead->GetMainObject();
    const uint16_t number = object->GetObjectId();
    if (failed) {
        module->DestroyObject(number, false, true);
        return 0;
    }
    if (!keepData) {
        // The other way round from a single tile's: what ResetObjectData does to the value stays.
        object->SetAttribute(kAttributeValue, static_cast<uint16_t>(selector->GetDefinition()->GetField(kFieldPrice)));
        object->ResetObjectData(1, 1, 1, 0);
    }
    for (cIEdithMTObject *part = lead.Get(); part; part = part->GetNextHost()) MarkCreated(module, part->GetMainObject());
    return static_cast<int16_t>(number);
}

// ---- deleting ----
// Tells the sound system that the object is gone. The event lives as long as the returned reference.
cRZAutoRefCount<cITSAudioEvent> SendDeletedSoundEvent(uint32_t number)
{
    cRZAutoRefCount<cITSAudioEvent> event;
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(kAudioEventClassId, cITSAudioEvent::kIid, event.AsPPVoid()))) {
        event->SetEventId(kEventObjectDeleted);
        event->SetUint32(kEventObjectId, SignExtended(number));
        if (void *const probe = GetCachedSoundProbe()) As<ifaces::SoundProbe>(probe)->OnSoundEvent(event.Get());
    }
    return event;
}

// Lets the persons and `object` start the actions they have queued with each other.
void ReleaseQueuedActions(cEdithObjectModule *module, cITSObject *object)
{
    module->TryQueuedActionsWith(As<ifaces::cTSObject>(object));
    object->TryStartQueuedAction(nullptr, 0);
}

} // namespace

// ---- numbering ----

int16_t cEdithObjectModule::AddObject(cITSObject *object, int16_t number) { return InsertObject(object, number, false); }

int16_t cEdithObjectModule::InsertObject(cITSObject *object, int16_t number, bool atEnd)
{
    auto &objects = reinterpret_cast<ServiceRefVector &>(mObjectsBegin);
    auto &states = AsContainer<std::vector<uint32_t>>(mObjectStates);
    if (number == 0) {
        number = 1;
        while (number <= cEdithObjectModule::GetObjectCount() && mObjectsBegin[number - 1]) ++number;
    }
    if (number < 1) return 0;
    while (cEdithObjectModule::GetObjectCount() < number) {
        objects.PushBack(nullptr);
        states.push_back(0);
    }
    if (mObjectsBegin[number - 1]) return 0;

    AsContainer<ObjectRef>(mObjectsBegin[number - 1]) = object;
    states[number - 1] = 0xffff; // the state value -1, no flags
    object->SetObjectId(static_cast<uint16_t>(number));
    auto &listed = AsContainer<ListedObjects>(mObjectList);
    listed.insert(atEnd ? listed.end() : listed.begin(), object);

    PersonRef person;
    if (object->QueryInterface(cITSPerson::kIid, person.AsPPVoid()))
        AsContainer<ServiceRefVector>(mPersons).PushBack(person.Get());
    const int32_t kind = object->ObjectKind();
    if (kind == kObjectKindListed12 || kind == kObjectKindListed0d)
        AsContainer<ServiceRefVector>(mObjectsOfKinds0d12).PushBack(object);
    cEdithObjectModule::GetObjectsOfDefinition(As<ifaces::cITSObjectSelector>(object->GetObjectInfo()))->PushBack(object);
    AddToInteractionGroups(object);

    for (const uint32_t index : kGroupedFunctions) {
        ifaces::cIEdithObjectFunction *const function = object->GetFunctionTable()->GetFunction(index);
        if (function && (function->GetTreeId() != 0 || function->GetFalseTreeId() != 0))
            mObjectGroupsBegin[index].insert(cRZAutoRefCount<ifaces::cTSObject>(As<ifaces::cTSObject>(object)));
    }
    UnidentifiedModuleSlot6(object);
    return number;
}

void cEdithObjectModule::AddToInteractionGroups(cITSObject *object)
{
    auto *const table = As<ifaces::InteractionTable>(object->GetInteractionTable(false));
    // An object whose definition names an interaction group (field 8), or whose table did not come from a resource, stays out.
    if (!object->HasAutonomousInteractions() || !table || As<InteractionTableView>(table)->GetUnidentified10() <= 0 ||
        object->GetAttributeTable()->GetField(kFieldInteractionGroup) > 0)
        return;
    const cRZAutoRefCount<ifaces::cTSObject> key(As<ifaces::cTSObject>(object));
    const int32_t count = table->GetEntryCount();
    for (int32_t i = 0; i < count; ++i) {
        ifaces::InteractionTableEntry *const entry = table->GetEntryAt(i);
        for (uint32_t lifeStage = 0; lifeStage < kLifeStageCount; ++lifeStage) {
            for (uint32_t function = 0; function < kObjectFunctionCount; ++function) {
                if (entry->ProvidesFunction(function, lifeStage))
                    AsContainer<InteractionGroup>(mInteractionGroups[lifeStage][function])[key].push_back(i);
            }
        }
    }
}

// ---- creating ----

bool cEdithObjectModule::CreateObjectInterface(uint32_t iid, void **out, cITSObjectSelector *selector,
                                               cIGZUnknown *leadPart)
{
    if (!selector) return false;
    ObjectRef object;
    if (!CreateObjectInModules(kObjectIid, object.AsPPVoid(), selector, leadPart)) {
        cITSObjectDefinition *const definition = selector->GetDefinition();
        if (!definition->IsSingleTile()) {
            PartRef lead;
            if (leadPart) leadPart->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, lead.AsPPVoid());
            object = new cEdithMTObject(selector, this, lead.Get());
        } else {
            const int32_t type = definition->GetField(kFieldObjectType);
            if (std::find(std::begin(kTypesWithoutObject), std::end(kTypesWithoutObject), type) !=
                std::end(kTypesWithoutObject))
                return false;
            if (type == kTypePerson || type == kTypeSimType || type == kTypeTemplate)
                object = new cTSPerson(selector, this);
            else
                object = new cTSObject(selector, this);
        }
    }
    if (!object || !object->QueryInterface(iid, out)) return false;
    AddTSObjectToModules(object.Get());
    return true;
}

int16_t cEdithObjectModule::CreateObject(cITSObjectSelector *selector, uint32_t, uint32_t argument, bool keepData)
{
    if (!selector) return 0;
    cITSObjectDefinition *const definition = selector->GetDefinition();
    if (!definition) return 0;
    int16_t number = 0;
    if (definition->IsSingleTile()) number = CreateSingleTileObject(this, selector, argument, keepData);
    else if (definition->IsMultiTileLead()) number = CreateMultiTileObject(this, selector, argument, keepData);
    if (number == 0) return 0;
    SendNumberMessage(kMessageObjectCreated, static_cast<uint16_t>(number));
    FlushModules(ObjectNumbered(this, static_cast<uint16_t>(number)));
    return number;
}

// ---- deleting ----

void cEdithObjectModule::AnnounceCutoutRemoval(cITSObject *object)
{
    using nTSSG::cTerrainCutoutObjectManager;
    if (object->ForwardsPrimitives()) object = LeadObjectOf(object);
    if (object->GetAttribute(cTerrainCutoutObjectManager::kCutoutAttribute) == cTerrainCutoutObjectManager::kCutoutKind)
        SendNumberMessage(cTerrainCutoutObjectManager::kCutoutRemovedMessage, object->GetObjectId());
}

void cEdithObjectModule::FlagForDeletion(cITSObject *object, bool force)
{
    if (!object || (!force && object->TestFlags(kFlagToBeDeleted))) return;
    if (object->ForwardsPrimitives()) {
        PartRef face;
        object->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, face.AsPPVoid());
        if (!face) return;
        if (face->GetHost() == face.Get()) {
            for (cIEdithMTObject *part = face->GetNextHost(); part; part = part->GetNextHost())
                FlagForDeletion(part->GetMainObject(), force);
        }
    }
    object->SetFlags(kFlagToBeDeleted, 1);
    const auto slots = static_cast<int32_t>(object->GetSlotCount());
    for (int32_t i = 0; i < slots; ++i) {
        auto *const held = As<cITSObject>(object->GetSlotObject(i));
        if (held && held != object && ObjectTypeOf(held) != kTypePerson) FlagForDeletion(held, false);
    }
}

void cEdithObjectModule::DeleteObjectDeferred(uint32_t objectId, bool immediate)
{
    cITSObject *object = ObjectNumbered(this, objectId);
    if (!object || IsBeingDeleted(object)) return;
    if (object->ForwardsPrimitives()) {
        PartRef part;
        object->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, part.AsPPVoid());
        if (!part) return;
        // Only an object with an adjacency tree can lose a single part; any other goes as a whole.
        if (!part->HasAdjacencyTree()) {
            object = part->GetHost()->GetMainObject();
            objectId = object->GetObjectId();
            if (IsBeingDeleted(object)) return;
        }
    }

    PersonRef person;
    if (!object->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) {
        // Whatever holds it takes it along.
        for (ObjectRef holder(HolderOf(object)); holder; holder = HolderOf(holder.Get()))
            if (IsBeingDeleted(holder.Get())) return;
    }
    const auto number = static_cast<int16_t>(objectId);
    if (object->TestSecondaryFlags(kSecondaryFlagDeleteWhenAllowed)) {
        object->SetSecondaryFlags(kSecondaryFlagDeleteWhenAllowed, 0);
        std::erase(AsContainer<ObjectIdList>(mFlaggedForDelete), number);
    }
    object->SetFlags(kFlagToBeDeleted, 1);
    if (person) {
        NotifySlottedObjects(As<ifaces::cTSObject>(object));
        const ObjectRef holder(HolderOf(object));
        if (holder) {
            const int32_t kind = holder->ObjectKind();
            if (kind != kObjectKindListed12 && kind != kObjectKindListed0d && !IsBeingDeleted(holder.Get()) &&
                static_cast<int16_t>(holder->GetEntryTreeId(kEventSlottedObjectRemoved)) != 0)
                holder->NotifyObjectEvent(kEventSlottedObjectRemoved, 0, nullptr, 0, false);
        }
    }
    AnnounceCutoutRemoval(object);
    FlagForDeletion(object, true);
    object->RemoveFromContainerSlot(true, false);
    object->SetFlags(kFlagDeleteRequested, !immediate);
    AsContainer<ObjectIdList>(mPendingDeletes).push_back(number);
}

void cEdithObjectModule::DeleteObject(uint32_t objectId)
{
    cITSObject *const object = ObjectNumbered(this, objectId);
    if (!object || object->TestFlags(kFlagBeingDeleted)) return;
    object->SetFlags(kFlagBeingDeleted, 1);
    if (object->ObjectKind() == kObjectKindRug) {
        const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(nTSSG::cRugManager::kRugRemovedMessage);
        message->SetVoid1(object->ForwardsPrimitives() ? LeadObjectOf(object) : object);
        SendModuleMessage(message.Get());
    }
    AnnounceCutoutRemoval(object);

    const ModelRef model(object);
    if (model.Get()) {
        if (auto *const effects = nTSSG::FindEffectsExtension(model.Get())) effects->RemoveByKind(0);
        object->ClearEffectQueue();
    }
    const ObjectRef held(object);
    PersonRef person;
    object->QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    const ObjectRef holder(HolderOf(object));
    if (person && !object->TestFlags(kFlagToBeDeleted)) NotifySlottedObjects(As<ifaces::cTSObject>(object));

    const bool available = object->IsAvailable() != 0;
    object->RemoveFromContainerSlot(true, false);
    if (holder && !IsBeingDeleted(holder.Get()) &&
        (person || IsStandIn(object->GetObjectInfo(), object->GetAttributeTable())))
        holder->TryStartQueuedAction(nullptr, 0);
    if (available && person) NotifyIfNoSelectablePersons(person.Get());
    DestroyObject(objectId, false, true);
}

void cEdithObjectModule::DestroyObject(uint32_t number, bool partOnly, bool releaseWaiting)
{
    cITSObject *const object = ObjectNumbered(this, number);
    if (!object) return;
    if (!partOnly) object->NotifyEvent49AndRemoveCompanion();
    const cRZAutoRefCount<cITSAudioEvent> soundEvent = SendDeletedSoundEvent(number);
    const ObjectRef held(object);
    PartRef part;
    object->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, part.AsPPVoid());

    if (!partOnly && part) {
        if (part->GetHost() != part.Get()) {
            DestroyObject(part->GetHost()->GetMainObject()->GetObjectId(), false, releaseWaiting);
            return;
        }
        cRZUnknownList parts; // keeps every part until the last one is done
        for (cIEdithMTObject *each = part.Get(); each; each = each->GetNextHost()) {
            parts.PushBack(each);
            each->GetMainObject()->SetFlags(kFlagRemoving, 1);
        }
        if (releaseWaiting) {
            for (cIEdithMTObject *each = part.Get(); each; each = each->GetNextHost())
                ReleaseQueuedActions(this, each->GetMainObject());
        }
        while (part) {
            cIEdithMTObject *const next = part->GetNextHost();
            DestroyObject(part->GetMainObject()->GetObjectId(), true, false);
            part = next;
        }
        return;
    }

    SendNumberMessage(kMessageObjectDeleting, number);
    object->SetFlags(kFlagRemoving, 1);
    auto *const selected = As<cITSPerson>(GetSelectedPerson());
    if (selected && selected->GetSimObject() == object) SetSelectedPerson(nullptr);
    if (releaseWaiting) ReleaseQueuedActions(this, object);
    if (object->IsAvailable()) object->RemoveFromContainerSlot(true, false);

    // A stand-in lets go of the persons it holds; everything else in the slots goes with the object.
    const bool standIn = IsStandIn(object->GetObjectInfo(), object->GetAttributeTable());
    const auto slots = static_cast<int32_t>(object->GetSlotCount());
    for (int32_t i = 0; i < slots; ++i) {
        const auto occupantId = static_cast<uint16_t>(static_cast<cITSObjectSlot *>(object->GetSlot(i))->GetOccupantId());
        cITSObject *const occupant = occupantId ? ObjectNumbered(this, occupantId) : nullptr;
        if (!occupant) continue;
        if (standIn && ObjectTypeOf(occupant) == kTypePerson) {
            occupant->RemoveFromContainerSlot(true, false);
            occupant->TryStartQueuedAction(nullptr, 0);
        } else {
            DeleteObject(occupantId);
        }
    }
    RemoveObject(As<ifaces::cTSObject>(object));
    for (cITSObject *const other : AsContainer<ListedObjects>(mObjectList))
        other->GetUseCounters()->RemovePerson(SignExtended(number));
    SendNumberMessage(kMessageObjectDeleted, number);
}

// ---- loading a lot ----

bool cEdithObjectModule::LoadObjectIndex(cIGZIStream *stream, int32_t)
{
    int32_t count = 0;
    stream->GetSint32(&count);
    DefTableView *const definitions = Definitions();
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    for (int32_t i = 0; i < count; ++i) {
        int32_t number = 0, saveIndex = 0;
        stream->GetSint32(&number);
        stream->GetSint32(&saveIndex);
        uint32_t argument = 0;
        cITSObjectSelector *selector = definitions->FindBySaveIndex(saveIndex);
        if (!selector) {
            if (SavedDefinitionView *const saved = definitions->FindSavedDefinition(saveIndex)) {
                selector = static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(saved->GetGUID()));
                argument = saved->GetInitializeFlags() | kInitializeSavedDefinitionGone;
                if (!selector)
                    selector = saved->GetObjectType() == kTypePerson ? TransientPersonSelector() : PlaceholderSelector();
            }
        }
        ObjectRef object;
        if (CreateObjectInterface(kObjectIid, object.AsPPVoid(), selector, nullptr)) {
            InsertObject(object.Get(), static_cast<int16_t>(number), true);
            object->InitializeObject(argument);
            object->SetAttribute(kAttributeLeadId, static_cast<uint32_t>(number));
            object->LoadOrQueueModel();
            object->SetFlags(kFlagInUse, 1);
        }
        persist->PurgeCaches();
    }
    return static_cast<uint8_t>(stream->GetError()) == 0;
}

bool cEdithObjectModule::StepLoadObjects(cITSObjectFileRef *fileRef, uint8_t *outDone)
{
    enum LoadStep : uint32_t {
        kClear,      // the lot's definitions, and no objects
        kIndex,      // every object created, from the object index
        kModules,    // what the attached modules saved
        kObjects,    // what the objects saved, a fifth of them at a time
        kDropped,    // the objects that do not stay are deleted
        kModuleData, // the module's own data
        kLoaded,     // slot 8, the singleton objects
        kGroups,     // the object groups
        kFinish,
    };
    auto &indexRecord = AsContainer<RecordRef>(mObjectIndexRecord);
    auto &unread = AsContainer<ListedObjects>(mUnreadObjects);
    const auto &listed = AsContainer<ListedObjects>(mObjectList);
    bool ok = true;
    *outDone = 0;
    switch (mLoadStep) {
    case kClear:
        Definitions()->BeginLoad(fileRef);
        RemoveAllObjects();
        ++mLoadStep;
        break;
    case kIndex: {
        uint32_t status = 0;
        PersistSystem()->OpenRecordFromFileRef(fileRef, kObjectRecordType, kObjectIndexInstance, kStreamRecordIid,
                                               indexRecord.AsPPVoid(), &status);
        if (indexRecord) {
            int32_t unused = 0;
            indexRecord->GetIStream()->GetSint32(&unused);
            indexRecord->GetIStream()->GetSint32(&mLoadVersion);
            indexRecord->GetIStream()->GetSint32(&unused);
            LoadObjectIndex(indexRecord->GetIStream(), mLoadVersion);
        }
        ++mLoadStep;
        ok = status == 0 || indexRecord;
        break;
    }
    case kModules:
        UnidentifiedModuleSlot9(fileRef);
        unread = listed;
        ++mLoadStep;
        break;
    case kObjects: {
        const auto total = static_cast<int32_t>(listed.size());
        auto batch = static_cast<int32_t>(static_cast<float>(total) * 0.2f);
        if (batch == 0) batch = total;
        for (; batch > 0 && !unread.empty(); --batch) {
            cITSObject *const object = unread.front();
            unread.pop_front();
            if (!object) continue;
            object->ReadFromFileRef(fileRef, mLoadVersion);
            FlushModules(object);
        }
        PersistSystem()->PurgeCaches();
        if (unread.empty()) ++mLoadStep;
        break;
    }
    case kDropped: {
        ListedObjects dropped;
        for (cITSObject *const object : listed) {
            if (!object) continue;
            cITSObjectSelector *const selector = object->GetObjectInfo();
            if (IsStandIn(selector, selector->GetDefinition())) dropped.push_back(object);
            else if (object->TestSecondaryFlags(kSecondaryFlagDeleteWhenAllowed))
                AsContainer<ObjectIdList>(mFlaggedForDelete).push_back(static_cast<int16_t>(object->GetObjectId()));
        }
        for (const PersonRef person : AsContainer<std::vector<PersonRef>>(mPersons)) {
            // UNKNOWN: person data 0x20 marks visitors (cTSLoadLotController.cpp), but only 3 is tested here (0x42c0c6) and no
            // code in src/ stores that value.
            if (static_cast<uint16_t>(person->GetPersonData(0x20, 1)) == 3 && !person->GetSimObject()->IsAvailable())
                dropped.push_back(person->GetSimObject());
        }
        for (cITSObject *const object : dropped)
            if (object) DeleteObjectDeferred(object->GetObjectId(), true);
        ++mLoadStep;
        break;
    }
    case kModuleData:
        ReadModuleData(indexRecord->GetIStream(), mLoadVersion);
        UnidentifiedModuleSlot10(fileRef);
        ++mLoadStep;
        break;
    case kLoaded:
        RefreshSingletonObjects(1);
        ++mLoadStep;
        break;
    case kGroups: {
        RecordRef record;
        PersistSystem()->OpenRecordFromFileRef(fileRef, kObjectRecordType, kObjectGroupsInstance, kStreamRecordIid,
                                               record.AsPPVoid(), nullptr);
        if (record) LoadObjectGroups(record->GetIStream());
        Definitions()->EndLoad();
        ++mLoadStep;
        break;
    }
    case kFinish:
        mLoadVersion = -1;
        indexRecord = nullptr;
        *outDone = 1;
        break;
    default:
        unread.clear();
        mLoadVersion = -1;
        indexRecord = nullptr;
        ok = false;
        break;
    }
    if (!ok) *outDone = 1;
    if (*outDone) mLoadStep = kClear;
    return ok;
}

void cEdithObjectModule::RunPostLoadPass(int32_t phase)
{
    if (GetDebuggerService()) {
        // The breakpoints go into the behaviours of every definition that has one.
        DefTableView *const definitions = Definitions();
        std::set<cITSBehavior *> behaviors;
        const auto add = [&behaviors](cITSObjectSelector *selector) {
            if (selector && selector->GetBehavior()) behaviors.insert(selector->GetBehavior());
        };
        add(definitions->GetLotObject());
        uint32_t index = 0;
        while (cITSObjectSelector *const selector = definitions->GetPortalAt(index++)) add(selector);
        const uint32_t count = definitions->GetSelectorSlotCount();
        for (uint32_t i = 0; i < count; ++i)
            add(As<cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->GetSelectorAt(i)));
        for (cITSBehavior *const behavior : behaviors) behavior->ApplyAllBreakpoints();
    }

    ObjectSet placed, done, remaining;
    for (cITSObject *const object : AsContainer<ListedObjects>(mObjectList)) remaining.insert(ObjectRef(object));
    const auto place = [&placed, phase](const ObjectRef &object) {
        object->AdvancePhase(phase, nullptr);
        placed.insert(object);
    };
    while (!remaining.empty()) {
        for (const ObjectRef object : remaining) {
            if (object) {
                if (object->HasLinkedObject() && !placed.contains(ObjectRef(HolderOf(object.Get())))) continue;
                place(object);
            }
            done.insert(object);
        }
        if (done.empty()) {
            // What is left waits for a holder that is not listed, or for each other.
            for (const ObjectRef object : remaining) place(object);
            break;
        }
        for (const ObjectRef object : done) remaining.erase(object);
        done.clear();
    }

    const int16_t selectedId = As<ifaces::cTSSimulator>(TSGlobals()->GetSimulator())->GetGlobal(kGlobalSelectedPerson);
    PersonRef person;
    cITSObject *const selected = ObjectNumbered(this, static_cast<uint16_t>(selectedId));
    if (selected && selected->QueryInterface(cITSPerson::kIid, person.AsPPVoid()) && person->IsAutonomyEnabled())
        SetSelectedPerson(As<ifaces::cITSPerson>(person.Get()));
    if (mRoomConnectivityGraph) mRoomConnectivityGraph->Rebuild();
}
