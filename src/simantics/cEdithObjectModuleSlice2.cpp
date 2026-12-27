// cEdithObjectModule's middle slots: start-up and saving, object deletion, selection, tree events broadcast to objects
// and to the objects stored in inventory tokens, the per-object state words and the object dialogs.
#include "simantics/cEdithObjectModule.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessageTarget2.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSInventory.h"
#include "ifaces/cITSInventoryToken.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSlotLoader.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSBehaviorTree.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/MessageIdSet.h"
#include "rz/PathFileOps.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/cObjectModule.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"

#include <cstring>
#include <map>
#include <unordered_map>
#include <vector>

namespace {

// ---- other objects ----
// cITSPerson slot 32 (0x51c160): person data 0x9e bit 1. A view, so the generated slot keeps its name.
class PersonFlags9eView : public padslots::PadAfter<cIGZUnknown, 29> {
public:
    virtual uint8_t IsData9eBit1Set() = 0;
};

// cTSObject slot 31: replaces the low state flags (the generated slot is unnamed).
class ObjectLowStateView : public padslots::PadAfter<cIGZUnknown, 28> {
public:
    virtual void SetLowStateFlags(uint32_t flags) = 0;
};
// cTSObject slot 121 (0x533c20): whether an animation state is running; the object is not deleted until it ends.
class ObjectAnimationStateView : public padslots::PadAfter<cIGZUnknown, 118> {
public:
    virtual uint8_t HasActiveAnimationState() = 0;
};
// The multi-tile face of an object (iid 0x5a6216f6).
class MultiTileView;
class MultiTileLinksView : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual MultiTileView *GetLeadTile() = 0; // slot 6
    virtual MultiTileView *GetNextTile() = 0; // slot 7
};
class MultiTileObjectView : public padslots::PadAfter<MultiTileLinksView, 3> {
public:
    virtual ifaces::cTSObject *GetObject() = 0; // slot 11
};
class MultiTileQueryView : public padslots::PadAfter<MultiTileObjectView, 3> {
public:
    virtual uint8_t HasAdjacencyTree() = 0; // slot 15
};
class MultiTileView : public padslots::PadAfter<MultiTileQueryView, 1> {
public:
    virtual void LeaveGroupAndRefreshAdjacency() = 0; // slot 17
};
constexpr uint32_t kMultiTileIid = 0x5a6216f6;
// The face of an object whose tree sim face follows it at +4.
constexpr uint32_t kObjectTreeSimOwnerIid = 0x99c7f5a;

// nTSSG::cIPerson (the scene's person model), reached through a virtual base; only slot 13 is called.
class NoBase {};
class PersonModelView : public padslots::PadAfter<NoBase, 13> {
public:
    virtual void SetSelected(uint32_t selected) = 0;
};
constexpr uint32_t kPersonModelClassId = 0xfa1c39f7, kPersonModelIid = 0x1a34f3f4;

// A reference to a person model, released through its virtual base.
struct PersonModelRef {
    RZAutoRef ref{};
    PersonModelRef() = default;
    PersonModelRef(const PersonModelRef &) = delete;
    PersonModelRef &operator=(const PersonModelRef &) = delete;
    ~PersonModelRef()
    {
        if (ref.mObject) ref.ReleaseVirtualBase();
    }
};

// An object dialog (iid 0x797ea13).
class ObjectDialogSetupView : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    // UNKNOWN: what slot 4 is for; every object dialog in src/ has the shared empty body (ret 4) there.
    virtual void UnidentifiedSlot4(void *subject) = 0;                   // slot 4
    virtual void SetObject(ifaces::cTSObject *object) = 0;               // slot 5
    virtual void Open(ifaces::cTSTreeStackElem *frame, void *param) = 0; // slot 6
};
class ObjectDialogView : public padslots::PadAfter<ObjectDialogSetupView, 5> {
public:
    virtual ifaces::cTSObject *GetObject() = 0; // slot 12
};
constexpr uint32_t kObjectDialogClassId = 0x3798e2db, kObjectDialogIid = 0x797ea13;

class UIServiceManagerView : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual cIGZUnknown *GetDialogManager() = 0; // slot 5
};
class DialogManagerView : public padslots::PadAfter<cIGZUnknown, 7> {
public:
    virtual bool CreateDialog(uint32_t classId, uint32_t iid, void **out) = 0; // slot 10
};

