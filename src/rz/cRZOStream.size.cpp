#include "rz/cRZOStream.h"
#include "game/vtable.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"

#include <cstdlib>
#include <new>

// Members of src/rz/cRZOStream.h.

// Our table and the constructors / destructor under C names (the header's externs).
#pragma comment(linker, "/alternatename:_ts2_cRZOStream_vftable=??_7cRZOStream@@6B@")
#pragma comment(linker, "/alternatename:_cRZOStream_Constructor=??0cRZOStream@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZOStream_ConstructorOrder=??0cRZOStream@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cRZOStream_Destructor=??1cRZOStream@@UAE@XZ")

namespace {

} // namespace

cRZOStream::cRZOStream() : mNativeOrder(1) {}

cRZOStream::cRZOStream(uint32_t order) : mNativeOrder(static_cast<uint8_t>(order))
{
    cRZOStream::SetByteOrder(order);
}

cRZOStream::~cRZOStream() noexcept(false) = default;

bool cRZOStream::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid != kGZIID_cIGZUnknown && riid != kGZIID_Unidentified) return false;
    *ppvObj = this;
    AddRef();
    return true;
}

uint32_t cRZOStream::AddRef()
{
    return ++mRefCount;
}

uint32_t cRZOStream::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

uint32_t cRZOStream::SetSint8(int8_t value)
{
    return SetVoid(&value, 1);
}

uint32_t cRZOStream::SetUint8(uint8_t value)
{
    return SetVoid(&value, 1);
}

uint32_t cRZOStream::SetSint16(int16_t value)
{
    uint16_t v = static_cast<uint16_t>(value);
    if (!mNativeOrder) v = _byteswap_ushort(v);
    return SetVoid(&v, 2);
}

uint32_t cRZOStream::SetUint16(uint16_t value)
{
    uint16_t v = value;
    if (!mNativeOrder) v = _byteswap_ushort(v);
    return SetVoid(&v, 2);
}

uint32_t cRZOStream::SetSint32(int32_t value)
{
    uint32_t v = static_cast<uint32_t>(value);
    if (!mNativeOrder) v = _byteswap_ulong(v);
    return SetVoid(&v, 4);
}

uint32_t cRZOStream::SetUint32(uint32_t value)
{
    return cRZOStream::SetSint32(static_cast<int32_t>(value));
}

uint32_t cRZOStream::SetSint64(int64_t value)
{
    uint64_t v = static_cast<uint64_t>(value);
    if (!mNativeOrder) v = ByteSwap64(v);
    return SetVoid(&v, 8);
}

uint32_t cRZOStream::SetUint64(uint64_t value)
{
    return cRZOStream::SetSint64(static_cast<int64_t>(value));
}

uint32_t cRZOStream::SetFloat32(float value)
{
    return SetVoid(&value, 4);
}

uint32_t cRZOStream::SetFloat64(double value)
{
    return SetVoid(&value, 8);
}

uint32_t cRZOStream::SetPackedUint32(uint32_t value)
{
    if (value == 0) return SetUint8(0);
    uint32_t rest = value >> 7;
    uint32_t last = value & 0x7f;
    while (rest != 0) {
        SetUint8(static_cast<uint8_t>(last | 0x80));
        last = rest & 0x7f;
        rest >>= 7;
    }
    return SetUint8(static_cast<uint8_t>(last));
}

uint8_t cRZOStream::SetRZCharStr(const char *text)
{
    uint32_t length = 0;
    while (text[length]) ++length;
    SetPackedUint32(length);
    if (length == 0) return 1;
    return static_cast<uint8_t>(SetVoid(text, length));
}

uint32_t cRZOStream::SetGZStr(const cIGZString *text)
{
    uint32_t length = text->Strlen();
    SetPackedUint32(length);
    if (length == 0) return 1;
    return static_cast<uint8_t>(SetVoid(text->ToChar(), length));
}

