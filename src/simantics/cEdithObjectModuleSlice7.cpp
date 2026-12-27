// cEdithObjectModule's beginning and what it listens for: the constructor, the messages of the game and the world, and the
// list of persons the player can select.
#include "simantics/cEdithObjectModule.h"
#include "simantics/cEdithObjectModuleContainers.h"

#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIEdithObjectFunction.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSEnvironmentScoreManager.h"
#include "ifaces/cTSObject.h"
#include "rz/MessageIdSet.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cObject.h"
#include "ts/cEdithMTObject.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "world/WorldMessageData.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <set>
#include <vector>

namespace {

using namespace edithmodule;

using ObjectRef = cRZAutoRefCount<cITSObject>;
using PersonRef = cRZAutoRefCount<cITSPerson>;
using SelectablePersons = std::vector<PersonRef, GZServiceAllocator<PersonRef>>;

// The messages the module listens for from the start. The world posts the first three.
enum ModuleMessage : uint32_t {
    kMessageRoomChanged = 0x2b4d18f6, // data 1: the room
    kMessageWallAdded = 0xb4cf313,    // the object: a cWallAddSpec
    kMessageWallRemoved = 0x2b4cf319, // the object: a cWallRemoveSpec
    // cTSLoadLotController sends 0x9a. UNKNOWN: who sends the others; no sender is in src/, and the names say what DoMessage
    // (0x426bb0) does for them.
    kMessageReadRoutingSlots = 0xac,
    kMessageDeleteObjectsOutsideLot = 0xa9,
    kMessageSelectSomebody = 0x9a,
    kMessageInteractionsChanged = 0xa3, // the object: a definition or an object; data 2: the interactions it had
    kMessageRebuildRoomGraph = 0x8b,    // then every object's slot 212 (NotifyObjectEventB)
    kMessageNotifyObjectsA = 0x8c,      // every object's slot 211 (NotifyObjectEventA)
};

constexpr uint32_t kMessageSelectablePersonsChanged = 0x95, kMessageNoSelectablePersons = 0x96;
// UNKNOWN: who listens for it (no listener in src/). DoMessage sends it with data 1 = 1 after message 0x8b (0x426e2e), 0
// after 0x8c (0x426ec0).
constexpr uint32_t kMessage709ae21b = 0x709ae21b;

constexpr uint32_t kSelectorIid = 0x5b12bf88;
constexpr uint32_t kModelClassId = 0xfa1c39f7;
constexpr int32_t kRoomTilesAll = 2;
// 0x422679 adds these up to the score persons are listed by: the highest age code first.
// UNKNOWN: what 0x5b and 0x9c hold; only the score at 0x422679 reads them by number, and nothing in src/ writes them.
constexpr uint32_t kPersonDataAge = 0x3a, kPersonDataDeducted = 0x5b, kPersonDataAdded = 0x9c;
// cITSObject::ObjectKind answers: the two kinds the scene also treats as portals (src/sg/cObjectShadowSetup.cpp).
constexpr int32_t kObjectKindPortalA = 8, kObjectKindPortalB = 9;

constexpr uint32_t kReservedObjects = 0x400, kReservedPersons = 0x10, kReservedObjectsOfKinds0d12 = 8;

template <class Container, class Layout> void Construct(Layout &layout)
{
    static_assert(sizeof(Container) == sizeof(Layout), "container layout");
    std::construct_at(reinterpret_cast<Container *>(&layout));
}

void SendMessageOfType(uint32_t type)
{
    if (!GetCachedMessageServer()) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    if (!message) return;
    message->SetType(type);
    static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

void SendMessage709ae21b(uint32_t data)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessage709ae21b);
    message->SetData1(data);
    static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

cITSObjectSelector *DefinitionOf(cITSPerson *person) { return person->GetSimObject()->GetObjectInfo(); }

uint32_t SelectionScore(cITSPerson *person)
{
    const auto data = [person](uint32_t index) { return static_cast<int16_t>(person->GetPersonData(index, 1)); };
    const int32_t thousands = data(kPersonDataAge);
    const int32_t deducted = data(kPersonDataDeducted);
    return static_cast<uint32_t>(thousands * 1000 - deducted + data(kPersonDataAdded));
}

// Whether both lists name the same Sims in the same order.
bool SameSims(const SelectablePersons &a, const SelectablePersons &b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const PersonRef &left, const PersonRef &right) {
        cITSObjectSelector *const definition = DefinitionOf(right.Get());
        return definition && DefinitionOf(left.Get())->GetGUID() == definition->GetGUID();
    });
}

