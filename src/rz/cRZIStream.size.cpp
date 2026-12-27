#include "rz/cRZIStream.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"
#include "rz/cRZOStream.h"
#include "rz/cRZString.h" // the empty text (ts2_rva_d9b9d0)

#include <cstring>
#include <new>
#include <utility>

// Members of src/rz/cRZIStream.h.

// Our table and the constructors / destructor under C names (the header's externs).
#pragma comment(linker, "/alternatename:_ts2_cRZIStream_vftable=??_7cRZIStream@@6B@")
#pragma comment(linker, "/alternatename:_cRZIStream_Constructor=??0cRZIStream@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZIStream_ConstructorOrder=??0cRZIStream@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cRZIStream_Destructor=??1cRZIStream@@UAE@XZ")

namespace {

// Reverses the order of n bytes in place (what the original's bswap does to a 2- or 4-byte value).
void ReverseBytes(void *data, int n)
{
    auto *p = static_cast<uint8_t *>(data);
    for (int i = 0, j = n - 1; i < j; ++i, --j) std::swap(p[i], p[j]);
}

} // namespace

cRZIStream::cRZIStream() : mSkipByteSwap(1) {}

cRZIStream::cRZIStream(uint32_t order) : mSkipByteSwap(static_cast<uint8_t>(order)) {}

cRZIStream::~cRZIStream() noexcept(false) = default;

bool cRZIStream::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid != kGZIID_cIGZUnknown && riid != kGZIID_Unidentified) return false;
    *ppvObj = this;
    AddRef();
    return true;
}

uint32_t cRZIStream::AddRef()
{
    return ++mRefCount;
}

uint32_t cRZIStream::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// The bodies test only the low byte of the raw read's result (cIGZIStream.h, return widths).

bool cRZIStream::GetSint8(int8_t *value)
{
    return static_cast<uint8_t>(GetVoid(value, 1)) != 0;
}

bool cRZIStream::GetUint8(uint8_t *value)
{
    return static_cast<uint8_t>(GetVoid(value, 1)) != 0;
}

bool cRZIStream::GetSint16(int16_t *value)
{
    if (!static_cast<uint8_t>(GetVoid(value, 2))) return false;
    if (!mSkipByteSwap) ReverseBytes(value, 2);
    return true;
}

bool cRZIStream::GetUint16(uint16_t *value)
{
    return cRZIStream::GetSint16(reinterpret_cast<int16_t *>(value));
}

bool cRZIStream::GetSint32(int32_t *value)
{
    if (!static_cast<uint8_t>(GetVoid(value, 4))) return false;
    if (!mSkipByteSwap) ReverseBytes(value, 4);
    return true;
}

bool cRZIStream::GetUint32(uint32_t *value)
{
    return cRZIStream::GetSint32(reinterpret_cast<int32_t *>(value));
}

bool cRZIStream::GetSint64(int64_t *value)
{
    if (!static_cast<uint8_t>(GetVoid(value, 8))) return false;
    if (!mSkipByteSwap) {
        uint64_t v;
        std::memcpy(&v, value, 8);
        v = cRZOStream::ByteSwap64(v);
        std::memcpy(value, &v, 8);
    }
    return true;
}

bool cRZIStream::GetUint64(uint64_t *value)
{
    return cRZIStream::GetSint64(reinterpret_cast<int64_t *>(value));
}

bool cRZIStream::GetFloat32(float *value)
{
    return static_cast<uint8_t>(GetVoid(value, 4)) != 0;
}

bool cRZIStream::GetFloat64(double *value)
{
    return static_cast<uint8_t>(GetVoid(value, 8)) != 0;
}

uint32_t cRZIStream::GetPackedUint32(uint32_t *out, void * /*unused*/)
{
    // The buffer is bigger than the original's 8 bytes so that a long run of continuation bytes does not write
    // outside it (the original corrupts its stack). The original never clears it, so after a failed read it decodes
    // whatever the stack held (a copy of `this`); ours decodes zeros. Every caller checks the stream's error first.
    uint8_t bytes[16] = {};
    *out = 0;
    GetUint8(&bytes[0]);
    if (bytes[0] != 0) {
        int last = 0;
        if (bytes[0] & 0x80) {
            do {
                bytes[last] &= 0x7f;
                ++last;
                GetUint8(&bytes[last]);
            } while (last < 15 && (bytes[last] & 0x80));
        }
        uint32_t value = 0;
        for (int i = last; i >= 0; --i) value = (value << 7) | bytes[i];
        *out = value;
    }
    return 0;
}

