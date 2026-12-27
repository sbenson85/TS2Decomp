// cEdithObjectModule's end of life and its object records: dropping the last reference, the destructor, saving an
// object with the skin materials it wears and loading it back.
#include "simantics/cEdithObjectModule.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "game/vtable.h"
#include "gz/cIGZPersistDBSegment.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cTSObject.h"
#include "rz/MessageIdSet.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "simantics/cEdithObjectModuleContainers.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"

#include <map>
#include <memory>
#include <vector>

namespace {

using namespace edithmodule;

// ---- other objects ----
// cTSObject slot 105: a word saved with each object, which slot 88 (0x425af0) reads back as a part count. The one body
// (0x6c6b0, shared) always answers 0.
class ObjectSavedPartCountView : public padslots::PadAfter<cIGZUnknown, 102> {
public:
    virtual uint32_t GetSavedPartCount() = 0;
};
// cTSObject slot 202 (0x53aa80 for an object): given the record's metadata and the placement after loading.
class ObjectAdvancePhaseView : public padslots::PadAfter<cIGZUnknown, 199> {
public:
    virtual void AdvancePhase(int32_t metadata, uint16_t *placement) = 0;
};
// cTSObject slot 205 (RestartMainTree).
class ObjectRestartView : public padslots::PadAfter<ObjectAdvancePhaseView, 2> {
public:
    virtual void RestartMainTree() = 0;
};

// The 0x3b2271bb face of a packed segment (cITSPersistDBSegment): records are only saved in one of kind 1.
class PackedSegmentView : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual uint32_t GetKind() = 0; // slot 6
};

class NoBase {};
// The scene model of an object (iid 0xfa1c39ed), released through its virtual base.
class LoadedModelView : public padslots::PadAfter<NoBase, 84> {
public:
    virtual void SyncPlacement(uint32_t apply) = 0; // slot 84, 0x270570
};
struct ModelRef {
    RZAutoRef ref{};
    ModelRef() = default;
    ModelRef(const ModelRef &) = delete;
    ModelRef &operator=(const ModelRef &) = delete;
    ~ModelRef()
    {
        if (ref.mObject) ref.ReleaseVirtualBase();
    }
};
constexpr uint32_t kModelClassId = 0xfa1c39f7, kModelIid = 0xfa1c39ed;

// The sink cTSObject slot 285 hands each skin material and texture key to.
class SkinKeySink {
public:
    virtual void AddKey(const cGZPersistResourceKey *key) = 0;
};
class SkinKeyList : public SkinKeySink {
public:
    void AddKey(const cGZPersistResourceKey *key) override { mKeys.push_back(*key); }
    std::vector<cGZPersistResourceKey> mKeys;
};

// A list of segments as the persist system fills it: counted pointers in the allocator service's storage.
struct SegmentList : ServiceRefVector {
    SegmentList() : ServiceRefVector{} {}
    SegmentList(const SegmentList &) = delete;
    SegmentList &operator=(const SegmentList &) = delete;
    ~SegmentList() { ReleaseAndFree(); }
    cIGZPersistDBSegment *First() const { return static_cast<cIGZPersistDBSegment *>(mFirst[0]); }
};

constexpr uint32_t kObjectRecordType = 0x4f6fd33d, kRecordOStreamIid = 0xc51b11cb, kRecordIStreamIid = 0x51b11bd;
constexpr uint32_t kPackedSegmentIid = 0x3b2271bb;
constexpr uint32_t kRecordOpenForReading = 1;
// Object record format: 2 added the skin keys, 3 the objects' GUIDs.
constexpr int32_t kRecordVersion = 4, kRecordVersionSkinKeys = 2, kRecordVersionGuids = 3;

// The type a material (TXMT) or texture (TXTR) is kept under beside an object record; 0 for other types.
uint32_t SavedSkinType(uint32_t type)
{
    switch (type) {
    case 0x49596978: return 0xaf74f8cd;
    case 0x1c4a276c: return 0xaf74f8e0;
    default: return 0;
    }
}