// The scene model of an object, released through its virtual base.
struct ModelRef {
    RZAutoRef ref{};
    ModelRef() = default;
    ModelRef(const ModelRef &) = delete;
    ModelRef &operator=(const ModelRef &) = delete;
    ~ModelRef()
    {
        if (ref.mObject) ref.ReleaseVirtualBase();
    }
    nTSSG::cIObject *operator->() const { return static_cast<nTSSG::cIObject *>(ref.mObject); }
};

// Tells scene models where their owners stand, each owner's once.
class ModelPlacer {
public:
    // The model of a placed object, or of the whole object it is a part of.
    void Place(cITSObject *object);

private:
    std::set<int16_t> mPlaced; // object numbers
};

void ModelPlacer::Place(cITSObject *object)
{
    cRZAutoRefCount<cIEdithMTObject> part;
    if (object->ForwardsPrimitives() &&
        object->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, part.AsPPVoid()))
        object = part->GetHost()->GetMainObject();
    ModelRef model;
    if (!object->QueryComponent(kModelClassId, nTSSG::cIObject::kIid, &model.ref.mObject)) return;
    auto *const owner = As<cITSObject>(model->GetOwner());
    if (!mPlaced.insert(static_cast<int16_t>(owner->GetObjectId())).second) return;
    const auto facing = static_cast<uint32_t>(owner->GetFacingNotch());
    float position[3];
    model->CallPrimary9(owner->GetDefinitionKey(position), &facing);
}

template <class Spec> void OnWallMessage(cEdithObjectModule &module, cIGZMessage2Standard *message)
{
    cRZAutoRefCount<Spec> spec;
    message->GetIGZUnknown()->QueryInterface(Spec::kIid, spec.AsPPVoid());
    module.OnWallChanged(spec->mSegment);
}

} // namespace

cEdithObjectModule::cEdithObjectModule()
{
    for (auto &lifeStage : mInteractionGroups)
        for (InteractionGroupMap &group : lifeStage) Construct<InteractionGroup>(group);
    Construct<OpaqueList>(mUnreadObjects);
    Construct<ListedObjects>(mObjectList);
    Construct<InstancesByGuid>(mInstancesByGuid);
    Construct<ModulesById>(mEdithModules);
    Construct<MessageIdSet>(mMessageIds);
    Construct<ObjectGroupMap>(mObjectGroupsById);
    Construct<MessageIdsByObject>(mObjectMessageIds);
    Construct<HandlersByMessage>(mMessageHandlers);

    reinterpret_cast<ServiceRefVector &>(mObjectsBegin).Reserve(kReservedObjects);
    AsRefVector(mPersons).Reserve(kReservedPersons);
    AsRefVector(mSelectablePersons).Reserve(kReservedPersons);
    AsRefVector(mObjectsOfKinds0d12).Reserve(kReservedObjectsOfKinds0d12);
    reinterpret_cast<ObjectGroups &>(mObjectGroupsBegin).resize(kObjectGroupCount);

    mRoomConnectivityGraph = new cEdithObjectRoomConnectivityGraph(As<ifaces::ObjectModule>(this));
    static_cast<cRZUnknown *>(mRoomConnectivityGraph)->AddRef();

    AsContainer<MessageIdSet>(mMessageIds)
        .insert({kMessageRoomChanged, kMessageWallAdded, kMessageWallRemoved, kMessageReadRoutingSlots,
                 kMessageDeleteObjectsOutsideLot, kMessageSelectSomebody, kMessageInteractionsChanged,
                 kMessageRebuildRoomGraph, kMessageNotifyObjectsA});
}

cEdithObjectModule *cEdithObjectModule::Create() { return new cEdithObjectModule; }

cIEdithObjectModule *cEdithObjectModule::UnidentifiedSlot91() { return this; }

cIEdithObjectModule *cEdithObjectModule::UnidentifiedSlot92() { return this; }

// ---- the persons the player can select ----

