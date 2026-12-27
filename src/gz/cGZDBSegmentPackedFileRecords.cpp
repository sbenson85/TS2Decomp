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

using namespace gz_dbsegment_detail;

// ---- Reading and writing a record's bytes (the compressing slots) ---------------------------------------

uint32_t cGZDBSegmentPackedFile::DoReadRecord(const cGZPersistResourceKey &resourceKey, void *destination, uint32_t *size)
{
    const uint32_t *key = Words(resourceKey);
    EnsureLoaded();
    uint8_t state = mOpenMode;
    if ((state & 3) == 0 || (state & 1) == 0) {
        *size = 0;
        return 0xffffffffu;
    }
    if ((state & 2) != 0) {
        KeyTree *tree = &mOpenRecords;
        KeyTreeNode *found;
        tree->Find(&found, key);
        if (found != tree->head) {
            // The pending record's own flags: bit 1 means it is still being written. (Not checked for a null record.)
            if ((SubOf(found->record)->GetAccessFlags() & 2) != 0) {
                *size = 0;
                return 0xffffffffu;
            }
        }
    }
    KeyCopy keyCopy(key);
    const uint32_t *hit = mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB);
    if (hit == nullptr) {
        *size = 0;
        return 0xffffffffu;
    }
    if (destination == nullptr) {
        *size = 0;
        return hit[2] & 0x7fffffffu;
    }
    uint32_t full = hit[2] & 0x7fffffffu;
    if (full > hit[1]) {
        // Stored compressed: the record is looked up once more and decompressed into the caller's buffer.
        KeyCopy secondCopy(key);
        const uint32_t *again = mIndex->FindRecord(secondCopy.Get(), mMatchFlagA, mMatchFlagB);
        if (again == nullptr || (again[2] & 0x7fffffffu) <= again[1]) {
            *size = 0;
            return 0;
        }
        void *buffer = destination;
        if (!ReadAndDecompress(again[0], again[1], again[2] & 0x7fffffffu, &buffer, size)) {
            *size = 0;
            return 0;
        }
        uint32_t length = *size;
        *size = length;
        return length;
    }
    uint32_t count = *size;
    if (hit[1] < count) count = hit[1];
    auto *fileObject = As<ifaces::cIGZFile>(&mFile);
    uint32_t landed = fileObject->SeekToPosition(mBaseOffset + hit[0]);
    if (landed != mBaseOffset + hit[0]) {
        *size = 0;
        return 0;
    }
    bool read = fileObject->Read(destination, count) != 0;
    uint32_t got = read ? count : 0;
    *size = got;
    return got;
}

bool cGZDBSegmentPackedFile::DoWriteRecord(const cGZPersistResourceKey &resourceKey, const void *data, uint32_t size)
{
    const uint32_t *key = Words(resourceKey);
    EnsureLoaded();
    uint8_t state = mOpenMode;
    if ((state & 3) == 0 || (state & 2) == 0) return false;
    KeyTree *tree = &mOpenRecords;
    KeyTreeNode *found;
    tree->Find(&found, key);
    if (found != tree->head) return false;
    uint32_t keyCopy[4];
    std::memcpy(keyCopy, key, sizeof(keyCopy));
    EnsureStore();
    uint32_t removed[3];
    if (mIndex->RemoveRecord(AsKey(keyCopy), removed, mMatchFlagA, mMatchFlagB)) {
        AdjustRefs(key[0], key[1], false);
        AddFreeRangeTo(removed[0], removed[1], (removed[2] >> 31) ^ 1u);
        mIndexDirty = 1;
    }
    uint32_t storedSize = size;
    const void *toWrite = data;
    void *compressed = nullptr;
    uint32_t compressedSize = 0;
    bool wasCompressed = false;
    if (PassesFilter(key, size) && PackedFileCompression::TryCompress(data, size, &compressed, &compressedSize)) {
        wasCompressed = true;
        toWrite = compressed;
        storedSize = compressedSize;
    }
    bool stored = false;
    uint32_t offset = 0;
    auto *packed = As<ifaces::cIGZDBSegmentPackedFile>(this);
    if (packed->AllocateSpace(&offset, storedSize)) {
        uint32_t record[3] = {offset, storedSize, size & 0x7fffffffu};
        if (packed->WriteAt(const_cast<void *>(toWrite), offset, storedSize) != 0) {
            mIndex->AddRecord(AsKey(keyCopy), record);
            AdjustRefs(key[0], key[1], true);
            mIndexDirty = 1;
            stored = true;
        } else if (offset != 0 && storedSize != 0) {
            RangeTree::AddRange(&mFreeRanges, offset, storedSize);
            mFreeRangesDirty = 1;
        }
    }
    if (wasCompressed && compressed != nullptr) RZMemory::Free(compressed);
    return stored;
}

