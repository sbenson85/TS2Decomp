#include "ts/cRAMShadowRecord.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cRAMShadowRecord_vftable=??_7cRAMShadowRecord@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMShadowRecord_record_vftable=??_7cRAMShadowRecord@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMShadowRecord_ostream_vftable=??_7cRAMShadowRecord@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMShadowRecord_istream_vftable=??_7cRAMShadowRecord@@6BcRZIStream@@@")

// cTSPersistSystem's RAM copy of a record (see the header).

cRAMShadowRecord::cRAMShadowRecord(const cGZPersistResourceKey *key)
    : cGZPersistDBSerialRecord(key, nullptr, 1), mPosition(0), mError(0)
{
}

// The vector frees itself; the base class's destructor runs after it.
cRAMShadowRecord::~cRAMShadowRecord() noexcept(false) = default;

// Slot 27, 0x1dff20: the raw read every typed getter goes through.
bool cRAMShadowRecord::GetFieldVoid(void *dst, uint32_t n)
{
    if (mData.size() - mPosition < n) {
        mError = 1;
        return false;
    }
    std::memcpy(dst, mData.data() + mPosition, n);
    mPosition += n;
    return true;
}

bool cRAMShadowRecord::SetFieldVoid(const void *, uint32_t)
{
    mError = 1;
    return false;
}

// Slot 52, 0x1e0940.
uint32_t cRAMShadowRecord::GetSize()
{
    return static_cast<uint32_t>(mData.size());
}

bool cRAMShadowRecord::SetSize(uint32_t)
{
    mError = 1;
    return false;
}

uint32_t cRAMShadowRecord::GetPosition() { return mPosition; }

// Slot 55, 0x1e4a90.
bool cRAMShadowRecord::SeekAbsolute(uint32_t pos)
{
    mPosition = pos;
    const uint32_t size = static_cast<uint32_t>(mData.size());
    if (pos > size) mPosition = size;
    return true;
}

// Slot 56, 0x1e4ac0.
bool cRAMShadowRecord::SeekRelative(int32_t delta)
{
    if (delta < 0 && mPosition < 0u - static_cast<uint32_t>(delta)) {
        mPosition = 0;
    } else if (mData.size() - mPosition < static_cast<uint32_t>(delta)) {
        // ORIGINAL-BUG: a negative delta that stays in range compares as a huge unsigned value and lands here, so a
        // backward seek can only reach 0 or the end.
        mPosition = static_cast<uint32_t>(mData.size());
    } else {
        mPosition += delta;
    }
    return true;
}

uint32_t cRAMShadowRecord::GetError() { return mError; }

bool cRAMShadowRecord::Close()
{
    SetChild(nullptr);
    return cGZPersistDBRecord::Close();
}

bool cRAMShadowRecord::Abort()
{
    SetChild(nullptr);
    return cGZPersistDBRecord::Abort();
}

// ---- Hook-row adapters ----------------------------------------------------------------------------------------------------

using A = cRAMShadowRecordAdapters;
using R = cRAMShadowRecord;

// 0x1da120 (+4 slot 19 and the stream faces' slot 21 reach it through thunks): the sized operator delete when bit 0 of
// the flags is set.
R *__fastcall A::DeletingDestructor(R *self, void *, uint32_t flags)
{
    self->R::~R();
    if (flags & 1) ::operator delete(self, sizeof(R));
    return self;
}

bool __fastcall A::GetFieldVoid(R *self, void *, void *dst, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->R::GetFieldVoid(dst, n);
}

uint32_t __fastcall A::GetSize(R *self, void *)
{
    [[msvc::forceinline_calls]] return self->R::GetSize();
}

bool __fastcall A::SeekAbsolute(R *self, void *, uint32_t pos)
{
    [[msvc::forceinline_calls]] return self->R::SeekAbsolute(pos);
}

bool __fastcall A::SeekRelative(R *self, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] return self->R::SeekRelative(delta);
}
