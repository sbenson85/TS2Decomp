#include "gz/cGZDBSDFRecord.h"

#include "gz/cIGZString.h"
#include "rz/PathFileOps.h"
#include "rz/cRZString.h"

#include <iterator>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZDBSDFRecord_vftable=??_7cGZDBSDFRecord@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSDFRecord_serial_vftable=??_7cGZDBSDFRecord@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSDFRecord_record_vftable=??_7cGZDBSDFRecord@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSDFRecord_ostream_vftable=??_7cGZDBSDFRecord@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSDFRecord_istream_vftable=??_7cGZDBSDFRecord@@6BcRZIStream@@@")

namespace {

// The record's key until OpenFile sets it (0x99b840, the serial record built without a key).
constexpr cGZPersistResourceKey kNoKey{};

// The record's access flags (cGZPersistDBRecord::SetAccessFlags) for its modes.
constexpr uint8_t kAccessRead = 1;
constexpr uint8_t kAccessWrite = 2;

// cIGZFile::Open's access, creation and sharing arguments as OpenFile uses them.
constexpr uint32_t kFileRead = 1;
constexpr uint32_t kFileWrite = 2;
// Creation as cRZFile::Open maps it: 0 CREATE_NEW, 2 OPEN_EXISTING, 4 TRUNCATE_EXISTING.
constexpr uint32_t kCreateNew = 0;        // a new file; fail when one exists
constexpr uint32_t kOpenExisting = 2;     // fail when there is none
constexpr uint32_t kTruncateExisting = 4; // an existing file, emptied; fail when there is none
constexpr uint32_t kShareRead = 1;

constexpr uint8_t kOverwrite = 1;     // cIGZFile::Copy over a file that exists
constexpr bool kWithExtension = true; // FileNameOf keeps the extension

constexpr uint32_t kInvalidSize = static_cast<uint32_t>(-1); // GetSize when closed
constexpr uint32_t kNoPosition = static_cast<uint32_t>(-1);  // GetPosition when closed
constexpr int32_t kSeekFailed = -1;                          // cIGZFile's seeks

// A new string for the caller, holding one reference.
cIGZString *NewString()
{
    cRZString *text = new cRZString;
    text->AddRef();
    return text;
}

} // namespace

cGZDBSDFRecord::cGZDBSDFRecord(cIGZUnknown *segment)
    : cGZPersistDBSerialRecord(&kNoKey, segment, 1), mOpen(false), mMode(0)
{
}

cGZDBSDFRecord::~cGZDBSDFRecord() noexcept(false)
{
    if (File().IsOpen() || BackupFile().IsOpen()) cGZDBSDFRecord::AbortFile();
}

bool cGZDBSDFRecord::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid != kIid) return cGZPersistDBSerialRecord::QueryInterface(riid, ppvObj);
    *ppvObj = static_cast<cIGZPersistDBSDFRecord *>(this);
    AddRef();
    return true;
}

uint32_t cGZDBSDFRecord::AddRef()
{
    return cGZPersistDBSerialRecord::AddRef();
}

uint32_t cGZDBSDFRecord::Release()
{
    return cGZPersistDBSerialRecord::Release();
}

uint32_t cGZDBSDFRecord::GetSize()
{
    if (!mOpen) return kInvalidSize;
    return File().Length();
}

bool cGZDBSDFRecord::GetFieldVoid(void *dst, uint32_t size)
{
    if (!IsOpenFor(kModeRead)) return false;
    return File().Read(dst, size);
}

bool cGZDBSDFRecord::SetFieldVoid(const void *src, uint32_t size)
{
    if (!mOpen || (mMode != kModeWrite && mMode != kModeCreate)) return false;
    return File().Write(src, size);
}

uint32_t cGZDBSDFRecord::ReadCounted(void *dst, uint32_t count)
{
    if (!IsOpenFor(kModeRead)) return 0;
    File().ReadWithCount(dst, count); // count becomes the bytes read
    return count;
}

