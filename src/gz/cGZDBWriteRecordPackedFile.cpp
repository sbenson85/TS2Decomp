#include "gz/cGZDBWriteRecordPackedFile.h"

#include "gz/cIGZString.h"
#include "game/vtable.h"
#include "rz/GeneralAllocator.h"
#include "rz/PathFileOps.h"
#include "rz/RZMemory.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"

#include <cstring>
#include "ifaces/cIGZDBSegmentPackedFile.h"
#include "ifaces/cGZDBSegmentPackedFile.h"
#include "ifaces/cIGZFile.h"

#pragma comment(linker, "/alternatename:_ts2_cGZDBWriteRecordPackedFile_vftable=??_7cGZDBWriteRecordPackedFile@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBWriteRecordPackedFile_record_vftable=??_7cGZDBWriteRecordPackedFile@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBWriteRecordPackedFile_ostream_vftable=??_7cGZDBWriteRecordPackedFile@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBWriteRecordPackedFile_istream_vftable=??_7cGZDBWriteRecordPackedFile@@6BcRZIStream@@@")
#pragma comment(linker, "/alternatename:_cGZDBWriteRecordPackedFile_Constructor=??0cGZDBWriteRecordPackedFile@@QAE@IIPBUcGZPersistResourceKey@@PAXI@Z")

namespace {

// The temporary file a big record spills into (a cRZFile, still hook-shaped), called through its file interface.

// The segment behind its record-owner face (the face QueryChild and QueryInterface hand out is 4 bytes into it).
void *SegmentOf(void *face) { return face != nullptr ? static_cast<uint8_t *>(face) - 4 : nullptr; }

void ReleaseFace(void *face)
{
    if (face != nullptr) static_cast<cIGZUnknown *>(face)->Release();
}

} // namespace

// ---- Construction and destruction -----------------------------------------------------------------------------------------

cGZDBWriteRecordPackedFile::cGZDBWriteRecordPackedFile(uint32_t offset, uint32_t size, const cGZPersistResourceKey *key,
                                                       void *file, uint32_t flag)
    : cGZDBRecordPackedFile(key, file, flag, kKindMemory), mPosition(0), mSink(nullptr), mTriedFile(false)
{
    mFlags = static_cast<uint16_t>((mFlags & 0xff00) | 3); // open for reading and writing
    mBuffer.reserve(kInitialCapacity);
    if (size == 0) return;

    // A big record goes to a temporary file, copied over in chunks.
    if (size > kMemoryLimit && !mTriedFile) {
        mTriedFile = true;
        bool done = false;
        void *face = nullptr;
        if (CreateSink(mKey.type) && mChild != nullptr && mChild->QueryInterface(kIdSegment, &face)) {
            void *segment = SegmentOf(face);
            void *buffer = RZMemory::GlobalAllocator()->Malloc(kCopyChunk, 0);
            mSink->SeekToPosition(0);
            bool ok = buffer != nullptr; // the original goes on with a null chunk
            // ORIGINAL-BUG: the cursor starts at the record's offset but runs to its size, not to offset + size, so the
            // file gets the segment bytes [offset, size): a record at a nonzero offset loses its tail (all of it when
            // the offset is at least the size, which still counts as done). The buffer read below covers the record.
            uint32_t cursor = offset;
            while (cursor < size && ok) {
                uint32_t chunk = cursor + kCopyChunk <= size ? kCopyChunk : size - cursor;
                ok = As<ifaces::cIGZDBSegmentPackedFile>(segment)->ReadAt(buffer, cursor, chunk);
                if (ok) {
                    ok = mSink->Write(buffer, chunk);
                    cursor += chunk;
                }
            }
            if (ok) mSink->SeekToPosition(mPosition);
            if (buffer != nullptr) RZMemory::GlobalAllocator()->Free(buffer);
            ReleaseFace(face);
            done = ok;
        }
        if (!done) DropSink();
    }

    void *face = nullptr;
    if (mSink == nullptr && mChild != nullptr && mChild->QueryInterface(kIdSegment, &face)) {
        mBuffer.resize(size);
        As<ifaces::cGZDBSegmentPackedFile>(SegmentOf(face))->ReadAt(mBuffer.data(), offset, size);
        ReleaseFace(face);
    }
}

