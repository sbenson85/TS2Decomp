#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZDBSegmentPackedFileInternal.h"
#include "app/AppServices2.h"
#include "app/ExceptionReporter.h"
#include "app/IniFile.h"
#include "app/ReportBlockers.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cGZDBPFIndexCompressed.h"
#include "gz/cGZDBReadRecord.h"
#include "gz/cGZDBSerialRecordAsIGZFile.h"
#include "gz/cGZDBPFIndexModifiable.h"
#include "gz/cGZDBPFIndexStatic.h"
#include "gz/cGZDBWriteRecordPackedFile.h"
#include "gz/cGZPersistDBSegment.h"
#include "gz/cGZPersistDBSerialRecord.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cGZDBRecordPackedFile.h"
#include "ifaces/cIGZCriticalSection.h"
#include "ifaces/cIGZDBSegmentPackedFile.h"
#include "ifaces/cIGZFile.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistDBSerialRecord.h"
#include "rz/GeneralAllocator.h"
#include "rz/PathFileOps.h"
#include "rz/RZMemory.h"
#include "rz/StringKeyParser.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFastCompression3.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "rz/cRZRefCount.h"
#include <cstring>
#include <map>
#include <new>
#include <set>
#include <vector>
#include <unordered_map>
#include <unordered_set>

#pragma comment(linker, "/alternatename:_ts2_cGZDBSegmentPackedFile_vftable=??_7cGZDBSegmentPackedFile@@6BcIGZDBSegmentPackedFile@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSegmentPackedFile_segment_vftable=??_7cGZDBSegmentPackedFile@@6BcGZPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_cGZDBSegmentPackedFile_Constructor=??0cGZDBSegmentPackedFile@@QAE@XZ")

using namespace gz_dbsegment_detail;

bool cGZDBSegmentPackedFile::QueryInterface(uint32_t riid, void **ppvObj)
{
    switch (riid) {
    case kIdSelf: {
        cIGZDBSegmentPackedFile *face = this;
        *ppvObj = face;
        face->AddRef();
        return true;
    }
    case kIdSub:
    case kIdSubUnknown: {
        cGZPersistDBSegment *face = this;
        *ppvObj = face;
        face->AddRef();
        return true;
    }
    default:
        return false;
    }
}

uint32_t cGZDBSegmentPackedFile::Release()
{
    // The count is shared with the subobject (+0x08); the original runs on the subobject.
    int32_t count = RZAtomicAdd(&mRefCount, -1);
    if (count != 0) return static_cast<uint32_t>(count);
    mRefCount = 1;
    Destroy();
    return 0;
}

bool cGZDBSegmentPackedFile::SetBaseOffset(uint32_t value)
{
    if ((mOpenMode & kOpenMask) != 0) return false;
    mBaseOffset = value;
    return true;
}

void cGZDBSegmentPackedFile::GetPath(cIGZString &path)
{
    // std::string's data() is inline up to 15 characters, the same test the original makes on capacity.
    path.FromChar(mPath.mString.data(), static_cast<uint32_t>(mPath.mString.size()));
}

bool cGZDBSegmentPackedFile::SetPath(const cIGZString &path)
{
    LockGuard guard(mLock);
    if ((mOpenMode & kOpenMask) != 0) return false;
    mPath.AsInterface()->operator=(path);
    return true;
}

void cGZDBSegmentPackedFile::GetFileUserVersion(uint32_t *a, uint32_t *b)
{
    LockGuard guard(mLock);
    *a = mHeader.userVersionMajor;
    *b = mHeader.userVersionMinor;
}

void cGZDBSegmentPackedFile::GetUserVersion(uint32_t *a, uint32_t *b)
{
    LockGuard guard(mLock);
    *a = mUserVersionMajor;
    *b = mUserVersionMinor;
}

