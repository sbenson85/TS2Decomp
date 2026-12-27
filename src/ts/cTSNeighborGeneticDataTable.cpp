#include "ts/cTSNeighborGeneticDataTable.h"

#include "app/AppDebugger.h"
#include "game/vtable.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ifaces/ComFramework.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSDataImportExportContext.h"
#include "ifaces/cITSNeighborDataImportExportContext.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/cRZVariant.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "ts/cTSFamilyDataImportExportContext.h" // ServiceWordVector

#include <cstring>
#include <new>
#include <string>

namespace {
constexpr uint32_t kUnknownId = 1;
constexpr uint32_t kSerializableId = 0xe4fda3d4;
constexpr uint32_t kDataContainerId = 0x8db5bf48;
constexpr uint32_t kPersistResourceId = 0x456b8f1d;
constexpr uint32_t kPropertySetId = 0x4bb0d269;     // the data objects' interface
constexpr uint32_t kDBSegmentId = 0x656b8f0c;       // cIGZPersistDBSegment
constexpr uint32_t kNeighborContextId = 0x0db5c0c2; // cITSNeighborDataImportExportContext, asked of a context
constexpr uint32_t kStreamReaderId = 0x051b11bd;    // ReadFromHolder asks its holder for this
constexpr uint32_t kStreamWriterId = 0xc51b11cb;    // WriteToHolder
constexpr uint32_t kFormatVersion = 1;
constexpr uint32_t kExportInstance = 1; // Export's key instance; Import tries 1, then 0

ifaces::cITSPersistSystem *PersistSystem()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

cIGZPersistResourceManager *ResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
}

// The persist system's resource under a key, into `out`. Its interface declares the key (four words) as Key16.
bool GetResource(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey &key, uint32_t riid, void **out)
{
    return persist->GetResource(reinterpret_cast<const ::Key16 *>(&key), riid, out, 0, 0) != 0;
}

// The property name buffer of the copy loop: an empty std::string with a zeroed small buffer. The data objects fill it
// with text allocated through the allocator service, so a heap buffer is freed the same way (0x152b80).
struct PropertyName {
    std::string text;
    PropertyName() { std::memset(text.data(), 0, 16); }
    PropertyName(const PropertyName &) = delete;
    PropertyName &operator=(const PropertyName &) = delete;
    ~PropertyName() noexcept
    {
        if (text.capacity() > 15) appdebugger::FreeStringBuffer(&text, text.data(), uint32_t(text.capacity()));
        new (&text) std::string();
    }
};

// Copies every (name, value) property of `from` into `to`. False when `from` has no property at all.
bool CopyProperties(ifaces::cIGZPropertySetString *from, ifaces::cIGZPropertySetString *to)
{
    PropertyName name;
    void *value = nullptr;
    if (!from->GetFirst(&name.text, &value)) return false;
    do {
        to->SetProperty(&name.text, value);
    } while (from->GetNext(&name.text, &value)); // the property after `name`
    return true;
}
} // namespace

cTSNeighborGeneticDataTable *__cdecl cTSNeighborGeneticDataTable::Create() { return new cTSNeighborGeneticDataTable; }

cTSNeighborGeneticDataTable::cTSNeighborGeneticDataTable() : mRefCount(0), mKey{}, mModified(false), mData() {}

cTSNeighborGeneticDataTable::~cTSNeighborGeneticDataTable() = default;

// ---- cIGZUnknown ----

bool cTSNeighborGeneticDataTable::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kUnknownId:
    case kSerializableId:
    case kIid: *out = static_cast<cITSNeighborGeneticDataTable *>(this); break;
    case kPersistResourceId: *out = static_cast<cIGZPersistResource *>(this); break;
    case kDataContainerId: *out = static_cast<cITSDataContainer *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cTSNeighborGeneticDataTable::AddRef() { return ++mRefCount; }

uint32_t cTSNeighborGeneticDataTable::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZSerializable ----

// Version, metadata, count, then every id; the id's data object goes into the database as a resource of its own.
bool cTSNeighborGeneticDataTable::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kFormatVersion);
    stream->SetMetadata(new cRZVariant(uint32_t(kFormatVersion)));
    stream->SetUint32(uint32_t(mData.size()));
    ifaces::cITSPersistSystem *persist = PersistSystem();
    if (!persist) return false;
    bool saved = true;
    for (const auto &[id, entry] : mData) {
        stream->SetUint32(id);
        const NeighborGeneticDataRef data(entry);
        cRZAutoRefCount<cIGZPersistResource> resource;
        // ORIGINAL-BUG: a null data object (Set(id, null), or a Read whose lookup hands out null) is queried through its
        // null vtable here and crashes.
        if (data->QueryInterface(kPersistResourceId, resource.AsPPVoid())) {
            // Saved under this table's group and the neighbour's id, then it gets its own key back.
            const cGZPersistResourceKey ownKey = resource->GetKey();
            resource->SetKey(DataKey(id));
            if (!persist->SaveResource(As<ifaces::cIGZPersistResource>(resource.Get()), nullptr)) saved = false;
            resource->SetKey(ownKey);
        }
    }
    return saved;
}

