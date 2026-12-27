#include "gz/cGZPersistDBSerialRecord.h"

#include "gz/GZCOM.h"
#include "gz/cIGZString.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"

#include <cstring>
#include <iterator>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

// Ours: the compiler's tables and constructor, under C names the header, the vtable pairs and the hook table use.
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBSerialRecord_vftable=??_7cGZPersistDBSerialRecord@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBSerialRecord_record_vftable=??_7cGZPersistDBSerialRecord@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBSerialRecord_ostream_vftable=??_7cGZPersistDBSerialRecord@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBSerialRecord_istream_vftable=??_7cGZPersistDBSerialRecord@@6BcRZIStream@@@")
#pragma comment(linker, "/alternatename:_cGZPersistDBSerialRecord_Constructor=??0cGZPersistDBSerialRecord@@QAE@PBUcGZPersistResourceKey@@PAVcIGZUnknown@@I@Z")
#pragma comment(linker, "/alternatename:_cGZPersistDBSerialRecord_ConstructorNoKey=??0cGZPersistDBSerialRecord@@QAE@PAVcIGZUnknown@@I@Z")

cGZPersistDBSerialRecord::cGZPersistDBSerialRecord(const cGZPersistResourceKey *key, cIGZUnknown *child,
                                                   uint32_t skipByteSwap)
    : cGZPersistDBRecord(*key, child), cRZOStream(skipByteSwap), cRZIStream(skipByteSwap),
      mSkipByteSwap(static_cast<uint8_t>(skipByteSwap))
{
}

cGZPersistDBSerialRecord::cGZPersistDBSerialRecord(cIGZUnknown *child, uint32_t skipByteSwap)
    : cGZPersistDBRecord(cGZPersistResourceKey{}, child), cRZOStream(skipByteSwap), cRZIStream(skipByteSwap),
      mSkipByteSwap(static_cast<uint8_t>(skipByteSwap))
{
}

cGZPersistDBSerialRecord::~cGZPersistDBSerialRecord() noexcept(false) {}

// Reverses the bytes of each of count elements of width bytes (2, 4 or 8), in place.
void cGZPersistDBSerialRecord::ReverseElements(void *data, uint32_t count, uint32_t width)
{
    auto *p = static_cast<uint8_t *>(data);
    for (uint32_t e = 0; e < count; ++e) {
        uint8_t *element = p + static_cast<size_t>(e) * width;
        for (uint32_t i = 0, j = width - 1; i < j; ++i, --j) std::swap(element[i], element[j]);
    }
}