uint8_t cRZIStream::GetRZCharStr(char *buffer, uint32_t size)
{
    auto failed = [this] { return static_cast<uint8_t>(GetError()) != 0; };
    uint32_t length;
    GetPackedUint32(&length, &length);
    if (failed() || length == 0) {
        buffer[0] = 0;
    } else {
        uint32_t count = length < size ? length : size;
        if (count > 0) GetVoid(buffer, count);
        buffer[count] = 0;
        if (!failed() && length - count != 0) Skip(length - count);
    }
    return failed() ? 0 : 1;
}

uint8_t cRZIStream::GetGZStr(cIGZString *text)
{
    auto failed = [this] { return static_cast<uint8_t>(GetError()) != 0; };
    text->FromChar(ts2_rva_d9b9d0);
    uint32_t length;
    GetPackedUint32(&length, &length);
    if (!failed()) {
        // ORIGINAL-BUG: the chunk buffer is not initialised, so bytes a failed read left unwritten are appended as
        // whatever the stack held (zeros here).
        char chunk[0x100];
        std::memset(chunk, 0, sizeof(chunk));
        uint32_t remaining = length;
        while (remaining != 0) {
            uint32_t count = remaining < 0x100 ? remaining : 0xff;
            GetVoid(chunk, count);
            chunk[count] = 0;
            text->Append(chunk, count);
            remaining -= count;
            if (failed()) break;
        }
    }
    return failed() ? 0 : 1;
}

uint32_t cRZIStream::GetGZSerializable(cIGZSerializable *serializable)
{
    return serializable->Read(As<ifaces::cIGZIStream>(this));
}

void *cRZIStream::SetOwner(cIGZVariant *owner)
{
    mOwner.Assign(owner);
    return &mOwner;
}

cIGZVariant *cRZIStream::GetOwner()
{
    return mOwner.Get();
}

bool cRZIStream::SetByteOrder(uint32_t order)
{
    mSkipByteSwap = static_cast<uint8_t>(order);
    return true;
}

bool cRZIStream::Reset()
{
    return true;
}

// ---- the hook rows' entry points ----

cRZIStream *__fastcall cRZIStreamAdapters::DeletingDestructor(cRZIStream *self, void *, uint32_t flags)
{
    self->cRZIStream::~cRZIStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZIStream));
    return self;
}

bool __fastcall cRZIStreamAdapters::QueryInterface(cRZIStream *self, void *, uint32_t riid, void **ppvObj)
{
    return self->cRZIStream::QueryInterface(riid, ppvObj);
}
bool __fastcall cRZIStreamAdapters::GetSint8(cRZIStream *self, void *, int8_t *value)
{
    return self->cRZIStream::GetSint8(value);
}
bool __fastcall cRZIStreamAdapters::GetSint16(cRZIStream *self, void *, int16_t *value)
{
    return self->cRZIStream::GetSint16(value);
}
bool __fastcall cRZIStreamAdapters::GetSint32(cRZIStream *self, void *, int32_t *value)
{
    return self->cRZIStream::GetSint32(value);
}
bool __fastcall cRZIStreamAdapters::GetSint64(cRZIStream *self, void *, int64_t *value)
{
    return self->cRZIStream::GetSint64(value);
}
bool __fastcall cRZIStreamAdapters::GetFloat32(cRZIStream *self, void *, float *value)
{
    return self->cRZIStream::GetFloat32(value);
}
bool __fastcall cRZIStreamAdapters::GetFloat64(cRZIStream *self, void *, double *value)
{
    return self->cRZIStream::GetFloat64(value);
}
uint8_t __fastcall cRZIStreamAdapters::GetRZCharStr(cRZIStream *self, void *, char *buffer, uint32_t size)
{
    return self->cRZIStream::GetRZCharStr(buffer, size);
}
uint8_t __fastcall cRZIStreamAdapters::GetGZStr(cRZIStream *self, void *, cIGZString *text)
{
    return self->cRZIStream::GetGZStr(text);
}
uint32_t __fastcall cRZIStreamAdapters::GetGZSerializable(cRZIStream *self, void *, cIGZSerializable *serializable)
{
    return self->cRZIStream::GetGZSerializable(serializable);
}
