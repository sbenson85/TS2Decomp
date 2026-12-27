// cTSDataTables (src/ts/cTSDataTables.h): a neighbour's data tables. /O2.
#include "ts/cTSDataTables.h"

#include "game/vtable.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <new>

static_assert(sizeof(cITSDataTables::Entries) == 8, "the entries' load factor and node list");

namespace {

// A table's entries as the learned-behaviour code walks them (the layout of DataTableMap).
// ACCEPTED NARROWING: this views the std::unordered_map as the original code's own hash-node layout (MSVC 14.40 x86: load
// factor and node list at +0/+4 after the allocator); the Slots test (entries walk) pins that layout.
const cITSDataTables::Entries *EntriesView(const DataTableMap &entries)
{
    return reinterpret_cast<const cITSDataTables::Entries *>(&entries);
}

} // namespace

// ---- construction and destruction ----

// 0xb61ff0 (inline in the factory): the vtables, a zero count, no tables, a zero key, dirty. The compiler installs our three
// vtables (the +4 / +8 interfaces' own first, as the original's dead stores).
cTSDataTables::cTSDataTables() : mTables(), mKey{}, mDirty(1) {}

// The scalar deleting destructor (+8 slot 3, 0xb62720) is the compiler's: this destructor (0xb62370: the vtables stored
// back, the table map destroyed with every table's name and entries, then the cRZUnknown), then operator delete(this, 0x44)
// when bit 0 of the flags is set; returns this.
cTSDataTables::~cTSDataTables() = default;

// 0xb62a80
cTSDataTables *cTSDataTables::Create()
{
    return new (std::nothrow) cTSDataTables;
}

// ---- cIGZUnknown ----

// 0xb63200: this for the three persist-resource interfaces and the data-table interface, the +4 face for the serializable id;
// any other id (1 included) is cRZUnknown's. A reference is added through slot 1 on success; a null out gives false.
bool cTSDataTables::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    switch (riid) {
    case kPersistResourceId:
    case kInterfaceId:
    case kTSPersistResourceId:
        *out = static_cast<cITSDataTables *>(this);
        break;
    case kSerializableId:
        *out = static_cast<cIGZSerializable *>(this);
        break;
    default:
        return cRZUnknown::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

// slot 1 (folded 0x148fb0)
uint32_t cTSDataTables::AddRef()
{
    return cRZUnknown::AddRef();
}

// slot 2 (folded 0x1b94e9): at a count of 1 or below, delete this (+8 slot 3 with 1)
uint32_t cTSDataTables::Release()
{
    return cRZUnknown::Release();
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSDataTables::GetKey()
{
    return mKey;
}

bool cTSDataTables::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSDataTables::GetType()
{
    return mKey.type;
}

uint32_t cTSDataTables::GetGroup()
{
    return mKey.group;
}

uint32_t cTSDataTables::GetInstance()
{
    return mKey.instance;
}

bool cTSDataTables::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSDataTables::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSDataTables::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSDataTables::GetRefCount()
{
    return mRefCount;
}

// ---- cITSPersistResource ----

// 0xb62c30: ignores the object; gives the string object it is passed (its slot 4, FromChar) the class's name.
void cTSDataTables::UnidentifiedSlot12(cIGZString *out)
{
    out->FromChar("cTSDataTables");
}

void cTSDataTables::UnidentifiedSlot13(uint32_t) {}

uint8_t cTSDataTables::IsDirty()
{
    return mDirty;
}

void cTSDataTables::SetDirty(uint32_t dirty)
{
    mDirty = static_cast<uint8_t>(dirty);
}

// ---- cITSDataTables ----

// 0xb62830
void cTSDataTables::Clear()
{
    mDirty = 1;
    mTables.clear();
}

// 0xb631f0
uint8_t cTSDataTables::IsEmpty()
{
    return mTables.empty();
}

// 0xb62960: a table of this number must not be there yet.
bool cTSDataTables::AddTable(int32_t table, cIGZString *name)
{
    if (mTables.find(table) != mTables.end()) return false;
    mTables[table].mName = *name;
    mDirty = 1;
    return true;
}

// 0xb63700
bool cTSDataTables::RemoveTable(int32_t table)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    mTables.erase(found);
    mDirty = 1;
    return true;
}

// 0xb627a0
bool cTSDataTables::ClearTable(int32_t table)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    found->second.mEntries.clear();
    mDirty = 1;
    return true;
}

// 0xb63120
bool cTSDataTables::HasTable(int32_t table)
{
    return mTables.find(table) != mTables.end();
}

// 0xb62fb0: every number is appended, the vector grown once up front when it is too small for them.
void cTSDataTables::GetTableIds(TableIds *out)
{
    if (out->capacity() < mTables.size()) out->reserve(mTables.size());
    for (const auto &entry : mTables) out->push_back(entry.first);
}