void cGZDBSegmentPackedFile::SetUserVersion(uint32_t a, uint32_t b)
{
    LockGuard guard(mLock);
    mUserVersionMajor = a;
    mUserVersionMinor = b;
}

bool cGZDBSegmentPackedFile::SetBuffering(uint32_t a, uint32_t b)
{
    LockGuard guard(mLock);
    bool accepted = mFile.SetBuffering(a, b);
    if (accepted) {
        mReadBufferSize = a;
        mWriteBufferSize = b;
    }
    return accepted;
}

bool cGZDBSegmentPackedFile::SetOptions(uint32_t value)
{
    LockGuard guard(mLock);
    mOptions = value;
    return true;
}

void cGZDBSegmentPackedFile::SetCompactRatio(float value)
{
    mCompactRatio = value;
}

void cGZDBSegmentPackedFile::SetAcceptBadHoles(uint8_t value)
{
    mAcceptBadHoles = value;
}

bool cGZDBSegmentPackedFile::IsDirty()
{
    return mIndexDirty != 0 || mHeaderDirty != 0 || mFreeRangesDirty != 0;
}

void cGZDBSegmentPackedFile::SetGroupInfo(uint32_t value)
{
    LockGuard guard(mLock);
    if (mHeader.groupInfo != value) {
        mHeader.groupInfo = value;
        mHeaderDirty = 1;
    }
}

bool cGZDBSegmentPackedFile::SetCompressAll(uint8_t value)
{
    LockGuard guard(mLock);
    mCompressAll = value;
    return true;
}

bool cGZDBSegmentPackedFile::IsRecordCompressed(const uint32_t *record)
{
    LockGuard guard(mLock);
    KeyCopy keyCopy(record);
    const DBPFRecordEntry *hit = AsRecordEntry(mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB));
    return hit != nullptr && hit->IsCompressed();
}

void cGZDBSegmentPackedFile::SetRecordFullSize(const uint32_t *record, uint8_t useArg, uint32_t value)
{
    LockGuard guard(mLock);
    KeyCopy keyCopy(record);
    DBPFRecordEntry *hit = AsRecordEntry(mIndex->FindRecordForWrite(keyCopy.Get(), mMatchFlagA, mMatchFlagB));
    if (hit != nullptr) {
        // Keep the top flag bit and take the low 31 bits from the argument, or from storedSize when useArg is zero.
        hit->SetFullSize((useArg == 0) ? hit->storedSize : value);
        mIndexDirty = 1;
    }
}

uint32_t cGZDBSegmentPackedFile::GetCompressedStoredSize(const uint32_t *record)
{
    LockGuard guard(mLock);
    KeyCopy keyCopy(record);
    const DBPFRecordEntry *hit = AsRecordEntry(mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB));
    return (hit != nullptr && hit->IsCompressed()) ? hit->storedSize : 0xffffffffu;
}

bool cGZDBSegmentPackedFile::GetRecordFlag(const uint32_t *record)
{
    LockGuard guard(mLock);
    KeyCopy keyCopy(record);
    const DBPFRecordEntry *hit = AsRecordEntry(mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB));
    return hit != nullptr && hit->Flag();
}

void cGZDBSegmentPackedFile::SetMatchFlagA(uint8_t value)
{
    mMatchFlagA = value;
}

void cGZDBSegmentPackedFile::SetMatchFlagB(uint8_t value)
{
    mMatchFlagB = value;
}

bool cGZDBSegmentPackedFile::CreateRecordFile(void *owner, void **out)
{
    LockGuard guard(mLock); // also releases mLock if new cGZDBSerialRecordAsIGZFile throws on OOM (deliberate OOM-only divergence)
    // The original's operator new throws on failure (the null branch would crash), so the block is taken as it is.
    // holder = owner - 4 when owner is not 0 (the original's `and` with the mask), 0 when it is 0 or 4.
    auto *holder = owner != nullptr ? As<cIGZPersistDBSerialRecord>(static_cast<uint8_t *>(owner) - 4) : nullptr;
    cIGZFile *result = new cGZDBSerialRecordAsIGZFile(holder);
    *out = result;
    result->AddRef();
    return true;
}