// Version (ignored), count, then every id. An id whose data object is not in the database is dropped; one that the table
// already has keeps its object.
bool cTSNeighborGeneticDataTable::Read(ifaces::cIGZIStream *stream)
{
    // Failed reads leave these as they were (stack words in the original): they start at zero.
    uint32_t version = 0, count = 0, id = 0;
    stream->GetUint32(&version);
    stream->GetUint32(&count);
    ifaces::cITSPersistSystem *persist = PersistSystem();
    if (!persist) return false;
    for (uint32_t i = 0; i < count; ++i) {
        stream->GetUint32(&id);
        NeighborGeneticDataRef data;
        if (GetResource(persist, DataKey(id), kPropertySetId, data.AsPPVoid())) {
            const NeighborGeneticDataMap::value_type entry(id, data);
            mData.insert(entry);
        }
    }
    return true;
}

uint32_t cTSNeighborGeneticDataTable::GetGZCLSID() { return kClassId; }

// ---- cITSNeighborGeneticDataTable ----

bool cTSNeighborGeneticDataTable::Clear()
{
    mData.clear();
    mModified = false;
    return true;
}

bool cTSNeighborGeneticDataTable::Save()
{
    ifaces::cITSPersistSystem *persist = PersistSystem();
    if (!persist) return false;
    cRZAutoRefCount<ifaces::cIGZPersistDBSegment> segment;
    const cGZPersistResourceKey key = GetKey();
    if (!persist->FindSegment(&key, kDBSegmentId, segment.AsPPVoid())) return false;
    cIGZPersistResource *self = this;
    const bool saved = persist->SaveResource(As<ifaces::cIGZPersistResource>(self), segment.Get()) != 0;
    const bool flushed = segment->Flush() != 0; // flushed whether or not the save worked
    mModified = false;
    return saved && flushed;
}

bool cTSNeighborGeneticDataTable::Set(uint32_t id, ifaces::cIGZPropertySetString *data)
{
    mModified = true;
    const auto found = mData.find(id);
    if (found != mData.end()) {
        found->second.Assign(data);
        return true;
    }
    const NeighborGeneticDataMap::value_type entry(id, data); // one counted reference, released after the insert
    mData.insert(entry);
    return false;
}

bool cTSNeighborGeneticDataTable::Remove(uint32_t id)
{
    const auto found = mData.find(id);
    if (found == mData.end()) return false;
    mModified = true;
    mData.erase(found);
    return true;
}

bool cTSNeighborGeneticDataTable::IsModified() { return mModified; }

void cTSNeighborGeneticDataTable::SetModified() { mModified = true; }

ifaces::cIGZPropertySetString *cTSNeighborGeneticDataTable::Get(uint32_t id)
{
    const auto found = mData.find(id);
    return found != mData.end() ? found->second.Get() : nullptr;
}

uint32_t cTSNeighborGeneticDataTable::Count() { return uint32_t(mData.size()); }

uint32_t cTSNeighborGeneticDataTable::FirstId() { return mData.empty() ? kNoId : mData.begin()->first; }

// kNoId as well when `id` itself is not in the table.
uint32_t cTSNeighborGeneticDataTable::NextId(uint32_t id)
{
    auto entry = mData.find(id);
    if (entry == mData.end() || ++entry == mData.end()) return kNoId;
    return entry->first;
}

ifaces::cIGZPropertySetString *cTSNeighborGeneticDataTable::CreateData()
{
    cIGZPersistResourceManager *manager = ResourceManager();
    if (!manager) return nullptr;
    NeighborGeneticDataRef created;
    manager->CreateResourceWithNewKey(kDataResourceType, kPropertySetId, created.AsPPVoid(), 0, 0);
    return created.Get();
}

// Leaves the modified flag alone: what it stores is in the database already, or empty.
ifaces::cIGZPropertySetString *cTSNeighborGeneticDataTable::LoadOrCreate(uint32_t id)
{
    cIGZPersistResourceManager *manager = ResourceManager();
    if (!manager) return nullptr;
    NeighborGeneticDataRef data;
    const bool loaded = static_cast<uint8_t>(manager->GetResource(DataKey(id), kPropertySetId, data.AsPPVoid(), 0, 0)) != 0;
    if (!loaded) manager->CreateResourceWithNewKey(kDataResourceType, kPropertySetId, data.AsPPVoid(), 0, 0);
    if (data) mData[id].Assign(data.Get());
    return data.Get();
}

uint32_t cTSNeighborGeneticDataTable::GetRefCount() { return mRefCount; }