// ---- Creating a record (sub slot 38) and the pending tree's insert ----------------------------------------

namespace {

// The pending-record tree as a multimap: 0x9a6980 inserts after equal keys without looking for them.
using PendingMulti = std::multimap<StoreKey, void *, PendingOrder, GameAllocator<std::pair<const StoreKey, void *>>>;
static_assert(sizeof(PendingMulti) == 8, "PendingMulti: head pointer and size");

} // namespace

void **KeyTree::Insert(void **out, const uint8_t *pair)
{
    StoreKey key;
    std::memcpy(&key, pair, sizeof(key));
    void *value;
    std::memcpy(&value, pair + 0x10, sizeof(value));
    auto it = reinterpret_cast<PendingMulti *>(this)->insert(std::pair<const StoreKey, void *>(key, value));
    void *node;
    std::memcpy(&node, &it, sizeof(node));
    *out = node;
    return out;
}

bool cGZDBSegmentPackedFile::DoCreateNewRecord(const cGZPersistResourceKey &resourceKey, cIGZPersistDBRecord **out)
{
    const uint32_t *key = Words(resourceKey);
    EnsureLoaded();
    uint8_t state = mOpenMode;
    if ((state & 3) == 0 || (state & 2) == 0) return false;
    KeyCopy keyCopy(key);
    if (mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB) != nullptr) return false;
    KeyTree *tree = &mOpenRecords;
    KeyTreeNode *found;
    tree->Find(&found, key);
    if (found != tree->head) return false;
    // The new record object: an empty write record (no bytes in the segment yet).
    void *object = new cGZDBWriteRecordPackedFile(0u, 0u, AsKey(key), this, 1);
    As<ifaces::cIGZPersistDBSerialRecord>(object)->AddRef();
    *out = SubOf(object);
    uint8_t pair[0x14];
    std::memcpy(pair, key, 16);
    std::memcpy(pair + 0x10, &object, sizeof(object));
    As<ifaces::cIGZPersistDBSerialRecord>(object)->AddRef();
    void *scratch;
    tree->Insert(&scratch, pair);
    return true;
}

// ---- Opening records (sub slot 37 and slot 53) ------------------------------------------------------------

namespace {

// The two read-record objects (cGZDBReadRecord.h): backed by a counted block, or reading the file on demand. Their
// arguments: the data (a counted block or a file offset), its size, the key, the file and 1.
cGZDBRecordPackedFile *NewMemoryRecord(void *block, uint32_t size, const uint32_t *key, void *file)
{
    return new cGZDBReadRecordRAM(static_cast<uint32_t *>(block), size, reinterpret_cast<const cGZPersistResourceKey *>(key), file, 1);
}

cGZDBRecordPackedFile *NewFileRecord(uint32_t offset, uint32_t size, const uint32_t *key, void *file)
{
    return new cGZDBReadRecordPackedFile(offset, size, reinterpret_cast<const cGZPersistResourceKey *>(key), file, 1);
}

// A counted block from the global allocator: the count in the first dword (starts at 1 here), the bytes after it.
struct CountedBlock {
    uint32_t *header = nullptr;
    uint8_t *Data() const { return reinterpret_cast<uint8_t *>(header) + 4; }
};

// 0x9a74d0: drops one reference of the counted block; at zero the block goes back to the global allocator.
void ReleaseCountedBlock(uint32_t *&header)
{
    if (header == nullptr) return;
    if (RZAtomicAdd(reinterpret_cast<int32_t *>(header), -1) == 0) RZMemory::GlobalAllocator()->Free(header);
}

} // namespace

