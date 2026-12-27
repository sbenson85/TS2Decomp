// cEdithObjectModule's later slots: the attached modules, off-world clean-up, the lot's value, saved object records,
// flagged deletes, object dialogs, the save's module data and object groups, and notifying slotted objects.
#include "simantics/cEdithObjectModule.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZVariant.h"
#include "sg/cObjectModule.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/SimGeometry.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSSlot.h"
#include "ts/cTSObjectGroup.h"
#include "world/cWorldDB.h"

#include <map>
#include <unordered_map>
#include <vector>

namespace {

// ---- other objects ----
// cTSObject slot 121 (0x533c20): whether an animation state is running; the object is not deleted until it ends.
class ObjectAnimationStateView : public padslots::PadAfter<cIGZUnknown, 118> {
public:
    virtual uint8_t HasActiveAnimationState() = 0;
};

// The main toolbar (cITSMainToolbar slot 91, 0x418bc0): object dialogs wait while it runs a dialog of its own.
class MainToolbarView : public padslots::PadAfter<cIGZUnknown, 88> {
public:
    virtual bool IsRunningDialog() = 0; // slot 91
};

// The multi-tile face of an object (iid 0x5a6216f6).
class MultiTileView;
class MultiTileLinksView : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual MultiTileView *GetLeadTile() = 0; // slot 6
};
class MultiTileView : public padslots::PadAfter<MultiTileLinksView, 4> {
public:
    virtual ifaces::cTSObject *GetObject() = 0; // slot 11
};
constexpr uint32_t kMultiTileIid = 0x5a6216f6;

// The catalog's slot 77 (by class id) and the product it returns, whose price (cITSProduct::GetPrice, 0x25f0b0) is in a
// virtual base.
class NoBase {};
class ProductValueBase : public padslots::PadAfter<NoBase, 20> {
public:
    virtual uint16_t GetPrice() = 0; // slot 20
};
class ProductFirstBase {
public:
    virtual void UnidentifiedSlot0() {}
};
class ProductView : public virtual ProductFirstBase, public virtual ProductValueBase {
public:
    virtual void UnidentifiedSlot0Own() {}
};
class CatalogProductView : public padslots::PadAfter<cIGZUnknown, 74> {
public:
    virtual ProductView *FindProduct(uint32_t classId) = 0; // slot 77
};
constexpr uint32_t kBonusProductClassId = 0x2c7bf690;

// The simulation service (GetCachedSingletonC): the string at its +0xb4 (cITSSimSystem slots 24 and 26, GetStringB4 and
// SetStringB4).
class ServiceTextView : public padslots::PadAfter<cIGZUnknown, 21> {
public:
    virtual cIGZString *GetStringB4() = 0; // slot 24
};
class ServiceTextSetView : public padslots::PadAfter<ServiceTextView, 1> {
public:
    virtual void SetStringB4(const cIGZString *text) = 0; // slot 26
};

constexpr uint32_t kObjectRecordType = 0x4f6fd33d;
// The record types that go with an object record's instance.
constexpr uint32_t kObjectRecordExtraTypes[] = {0xaf74f8cd, 0xaf74f8e0};
constexpr uint32_t kSegmentIid = 0x656b8f0c, kRecordStreamIid = 0x51b11bd;
constexpr uint32_t kRecordOpenForReading = 1;
// Object record format: 2 added a list of triples, 3 the object ids.
constexpr int32_t kRecordVersionTriples = 2, kRecordVersionObjectIds = 3;
constexpr uint32_t kMessageNoSelectablePersons = 0x96, kMessageLotChangeBlockersChanged = 0xde;
constexpr uint32_t kDialogStateWaiting = 0, kDialogStateFinished = 5;
constexpr uint32_t kObjectTreeEventSlotted = 3, kFunctionEntrySlotted = 3, kObjectTreeEventBonus = 0x30;
constexpr uint32_t kFieldFlags28 = 0x28;
constexpr uint32_t kAttributeCategory = 0x3b;
constexpr uint32_t kObjectKindPerson = 2, kObjectKindHidden = 7, kObjectKindBonusA = 0xb, kObjectKindBonusB = 0xc;
constexpr uint32_t kAgeCategory13 = 13;
constexpr int32_t kVersionMessageHandlers = 0xc4;
constexpr uint32_t kObjectGroupsFormat = 2, kObjectGroupsFormatDiscard = 1;