// ---- The cGZPersistDBSegment face (+4) ----

bool cGZDBSegmentPackedFile::IsOpen() const
{
    return (mOpenMode & kOpenMask) != 0;
}

bool cGZDBSegmentPackedFile::IsWritable() const
{
    uint32_t word; // the original reads the state byte with its three padding bytes
    std::memcpy(&word, &mOpenMode, sizeof(word));
    return ((word >> 1) & 1) != 0;
}

bool cGZDBSegmentPackedFile::AutoOpen(bool read, bool write)
{
    mAutoOpenRead = read;
    mAutoOpenWrite = write;
    return true;
}

bool cGZDBSegmentPackedFile::SetSegmentID(const uint32_t *id)
{
    mSegmentID = *id;
    return true;
}

bool cGZDBSegmentPackedFile::DoGetRecordChangeID(const cGZPersistResourceKey &key, uint32_t *changeId)
{
    if (!DoTestForRecord(key)) return false;
    *changeId = DoGetSegmentChangeID();
    return true;
}

// ---- Construction, the auto-open helper, the file operations and the small slots ------------------------

namespace {

// The links and colour bytes every MSVC tree node starts with; a head node's three links point at itself and its
// colour and nil bytes (+0xc, +0xd) are both 1: black and nil.
struct TreeNodeLinks {
    TreeNodeLinks *left;
    TreeNodeLinks *parent;
    TreeNodeLinks *right;
    uint8_t color;
    uint8_t isNil;
};

// A tree head node of `bytes` (the node size of the tree's value type). The rest of the block is left as it is, as
// the original does.
void *NewHeadNode(uint32_t bytes)
{
    auto *node = static_cast<TreeNodeLinks *>(RZMemory::Malloc(bytes));
    node->left = node;
    node->parent = node;
    node->right = node;
    node->color = 1;
    node->isNil = 1;
    return node;
}

} // namespace

cGZDBSegmentPackedFile::cGZDBSegmentPackedFile()
{
    // The members' initializers set the scalars; the trees get their head nodes here, in the original's order, and of
    // the header only the magic is cleared.
    mOpenRecords.head = nullptr;
    mOpenRecords.size = 0;
    mOpenRecords.head = static_cast<KeyTreeNode *>(NewHeadNode(0x24));
    mHeader.magic = 0;
    mFreeRanges.head = nullptr;
    mFreeRanges.size = 0;
    mFreeRanges.head = NewHeadNode(0x18);
    mPendingFreeRanges.head = nullptr;
    mPendingFreeRanges.size = 0;
    mPendingFreeRanges.head = NewHeadNode(0x18);
    mSpareFreeRanges.head = nullptr;
    mSpareFreeRanges.size = 0;
    mSpareFreeRanges.head = NewHeadNode(0x18);
}

uint8_t cGZDBSegmentPackedFile::EnsureLoaded()
{
    if ((mOpenMode & kOpenMask) != 0) return 1;
    bool read = mAutoOpenRead;
    if (!read && !mAutoOpenWrite) return 1;
    uint8_t opened = Open(read, mAutoOpenWrite);
    if (opened != 0) return 0;
    // Everything below re-reads the bytes: the call may have changed them.
    if (!mAutoOpenWrite) return 0;
    bool again = mAutoOpenRead;
    if (!again) return 0;
    return Open(again, false);
}

uint32_t cGZDBSegmentPackedFile::AddRef()
{
    return cGZPersistDBSegment::AddRef();
}

void *cGZDBSegmentPackedFile::AsPersistDBSegment()
{
    return static_cast<cGZPersistDBSegment *>(this);
}

bool cGZDBSegmentPackedFile::Init()
{
    if (mInitialized == 0) mInitialized = 1;
    return true;
}