// 0xb62eb0
const cITSDataTables::Entries *cTSDataTables::GetEntries(int32_t table)
{
    const auto found = mTables.find(table);
    return found == mTables.end() ? nullptr : EntriesView(found->second.mEntries);
}

// 0xb62f00: a copy of the entries (the table is not changed).
bool cTSDataTables::GetTable(int32_t table, DataTableMap *out)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    if (out != &found->second.mEntries) *out = found->second.mEntries;
    return true;
}

// 0xb639e0: the entries replaced by a copy.
bool cTSDataTables::SetTable(int32_t table, const DataTableMap *entries)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    if (entries != &found->second.mEntries) found->second.mEntries = *entries;
    mDirty = 1;
    return true;
}

// 0xb63090
bool cTSDataTables::GetValue(int32_t table, const DataTableValue &key, DataTableValue *out)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    const auto entry = found->second.mEntries.find(key);
    if (entry == found->second.mEntries.end()) return false;
    *out = entry->second;
    return true;
}

// 0xb63af0: the entry is made (a default value when it is new) and replaced when it differs; only a change makes the
// resource dirty.
bool cTSDataTables::SetValue(int32_t table, const DataTableValue &key, const DataTableValue &value)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    DataTableValue &stored = found->second.mEntries[key];
    if (!stored.Equals(value)) {
        stored = value;
        mDirty = 1;
    }
    return true;
}

// 0xb637b0: the table is dirty whether or not the entry was there.
bool cTSDataTables::RemoveEntry(int32_t table, const DataTableValue &key)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    found->second.mEntries.erase(key);
    mDirty = 1;
    return true;
}

// 0xb63170
bool cTSDataTables::HasEntry(int32_t table, const DataTableValue &key)
{
    const auto found = mTables.find(table);
    return found != mTables.end() && found->second.mEntries.find(key) != found->second.mEntries.end();
}

// 0xb63030
bool cTSDataTables::GetName(int32_t table, cIGZString *out)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    *out = found->second.mName;
    return true;
}

// 0xb63a90
bool cTSDataTables::SetName(int32_t table, cIGZString *name)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return false;
    found->second.mName = *name;
    mDirty = 1;
    return true;
}

// 0xb62b90 / 0xb62c50 / 0xb62af0: the entry named by the text (made, as a default value, when it is not there); the table
// missing gives 0.
float cTSDataTables::GetFloatValue(int32_t table, const char *key)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return 0.0f;
    return found->second.mEntries[DataTableValue(key)].AsFloat();
}

int32_t cTSDataTables::GetIntValue(int32_t table, const char *key)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return 0;
    return found->second.mEntries[DataTableValue(key)].AsInt();
}

int32_t cTSDataTables::GetIntValue2(int32_t table, const char *key)
{
    return cTSDataTables::GetIntValue(table, key);
}

uint8_t cTSDataTables::GetFlagValue(int32_t table, const char *key)
{
    const auto found = mTables.find(table);
    if (found == mTables.end()) return 0;
    return found->second.mEntries[DataTableValue(key)].AsFlagByte();
}

// folded 0x1c04e0: the serializable face of the object (null for a null object)
cIGZSerializable *cTSDataTables::GetSerializable()
{
    return this;
}

// ---- cIGZSerializable ----

// 0xb63ba0: the version, the number of tables and each table: its number, name and entries. True when the stream reports no
// error.
bool cTSDataTables::Write(ifaces::cIGZOStream *out)
{
    out->SetSint32(kStreamVersion);
    out->SetSint32(static_cast<int32_t>(mTables.size()));
    for (auto &entry : mTables) {
        out->SetSint32(entry.first);
        out->SetGZStr(&entry.second.mName);
        WriteDataTableMap(entry.second.mEntries, out);
    }
    return static_cast<uint8_t>(out->GetError()) == 0;
}

// 0xb63280: the tables are replaced by the stored ones (the version is not looked at); the resource is clean again. True when
// the stream reports no error.
bool cTSDataTables::Read(ifaces::cIGZIStream *in)
{
    int32_t version = 0;
    in->GetSint32(&version);
    mTables.clear();
    int32_t count = 0;
    in->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        int32_t number = 0;
        in->GetSint32(&number);
        Table &table = mTables[number];
        in->GetGZStr(&table.mName);
        ReadDataTableMap(table.mEntries, in);
    }
    mDirty = 0;
    return static_cast<uint8_t>(in->GetError()) == 0;
}

// 0xb62ae0
uint32_t cTSDataTables::GetGZCLSID()
{
    return kClassId;
}

// ---- the RVA hooks' adapters ----
// Qualified calls (no virtual dispatch: an object built with the game's vtables would reach these very hooks again), bodies
// forced inline so each adapter is the function itself.

using Adapters = cTSDataTablesAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::GetGZCLSID(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGZCLSID();
}
