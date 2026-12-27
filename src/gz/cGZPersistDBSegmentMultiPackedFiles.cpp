#include "gz/cGZPersistDBSegmentMultiPackedFiles.h"

#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/DirectoryScan.h"
#include "rz/StaticGetters.h" // GZCOM

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBSegmentMultiPackedFiles_vftable=??_7cGZPersistDBSegmentMultiPackedFiles@@6BcGZPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBSegmentMultiPackedFiles_sub_vftable=??_7cGZPersistDBSegmentMultiPackedFiles@@6BcIGZDBSegmentMultiPackedFiles@@@")

cGZPersistDBSegmentMultiPackedFiles::cGZPersistDBSegmentMultiPackedFiles() = default;

cGZPersistDBSegmentMultiPackedFiles::~cGZPersistDBSegmentMultiPackedFiles() {}

cGZPersistDBSegment *__cdecl cGZPersistDBSegmentMultiPackedFiles::Create() { return new cGZPersistDBSegmentMultiPackedFiles; }

bool cGZPersistDBSegmentMultiPackedFiles::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid != cIGZDBSegmentMultiPackedFiles::kIid) return cGZPersistDBSegment::QueryInterface(riid, ppvObj);
    *ppvObj = static_cast<cIGZDBSegmentMultiPackedFiles *>(this);
    AddRef();
    return true;
}

bool cGZPersistDBSegmentMultiPackedFiles::Init()
{
    if (!mState) mState = 1;
    return true;
}

bool cGZPersistDBSegmentMultiPackedFiles::Shutdown()
{
    if (mOpen) Close();
    mState = 0;
    return cGZPersistDBSegment::Shutdown();
}

uint8_t cGZPersistDBSegmentMultiPackedFiles::Open(bool read, bool write)
{
    if (!read || write || mPath.IsEmpty()) return 0;

    cIGZCOM *framework = GZCOM();
    cIGZPersistResourceKeyList keys;
    DirectoryScan scan(&mPath, false, false, false);
    dscan::PathList files;
    scan.SetPattern(&mPattern, false);
    scan.ListFilesBelow(&mPath, &files, true);

    uint8_t opened = 0;
    for (const dscan::Path &file : files) {
        cIGZPersistDBSegment *package = nullptr;
        // Both sources are the original's: it tests the registry at 0x9b973c and without one allocates the package and
        // calls the packed-file constructor itself (0x9b97c7).
        if (framework) {
            // The answer is in al. A refusal abandons the open, leaving the flag and the packages so far.
            if (!static_cast<uint8_t>(framework->GetClassObject(kClassIdPackedFile, cIGZPersistDBSegment::kIID, &package)))
                return 0;
        } else {
            package = new cGZDBSegmentPackedFile;
            package->AddRef();
        }
        package->SetPath(file.s);
        package->SetSegmentID(&mSegmentID);
        if (package->Init() && package->Open(true, false)) {
            package->AddRef();
            mItems.push_back(package);
            keys.clear();
            package->GetResourceKeyList(&keys, nullptr);
            for (const cGZPersistResourceKey &key : keys) AddItem(key, package);
            opened = 1;
        }
        package->Release();
    }
    mOpen = opened;
    return opened;
}

uint8_t cGZPersistDBSegmentMultiPackedFiles::Close()
{
    cGZPersistDBSegment::Lock();
    const uint32_t count = ItemCount();
    for (uint32_t i = 0; i < count; ++i) {
        cIGZPersistDBSegment *package = mItems[i];
        package->Close();
        package->Shutdown();
        package->Release();
    }
    mItems.clear();
    mIndex.clear();
    mOpen = 0;
    cGZPersistDBSegment::Unlock();
    return 1;
}

void cGZPersistDBSegmentMultiPackedFiles::GetPath(cIGZString &path)
{
    path = mPath;
}

bool cGZPersistDBSegmentMultiPackedFiles::SetPath(const cIGZString &path)
{
    if (mOpen) return false;
    mPath = path;
    return true;
}

bool cGZPersistDBSegmentMultiPackedFiles::SetSegmentID(const uint32_t *id)
{
    mSegmentID = *id;
    return true;
}

// --- the record operations ---------------------------------------------------------------------------------

cIGZPersistDBSegment *cGZPersistDBSegmentMultiPackedFiles::FindItem(const cGZPersistResourceKey &key) const
{
    const auto found = mIndex.find(key);
    return found != mIndex.end() ? found->second : nullptr;
}

bool cGZPersistDBSegmentMultiPackedFiles::DoTestForRecord(const cGZPersistResourceKey &key)
{
    if (!mOpen) return false;
    cIGZPersistDBSegment *package = FindItem(key);
    return package && package->TestForRecord(key);
}