cGZDBWriteRecordPackedFile::cGZDBWriteRecordPackedFile(const void *bytes, uint32_t length, const cGZPersistResourceKey *key,
                                                       void *file, uint32_t flag)
    : cGZDBRecordPackedFile(key, file, flag, kKindMemory), mPosition(0), mSink(nullptr), mTriedFile(false)
{
    mFlags = static_cast<uint16_t>((mFlags & 0xff00) | 3);
    if (length != 0) mBuffer.resize(length);
    std::memcpy(mBuffer.data(), bytes, length);
}

cGZDBWriteRecordPackedFile::~cGZDBWriteRecordPackedFile() noexcept(false) { DropSink(); }

// ---- The temporary file ---------------------------------------------------------------------------------------------------

bool cGZDBWriteRecordPackedFile::CreateSink(uint32_t keyType)
{
    cRZString name;
    name.Sprintf("Record_%08x_", keyType);
    bool opened = false;
    if (MakeTempFile(name.AsInterface(), nullptr)) {
        mSink = new cRZFile(*name.AsInterface());
        opened = mSink->Open(3, 3, 1);
    }
    return opened;
}

void cGZDBWriteRecordPackedFile::DropSink()
{
    if (mSink == nullptr) return;
    if (mSink->IsOpen()) {
        mSink->Close();
        PathDelete(mSink->GetPath());
    }
    delete mSink;
    mSink = nullptr;
}

// ---- Slots ----------------------------------------------------------------------------------------------------------------

bool cGZDBWriteRecordPackedFile::GetFieldVoid(void *out, uint32_t size)
{
    if (GetAccessFlags() == 0) return false;
    if (mSink != nullptr) return mSink->Read(out, size);
    // The original compares position + size with the buffer size in 32 bits, so a position just below 4 GB wraps the sum
    // and passes, reading before the buffer. Ours compares without the wrap.
    const uint32_t available = static_cast<uint32_t>(mBuffer.size());
    if (size > available || mPosition > available - size) return false;
    std::memcpy(out, mBuffer.data() + mPosition, size);
    mPosition += size;
    return true;
}

bool cGZDBWriteRecordPackedFile::SetFieldVoid(const void *src, uint32_t n)
{
    if (GetAccessFlags() == 0) return false;
    if (mSink != nullptr) return mSink->Write(const_cast<void *>(src), n);

    // The original's end of the write wraps past 4 GB (and the buffer then grows short of it); ours refuses such a write.
    if (n > UINT32_MAX - mPosition) return false;

    bool result = false;
    // A signed comparison here (the constructor's is unsigned).
    if (static_cast<int32_t>(mPosition + n) >= static_cast<int32_t>(kMemoryLimit) && !mTriedFile) {
        mTriedFile = true;
        if (CreateSink(GetKey().type)) {
            mSink->SeekToPosition(0);
            mSink->SetLength(0);
            if (mSink->Write(mBuffer.data(), static_cast<uint32_t>(mBuffer.size()))) {
                // ORIGINAL-BUG: these bytes go after the whole buffer, not at the position (a write after a seek back
                // appends instead of overwriting), and the answer is true even when this write fails. The position is
                // the sink's from here on, so the zeroed mPosition is never read while the sink lives.
                mSink->Write(const_cast<void *>(src), n);
                mBuffer.resize(0);
                mPosition = 0;
                result = true;
            }
        }
        if (!result && mSink != nullptr) {
            // Unlike the destructor's, this clean-up deletes the file whether or not the sink reports itself open.
            if (mSink->IsOpen()) mSink->Close();
            PathDelete(mSink->GetPath());
            delete mSink;
            mSink = nullptr;
        }
    }
    if (mSink != nullptr) return result;

    uint32_t size = static_cast<uint32_t>(mBuffer.size());
    if (mPosition == size && n < kSmallWrite) {
        const char *bytes = static_cast<const char *>(src);
        for (uint32_t i = 0; i < n; ++i) mBuffer.push_back(bytes[i]);
        mPosition += n;
        return true;
    }
    if (mPosition + n > size) mBuffer.resize(mPosition + n);
    std::memcpy(mBuffer.data() + mPosition, src, n);
    mPosition += n;
    return true;
}

uint32_t cGZDBWriteRecordPackedFile::GetSize()
{
    if (GetAccessFlags() == 0) return 0;
    if (mSink != nullptr) return mSink->Length();
    return static_cast<uint32_t>(mBuffer.size());
}

bool cGZDBWriteRecordPackedFile::SetSize(uint32_t size)
{
    if (GetAccessFlags() == 0) return false;
    if (mSink != nullptr) return mSink->SetLength(size);
    mBuffer.resize(size);
    return true;
}