bool cGZPersistDBSerialRecord::QueryInterface(uint32_t riid, void **ppvObj)
{
    switch (riid) {
    case kIdIStream: *ppvObj = static_cast<cRZIStream *>(this); break;
    case kIdOStream: *ppvObj = static_cast<cRZOStream *>(this); break;
    case kIdSerial: *ppvObj = static_cast<cIGZPersistDBSerialRecord *>(this); break;
    case kIdRecord:
    case kIdFirst: {
        // The record face is handed out and AddRef is asked of it (its own table's slot 1).
        cGZPersistDBRecord *record = this;
        *ppvObj = record;
        record->AddRef();
        return true;
    }
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cGZPersistDBSerialRecord::AddRef()
{
    return ++cGZPersistDBRecord::mRefCount; // the record face's count (the stream faces have their own)
}

// The last reference deletes through the record's virtual destructor (the +4 face's slot 19).
uint32_t cGZPersistDBSerialRecord::Release()
{
    return cGZPersistDBRecord::Release();
}

cIGZPersistDBRecord *cGZPersistDBSerialRecord::AsPersistDBRecord()
{
    return this;
}

uint32_t cGZPersistDBSerialRecord::ReadBytes(void *buffer, uint32_t size)
{
    return GetFieldVoid(buffer, size);
}

uint32_t cGZPersistDBSerialRecord::WriteBytes(const void *data, uint32_t size)
{
    return SetFieldVoid(data, size);
}

bool cGZPersistDBSerialRecord::GetFieldUint8Array(uint8_t *dst, uint32_t count)
{
    return GetFieldVoid(dst, count);
}

bool cGZPersistDBSerialRecord::GetFieldUint8(uint8_t *dst)
{
    return GetFieldVoid(dst, 1);
}

bool cGZPersistDBSerialRecord::GetFieldSint8Array(int8_t *dst, uint32_t count)
{
    return cGZPersistDBSerialRecord::GetFieldUint8Array(reinterpret_cast<uint8_t *>(dst), count);
}

bool cGZPersistDBSerialRecord::GetFieldSint8(int8_t *dst)
{
    return cGZPersistDBSerialRecord::GetFieldUint8(reinterpret_cast<uint8_t *>(dst));
}

bool cGZPersistDBSerialRecord::GetFieldUint16Array(uint16_t *dst, uint32_t count)
{
    bool ok = GetFieldVoid(dst, count * 2);
    if (mSkipByteSwap == 0) ReverseElements(dst, count, 2);
    return ok;
}

bool cGZPersistDBSerialRecord::GetFieldUint16(uint16_t *dst)
{
    bool ok = GetFieldVoid(dst, 2);
    if (mSkipByteSwap == 0) ReverseElements(dst, 1, 2);
    return ok;
}

bool cGZPersistDBSerialRecord::GetFieldSint16Array(int16_t *dst, uint32_t count)
{
    return cGZPersistDBSerialRecord::GetFieldUint16Array(reinterpret_cast<uint16_t *>(dst), count);
}

bool cGZPersistDBSerialRecord::GetFieldSint16(int16_t *dst)
{
    return cGZPersistDBSerialRecord::GetFieldUint16(reinterpret_cast<uint16_t *>(dst));
}

bool cGZPersistDBSerialRecord::GetFieldUint32Array(uint32_t *dst, uint32_t count)
{
    bool ok = GetFieldVoid(dst, count * 4);
    if (mSkipByteSwap == 0) ReverseElements(dst, count, 4);
    return ok;
}

bool cGZPersistDBSerialRecord::GetFieldUint32(uint32_t *dst)
{
    bool ok = GetFieldVoid(dst, 4);
    if (mSkipByteSwap == 0) ReverseElements(dst, 1, 4);
    return ok;
}

bool cGZPersistDBSerialRecord::GetFieldSint32Array(int32_t *dst, uint32_t count)
{
    return cGZPersistDBSerialRecord::GetFieldUint32Array(reinterpret_cast<uint32_t *>(dst), count);
}

bool cGZPersistDBSerialRecord::GetFieldSint32(int32_t *dst)
{
    return cGZPersistDBSerialRecord::GetFieldUint32(reinterpret_cast<uint32_t *>(dst));
}

bool cGZPersistDBSerialRecord::GetFieldUint64Array(uint64_t *dst, uint32_t count)
{
    bool ok = GetFieldVoid(dst, count * 8);
    if (mSkipByteSwap == 0) ReverseElements(dst, count, 8);
    return ok;
}

bool cGZPersistDBSerialRecord::GetFieldUint64(uint64_t *dst)
{
    bool ok = GetFieldVoid(dst, 8);
    if (mSkipByteSwap == 0) ReverseElements(dst, 1, 8);
    return ok;
}

bool cGZPersistDBSerialRecord::GetFieldSint64Array(int64_t *dst, uint32_t count)
{
    return cGZPersistDBSerialRecord::GetFieldUint64Array(reinterpret_cast<uint64_t *>(dst), count);
}

bool cGZPersistDBSerialRecord::GetFieldSint64(int64_t *dst)
{
    return cGZPersistDBSerialRecord::GetFieldUint64(reinterpret_cast<uint64_t *>(dst));
}

bool cGZPersistDBSerialRecord::GetFieldFloat32Array(float *dst, uint32_t count)
{
    return GetFieldVoid(dst, count * 4);
}

bool cGZPersistDBSerialRecord::GetFieldFloat32(float *dst)
{
    return GetFieldVoid(dst, 4);
}

bool cGZPersistDBSerialRecord::GetFieldFloat64Array(double *dst, uint32_t count)
{
    return GetFieldVoid(dst, count * 8);
}

bool cGZPersistDBSerialRecord::GetFieldFloat64(double *dst)
{
    return GetFieldVoid(dst, 8);
}

// Each part through a temporary, so a failed read leaves the key's part as it was; the key's fourth dword is not read.
bool cGZPersistDBSerialRecord::GetFieldResKey(cGZPersistResourceKey *dst)
{
    uint32_t value = 0;
    if (!GetFieldUint32(&value)) return false;
    dst->type = value;
    if (!GetFieldUint32(&value)) return false;
    dst->group = value;
    if (!GetFieldUint32(&value)) return false;
    dst->instance = value;
    return true;
}

// Copies count elements of width bytes (2, 4 or 8) into a buffer, reverses each element and writes the buffer. Counts
// up to 0x100 use a stack buffer; larger counts a heap block, freed after the write whether or not the write succeeded.
// The write is made even for a zero count.
bool cGZPersistDBSerialRecord::WriteSwapped(const void *src, uint32_t count, uint32_t width)
{
    // The size is computed wide: a product past 4 GB asks for 0xffffffff bytes, as the original's saturating new does,
    // and that request throws before anything is copied, so `bytes` is only used when it is exact.
    const uint64_t total = static_cast<uint64_t>(count) * width;
    const uint32_t bytes = static_cast<uint32_t>(total);
    uint8_t stackBuf[0x100 * 8];
    uint8_t *heap = nullptr;
    if (count > 0x100) {
        const uint32_t size = total > 0xffffffffu ? 0xffffffffu : bytes;
        heap = static_cast<uint8_t *>(::operator new(size));
    }
    uint8_t *buf = heap ? heap : stackBuf;
    std::memcpy(buf, src, bytes);
    ReverseElements(buf, count, width);
    bool ok = SetFieldVoid(buf, bytes);
    if (heap) ::operator delete(heap);
    return ok;
}

bool cGZPersistDBSerialRecord::SetFieldUint8Array(const uint8_t *src, uint32_t count)
{
    return SetFieldVoid(src, count);
}

bool cGZPersistDBSerialRecord::SetFieldUint8(uint8_t value)
{
    return SetFieldVoid(&value, 1);
}

bool cGZPersistDBSerialRecord::SetFieldSint8Array(const int8_t *src, uint32_t count)
{
    return cGZPersistDBSerialRecord::SetFieldUint8Array(reinterpret_cast<const uint8_t *>(src), count);
}

bool cGZPersistDBSerialRecord::SetFieldSint8(int8_t value)
{
    return cGZPersistDBSerialRecord::SetFieldUint8(static_cast<uint8_t>(value));
}

bool cGZPersistDBSerialRecord::SetFieldUint16Array(const uint16_t *src, uint32_t count)
{
    if (mSkipByteSwap != 0) return SetFieldVoid(src, count * 2);
    return WriteSwapped(src, count, 2);
}

bool cGZPersistDBSerialRecord::SetFieldUint16(uint16_t value)
{
    if (mSkipByteSwap == 0) ReverseElements(&value, 1, 2);
    return SetFieldVoid(&value, 2);
}

bool cGZPersistDBSerialRecord::SetFieldSint16Array(const int16_t *src, uint32_t count)
{
    return cGZPersistDBSerialRecord::SetFieldUint16Array(reinterpret_cast<const uint16_t *>(src), count);
}

bool cGZPersistDBSerialRecord::SetFieldSint16(int16_t value)
{
    uint16_t bits = static_cast<uint16_t>(value);
    if (mSkipByteSwap == 0) ReverseElements(&bits, 1, 2);
    return SetFieldVoid(&bits, 2);
}

bool cGZPersistDBSerialRecord::SetFieldUint32Array(const uint32_t *src, uint32_t count)
{
    if (mSkipByteSwap != 0) return SetFieldVoid(src, count * 4);
    return WriteSwapped(src, count, 4);
}

bool cGZPersistDBSerialRecord::SetFieldUint32(uint32_t value)
{
    if (mSkipByteSwap == 0) ReverseElements(&value, 1, 4);
    return SetFieldVoid(&value, 4);
}

bool cGZPersistDBSerialRecord::SetFieldSint32Array(const int32_t *src, uint32_t count)
{
    return cGZPersistDBSerialRecord::SetFieldUint32Array(reinterpret_cast<const uint32_t *>(src), count);
}

bool cGZPersistDBSerialRecord::SetFieldSint32(int32_t value)
{
    return cGZPersistDBSerialRecord::SetFieldUint32(static_cast<uint32_t>(value));
}

bool cGZPersistDBSerialRecord::SetFieldUint64Array(const uint64_t *src, uint32_t count)
{
    if (mSkipByteSwap != 0) return SetFieldVoid(src, count * 8);
    return WriteSwapped(src, count, 8);
}

bool cGZPersistDBSerialRecord::SetFieldUint64(uint64_t value)
{
    if (mSkipByteSwap == 0) ReverseElements(&value, 1, 8);
    return SetFieldVoid(&value, 8);
}

bool cGZPersistDBSerialRecord::SetFieldSint64Array(const int64_t *src, uint32_t count)
{
    return cGZPersistDBSerialRecord::SetFieldUint64Array(reinterpret_cast<const uint64_t *>(src), count);
}

// Same bytes as SetFieldUint64: the original builds the 8-byte value in a stack buffer, byte-reversed unless the flag is
// set, and writes it through slot 51.
bool cGZPersistDBSerialRecord::SetFieldSint64(int64_t value)
{
    return cGZPersistDBSerialRecord::SetFieldUint64(static_cast<uint64_t>(value));
}

bool cGZPersistDBSerialRecord::SetFieldFloat32Array(const float *src, uint32_t count)
{
    return SetFieldVoid(src, count * 4);
}

bool cGZPersistDBSerialRecord::SetFieldFloat32(float value)
{
    return SetFieldVoid(&value, 4);
}

bool cGZPersistDBSerialRecord::SetFieldFloat64Array(const double *src, uint32_t count)
{
    return SetFieldVoid(src, count * 8);
}

bool cGZPersistDBSerialRecord::SetFieldFloat64(double value)
{
    return SetFieldVoid(&value, 8);
}

bool cGZPersistDBSerialRecord::SetFieldResKey(const cGZPersistResourceKey *key)
{
    if (!SetFieldUint32(key->type)) return false;
    if (!SetFieldUint32(key->group)) return false;
    return SetFieldUint32(key->instance);
}

// Strlen, then the length as a Uint32 single (through the table). If that fails, nothing more happens. Otherwise Data and
// a raw write of the length in bytes, not byte-swapped.
bool cGZPersistDBSerialRecord::SetFieldString(const cIGZString *value)
{
    const uint32_t length = value->Strlen();
    if (!SetFieldUint32(length)) return false;
    return SetFieldVoid(value->Data(), length);
}

bool cGZPersistDBSerialRecord::SeekAbsolute(uint32_t)
{
    return false;
}

bool cGZPersistDBSerialRecord::SeekRelative(int32_t)
{
    return false;
}

bool cGZPersistDBSerialRecord::GetFieldBlob(void *dst, uint32_t size, uint32_t count)
{
    return GetFieldVoid(dst, size * count);
}

bool cGZPersistDBSerialRecord::SetFieldBlob(const void *src, uint32_t size, uint32_t count)
{
    return SetFieldVoid(src, size * count);
}

cIGZOStream *cGZPersistDBSerialRecord::SetFieldStringThenOStream(const cIGZString *value)
{
    // ORIGINAL-BUG: the write's result is dropped and this stream's GetError is always 0, so a caller chaining on the
    // returned stream cannot tell that the string was not written.
    SetFieldString(value);
    return &static_cast<cRZOStream &>(*this);
}

cIGZOStream *cGZPersistDBSerialRecord::GetOStream(uint32_t)
{
    return &static_cast<cRZOStream &>(*this); // never null: the face of a live object
}

cIGZIStream *cGZPersistDBSerialRecord::GetFieldStringThenIStream(cIGZString *dst)
{
    // ORIGINAL-BUG: the read's result is dropped and this stream's GetError is always 0, so a caller chaining on the
    // returned stream cannot tell that *dst was not filled.
    GetFieldString(dst);
    return &static_cast<cRZIStream &>(*this);
}

uint32_t cGZPersistDBSerialRecord::Flush()
{
    return 0;
}

// The original builds the cRZString from the text, writes it and destroys it.
uint8_t cGZPersistDBSerialRecord::SetRZCharStr(const char *text)
{
    cRZString str(text);
    return SetFieldString(&str);
}

uint32_t cGZPersistDBSerialRecord::SetGZStr(const cIGZString *text)
{
    return SetFieldString(text);
}

uint32_t cGZPersistDBSerialRecord::SetVoid(const void *data, uint32_t size)
{
    return SetFieldVoid(data, size);
}

uint32_t cGZPersistDBSerialRecord::GetError()
{
    return 0;
}

uint32_t cGZPersistDBSerialRecord::Skip(uint32_t count)
{
    return SeekRelative(static_cast<int32_t>(count));
}

uint8_t cGZPersistDBSerialRecord::GetRZCharStr(char *, uint32_t)
{
    return 0;
}

uint8_t cGZPersistDBSerialRecord::GetGZStr(cIGZString *text)
{
    return GetFieldString(text);
}

uint32_t cGZPersistDBSerialRecord::GetVoid(void *data, uint32_t size)
{
    return GetFieldVoid(data, size);
}

// Slot 24, 0x99bec0. Three encodings, told apart by the first dword (read as a Uint32, so byte-swapped unless the flag is
// set): a counted string (top byte 0: bytes, or when the second byte is 0 UTF-16 units; 0x10: UTF-16 units), a 7-bit
// varint length plus bytes, or text (the whole record as raw bytes). A header that cannot be read falls back to reading
// bytes until a read fails.
bool cGZPersistDBSerialRecord::GetFieldString(cIGZString *dst)
{
    uint8_t c = 0;
    uint32_t header = 0;
    if (!GetFieldUint32(&header)) {
        SeekAbsolute(0);
        dst->Resize(0);
        while (GetFieldUint8(&c)) dst->Append(reinterpret_cast<const char *>(&c), 1);
        return true;
    }
    const uint32_t encoding = header >> 24;
    if (encoding != 0 && encoding != 0x10) {
        if ((header & 0xff) >= 0x20 && (header & 0xff00) >= 0x2000) {
            // Looks like text: read the whole record again, one byte at a time.
            uint32_t remaining = GetSize(); // the total size, not what is left
            SeekRelative(-4);
            dst->Resize(0);
            // ORIGINAL-BUG: the read's result is ignored, so a failed read appends the previous byte again.
            while (remaining != 0) {
                GetFieldUint8(&c);
                dst->Append(reinterpret_cast<const char *>(&c), 1);
                --remaining;
            }
            return true;
        }
        // A varint length (7 bits per byte, at most 5 bytes), then that many bytes.
        SeekRelative(-4);
        uint32_t length = 0, shift = 0, bytesRead = 0;
        bool ok = true;
        c = 0x80;
        while (c & 0x80) {
            if (!ok) return false;
            ok = GetFieldUint8(&c);
            ++bytesRead;
            length |= static_cast<uint32_t>(c & 0x7f) << shift;
            shift += 7;
            if (bytesRead >= 5) break;
        }
        if (!ok) return false;
        // ORIGINAL-BUG: the length is not range-checked; a corrupt record asks for a block of up to 4 GB. Ours fails the
        // read when that block cannot be had (the original would go on with a null block).
        uint8_t *text = new (std::nothrow) uint8_t[length];
        if (!text) return false;
        ok = GetFieldVoid(text, length);
        if (ok) dst->FromChar(reinterpret_cast<const char *>(text), length);
        delete[] text;
        return ok;
    }
    const uint32_t count = header & 0xffffff;
    if (count > SerialRecordField::kMaxCountedStringUnits) return false;
    const uint32_t bytes = encoding == 0x10 ? count * 2 : count;
    // Zero-filled: the encoding-0 UTF-16 path below takes units past the bytes it read (ORIGINAL-BUG there).
    alignas(8) uint8_t stackBuffer[SerialRecordField::kStringStackBytes] = {};
    uint8_t *heap = bytes > SerialRecordField::kStringStackBytes ? new uint8_t[bytes]() : nullptr;
    uint8_t *buffer = heap ? heap : stackBuffer;
    bool ok = true;
    if (bytes != 0) ok = GetFieldVoid(buffer, bytes);
    if (ok) {
        if ((bytes < 2 || buffer[1] != 0) && encoding != 0x10) {
            dst->FromChar(reinterpret_cast<const char *>(buffer), count);
        } else {
            // UTF-16: `count` units (a header with encoding 0 and a zero second byte is taken as UTF-16 too).
            // ORIGINAL-BUG: for encoding 0 only `count` bytes were read, but `count` units (2 * count bytes) are taken, so
            // the units past the data are whatever the buffer held before. The original reads on past the buffer itself
            // (the rest of its frame, or past the heap block); ours stops at the buffer's end and reads zeros past the
            // data, so those units are deterministic where the original's are garbage.
            const uint32_t capacity = heap ? bytes : SerialRecordField::kStringStackBytes;
            const uint32_t units = count < capacity / 2 ? count : capacity / 2;
            std::u16string wide(units, char16_t{});
            std::memcpy(wide.data(), buffer, units * sizeof(char16_t));
            if (mSkipByteSwap == 0) {
                for (char16_t &unit : wide) {
                    const uint16_t bits = static_cast<uint16_t>(unit);
                    unit = static_cast<char16_t>((bits >> 8) | (bits << 8));
                }
            }
            ConvertBytesToString(wide.c_str(), static_cast<uint32_t>(wide.size()), 0x10, dst);
        }
    }
    delete[] heap;
    return ok;
}

namespace {

using Fields = cIGZPersistDBSerialRecord;

// One scalar case of GetFieldVariant: read a T, hand it to the variant's setter. False when the read fails (nothing set).
template <class T, class V, bool (Fields::*Read)(T *), void (cIGZVariant::*Set)(V)>
bool ReadScalar(Fields &fields, cIGZVariant &variant)
{
    T value{};
    if (!(fields.*Read)(&value)) return false;
    (variant.*Set)(static_cast<V>(value));
    return true;
}

// One array case of GetFieldVariant: the count, up to 0x80 elements on the stack or a new[] block, the counted read into
// it (its result kept), the variant's array setter whatever the read returned (a short read passes whatever the buffer
// holds), then delete[]. The result is the read's.
template <class T, class V, bool (Fields::*Read)(T *, uint32_t), void (cIGZVariant::*Set)(const V *, uint32_t)>
bool ReadArray(Fields &fields, cIGZVariant &variant)
{
    uint32_t count = 0;
    if (!fields.GetFieldUint32(&count)) return false;
    // The untyped (void) array reads bytes.
    using Element = std::conditional_t<std::is_void_v<T>, uint8_t, T>;
    Element stackBuffer[SerialRecordField::kArrayStackElements] = {};
    std::unique_ptr<Element[]> heap;
    if (count > SerialRecordField::kArrayStackElements) {
        // The original's array new saturates its byte size; a count whose size would pass 4 GB asks for an element count
        // no allocation can meet, so it throws as the original's 0xffffffff-byte request does.
        constexpr uint32_t kMaxCount = 0xffffffffu / sizeof(Element);
        heap.reset(new Element[count > kMaxCount ? 0xffffffffu : count]());
    }
    Element *buffer = heap ? heap.get() : stackBuffer;
    const bool ok = (fields.*Read)(buffer, count);
    // ORIGINAL-BUG: the setter runs even when the read failed. The variant is released on that path, so only its
    // allocation is wasted. A short read hands it whatever the buffer holds past the data: uninitialised in the
    // original; ours zeroes both buffers, so the setter never sees uninitialised bytes.
    // The char case reads its bytes as uint8_t; the setter takes them as char.
    (variant.*Set)(static_cast<const V *>(static_cast<const void *>(buffer)), count);
    return ok;
}

// One array case of SetFieldVariant: the count (as a Uint32), then the elements through the counted writer.
template <class T, class V, bool (Fields::*Write)(const T *, uint32_t), V *(cIGZVariant::*Get)()>
bool WriteArray(Fields &fields, cIGZVariant &variant)
{
    const uint32_t count = variant.GetCount();
    if (!fields.SetFieldUint32(count)) return false;
    const void *data = (variant.*Get)();
    return (fields.*Write)(static_cast<const T *>(data), count);
}

} // namespace

// Slot 26, 0x99c280. Reads a field code, builds a cRZVariant (a reference added) and fills it from the value that
// follows; *out is written only on success, otherwise the variant is released and the result is false.
bool cGZPersistDBSerialRecord::GetFieldVariant(cRZVariant **out)
{
    using namespace SerialRecordField;
    uint32_t code = 0;
    if (!GetFieldUint32(&code)) return false;
    cRZVariant *result = new cRZVariant;
    cIGZVariant &variant = *result;
    variant.AddRef();
    Fields &fields = *this;
    bool ok = false;
    switch (code) {
    case kEmpty:
        *out = result;
        return true;
    case kUint8: ok = ReadScalar<uint8_t, uint8_t, &Fields::GetFieldUint8, &cIGZVariant::SetValUint8>(fields, variant); break;
    case kUint16: ok = ReadScalar<uint16_t, uint16_t, &Fields::GetFieldUint16, &cIGZVariant::SetValUint16>(fields, variant); break;
    case kUint32: ok = ReadScalar<uint32_t, uint32_t, &Fields::GetFieldUint32, &cIGZVariant::SetValUint32>(fields, variant); break;
    case kUint64: ok = ReadScalar<uint64_t, uint64_t, &Fields::GetFieldUint64, &cIGZVariant::SetValUint64>(fields, variant); break;
    case kSint8: ok = ReadScalar<int8_t, int8_t, &Fields::GetFieldSint8, &cIGZVariant::SetValSint8>(fields, variant); break;
    case kSint16: ok = ReadScalar<int16_t, int16_t, &Fields::GetFieldSint16, &cIGZVariant::SetValSint16>(fields, variant); break;
    case kSint32: ok = ReadScalar<int32_t, int32_t, &Fields::GetFieldSint32, &cIGZVariant::SetValSint32>(fields, variant); break;
    case kSint64: ok = ReadScalar<int64_t, int64_t, &Fields::GetFieldSint64, &cIGZVariant::SetValSint64>(fields, variant); break;
    case kFloat32: ok = ReadScalar<float, float, &Fields::GetFieldFloat32, &cIGZVariant::SetValFloat32>(fields, variant); break;
    case kFloat64: ok = ReadScalar<double, double, &Fields::GetFieldFloat64, &cIGZVariant::SetValFloat64>(fields, variant); break;
    case kBool: {
        uint8_t flag;
        ok = GetFieldUint8(&flag);
        if (ok) variant.SetValBool(flag != 0);
        break;
    }
    case kRZChar: ok = ReadScalar<uint8_t, char, &Fields::GetFieldUint8, &cIGZVariant::SetValRZChar>(fields, variant); break;
    case kArray: ok = ReadArray<void, void, &Fields::GetFieldVoid, &cIGZVariant::SetVoidArray>(fields, variant); break;
    case kArray | kUint8: ok = ReadArray<uint8_t, uint8_t, &Fields::GetFieldUint8Array, &cIGZVariant::SetUint8Array>(fields, variant); break;
    case kArray | kUint16: ok = ReadArray<uint16_t, uint16_t, &Fields::GetFieldUint16Array, &cIGZVariant::SetUint16Array>(fields, variant); break;
    case kArray | kUint32: ok = ReadArray<uint32_t, uint32_t, &Fields::GetFieldUint32Array, &cIGZVariant::SetUint32Array>(fields, variant); break;
    case kArray | kUint64: ok = ReadArray<uint64_t, uint64_t, &Fields::GetFieldUint64Array, &cIGZVariant::SetUint64Array>(fields, variant); break;
    case kArray | kSint8: ok = ReadArray<int8_t, int8_t, &Fields::GetFieldSint8Array, &cIGZVariant::SetSint8Array>(fields, variant); break;
    case kArray | kSint16: ok = ReadArray<int16_t, int16_t, &Fields::GetFieldSint16Array, &cIGZVariant::SetSint16Array>(fields, variant); break;
    case kArray | kSint32: ok = ReadArray<int32_t, int32_t, &Fields::GetFieldSint32Array, &cIGZVariant::SetSint32Array>(fields, variant); break;
    case kArray | kSint64: ok = ReadArray<int64_t, int64_t, &Fields::GetFieldSint64Array, &cIGZVariant::SetSint64Array>(fields, variant); break;
    case kArray | kFloat32: ok = ReadArray<float, float, &Fields::GetFieldFloat32Array, &cIGZVariant::SetFloat32Array>(fields, variant); break;
    case kArray | kFloat64: ok = ReadArray<double, double, &Fields::GetFieldFloat64Array, &cIGZVariant::SetFloat64Array>(fields, variant); break;
    case kArray | kBool: ok = ReadArray<uint8_t, uint8_t, &Fields::GetFieldUint8Array, &cIGZVariant::SetBoolArray>(fields, variant); break;
    case kArray | kRZUnicodeChar: ok = ReadArray<uint16_t, uint16_t, &Fields::GetFieldUint16Array, &cIGZVariant::SetRZUnicodeCharArray>(fields, variant); break;
    case kArray | kChar: ok = ReadArray<uint8_t, char, &Fields::GetFieldUint8Array, &cIGZVariant::SetCharArray>(fields, variant); break;
    case kArray | kRZChar: {
        cRZString text;
        ok = GetFieldString(&text);
        variant.SetRZCharArray(text.Data(), text.Strlen());
        break;
    }
    default: break; // 0xd..0x7fff, 0x800d..0x800f and above 0x8011: unsupported
    }
    if (!ok) {
        variant.Release();
        return false;
    }
    *out = result;
    return true;
}

// Slot 50, 0x99d660. Writes the field code from the type table (as a Uint32), then the value. A tag the table maps to a
// code with no writer (0xd..0xf, 0x12, 0x13) leaves the code written and returns false.
bool cGZPersistDBSerialRecord::SetFieldVariant(const cRZVariant *value)
{
    using namespace SerialRecordField;
    // The variant's getters are called on the caller's variant as the original does (its getters are not const there).
    cIGZVariant &v = *const_cast<cRZVariant *>(value);
    Fields &fields = *this;
    const uint32_t tag = v.GetType();
    // The original indexes the 20-entry table with any tag, reading past it for 0x14 and above (no variant type has such
    // a tag). Ours refuses those before writing anything.
    const uint32_t index = tag & 0x7fff;
    const auto &table = VariantTypeToFieldCode();
    if (index >= std::size(table)) return false;
    uint32_t code = table[index];
    if (tag & 0x8000) code |= 0x8000;
    if (!SetFieldUint32(code)) return false;
    switch (code) {
    case kEmpty: return true;
    case kUint8: return SetFieldUint8(v.AsUint8());
    case kUint16: return SetFieldUint16(v.AsUint16());
    case kUint32: return SetFieldUint32(v.AsUint32());
    case kUint64: return SetFieldUint64(v.AsUint64());
    case kSint8: return SetFieldSint8(v.AsSint8());
    case kSint16: return SetFieldSint16(v.AsSint16());
    case kSint32: return SetFieldSint32(v.AsSint32());
    case kSint64: return SetFieldSint64(v.AsSint64());
    case kFloat32: return SetFieldFloat32(v.AsFloat32());
    case kFloat64: return SetFieldFloat64(v.AsFloat64());
    case kBool: return SetFieldUint8(v.AsBool());
    case kRZChar:
    case kChar: return SetFieldUint8(static_cast<uint8_t>(v.AsRZChar()));
    case kRZUnicodeChar: return SetFieldUint16(v.AsRZUnicodeChar());
    case kArray: {
        // GetCount twice (the count, then again for the buffer's size), the void buffer through the raw writer.
        const uint32_t count = v.GetCount();
        if (!SetFieldUint32(count)) return false;
        const uint32_t size = v.GetCount();
        return SetFieldVoid(v.GetVoidArray(), size);
    }
    case kArray | kUint8: return WriteArray<uint8_t, uint8_t, &Fields::SetFieldUint8Array, &cIGZVariant::GetUint8Array>(fields, v);
    case kArray | kUint16: return WriteArray<uint16_t, uint16_t, &Fields::SetFieldUint16Array, &cIGZVariant::GetUint16Array>(fields, v);
    case kArray | kUint32: return WriteArray<uint32_t, uint32_t, &Fields::SetFieldUint32Array, &cIGZVariant::GetUint32Array>(fields, v);
    case kArray | kUint64: return WriteArray<uint64_t, uint64_t, &Fields::SetFieldUint64Array, &cIGZVariant::GetUint64Array>(fields, v);
    case kArray | kSint8: return WriteArray<int8_t, int8_t, &Fields::SetFieldSint8Array, &cIGZVariant::GetSint8Array>(fields, v);
    case kArray | kSint16: return WriteArray<int16_t, int16_t, &Fields::SetFieldSint16Array, &cIGZVariant::GetSint16Array>(fields, v);
    case kArray | kSint32: return WriteArray<int32_t, int32_t, &Fields::SetFieldSint32Array, &cIGZVariant::GetSint32Array>(fields, v);
    case kArray | kSint64: return WriteArray<int64_t, int64_t, &Fields::SetFieldSint64Array, &cIGZVariant::GetSint64Array>(fields, v);
    case kArray | kFloat32: return WriteArray<float, float, &Fields::SetFieldFloat32Array, &cIGZVariant::GetFloat32Array>(fields, v);
    case kArray | kFloat64: return WriteArray<double, double, &Fields::SetFieldFloat64Array, &cIGZVariant::GetFloat64Array>(fields, v);
    case kArray | kBool: return WriteArray<void, uint8_t, &Fields::SetFieldVoid, &cIGZVariant::GetBoolArray>(fields, v);
    case kArray | kRZUnicodeChar: return WriteArray<uint16_t, uint16_t, &Fields::SetFieldUint16Array, &cIGZVariant::GetRZUnicodeCharArray>(fields, v);
    case kArray | kChar: return WriteArray<uint8_t, char, &Fields::SetFieldUint8Array, &cIGZVariant::GetCharArray>(fields, v);
    case kArray | kRZChar: {
        // A cRZString built from the (pointer, count) pair; SetFieldString writes its own length.
        const uint32_t count = v.GetCount();
        cRZString text(v.GetRZCharArray(), count);
        return SetFieldString(&text);
    }
    default: return false; // codes with no writer; the code itself has been written
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The adapters: qualified calls, so each runs our body on the object it is given.

using A = cGZPersistDBSerialRecordAdapters;
using S = cGZPersistDBSerialRecord;

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj)
{
    [[msvc::forceinline_calls]] return self->S::QueryInterface(riid, ppvObj);
}

uint32_t __fastcall A::AddRef(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->S::AddRef();
}

uint32_t __fastcall A::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->S::Release();
}

bool __fastcall A::GetFieldUint8Array(Self *self, void *, uint8_t *dst, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldUint8Array(dst, count);
}

bool __fastcall A::GetFieldUint8(Self *self, void *, uint8_t *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldUint8(dst);
}

bool __fastcall A::GetFieldUint16Array(Self *self, void *, uint16_t *dst, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldUint16Array(dst, count);
}

bool __fastcall A::GetFieldUint16(Self *self, void *, uint16_t *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldUint16(dst);
}

bool __fastcall A::GetFieldUint32Array(Self *self, void *, uint32_t *dst, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldUint32Array(dst, count);
}

bool __fastcall A::GetFieldUint32(Self *self, void *, uint32_t *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldUint32(dst);
}

bool __fastcall A::GetFieldUint64Array(Self *self, void *, uint64_t *dst, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldUint64Array(dst, count);
}

bool __fastcall A::GetFieldUint64(Self *self, void *, uint64_t *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldUint64(dst);
}

bool __fastcall A::GetFieldFloat32Array(Self *self, void *, float *dst, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldFloat32Array(dst, count);
}

bool __fastcall A::GetFieldFloat32(Self *self, void *, float *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldFloat32(dst);
}

bool __fastcall A::GetFieldFloat64Array(Self *self, void *, double *dst, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldFloat64Array(dst, count);
}

bool __fastcall A::GetFieldFloat64(Self *self, void *, double *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldFloat64(dst);
}

bool __fastcall A::GetFieldString(Self *self, void *, cIGZString *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldString(dst);
}

bool __fastcall A::GetFieldResKey(Self *self, void *, cGZPersistResourceKey *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldResKey(dst);
}

bool __fastcall A::GetFieldVariant(Self *self, void *, cRZVariant **out)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldVariant(out);
}

bool __fastcall A::SetFieldUint8Array(Self *self, void *, const uint8_t *src, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldUint8Array(src, count);
}

bool __fastcall A::SetFieldUint8(Self *self, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldUint8(value);
}

bool __fastcall A::SetFieldUint16Array(Self *self, void *, const uint16_t *src, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldUint16Array(src, count);
}

bool __fastcall A::SetFieldUint16(Self *self, void *, uint16_t value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldUint16(value);
}

bool __fastcall A::SetFieldSint16(Self *self, void *, int16_t value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldSint16(value);
}

bool __fastcall A::SetFieldUint32Array(Self *self, void *, const uint32_t *src, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldUint32Array(src, count);
}

bool __fastcall A::SetFieldUint32(Self *self, void *, uint32_t value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldUint32(value);
}

bool __fastcall A::SetFieldUint64Array(Self *self, void *, const uint64_t *src, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldUint64Array(src, count);
}

bool __fastcall A::SetFieldUint64(Self *self, void *, uint64_t value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldUint64(value);
}

bool __fastcall A::SetFieldSint64(Self *self, void *, int64_t value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldSint64(value);
}

bool __fastcall A::SetFieldFloat32Array(Self *self, void *, const float *src, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldFloat32Array(src, count);
}

bool __fastcall A::SetFieldFloat32(Self *self, void *, float value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldFloat32(value);
}

bool __fastcall A::SetFieldFloat64Array(Self *self, void *, const double *src, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldFloat64Array(src, count);
}

bool __fastcall A::SetFieldFloat64(Self *self, void *, double value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldFloat64(value);
}

bool __fastcall A::SetFieldString(Self *self, void *, const cIGZString *value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldString(value);
}

bool __fastcall A::SetFieldResKey(Self *self, void *, const cGZPersistResourceKey *key)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldResKey(key);
}