ifaces::cITSPersistSystem *PersistSystem()
{
    return static_cast<ifaces::cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

ifaces::cITSLotInfo *CurrentLot()
{
    return static_cast<ifaces::cITSGameStateController *>(GetGameStateController())->GetCurrentLotInfo();
}

// ---- loading a record's objects ----
using ObjectRemap = std::map<int16_t, int16_t>;
using LoadedObjects = std::vector<cRZAutoRefCount<ifaces::cTSObject>>;

struct ObjectLoad {
    cEdithObjectModule &module;
    cIGZIStream *stream;
    int32_t version;
    uint32_t lotGroup;
    ObjectRemap &remap;
    LoadedObjects &loaded;
    int16_t first = 0; // the first object created

    // Reads the object just created as `number`. False when no first object could be made.
    bool Read(int16_t number)
    {
        if (first == 0) {
            first = number;
            if (number == 0) return false;
        }
        const cRZAutoRefCount<ifaces::cTSObject> object(module.FindObject(number));
        loaded.push_back(object);
        object->SetLightingOverride(1, lotGroup);
        object->ReadWithModel(As<ifaces::cIGZIStream>(stream), &remap, true, version);
        return true;
    }

    // One saved object: its GUID and, for a GUID with no definition, the number of parts it was made of (0: one object).
    // False when the load has to stop.
    bool Load(ifaces::GscObjectDefTable *definitions)
    {
        int32_t guid = 0;
        int32_t parts = 0;
        stream->GetSint32(&guid);
        stream->GetSint32(&parts);
        auto *const found = static_cast<ifaces::cITSObjectSelector *>(definitions->FindRecord(guid));
        cRZAutoRefCount<ifaces::cITSObjectSelector> definition(found);
        if (found) return Read(module.CreateObject(As<cITSObjectSelector>(definition.Get()), 0, 0, true));

        // The definition is gone: stand-ins of the placeholder definition are made.
        if (auto *const placeholder = definitions->GetXmtoSelector()) definition = placeholder;
        if (parts == 0) return Read(module.CreateObject(As<cITSObjectSelector>(definition.Get()), 0, 0, true));
        for (int32_t part = 0; part < parts; ++part) {
            if (!Read(module.CreateObject(As<cITSObjectSelector>(definition.Get()), 0, 1, true))) break;
        }
        return true;
    }
};

// ---- the module's containers ----
template <class Container, class Layout> void DestroyContainer(Layout &layout)
{
    static_assert(sizeof(Container) == sizeof(Layout), "container layout");
    std::destroy_at(reinterpret_cast<Container *>(&layout));
}

template <class T> void DestroyCounted(cEdithObjectModule::PointerVector<T> &vector)
{
    static_assert(sizeof(ServiceRefVector) == sizeof(vector), "counted vector layout");
    reinterpret_cast<ServiceRefVector &>(vector).ReleaseAndFree();
}

} // namespace

uint32_t cEdithObjectModule::Release()
{
    const uint32_t count = --mRefCount;
    if (count == 0) delete this;
    return count;
}

