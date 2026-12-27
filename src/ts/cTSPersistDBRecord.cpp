#include "ts/cTSPersistDBRecord.h"

#include <cstring>
#include <new>

#include "gz/cIGZString.h"

// Members of src/ts/cTSPersistDBRecord.h.

#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBRecord_vftable=??_7cTSPersistDBRecord@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBRecord_istream_vftable=??_7cTSPersistDBRecord@@6BcRZIStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBRecord_serializable_vftable=??_7cTSPersistDBRecord@@6BcIGZSerializableStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBRecord_record_vftable=??_7cTSPersistDBRecord@@6BcITSPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBRecord_gzrecord_vftable=??_7cTSPersistDBRecord@@6BcIGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_cTSPersistDBRecord_Constructor=??0cTSPersistDBRecord@@QAE@I@Z")

cITSPersistDBRecord *cTSPersistDBRecord::Create()
{
    return new cTSPersistDBRecord(1);
}

cTSPersistDBRecord::cTSPersistDBRecord(uint32_t order) : cRZSerializableStream(order) {}

cTSPersistDBRecord::~cTSPersistDBRecord() noexcept(false) = default;

bool cTSPersistDBRecord::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kIdTSRecord) {
        *out = static_cast<cITSPersistDBRecord *>(this);
        AddRef();
        return true;
    }
    if (riid == kIdGZRecord) {
        *out = static_cast<cIGZPersistDBRecord *>(this);
        AddRef();
        return true;
    }
    return cRZSerializableStream::QueryInterface(riid, out);
}

uint32_t cTSPersistDBRecord::AddRef()
{
    return cRZSerializableStream::AddRef();
}

uint32_t cTSPersistDBRecord::Release()
{
    return cRZSerializableStream::Release();
}

uint32_t cTSPersistDBRecord::SetVoid(const void *src, uint32_t n)
{
    return cRZSerializableStream::SetVoid(src, n);
}

bool cTSPersistDBRecord::SetByteOrder(uint32_t order)
{
    return cRZSerializableStream::SetByteOrder(order);
}

bool cTSPersistDBRecord::Reset()
{
    return cRZSerializableStream::Reset();
}

cIGZOStream *cTSPersistDBRecord::GetOStream()
{
    return cRZSerializableStream::GetOStream();
}

cIGZIStream *cTSPersistDBRecord::GetIStream()
{
    return cRZSerializableStream::GetIStream();
}

uint8_t *cTSPersistDBRecord::GetData()
{
    uint32_t header = GetHeaderSize();
    return mData + header;
}

uint32_t cTSPersistDBRecord::GetDataSize()
{
    uint32_t header = GetHeaderSize();
    return mSize - header;
}

// ---- the primary table's own slots ----

void cTSPersistDBRecord::Unused(uint32_t) {}

uint32_t cTSPersistDBRecord::GetKeyType()
{
    return mKey.type;
}

uint32_t cTSPersistDBRecord::GetKeyGroup()
{
    return mKey.group;
}

uint32_t cTSPersistDBRecord::GetKeyInstance()
{
    return mKey.instance;
}

bool cTSPersistDBRecord::SetKeyType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSPersistDBRecord::SetKeyGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSPersistDBRecord::SetKeyInstance(uint32_t inst)
{
    mKey.instance = inst;
    return true;
}

// ---- cITSPersistDBRecord ----

cIGZSerializableStream *cTSPersistDBRecord::GetSerializableStream()
{
    return this;
}

cIGZPersistDBRecord *cTSPersistDBRecord::GetPersistDBRecord()
{
    return this;
}

uint8_t *cTSPersistDBRecord::GetRawData()
{
    return mData;
}

uint32_t cTSPersistDBRecord::GetHeaderSize()
{
    return mHeaderSize;
}

void cTSPersistDBRecord::SetHeaderSize(uint32_t size)
{
    mHeaderSize = size;
}

