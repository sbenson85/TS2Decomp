#include "gz/cGZDBSerialRecordAsIGZFile.h"
#include "hook/tables/cGZDBSerialRecordAsIGZFileAdapters.h"
#include "game/vtable.h"
#include "rz/cRZString.h"

#include <cstdlib>
#include <new>
#include "gz/cIGZPersistDBRecord.h"

#pragma comment(linker, "/alternatename:_ts2_cGZDBSerialRecordAsIGZFile_vftable=??_7cGZDBSerialRecordAsIGZFile@@6BcIGZDBSerialRecordAsIGZFile@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSerialRecordAsIGZFile_file_vftable=??_7cGZDBSerialRecordAsIGZFile@@6BcIGZFile@@@")

extern "C" __declspec(thread) int _Init_thread_epoch;

cGZDBSerialRecordAsIGZFile::cGZDBSerialRecordAsIGZFile(cIGZPersistDBSerialRecord *record) : mRecord(record)
{
    if (record) record->AddRef();
}

cGZDBSerialRecordAsIGZFile::~cGZDBSerialRecordAsIGZFile()
{
    if (mRecord) {
        mRecord->AsPersistDBRecord()->Close();
        mRecord->Release();
        mRecord = nullptr;
    }
}

bool cGZDBSerialRecordAsIGZFile::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid == kGZIID_cIGZFile) {
        *ppvObj = static_cast<cIGZFile *>(this);
    } else if (riid == kGZIID_Self) {
        *ppvObj = static_cast<cIGZDBSerialRecordAsIGZFile *>(this);
    } else if (riid == kGZIID_cIGZUnknown) {
        *ppvObj = static_cast<cIGZDBSerialRecordAsIGZFile *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cGZDBSerialRecordAsIGZFile::AddRef()
{
    return ++mRefCount;
}

uint32_t cGZDBSerialRecordAsIGZFile::Release()
{
    if (mRefCount > 1) return --mRefCount;
    // Last reference: drop the record, then delete.
    SetRecord(nullptr);
    delete this;
    return 0;
}

bool cGZDBSerialRecordAsIGZFile::SetRecord(cIGZPersistDBSerialRecord *record)
{
    if (record) record->AddRef();
    if (mRecord) mRecord->Release();
    mRecord = record;
    return true;
}

cIGZPersistDBSerialRecord *cGZDBSerialRecordAsIGZFile::GetRecord()
{
    return mRecord;
}

cIGZFile *cGZDBSerialRecordAsIGZFile::AsFile()
{
    return this;
}

bool cGZDBSerialRecordAsIGZFile::Open(uint32_t, uint32_t, uint32_t)
{
    return false;
}

bool cGZDBSerialRecordAsIGZFile::IsOpen() const
{
    return mRecord != nullptr;
}

bool cGZDBSerialRecordAsIGZFile::Close()
{
    if (!mRecord) return false;
    mRecord->AsPersistDBRecord()->Close();
    mRecord->Release(); // reloaded: the persist Close may have run arbitrary code
    mRecord = nullptr;
    return true;
}

int32_t cGZDBSerialRecordAsIGZFile::Position() const
{
    if (!mRecord) return -1;
    return static_cast<int32_t>(mRecord->GetPosition());
}

uint32_t cGZDBSerialRecordAsIGZFile::Length()
{
    if (!mRecord) return 0;
    return mRecord->GetSize();
}

bool cGZDBSerialRecordAsIGZFile::SetLength(uint32_t length)
{
    if (!mRecord) return false;
    return mRecord->SetSize(length);
}

int32_t cGZDBSerialRecordAsIGZFile::SeekToBegin()
{
    if (!mRecord) return -1;
    return mRecord->SeekAbsolute(0) ? 0 : -1;
}

int32_t cGZDBSerialRecordAsIGZFile::SeekToEnd()
{
    if (!mRecord) return -1;
    int32_t size = static_cast<int32_t>(mRecord->GetSize());
    if (size == 0) return -1; // an empty record is not sought at all
    return mRecord->SeekAbsolute(static_cast<uint32_t>(size)) ? size : -1;
}

int32_t cGZDBSerialRecordAsIGZFile::SeekToRelativePosition(int32_t offset)
{
    if (!mRecord) return -1;
    if (!mRecord->SeekRelative(offset)) return -1;
    return static_cast<int32_t>(mRecord->GetPosition());
}

int32_t cGZDBSerialRecordAsIGZFile::SeekToPosition(int32_t position)
{
    if (!mRecord) return -1;
    return mRecord->SeekAbsolute(position) ? position : -1;
}

int32_t cGZDBSerialRecordAsIGZFile::Seek(int32_t offset, uint32_t origin)
{
    if (!mRecord) return -1;
    switch (origin) {
    case 0:
        return SeekToPosition(offset);
    case 1:
        return SeekToRelativePosition(offset);
    case 2: {
        int32_t size = static_cast<int32_t>(mRecord->GetSize());
        if (size == 0) return -1;
        return SeekToPosition(static_cast<int32_t>(static_cast<uint32_t>(size) + static_cast<uint32_t>(offset)));
    }
    default:
        return -1;
    }
}

bool cGZDBSerialRecordAsIGZFile::Read(void *dst, uint32_t length)
{
    if (!mRecord) return false;
    return mRecord->GetFieldVoid(dst, length);
}

bool cGZDBSerialRecordAsIGZFile::ReadWithCount(void *dst, uint32_t &length)
{
    if (!mRecord) return false;
    uint32_t position = mRecord->GetPosition();
    uint32_t size = mRecord->GetSize();
    if (length + position > size) length = size - position; // clamps even when the read later fails
    return mRecord->GetFieldVoid(dst, length);
}

bool cGZDBSerialRecordAsIGZFile::Write(const void *src, uint32_t length)
{
    if (!mRecord) return false;
    return mRecord->SetFieldVoid(src, length);
}

bool cGZDBSerialRecordAsIGZFile::WriteWithCount(const void *src, uint32_t &length)
{
    if (!mRecord) return false;
    if (!mRecord->SetFieldVoid(src, length)) length = 0;
    return true;
}

bool cGZDBSerialRecordAsIGZFile::Flush()
{
    return true;
}

bool cGZDBSerialRecordAsIGZFile::SysFlush()
{
    return true;
}

bool cGZDBSerialRecordAsIGZFile::Remove()
{
    return false;
}

bool cGZDBSerialRecordAsIGZFile::Rename(const cIGZString &)
{
    return false;
}

bool cGZDBSerialRecordAsIGZFile::Exists()
{
    return mRecord != nullptr;
}

bool cGZDBSerialRecordAsIGZFile::Copy(const cIGZString &, uint8_t)
{
    return false;
}

bool cGZDBSerialRecordAsIGZFile::Copy(const cIGZFile *, uint8_t)
{
    return false;
}

void cGZDBSerialRecordAsIGZFile::GetPath(cIGZString &) const {}

namespace {

// The exit handler the original registers (0xd95310): the path string's destructor.
void __cdecl DestroyPath()
{
    reinterpret_cast<cRZString *>(&ts2_rva_10f500c)->Destruct();
}

} // namespace

const cIGZString *cGZDBSerialRecordAsIGZFile::GetPath() const
{
    if (ts2_rva_10f502c > _Init_thread_epoch) {
        _Init_thread_header(&ts2_rva_10f502c);
        if (ts2_rva_10f502c == -1) {
            reinterpret_cast<cRZString *>(&ts2_rva_10f500c)->Construct();
            atexit(&DestroyPath);
            _Init_thread_footer(&ts2_rva_10f502c);
        }
    }
    return reinterpret_cast<const cRZString *>(&ts2_rva_10f500c);
}

const char *cGZDBSerialRecordAsIGZFile::GetPathCStr() const
{
    return nullptr;
}

void cGZDBSerialRecordAsIGZFile::SetPath(const cIGZString &) {}

void cGZDBSerialRecordAsIGZFile::SetPath(const char *) {}

bool cGZDBSerialRecordAsIGZFile::GetOpenModes(uint32_t *access, uint32_t *creation, uint32_t *sharing) const
{
    *access = 0;
    *creation = 3;
    *sharing = 1;
    if (!mRecord) return false;
    uint32_t flags = mRecord->AsPersistDBRecord()->GetAccessFlags();
    if (flags & 1) *access |= 1;
    if (flags & 2) *access |= 2;
    return true;
}

uintptr_t cGZDBSerialRecordAsIGZFile::GetBuffering(int32_t *, int32_t *) const
{
    return 0;
}

bool cGZDBSerialRecordAsIGZFile::SetBuffering(int32_t, int32_t)
{
    return true;
}

// The hook table's forwarders of the two members whose bodies are here: the optimiser folds each member into its
// forwarder, as the original's slot bodies were.
uint32_t __fastcall cGZDBSerialRecordAsIGZFileAdapters::Release(C *self, void *)
{
    [[msvc::forceinline_calls]] return self->C::Release();
}

bool __fastcall cGZDBSerialRecordAsIGZFileAdapters::SetRecord(C *self, void *, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->C::SetRecord(record);
}