uint32_t cGZDBSDFRecord::WriteCounted(const void *src, uint32_t count)
{
    if (!mOpen || mMode == kModeRead) return 0;
    File().WriteWithCount(src, count);
    return count;
}

bool cGZDBSDFRecord::GetPositionTo(int32_t *out)
{
    if (!mOpen) {
        *out = 0;
        return false;
    }
    *out = File().Position();
    return true;
}

bool cGZDBSDFRecord::SeekTo(uint32_t position, uint32_t origin)
{
    if (!mOpen) return false;
    if (position > File().Length()) return false;
    // The original indexes its three-entry table with any origin and reads past it; ours refuses an origin it lacks.
    if (origin >= std::size(ts2_rva_e5e9f4)) return false;
    return File().Seek(static_cast<int32_t>(position), ts2_rva_e5e9f4[origin]) != kSeekFailed;
}

uint32_t cGZDBSDFRecord::Flush()
{
    // The original leaves eax as it is when it does not flush (the previous compare's value); nothing reads it.
    if (!mOpen || mMode == kModeRead) return 0;
    return File().Flush();
}

bool cGZDBSDFRecord::GetPath(cIGZString **out)
{
    if (!mOpen) return false;
    cIGZString *path = NewString();
    File().GetPath(*path);
    *out = path;
    return true;
}

bool cGZDBSDFRecord::GetFileName(cIGZString **out)
{
    if (!mOpen) return false;
    cIGZString *name = NewString();
    cRZString path;
    File().GetPath(path);
    FileNameOf(&path, name, kWithExtension);
    *out = name;
    return true;
}

bool cGZDBSDFRecord::GetExtension(cIGZString **out)
{
    if (!mOpen) return false;
    cIGZString *extension = NewString();
    cRZString path;
    File().GetPath(path);
    ExtensionOf(&path, extension);
    *out = extension;
    return true;
}

bool cGZDBSDFRecord::OpenFile(const cGZPersistResourceKey *key, const cIGZString *path, uint32_t mode)
{
    mMode = mode;
    if (mode == kModeRead) {
        SetAccessFlags(kAccessRead);
    } else if (mode == kModeWrite || mode == kModeCreate) {
        SetAccessFlags(kAccessWrite);
    }
    if (mOpen) return false;

    cIGZFile &file = File();
    file.SetPath(*path);
    file.SetBuffering(kFileBuffer, kFileBuffer);
    if (mMode == kModeWrite) {
        // ORIGINAL-BUG: when the copy fails, the temporary file MakeTempFile made is left behind (0x9a1c80).
        cRZString backupPath;
        if (!MakeTempFile(&backupPath, nullptr)) return false;
        cIGZFile &backup = BackupFile();
        backup.SetPath(backupPath);
        if (!backup.Copy(&mFile, kOverwrite)) return false;
    }

    bool opened = false;
    switch (mMode) {
    case kModeRead: opened = file.Open(kFileRead, kOpenExisting, kShareRead); break;
    case kModeWrite: opened = file.Open(kFileWrite, kTruncateExisting, kShareRead); break;
    case kModeCreate: opened = file.Open(kFileWrite, kCreateNew, kShareRead); break;
    }
    if (!opened) {
        AbortFile();
        return false;
    }
    SetKey(*key);
    mOpen = true;
    return true;
}

bool cGZDBSDFRecord::CloseFile()
{
    if (!mOpen) return false;
    mOpen = false;
    cIGZFile &file = File();
    if (file.IsOpen()) file.Close();
    if (mMode == kModeWrite) {
        BackupFile().Remove();
        mMode = 0;
    }
    return true;
}

bool cGZDBSDFRecord::AbortFile()
{
    bool restored = false;
    if (mOpen) {
        mOpen = false;
        cIGZFile &file = File();
        if (file.IsOpen()) file.Close();
        if (mMode == kModeWrite) {
            // ORIGINAL-BUG: the backup is copied back but never removed; it stays in the temporary directory (0x99ed10).
            restored = file.Copy(&mBackupFile, kOverwrite);
            mMode = 0;
        }
    }
    return restored;
}