void cTSPersistDBRecord::SetDataSize(uint32_t size)
{
    uint32_t total = size + GetHeaderSize();
    // ORIGINAL-BUG: the result of Reserve is ignored, so a failed allocation would leave a size past the capacity.
    // Unreachable while operator new[] throws instead of returning null.
    if (total > mCapacity) Reserve(total);
    mSize = total;
}

uint32_t cTSPersistDBRecord::GetDataLength()
{
    uint32_t header = GetHeaderSize();
    return mSize - header;
}

uint32_t cTSPersistDBRecord::SetDataPosition(uint32_t position)
{
    mPosition = GetHeaderSize() + position;
    return mPosition;
}

uint32_t cTSPersistDBRecord::GetDataPosition()
{
    uint32_t header = GetHeaderSize();
    return mPosition - header;
}

bool cTSPersistDBRecord::Fill(uint8_t value, uint32_t count)
{
    // ORIGINAL-BUG: the result of Grow is ignored, as in SetVoid. Unreachable while operator new[] throws.
    Grow(count);
    std::memset(mData + mSize, value, count);
    mSize += count;
    return static_cast<uint8_t>(GetError()) == 0;
}

bool cTSPersistDBRecord::GetPaddedCString(cIGZString *out)
{
    // The original measures the string with strlen, reading past the data (and the buffer) when it is not terminated
    // there; ours looks no further than the data. A string ending inside it reads the same; one that does not fails
    // either way, ours leaving the position just past the data rather than past the string's far-off NUL.
    const uint32_t left = mPosition < mSize ? mSize - mPosition : 0;
    const char *text = left ? reinterpret_cast<const char *>(mData + mPosition) : "";
    const uint32_t length = static_cast<uint32_t>(strnlen(text, left));
    mPosition += length + 1;
    if (length == left) { // no NUL inside the data
        SetError(1);
        return false;
    }
    if (mPosition & 1) ++mPosition;
    out->Copy(cRZString(text, length));
    SetError(0);
    return true;
}

bool cTSPersistDBRecord::Resize(uint32_t dataSize)
{
    bool ok = Reserve(GetHeaderSize() + dataSize);
    if (ok) mSize = GetHeaderSize() + dataSize;
    return ok;
}

bool cTSPersistDBRecord::SetName(const cIGZString &name)
{
    uint32_t length = name.Strlen();
    const char *text = name.Data();
    mName.Assign(new cRZString(text, length));
    return true;
}

bool cTSPersistDBRecord::GetName(cIGZString *out)
{
    if (!mName && GetHeaderSize() != 0) {
        // The original reads the buffer through a null pointer when there is none, and measures the name with strlen
        // (then caps it at the header); ours checks the pointer and looks no further than the header.
        const char *header = reinterpret_cast<const char *>(GetRawData());
        if (header && *header != 0) mName.Assign(new cRZString(header, strnlen(header, GetHeaderSize())));
    }
    if (!mName) return false;
    out->Copy(*mName.Get());
    return true;
}

const cGZPersistResourceKey &cTSPersistDBRecord::GetKey() const
{
    return mKey;
}

void cTSPersistDBRecord::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
}

void cTSPersistDBRecord::SetMarker(uint8_t marker)
{
    mMarker = marker;
}

uint8_t cTSPersistDBRecord::GetMarker()
{
    return mMarker;
}

// ---- cIGZPersistDBRecord ----

uint32_t cTSPersistDBRecord::GetAccessFlags() const
{
    return 3;
}

bool cTSPersistDBRecord::Close()
{
    return Reset();
}

bool cTSPersistDBRecord::Abort()
{
    return Reset();
}

uint32_t cTSPersistDBRecord::ReadBytes(void *buffer, uint32_t size)
{
    return cRZSerializableStream::GetVoid(buffer, size);
}

uint32_t cTSPersistDBRecord::WriteBytes(const void *data, uint32_t size)
{
    return cRZSerializableStream::SetVoid(data, size);
}

uint32_t cTSPersistDBRecord::GetSize()
{
    return GetDataSize();
}