// The persist system (cached getter 0xb390c0) and its records.
class SaveRecordView : public cIGZUnknown {
public:
    virtual ifaces::cIGZOStream *GetStream() = 0; // slot 3
};
class PersistSystemView : public padslots::PadAfter<cIGZUnknown, 67> {
public:
    virtual void CreateRecord(uint32_t iid, void **out) = 0; // slot 70
    virtual void WriteRecord(void *segment, SaveRecordView *record, uint32_t type, uint32_t instance,
                             uint32_t flags) = 0; // slot 71
};
constexpr uint32_t kStreamRecordIid = 0x3b2271c0;

// GscObjectDefTable slots 33 and 34, around a save into `segment`.
class DefTableSaveView : public padslots::PadAfter<cIGZUnknown, 30> {
public:
    virtual void BeginSave(void *segment) = 0; // slot 33
    virtual void EndSave() = 0;                // slot 34
};

// The service GetCachedSingletonC returns: two weights slot 66 adds.
class WeightBView : public padslots::PadAfter<cIGZUnknown, 46> {
public:
    virtual int32_t GetWeightB() = 0; // slot 49
};
class WeightsView : public padslots::PadAfter<WeightBView, 1> {
public:
    virtual int32_t GetWeightA() = 0; // slot 51
};
// Slot 66's argument: two totals.
class SecondTotalView : public padslots::PadAfter<NoBase, 8> {
public:
    virtual int32_t GetSecondTotal() = 0; // slot 8
};
class FirstTotalView : public padslots::PadAfter<SecondTotalView, 1> {
public:
    virtual int32_t GetFirstTotal() = 0; // slot 10
};
class CountsView : public padslots::PadAfter<FirstTotalView, 6> {
public:
    virtual void SetFirstTotal(int32_t total) = 0;  // slot 17
    virtual void SetSecondTotal(int32_t total) = 0; // slot 18
};

// The event slots, taking the name and the argument words as the pointers they are.
class EventTreeView : public padslots::PadAfter<cIGZUnknown, 28> {
public:
    virtual uint32_t GetEventTreeId(const cIGZString *eventName, uint32_t unused1, uint32_t unused2) = 0; // slot 31
};
class ObjectEventView : public padslots::PadAfter<cIGZUnknown, 241> {
public:
    virtual void SendObjectEvent(const cIGZString *eventName, bool runOwnTree, bool propagate,
                                 uint16_t *args) = 0; // slot 244
};

constexpr uint32_t kObjectTypeSingleton = 7;
constexpr uint32_t kFieldRemovedInBuildMode = 0x1a, kFieldSingletonMask = 0x2a, kFieldObjectType = 9;

using CountedObjects =
    std::vector<cRZAutoRefCount<ifaces::cTSObject>, GZServiceAllocator<cRZAutoRefCount<ifaces::cTSObject>>>;
using ObjectIdList = std::vector<int16_t>;
using RecordIdList = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
using ModulesById = std::unordered_map<int, cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>>;

ObjectIdList &AsIdList(cEdithObjectModule::PointerVector<int16_t> &list)
{
    static_assert(sizeof(ObjectIdList) == sizeof(list), "std::vector<short> layout");
    return reinterpret_cast<ObjectIdList &>(list);
}

ModulesById &AsModulesById(cEdithObjectModule::EdithModuleMap &modules)
{
    static_assert(sizeof(ModulesById) == sizeof(modules), "std::unordered_map layout");
    return reinterpret_cast<ModulesById &>(modules);
}

// The value a std::map laid out at `header` holds under `key`, or null.
template <class T> T *FindInMap(const cEdithObjectModule::TreeHeader &header, int32_t key)
{
    using Map = std::map<int, T *>;
    static_assert(sizeof(Map) == sizeof(header), "std::map layout");
    const Map &map = reinterpret_cast<const Map &>(header);
    const auto found = map.find(key);
    return found == map.end() ? nullptr : found->second;
}

// push_back of a counted pointer into a std::vector whose storage comes from operator new.
void PushCounted(RefPtrVector &vector, cIGZUnknown *object)
{
    void *const value = object;
    if (vector.mLast == vector.mEnd) {
        vector.EmplaceReallocate(vector.mLast, &value);
        return;
    }
    *vector.mLast = value;
    if (object) object->AddRef();
    ++vector.mLast;
}

