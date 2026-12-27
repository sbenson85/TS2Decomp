#include "rz/cRZSerializableStream.h"

#include <cstring>
#include <new>

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

// Members of src/rz/cRZSerializableStream.h.

#pragma comment(linker, "/alternatename:_ts2_cRZSerializableStream_vftable=??_7cRZSerializableStream@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZSerializableStream_istream_vftable=??_7cRZSerializableStream@@6BcRZIStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZSerializableStream_serializable_vftable=??_7cRZSerializableStream@@6BcIGZSerializableStream@@@")
#pragma comment(linker, "/alternatename:_cRZSerializableStream_Constructor=??0cRZSerializableStream@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cRZSerializableStream_Destructor=??1cRZSerializableStream@@UAE@XZ")

cRZSerializableStream::cRZSerializableStream(uint32_t order) : cRZOStream(order), cRZIStream(order)
{
    SetByteOrder(order);
}

cRZSerializableStream::~cRZSerializableStream() noexcept(false)
{
    Reset();
}

bool cRZSerializableStream::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kIdSerializableStream || riid == kIdSerializable) {
        *out = static_cast<cIGZSerializableStream *>(this);
        AddRef();
        return true;
    }
    if (cRZOStream::QueryInterface(riid, out)) return true;
    return cRZIStream::QueryInterface(riid, out);
}

uint32_t cRZSerializableStream::AddRef()
{
    return cRZOStream::AddRef();
}

uint32_t cRZSerializableStream::Release()
{
    return cRZOStream::Release();
}

uint32_t cRZSerializableStream::Flush()
{
    return 0;
}

uint32_t cRZSerializableStream::SetVoid(const void *src, uint32_t n)
{
    if (src && n) {
        // ORIGINAL-BUG: the result of Grow is ignored, so a failed allocation would copy through the old (too small or
        // null) buffer. Unreachable while operator new[] throws instead of returning null.
        Grow(n);
        std::memcpy(mData + mSize, src, n);
        mSize += n;
    }
    // Only the low byte counts: GetError is virtual and the original tests al alone.
    return static_cast<uint8_t>(GetError()) == 0;
}

uint32_t cRZSerializableStream::GetError()
{
    return mError;
}

bool cRZSerializableStream::SetByteOrder(uint32_t order)
{
    if (!mData) {
        mNativeOrder = static_cast<uint8_t>(order);
        mSkipByteSwap = static_cast<uint8_t>(order);
    }
    return true;
}

bool cRZSerializableStream::Reset()
{
    if (mData) {
        delete[] mData;
        mData = nullptr;
    }
    mSize = 0;
    mCapacity = 0;
    mPosition = 0;
    return true;
}

uint32_t cRZSerializableStream::Skip(uint32_t n)
{
    if (Remaining() >= n) {
        mPosition += n;
        SetError(0);
    } else {
        SetError(1);
    }
    return static_cast<uint8_t>(GetError()) == 0;
}

uint32_t cRZSerializableStream::GetVoid(void *dst, uint32_t n)
{
    if (Remaining() >= n) {
        std::memcpy(dst, mData + mPosition, n);
        mPosition += n;
        SetError(0);
    } else {
        SetError(1);
    }
    return static_cast<uint8_t>(GetError()) == 0;
}

bool cRZSerializableStream::Write(ifaces::cIGZOStream *out)
{
    if (mSize && mData) {
        out->SetUint32(mSize);
        if (mSize && mData) out->SetVoid(mData, mSize);
    } else {
        out->SetUint32(0);
    }
    return true;
}

bool cRZSerializableStream::Read(ifaces::cIGZIStream *in)
{
    uint32_t size = 0;
    in->GetUint32(&size);
    if (Reserve(size)) {
        // ORIGINAL-BUG: a short read is not noticed: the size is stored and the answer is true, the unread bytes
        // being whatever the buffer held (zeros when it was just replaced). The position is left as it was.
        in->GetVoid(mData, size);
        mSize = size;
    } else {
        SetError(1);
    }
    return true;
}

uint32_t cRZSerializableStream::GetGZCLSID()
{
    return 0;
}

cIGZOStream *cRZSerializableStream::GetOStream()
{
    return this;
}

cIGZIStream *cRZSerializableStream::GetIStream()
{
    return this;
}

uint8_t *cRZSerializableStream::GetData()
{
    return mData;
}

uint32_t cRZSerializableStream::GetDataSize()
{
    return mSize;
}

uint32_t cRZSerializableStream::GetCapacity()
{
    return mCapacity;
}

void cRZSerializableStream::SetError(uint8_t error)
{
    mError = error;
}