uint32_t cGZDBSegmentPackedFile::GetBaseOffset()
{
    return mBaseOffset;
}

bool cGZDBSegmentPackedFile::GetDates(uint32_t *a, uint32_t *b)
{
    LockGuard guard(mLock);
    EnsureLoaded();
    if ((mOpenMode & kOpenMask) == 0) return false;
    *a = mHeader.created;
    *b = mHeader.modified;
    return true;
}

void cGZDBSegmentPackedFile::SetCreateIfMissing(uint8_t value)
{
    mCreateIfMissing = value;
}

bool cGZDBSegmentPackedFile::IsRecordOpen(const uint32_t *key)
{
    LockGuard guard(mLock);
    KeyTreeNode *end = mOpenRecords.head;
    KeyTreeNode *found;
    mOpenRecords.Find(&found, key);
    return found != end;
}

void *cGZDBSegmentPackedFile::GetFile()
{
    return &mFile;
}

uint32_t cGZDBSegmentPackedFile::GetGroupInfo()
{
    return mHeader.groupInfo;
}

uint32_t cGZDBSegmentPackedFile::GetRecordStoredSize(const uint32_t *record)
{
    LockGuard guard(mLock);
    EnsureLoaded();
    if ((mOpenMode & kOpenMask) == 0) return 0xffffffffu;
    KeyCopy keyCopy(record);
    const DBPFRecordEntry *hit = AsRecordEntry(mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB));
    return hit != nullptr ? hit->storedSize : 0xffffffffu;
}

uint32_t cGZDBSegmentPackedFile::GetRecordOffset(const uint32_t *record)
{
    LockGuard guard(mLock);
    EnsureLoaded();
    if ((mOpenMode & kOpenMask) == 0) return 0xffffffffu;
    KeyCopy keyCopy(record);
    const DBPFRecordEntry *hit = AsRecordEntry(mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB));
    return hit != nullptr ? hit->offset : 0xffffffffu;
}

bool cGZDBSegmentPackedFile::Reserved46(uint32_t, uint32_t, uint32_t)
{
    return false;
}

bool cGZDBSegmentPackedFile::SeekTo(uint32_t offset)
{
    LockGuard guard(mLock);
    EnsureLoaded();
    if ((mOpenMode & kOpenMask) == 0) return false;
    uint32_t landed = mFile.SeekToPosition(mBaseOffset + offset);
    return landed == mBaseOffset + offset; // +0xf4 is read again after the call
}

bool cGZDBSegmentPackedFile::ReadAt(void *dst, uint32_t offset, uint32_t length)
{
    LockGuard guard(mLock);
    EnsureLoaded();
    if ((mOpenMode & kOpenMask) == 0) return false;
    cRZFile *const file = &mFile;
    uint32_t landed = file->SeekToPosition(mBaseOffset + offset);
    if (landed != mBaseOffset + offset) return false;
    return file->Read(dst, length) != 0;
}

bool cGZDBSegmentPackedFile::ReadCountedAt(void *dst, uint32_t offset, uint32_t *length)
{
    LockGuard guard(mLock);
    EnsureLoaded();
    if ((mOpenMode & kOpenMask) == 0) return false;
    cRZFile *const file = &mFile;
    uint32_t landed = file->SeekToPosition(mBaseOffset + offset);
    if (landed != mBaseOffset + offset) return false;
    return file->ReadWithCount(dst, *length) != 0;
}

bool cGZDBSegmentPackedFile::WriteAt(const void *src, uint32_t offset, uint32_t length)
{
    LockGuard guard(mLock);
    EnsureLoaded();
    // The original tests "open" and "writable" separately; bit 1 implies the first.
    if ((mOpenMode & kOpenMask) == 0 || (mOpenMode & kOpenWrite) == 0) return false;
    cRZFile *const file = &mFile;
    uint32_t landed = file->SeekToPosition(mBaseOffset + offset);
    if (landed != mBaseOffset + offset) return false;
    return file->Write(const_cast<void *>(src), length) != 0;
}