uint32_t cGZDBWriteRecordPackedFile::GetPosition()
{
    if (GetAccessFlags() == 0) return 0;
    if (mSink != nullptr) return static_cast<uint32_t>(mSink->Position());
    return mPosition;
}

bool cGZDBWriteRecordPackedFile::SeekAbsolute(uint32_t position)
{
    if (GetAccessFlags() == 0) return false;
    if (mSink != nullptr) {
        // The sink answers with the position it now holds; the original compares the whole eax with the argument.
        return static_cast<uint32_t>(mSink->SeekToPosition(static_cast<int32_t>(position))) == position;
    }
    mPosition = position;
    return true;
}

bool cGZDBWriteRecordPackedFile::SeekRelative(int32_t offset)
{
    // Both calls go through the vtable, and the sum is 64-bit: a negative one fails.
    int64_t target = static_cast<int64_t>(GetPosition()) + offset;
    if (target < 0) return false;
    return SeekAbsolute(static_cast<uint32_t>(target));
}

void cGZDBWriteRecordPackedFile::Invalidate()
{
    SetAccessFlags(0);
    SetChild(nullptr);
    DropSink();
    mBuffer.clear();
    mTriedFile = false;
    mPosition = 0;
}

bool cGZDBWriteRecordPackedFile::FlushToSegment(uint32_t offset, uint32_t size)
{
    if (GetAccessFlags() == 0) return false;
    void *face = nullptr;
    if (!QueryChild(kIdSegment, &face)) return false;
    void *segment = SegmentOf(face);
    bool ok;
    if (mSink != nullptr) {
        uint32_t saved = static_cast<uint32_t>(mSink->Position());
        void *buffer = RZMemory::GlobalAllocator()->Malloc(kCopyChunk, 0);
        mSink->SeekToPosition(0);
        ok = buffer != nullptr; // the original goes on with a null chunk
        uint32_t done = 0;
        while (done < size && ok) {
            uint32_t chunk = done + kCopyChunk <= size ? kCopyChunk : size - done;
            ok = mSink->Read(buffer, chunk);
            if (ok) {
                ok = As<ifaces::cIGZDBSegmentPackedFile>(segment)->WriteAt(buffer, offset, chunk);
                done += chunk;
                offset += chunk;
            }
        }
        if (buffer != nullptr) RZMemory::GlobalAllocator()->Free(buffer);
        mSink->SeekToPosition(saved);
    } else {
        uint32_t count = static_cast<uint32_t>(mBuffer.size());
        if (size < count) count = size;
        ok = As<ifaces::cGZDBSegmentPackedFile>(segment)->WriteAt(mBuffer.data(), offset, count);
    }
    ReleaseFace(face);
    return ok;
}

// ---- Hook-row adapters ----------------------------------------------------------------------------------------------------

using A = cGZDBWriteRecordPackedFileAdapters;
using W = cGZDBWriteRecordPackedFile;

// flags & 1: free the object, unless bit 2 says the global allocator did not make it.
W *__fastcall A::DeletingDestructor(W *self, void *, uint32_t flags)
{
    self->W::~W();
    if ((flags & 1) != 0 && (flags & 4) == 0) RZMemory::Free(self);
    return self;
}

bool __fastcall A::GetFieldVoid(W *self, void *, void *out, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->W::GetFieldVoid(out, size);
}

bool __fastcall A::SetFieldVoid(W *self, void *, const void *src, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->W::SetFieldVoid(src, n);
}

uint32_t __fastcall A::GetSize(W *self, void *)
{
    [[msvc::forceinline_calls]] return self->W::GetSize();
}

bool __fastcall A::SetSize(W *self, void *, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->W::SetSize(size);
}

uint32_t __fastcall A::GetPosition(W *self, void *)
{
    [[msvc::forceinline_calls]] return self->W::GetPosition();
}

bool __fastcall A::SeekAbsolute(W *self, void *, uint32_t position)
{
    [[msvc::forceinline_calls]] return self->W::SeekAbsolute(position);
}

bool __fastcall A::SeekRelative(W *self, void *, int32_t offset)
{
    [[msvc::forceinline_calls]] return self->W::SeekRelative(offset);
}

void __fastcall A::Invalidate(W *self, void *)
{
    [[msvc::forceinline_calls]] self->W::Invalidate();
}

bool __fastcall A::FlushToSegment(W *self, void *, uint32_t offset, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->W::FlushToSegment(offset, size);
}