const char *LotEventName(int32_t lotEvent)
{
    switch (lotEvent) {
    case 0: return "import lot";
    case 1: return "evict lot";
    case 2: return "msg:show special";
    default: return nullptr;
    }
}

} // namespace

bool cEdithObjectModule::Init()
{
    if (!mInitialized) {
        reinterpret_cast<MessageIdSet &>(mMessageIds)
            .AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
        ReloadRoutingSlots();
        mInitialized = 1;
    }
    if (TSGlobals()->TestingCheatsEnabled()) {
        cRZString path;
        appinit::GetAppOptionText(0x4d4896ba, &path, 1, 0, -1);
        path += "OETreeDelete.xls";
        PathDelete(&path);
    }
    return true;
}

int32_t cEdithObjectModule::SaveLot(void *segment)
{
    FlushFlaggedDeletes();
    FlushPendingDeletes();
    auto *const defTable = As<DefTableSaveView>(TSGlobals()->GetObjectDefTable());
    defTable->BeginSave(segment);
    for (ifaces::cTSObject *object : mObjectList) object->UnidentifiedSlot203();

    auto *const persist =
        static_cast<PersistSystemView *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    cRZAutoRefCount<SaveRecordView> index;
    persist->CreateRecord(kStreamRecordIid, index.AsPPVoid());
    WriteObjectIndex(index->GetStream());
    UnidentifiedModuleSlot11(segment);
    SaveObjectsToFileRef(segment);
    WriteModuleData(As<cIGZOStream>(index->GetStream()));
    persist->WriteRecord(segment, index.Get(), kSaveChunkTag, 1, 0);
    UnidentifiedModuleSlot12(segment);

    cRZAutoRefCount<SaveRecordView> extra;
    persist->CreateRecord(kStreamRecordIid, extra.AsPPVoid());
    SaveObjectGroups(As<cIGZOStream>(extra->GetStream()));
    persist->WriteRecord(segment, extra.Get(), kSaveChunkTag, 2, 0);
    defTable->EndSave();
    return 0;
}

void cEdithObjectModule::RefreshSingletonObjects(uint32_t mask)
{
    CountedObjects matching;
    for (ifaces::cTSObject *object : mObjectList) {
        auto *const definition = As<ifaces::cITSObjectDefinition>(object->GetAttributeTable());
        if (mask & definition->GetField(kFieldSingletonMask))
            matching.push_back(cRZAutoRefCount<ifaces::cTSObject>(object));
    }

    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectDefTable *const defTable = globals->GetObjectDefTable();
    const bool buildMode = globals->GetGameStateController()->IsBuildModeOnly();
    for (uint32_t i = 0;; ++i) {
        ifaces::cITSObjectSelector *const selector = defTable->GetSelectorAt(i);
        if (!selector) break;
        if (selector->GetDefinition()->GetField(kFieldObjectType) != kObjectTypeSingleton) continue;
        ifaces::cITSObjectDefinition *const definition = selector->GetDefinition();
        if (!(mask & definition->GetField(kFieldSingletonMask))) continue;

        const bool removeAll = buildMode && definition->GetField(kFieldRemovedInBuildMode) != 0;
        uint16_t kept = 0;
        for (auto entry = matching.begin(); entry != matching.end();) {
            ifaces::cTSObject *const object = entry->Get();
            if (object->GetObjectInfo() == reinterpret_cast<ifaces::TokenObjectInfo *>(selector)) {
                if (kept == 0 && !removeAll) {
                    kept = object->GetObjectId();
                } else {
                    DeleteObject(object->GetObjectId());
                    entry = matching.erase(entry);
                    continue;
                }
            }
            ++entry;
        }
        if (kept == 0 && !removeAll) CreateObject(As<cITSObjectSelector>(selector), 0, 0, false);
    }
}

bool cEdithObjectModule::QueryModule(uint32_t id, uint32_t iid, void **out)
{
    ModulesById &modules = AsModulesById(mEdithModules);
    const auto found = modules.find(static_cast<int>(id));
    if (found == modules.end()) return false;
    return found->second->QueryInterface(iid, out);
}

bool cEdithObjectModule::RemoveModule(uint32_t id)
{
    ModulesById &modules = AsModulesById(mEdithModules);
    const auto found = modules.find(static_cast<int>(id));
    if (found == modules.end()) return false;
    modules.erase(found);
    return true;
}

