#include "ts/ChangeRecordSet.h"

#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/cRZVariant.h"

#include <new>

static_assert(sizeof(ChangeRecordSet::Map) == 0x20, "unordered_map layout");
static_assert(sizeof(std::pair<const cGZPersistResourceKey, ChangeRecordEntry>) + 8 == 0x20, "node 0x20");
static_assert(offsetof(ChangeRecordSet, mChanged) == 0x20 && sizeof(ChangeRecordSet) == 0x24, "change record set");

ChangeRecordObject::~ChangeRecordObject()
{
    if (object) object->Release();
}

ChangeRecordSet::ChangeRecordSet() : mChanged(0) {}

void ChangeRecordSet::Erase(const cGZPersistResourceKey *key)
{
    if (mRecords.find(*key) == mRecords.end()) return;
    mRecords.erase(*key);
    mChanged = 1;
}

uint8_t ChangeRecordSet::Take(const cGZPersistResourceKey *key, uint32_t changeId, cRZVariant **out)
{
    const auto it = mRecords.find(*key);
    if (it == mRecords.end()) return 0;
    if (it->second.changeId == changeId) {
        *out = it->second.record.object;
        it->second.record.object->AddRef();
        return 1;
    }
    mRecords.erase(it);
    return 0;
}

void ChangeRecordSet::Put(const cGZPersistResourceKey *key, uint32_t changeId, const cIGZVariant *variant)
{
    ChangeRecordEntry &entry = mRecords[*key];
    // A new cRZVariant (0x14 bytes) copied from `variant` (the cIGZVariant constructor, 0x9c7a40).
    cRZVariant *copy = ::new (::operator new(sizeof(cRZVariant))) cRZVariant(*variant);
    cRZVariant *old = entry.record.object;
    copy->AddRef();
    entry.record.object = copy;
    if (old) old->Release();
    entry.changeId = changeId;
    mChanged = 1;
}

uint8_t ChangeRecordSet::Read(cIGZPersistDBSerialRecord *stream)
{
    mRecords.clear();
    uint32_t version = 0;
    if (!stream->GetFieldUint32(&version) || version != 1) return 0;
    uint32_t count = 0;
    if (!stream->GetFieldUint32(&count)) return 0;
    while (count) {
        --count;
        cGZPersistResourceKey key{};
        if (!stream->GetFieldResKey(&key)) return 0;
        ChangeRecordEntry &entry = mRecords[key];
        if (!stream->GetFieldUint32(&entry.changeId)) return 0;
        if (cRZVariant *old = entry.record.object) {
            entry.record.object = nullptr;
            old->Release();
        }
        if (!stream->GetFieldVariant(&entry.record.object)) return 0;
    }
    return 1;
}

uint8_t ChangeRecordSet::Write(cIGZPersistDBSerialRecord *stream)
{
    if (!stream->SetFieldUint32(1) || !stream->SetFieldUint32(static_cast<uint32_t>(mRecords.size()))) return 0;
    for (const auto &entry : mRecords) {
        if (!stream->SetFieldResKey(&entry.first) ||
            !stream->SetFieldUint32(entry.second.changeId) || !stream->SetFieldVariant(entry.second.record.object))
            return 0;
    }
    mChanged = 0;
    return 1;
}

ChangeRecordSet *__fastcall ChangeRecordSetAdapters::Construct(ChangeRecordSet *self, void *)
{
    return new (self) ChangeRecordSet();
}