bool cEdithObjectModule::ComesBefore(cITSPerson *a, cITSPerson *b)
{
    if (!a || !b) return false;
    const uint8_t human = a->IsHuman();
    if (human != b->IsHuman()) return human != 0;
    const uint32_t scoreA = SelectionScore(a);
    const uint32_t scoreB = SelectionScore(b);
    if (scoreA != scoreB) return scoreA > scoreB;

    cRZString nameA;
    cRZString nameB;
    DefinitionOf(a)->CopyCatalogName(&nameA);
    DefinitionOf(b)->CopyCatalogName(&nameB);
    // ORIGINAL-BUG: only the low byte of the comparison is looked at (0x4227b1, 0x4227fd), so names whose first
    // difference is 128 or more apart (an accented letter against a plain one) come out the wrong way round.
    const auto order = static_cast<int8_t>(_stricmp(nameA.ToChar(), nameB.ToChar()));
    if (order != 0) return order < 0;
    return DefinitionOf(a)->GetGUID() > DefinitionOf(b)->GetGUID();
}

void cEdithObjectModule::UpdateSelectablePersons()
{
    SelectablePersons persons;
    ifaces::cITSPerson **const end = mPersons.mEnd;
    for (ifaces::cITSPerson **entry = mPersons.mBegin; entry != end; ++entry) {
        auto *const person = As<cITSPerson>(*entry);
        if (person && person->IsAutonomyEnabled() && DefinitionOf(person)) persons.push_back(PersonRef(person));
    }
    std::sort(persons.begin(), persons.end(),
              [](const PersonRef &a, const PersonRef &b) { return ComesBefore(a.Get(), b.Get()); });

    auto &selectable = AsContainer<SelectablePersons>(mSelectablePersons);
    if (SameSims(persons, selectable)) return;
    selectable = persons;
    SendMessageOfType(kMessageSelectablePersonsChanged);
    if (selectable.empty()) {
        if (UnidentifiedSlot37()) SendMessageOfType(kMessageNoSelectablePersons);
    } else if (!GetSelectedPerson()) {
        SelectNextPerson();
    }
}

// ---- messages ----

bool cEdithObjectModule::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;

    switch (standard->GetType()) {
    case kMessageRoomChanged: OnRoomChanged(static_cast<int32_t>(standard->GetData1())); return true;
    case kMessageWallAdded: OnWallMessage<nTSWorld::cWallAddSpec>(*this, standard.Get()); return true;
    case kMessageWallRemoved: OnWallMessage<nTSWorld::cWallRemoveSpec>(*this, standard.Get()); return true;
    case kMessageReadRoutingSlots:
        AsRefVector(mRoutingSlots).Clear();
        ReadRoutingSlots();
        return true;
    case kMessageDeleteObjectsOutsideLot: DeleteObjectsOutsideLot(); return true;
    case kMessageSelectSomebody:
        if (!GetSelectedPerson()) SelectNextPerson();
        return true;
    case kMessageInteractionsChanged: OnInteractionsChanged(standard.Get()); return true;
    case kMessageRebuildRoomGraph:
        if (mRoomConnectivityGraph) mRoomConnectivityGraph->Rebuild();
        for (ifaces::cTSObject *const object : mObjectList) As<cITSObject>(object)->NotifyObjectEventB();
        SendMessage709ae21b(1);
        return true;
    case kMessageNotifyObjectsA:
        for (ifaces::cTSObject *const object : mObjectList) As<cITSObject>(object)->NotifyObjectEventA();
        SendMessage709ae21b(0);
        return true;
    default: RunMessageHandlers(standard.Get()); return false;
    }
}

void cEdithObjectModule::OnInteractionsChanged(cIGZMessage2Standard *message)
{
    cIGZUnknown *const changed = message->GetIGZUnknown();
    cRZAutoRefCount<cITSObjectSelector> definition;
    if (changed->QueryInterface(kSelectorIid, definition.AsPPVoid())) {
        const ServiceRefVector *const instances =
            GetObjectsOfDefinition(As<ifaces::cITSObjectSelector>(definition.Get()));
        for (void **entry = instances->mFirst, **const end = instances->mLast; entry != end; ++entry) {
            auto *const object = static_cast<cITSObject *>(*entry);
            AddToInteractionGroups(object);
            UpdateObjectGroups(object);
        }
        return;
    }
    ObjectRef object;
    if (!changed->QueryInterface(cTSObject::kIidITSObject, object.AsPPVoid())) return;
    void *const formerTable = message->HasData2() ? message->GetVoid2() : nullptr;
    RemoveFromInteractionGroups(As<ifaces::cTSObject>(object.Get()), static_cast<ifaces::InteractionTable *>(formerTable));
    AddToInteractionGroups(object.Get());
    if (message->HasData1() && message->GetData1() != 0) {
        object->UnidentifiedSlot335();
        TryQueuedActionsWith(As<ifaces::cTSObject>(object.Get()));
    }
}

