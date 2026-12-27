#include "gz/cGZDBReadRecord.h"

#include "game/vtable.h"
#include "rz/GeneralAllocator.h"
#include "rz/RZMemory.h"
#include "rz/cRZRefCount.h"

#include <cstring>
#include "ifaces/cGZDBSegmentPackedFile.h"
#include "ifaces/cGZPersistDBSegment.h"

#pragma comment(linker, "/alternatename:_ts2_cGZDBReadRecordPackedFile_vftable=??_7cGZDBReadRecordPackedFile@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBReadRecordPackedFile_record_vftable=??_7cGZDBReadRecordPackedFile@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBReadRecordPackedFile_ostream_vftable=??_7cGZDBReadRecordPackedFile@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBReadRecordPackedFile_istream_vftable=??_7cGZDBReadRecordPackedFile@@6BcRZIStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBReadRecordRAM_vftable=??_7cGZDBReadRecordRAM@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBReadRecordRAM_record_vftable=??_7cGZDBReadRecordRAM@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBReadRecordRAM_ostream_vftable=??_7cGZDBReadRecordRAM@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBReadRecordRAM_istream_vftable=??_7cGZDBReadRecordRAM@@6BcRZIStream@@@")
#pragma comment(linker, "/alternatename:_cGZDBReadRecordPackedFile_Constructor=??0cGZDBReadRecordPackedFile@@QAE@IIPBUcGZPersistResourceKey@@PAXI@Z")
#pragma comment(linker, "/alternatename:_cGZDBReadRecordRAM_Constructor=??0cGZDBReadRecordRAM@@QAE@PAIIPBUcGZPersistResourceKey@@PAXI@Z")

namespace {

// The segment hands each record its record-owner face, 4 bytes into the segment (which is still hook-shaped).
cIGZUnknown *OwnerFace(void *file)
{
    return file != nullptr ? reinterpret_cast<cIGZUnknown *>(static_cast<uint8_t *>(file) + 4) : nullptr;
}

} // namespace

// ---- The common base --------------------------------------------------------------------------------------------------

void *cGZDBRecordPackedFile::operator new(size_t size) noexcept { return RZMemory::Malloc(size); }

void cGZDBRecordPackedFile::operator delete(void *block) { RZMemory::Free(block); }

cGZDBRecordPackedFile::cGZDBRecordPackedFile(const cGZPersistResourceKey *key, void *file, uint32_t flag, uint32_t kind)
    : cGZPersistDBSerialRecord(key, OwnerFace(file), flag), mKind(kind), mError(0)
{
}

cGZDBRecordPackedFile::~cGZDBRecordPackedFile() noexcept(false) = default;

uint32_t cGZDBRecordPackedFile::GetError() { return mError; }

void cGZDBRecordPackedFile::SetError(uint8_t error) { mError = error; }

// ---- File-backed record -----------------------------------------------------------------------------------------------

cGZDBReadRecordPackedFile::cGZDBReadRecordPackedFile(uint32_t offset, uint32_t size, const cGZPersistResourceKey *key, void *file,
                                                     uint32_t flag)
    : cGZDBRecordPackedFile(key, file, flag, kKindFile), mOffset(offset), mPosition(0), mSize(size), mCacheStart(0xffffffffu),
      mCacheLength(0)
{
    mFlags = static_cast<uint16_t>((mFlags & 0xff00) | 1); // open for reading
}

cGZDBReadRecordPackedFile::~cGZDBReadRecordPackedFile() noexcept(false) = default;

bool cGZDBReadRecordPackedFile::GetFieldVoid(void *dst, uint32_t n)
{
    if (GetAccessFlags() == 0 || mPosition + n > mSize) {
        SetError(1);
        return false;
    }
    // What is cached is served by the buffered read; the rest comes straight from the source.
    uint32_t cached = CachedRemaining();
    if (n <= cached + kCacheBytes) return ReadBuffered(dst, n);
    if (!ReadBuffered(dst, cached)) return false;
    if (!ReadSource(static_cast<uint8_t *>(dst) + cached, mOffset + mPosition, n - cached)) return false;
    mPosition += n - cached;
    return true;
}

bool cGZDBReadRecordPackedFile::SetFieldVoid(const void *, uint32_t)
{
    // Read-only: the access flags are asked (twice, when the record is open) and the answer is no.
    if (GetAccessFlags() != 0) GetAccessFlags();
    return false;
}

uint32_t cGZDBReadRecordPackedFile::GetSize() { return mSize; }