bool cTSPersistDBRecord::SetSize(uint32_t)
{
    return false;
}

uint32_t cTSPersistDBRecord::GetPosition()
{
    return GetDataPosition();
}

bool cTSPersistDBRecord::SeekAbsolute(uint32_t position)
{
    SetDataPosition(position);
    return true;
}

bool cTSPersistDBRecord::SeekRelative(int32_t offset)
{
    SeekAbsolute(GetPosition() + offset);
    return true;
}

bool cTSPersistDBRecord::QueryChild(uint32_t riid, void **out)
{
    if (!out) return false;
    if (!mChild) {
        *out = nullptr;
        return false;
    }
    return mChild->QueryInterface(riid, out);
}

void cTSPersistDBRecord::SetChild(cIGZUnknown *child)
{
    mChild.Assign(child);
}

bool cTSPersistDBRecord::TestHighFlags(uint8_t mask)
{
    return (mFlags & mask) == mask;
}

void cTSPersistDBRecord::SetHighFlags(uint8_t bits, bool set)
{
    if (set)
        mFlags |= bits;
    else
        mFlags &= static_cast<uint8_t>(~bits);
}

// ---- the hook rows' entry points ----

using A = cTSPersistDBRecordAdapters;

cTSPersistDBRecord *__fastcall A::DeletingDestructor(cTSPersistDBRecord *self, void *, uint32_t flags)
{
    self->cTSPersistDBRecord::~cTSPersistDBRecord();
    if (flags & 1) ::operator delete(self, sizeof(cTSPersistDBRecord));
    return self;
}

bool __fastcall A::QueryInterface(cTSPersistDBRecord *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSPersistDBRecord::QueryInterface(riid, out);
}

bool __fastcall A::SetKeyGroup(cTSPersistDBRecord *self, void *, uint32_t group)
{
    [[msvc::forceinline_calls]] return self->cTSPersistDBRecord::SetKeyGroup(group);
}

bool __fastcall A::QueryInterfaceIS(cRZIStream *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::QueryInterface(riid, out);
}

uint32_t __fastcall A::ReleaseIS(cRZIStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Release();
}

uint32_t __fastcall A::GetErrorIS(cRZIStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetError();
}

cTSPersistDBRecord *__fastcall A::DeletingDestructorIS(cRZIStream *face, void *, uint32_t flags)
{
    return DeletingDestructor(static_cast<cTSPersistDBRecord *>(face), nullptr, flags);
}

bool __fastcall A::SetByteOrderIS(cRZIStream *face, void *, uint32_t order)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetByteOrder(order);
}

bool __fastcall A::ResetIS(cRZIStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Reset();
}

bool __fastcall A::QueryInterfaceSS(cIGZSerializableStream *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::QueryInterface(riid, out);
}

uint32_t __fastcall A::ReleaseSS(cIGZSerializableStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Release();
}

cIGZIStream *__fastcall A::GetIStream(cIGZSerializableStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetIStream();
}

bool __fastcall A::SetByteOrderSS(cIGZSerializableStream *face, void *, uint32_t order)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetByteOrder(order);
}

bool __fastcall A::ResetSS(cIGZSerializableStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Reset();
}

uint8_t *__fastcall A::GetData(cIGZSerializableStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetData();
}

uint32_t __fastcall A::GetDataSize(cIGZSerializableStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetDataSize();
}

uint32_t __fastcall A::GetErrorSS(cIGZSerializableStream *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetError();
}

bool __fastcall A::QueryInterfaceTS(cITSPersistDBRecord *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::QueryInterface(riid, out);
}

uint32_t __fastcall A::AddRefTS(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::AddRef();
}

uint32_t __fastcall A::ReleaseTS(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Release();
}

cIGZOStream *__fastcall A::GetOStreamTS(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetOStream();
}

cIGZIStream *__fastcall A::GetIStreamTS(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetIStream();
}