bool __fastcall A::SetFieldVariant(Self *self, void *, const cRZVariant *value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldVariant(value);
}

bool __fastcall A::GetFieldBlob(Self *self, void *, void *dst, uint32_t size, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldBlob(dst, size, count);
}

bool __fastcall A::SetFieldBlob(Self *self, void *, const void *src, uint32_t size, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldBlob(src, size, count);
}

cIGZOStream *__fastcall A::SetFieldStringThenOStream(Self *self, void *, const cIGZString *value)
{
    [[msvc::forceinline_calls]] return self->S::SetFieldStringThenOStream(value);
}

cIGZOStream *__fastcall A::GetOStream(Self *self, void *, uint32_t unused)
{
    [[msvc::forceinline_calls]] return self->S::GetOStream(unused);
}

cIGZIStream *__fastcall A::GetFieldStringThenIStream(Self *self, void *, cIGZString *dst)
{
    [[msvc::forceinline_calls]] return self->S::GetFieldStringThenIStream(dst);
}

S *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->S::~S();
    if (flags & 1) ::operator delete(self, sizeof(S));
    return self;
}

bool __fastcall A::QueryInterfaceRecord(cGZPersistDBRecord *face, void *, uint32_t riid, void **ppvObj)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::QueryInterface(riid, ppvObj);
}