uint32_t cRZOStream::SetGZSerializable(cIGZSerializable *serializable)
{
    return serializable->Write(As<ifaces::cIGZOStream>(this));
}

void *cRZOStream::SetOwner(cIGZVariant *owner)
{
    mOwner.Assign(owner);
    return &mOwner;
}

cIGZVariant *cRZOStream::GetOwner()
{
    return mOwner.Get();
}

bool cRZOStream::SetByteOrder(uint32_t order)
{
    mNativeOrder = static_cast<uint8_t>(order);
    return true;
}

bool cRZOStream::Reset()
{
    return true;
}

uint64_t __stdcall cRZOStream::ByteSwap64(uint64_t value)
{
    return _byteswap_uint64(value);
}

// ---- the hook rows' entry points ----

cRZOStream *__fastcall cRZOStreamAdapters::DeletingDestructor(cRZOStream *self, void *, uint32_t flags)
{
    self->cRZOStream::~cRZOStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZOStream));
    return self;
}

bool __fastcall cRZOStreamAdapters::QueryInterface(cRZOStream *self, void *, uint32_t riid, void **ppvObj)
{
    return self->cRZOStream::QueryInterface(riid, ppvObj);
}
uint32_t __fastcall cRZOStreamAdapters::AddRef(cRZOStream *self, void *) { return self->cRZOStream::AddRef(); }
uint32_t __fastcall cRZOStreamAdapters::Release(cRZOStream *self, void *) { return self->cRZOStream::Release(); }
uint32_t __fastcall cRZOStreamAdapters::SetSint8(cRZOStream *self, void *, int8_t value)
{
    return self->cRZOStream::SetSint8(value);
}
uint32_t __fastcall cRZOStreamAdapters::SetSint16(cRZOStream *self, void *, int16_t value)
{
    return self->cRZOStream::SetSint16(value);
}
uint32_t __fastcall cRZOStreamAdapters::SetUint16(cRZOStream *self, void *, uint16_t value)
{
    return self->cRZOStream::SetUint16(value);
}
uint32_t __fastcall cRZOStreamAdapters::SetSint32(cRZOStream *self, void *, int32_t value)
{
    return self->cRZOStream::SetSint32(value);
}
uint32_t __fastcall cRZOStreamAdapters::SetSint64(cRZOStream *self, void *, int64_t value)
{
    return self->cRZOStream::SetSint64(value);
}
uint32_t __fastcall cRZOStreamAdapters::SetFloat32(cRZOStream *self, void *, float value)
{
    return self->cRZOStream::SetFloat32(value);
}
uint32_t __fastcall cRZOStreamAdapters::SetFloat64(cRZOStream *self, void *, double value)
{
    return self->cRZOStream::SetFloat64(value);
}
uint8_t __fastcall cRZOStreamAdapters::SetRZCharStr(cRZOStream *self, void *, const char *text)
{
    return self->cRZOStream::SetRZCharStr(text);
}
uint32_t __fastcall cRZOStreamAdapters::SetGZStr(cRZOStream *self, void *, const cIGZString *text)
{
    return self->cRZOStream::SetGZStr(text);
}
uint32_t __fastcall cRZOStreamAdapters::SetGZSerializable(cRZOStream *self, void *, cIGZSerializable *serializable)
{
    return self->cRZOStream::SetGZSerializable(serializable);
}
void *__fastcall cRZOStreamAdapters::SetOwner(cRZOStream *self, void *, cIGZVariant *owner)
{
    return self->cRZOStream::SetOwner(owner);
}
cIGZVariant *__fastcall cRZOStreamAdapters::GetOwner(cRZOStream *self, void *) { return self->cRZOStream::GetOwner(); }
bool __fastcall cRZOStreamAdapters::SetByteOrder(cRZOStream *self, void *, uint32_t order)
{
    return self->cRZOStream::SetByteOrder(order);
}
bool __fastcall cRZOStreamAdapters::Reset(cRZOStream *self, void *) { return self->cRZOStream::Reset(); }
