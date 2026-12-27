// DataTableValue and DataTableMap (src/ts/DataTableValue.h): the cells of cTSDataTables. /O2.
#include "ts/DataTableValue.h"

#include "game/owned.h"
#include "rz/RZFastFixedAllocators.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "ts/cITSStringPool.h"
#include "ts/cTSCommonSystem.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <cmath>
#include <cstring>
#include <new>

TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cGenericDataTableContainer>, 10fc590);

namespace {

// The common system's string pool (the original keeps the pointer in a function-local static, 0x10fc59c; the common system answers the same pool every time): equal text is
// one pooled pointer, counted up by Intern and down by ReleaseString.
cITSStringPool *StringPool()
{
    return static_cast<cITSStringPool *>(GetCachedCommonSystem()->GetStringPool());
}

} // namespace

// ---- the nested table's pool ----

namespace {

rz::cRZFastAllocator<rz::pooled::cGenericDataTableContainer> &ContainerPool()
{
    return ts2_rva_10fc590;
}

} // namespace

void *cGenericDataTableContainer::operator new(size_t)
{
    return ContainerPool().Alloc(); // 0xb623a0
}

void cGenericDataTableContainer::operator delete(void *block, size_t)
{
    if (block) ContainerPool().Free(block); // 0xb623d0
}

// ---- hash and equality ----

size_t DataTableHash::operator()(const DataTableValue &value) const
{
    return value.Hash();
}

bool DataTableEqual::operator()(const DataTableValue &a, const DataTableValue &b) const
{
    return a.Equals(b);
}

// 0xb62690
size_t DataTableValue::Hash() const
{
    if (mKind == kTable) {
        // The original takes the table through its by-value getter (a copy, strings and all) just to count it.
        DataTableMap copy;
        if (mPayload.table) copy = *mPayload.table;
        return copy.size() * 5 + 5;
    }
    return mPayload.u;
}

// 0xb624e0 (and 0xb61a60 for two tables: the same size, and every entry of one in the other, key and value equal)
bool DataTableValue::Equals(const DataTableValue &other) const
{
    if (mKind != other.mKind) return false;
    if (mKind == kString) {
        if (mPayload.text && other.mPayload.text) return std::strcmp(mPayload.text, other.mPayload.text) == 0;
    } else if (mKind == kTable) {
        const DataTableMap *a = mPayload.table;
        const DataTableMap *b = other.mPayload.table;
        if (a->size() != b->size()) return false;
        for (const auto &entry : *a) {
            const auto found = b->find(entry.first);
            if (found == b->end() || !entry.second.Equals(found->second)) return false;
        }
        return true;
    }
    return mPayload.u == other.mPayload.u;
}

// ---- construction and assignment ----

// 0xb62740: the pool's copy of a string is given back, a nested table emptied and freed to its pool.
void DataTableValue::Clear()
{
    if (mKind == kString) {
        if (mPayload.text) StringPool()->ReleaseString(mPayload.text);
    } else if (mKind == kTable) {
        delete mPayload.table; // clears the entries, then the pool takes the block back (0xb64160, 0xb623d0)
    }
    mKind = kUint;
    mPayload.u = 0;
}

void DataTableValue::SetFloat(float value)
{
    Clear();
    mKind = kFloat;
    mPayload.f = value;
}

void DataTableValue::SetInt(int32_t value)
{
    Clear();
    mKind = kInt;
    mPayload.i = value;
}

void DataTableValue::SetUint(uint32_t value)
{
    Clear();
    mKind = kUint;
    mPayload.u = value;
}

void DataTableValue::SetBool(bool value)
{
    Clear();
    mKind = kBool;
    mPayload.u = value ? 1 : 0;
}

void DataTableValue::SetString(const char *text)
{
    Clear();
    mKind = kString;
    mPayload.text = StringPool()->Intern(text);
}

// The new table is a copy of the given one (an empty table for a null one).
void DataTableValue::SetTable(const DataTableMap *table)
{
    Clear();
    mKind = kTable;
    mPayload.table = new cGenericDataTableContainer;
    if (table) static_cast<DataTableMap &>(*mPayload.table) = *table;
}

// The setter of the other's kind.
void DataTableValue::Assign(const DataTableValue &other)
{
    switch (other.mKind) {
    case kFloat: SetFloat(other.mPayload.f); break;
    case kInt: SetInt(other.mPayload.i); break;
    case kUint: SetUint(other.mPayload.u); break;
    case kBool: SetBool(other.AsFlagByte() != 0); break;
    case kString: SetString(other.mPayload.text); break;
    case kTable: SetTable(other.mPayload.table); break;
    default: break;
    }
}

// ---- conversions ----

// 0xb62840
float DataTableValue::AsFloat() const
{
    switch (mKind) {
    case kFloat: return mPayload.f;
    case kInt: return static_cast<float>(mPayload.i);
    case kUint: return static_cast<float>(mPayload.u);
    default: return 0.0f;
    }
}

// 0xb62890
int32_t DataTableValue::AsInt() const
{
    switch (mKind) {
    case kFloat:
    {
        // Rounds with the add-a-magic-number trick: the sum's low mantissa bits hold the rounded integer
        // (exact only for |value| < 2^22; larger values come out as whatever those bits hold).
        const float sum = mPayload.f + 12582912.0f;
        int32_t bits;
        std::memcpy(&bits, &sum, sizeof bits);
        return bits - 0x4b400000;
    }
    case kInt:
    case kUint: return mPayload.i;
    default: return 0;
    }
}

// ---- the stream form ----

namespace {

// A string through the stream's string slot (a cRZString holds the text).
bool WriteString(ifaces::cIGZOStream *out, const char *text)
{
    cRZString string(text);
    return out->SetGZStr(&string) != 0;
}

} // namespace