KeyTreeNode **KeyTree::Find(KeyTreeNode **out, const uint32_t *key)
{
    KeyTreeNode *best = head;
    KeyTreeNode *node = best->parent;
    while (node->isNil == 0) {
        if (KeyLess(node->key, key)) {
            node = node->right;
        } else {
            best = node;
            node = node->left;
        }
    }
    if (best->isNil == 0 && !KeyLess(key, best->key)) {
        *out = best;
    } else {
        *out = head;
    }
    return out;
}

// ---- The +4 face's small slots ------------------------------------------------------------------------------

uint32_t cGZDBSegmentPackedFile::GetSegmentID() const
{
    return mSegmentID;
}

void cGZDBSegmentPackedFile::Destroy()
{
    if ((mOpenMode & kOpenMask) != 0) Close();
    if (mInitialized != 0) Shutdown();
    cGZPersistDBSegment::Destroy();
}

// ---- Shutdown, destruction and the containers ---------------------------------------------------------------

HashMap32 *HashMap32::Construct()
{
    // The default constructor of the library's unordered_map<unsigned, unsigned>: 0x20 bytes, an empty list
    // with its head node, eight buckets (sixteen list iterators) and a load factor of 1.0.
    new (this) std::unordered_map<uint32_t, uint32_t>();
    return this;
}

void KeyTree::EraseSubtree(const void *allocator, KeyTreeNode *root)
{
    for (KeyTreeNode *node = root; node->isNil == 0;) {
        EraseSubtree(allocator, node->right);
        KeyTreeNode *done = node;
        node = node->left;
        RZMemory::Free(done);
    }
}

bool cGZDBSegmentPackedFile::Shutdown()
{
    if (mInitialized == 0) return true;
    mInitialized = 0;
    if ((mOpenMode & kOpenMask) != 0) Close();
    if (mCompressedTypes != nullptr) delete mCompressedTypes;
    mCompressedTypes = nullptr;
    if (mCompressedGroups != nullptr) delete mCompressedGroups;
    mCompressedGroups = nullptr;
    return cGZPersistDBSegment::Shutdown();
}

namespace {

// The four trees (the free-range trees and the open-record tree) share the node header of KeyTree (left, parent,
// right, colour, nil), so the one subtree erase serves them all.
// ORIGINAL-BUG: the original dereferences keyTree->head->parent before checking head != nullptr. A null head is
// unreachable from normal construction (NewHeadNode dereferences its Malloc result unchecked), so this guard is
// defensive for hand-built or partially initialized states; head is also cleared after freeing.
template <typename Tree> void DestroyTree(Tree &tree)
{
    KeyTree *keyTree = reinterpret_cast<KeyTree *>(&tree);
    if (keyTree->head == nullptr) return;
    keyTree->EraseSubtree(keyTree, keyTree->head->parent);
    RZMemory::Free(keyTree->head);
    keyTree->head = nullptr;
}

} // namespace

cGZDBSegmentPackedFile::~cGZDBSegmentPackedFile()
{
    Shutdown();
    DestroyTree(mSpareFreeRanges);
    DestroyTree(mPendingFreeRanges);
    DestroyTree(mFreeRanges);
    DestroyTree(mOpenRecords);
}

// ---- The hook rows' entry points ---------------------------------------------------------------------------

using A = cGZDBSegmentPackedFileAdapters;

constexpr uint32_t kDeleteObjectFlag = 1u;

A::Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & kDeleteObjectFlag) ::operator delete(self, sizeof(Self));
    return self;
}

void __fastcall A::Destructor(Self *self, void *)
{
    self->Self::~Self();
}

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

uint32_t __fastcall A::AddRef(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::AddRef();
}

