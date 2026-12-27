#include "ts/cTSPersistResourceFactoryNeighborGeneticDataTable.h"

#include "game/vtable.h" // As
#include "gz/cIGZPersistDBRecord.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "ts/cTSNeighborGeneticDataTable.h" // the resource

namespace {
constexpr uint32_t kUnknownId = 1; // cIGZUnknown
}

// The scalar deleting destructor (slot 7, 0x4f0b50) is the compiler's: this destructor (the vtable store), then
// operator delete(this, 8) when bit 0 of the flags is set.
cTSPersistResourceFactoryNeighborGeneticDataTable::~cTSPersistResourceFactoryNeighborGeneticDataTable() = default;

// 0x4f0f90
cTSPersistResourceFactoryNeighborGeneticDataTable *cTSPersistResourceFactoryNeighborGeneticDataTable::Create()
{
    return new cTSPersistResourceFactoryNeighborGeneticDataTable;
}

// slot 0 (folded 0x1ee250)
bool cTSPersistResourceFactoryNeighborGeneticDataTable::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownId && riid != kFactoryId) return false;
    *out = this;
    AddRef();
    return true;
}

// slot 1 (folded 0x148fb0)
uint32_t cTSPersistResourceFactoryNeighborGeneticDataTable::AddRef()
{
    return ++mRefCount;
}

// slot 2 (folded 0x1ee310)
uint32_t cTSPersistResourceFactoryNeighborGeneticDataTable::Release()
{
    if (mRefCount <= 1) {
        delete this; // slot 7 with 1
        return 0;
    }
    return --mRefCount;
}

// slot 3 (folded 0x431e60): a resource of the record's key type, asked for the persist resource face, then for `riid` into
// `out`, then read from the record (slot 5). The created resource is released at the end whatever happened.
bool cTSPersistResourceFactoryNeighborGeneticDataTable::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                                                      uint32_t, uint32_t)
{
    const uint32_t type = static_cast<const cGZPersistResourceKey *>(record->GetKey())->type;
    cRZAutoRefCount<cIGZUnknown> resource;
    bool result = false;
    // ORIGINAL-BUG: 0x431e60 when Read fails after QueryInterface has filled *out, false goes out with *out still set and
    // its reference taken: a caller that takes false as "nothing handed out" leaks the resource.
    if (CreateInstanceByType(type, kResourceId, resource.AsPPVoid(), 0, 0) && resource->QueryInterface(riid, out) &&
        Read(resource.Get(), As<cIGZUnknown>(record)))
        result = true;
    return result;
}

// 0x4f0c50: a new genetic data table for its type, asked for `riid`; false for any other type.
bool cTSPersistResourceFactoryNeighborGeneticDataTable::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t,
                                                                            uint32_t)
{
    if (type != cTSNeighborGeneticDataTable::kClassId) return false;
    // The original's allocation is null-tested (the AddRef skipped on failure) but QueryInterface is then called on the
    // null object; ours throws std::bad_alloc from new instead, so no null object is reached.
    const cRZAutoRefCount<cTSNeighborGeneticDataTable> table(new cTSNeighborGeneticDataTable);
    return table->QueryInterface(riid, out);
}

// 0x4f1320: the resource takes the record's key, then its genetic data table reads itself from the record. The key goes to
// the resource itself, which callers hand in as its persist resource face.
bool cTSPersistResourceFactoryNeighborGeneticDataTable::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cITSNeighborGeneticDataTable> table;
    if (!resource->QueryInterface(cTSNeighborGeneticDataTable::kIid, table.AsPPVoid())) return false;
    static_cast<cIGZPersistResource *>(resource)->SetKey(static_cast<cIGZPersistDBRecord *>(record)->GetKey());
    return table->ReadFromHolder(record);
}

// 0x4f1ae0: the resource's genetic data table writes itself to the record.
bool cTSPersistResourceFactoryNeighborGeneticDataTable::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cITSNeighborGeneticDataTable> table;
    return resource->QueryInterface(cTSNeighborGeneticDataTable::kIid, table.AsPPVoid()) && table->WriteToHolder(record);
}

// slot 8 (folded 0x147a30)
uint32_t cTSPersistResourceFactoryNeighborGeneticDataTable::GetRefCount()
{
    return mRefCount;
}