void cEdithObjectModule::RequestObjectDelete(uint32_t objectId)
{
    auto *const object = FindObject(static_cast<int16_t>(objectId));
    if (!object || object->TestFlags(0x10000) || object->TestSecondaryFlags(1)) return;
    if (As<ObjectAnimationStateView>(object)->HasActiveAnimationState()) {
        object->SetSecondaryFlags(1, 1);
        AsIdList(mFlaggedForDelete).push_back(static_cast<int16_t>(object->GetObjectId()));
    } else {
        DeleteObjectDeferred(objectId, true);
    }
}

void cEdithObjectModule::FlushPendingDeletes()
{
    ObjectIdList &pending = AsIdList(mPendingDeletes);
    while (!pending.empty()) {
        const int16_t number = pending.front();
        pending.erase(pending.begin());
        auto *const object = FindObject(number);
        if (!object || !object->TestFlags(0x10000)) continue;
        if (object->ForwardsPrimitives()) {
            cRZAutoRefCount<MultiTileView> multiTile;
            object->QueryInterface(kMultiTileIid, multiTile.AsPPVoid());
            if (multiTile && multiTile->HasAdjacencyTree()) multiTile->LeaveGroupAndRefreshAdjacency();
        }
        DeleteObject(static_cast<uint16_t>(number));
    }
}

bool cEdithObjectModule::HasUnidentified1A68Entries(int32_t key) const
{
    const auto *const entries = FindInMap<std::vector<void *>>(mInstancesByGuid, key);
    return entries && !entries->empty();
}

void cEdithObjectModule::DeleteObjectsOfGuid(uint32_t guid)
{
    for (ifaces::cTSObject *object : mObjectList) {
        if (!object) continue;
        cRZAutoRefCount<MultiTileView> multiTile;
        if (!object->QueryInterface(kMultiTileIid, multiTile.AsPPVoid())) {
            if (object->GetObjectInfo()->GetDataId() == guid) DeleteObjectDeferred(object->GetObjectId(), true);
            continue;
        }
        cRZAutoRefCount<MultiTileView> part(multiTile->GetLeadTile());
        const uint32_t masterGuid = part->GetObject()->GetObjectInfo()->GetLinkedInfo()->GetDataId();
        bool matches = masterGuid == guid;
        while (!matches && part) {
            if (part->GetObject()->GetObjectInfo()->GetDataId() == guid) {
                matches = true;
            } else {
                part = part->GetNextTile();
            }
        }
        if (matches)
            DeleteObjectDeferred(multiTile->GetLeadTile()->GetObject()->GetObjectId(), true);
    }
}

uint8_t cEdithObjectModule::TickEnded(bool quiet)
{
    TSGlobals();
    uint8_t result = UpdateObjectDialogs();
    if (UnidentifiedModuleSlot8()) result = 1;
    if (!quiet) {
        FlushFlaggedDeletes();
        FlushPendingDeletes();
    }
    ifaces::cITSPerson *const selected = GetSelectedPerson();
    if (!selected || !selected->IsAutonomyEnabled() || As<PersonFlags9eView>(selected)->IsData9eBit1Set())
        SelectNextPerson();
    return result;
}

bool cEdithObjectModule::IsBuildModeOnly() { return TSGlobals()->GetGameStateController()->IsBuildModeOnly(); }