void __fastcall PackedFileCompression::ReleaseCountedBlock(uint32_t **slot, void *)
{
    ::ReleaseCountedBlock(*slot);
}

bool cGZDBSegmentPackedFile::DoOpenRecord(const cGZPersistResourceKey &resourceKey, cIGZPersistDBRecord **out, uint32_t mode)
{
    const uint32_t *key = Words(resourceKey);
    cIGZPersistDBRecord *handle = nullptr; // edi
    EnsureLoaded();
    if ((mOpenMode & 3) != 0) {
        if ((mode & 2) != 0) return OpenRecordForWrite(key, reinterpret_cast<void **>(out));
        if ((mode & 1) != 0) {
            KeyTree *tree = &mOpenRecords;
            KeyTreeNode *found;
            tree->Find(&found, key);
            if (found != tree->head) {
                // Already open for writing or reading: a second object sharing the same data.
                cGZDBRecordPackedFile *record = found->record;
                if ((SubOf(record)->GetAccessFlags() & 2) == 0) {
                    const uint32_t kind = record->Kind();
                    if (kind == cGZDBRecordPackedFile::kKindRAM || kind == cGZDBRecordPackedFile::kKindFile) {
                        cGZDBRecordPackedFile *object;
                        if (kind == cGZDBRecordPackedFile::kKindRAM) {
                            auto *shared = static_cast<cGZDBReadRecordRAM *>(record);
                            object = NewMemoryRecord(shared->Block(), shared->DataSize(), key, this);
                        } else {
                            auto *shared = static_cast<cGZDBReadRecordPackedFile *>(record);
                            object = NewFileRecord(shared->FileOffset(), shared->DataSize(), key, this);
                        }
                        handle = SubOf(object);
                        handle->AddRef();
                    }
                }
            } else {
                KeyCopy keyCopy(key);
                const uint32_t *hit = mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB);
                if (hit != nullptr) {
                    uint32_t full = hit[2] & 0x7fffffffu;
                    if (full > hit[1]) {
                        // Stored compressed: decompressed into a counted block that the new object then shares.
                        CountedBlock block;
                        block.header = static_cast<uint32_t *>(RZMemory::Malloc(full + 4));
                        if (block.header != nullptr) {
                            block.header[0] = 0;
                            RZAtomicAdd(reinterpret_cast<int32_t *>(block.header), 1);
                        }
                        void *dataPointer = block.Data();
                        uint32_t sizeValue = full;
                        if (ReadAndDecompress(hit[0], hit[1], full, &dataPointer, &sizeValue)) {
                            cGZDBRecordPackedFile *object = NewMemoryRecord(block.header, sizeValue, key, this);
                            handle = SubOf(object);
                            handle->AddRef();
                        }
                        ReleaseCountedBlock(block.header);
                    } else if (hit[1] <= mSmallRecordLimit) {
                        // A small record: read into a counted block.
                        CountedBlock block;
                        block.header = static_cast<uint32_t *>(RZMemory::Malloc(full + 4));
                        if (block.header != nullptr) {
                            block.header[0] = 0;
                            RZAtomicAdd(reinterpret_cast<int32_t *>(block.header), 1);
                        }
                        if (ReadAt(block.Data(), hit[0], hit[1])) {
                            cGZDBRecordPackedFile *object = NewMemoryRecord(block.header, hit[1], key, this);
                            handle = SubOf(object);
                            handle->AddRef();
                        }
                        ReleaseCountedBlock(block.header);
                    } else {
                        // A big record stays in the file: an object that reads it on demand.
                        cGZDBRecordPackedFile *object = NewFileRecord(hit[0], hit[1], key, this);
                        handle = SubOf(object);
                        handle->AddRef();
                    }
                }
            }
            if (handle != nullptr) {
                void *object = reinterpret_cast<uint8_t *>(handle) - 4;
                uint8_t pair[0x14];
                std::memcpy(pair, key, 16);
                As<ifaces::cIGZPersistDBSerialRecord>(object)->AddRef();
                std::memcpy(pair + 0x10, &object, sizeof(object));
                void *scratch;
                mOpenRecords.Insert(&scratch, pair);
            }
        }
    }
    *out = handle;
    return handle != nullptr;
}