cIGZSerializableStream *__fastcall A::GetSerializableStream(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetSerializableStream();
}

cIGZPersistDBRecord *__fastcall A::GetPersistDBRecord(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetPersistDBRecord();
}

bool __fastcall A::SetByteOrderTS(cITSPersistDBRecord *face, void *, uint32_t order)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetByteOrder(order);
}

bool __fastcall A::ResetTS(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Reset();
}

uint8_t *__fastcall A::GetDataTS(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetData();
}

uint32_t __fastcall A::GetDataSizeTS(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetDataSize();
}

uint8_t *__fastcall A::GetRawData(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetRawData();
}

void __fastcall A::SetDataSize(cITSPersistDBRecord *face, void *, uint32_t size)
{
    [[msvc::forceinline_calls]] static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetDataSize(size);
}

uint32_t __fastcall A::GetDataLength(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetDataLength();
}

uint32_t __fastcall A::SetDataPosition(cITSPersistDBRecord *face, void *, uint32_t position)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetDataPosition(position);
}

uint32_t __fastcall A::GetDataPosition(cITSPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetDataPosition();
}

uint32_t __fastcall A::SetVoidTS(cITSPersistDBRecord *face, void *, const void *src, uint32_t n)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetVoid(src, n);
}

bool __fastcall A::Fill(cITSPersistDBRecord *face, void *, uint8_t value, uint32_t count)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Fill(value, count);
}

bool __fastcall A::GetPaddedCString(cITSPersistDBRecord *face, void *, cIGZString *out)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetPaddedCString(out);
}

bool __fastcall A::Resize(cITSPersistDBRecord *face, void *, uint32_t dataSize)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Resize(dataSize);
}

bool __fastcall A::SetName(cITSPersistDBRecord *face, void *, const cIGZString &name)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetName(name);
}

bool __fastcall A::GetName(cITSPersistDBRecord *face, void *, cIGZString *out)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetName(out);
}

bool __fastcall A::QueryInterfaceGZ(cIGZPersistDBRecord *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::QueryInterface(riid, out);
}

uint32_t __fastcall A::AddRefGZ(cIGZPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::AddRef();
}

uint32_t __fastcall A::ReleaseGZ(cIGZPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Release();
}

const cGZPersistResourceKey &__fastcall A::GetKeyGZ(cIGZPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetKey();
}

void __fastcall A::SetKeyGZ(cIGZPersistDBRecord *face, void *, const cGZPersistResourceKey &key)
{
    [[msvc::forceinline_calls]] static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetKey(key);
}

bool __fastcall A::Close(cIGZPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::Close();
}

uint32_t __fastcall A::ReadBytes(cIGZPersistDBRecord *face, void *, void *buffer, uint32_t size)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::ReadBytes(buffer, size);
}

uint32_t __fastcall A::WriteBytes(cIGZPersistDBRecord *face, void *, const void *data, uint32_t size)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::WriteBytes(data, size);
}

uint32_t __fastcall A::GetSize(cIGZPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetSize();
}

uint32_t __fastcall A::GetPosition(cIGZPersistDBRecord *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::GetPosition();
}

bool __fastcall A::SeekAbsolute(cIGZPersistDBRecord *face, void *, uint32_t position)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SeekAbsolute(position);
}

bool __fastcall A::SeekRelative(cIGZPersistDBRecord *face, void *, int32_t offset)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SeekRelative(offset);
}

bool __fastcall A::QueryChild(cIGZPersistDBRecord *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::QueryChild(riid, out);
}

bool __fastcall A::TestHighFlags(cIGZPersistDBRecord *face, void *, uint8_t mask)
{
    [[msvc::forceinline_calls]] return static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::TestHighFlags(mask);
}

void __fastcall A::SetHighFlags(cIGZPersistDBRecord *face, void *, uint8_t bits, bool set)
{
    [[msvc::forceinline_calls]] static_cast<cTSPersistDBRecord *>(face)->cTSPersistDBRecord::SetHighFlags(bits, set);
}