uint32_t __fastcall A::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

void *__fastcall A::AsPersistDBSegment(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::AsPersistDBSegment();
}

bool __fastcall A::Init(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Init();
}

bool __fastcall A::Shutdown(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Shutdown();
}

uint32_t __fastcall A::GetBaseOffset(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetBaseOffset();
}

bool __fastcall A::SetBaseOffset(Self *self, void *, uint32_t offset)
{
    [[msvc::forceinline_calls]] return self->Self::SetBaseOffset(offset);
}

void __fastcall A::GetPath(Self *self, void *, cIGZString &path)
{
    [[msvc::forceinline_calls]] return self->Self::GetPath(path);
}

bool __fastcall A::SetPath(Self *self, void *, const cIGZString &path)
{
    [[msvc::forceinline_calls]] return self->Self::SetPath(path);
}

void __fastcall A::GetFileUserVersion(Self *self, void *, uint32_t *major, uint32_t *minor)
{
    [[msvc::forceinline_calls]] return self->Self::GetFileUserVersion(major, minor);
}

void __fastcall A::GetUserVersion(Self *self, void *, uint32_t *major, uint32_t *minor)
{
    [[msvc::forceinline_calls]] return self->Self::GetUserVersion(major, minor);
}

void __fastcall A::SetUserVersion(Self *self, void *, uint32_t major, uint32_t minor)
{
    [[msvc::forceinline_calls]] return self->Self::SetUserVersion(major, minor);
}

bool __fastcall A::GetDates(Self *self, void *, uint32_t *created, uint32_t *modified)
{
    [[msvc::forceinline_calls]] return self->Self::GetDates(created, modified);
}

bool __fastcall A::SetBuffering(Self *self, void *, uint32_t readSize, uint32_t writeSize)
{
    [[msvc::forceinline_calls]] return self->Self::SetBuffering(readSize, writeSize);
}

bool __fastcall A::SetOptions(Self *self, void *, uint32_t options)
{
    [[msvc::forceinline_calls]] return self->Self::SetOptions(options);
}

void __fastcall A::SetCompactRatio(Self *self, void *, float ratio)
{
    [[msvc::forceinline_calls]] return self->Self::SetCompactRatio(ratio);
}

void __fastcall A::SetAcceptBadHoles(Self *self, void *, uint8_t accept)
{
    [[msvc::forceinline_calls]] return self->Self::SetAcceptBadHoles(accept);
}

void __fastcall A::SetCreateIfMissing(Self *self, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] return self->Self::SetCreateIfMissing(value);
}

bool __fastcall A::IsRecordOpen(Self *self, void *, const uint32_t *key)
{
    [[msvc::forceinline_calls]] return self->Self::IsRecordOpen(key);
}

bool __fastcall A::CreateRecordFile(Self *self, void *, void *record, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::CreateRecordFile(record, out);
}

uint8_t __fastcall A::ImportFile(Self *self, void *, const uint32_t *key, cIGZString *path)
{
    [[msvc::forceinline_calls]] return self->Self::ImportFile(key, path);
}

void *__fastcall A::GetFile(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetFile();
}

uint8_t __fastcall A::ReopenIfDirty(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::ReopenIfDirty();
}

bool __fastcall A::IsDirty(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::IsDirty();
}

uint32_t __fastcall A::GetGroupInfo(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGroupInfo();
}

void __fastcall A::SetGroupInfo(Self *self, void *, uint32_t value)
{
    [[msvc::forceinline_calls]] return self->Self::SetGroupInfo(value);
}

uint32_t __fastcall A::GetRecordStoredSize(Self *self, void *, const uint32_t *key)
{
    [[msvc::forceinline_calls]] return self->Self::GetRecordStoredSize(key);
}

uint32_t __fastcall A::ReadRecordData(Self *self, void *, const uint32_t *key, void *dst, uint32_t *size)
{
    [[msvc::forceinline_calls]] return self->Self::ReadRecordData(key, dst, size);
}

