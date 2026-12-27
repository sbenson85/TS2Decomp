#include "simantics/cTSPersistResourceFactoryTreeTable.h"

#include "game/vtable.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "simantics/cTSTreeTable.h"

#pragma comment(linker, "/alternatename:_ts2_cTSPersistResourceFactoryTreeTable_vftable=??_7cTSPersistResourceFactoryTreeTable@@6B@")

cTSPersistResourceFactoryTreeTable::~cTSPersistResourceFactoryTreeTable() = default;

// 0x4327f0
cTSPersistResourceFactoryTreeTable *cTSPersistResourceFactoryTreeTable::Create()
{
    return new cTSPersistResourceFactoryTreeTable;
}

bool cTSPersistResourceFactoryTreeTable::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kFactoryId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSPersistResourceFactoryTreeTable::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSPersistResourceFactoryTreeTable::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// A resource of the record's key type, asked for `riid` into `out`, then read from the record (slot 5).
bool cTSPersistResourceFactoryTreeTable::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t,
                                                        uint32_t)
{
    const uint32_t type = As<cIGZPersistDBRecord>(record)->GetKey().type;
    cRZAutoRefCount<cIGZUnknown> resource;
    // ORIGINAL-BUG: 0x431e60 when Read fails after QueryInterface has filled *out, false goes out with *out still set and
    // its reference taken: a caller that takes false as "nothing handed out" leaks the resource.
    return CreateInstanceByType(type, kResourceId, resource.AsPPVoid(), 0, 0) && resource->QueryInterface(riid, out) &&
           Read(resource.Get(), As<cIGZUnknown>(record));
}

// 0x431f10: a new, empty table for the TTAB type, asked for `riid`; false for any other type.
bool cTSPersistResourceFactoryTreeTable::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    constexpr uint32_t kInitArgument = 0x10; // the table keeps it at +0x10 (cTSTreeTable::mUnidentified10)
    if (type != cTSTreeTable::kClassId) return false;
    const cRZAutoRefCount<cITSTreeTable> table(new cTSTreeTable(0));
    table->Init(kInitArgument);
    return table->QueryInterface(riid, out);
}

// 0x433a90
bool cTSPersistResourceFactoryTreeTable::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cITSTreeTable> table;
    if (!resource->QueryInterface(cTSTreeTable::kInterfaceId, table.AsPPVoid())) return false;
    return table->ReadFrom(As<cIGZPersistDBRecord>(record));
}

// 0x435650
bool cTSPersistResourceFactoryTreeTable::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cITSTreeTable> table;
    if (!resource->QueryInterface(cTSTreeTable::kInterfaceId, table.AsPPVoid())) return false;
    return table->WriteTo(As<cIGZPersistDBRecord>(record));
}