void cEdithObjectModule::RunMessageHandlers(cIGZMessage2Standard *message)
{
    HandlersByMessage &byMessage = AsContainer<HandlersByMessage>(mMessageHandlers);
    const auto handlers = byMessage.find(message->GetType());
    if (handlers == byMessage.end()) return;
    for (const auto &[objectId, treeName] : handlers->second) {
        const uint32_t data4 = message->HasData4() ? message->GetData4() : 0;
        const uint32_t data3 = message->HasData3() ? message->GetData3() : 0;
        const uint32_t data2 = message->HasData2() ? message->GetData2() : 0;
        const uint32_t data1 = message->HasData1() ? message->GetData1() : 0;
        RunObjectEventTree(FindObject(objectId), &treeName, static_cast<int16_t>(data1), static_cast<int16_t>(data2),
                           static_cast<int16_t>(data3), static_cast<int16_t>(data4));
    }
}

void cEdithObjectModule::UpdateObjectGroups(cITSObject *object)
{
    if (!object) return;
    for (const uint32_t index : kGroupedFunctions) {
        ObjectGroup &group = mObjectGroupsBegin[index];
        ifaces::cIEdithObjectFunction *const function = object->GetFunctionTable()->GetFunction(index);
        const cRZAutoRefCount<ifaces::cTSObject> key(As<ifaces::cTSObject>(object));
        if (function && (function->GetTreeId() != 0 || function->GetFalseTreeId() != 0))
            group.insert(key);
        else
            group.erase(key);
    }
}

void cEdithObjectModule::OnWallChanged(const worldstructure::WallSegment &segment)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    worldmath::TileQuadrant sides[2];
    worldrect::SegmentToQuadrants(&sides[0], &segment.from.x);
    worldrect::ReversedSegmentToQuadrants(&sides[1], &segment.from.x);
    ModelPlacer models;
    for (const worldmath::TileQuadrant &side : sides) {
        const nTSWorld::WorldTile tile{side.x, side.y, side.level};
        if (!world->IsInside(&tile)) continue;
        const int32_t count = world->CountObjects(&tile);
        for (int32_t i = 0; i < count; ++i) {
            const ObjectRef object(As<cITSObject>(FindObject(world->GetObjectAt(i, &tile, true))));
            if (!object) continue;
            object->SetAvailablePlacement(false);
            const int32_t kind = object->ObjectKind();
            if (object->IsRoutingContainer() && (kind == kObjectKindPortalA || kind == kObjectKindPortalB))
                continue;
            if (worldobjects::IsPlaced(As<ifaces::cTSObject>(object.Get()))) models.Place(object.Get());
        }
    }
}

void cEdithObjectModule::OnRoomChanged(int32_t room)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();
    cITSGlobals *const globals = TSGlobals();
    auto *const scores =
        globals ? static_cast<ifaces::cITSEnvironmentScoreManager *>(globals->GetEnvironmentScoreManager()) : nullptr;
    nTSWorld::QuadrantList tiles;
    partitions->GetTiles(static_cast<int16_t>(room), &tiles, kRoomTilesAll);
    for (const nTSWorld::TileQuadrant &quadrant : tiles) {
        const nTSWorld::WorldTile tile{quadrant.x, quadrant.y, quadrant.level, static_cast<int8_t>(quadrant.quadrant)};
        const int32_t count = world->CountObjects(&tile);
        for (int32_t i = 0; i < count; ++i) {
            const ObjectRef object(As<cITSObject>(FindObject(world->GetObjectAt(i, &tile, true))));
            if (!object) continue;
            int32_t scoreRoom = -1;
            if (scores) {
                float position[3];
                scoreRoom = scores->GetRoomId(static_cast<int16_t>(room), object->GetDefinitionKey(position));
            }
            object->SetOwner(static_cast<uint32_t>(room), static_cast<uint32_t>(scoreRoom), 1);
            object->ApplyOwnerIdChange();
        }
    }
}