uint32_t __fastcall A::WriteRecordData(Self *self, void *, const uint32_t *key, const void *data, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->Self::WriteRecordData(key, data, size);
}

uint32_t __fastcall A::GetRecordOffset(Self *self, void *, const uint32_t *key)
{
    [[msvc::forceinline_calls]] return self->Self::GetRecordOffset(key);
}

uint32_t __fastcall A::CountTypes(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::CountTypes();
}

uint32_t __fastcall A::CountGroups(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::CountGroups();
}

uint32_t __fastcall A::SetRefTracking(Self *self, void *, uint8_t enable)
{
    [[msvc::forceinline_calls]] return self->Self::SetRefTracking(enable);
}

uint32_t __fastcall A::CopyToFile(Self *self, void *, void *path, cIGZPersistResourceKeyFilter *filter, uint32_t useOtherList, uint32_t keep)
{
    [[msvc::forceinline_calls]] return self->Self::CopyToFile(path, filter, useOtherList, keep);
}

uint32_t __fastcall A::CopyRecordsTo(Self *self, void *, cIGZPersistDBSegment *other, cIGZPersistResourceKeyFilter *filter, uint32_t useOtherList, uint32_t keep)
{
    [[msvc::forceinline_calls]] return self->Self::CopyRecordsTo(other, filter, useOtherList, keep);
}

uint8_t __fastcall A::Compact(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Compact();
}

bool __fastcall A::VisitAllRecords(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::VisitAllRecords();
}

bool __fastcall A::SetCompressAll(Self *self, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] return self->Self::SetCompressAll(value);
}

bool __fastcall A::EditCompressedTypes(Self *self, void *, uint32_t type, bool add)
{
    [[msvc::forceinline_calls]] return self->Self::EditCompressedTypes(type, add);
}

bool __fastcall A::EditCompressedGroups(Self *self, void *, uint32_t group, bool add)
{
    [[msvc::forceinline_calls]] return self->Self::EditCompressedGroups(group, add);
}

bool __fastcall A::IsRecordCompressed(Self *self, void *, const uint32_t *key)
{
    [[msvc::forceinline_calls]] return self->Self::IsRecordCompressed(key);
}

void __fastcall A::SetRecordFullSize(Self *self, void *, const uint32_t *key, uint8_t useArg, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->Self::SetRecordFullSize(key, useArg, size);
}

uint32_t __fastcall A::GetCompressedStoredSize(Self *self, void *, const uint32_t *key)
{
    [[msvc::forceinline_calls]] return self->Self::GetCompressedStoredSize(key);
}

bool __fastcall A::AllocateSpace(Self *self, void *, uint32_t *outOffset, uint32_t length)
{
    [[msvc::forceinline_calls]] return self->Self::AllocateSpace(outOffset, length);
}

bool __fastcall A::AddFreeRange(Self *self, void *, uint32_t offset, uint32_t length)
{
    [[msvc::forceinline_calls]] return self->Self::AddFreeRange(offset, length);
}

bool __fastcall A::GetFreeRangeTotals(Self *self, void *, uint32_t *count, uint32_t *total)
{
    [[msvc::forceinline_calls]] return self->Self::GetFreeRangeTotals(count, total);
}

uint32_t __fastcall A::GetIndexMinorVersion(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetIndexMinorVersion();
}

void __fastcall A::SetMatchFlagA(Self *self, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] return self->Self::SetMatchFlagA(value);
}

void __fastcall A::SetMatchFlagB(Self *self, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] return self->Self::SetMatchFlagB(value);
}

void __fastcall A::GetInfo(Self *self, void *, PackedFileInfo *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetInfo(out);
}

bool __fastcall A::GetRecordFlag(Self *self, void *, const uint32_t *key)
{
    [[msvc::forceinline_calls]] return self->Self::GetRecordFlag(key);
}