void cEdithObjectModule::SetSelectedPerson(ifaces::cITSPerson *person)
{
    if (person && (!person->IsAutonomyEnabled() || As<PersonFlags9eView>(person)->IsData9eBit1Set()))
        return;
    ifaces::cITSPerson *const previous = GetSelectedPerson();
    if (!GetCachedMessageServer()) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    if (!message) return;

    if (previous != person) {
        if (previous) {
            ifaces::cTSObject *const read = previous->GetSimObject();
            ifaces::cTSObject *const written = previous->GetSimObject();
            As<ObjectLowStateView>(written)->SetLowStateFlags(read->GetLowStateFlags() & ~2u);
            PersonModelRef model;
            if (previous->GetSimObject()->FindModelInterface(kPersonModelClassId, kPersonModelIid, &model.ref.mObject))
                static_cast<PersonModelView *>(model.ref.mObject)->SetSelected(0);
        }
        if (person) {
            ifaces::cTSObject *const read = person->GetSimObject();
            ifaces::cTSObject *const written = person->GetSimObject();
            As<ObjectLowStateView>(written)->SetLowStateFlags(read->GetLowStateFlags() | 2u);
            PersonModelRef model;
            if (person->GetSimObject()->FindModelInterface(kPersonModelClassId, kPersonModelIid, &model.ref.mObject))
                static_cast<PersonModelView *>(model.ref.mObject)->SetSelected(1);
        }
    }

    const int32_t global3 = As<ifaces::cTSSimulator>(TSGlobals()->GetSimulator())->GetGlobal(3);
    int32_t objectId = 0;
    int32_t simRow = 0;
    if (person) {
        objectId = static_cast<int16_t>(person->GetSimObject()->GetObjectId());
        simRow = static_cast<int16_t>(person->GetSimRow());
    }
    message->SetType(0x93);
    message->SetData1(static_cast<uint32_t>(objectId));
    message->SetData2(global3 != objectId);
    message->SetData3(static_cast<uint32_t>(simRow));
    static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

void cEdithObjectModule::BroadcastTreeEvent(const cIGZString *eventName, uint32_t arg0, uint32_t arg1, uint32_t arg2,
                                            uint32_t arg3)
{
    uint16_t args[4] = {static_cast<uint16_t>(arg0), static_cast<uint16_t>(arg1), static_cast<uint16_t>(arg2),
                        static_cast<uint16_t>(arg3)};
    for (ifaces::cTSObject *object : mObjectList) {
        ifaces::TreeOwner *const owner = object->GetTreeOwner();
        const auto treeId =
            static_cast<uint16_t>(As<EventTreeView>(owner)->GetEventTreeId(eventName, 0, 0));
        if (treeId == 0) continue;
        ifaces::cTSTreeSim *const treeSim = object->GetTreeSim();
        const uint16_t objectId = object->GetObjectId();
        treeSim->CallTree(owner, 0, treeId, objectId, 4, args, 0, 0);
    }
}

void cEdithObjectModule::BroadcastLotEvent(int32_t lotEvent, uint32_t arg0, uint32_t arg1, uint32_t arg2, uint32_t arg3)
{
    const char *const text = LotEventName(lotEvent);
    if (!text) return;
    cRZString name(text);
    BroadcastTreeEvent(static_cast<cIGZString *>(&name), arg0, arg1, arg2, arg3);
}

void cEdithObjectModule::BroadcastTokenEvent(const cIGZString *eventName, uint32_t arg0, uint32_t arg1, uint32_t arg2,
                                             uint32_t arg3)
{
    ifaces::GscObjectDefTable *const defTable = TSGlobals()->GetObjectDefTable();
    uint16_t args[4] = {static_cast<uint16_t>(arg0), static_cast<uint16_t>(arg1), static_cast<uint16_t>(arg2),
                        static_cast<uint16_t>(arg3)};
    ifaces::cITSPerson **const personsEnd = mPersons.mEnd;
    for (ifaces::cITSPerson **entry = mPersons.mBegin; entry != personsEnd; ++entry) {
        const cRZAutoRefCount<ifaces::cITSPerson> person(*entry);
        if (!person) continue;
        ifaces::cITSInventory *const inventory = person->GetSimInventory();
        if (!inventory) continue;

        cIGZUnknown **token = nullptr;
        cIGZUnknown **tokensEnd = nullptr;
        inventory->TokensBegin(&token);
        inventory->TokensEnd(&tokensEnd);
        for (; token != tokensEnd; ++token) {
            const cRZAutoRefCount<cIGZUnknown> held(*token);
            if (!held) continue;
            auto *const item = As<ifaces::cITSInventoryToken>(held.Get());
            if (item->GetFlags() & 4) continue;
            if (item->GetObjectId() == 0) continue;
            const uint32_t recordId = item->GetObjectId();

            RecordIdList definitions;
            if (!person->ReadObjectRecordIds(static_cast<int32_t>(recordId), &definitions)) continue;
            for (uint32_t i = 0; i < definitions.size(); ++i) {
                auto *const found = static_cast<ifaces::cITSObjectSelector *>(defTable->FindRecord(definitions[i]));
                if (!found) continue;
                auto *const master = static_cast<ifaces::cITSObjectSelector *>(found->GetMaster());
                if (!master || !master->GetDefinition()) continue;
                auto *const owner = static_cast<ifaces::TreeOwner *>(master->GetBehavior());
                if (static_cast<uint16_t>(As<EventTreeView>(owner)->GetEventTreeId(eventName, 0, 0)) == 0)
                    continue;

                const int16_t number = person->LoadFromSimInventory(static_cast<int32_t>(recordId));
                const cRZAutoRefCount<ifaces::cTSObject> object(
                    FindObject(number));
                if (object) {
                    As<ObjectEventView>(object.Get())->SendObjectEvent(eventName, true, true, args);
                    const int32_t stored = person->StoreObjectRecords(object->GetObjectId());
                    if (stored != 0) {
                        person->DeleteObjectRecords(recordId);
                        item->SetObjectId(static_cast<uint32_t>(stored));
                    }
                    DeleteObjectDeferred(object->GetObjectId(), true);
                }
                break;
            }
        }
    }
}

void cEdithObjectModule::BroadcastLotTokenEvent(int32_t lotEvent, uint32_t arg0, uint32_t arg1, uint32_t arg2,
                                                uint32_t arg3)
{
    const char *const text = LotEventName(lotEvent);
    if (!text) return;
    cRZString name(text);
    BroadcastTokenEvent(static_cast<cIGZString *>(&name), arg0, arg1, arg2, arg3);
}

void cEdithObjectModule::AccumulateUnidentifiedCounts(void *counter)
{
    auto *const weights = static_cast<WeightsView *>(GetCachedSingletonC());
    const int32_t weightB = weights->GetWeightB();
    const int32_t weightA = weights->GetWeightA();
    auto *const counts = static_cast<CountsView *>(counter);
    for (ifaces::cTSObject *object : mObjectList) {
        if (object->HasAttributeF()) {
            counts->SetFirstTotal(counts->GetFirstTotal() + weightA);
        } else if (object->HasPositiveAttribute27()) {
            counts->SetFirstTotal(counts->GetFirstTotal() + weightB);
        }
        if (object->HasDefinitionFields27Or28Or45()) counts->SetSecondTotal(counts->GetSecondTotal() + 1);
    }
}

void cEdithObjectModule::AddUnidentified1A44Entry(cIGZUnknown *entry)
{
    {
        const cRZAutoRefCount<cIGZUnknown> held(entry);
        static_assert(sizeof(ServiceRefVector) == sizeof(mLotChangeBlockers), "counted vector layout");
        reinterpret_cast<ServiceRefVector &>(mLotChangeBlockers).PushBack(held.Get());
    }
    const bool hasEntries = HasUnidentified1A44Entries();
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(0xde);
    message->SetData1(!hasEntries);
    static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

void cEdithObjectModule::SetObjectStateValue(int32_t id, uint32_t value)
{
    const int32_t index = id - 1;
    if (index < 0 || static_cast<uint32_t>(index) >= static_cast<uint32_t>(mObjectStates.mEnd - mObjectStates.mBegin))
        return;
    mObjectStates.mBegin[index] = (mObjectStates.mBegin[index] & 0xffff0000u) | (value & 0xffffu);
}

void cEdithObjectModule::RestoreObjectStateValue(int32_t id)
{
    auto *const object = FindObject(id);
    if (object) {
        cRZAutoRefCount<cIGZUnknown> face;
        object->QueryInterface(kObjectTreeSimOwnerIid, face.AsPPVoid());
        auto *const treeSim = As<ifaces::cTSTreeSim>(reinterpret_cast<uint8_t *>(face.Get()) + 4);
        const cRZAutoRefCount<cIGZUnknown> frameRef(As<cIGZUnknown>(treeSim->FindLastRealFrame()));
        if (frameRef) {
            auto *const frame = As<ifaces::cTSTreeStackElem>(frameRef.Get());
            const cRZAutoRefCount<cIGZUnknown> ownerRef(As<cIGZUnknown>(frame->GetOwner()));
            if (ownerRef) {
                auto *const owner = As<ifaces::TreeOwner>(ownerRef.Get());
                const cRZAutoRefCount<cIGZUnknown> treeRef(
                    As<cIGZUnknown>(owner->GetTree(static_cast<uint16_t>(frame->GetTreeId()))));
                if (treeRef) {
                    auto *const tree = As<ifaces::cTSBehaviorTree>(treeRef.Get());
                    const cRZAutoRefCount<cIGZUnknown> nodeRef(
                        As<cIGZUnknown>(tree->GetNode(frame->GetNodeIndex())));
                    if (nodeRef && As<ifaces::cTSBehaviorNode>(nodeRef.Get())->GetOpcode() == 0) {
                        const int32_t value = GetObjectStateValue(id);
                        if (static_cast<int16_t>(value) >= 0) frame->SetArg(0, static_cast<uint16_t>(value));
                    }
                }
            }
        }
    }
    SetObjectStateValue(id, static_cast<uint32_t>(-2));
}

int32_t cEdithObjectModule::GetObjectStateValue(int32_t id) const
{
    return static_cast<int16_t>(mObjectStates.mBegin[id - 1]);
}

void cEdithObjectModule::SetObjectStateFlags(int32_t id, uint32_t flags, bool on)
{
    mObjectStates.mBegin[id - 1] &= ~(flags << 16);
    if (on) mObjectStates.mBegin[id - 1] |= flags << 16;
}

bool cEdithObjectModule::TestObjectStateFlags(int32_t id, uint32_t flags) const
{
    return (mObjectStates.mBegin[id - 1] & (flags << 16)) != 0;
}

cIQueuedObjectDialog *cEdithObjectModule::FindObjectDialog(ifaces::cTSObject *object)
{
    for (cIQueuedObjectDialog **entry = mObjectDialogs.mBegin; entry != mObjectDialogs.mEnd; ++entry) {
        auto *const dialog = As<ObjectDialogView>(*entry);
        if (dialog->GetObject() && dialog->GetObject() == object) return *entry;
    }
    return nullptr;
}

void cEdithObjectModule::CreateObjectDialog(void *subject, void *param)
{
    cRZAutoRefCount<ObjectDialogView> dialog;
    GZCOM()->GetClassObject(kObjectDialogClassId, kObjectDialogIid, dialog.AsPPVoid());
    dialog->UnidentifiedSlot4(subject);
    dialog->Open(nullptr, param);
    PushCounted(reinterpret_cast<RefPtrVector &>(mObjectDialogs), dialog.Get());
}

void cEdithObjectModule::OpenObjectDialog(ifaces::cTSObject *object, ifaces::cTSTreeStackElem *frame, void *param,
                                          uint32_t classId)
{
    cRZAutoRefCount<ObjectDialogView> dialog;
    if (auto *const ui = As<UIServiceManagerView>(GetUIServiceManager())) {
        if (auto *const manager = ui->GetDialogManager())
            As<DialogManagerView>(manager)->CreateDialog(classId, kObjectDialogIid, dialog.AsPPVoid());
    }
    if (!dialog) return;
    dialog->SetObject(object);
    dialog->Open(frame, param);
    PushCounted(reinterpret_cast<RefPtrVector &>(mObjectDialogs), dialog.Get());
}

void cEdithObjectModule::SetDialogChecksEnabled(uint8_t enabled) { mDialogChecksEnabled = enabled; }

uint8_t cEdithObjectModule::GetDialogChecksEnabled() const { return mDialogChecksEnabled; }

ifaces::cITSObjectGroup *cEdithObjectModule::FindObjectGroupById(int32_t id) const
{
    return FindInMap<ifaces::cITSObjectGroup>(mObjectGroupsById, id);
}

uint8_t cEdithObjectModule::CollectSubtreeObjectIds(int32_t id, char *name, uint32_t arg2, uint32_t skipChildren)
{
    auto *const object = FindObject(static_cast<int16_t>(id));
    if (!object) return 0;
    ObjectIdList ids;
    return object->CollectSubtreeObjectIds(&ids, 0, name, arg2, 1, skipChildren);
}

void cEdithObjectModule::ReloadRoutingSlots()
{
    static_assert(offsetof(cEdithObjectModule, mObjectsEndCapacity) - offsetof(cEdithObjectModule, mObjectsBegin) == 8);
    reinterpret_cast<RefPtrVector &>(mObjectsBegin).Clear();
    mObjectStates.mEnd = mObjectStates.mBegin;
    ReadRoutingSlots();
}

void cEdithObjectModule::ReadRoutingSlots()
{
    ifaces::GscObjectDefTable *const defTable = TSGlobals()->GetObjectDefTable();
    cRZAutoRefCount<ifaces::cITSSlotLoader> loader;
    GZCOM()->GetClassObject(0xfba4da52, 0xfba4da51, loader.AsPPVoid());
    loader->SetFileRef(defTable->GetConstantsSegment(), 0);
    loader->FillObjectSlots(100, nullptr, &mRoutingSlots, nullptr);
}