bool cGZDBReadRecordPackedFile::SetSize(uint32_t) { return false; }

uint32_t cGZDBReadRecordPackedFile::GetPosition() { return mPosition; }

bool cGZDBReadRecordPackedFile::SeekAbsolute(uint32_t position)
{
    if (GetAccessFlags() == 0 || position >= mSize) return false;
    mPosition = position;
    return true;
}

bool cGZDBReadRecordPackedFile::SeekRelative(int32_t offset)
{
    if (GetAccessFlags() == 0) return false;
    uint32_t target = mPosition + static_cast<uint32_t>(offset);
    if (target >= mSize) return false;
    mPosition = target;
    return true;
}

void cGZDBReadRecordPackedFile::Invalidate()
{
    SetAccessFlags(0);
    SetChild(nullptr);
    mPosition = 0;
}

bool cGZDBReadRecordPackedFile::ReadSource(void *dst, uint32_t offset, uint32_t n)
{
    void *segment = nullptr; // the segment's +4 face (the record's child)
    bool ok = false;
    if (QueryChild(kIdSegment, &segment)) {
        // The segment's primary is 4 below that face; its ReadAt reads `n` bytes at file offset `offset`.
        void *file = segment != nullptr ? static_cast<uint8_t *>(segment) - 4 : nullptr;
        ok = As<ifaces::cGZDBSegmentPackedFile>(file)->ReadAt(dst, offset, n);
    }
    if (!ok) SetError(1);
    if (segment != nullptr) As<ifaces::cGZPersistDBSegment>(segment)->Release();
    return ok;
}

bool cGZDBReadRecordPackedFile::ReadBuffered(void *dst, uint32_t n)
{
    auto *out = static_cast<uint8_t *>(dst);
    while (n != 0) {
        uint32_t position = mPosition;
        uint32_t start = mCacheStart;
        if (position < start || position >= start + kCacheBytes) {
            // The position is outside the cache: refill it with the next (up to) 0x1000 bytes of the record.
            uint32_t chunk = mSize - position;
            if (chunk > kCacheBytes) chunk = kCacheBytes;
            if (!ReadSource(mCache, mOffset + position, chunk)) {
                mCacheStart = 0xffffffffu;
                SetError(1);
                return false;
            }
            mCacheLength = chunk;
            position = mPosition; // reloaded: the source read is a call
            mCacheStart = position;
            start = position;
        }
        uint32_t offset = position - start;
        uint32_t copy = mCacheLength - offset;
        if (n < copy) copy = n;
        std::memcpy(out, mCache + offset, copy);
        mPosition += copy;
        out += copy;
        n -= copy;
    }
    return true;
}

uint32_t cGZDBReadRecordPackedFile::CachedRemaining()
{
    uint32_t length = mCacheLength;
    if (length == 0) return 0;
    uint32_t position = mPosition;
    uint32_t start = mCacheStart;
    if (position < start || position >= start + length) return 0;
    return start - position + length;
}

// ---- Memory-backed record ---------------------------------------------------------------------------------------------

void cGZDBReadRecordRAM::ReleaseBlock(uint32_t *block)
{
    // At zero the block goes back to the global allocator (0x1c6c5a, called directly by the original).
    if (RZAtomicAdd(reinterpret_cast<int32_t *>(block), -1) == 0) RZMemory::GlobalAllocator()->Free(block);
}

cGZDBReadRecordRAM::cGZDBReadRecordRAM(uint32_t *block, uint32_t size, const cGZPersistResourceKey *key, void *file, uint32_t flag)
    : cGZDBRecordPackedFile(key, file, flag, kKindRAM), mBlock(block), mPosition(0), mSize(size)
{
    RZAtomicAdd(reinterpret_cast<int32_t *>(block), 1);
    mFlags = static_cast<uint16_t>((mFlags & 0xff00) | 1); // open for reading
}

cGZDBReadRecordRAM::~cGZDBReadRecordRAM() noexcept(false)
{
    if (mBlock != nullptr) ReleaseBlock(mBlock);
}

// Signed: a read past the size fails; the caller's byte count is never negative in practice.
bool cGZDBReadRecordRAM::GetFieldVoid(void *dst, uint32_t n)
{
    if (GetAccessFlags() == 0) return false;
    int32_t end = static_cast<int32_t>(mPosition + n);
    if (end > static_cast<int32_t>(mSize)) return false;
    std::memcpy(dst, Bytes() + mPosition, n);
    mPosition = static_cast<uint32_t>(end);
    return true;
}