bool cTSNeighborGeneticDataTable::ReadFromHolder(cIGZUnknown *holder)
{
    cRZAutoRefCount<ifaces::cIGZIStream> reader;
    return holder->QueryInterface(kStreamReaderId, reader.AsPPVoid()) && Read(reader.Get());
}

bool cTSNeighborGeneticDataTable::WriteToHolder(cIGZUnknown *holder)
{
    cRZAutoRefCount<ifaces::cIGZOStream> writer;
    return holder->QueryInterface(kStreamWriterId, writer.AsPPVoid()) && Write(writer.Get());
}

cIGZPersistResource *cTSNeighborGeneticDataTable::GetPersistResource() { return this; }

// ---- cITSDataContainer ----

bool cTSNeighborGeneticDataTable::CollectReferenced(ifaces::cITSDataImportExportContext *) { return false; }

// Saves a copy of the data of the context's neighbours as a new table (instance 1 of the context's group) into the
// context's database segment. False without a neighbour context or a segment.
bool cTSNeighborGeneticDataTable::Export(ifaces::cITSDataImportExportContext *context)
{
    cRZAutoRefCount<ifaces::cITSNeighborDataImportExportContext> neighbors;
    if (!context || !context->QueryInterface(kNeighborContextId, neighbors.AsPPVoid())) return false;
    cRZAutoRefCount<cIGZUnknown> segment;
    if (!context->QueryHeld(kDBSegmentId, segment.AsPPVoid())) return false;
    ServiceWordVector ids;
    neighbors->CopyAll(&ids);
    cRZAutoRefCount<cITSNeighborGeneticDataTable> copy;
    GZCOM()->GetClassObject(kClassId, kIid, copy.AsPPVoid()); // not checked: a failed creation faults below
    const cGZPersistResourceKey copyKey = {kClassId, context->GetGroup(), kExportInstance, 0};
    copy->GetPersistResource()->SetKey(copyKey);
    for (uint32_t id : ids) {
        ifaces::cIGZPropertySetString *data = Get(id);
        if (!data) continue;
        ifaces::cIGZPropertySetString *duplicate = copy->CreateData();
        CopyProperties(data, duplicate);
        copy->Set(id, duplicate); // also when the data object has no property
    }
    return PersistSystem()->SaveResource(As<ifaces::cIGZPersistResource>(copy->GetPersistResource()), segment.Get()) != 0;
}

// Reads the table of the context's group (instance 1, else instance 0) and copies the data of every neighbour the context
// lists into this table, under the id the context maps it to. True when there is such a table and every id is mapped.
bool cTSNeighborGeneticDataTable::Import(ifaces::cITSDataImportExportContext *context)
{
    cRZAutoRefCount<ifaces::cITSNeighborDataImportExportContext> neighbors;
    if (!context || !context->QueryInterface(kNeighborContextId, neighbors.AsPPVoid())) return false;
    cRZAutoRefCount<cIGZUnknown> segment; // only asked for: without one there is nothing to import from
    if (!context->QueryHeld(kDBSegmentId, segment.AsPPVoid())) return false;
    const uint32_t group = context->GetGroup();
    ifaces::cITSPersistSystem *persist = PersistSystem();
    cRZAutoRefCount<cITSNeighborGeneticDataTable> loaded;
    if (!GetResource(persist, {kClassId, group, kExportInstance, 0}, kIid, loaded.AsPPVoid()) &&
        !GetResource(persist, {kClassId, group, 0, 0}, kIid, loaded.AsPPVoid()))
        return false;
    bool allMapped = true;
    ServiceWordVector ids;
    neighbors->CopyAll(&ids);
    for (uint32_t id : ids) {
        uint32_t mapped = 0;
        if (!neighbors->MapId(id, &mapped)) {
            allMapped = false;
            continue;
        }
        ifaces::cIGZPropertySetString *duplicate = CreateData();
        ifaces::cIGZPropertySetString *data = loaded->Get(id);
        if (data && CopyProperties(data, duplicate)) Set(mapped, duplicate);
    }
    return allMapped;
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSNeighborGeneticDataTable::GetKey() { return mKey; }

bool cTSNeighborGeneticDataTable::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSNeighborGeneticDataTable::GetType() { return mKey.type; }
uint32_t cTSNeighborGeneticDataTable::GetGroup() { return mKey.group; }
uint32_t cTSNeighborGeneticDataTable::GetInstance() { return mKey.instance; }

bool cTSNeighborGeneticDataTable::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSNeighborGeneticDataTable::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSNeighborGeneticDataTable::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

// ---- the RVA hooks' adapters (qualified calls, see the header) ----

cTSNeighborGeneticDataTable *__fastcall cTSNeighborGeneticDataTableAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSNeighborGeneticDataTable;
}

uint32_t __fastcall cTSNeighborGeneticDataTableAdapters::GetGZCLSID(cIGZSerializable *face, void *)
{
    return static_cast<Self *>(face)->Self::GetGZCLSID();
}