cEdithObjectModule::~cEdithObjectModule()
{
    // The members go in reverse order of declaration.
    if (mRoomConnectivityGraph) static_cast<cRZUnknown *>(mRoomConnectivityGraph)->Release();
    DestroyContainer<HandlersByMessage>(mMessageHandlers);
    DestroyContainer<MessageIdsByObject>(mObjectMessageIds);
    static_assert(offsetof(cEdithObjectModule, mObjectGroupsEndCapacity) -
                          offsetof(cEdithObjectModule, mObjectGroupsBegin) + sizeof(void *) ==
                      sizeof(ObjectGroups),
                  "std::vector layout");
    std::destroy_at(reinterpret_cast<ObjectGroups *>(&mObjectGroupsBegin));
    DestroyContainer<ObjectGroupMap>(mObjectGroupsById);
    DestroyContainer<MessageIdSet>(mMessageIds);
    DestroyContainer<ModulesById>(mEdithModules);
    static_assert(sizeof(RefPtrVector) == sizeof(mObjectDialogs), "counted vector layout");
    reinterpret_cast<RefPtrVector &>(mObjectDialogs).Destroy();
    DestroyCounted(mRoutingSlots);
    DestroyCounted(mObjectsOfKinds0d12);
    DestroyCounted(mSelectablePersons);
    DestroyCounted(mPersons);
    DestroyContainer<InstancesByGuid>(mInstancesByGuid);
    DestroyContainer<ObjectIdList>(mFlaggedForDelete);
    DestroyContainer<ObjectIdList>(mPendingDeletes);
    DestroyCounted(mLotChangeBlockers);
    DestroyContainer<ListedObjects>(mObjectList);
    DestroyContainer<ObjectStates>(mObjectStates);
    reinterpret_cast<ServiceRefVector &>(mObjectsBegin).ReleaseAndFree();
    DestroyContainer<OpaqueList>(mUnreadObjects);
    if (mObjectIndexRecord) mObjectIndexRecord->Release();
    for (uint32_t lifeStage = kLifeStageCount; lifeStage-- > 0;) {
        for (uint32_t function = kObjectFunctionCount; function-- > 0;)
            DestroyContainer<InteractionGroup>(mInteractionGroups[lifeStage][function]);
    }
}

int32_t cEdithObjectModule::StoreObjectRecords(uint32_t objectId, uint32_t group, cIGZPersistDBSegment *segment,
                                               uint32_t skipChildren)
{
    if (!segment) {
        segment = FindRecordSegment(cGZPersistResourceKey{kObjectRecordType, group, 0, 0});
        if (!segment) return 0;
    }
    if (!segment->IsWritable()) return 0;
    cRZAutoRefCount<PackedSegmentView> packed;
    if (segment->QueryInterface(kPackedSegmentIid, packed.AsPPVoid()) && packed->GetKind() != 1) return 0;

    ifaces::cTSObject *const object = FindObject(static_cast<int16_t>(objectId));
    if (!object) return 0;
    std::vector<int16_t> ids;
    object->CollectSubtreeObjectIds(&ids, 0, nullptr, 0, 0, skipChildren);
    if (ids.empty()) return 0;

    SkinKeyList skins;
    for (const int16_t number : ids)
        FindObject(number)->AddModelSkinTextureKeys(static_cast<SkinKeySink *>(&skins));

    const int32_t recordId = cTSInventory::ReserveObjectIds(1, group, segment);
    const cGZPersistResourceKey key{kObjectRecordType, group, static_cast<uint32_t>(recordId), 0};
    if (segment->TestForRecord(key)) DeleteObjectRecords(recordId, group, segment);

    cRZAutoRefCount<cIGZPersistDBRecord> record;
    auto **const created = static_cast<cIGZPersistDBRecord **>(static_cast<void *>(record.AsPPVoid()));
    if (!segment->CreateNewRecord(key, created)) return 0;
    cRZAutoRefCount<cIGZOStream> stream;
    if (record->QueryInterface(kRecordOStreamIid, stream.AsPPVoid())) {
        stream->SetSint32(kRecordVersion);
        stream->SetSint32(kSaveVersion);
        stream->SetSint32(static_cast<int32_t>(skins.mKeys.size()));
        for (const cGZPersistResourceKey &skin : skins.mKeys) {
            stream->SetUint32(skin.type);
            stream->SetUint32(skin.instance);
            stream->SetUint32(skin.resource);
        }
        // An object is recorded by the GUID of its definition's master.
        const auto masterGuid = [](ifaces::cTSObject *saved) {
            auto *const selector = As<ifaces::cITSObjectSelector>(saved->GetObjectInfo());
            return static_cast<ifaces::cITSObjectSelector *>(selector->GetMaster())->GetGUID();
        };
        const auto count = static_cast<int32_t>(ids.size());
        stream->SetSint32(count);
        for (int32_t i = 0; i < count; ++i)
            stream->SetSint32(static_cast<int32_t>(masterGuid(FindObject(ids[i]))));
        for (int32_t i = 0; i < count; ++i) {
            ifaces::cTSObject *const part = FindObject(ids[i]);
            stream->SetSint32(static_cast<int32_t>(masterGuid(part)));
            stream->SetSint32(static_cast<int32_t>(As<ObjectSavedPartCountView>(part)->GetSavedPartCount()));
            if (!part->WriteWithModel(As<ifaces::cIGZOStream>(stream.Get()), true)) {
                segment->CloseRecord(record.Get());
                segment->DeleteRecord(key);
                segment->Flush();
                return 0;
            }
        }
    }
    segment->CloseRecord(record.Get());
    segment->Flush();

    if (!skins.mKeys.empty()) {
        auto *const persist = PersistSystem();
        const uint32_t lotGroup = persist->GetGroupIdForPath(CurrentLot()->GetFileName());
        SegmentList contentSegments;
        persist->GetSegmentsForGroup(lotGroup, &contentSegments);
        const cRZAutoRefCount<cIGZPersistDBSegment> content(contentSegments.First());
        const cRZAutoRefCount<cIGZPersistDBSegment> destination(segment);
        // Each copy takes the record's group and instance, its place in the list as the resource word.
        uint32_t index = 1;
        for (const cGZPersistResourceKey &skin : skins.mKeys) {
            const uint32_t savedType = SavedSkinType(skin.type);
            if (skin.group == lotGroup && savedType != 0) {
                const cGZPersistResourceKey saved{savedType, key.group, key.instance, index};
                if (content->TestForRecord(skin)) {
                    persist->LockSystem();
                    persist->CopyRecord(&skin, As<ifaces::cIGZPersistDBSegment>(content.Get()), &saved,
                                        As<ifaces::cIGZPersistDBSegment>(segment));
                    persist->UnlockSystem();
                }
            }
            ++index;
        }
        segment->Flush();
    }
    return recordId;
}