using ModulesById = std::unordered_map<int, cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>>;
using ObjectIdList = std::vector<int16_t>;
using ObjectGroupMap = std::map<int, cRZAutoRefCount<cITSObjectGroup>>;
using CountedVector = std::vector<cRZAutoRefCount<cIGZUnknown>>;

ModulesById &AsModulesById(cEdithObjectModule::EdithModuleMap &modules)
{
    static_assert(sizeof(ModulesById) == sizeof(modules), "std::unordered_map layout");
    return reinterpret_cast<ModulesById &>(modules);
}

ObjectIdList &AsIdList(cEdithObjectModule::PointerVector<int16_t> &list)
{
    static_assert(sizeof(ObjectIdList) == sizeof(list), "std::vector<short> layout");
    return reinterpret_cast<ObjectIdList &>(list);
}

ObjectGroupMap &AsObjectGroups(cEdithObjectModule::TreeHeader &header)
{
    static_assert(sizeof(ObjectGroupMap) == sizeof(header), "std::map layout");
    return reinterpret_cast<ObjectGroupMap &>(header);
}

// A vector of counted pointers, to erase from the way std::vector does.
template <class T> CountedVector &AsCounted(cEdithObjectModule::PointerVector<T *> &vector)
{
    static_assert(sizeof(CountedVector) == sizeof(vector), "std::vector layout");
    return reinterpret_cast<CountedVector &>(vector);
}

// The streams' error state; only the low byte counts.
template <class Stream> bool Failed(Stream *stream) { return static_cast<uint8_t>(stream->GetError()) != 0; }

} // namespace