cIGZPersistDBRecord *cGZDBSDFRecord::AsPersistDBRecord()
{
    return this;
}

bool cGZDBSDFRecord::SetSize(uint32_t size)
{
    if (!mOpen) return false;
    return File().SetLength(size);
}

uint32_t cGZDBSDFRecord::GetPosition()
{
    if (!mOpen) return kNoPosition;
    return static_cast<uint32_t>(File().Position());
}

bool cGZDBSDFRecord::SeekAbsolute(uint32_t position)
{
    if (!IsOpenFor(kModeRead)) return false;
    return File().SeekToPosition(static_cast<int32_t>(position)) != kSeekFailed;
}

bool cGZDBSDFRecord::SeekRelative(int32_t offset)
{
    if (!IsOpenFor(kModeRead)) return false;
    return File().SeekToRelativePosition(offset) != kSeekFailed;
}

// --- Hook adapters ---

using A = cGZDBSDFRecordAdapters;

cGZDBSDFRecord *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cGZDBSDFRecord::~cGZDBSDFRecord();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cGZDBSDFRecord));
    return self;
}

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, ppvObj);
}

uint32_t __fastcall A::AddRef(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::AddRef();
}

uint32_t __fastcall A::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

uint32_t __fastcall A::GetSize(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetSize();
}

bool __fastcall A::GetFieldVoid(Self *self, void *, void *dst, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->Self::GetFieldVoid(dst, size);
}

bool __fastcall A::SetFieldVoid(Self *self, void *, const void *src, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->Self::SetFieldVoid(src, size);
}

uint32_t __fastcall A::ReadCounted(Self *self, void *, void *dst, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->Self::ReadCounted(dst, count);
}

uint32_t __fastcall A::WriteCounted(Self *self, void *, const void *src, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->Self::WriteCounted(src, count);
}

bool __fastcall A::GetPositionTo(Self *self, void *, int32_t *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetPositionTo(out);
}

bool __fastcall A::SeekTo(Self *self, void *, uint32_t position, uint32_t origin)
{
    [[msvc::forceinline_calls]] return self->Self::SeekTo(position, origin);
}

uint32_t __fastcall A::Flush(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Flush();
}

bool __fastcall A::GetPath(Self *self, void *, cIGZString **out)
{
    [[msvc::forceinline_calls]] return self->Self::GetPath(out);
}

bool __fastcall A::GetFileName(Self *self, void *, cIGZString **out)
{
    [[msvc::forceinline_calls]] return self->Self::GetFileName(out);
}

bool __fastcall A::GetExtension(Self *self, void *, cIGZString **out)
{
    [[msvc::forceinline_calls]] return self->Self::GetExtension(out);
}

bool __fastcall A::OpenFile(Self *self, void *, const cGZPersistResourceKey *key, const cIGZString *path, uint32_t mode)
{
    [[msvc::forceinline_calls]] return self->Self::OpenFile(key, path, mode);
}

bool __fastcall A::CloseFile(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::CloseFile();
}

bool __fastcall A::AbortFile(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::AbortFile();
}

// The serial face's slots: `self` is the +4 subobject of a cGZDBSDFRecord.
cIGZPersistDBRecord *__fastcall A::AsPersistDBRecord(Serial *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::AsPersistDBRecord();
}

bool __fastcall A::SetSize(Serial *self, void *, uint32_t size)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::SetSize(size);
}

uint32_t __fastcall A::GetPosition(Serial *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::GetPosition();
}

bool __fastcall A::SeekAbsolute(Serial *self, void *, uint32_t position)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::SeekAbsolute(position);
}

bool __fastcall A::SeekRelative(Serial *self, void *, int32_t offset)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::SeekRelative(offset);
}