// 0xb63c10: the tag byte and then the payload by tag; an unknown tag fails.
bool DataTableValue::Write(ifaces::cIGZOStream *out) const
{
    out->SetUint8(mKind);
    switch (mKind) {
    case kFloat: out->SetFloat32(mPayload.f); break;
    case kInt: out->SetSint32(mPayload.i); break;
    case kUint: out->SetUint32(mPayload.u); break;
    case kBool: out->SetUint32(AsFlagByte() != 0); break;
    case kString: WriteString(out, mPayload.text); break;
    case kTable: {
        // The entries go out in the order of a copy of the table (a copy is rehashed to its own bucket count).
        DataTableMap copy;
        if (mPayload.table) copy = *mPayload.table;
        WriteDataTableMap(copy, out);
        break;
    }
    default: return false;
    }
    return static_cast<uint8_t>(out->GetError()) == 0;
}

// 0xb63340: the tag byte and then the payload by tag; an unknown tag fails.
bool DataTableValue::Read(ifaces::cIGZIStream *in)
{
    uint8_t kind = 0;
    in->GetUint8(&kind);
    switch (kind) {
    case kFloat: {
        float value = 0;
        in->GetFloat32(&value);
        SetFloat(value);
        break;
    }
    case kInt: {
        int32_t value = 0;
        in->GetSint32(&value);
        SetInt(value);
        break;
    }
    case kUint: {
        uint32_t value = 0;
        in->GetUint32(&value);
        SetUint(value);
        break;
    }
    case kBool: {
        uint32_t value = 0;
        in->GetUint32(&value);
        SetBool(value != 0);
        break;
    }
    case kString: {
        cRZString text;
        in->GetGZStr(&text);
        SetString(text.ToChar());
        break;
    }
    case kTable: {
        DataTableMap table;
        ReadDataTableMap(table, in);
        SetTable(&table);
        // ORIGINAL-BUG: a table is stored, but 0xb63340 answers false for it. The caller (the entry loop) ignores the answer.
        return false;
    }
    default: return false;
    }
    return static_cast<uint8_t>(in->GetError()) == 0;
}

// 0xb63eb0
bool WriteDataTableMap(const DataTableMap &table, ifaces::cIGZOStream *out)
{
    out->SetSint32(static_cast<int32_t>(table.size()));
    for (const auto &entry : table) {
        entry.first.Write(out);
        entry.second.Write(out);
    }
    return static_cast<uint8_t>(out->GetError()) == 0;
}

// 0xb63540: an entry whose key is already there is read over the old value.
bool ReadDataTableMap(DataTableMap &table, ifaces::cIGZIStream *in)
{
    int32_t count = 0;
    in->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        DataTableValue key;
        key.Read(in);
        table[key].Read(in);
    }
    return static_cast<uint8_t>(in->GetError()) == 0;
}

// ---- the RVA hooks' adapters ----
// Bodies forced inline so each adapter is the function itself; a constructor builds into the caller's storage.

using Adapters = DataTableValueAdapters;

auto __fastcall Adapters::Construct(Self *self, void *) -> Self *
{
    return new (self) DataTableValue;
}

auto __fastcall Adapters::ConstructInt(Self *self, void *, int32_t value) -> Self *
{
    return new (self) DataTableValue(value);
}

auto __fastcall Adapters::ConstructString(Self *self, void *, const char *text) -> Self *
{
    return new (self) DataTableValue(text);
}

auto __fastcall Adapters::ConstructCopy(Self *self, void *, const Self *other) -> Self *
{
    return new (self) DataTableValue(*other);
}

// ORIGINAL-BUG: see DataTableValue::operator= (self-assignment of a table cell is a use after free in the original).
auto __fastcall Adapters::Assign(Self *self, void *, const Self *other) -> Self *
{
    *self = *other;
    return self;
}

void __fastcall Adapters::Destruct(Self *self, void *)
{
    self->~DataTableValue();
}

float __fastcall Adapters::AsFloat(const Self *self, void *)
{
    return self->AsFloat();
}

int32_t __fastcall Adapters::AsInt(const Self *self, void *)
{
    return self->AsInt();
}

void __fastcall Adapters::SetFloat(Self *self, void *, float value)
{
    self->SetFloat(value);
}

void __fastcall Adapters::SetInt(Self *self, void *, int32_t value)
{
    self->SetInt(value);
}

void __fastcall Adapters::SetUint(Self *self, void *, uint32_t value)
{
    self->SetUint(value);
}

void __fastcall Adapters::SetBool(Self *self, void *, uint32_t value)
{
    self->SetBool((value & 0xff) != 0);
}

void __fastcall Adapters::SetString(Self *self, void *, const char *text)
{
    self->SetString(text);
}

void __fastcall Adapters::SetTable(Self *self, void *, const DataTableMap *table)
{
    self->SetTable(table);
}

bool __fastcall Adapters::Equals(const Self *self, void *, const Self *other)
{
    return self->Equals(*other);
}

size_t __fastcall Adapters::Hash(const void *, void *, const Self *value)
{
    return value->Hash();
}

bool __fastcall Adapters::Write(const void *, void *, ifaces::cIGZOStream *out, const Self *value)
{
    return value->Write(out);
}

bool __fastcall Adapters::Read(const void *, void *, ifaces::cIGZIStream *in, Self *value)
{
    return value->Read(in);
}

bool __fastcall Adapters::WriteEntries(const void *, void *, ifaces::cIGZOStream *out, const DataTableMap *table)
{
    return WriteDataTableMap(*table, out);
}

bool __fastcall Adapters::ReadEntries(const void *, void *, ifaces::cIGZIStream *in, DataTableMap *table)
{
    return ReadDataTableMap(*table, in);
}