uint32_t cGZPersistDBSegmentMultiPackedFiles::DoGetRecordSize(const cGZPersistResourceKey &key)
{
    if (!mOpen) return 0;
    cIGZPersistDBSegment *package = FindItem(key);
    return package ? package->GetRecordSize(key) : 0;
}

bool cGZPersistDBSegmentMultiPackedFiles::DoOpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out,
                                                       uint32_t mode)
{
    if (!mOpen) return false;
    cIGZPersistDBSegment *package = FindItem(key);
    return package && package->OpenRecord(key, out, mode);
}

bool cGZPersistDBSegmentMultiPackedFiles::DoCloseRecord(cIGZPersistDBRecord *record)
{
    if (!mOpen) return false;
    cIGZPersistDBSegment *package = FindItem(record->GetKey());
    return package && package->CloseRecord(record);
}

bool cGZPersistDBSegmentMultiPackedFiles::DoAbortRecord(cIGZPersistDBRecord *record)
{
    if (!mOpen) return false;
    cIGZPersistDBSegment *package = FindItem(record->GetKey());
    return package && package->AbortRecord(record);
}

uint32_t cGZPersistDBSegmentMultiPackedFiles::DoReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size)
{
    if (!mOpen) return 0;
    cIGZPersistDBSegment *package = FindItem(key);
    return package ? package->ReadRecord(key, data, size) : 0;
}

uint32_t cGZPersistDBSegmentMultiPackedFiles::DoGetRecordCount(cIGZPersistResourceKeyFilter *)
{
    return static_cast<uint32_t>(mIndex.size());
}

uint32_t cGZPersistDBSegmentMultiPackedFiles::DoGetResourceKeyList(cIGZPersistResourceKeyList *list,
                                                                   cIGZPersistResourceKeyFilter *filter)
{
    const uint32_t count = ItemCount();
    uint32_t total = 0;
    for (uint32_t i = 0; i < count; ++i) total += mItems[i]->GetResourceKeyList(list, filter);
    return total;
}

// --- the +0x18 face ----------------------------------------------------------------------------------------

cIGZString &cGZPersistDBSegmentMultiPackedFiles::SetPattern(const cIGZString &pattern)
{
    return mPattern = pattern;
}

uint32_t cGZPersistDBSegmentMultiPackedFiles::AddPackedFile(const cIGZString &path, cIGZPersistResourceKeyFilter *filter)
{
    uint32_t result = 0xffffffffu;
    auto *package = new cGZDBSegmentPackedFile;
    cIGZDBSegmentPackedFile *file = package;
    file->AddRef();
    if (file->Init()) {
        if (file->SetPath(path)) {
            cIGZPersistDBSegment *segment = package;
            if (segment->Open(true, true)) {
                result = SumPackedFiles(segment, filter);
                segment->Close();
            }
        }
        file->Shutdown();
    }
    file->Release();
    return result;
}

uint32_t cGZPersistDBSegmentMultiPackedFiles::SumPackedFiles(cIGZPersistDBSegment *other,
                                                             cIGZPersistResourceKeyFilter *filter)
{
    uint32_t total = 0;
    const uint32_t count = ItemCount();
    for (uint32_t i = 0; i < count; ++i) {
        void *packed = nullptr;
        if (ItemAt(i)->QueryInterface(cIGZDBSegmentPackedFile::kIid, &packed)) {
            auto *file = static_cast<cIGZDBSegmentPackedFile *>(packed);
            total += file->CopyRecordsTo(other, filter, 0, 1);
            file->Release();
        }
    }
    return total;
}

bool cGZPersistDBSegmentMultiPackedFiles::GetItem(const cGZPersistResourceKey &key, cIGZPersistDBSegment **out)
{
    cGZPersistDBSegment::Lock();
    bool found = false;
    if (mOpen) {
        if (cIGZPersistDBSegment *package = FindItem(key)) {
            *out = package;
            package->AddRef();
            found = true;
        }
    }
    cGZPersistDBSegment::Unlock();
    return found;
}

uint32_t cGZPersistDBSegmentMultiPackedFiles::ItemCount() const
{
    return static_cast<uint32_t>(mItems.size());
}

cIGZPersistDBSegment *cGZPersistDBSegmentMultiPackedFiles::ItemAt(uint32_t index) const
{
    return mItems[index];
}

void cGZPersistDBSegmentMultiPackedFiles::AddItem(const cGZPersistResourceKey &key, cIGZPersistDBSegment *item)
{
    if (item) mIndex[key] = item;
}

void cGZPersistDBSegmentMultiPackedFiles::RemoveItem(const cGZPersistResourceKey &key, uint32_t)
{
    mIndex.erase(key);
}

// --- the hook rows' entry points ---------------------------------------------------------------------------

using A = cGZPersistDBSegmentMultiPackedFilesAdapters;
using Self = cGZPersistDBSegmentMultiPackedFiles;