// The segment that holds the record, as the persist system says (null when none does). Its owner keeps it alive.
cIGZPersistDBSegment *cEdithObjectModule::FindRecordSegment(const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<cIGZPersistDBSegment> found;
    auto *const persist = static_cast<ifaces::cITSPersistSystem *>(
        CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    persist->FindSegment(&key, kSegmentIid, found.AsPPVoid());
    return found.Get();
}

bool cEdithObjectModule::AddModule(uint32_t id, nTSSG::cIEdithObjectModuleAggregate *module)
{
    ModulesById &modules = AsModulesById(mEdithModules);
    if (modules.find(static_cast<int>(id)) != modules.end()) return false;
    const ModulesById::value_type entry(static_cast<int>(id), module);
    modules.insert(entry);
    return true;
}

void cEdithObjectModule::RemoveAllModules() { AsModulesById(mEdithModules).clear(); }

int32_t cEdithObjectModule::DeleteObjectsOutsideLot()
{
    auto *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    for (ListNode<ifaces::cTSObject *> *node = mObjectList.mHead->mNext; node != mObjectList.mHead;) {
        uint8_t tileBytes[4]{};
        node->mValue->GetTileBytes(tileBytes);
        ListNode<ifaces::cTSObject *> *next;
        if (node->mValue->ForwardsPrimitives()) {
            // A multi-tile object's parts follow its lead tile in the list: the whole run is passed over, and only the
            // part reached here is tested.
            cRZAutoRefCount<MultiTileView> face;
            node->mValue->QueryInterface(kMultiTileIid, face.AsPPVoid());
            ifaces::cTSObject *const lead = face->GetLeadTile()->GetObject();
            ListNode<ifaces::cTSObject *> *part = mObjectList.mHead->mNext;
            while (part != mObjectList.mHead && part->mValue != lead) part = part->mNext;
            part = part->mNext;
            cRZAutoRefCount<MultiTileView> partFace;
            part->mValue->QueryInterface(kMultiTileIid, partFace.AsPPVoid());
            while (part != mObjectList.mHead && part->mValue->ForwardsPrimitives() &&
                   (lead == part->mValue || partFace->GetLeadTile()->GetObject() == lead))
                part = part->mNext;
            next = part;
        } else {
            next = node->mNext;
        }
        nTSWorld::WorldTile tile{};
        simgeom::TileFromBytes(&tile.x, tileBytes);
        if (!world->IsInside(&tile)) DeleteObject(node->mValue->GetObjectId());
        node = next;
    }
    return 0;
}

void cEdithObjectModule::ComputeLotObjectMetrics(int32_t *furnishedValue, int32_t *unfurnishedValue,
                                                 uint8_t *hasFlagA, uint8_t *hasFlagB, uint8_t *hasFlagC,
                                                 uint8_t *hasFlagD)
{
    *furnishedValue = 0;
    *unfurnishedValue = 0;
    *hasFlagA = 0;
    *hasFlagB = 0;
    *hasFlagC = 0;
    *hasFlagD = 0;
    for (ifaces::cTSObject *object : mObjectList) {
        if (object->TestFlags(0x10000) || object->TestFlags(0x20000)) continue;
        if (object->ObjectKind() == kObjectKindPerson) {
            cRZAutoRefCount<ifaces::cITSPerson> person;
            if (object->QueryInterface(kPersonIid, person.AsPPVoid()) &&
                person->GetAgeCategory() == kAgeCategory13)
                *hasFlagB = 1;
        } else {
            const auto attribute = static_cast<int16_t>(object->GetAttribute(kAttributeCategory));
            if (attribute == 1)
                *hasFlagA = 1;
            else if (attribute == 30)
                *hasFlagC = 1;
        }

        if (auto *const info = As<ifaces::cITSObjectSelector>(object->GetObjectInfo())) {
            if (auto *const master = static_cast<ifaces::cITSObjectSelector *>(info->GetMaster())) {
                if (auto *const definition = master->GetDefinition()) {
                    if (definition->GetField(kFieldFlags28) >> 10 & 1) continue;
                }
            }
        }
        // Of a multi-tile object, only the lead tile counts.
        if (object->ForwardsPrimitives()) {
            cRZAutoRefCount<MultiTileView> face;
            object->QueryInterface(kMultiTileIid, face.AsPPVoid());
            if (face && face.Get() != face->GetLeadTile()) continue;
        }
        if (object->ObjectKind() == kObjectKindHidden) continue;

        uint8_t tileBytes[4]{};
        nTSWorld::WorldTile tile{};
        simgeom::TileFromBytes(&tile.x, object->GetTileBytes(tileBytes));
        if (!object->IsAvailable()) continue;
        if (object->HasDefinitionFields27Or28Or45() &&
            !static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetByteTile(&tile))
            *hasFlagD = 1;

        if (object->ShouldDeleteOnLotReset()) {
            *furnishedValue += object->GetScaledAttribute29Or69();
        } else if (object->GetDefinitionField45() != 0) {
            *unfurnishedValue += object->GetScaledAttribute29Or69();
        } else {
            const int32_t kind = object->ObjectKind();
            if (kind != kObjectKindBonusA && kind != kObjectKindBonusB) continue;
            int16_t choice = 1;
            if (object->NotifyObjectEvent(kObjectTreeEventBonus, object->GetObjectId(), nullptr, 0, 0))
                choice = object->GetArgument(0);
            uint16_t productValue = 0;
            if (auto *const catalog = reinterpret_cast<CatalogProductView *>(TSGlobals()->GetCatalog())) {
                if (ProductView *const product = catalog->FindProduct(kBonusProductClassId))
                    productValue = static_cast<ProductValueBase *>(product)->GetPrice();
            }
            uint16_t bonus = 0;
            if (choice == 2 || choice == 3)
                bonus = productValue;
            else if (choice == 4)
                bonus = static_cast<uint16_t>(productValue * 2);
            *unfurnishedValue += object->GetScaledAttribute29Or69() + static_cast<int16_t>(bonus);
        }
    }
}

void cEdithObjectModule::RemoveUnidentified1A44Entry(cIGZUnknown *entry)
{
    for (void **at = mLotChangeBlockers.mBegin; at != mLotChangeBlockers.mEnd; ++at) {
        if (*at != entry) continue;
        CountedVector &entries = AsCounted(mLotChangeBlockers);
        entries.erase(entries.begin() + (at - mLotChangeBlockers.mBegin));
        break;
    }
    const bool hasEntries = HasUnidentified1A44Entries();
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageLotChangeBlockersChanged);
    message->SetData1(!hasEntries);
    static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

bool cEdithObjectModule::ReadObjectRecordIds(int32_t recordId, ObjectRecordIdList *outIds, uint32_t group,
                                             cIGZPersistDBSegment *segment)
{
    if (recordId <= 0) return false;
    const cGZPersistResourceKey key{kObjectRecordType, group, static_cast<uint32_t>(recordId), 0};
    if (!segment) {
        segment = FindRecordSegment(key);
        if (!segment) return false;
    }

    bool read = false;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    auto **const opened = static_cast<cIGZPersistDBRecord **>(static_cast<void *>(record.AsPPVoid()));
    if (!segment->OpenRecord(key, opened, kRecordOpenForReading)) return false;
    {
        cRZAutoRefCount<cIGZIStream> stream;
        if (record->QueryInterface(kRecordStreamIid, stream.AsPPVoid())) {
            int32_t version = 0;
            int32_t metadata = 0;
            stream->GetSint32(&version);
            stream->GetSint32(&metadata);
            stream->SetOwner(new cRZVariant(metadata));
            if (version >= kRecordVersionTriples) {
                int32_t triples = 0;
                stream->GetSint32(&triples);
                for (int32_t i = 0; i < triples; ++i) {
                    uint32_t first = 0, second = 0, third = 0;
                    stream->GetUint32(&first);
                    stream->GetUint32(&second);
                    stream->GetUint32(&third);
                }
            }
            int32_t count = 0;
            stream->GetSint32(&count);
            if (version >= kRecordVersionObjectIds) {
                for (int32_t i = 0; i < count; ++i) {
                    int32_t id = 0;
                    stream->GetSint32(&id);
                    outIds->push_back(static_cast<uint32_t>(id));
                }
                read = true;
            }
        }
        segment->CloseRecord(record.Get());
    }
    return read;
}

bool cEdithObjectModule::DeleteObjectRecords(uint32_t objectId, uint32_t group, cIGZPersistDBSegment *segment)
{
    if (static_cast<int32_t>(objectId) <= 0) return false;
    const cGZPersistResourceKey key{kObjectRecordType, group, objectId, 0};
    if (!segment) {
        segment = FindRecordSegment(key);
        if (!segment) return false;
    }
    if (!segment->TestForRecord(key)) return false;
    segment->DeleteRecord(key);

    cIGZPersistResourceKeyList keys;
    segment->GetResourceKeyList(&keys, nullptr);
    for (const cGZPersistResourceKey other : keys) {
        if ((other.type == kObjectRecordExtraTypes[0] || other.type == kObjectRecordExtraTypes[1]) &&
            other.instance == objectId)
            segment->DeleteRecord(other);
    }
    segment->Flush();
    return true;
}

void cEdithObjectModule::FlushFlaggedDeletes()
{
    ObjectIdList ready;
    ObjectIdList &flagged = AsIdList(mFlaggedForDelete);
    for (auto entry = flagged.begin(); entry != flagged.end();) {
        auto *const object = FindObject(*entry);
        if (!object) {
            entry = flagged.erase(entry);
        } else if (!object->TestSecondaryFlags(1)) {
            entry = flagged.erase(entry);
            object->SetSecondaryFlags(1, 0);
        } else if (!As<ObjectAnimationStateView>(object)->HasActiveAnimationState()) {
            entry = flagged.erase(entry);
            object->SetSecondaryFlags(1, 0);
            ready.push_back(static_cast<int16_t>(object->GetObjectId()));
        } else {
            ++entry;
        }
    }
    for (const int16_t number : ready) DeleteObjectDeferred(static_cast<uint16_t>(number), true);
}

void cEdithObjectModule::NotifyIfNoSelectablePersons(cITSPerson *removed)
{
    if (!removed || mSelectablePersons.mBegin != mSelectablePersons.mEnd) return;
    if (!UnidentifiedSlot37() || !GetCachedMessageServer()) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    if (message) {
        message->SetType(kMessageNoSelectablePersons);
        static_cast<ifaces::cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
    }
}

uint8_t cEdithObjectModule::UpdateObjectDialogs()
{
    if (mShowingObjectDialog) return 1;
    auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    auto *const toolbar = static_cast<MainToolbarView *>(GetCachedSingletonB());
    uint8_t result = 0;
    if (!winMgr || !toolbar) return result;

    // Starts over after every dialog run or dropped.
    for (bool changed = true; changed;) {
        changed = false;
        if (winMgr->IsModal() || toolbar->IsRunningDialog()) break;
        for (cIQueuedObjectDialog **entry = mObjectDialogs.mBegin; entry != mObjectDialogs.mEnd; ++entry) {
            cIQueuedObjectDialog *const dialog = *entry;
            if (!dialog) continue;
            if (dialog->GetState() == kDialogStateWaiting && mDialogChecksEnabled) {
                mShowingObjectDialog = 1;
                if (dialog->Show()) result = 1;
                mShowingObjectDialog = 0;
                changed = true;
                break;
            }
            if (dialog->GetState() == kDialogStateFinished) {
                CountedVector &dialogs = AsCounted(mObjectDialogs);
                dialogs.erase(dialogs.begin() + (entry - mObjectDialogs.mBegin));
                changed = true;
                break;
            }
        }
    }
    return result;
}

bool cEdithObjectModule::ReadModuleData(cIGZIStream *stream, int32_t version)
{
    ifaces::GscObjectDefTable *const defTable = TSGlobals()->GetObjectDefTable();
    const void *const xmtoSelector = defTable->GetXmtoSelector();
    const void *const transientSelector = defTable->GetTransientPersonSelector();

    int32_t count = 0;
    stream->GetSint32(&count);
    static_assert(sizeof(std::vector<uint32_t>) == sizeof(mObjectStates), "std::vector layout");
    auto &states = reinterpret_cast<std::vector<uint32_t> &>(mObjectStates);
    const auto objects = static_cast<int32_t>(mObjectsEnd - mObjectsBegin);
    states.resize(static_cast<size_t>(objects < count ? count : objects));
    for (int32_t i = 0; i < count; ++i) {
        int32_t state = 0;
        stream->GetSint32(&state);
        auto *const object = FindObject(i + 1);
        const void *info = object ? object->GetObjectInfo() : nullptr;
        if (object && (info == xmtoSelector || info == transientSelector))
            states[i] |= 0x10000;
        else
            states[i] = static_cast<uint32_t>(state);
    }

    int32_t unused = 0;
    stream->GetSint32(&unused);
    static_assert(sizeof(ServiceRefVector) == sizeof(mLotChangeBlockers), "counted vector layout");
    auto &entries = reinterpret_cast<ServiceRefVector &>(mLotChangeBlockers);
    entries.Clear();
    int32_t entryCount = 0;
    stream->GetSint32(&entryCount);
    int32_t id = 0;
    for (int32_t i = 0; i < entryCount; ++i) {
        stream->GetSint32(&id);
        if (ifaces::cTSObject *const object = FindObject(id)) {
            const cRZAutoRefCount<cIGZUnknown> held(As<cIGZUnknown>(object));
            entries.PushBack(held.Get());
        }
    }
    stream->GetSint32(&id);

    cRZString text;
    stream->GetGZStr(&text);
    if (void *const service = GetCachedSingletonC())
        static_cast<ServiceTextSetView *>(service)->SetStringB4(&text);

    if (version >= kVersionMessageHandlers) {
        uint32_t messages = 0;
        stream->GetUint32(&messages);
        for (uint32_t i = 0; i < messages; ++i) {
            uint32_t messageId = 0;
            uint32_t handlers = 0;
            stream->GetUint32(&messageId);
            stream->GetUint32(&handlers);
            for (uint32_t j = 0; j < handlers; ++j) {
                int32_t objectId = 0;
                cRZString treeName;
                stream->GetSint32(&objectId);
                stream->GetGZStr(&treeName);
                RegisterMessageHandler(FindObject(objectId), messageId, &treeName);
            }
        }
    }
    Failed(stream);
    return !Failed(stream);
}

bool cEdithObjectModule::WriteModuleData(cIGZOStream *stream)
{
    const auto count = static_cast<int32_t>(mObjectStates.mEnd - mObjectStates.mBegin);
    stream->SetSint32(count);
    int32_t live = 0;
    for (int32_t i = 0; i < count; ++i) {
        uint32_t state = 0;
        if (FindObject(i + 1)) {
            ++live;
            state = mObjectStates.mBegin[i];
        }
        stream->SetSint32(static_cast<int32_t>(state));
    }
    stream->SetSint32(live);

    stream->SetSint32(static_cast<int32_t>(mLotChangeBlockers.mEnd - mLotChangeBlockers.mBegin));
    for (void **entry = mLotChangeBlockers.mBegin; entry != mLotChangeBlockers.mEnd; ++entry) {
        int32_t number = 0;
        if (*entry) number = static_cast<int16_t>(static_cast<ifaces::cTSObject *>(*entry)->GetObjectId());
        stream->SetSint32(number);
    }
    stream->SetSint32(0);

    void *const service = GetCachedSingletonC();
    cRZString text;
    if (service) text = *static_cast<ServiceTextSetView *>(service)->GetStringB4();
    stream->SetGZStr(&text);

    stream->SetUint32(mMessageHandlers.mEntries.mSize);
    for (const MessageHandlers &message : mMessageHandlers.mEntries) {
        stream->SetUint32(message.mMessageId);
        stream->SetUint32(message.mHandlers.mEntries.mSize);
        for (const ObjectMessageHandler &handler : message.mHandlers.mEntries) {
            stream->SetSint32(handler.mObjectId);
            stream->SetGZStr(&handler.mTreeName);
        }
    }
    Failed(stream);
    return !Failed(stream);
}

bool cEdithObjectModule::LoadObjectGroups(cIGZIStream *stream)
{
    uint32_t format = 0;
    stream->GetUint32(&format);
    int32_t count = 0;
    stream->GetSint32(&count);
    ObjectGroupMap &groups = AsObjectGroups(mObjectGroupsById);
    int32_t id = 0;
    for (int32_t i = 0; i < count; ++i) {
        stream->GetSint32(&id);
        const cRZAutoRefCount<cITSObjectGroup> group(new cTSObjectGroup);
        group->Load(stream);
        groups[id] = group;
    }
    // Format 1 kept groups that are no longer wanted: a second list is read past and everything dropped.
    if (format == kObjectGroupsFormatDiscard) {
        int32_t extra = 0;
        stream->GetSint32(&extra);
        for (int32_t i = 0; i < extra; ++i) {
            int32_t ignored = 0;
            stream->GetSint32(&ignored);
        }
        groups.clear();
    }
    return !Failed(stream);
}

bool cEdithObjectModule::SaveObjectGroups(cIGZOStream *stream)
{
    stream->SetUint32(kObjectGroupsFormat);
    ObjectGroupMap &groups = AsObjectGroups(mObjectGroupsById);
    stream->SetSint32(static_cast<int32_t>(groups.size()));
    for (auto &[id, group] : groups) {
        if (Failed(stream)) break;
        stream->SetSint32(id);
        group->Save(stream);
    }
    return !Failed(stream);
}

void cEdithObjectModule::ClearObjectGroups() { AsObjectGroups(mObjectGroupsById).clear(); }

void cEdithObjectModule::NotifySlottedObjects(ifaces::cTSObject *object)
{
    if (!object) return;
    const auto slots = static_cast<int32_t>(object->GetSlotCount());
    ObjectIdList occupants;
    for (int32_t i = 0; i < slots; ++i) {
        const int16_t occupant = static_cast<cITSObjectSlot *>(object->GetSlot(i))->GetOccupantId();
        if (occupant) occupants.push_back(occupant);
    }
    for (const int16_t number : occupants) {
        auto *const held = FindObject(number);
        if (!held || held->TestFlags(0x10000) || held->TestFlags(0x20000)) continue;
        if (static_cast<uint16_t>(held->GetEntryTreeId(kFunctionEntrySlotted)) == 0) continue;
        held->NotifyObjectEvent(kObjectTreeEventSlotted, 0, nullptr, 0, 0);
    }
}