uint32_t __fastcall A::AddRefRecord(cGZPersistDBRecord *face, void *)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::AddRef();
}

uint32_t __fastcall A::ReleaseRecord(cGZPersistDBRecord *face, void *)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::Release();
}

bool __fastcall A::QueryInterfaceOStream(cRZOStream *face, void *, uint32_t riid, void **ppvObj)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::QueryInterface(riid, ppvObj);
}

uint32_t __fastcall A::AddRefOStream(cRZOStream *face, void *)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::AddRef();
}

uint32_t __fastcall A::ReleaseOStream(cRZOStream *face, void *)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::Release();
}

uint8_t __fastcall A::SetRZCharStr(cRZOStream *face, void *, const char *text)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::SetRZCharStr(text);
}

bool __fastcall A::SetGZStr(cRZOStream *face, void *, const cIGZString *text)
{
    return static_cast<S &>(*face).SetFieldString(text);
}

bool __fastcall A::SetVoid(cRZOStream *face, void *, const void *data, uint32_t size)
{
    return static_cast<S &>(*face).SetFieldVoid(data, size);
}

bool __fastcall A::QueryInterfaceIStream(cRZIStream *face, void *, uint32_t riid, void **ppvObj)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::QueryInterface(riid, ppvObj);
}

uint32_t __fastcall A::AddRefIStream(cRZIStream *face, void *)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::AddRef();
}

uint32_t __fastcall A::ReleaseIStream(cRZIStream *face, void *)
{
    auto &self = static_cast<S &>(*face);
    [[msvc::forceinline_calls]] return self.S::Release();
}

bool __fastcall A::Skip(cRZIStream *face, void *, uint32_t count)
{
    return static_cast<S &>(*face).SeekRelative(static_cast<int32_t>(count));
}

bool __fastcall A::GetGZStr(cRZIStream *face, void *, cIGZString *text)
{
    return static_cast<S &>(*face).GetFieldString(text);
}

bool __fastcall A::GetVoid(cRZIStream *face, void *, void *data, uint32_t size)
{
    return static_cast<S &>(*face).GetFieldVoid(data, size);
}

uint8_t __fastcall A::GetErrorIStream(cRZIStream *, void *)
{
    return 0;
}