namespace {
Self *Of(cIGZDBSegmentMultiPackedFiles *face) { return static_cast<Self *>(face); }
} // namespace

Self *__fastcall A::Construct(void *memory, void *)
{
    return ::new (memory) Self;
}

Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

bool __fastcall A::Shutdown(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Shutdown();
}

uint8_t __fastcall A::Open(Self *self, void *, bool read, bool write)
{
    [[msvc::forceinline_calls]] return self->Self::Open(read, write);
}

uint8_t __fastcall A::Close(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Close();
}

void __fastcall A::GetPath(Self *self, void *, cIGZString &path)
{
    [[msvc::forceinline_calls]] self->Self::GetPath(path);
}

bool __fastcall A::SetPath(Self *self, void *, const cIGZString &path)
{
    [[msvc::forceinline_calls]] return self->Self::SetPath(path);
}

bool __fastcall A::SetSegmentID(Self *self, void *, const uint32_t *id)
{
    [[msvc::forceinline_calls]] return self->Self::SetSegmentID(id);
}

bool __fastcall A::DoTestForRecord(Self *self, void *, const Key &key)
{
    [[msvc::forceinline_calls]] return self->Self::DoTestForRecord(key);
}

uint32_t __fastcall A::DoGetRecordSize(Self *self, void *, const Key &key)
{
    [[msvc::forceinline_calls]] return self->Self::DoGetRecordSize(key);
}

bool __fastcall A::DoOpenRecord(Self *self, void *, const Key &key, Record **out, uint32_t mode)
{
    [[msvc::forceinline_calls]] return self->Self::DoOpenRecord(key, out, mode);
}

bool __fastcall A::DoCloseRecord(Self *self, void *, Record *record)
{
    [[msvc::forceinline_calls]] return self->Self::DoCloseRecord(record);
}

bool __fastcall A::DoAbortRecord(Self *self, void *, Record *record)
{
    [[msvc::forceinline_calls]] return self->Self::DoAbortRecord(record);
}

uint32_t __fastcall A::DoReadRecord(Self *self, void *, const Key &key, void *data, uint32_t *size)
{
    [[msvc::forceinline_calls]] return self->Self::DoReadRecord(key, data, size);
}

uint32_t __fastcall A::DoGetRecordCount(Self *self, void *, Filter *filter)
{
    [[msvc::forceinline_calls]] return self->Self::DoGetRecordCount(filter);
}

uint32_t __fastcall A::DoGetResourceKeyList(Self *self, void *, cIGZPersistResourceKeyList *list, Filter *filter)
{
    [[msvc::forceinline_calls]] return self->Self::DoGetResourceKeyList(list, filter);
}

bool __fastcall A::FaceQueryInterface(Face *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return Of(face)->Self::QueryInterface(riid, out);
}

uint32_t __fastcall A::FaceAddRef(Face *face, void *)
{
    [[msvc::forceinline_calls]] return Of(face)->Self::AddRef();
}

uint32_t __fastcall A::FaceRelease(Face *face, void *)
{
    [[msvc::forceinline_calls]] return Of(face)->Self::Release();
}

cIGZString *__fastcall A::SetPattern(Face *face, void *, const cIGZString &pattern)
{
    [[msvc::forceinline_calls]] return &Of(face)->Self::SetPattern(pattern);
}

uint32_t __fastcall A::AddPackedFile(Face *face, void *, const cIGZString &path, Filter *filter)
{
    [[msvc::forceinline_calls]] return Of(face)->Self::AddPackedFile(path, filter);
}

uint32_t __fastcall A::SumPackedFiles(Face *face, void *, Segment *other, Filter *filter)
{
    [[msvc::forceinline_calls]] return Of(face)->Self::SumPackedFiles(other, filter);
}

bool __fastcall A::GetItem(Face *face, void *, const Key &key, Segment **out)
{
    [[msvc::forceinline_calls]] return Of(face)->Self::GetItem(key, out);
}

uint32_t __fastcall A::ItemCount(Face *face, void *)
{
    [[msvc::forceinline_calls]] return Of(face)->Self::ItemCount();
}

cIGZPersistDBSegment *__fastcall A::ItemAt(Face *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return Of(face)->Self::ItemAt(index);
}

void __fastcall A::AddItem(Face *face, void *, const Key &key, Segment *item)
{
    [[msvc::forceinline_calls]] Of(face)->Self::AddItem(key, item);
}

void __fastcall A::RemoveItem(Face *face, void *, const Key &key, uint32_t unused)
{
    [[msvc::forceinline_calls]] Of(face)->Self::RemoveItem(key, unused);
}

void __fastcall A::ClearIndex(Self::Index *index, void *)
{
    [[msvc::forceinline_calls]] index->clear();
}