bool __fastcall A::OpenRecordForWrite(Self *self, void *, const uint32_t *key, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::OpenRecordForWrite(key, out);
}

uint8_t __fastcall A::ExportRecord(Self *self, void *, const uint32_t *key, cIGZString *path)
{
    [[msvc::forceinline_calls]] return self->Self::ExportRecord(key, path);
}

bool __fastcall A::SeekTo(Self *self, void *, uint32_t offset)
{
    [[msvc::forceinline_calls]] return self->Self::SeekTo(offset);
}

bool __fastcall A::ReadAt(Self *self, void *, void *dst, uint32_t offset, uint32_t length)
{
    [[msvc::forceinline_calls]] return self->Self::ReadAt(dst, offset, length);
}

bool __fastcall A::ReadCountedAt(Self *self, void *, void *dst, uint32_t offset, uint32_t *length)
{
    [[msvc::forceinline_calls]] return self->Self::ReadCountedAt(dst, offset, length);
}

bool __fastcall A::WriteAt(Self *self, void *, const void *src, uint32_t offset, uint32_t length)
{
    [[msvc::forceinline_calls]] return self->Self::WriteAt(src, offset, length);
}

uint8_t __fastcall A::Open(Segment *self, void *, bool read, bool write)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::Open(read, write);
}

bool __fastcall A::AutoOpen(Segment *self, void *, bool read, bool write)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::AutoOpen(read, write);
}

bool __fastcall A::IsOpen(Segment *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::IsOpen();
}

bool __fastcall A::IsWritable(Segment *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::IsWritable();
}

uint8_t __fastcall A::Close(Segment *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::Close();
}

uint8_t __fastcall A::Flush(Segment *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::Flush();
}

uint32_t __fastcall A::GetSegmentID(Segment *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::GetSegmentID();
}

bool __fastcall A::SetSegmentID(Segment *self, void *, const uint32_t *id)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::SetSegmentID(id);
}

void __fastcall A::Destroy(Segment *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::Destroy();
}

bool __fastcall A::DoTestForRecord(Segment *self, void *, const Key &key)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoTestForRecord(key);
}

uint32_t __fastcall A::DoGetRecordSize(Segment *self, void *, const Key &key)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoGetRecordSize(key);
}

bool __fastcall A::DoOpenRecord(Segment *self, void *, const Key &key, Record **out, uint32_t mode)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoOpenRecord(key, out, mode);
}

bool __fastcall A::DoCreateNewRecord(Segment *self, void *, const Key &key, Record **out)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoCreateNewRecord(key, out);
}

bool __fastcall A::DoCloseRecord(Segment *self, void *, Record *record)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoCloseRecord(record);
}

bool __fastcall A::DoAbortRecord(Segment *self, void *, Record *record)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoAbortRecord(record);
}

bool __fastcall A::DoDeleteRecord(Segment *self, void *, const Key &key)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoDeleteRecord(key);
}

uint32_t __fastcall A::DoReadRecord(Segment *self, void *, const Key &key, void *data, uint32_t *size)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoReadRecord(key, data, size);
}

bool __fastcall A::DoWriteRecord(Segment *self, void *, const Key &key, const void *data, uint32_t size)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoWriteRecord(key, data, size);
}

uint32_t __fastcall A::DoGetRecordCount(Segment *self, void *, Filter *filter)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoGetRecordCount(filter);
}

uint32_t __fastcall A::DoGetResourceKeyList(Segment *self, void *, cIGZPersistResourceKeyList *list, Filter *filter)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoGetResourceKeyList(list, filter);
}

uint32_t __fastcall A::DoGetSegmentChangeID(Segment *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoGetSegmentChangeID();
}

bool __fastcall A::DoGetRecordChangeID(Segment *self, void *, const Key &key, uint32_t *changeId)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoGetRecordChangeID(key, changeId);
}
