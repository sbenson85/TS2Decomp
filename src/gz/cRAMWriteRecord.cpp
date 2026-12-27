#include "gz/cRAMWriteRecord.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cRAMWriteRecord_vftable=??_7cRAMWriteRecord@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMWriteRecord_record_vftable=??_7cRAMWriteRecord@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMWriteRecord_ostream_vftable=??_7cRAMWriteRecord@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMWriteRecord_istream_vftable=??_7cRAMWriteRecord@@6BcRZIStream@@@")

cRAMWriteRecord::cRAMWriteRecord(const cGZPersistResourceKey *key)
    : cGZPersistDBSerialRecord(key, nullptr, 1), mPosition(0), mError(0)
{
}

cRAMWriteRecord::~cRAMWriteRecord() noexcept(false) = default;

// 0xb70b80
bool cRAMWriteRecord::GetFieldVoid(void *dst, uint32_t n)
{
    if (mData.size() < mPosition + n) {
        mError = 1;
        return false;
    }
    std::memcpy(dst, mData.data() + mPosition, n);
    mPosition += n;
    return true;
}

// 0xb70c40: over the bytes there when the write ends before the last of them; otherwise the bytes from the position on are
// dropped and the new ones appended.
bool cRAMWriteRecord::SetFieldVoid(const void *src, uint32_t n)
{
    const char *const bytes = static_cast<const char *>(src);
    if (mPosition + n < mData.size()) {
        std::memcpy(mData.data() + mPosition, bytes, n);
    } else {
        mData.resize(mPosition);
        mData.insert(mData.end(), bytes, bytes + n);
    }
    mPosition += n;
    return true;
}

// 0xb70be0
uint32_t cRAMWriteRecord::GetSize()
{
    return static_cast<uint32_t>(mData.size());
}

// 0xb70d50: new bytes are 0; the position stays, even past the new end.
bool cRAMWriteRecord::SetSize(uint32_t size)
{
    mData.resize(size);
    return true;
}

uint32_t cRAMWriteRecord::GetPosition()
{
    return mPosition;
}

uint32_t cRAMWriteRecord::GetError()
{
    return mError;
}

// ---- Hook-row adapters ----------------------------------------------------------------------------------------------------

using A = cRAMWriteRecordAdapters;
using R = cRAMWriteRecord;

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

bool __fastcall A::SetFieldVoid(R *self, void *, const void *src, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->R::SetFieldVoid(src, n);
}

uint32_t __fastcall A::GetSize(R *self, void *)
{
    [[msvc::forceinline_calls]] return self->R::GetSize();
}

bool __fastcall A::SetSize(R *self, void *, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->R::SetSize(size);
}