uint32_t cRZSerializableStream::Remaining() const
{
    // The original subtracts unsigned: a position left past a smaller size (Read keeps the position) wraps to a huge
    // count that lets Skip and GetVoid run off the buffer. Ours counts nothing left.
    return mPosition < mSize ? mSize - mPosition : 0;
}

bool cRZSerializableStream::Reserve(uint32_t n)
{
    if (mCapacity < n) {
        if (!ReplaceBuffer(n)) return false;
        mCapacity = n;
    }
    return true;
}

bool cRZSerializableStream::Grow(uint32_t n)
{
    if (mCapacity - mSize <= n) {
        if (!ReplaceBuffer(n + 0x80 + mCapacity)) return false;
        mCapacity += n + 0x80;
    }
    return true;
}

bool cRZSerializableStream::ReplaceBuffer(uint32_t bytes)
{
    uint8_t *old = mData;
    uint8_t *fresh = new uint8_t[bytes]; // throws rather than return null: the false answer is never given
    mData = fresh;
    std::memset(fresh, 0, bytes);
    if (old) {
        std::memcpy(mData, old, mSize);
        delete[] old;
    }
    return true;
}

// ---- the hook rows' entry points ----

cRZSerializableStream *__fastcall cRZSerializableStreamAdapters::DeletingDestructor(cRZSerializableStream *self, void *,
                                                                                   uint32_t flags)
{
    self->cRZSerializableStream::~cRZSerializableStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZSerializableStream));
    return self;
}

bool __fastcall cRZSerializableStreamAdapters::QueryInterface(cRZSerializableStream *self, void *, uint32_t riid,
                                                              void **out)
{
    [[msvc::forceinline_calls]] return self->cRZSerializableStream::QueryInterface(riid, out);
}

uint32_t __fastcall cRZSerializableStreamAdapters::SetVoid(cRZSerializableStream *self, void *, const void *src,
                                                           uint32_t n)
{
    [[msvc::forceinline_calls]] return self->cRZSerializableStream::SetVoid(src, n);
}

bool __fastcall cRZSerializableStreamAdapters::SetByteOrder(cRZSerializableStream *self, void *, uint32_t order)
{
    [[msvc::forceinline_calls]] return self->cRZSerializableStream::SetByteOrder(order);
}

bool __fastcall cRZSerializableStreamAdapters::Reset(cRZSerializableStream *self, void *)
{
    [[msvc::forceinline_calls]] return self->cRZSerializableStream::Reset();
}

uint32_t __fastcall cRZSerializableStreamAdapters::Skip(cRZIStream *face, void *, uint32_t n)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::Skip(n);
}

uint32_t __fastcall cRZSerializableStreamAdapters::GetVoid(cRZIStream *face, void *, void *dst, uint32_t n)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::GetVoid(dst, n);
}

bool __fastcall cRZSerializableStreamAdapters::Write(cIGZSerializableStream *face, void *, ifaces::cIGZOStream *out)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::Write(out);
}

bool __fastcall cRZSerializableStreamAdapters::Read(cIGZSerializableStream *face, void *, ifaces::cIGZIStream *in)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::Read(in);
}

bool __fastcall cRZSerializableStreamAdapters::QueryInterfaceIS(cRZIStream *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::QueryInterface(riid, out);
}

bool __fastcall cRZSerializableStreamAdapters::QueryInterfaceSS(cIGZSerializableStream *face, void *, uint32_t riid,
                                                                void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::QueryInterface(riid, out);
}

uint32_t __fastcall cRZSerializableStreamAdapters::ReleaseIS(cRZIStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::Release();
}

uint32_t __fastcall cRZSerializableStreamAdapters::ReleaseSS(cIGZSerializableStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::Release();
}

cRZSerializableStream *__fastcall cRZSerializableStreamAdapters::DeletingDestructorIS(cRZIStream *face, void *,
                                                                                     uint32_t flags)
{
    return DeletingDestructor(static_cast<cRZSerializableStream *>(face), nullptr, flags);
}

bool __fastcall cRZSerializableStreamAdapters::SetByteOrderIS(cRZIStream *face, void *, uint32_t order)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::SetByteOrder(order);
}

bool __fastcall cRZSerializableStreamAdapters::SetByteOrderSS(cIGZSerializableStream *face, void *, uint32_t order)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::SetByteOrder(order);
}

bool __fastcall cRZSerializableStreamAdapters::ResetIS(cRZIStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::Reset();
}

bool __fastcall cRZSerializableStreamAdapters::ResetSS(cIGZSerializableStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cRZSerializableStream *>(face)->cRZSerializableStream::Reset();
}