int16_t cEdithObjectModule::LoadObjectFromRecords(int32_t recordId, uint32_t group, cIGZPersistDBSegment *segment,
                                                  uint16_t *placement)
{
    if (recordId <= 0) return 0;
    auto *const persist = PersistSystem();
    const cGZPersistResourceKey key{kObjectRecordType, group, static_cast<uint32_t>(recordId), 0};
    if (!segment) {
        segment = FindRecordSegment(key);
        if (!segment) return 0;
    }

    std::vector<cGZPersistResourceKey> skins;
    // The record's key and the skins copied back are listed, but nothing reads the list (nor does the original).
    std::vector<cGZPersistResourceKey> restored;
    // The group the loaded objects' skins belong to: the lot's, when there is a numbered one.
    uint32_t lotGroup = group;
    ifaces::cITSLotInfo *const lot = CurrentLot();
    if (lot->GetLotNumber() != -1) lotGroup = persist->GetGroupIdForPath(lot->GetFileName());

    cRZAutoRefCount<cIGZPersistDBRecord> record;
    auto **const opened = static_cast<cIGZPersistDBRecord **>(static_cast<void *>(record.AsPPVoid()));
    if (!segment->OpenRecord(key, opened, kRecordOpenForReading)) return 0;
    ObjectRemap remap;
    LoadedObjects loaded;
    restored.push_back(key);

    cRZAutoRefCount<cIGZIStream> stream;
    int32_t version = 0;
    int32_t metadata = 0;
    int16_t first = 0;
    if (record->QueryInterface(kRecordIStreamIid, stream.AsPPVoid())) {
        stream->GetSint32(&version);
        stream->GetSint32(&metadata);
        stream->SetOwner(new cRZVariant(metadata));

        if (version >= kRecordVersionSkinKeys) {
            int32_t skinCount = 0;
            stream->GetSint32(&skinCount);
            for (int32_t i = 0; i < skinCount; ++i) {
                uint32_t type = 0, instance = 0, resource = 0;
                stream->GetUint32(&type);
                stream->GetUint32(&instance);
                stream->GetUint32(&resource);
                skins.push_back(cGZPersistResourceKey{type, 0, instance, resource});
            }
            if (!skins.empty()) {
                // Copies the materials and textures kept beside the record back into the lot's group.
                const cRZAutoRefCount<cIGZPersistDBSegment> source(segment);
                SegmentList contentSegments;
                persist->GetSegmentsForGroup(lotGroup, &contentSegments);
                const cRZAutoRefCount<cIGZPersistDBSegment> content(contentSegments.First());
                uint32_t index = 1;
                for (const cGZPersistResourceKey &skin : skins) {
                    cGZPersistResourceKey wanted = skin;
                    wanted.group = lotGroup;
                    const cGZPersistResourceKey saved{SavedSkinType(skin.type), key.group, key.instance, index++};
                    if (saved.type == 0 || segment->TestForRecord(wanted) || !segment->TestForRecord(saved)) continue;
                    persist->LockSystem();
                    bool copied = false;
                    if (content) {
                        copied = persist->CopyRecord(&saved, As<ifaces::cIGZPersistDBSegment>(segment), &wanted,
                                                     As<ifaces::cIGZPersistDBSegment>(content.Get())) != 0;
                    }
                    persist->UnlockSystem();
                    if (copied) restored.push_back(wanted);
                }
            }
        }

        int32_t objectCount = 0;
        stream->GetSint32(&objectCount);
        if (version >= kRecordVersionGuids) {
            for (int32_t i = 0; i < objectCount; ++i) {
                int32_t guid = 0; // read past: each object repeats its own below
                stream->GetSint32(&guid);
            }
        }
        ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
        ObjectLoad load{*this, stream.Get(), version, lotGroup, remap, loaded};
        for (int32_t i = 0; i < objectCount; ++i) {
            if (!load.Load(definitions)) {
                segment->CloseRecord(record.Get());
                return 0;
            }
        }
        first = load.first;
    }
    segment->CloseRecord(record.Get());
    if (first == 0 || loaded.empty()) return first;

    // New numbers for the ids the objects were saved with, past every object there is.
    const auto offset = static_cast<uint16_t>(GetObjectCount() + 100);
    for (uint32_t i = 0; i < loaded.size(); ++i) {
        const cRZAutoRefCount<ifaces::cTSObject> object(loaded[i]);
        object->RemapObjectIds(&remap, static_cast<int16_t>(offset), true);
        if (object->GetObjectId() == static_cast<uint16_t>(first)) {
            object->SetAttribute(2, 0);
            object->SetAttribute(3, 0xffffffff);
        }
        object->SetLightingOverride(0, 0);
    }
    for (uint32_t i = 0; i < loaded.size(); ++i) {
        const cRZAutoRefCount<ifaces::cTSObject> object(loaded[i]);
        As<ObjectRestartView>(object.Get())->RestartMainTree();
    }
    for (uint32_t i = 0; i < loaded.size(); ++i) {
        const cRZAutoRefCount<ifaces::cTSObject> object(loaded[i]);
        As<ObjectAdvancePhaseView>(object.Get())->AdvancePhase(metadata, placement);
    }

    const cRZAutoRefCount<ifaces::cTSObject> lead(loaded[0]);
    if (lead) {
        int32_t facing = 2;
        lead->SetFacing(&facing, 1);
        for (uint32_t i = 0; i < loaded.size(); ++i) {
            const cRZAutoRefCount<ifaces::cTSObject> object(loaded[i]);
            ModelRef model;
            if (object && object->FindModelInterface(kModelClassId, kModelIid, &model.ref.mObject))
                static_cast<LoadedModelView *>(model.ref.mObject)->SyncPlacement(1);
        }
    }
    return first;
}
