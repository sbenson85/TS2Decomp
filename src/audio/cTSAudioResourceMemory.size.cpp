// Sounds kept in memory: see cTSAudioResourceMemory.h.
#include "audio/cTSAudioResourceMemory.h"

#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSPersistSystem.h"

#include <cstring>

namespace {

constexpr uint32_t kPersistSystemIid = 0x9af5e924;

cITSPersistSystem *GetPersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistResourceManagerService, kPersistSystemIid>();
}

} // namespace

// ---- cTSAudioResourceMemoryBuffer ------------------------------------------------------------------------------------

void cTSAudioResourceMemoryBuffer::CheckLayout()
{
    static_assert(offsetof(cTSAudioResourceMemoryBuffer, mData) == 0x08);
    static_assert(offsetof(cTSAudioResourceMemoryBuffer, mSize) == 0x14);
}

// 0x21b203, for a buffer as the constructor 0x23b4a8 leaves it, or one to use again.
bool cTSAudioResourceMemoryBuffer::Load(const cGZPersistResourceKey &key)
{
    const cRZAutoRefCount<cITSPersistSystem> persistSystem(GetPersistSystem());
    if (!persistSystem) return false;
    auto *const resources = static_cast<cIGZPersistResourceManager *>(persistSystem->GetResourceManager());
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!resources->FindSegmentWithKey(key, segment.AsOut())) return false;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!segment->OpenRecord(key, record.AsOut(), true)) return false;
    const bool loaded = Load(record.Get());
    record->Close();
    return loaded;
}

// 0x21b2e2. The bytes stay until the next Load or the destructor 0x23b4ce. A record that can't be read leaves the buffer with its size and no meaningful bytes, and the answer is still true.
bool cTSAudioResourceMemoryBuffer::Load(cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZPersistDBSerialRecord> serialRecord;
    if (!record || !record->QueryInterface(cGZPersistDBSerialRecord::kIdSerial, serialRecord.AsPPVoid())) return false;
    mSize = serialRecord->GetSize();
    mData.resize(mSize);
    serialRecord->GetFieldVoid(mData.data(), serialRecord->GetSize());
    return true;
}

bool cTSAudioResourceMemoryBuffer::Read(void *out, uint32_t offset, uint32_t size)
{
    if (size > mSize - offset) return false;
    std::memcpy(out, &mData.at(offset), size);
    return true;
}

bool cTSAudioResourceMemoryBuffer::Write(const void *data, uint32_t offset, uint32_t size)
{
    if (size > mSize - offset) return false;
    std::memcpy(&mData.at(offset), data, size);
    return true;
}

// ---- cTSAudioResourceMemorySerialRecord ------------------------------------------------------------------------------

void cTSAudioResourceMemorySerialRecord::CheckLayout()
{
    static_assert(offsetof(cTSAudioResourceMemorySerialRecord, mBuffer) == 0x44);
    static_assert(offsetof(cTSAudioResourceMemorySerialRecord, mPosition) == 0x48);
}

// The record holds the buffer until its destructor, 0x22b69c.
cTSAudioResourceMemorySerialRecord::cTSAudioResourceMemorySerialRecord(cTSAudioResourceMemoryBuffer *buffer)
    : cGZPersistDBSerialRecord(nullptr, 1), mBuffer(buffer)
{
}

bool cTSAudioResourceMemorySerialRecord::HasBytes(uint32_t size)
{
    return mBuffer && size <= GetSize() - mPosition;
}

bool cTSAudioResourceMemorySerialRecord::GetFieldVoid(void *out, uint32_t size)
{
    if (!HasBytes(size)) return false;
    mBuffer->Read(out, mPosition, size);
    mPosition += size;
    return true;
}

bool cTSAudioResourceMemorySerialRecord::SetFieldVoid(const void *data, uint32_t size)
{
    if (!HasBytes(size)) return false;
    mBuffer->Write(data, mPosition, size);
    mPosition += size;
    return true;
}

uint32_t cTSAudioResourceMemorySerialRecord::GetSize()
{
    return mBuffer ? mBuffer->GetSize() : 0;
}

// The end isn't a position.
bool cTSAudioResourceMemorySerialRecord::SeekAbsolute(uint32_t position)
{
    if (position >= GetSize()) return false;
    mPosition = position;
    return true;
}

bool cTSAudioResourceMemorySerialRecord::SeekRelative(int32_t offset)
{
    return SeekAbsolute(GetPosition() + offset);
}