// The write stops one short of the size (`>=`): a write that would end exactly at the end fails.
bool cGZDBReadRecordRAM::SetFieldVoid(const void *src, uint32_t n)
{
    if (GetAccessFlags() == 0) return false;
    int32_t end = static_cast<int32_t>(mPosition + n);
    if (end >= static_cast<int32_t>(mSize)) return false;
    std::memcpy(const_cast<uint8_t *>(Bytes()) + mPosition, src, n);
    mPosition = static_cast<uint32_t>(end);
    return true;
}

uint32_t cGZDBReadRecordRAM::GetSize() { return mSize; }

bool cGZDBReadRecordRAM::SetSize(uint32_t) { return false; }

uint32_t cGZDBReadRecordRAM::GetPosition() { return mPosition; }

bool cGZDBReadRecordRAM::SeekAbsolute(uint32_t position)
{
    if (GetAccessFlags() == 0 || position >= mSize) return false;
    mPosition = position;
    return true;
}

bool cGZDBReadRecordRAM::SeekRelative(int32_t offset)
{
    if (GetAccessFlags() == 0) return false;
    int32_t target = static_cast<int32_t>(mPosition + static_cast<uint32_t>(offset));
    if (target < 0 || target >= static_cast<int32_t>(mSize)) return false;
    mPosition = static_cast<uint32_t>(target);
    return true;
}

void cGZDBReadRecordRAM::Invalidate()
{
    SetAccessFlags(0);
    SetChild(nullptr);
    if (mBlock != nullptr) {
        ReleaseBlock(mBlock);
        mBlock = nullptr;
    }
    mPosition = 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// The adapters: qualified calls, so each runs our body on the object it is given.

using A = cGZDBReadRecordAdapters;
using File = cGZDBReadRecordPackedFile;
using RAM = cGZDBReadRecordRAM;

// flags & 1: free the object, unless bit 2 says the global allocator did not make it (the original then calls a sized
// operator delete that does nothing).
File *__fastcall A::FileDeletingDestructor(File *self, void *, uint32_t flags)
{
    self->File::~File();
    if ((flags & 1) != 0 && (flags & 4) == 0) RZMemory::Free(self);
    return self;
}

bool __fastcall A::FileGetFieldVoid(File *self, void *, void *dst, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->File::GetFieldVoid(dst, n);
}

bool __fastcall A::FileSetFieldVoid(File *self, void *, const void *src, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->File::SetFieldVoid(src, n);
}

// The 0x9afa20 body is folded: the RAM record's slot 55 is the same code, over the same offsets (the layout checks).
bool __fastcall A::FileSeekAbsolute(File *self, void *, uint32_t position)
{
    [[msvc::forceinline_calls]] return self->File::SeekAbsolute(position);
}

bool __fastcall A::FileSeekRelative(File *self, void *, int32_t offset)
{
    [[msvc::forceinline_calls]] return self->File::SeekRelative(offset);
}

void __fastcall A::FileInvalidate(File *self, void *)
{
    [[msvc::forceinline_calls]] self->File::Invalidate();
}

bool __fastcall A::FileReadSource(File *self, void *, void *dst, uint32_t offset, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->File::ReadSource(dst, offset, n);
}

bool __fastcall A::FileReadBuffered(File *self, void *, void *dst, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->File::ReadBuffered(dst, n);
}

uint32_t __fastcall A::FileCachedRemaining(File *self, void *)
{
    [[msvc::forceinline_calls]] return self->File::CachedRemaining();
}

RAM *__fastcall A::RAMDeletingDestructor(RAM *self, void *, uint32_t flags)
{
    self->RAM::~RAM();
    if ((flags & 1) != 0 && (flags & 4) == 0) RZMemory::Free(self);
    return self;
}

bool __fastcall A::RAMGetFieldVoid(RAM *self, void *, void *dst, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->RAM::GetFieldVoid(dst, n);
}

bool __fastcall A::RAMSetFieldVoid(RAM *self, void *, const void *src, uint32_t n)
{
    [[msvc::forceinline_calls]] return self->RAM::SetFieldVoid(src, n);
}

bool __fastcall A::RAMSeekRelative(RAM *self, void *, int32_t offset)
{
    [[msvc::forceinline_calls]] return self->RAM::SeekRelative(offset);
}

void __fastcall A::RAMInvalidate(RAM *self, void *)
{
    [[msvc::forceinline_calls]] self->RAM::Invalidate();
}