bool cGZDBSegmentPackedFile::OpenRecordForWrite(const uint32_t *key, void **out)
{
    EnsureLoaded();
    if ((mOpenMode & 3) == 0 || (mOpenMode & 2) == 0) return false;
    KeyTree *tree = &mOpenRecords;
    KeyTreeNode *found;
    tree->Find(&found, key);
    if (found != tree->head) return false;
    KeyCopy keyCopy(key);
    const uint32_t *hit = mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB);
    if (hit == nullptr) {
        // No such record yet: a new one.
        return DoCreateNewRecord(*AsKey(key), reinterpret_cast<cIGZPersistDBRecord **>(out));
    }
    uint32_t full = hit[2] & 0x7fffffffu;
    uint8_t *object;
    if (full > hit[1]) {
        // Stored compressed: decompressed into a block and copied into a write record over those bytes.
        void *buffer = nullptr;
        uint32_t length = 0;
        if (!ReadAndDecompress(hit[0], hit[1], full, &buffer, &length)) return false;
        object = reinterpret_cast<uint8_t *>(new cGZDBWriteRecordPackedFile(buffer, length, AsKey(key), this, 1));
        As<ifaces::cIGZPersistDBSerialRecord>(object)->AddRef();
        *out = object != nullptr ? object + 4 : nullptr;
        if (buffer != nullptr) RZMemory::Free(buffer);
    } else {
        object = reinterpret_cast<uint8_t *>(new cGZDBWriteRecordPackedFile(hit[0], hit[1], AsKey(key), this, 1));
        As<ifaces::cIGZPersistDBSerialRecord>(object)->AddRef();
        *out = object != nullptr ? object + 4 : nullptr;
    }
    uint8_t pair[0x14];
    std::memcpy(pair, key, 16);
    std::memcpy(pair + 0x10, &object, sizeof(object));
    As<ifaces::cIGZPersistDBSerialRecord>(object)->AddRef();
    void *scratch;
    tree->Insert(&scratch, pair);
    return true;
}

// ---- Exporting a record to a file (slot 54) and importing a file as a record (slot 21) -------------------------

namespace {

// Deletes the file at the path (PathDelete, 0x1c2e25).
void RemovePath(const cIGZString *path)
{
    PathDelete(path);
}

} // namespace

uint8_t cGZDBSegmentPackedFile::ExportRecord(const uint32_t *key, cIGZString *path)
{
    EnsureLoaded();
    uint32_t remaining = DoGetRecordSize(*AsKey(key)); // the record's size
    uint8_t ok = 0;
    if (remaining == 0xffffffffu) return ok;
    // The directory of the target is made when it is missing.
    cRZString directory;
    directory.Construct();
    appbase::GetModuleDirectory(path, directory.AsInterface());
    if (!inifile::IsCanonicalAbsolutePathString(&directory)) inifile::AbsolutePathString(&directory, &directory);
    if (!as2::DirectoryExists(&directory)) appbase::CreateDirectories(&directory);
    cRZFile file(*path);
    cIGZPersistDBRecord *handle = nullptr;
    bool opened = file.Open(2, 3, 1);
    if (opened) opened = OpenRecord(*AsKey(key), &handle, 1);
    if (opened) {
        void *stream = nullptr;
        if (handle->QueryInterface(0xc56b8f08u, &stream)) {
            ok = 1;
            file.SetLength(0);
            file.SeekToPosition(0);
            alignas(8) uint8_t buffer[0x400];
            while (remaining != 0) {
                uint32_t chunk = remaining < 0x400 ? remaining : 0x400;
                // The next `chunk` bytes of the record into the buffer.
                ok = As<ifaces::cIGZPersistDBSerialRecord>(stream)->GetFieldVoid(buffer, chunk);
                if (ok != 0) ok = file.Write(buffer, chunk) ? 1 : 0;
                remaining -= chunk;
                if (ok == 0) break;
            }
            file.Close();
            CloseRecord(handle);
            As<ifaces::cIGZPersistDBSerialRecord>(stream)->Release();
        }
        handle->Release();
    }
    if (ok == 0) RemovePath(path);
    directory.Destruct();
    return ok;
}

