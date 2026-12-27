#include "ts/cPreloadedRecord.h"

#include "gz/cGZPersistResourceManager.h"
#include "rz/RZMemory.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cPreloadedRecord_vftable=??_7cPreloadedRecord@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cPreloadedRecord_record_vftable=??_7cPreloadedRecord@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cPreloadedRecord_ostream_vftable=??_7cPreloadedRecord@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cPreloadedRecord_istream_vftable=??_7cPreloadedRecord@@6BcRZIStream@@@")

// The speculative loader's record (see the header). The original's translation unit has C++ EH; nothing here can throw.

cPreloadedRecord::cPreloadedRecord(const cGZPersistResourceKey &key)
    : cGZPersistDBSerialRecord(&key, nullptr, 1), mPosition(0), mData(nullptr), mSize(0), mError(0), mCompressed(0)
{
}

// The destructor body: the data block; the base class's destructor runs after it, and as the unwind action (the
// original's one-state EH frame) if the body throws.
cPreloadedRecord::~cPreloadedRecord() noexcept(false)
{
    if (mData) RZMemory::Free(mData);
}

// Slot 0, 0x1f82b0.
bool cPreloadedRecord::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kInterfaceId) {
        AddRef(); // AddRef first
        *out = this;
        return true;
    }
    return cGZPersistDBSerialRecord::QueryInterface(riid, out);
}

// Slot 27, 0x1f7d50: the raw read every typed getter goes through.
bool cPreloadedRecord::GetFieldVoid(void *dst, uint32_t n)
{
    if (mSize - mPosition < n) {
        mError = 1;
        return false;
    }
    std::memcpy(dst, mData + mPosition, n);
    mPosition += n;
    return true;
}

bool cPreloadedRecord::SetFieldVoid(const void *, uint32_t)
{
    mError = 1;
    return false;
}

uint32_t cPreloadedRecord::GetSize() { return mSize; }

bool cPreloadedRecord::SetSize(uint32_t)
{
    mError = 1;
    return false;
}

uint32_t cPreloadedRecord::GetPosition() { return mPosition; }

// Slot 55, 0x1f8c00.
bool cPreloadedRecord::SeekAbsolute(uint32_t pos)
{
    mPosition = pos;
    if (pos > mSize) mPosition = mSize;
    return true;
}

// Slot 56, 0x1f8c20.
bool cPreloadedRecord::SeekRelative(int32_t delta)
{
    const uint32_t magnitude = 0u - static_cast<uint32_t>(delta);
    if (delta < 0 && mPosition < magnitude) {
        mPosition = 0;
    } else if (mSize - mPosition < static_cast<uint32_t>(delta)) {
        // ORIGINAL-BUG: a negative delta that stays in range compares as a huge unsigned value and lands here, so a
        // backward seek can only reach 0 or the end (mSize).
        mPosition = mSize;
    } else {
        mPosition += delta;
    }
    return true;
}

uint32_t cPreloadedRecord::GetError() { return mError; }

bool cPreloadedRecord::Close()
{
    SetChild(nullptr);
    return cGZPersistDBRecord::Close();
}

bool cPreloadedRecord::Abort()
{
    SetChild(nullptr);
    return cGZPersistDBRecord::Abort();
}

// ---- Hook-row adapters ----------------------------------------------------------------------------------------------------

using A = cPreloadedRecordAdapters;
using P = cPreloadedRecord;

// 0x1f74b0: the sized operator delete when bit 0 of the flags is set.
P *__fastcall A::DeletingDestructor(P *self, void *, uint32_t flags)
{
    self->P::~P();
    if (flags & 1) ::operator delete(self, sizeof(P));
    return self;
}

bool __fastcall A::QueryInterface(P *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->P::QueryInterface(riid, out);
}

bool __fastcall A::GetFieldVoid(P *self, void *, void *dst, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->P::GetFieldVoid(dst, n);
}

bool __fastcall A::SeekAbsolute(P *self, void *, uint32_t pos)
{
    [[msvc::forceinline_calls]] return self->P::SeekAbsolute(pos);
}

bool __fastcall A::SeekRelative(P *self, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] return self->P::SeekRelative(delta);
}
