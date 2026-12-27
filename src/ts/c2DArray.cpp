#include "ts/c2DArray.h"

#include "gz/cIGZString.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/cRZString.h"

#include <new>

namespace nTSWorld {
namespace {
constexpr const char *kRecordName = "c2DArray";

uint8_t GetElement(ifaces::cIGZIStream *stream, float *out) { return stream->GetFloat32(out); }
uint8_t GetElement(ifaces::cIGZIStream *stream, uint8_t *out) { return stream->GetUint8(out); }
uint8_t SetElement(ifaces::cIGZOStream *stream, float value) { return stream->SetFloat32(value); }
uint8_t SetElement(ifaces::cIGZOStream *stream, uint8_t value) { return stream->SetUint8(value); }
} // namespace

// Slots 0-2, as the folded bodies behave.
template <class T> bool c2DArray<T>::QueryInterface(uint32_t riid, void **out)
{
    if (!out || riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

template <class T> uint32_t c2DArray<T>::AddRef() { return ++mRefCount; }

template <class T> uint32_t c2DArray<T>::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// float 0x4b1db0, u8 0x4b1d20: the vector takes width * height elements (zero-filled when it grows).
template <class T> void c2DArray<T>::Resize(uint32_t width, uint32_t height)
{
    mData.resize(width * height);
    mHeight = height;
    mWidth = width;
}

// float 0x4b2e90, u8 0x4b2d80: always true; the stream's errors are not looked at.
template <class T> bool c2DArray<T>::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kVersion);
    cRZString name(kRecordName);
    stream->SetGZStr(&name);
    stream->SetUint32(mWidth);
    stream->SetUint32(mHeight);
    const int32_t count = static_cast<int32_t>(mData.size());
    for (int32_t i = 0; i < count; ++i) SetElement(stream, mData.data()[i]);
    return true;
}

// float 0x4b0870, u8 0x4b0770: class id and version are checked; the name is read and ignored; the elements are read
// without looking at the stream's errors, so a short stream leaves the zero-filled tail.
template <class T> bool c2DArray<T>::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0; // a failing read leaves a value that is not the class id
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    int32_t version = 0; // uninitialised in the original; ours starts at 0, so a silent stream fails the version check
    stream->GetSint32(&version);
    if (version != static_cast<int32_t>(kVersion)) return false;
    cRZString name;
    stream->GetGZStr(&name);
    int32_t width = 0, height = 0; // likewise: a silent stream gives an empty array
    stream->GetSint32(&width);
    stream->GetSint32(&height);
    Resize(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
    const int32_t count = static_cast<int32_t>(mData.size());
    for (int32_t i = 0; i < count; ++i) GetElement(stream, mData.data() + i);
    return true;
}

// 0x4af570: slot 5 of all three copies.
template <class T> uint32_t c2DArray<T>::GetGZCLSID() { return kClassId; }

namespace {
constexpr uint32_t kPaintBytes = 3;
} // namespace

// 0x804d40: always true. Each element writes how many of its paint bytes come before the first 0xff, then those bytes.
template <> bool c2DArray<tVertPaintInfo>::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kVersion);
    cRZString name(kRecordName);
    stream->SetGZStr(&name);
    stream->SetSint32(static_cast<int32_t>(mWidth));
    stream->SetSint32(static_cast<int32_t>(mHeight));
    const int32_t count = static_cast<int32_t>(mData.size());
    for (int32_t i = 0; i < count; ++i) {
        const uint8_t *paint = mData.data()[i].mPaint;
        uint8_t used = 0;
        while (used < kPaintBytes && paint[used] != 0xff) ++used;
        stream->SetUint8(used);
        for (uint8_t k = 0; k < used; ++k) stream->SetUint8(paint[k]);
    }
    return true;
}

// 0x803340: class id and version checked (false otherwise), the name read and ignored, the array resized to the record's
// width and height (the paint default), then each element's count and bytes; the bytes after them become 0xff and the flag
// 1. The stream's errors are not looked at.
template <> bool c2DArray<tVertPaintInfo>::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0; // locals start at 0 (uninitialised in the original): a silent stream fails the class id
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    int32_t version = 0;
    stream->GetSint32(&version);
    if (version != static_cast<int32_t>(kVersion)) return false;
    cRZString name;
    stream->GetGZStr(&name);
    int32_t width = 0, height = 0;
    stream->GetSint32(&width);
    stream->GetSint32(&height);
    Resize(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
    const bool wide = gTerrainReadVersion < 4;
    // One count and one u16 for the whole loop, as in the original: a failed read leaves the previous element's.
    uint8_t used = 0;
    uint16_t wideByte = 0;
    const int32_t count = static_cast<int32_t>(mData.size());
    for (int32_t i = 0; i < count; ++i) {
        uint8_t *paint = mData.data()[i].mPaint;
        stream->GetUint8(&used);
        uint8_t k = 0;
        // ORIGINAL-BUG: a count over 3 is not clamped; the bytes run on into the following elements (and past the
        // last one's flag, out of the array).
        for (; k < used; ++k) {
            if (wide) {
                stream->GetUint16(&wideByte);
                paint[k] = static_cast<uint8_t>(wideByte);
            } else {
                stream->GetUint8(paint + k);
            }
        }
        for (; k < kPaintBytes; ++k) paint[k] = 0xff;
        mData.data()[i].mFlag = 1;
    }
    return true;
}

template <class T> bool __fastcall c2DArrayAdapters<T>::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream);
}

template <class T> bool __fastcall c2DArrayAdapters<T>::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream);
}

template <class T> uint32_t __fastcall c2DArrayAdapters<T>::GetGZCLSID(Self *self, void *)
{
    return self->Self::GetGZCLSID();
}

// Slot 6 of the game's vtables: the destructor, then the object freed when bit 0 of the flags is set.
template <class T> c2DArray<T> *__fastcall c2DArrayAdapters<T>::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

// The destructor body alone (paint 0x801440).
template <class T> void __fastcall c2DArrayAdapters<T>::Destruct(Self *self, void *) { self->Self::~Self(); }

template struct c2DArray<float>;
template struct c2DArray<uint8_t>;
template struct c2DArray<tVertPaintInfo>;
template struct c2DArrayAdapters<float>;
template struct c2DArrayAdapters<uint8_t>;
template struct c2DArrayAdapters<tVertPaintInfo>;
} // namespace nTSWorld