uint8_t cGZDBSegmentPackedFile::ImportFile(const uint32_t *key, cIGZString *path)
{
    mLock.Lock();
    uint8_t result = 0;
    EnsureLoaded();
    if ((mOpenMode & 3) != 0 && (mOpenMode & 2) != 0) {
        KeyTree *tree = &mOpenRecords;
        KeyTreeNode *found;
        tree->Find(&found, key);
        if (found == tree->head) {
            uint32_t keyCopy[4];
            std::memcpy(keyCopy, key, sizeof(keyCopy));
            EnsureStore();
            uint32_t removed[3];
            if (mIndex->RemoveRecord(AsKey(keyCopy), removed, mMatchFlagA, mMatchFlagB)) {
                AdjustRefs(key[0], key[1], false);
                AddFreeRangeTo(removed[0], removed[1], (removed[2] >> 31) ^ 1u);
                mIndexDirty = 1;
            }
            cRZFile file(*path);
            if (file.Open(1, 2, 1)) {
                uint32_t length = file.Length();
                if (length != 0) {
                    if (PassesFilter(key, length)) {
                        // The whole file is read and stored compressed when that pays off.
                        uint8_t *whole = static_cast<uint8_t *>(RZMemory::Malloc(length + 2));
                        void *compressed = nullptr;
                        uint32_t compressedSize = 0;
                        whole[length] = 0;
                        whole[length + 1] = 0;
                        if (file.Read(whole, length) && PackedFileCompression::TryCompress(whole, length, &compressed, &compressedSize)) {
                            uint32_t offset = 0;
                            if (AllocateSpace(&offset, compressedSize)) {
                                if (WriteAt(compressed, offset, compressedSize) != 0) {
                                    uint32_t record[3] = {offset, compressedSize, length & 0x7fffffffu};
                                    AdjustRefs(key[0], key[1], true);
                                    mIndex->AddRecord(AsKey(keyCopy), record);
                                    mIndexDirty = 1;
                                    result = 1;
                                } else if (offset != 0 && compressedSize != 0) {
                                    RangeTree::AddRange(&mFreeRanges, offset, compressedSize);
                                    mFreeRangesDirty = 1;
                                }
                            }
                            if (compressed != nullptr) RZMemory::Free(compressed);
                        }
                        RZMemory::Free(whole);
                    }
                    if (result == 0) {
                        // Stored as it is, in chunks of 0x4000 bytes.
                        uint32_t offset = 0;
                        if (AllocateSpace(&offset, length)) {
                            uint8_t *chunk = static_cast<uint8_t *>(RZMemory::Malloc(0x4000));
                            file.SeekToPosition(0);
                            uint8_t ok = 1;
                            uint32_t done = 0, at = offset;
                            while (ok != 0) {
                                uint32_t count = done + 0x4000 <= length ? 0x4000 : length - done;
                                ok = file.Read(chunk, count) ? 1 : 0;
                                if (ok != 0) {
                                    ok = WriteAt(chunk, at, count);
                                    done += count;
                                    at += count;
                                }
                                if (done >= length) break;
                            }
                            if (ok != 0) {
                                uint32_t record[3] = {offset, length, length & 0x7fffffffu};
                                mIndex->AddRecord(AsKey(keyCopy), record);
                                AdjustRefs(key[0], key[1], true);
                                mIndexDirty = 1;
                                result = ok;
                            } else if (offset != 0) {
                                RangeTree::AddRange(&mFreeRanges, offset, length);
                                mFreeRangesDirty = 1;
                            }
                            if (chunk != nullptr) RZMemory::Free(chunk);
                        }
                    }
                }
                file.Close();
            }
        }
    }
    mLock.Unlock();
    return result;
}
