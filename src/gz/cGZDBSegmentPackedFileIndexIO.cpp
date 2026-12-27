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
#include "gz/cIGZPersistDBSegmentNamespace.h"
#include "gz/cIGZPersistResourceKeyList.h"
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
#include "ifaces/cGZDBSegmentPackedFile.h"

using namespace gz_dbsegment_detail;

// ---- Close, reopen, record counts and the copy slots (the large helpers stay original code) ----------------------

// ---- The index from the segment cache (0x9ae5c0) ---------------------------------------------------------------------

namespace {

// A free range as the cache stores it. The vector the original reads them into is not zeroed (0x9a6b40 only allocates),
// so the element's constructor leaves it alone.
struct CachedRange {
    uint32_t start;
    uint32_t length;
    CachedRange() {}
};
static_assert(sizeof(CachedRange) == 8, "cached free range");

template <typename Index> ifaces::cIGZDBPFIndex *AsIndex(Index *index)
{
    return reinterpret_cast<ifaces::cIGZDBPFIndex *>(static_cast<cIGZDBPFIndex *>(index));
}

} // namespace

uint8_t cGZDBSegmentPackedFile::LoadCachedIndex()
{
    cGZPersistResourceKey key{0x86d4a89u, 0, StringKeyParser::Crc32(mPath.mString.c_str(), 1), 0};
    void *record = nullptr;
    uint8_t result = 0;
    void *cache = mSegmentCache;
    if (cache != nullptr && As<ifaces::cIGZPersistDBSegment>(cache)->OpenRecord(&key, &record, 1)) {
        auto read = [record](void *to, uint32_t size) { return As<ifaces::cIGZPersistDBRecord>(record)->ReadBytes(to, size); };
        uint32_t stamp = 0;
        bool loaded = [&]() {
            uint32_t word = 0;
            if (!read(&word, 4) || word != 3) return false;
            stamp = GetSegmentChangeID();
            if (!read(&word, 4) || word != stamp) return false;
            mBaseOffset = 0;
            if (!read(&mHeader, sizeof(mHeader)) || !CheckExtents()) return false;
            mHeaderDirty = 0;
            if (mIndex != nullptr) mIndex->DeletingDestructor(1);
            mIndex = nullptr;
            {
                std::vector<cGZDBPFIndexEntry> entries(mHeader.indexCount);
                const uint32_t count = static_cast<uint32_t>(entries.size());
                if (!read(entries.data(), count * static_cast<uint32_t>(sizeof(cGZDBPFIndexEntry)))) return false;
                bool taken = false;
                if (mHeader.indexCount >= 0x40) {
                    mIndex = AsIndex(new cGZDBPFIndexCompressed);
                    taken = mIndex->SetEntries(entries.data(), count, mNamespace);
                }
                if (!taken) {
                    if (mIndex != nullptr) mIndex->DeletingDestructor(1);
                    mIndex = AsIndex(new cGZDBPFIndexStatic);
                    mIndex->SetEntries(entries.data(), count, mNamespace);
                }
                RebuildRefs();
                mIndexDirty = 0;
            }
            mIndex->AllEntriesWithin(0, As<ifaces::cIGZFile>(&mFile)->Length());
            ClearRanges(&mFreeRanges);
            ClearRanges(&mPendingFreeRanges);
            uint32_t ranges = 0;
            if (!read(&ranges, 4)) return false;
            {
                std::vector<CachedRange> cached(ranges);
                if (!read(cached.data(), static_cast<uint32_t>(cached.size() * sizeof(CachedRange)))) return false;
                // ORIGINAL-BUG: the header's count decides how many are taken, not the count the cache gave.
                const CachedRange *range = cached.data();
                for (uint32_t i = 0; i < mHeader.holeCount; ++i) Ranges(&mFreeRanges).try_emplace(range[i].start, range[i].length);
                mFreeRangesDirty = 0;
            }
            if (mHeader.holeOffset != 0 && (mHeader.holeOffset < 0x60 || mHeader.holeOffset >= As<ifaces::cIGZFile>(&mFile)->Length()))
                return false;
            return mHeader.holeCount == mHeader.holeSize >> 3;
        }();
        if (loaded) {
            mFileStamp = stamp;
            result = 1;
        }
        As<ifaces::cIGZPersistDBRecord>(record)->Close();
    }
    if (record != nullptr) As<ifaces::cIGZPersistDBRecord>(record)->Release();
    return result;
}

void cGZDBSegmentPackedFile::SaveCachedIndex()
{
    static const uint32_t kCacheVersion = 3;
    cGZPersistResourceKey key{0x86d4a89u, 0, StringKeyParser::Crc32(mPath.mString.c_str(), 1), 0};
    void *cache = mSegmentCache;
    if (cache == nullptr) return;
    void *record = nullptr;
    if (As<ifaces::cIGZPersistDBSegment>(cache)->OpenRecord(&key, &record, 2)) {
        As<ifaces::cIGZPersistDBRecord>(record)->SetSize(0);
        auto write = [record](const void *from, uint32_t size) {
            return As<ifaces::cIGZPersistDBRecord>(record)->WriteBytes(from, size);
        };
        bool written = [&]() {
            if (!write(&kCacheVersion, 4)) return false;
            const uint32_t stamp = GetSegmentChangeID();
            if (!write(&stamp, 4)) return false;
            if (!write(&mHeader, sizeof(mHeader))) return false;
            if (mHeader.indexCount != 0) {
                std::vector<cGZDBPFIndexEntry> entries(mHeader.indexCount);
                mIndex->CopyEntries(entries.data(), mNamespace);
                const uint32_t count = static_cast<uint32_t>(entries.size());
                if (!write(entries.data(), count * static_cast<uint32_t>(sizeof(cGZDBPFIndexEntry)))) return false;
            }
            std::vector<CachedRange> ranges(mFreeRanges.size);
            CachedRange *out = ranges.data();
            for (const auto &range : Ranges(&mFreeRanges)) {
                out->start = range.first;
                out->length = range.second;
                ++out;
            }
            const uint32_t count = static_cast<uint32_t>(ranges.size());
            return write(&count, 4) && write(ranges.data(), count * static_cast<uint32_t>(sizeof(CachedRange)));
        }();
        if (written)
            As<ifaces::cIGZPersistDBRecord>(record)->Close();
        else
            As<ifaces::cIGZPersistDBRecord>(record)->Abort();
    }
    if (record != nullptr) As<ifaces::cIGZPersistDBRecord>(record)->Release();
}

// ---- Flush's commit steps: the index and the free ranges into the file (0x9b1d50, 0x9b1a70) -------------------------

uint8_t cGZDBSegmentPackedFile::WriteIndex()
{
    const uint32_t version = GetIndexMinorVersion();
    const uint32_t words = version == 1 ? 5 : version == 2 ? 6 : 0;
    if ((mOpenMode & 3) == 0 || (mOpenMode & 2) == 0 || mIndexDirty == 0) return 1;
    const uint32_t count = mIndex->GetCount();
    const uint32_t oldSize = mHeader.indexSize;
    mHeaderDirty = 1;
    const uint32_t size = count * words * 4;
    if (size == 0) {
        const bool added = AddFreeRangeTo(mHeader.indexOffset, oldSize, 0);
        mHeader.indexSize = 0;
        mHeader.indexCount = 0;
        mHeader.indexOffset = 0;
        return added ? 1 : 0;
    }
    if (size != oldSize || (mOptions & 0x10) != 0) {
        if (mHeader.indexOffset != 0 && oldSize != 0) {
            RangeTree::AddRange((mOptions & 0x10) != 0 ? &mPendingFreeRanges : &mFreeRanges, mHeader.indexOffset, oldSize);
            mFreeRangesDirty = 1;
        }
        mHeader.indexCount = 0;
        mHeader.indexOffset = 0;
        mHeader.indexSize = 0;
        if (!AllocateSpaceUnlocked(&mHeader.indexOffset, size)) {
            mHeader.indexSize = 0;
            mHeader.indexOffset = 0;
            return 0;
        }
    }
    mHeader.indexCount = count;
    mHeader.indexSize = size;
    uint8_t written;
    {
        std::vector<uint32_t> entries;
        mIndex->WriteIndexEntries(&entries, mNamespace, version);
        written = WriteAt(entries.data(), mHeader.indexOffset, mHeader.indexSize);
    }
    if (written != 0 || mHeader.indexOffset == 0) return written;
    if (mHeader.indexSize != 0) {
        RangeTree::AddRange(&mFreeRanges, mHeader.indexOffset, mHeader.indexSize);
        mFreeRangesDirty = 1;
    }
    mHeader.indexSize = 0;
    mHeader.indexCount = 0;
    mHeader.indexOffset = 0;
    return written;
}

uint8_t cGZDBSegmentPackedFile::WriteHoles()
{
    uint8_t result = 1;
    mSwapRangesOnFlush = 0;
    if ((mOpenMode & 3) == 0 || (mOpenMode & 2) == 0 || mFreeRangesDirty == 0) return 1;
    mHeaderDirty = 1;
    auto *file = As<ifaces::cIGZFile>(&mFile);
    const uint32_t length = file->Length();
    auto &ranges = Ranges(&mFreeRanges);
    if (mFreeRanges.size != 0) {
        const auto last = std::prev(ranges.end());
        if (last->second + last->first >= length) {
            file->SetLength(last->first);
            ranges.erase(last);
        }
    }
    if ((mFreeRanges.size + mPendingFreeRanges.size) * 8 != mHeader.holeSize || (mOptions & 0x10) != 0) {
        bool allocate = true;
        if (mHeader.holeSize != 0) {
            result = AddFreeRangeTo(mHeader.holeOffset, mHeader.holeSize, 0) ? 1 : 0;
            if (result != 0) {
                mHeader.holeOffset = 0;
                mHeader.holeSize = 0;
                mHeader.holeCount = 0;
            } else {
                allocate = false;
            }
        }
        if (allocate && (mFreeRanges.size != 0 || mPendingFreeRanges.size != 0)) {
            mHeader.holeSize = (mPendingFreeRanges.size + mFreeRanges.size) * 8;
            result = AllocateSpaceUnlocked(&mHeader.holeOffset, mHeader.holeSize) ? 1 : 0;
        }
    }
    mSwapRangesOnFlush = 1;
    Ranges(&mSpareFreeRanges) = Ranges(&mFreeRanges);
    for (const auto &range : Ranges(&mPendingFreeRanges)) RangeTree::AddRange(&mSpareFreeRanges, range.first, range.second);
    if (result != 0 && mSpareFreeRanges.size != 0) {
        const uint32_t count = mSpareFreeRanges.size;
        mHeader.holeCount = count;
        mHeader.holeSize = count * 8;
        std::vector<CachedRange> holes(count);
        CachedRange *out = holes.data();
        for (const auto &range : Ranges(&mSpareFreeRanges)) {
            out->start = range.first;
            out->length = range.second;
            ++out;
        }
        return WriteAt(holes.data(), mHeader.holeOffset, mHeader.holeSize);
    }
    mHeader.holeCount = 0;
    mHeader.holeOffset = 0;
    mHeader.holeSize = 0;
    return result;
}

// ---- Committing a written record into the file (0x9b1fe0) --------------------------------------------------------------

uint8_t cGZDBSegmentPackedFile::StoreWrittenRecord(cGZDBRecordPackedFile *record, const uint32_t *key)
{
    if ((mOpenMode & 3) == 0 || (mOpenMode & 2) == 0) return 0;
    cGZPersistResourceKey keyCopy;
    std::memcpy(&keyCopy, key, sizeof(keyCopy));
    EnsureStore();
    cGZDBPFIndexRecord removed;
    if (mIndex->RemoveRecord(&keyCopy, &removed.offset, mMatchFlagA, mMatchFlagB) != 0) {
        AdjustRefs(key[0], key[1], false);
        AddFreeRangeTo(removed.offset, removed.size, static_cast<uint8_t>((removed.memSize >> 31) ^ 1));
        mIndexDirty = 1;
    }
    const uint32_t size = record->GetSize();
    if (size == 0) {
        cGZDBPFIndexRecord empty{0, 0, 0};
        mIndex->AddRecord(&keyCopy, &empty.offset);
        AdjustRefs(key[0], key[1], true);
        mIndexDirty = 1;
        return 1;
    }
    if (PassesFilter(key, size)) {
        auto *allocator = &ts2_rva_10cb098;
        auto *data = static_cast<uint8_t *>(allocator->Malloc(size + 2, 0));
        data[size] = 0;
        data[size + 1] = 0;
        void *compressed = nullptr;
        uint32_t compressedSize = 0;
        bool stored = false;
        if (record->SeekAbsolute(0) && record->GetFieldVoid(data, size) &&
            PackedFileCompression::TryCompress(data, size, &compressed, &compressedSize)) {
            uint32_t offset = 0;
            if (AllocateSpace(&offset, compressedSize) != 0) {
                if (WriteAt(compressed, offset, compressedSize) != 0) {
                    cGZDBPFIndexRecord entry{offset, compressedSize, size & 0x7fffffffu};
                    AdjustRefs(key[0], key[1], true);
                    mIndex->AddRecord(&keyCopy, &entry.offset);
                    mIndexDirty = 1;
                    stored = true;
                } else if (offset != 0 && compressedSize != 0) {
                    RangeTree::AddRange(&mFreeRanges, offset, compressedSize);
                    mFreeRangesDirty = 1;
                }
            }
            if (compressed != nullptr) allocator->Free(compressed);
        }
        if (data != nullptr) allocator->Free(data);
        if (stored) return 1;
    }
    uint32_t offset = 0;
    if (AllocateSpace(&offset, size) == 0) return 0;
    // Only the write record (kind 3) can copy its bytes into the segment.
    const uint8_t copied = record->Kind() == cGZDBRecordPackedFile::kKindMemory &&
                           static_cast<cGZDBWriteRecordPackedFile *>(record)->FlushToSegment(offset, size);
    if (copied != 0) {
        cGZDBPFIndexRecord entry{offset, size, size & 0x7fffffffu};
        mIndex->AddRecord(&keyCopy, &entry.offset);
        // ORIGINAL-BUG: a record stored uncompressed counts its references down; the other two paths count them up.
        AdjustRefs(key[0], key[1], false);
        mIndexDirty = 1;
        return copied;
    }
    if (offset != 0) {
        RangeTree::AddRange(&mFreeRanges, offset, size);
        mFreeRangesDirty = 1;
    }
    return 0;
}

// ---- The readers of the file's own header, index, free ranges and compression directory (Open's fallback) ------------

uint32_t cGZDBSegmentPackedFile::FindHeader()
{
    // The marker is kept with its first byte inverted (as the original keeps it, so it is not found in the program
    // itself), and put right before the search.
    static const char kMarkerStored[16] = {'\x7f', '\x9d', '\x88', '\xec', '\x8f', '\x24', '\x03', '\x6c',
                                           '\xc9', '\xa6', '\x31', '\x56', '\x5b', '\xcf', '\x77', '\x22'};
    uint32_t found = 0xffffffffu;
    auto *file = As<ifaces::cIGZFile>(&mFile);
    const bool wasOpen = file->IsOpen() != 0;
    if (!wasOpen) {
        file->SetPath(mPath.AsInterface());
        file->Open(1, 2, 1);
    }
    if (file->IsOpen() == 0) return found;
    if (file->Length() > 0x10) {
        std::string chunk(0x200, '\0');
        std::string marker(kMarkerStored, sizeof(kMarkerStored));
        marker[0] = static_cast<char>(~marker[0]);
        uint32_t got = 0x200;
        file->SeekToBegin();
        while (got == 0x200) {
            const int32_t chunkAt = file->Position();
            got = 0x200;
            if (file->ReadWithCount(chunk.data(), &got) == 0) break;
            chunk.resize(got);
            const size_t index = chunk.find(marker);
            if (index != std::string::npos) {
                found = static_cast<uint32_t>(chunkAt) + 0x10 + static_cast<uint32_t>(index);
                const int32_t back = file->Position();
                file->SeekToPosition(static_cast<int32_t>(found));
                char magic[4];
                if (file->Read(magic, 4) != 0 && std::memcmp(magic, "DBPF", 4) == 0) break;
                file->SeekToPosition(back);
            }
            file->SeekToRelativePosition(-0x10);
        }
    }
    if (!wasOpen) file->Close();
    return found;
}

uint8_t cGZDBSegmentPackedFile::ReadHeader()
{
    static bool sSearched = false; // the original's byte at 0x10f5034
    auto *file = As<ifaces::cIGZFile>(&mFile);
    if (static_cast<uint32_t>(file->SeekToPosition(static_cast<int32_t>(mBaseOffset))) != mBaseOffset) return 0;
    if (file->Read(&mHeader, sizeof(mHeader)) == 0) return 0;
    const uint32_t major = mHeader.majorVersion, minor = mHeader.minorVersion;
    if (major == 0 || (major == 1 && minor == 0)) mHeader.indexMinorVersion = 1;
    if (major == 0 || (major == 1 && minor < 2)) mHeader.groupInfo = 0;
    if (CheckExtents()) return 1;
    mBaseOffset = FindHeader();
    if (mBaseOffset == 0xffffffffu) {
        mBaseOffset = 0;
        return 0;
    }
    if (sSearched) return 0;
    sSearched = true;
    const uint8_t result = ReadHeader();
    sSearched = false;
    return result;
}

uint8_t cGZDBSegmentPackedFile::ReadIndex()
{
    const uint32_t version = GetIndexMinorVersion();
    const uint32_t words = version == 1 ? 5 : version == 2 ? 6 : 0;
    const uint32_t count = mHeader.indexCount;
    if (count == 0) {
        if (mIndex == nullptr) mIndex = AsIndex(new cGZDBPFIndexModifiable);
        return 1;
    }
    auto *file = As<ifaces::cIGZFile>(&mFile);
    const uint32_t indexAt = mBaseOffset + mHeader.indexOffset;
    if (static_cast<uint32_t>(file->SeekToPosition(static_cast<int32_t>(indexAt))) != mBaseOffset + mHeader.indexOffset) return 0;
    std::vector<uint32_t> buffer(count * words);
    if (file->Read(buffer.data(), mHeader.indexCount * words * 4) == 0) return 0;
    ifaces::cIGZDBPFIndex *old = mIndex;
    if (old != nullptr) old->DeletingDestructor(1);
    bool taken = false;
    if (mHeader.indexCount >= 0x40) {
        mIndex = AsIndex(new cGZDBPFIndexCompressed);
        taken = mIndex->SetEntriesFromIndex(buffer.data(), mHeader.indexCount, mNamespace, version) != 0;
    }
    if (!taken) {
        // ORIGINAL-BUG: below 0x40 entries the old index, deleted above but still in +0x30, is deleted a second time.
        if (mIndex != nullptr) mIndex->DeletingDestructor(1);
        mIndex = AsIndex(new cGZDBPFIndexStatic);
        mIndex->SetEntriesFromIndex(buffer.data(), mHeader.indexCount, mNamespace, version);
    }
    RebuildRefs();
    mIndex->AllEntriesWithin(0, file->Length());
    mIndexDirty = 0;
    return 1;
}

uint8_t cGZDBSegmentPackedFile::ReadHoles()
{
    if (mHeader.holeCount == 0) return 1;
    auto *file = As<ifaces::cIGZFile>(&mFile);
    const uint32_t holesAt = mBaseOffset + mHeader.holeOffset;
    if (static_cast<uint32_t>(file->SeekToPosition(static_cast<int32_t>(holesAt))) != mHeader.holeOffset + mBaseOffset) return 0;
    std::vector<CachedRange> holes(mHeader.holeCount);
    if (file->Read(holes.data(), mHeader.holeCount << 3) == 0) return 0;
    ClearRanges(&mFreeRanges);
    ClearRanges(&mPendingFreeRanges);
    for (uint32_t i = 0; i < mHeader.holeCount; ++i) Ranges(&mFreeRanges).try_emplace(holes[i].start, holes[i].length);
    bool fine = mHeader.holeOffset == 0 || (mHeader.holeOffset >= 0x60 && mHeader.holeOffset < file->Length());
    fine = fine && mHeader.holeCount == mHeader.holeSize >> 3;
    if (!fine && mAcceptBadHoles == 0) return 0;
    mFreeRangesDirty = 0;
    return 1;
}

uint8_t cGZDBSegmentPackedFile::ReadCompressionDirectory()
{
    const uint32_t version = mHeader.indexMinorVersion;
    cGZPersistResourceKey key{0xe86b1eefu, 0xe86b1eefu, 0x286b1f03u, 0};
    uint32_t size = 0;
    size = DoReadRecord(key, nullptr, &size);
    if (size == 0xffffffffu) return 1;
    auto *allocator = &ts2_rva_10cb098;
    auto *block = static_cast<uint32_t *>(allocator->Malloc(size + 4, 0));
    uint8_t result = 0;
    if (DoReadRecord(key, block, &size) != 0) {
        const uint32_t stride = version == 2 ? 20 : 16;
        auto *keyMap = static_cast<cIGZPersistDBSegmentNamespace *>(mNamespace);
        const uint32_t *entry = block;
        for (uint32_t left = size / stride; left != 0; --left) {
            const uint32_t resourceWords = mHeader.indexMinorVersion == 2 ? 1 : 0;
            cGZPersistResourceKey record{entry[0], entry[1], entry[2], resourceWords != 0 ? entry[3] : 0};
            const uint32_t memSize = entry[3 + resourceWords];
            entry += 4 + resourceWords;
            if (keyMap != nullptr) keyMap->MapKeyOnLoad(&record, &record);
            mIndex->SetRecordMemSize(&record, memSize);
        }
        result = 1;
    }
    if (block != nullptr) allocator->Free(block);
    return result;
}

uint8_t cGZDBSegmentPackedFile::CloseFile(uint32_t flush)
{
    uint8_t result;
    uint8_t needCommit = 0;
    uint8_t state = mOpenMode;
    if ((state & 3) != 0) {
        if ((state & 2) != 0) {
            result = FlushOpenRecords() ? 1 : 0;
            if ((flush & 0xff) != 0 && result != 0) {
                needCommit = (mIndexDirty != 0 || mFreeRangesDirty != 0 || mHeaderDirty != 0) ? 1 : 0;
                result = Flush();
            }
            As<ifaces::cIGZFile>(&mFile)->Close();
            std::memset(&mOpenMode, 0, 4);
            // 0x9b0670: the index and the free ranges into the segment cache.
            if (needCommit != 0) SaveCachedIndex();
        } else {
            result = 1;
            As<ifaces::cIGZFile>(&mFile)->Close();
            std::memset(&mOpenMode, 0, 4);
        }
    } else {
        result = 1;
    }
    if (mIndex != nullptr) mIndex->DeletingDestructor(1);
    mIndex = nullptr;
    if (auto *map = static_cast<RefMap *>(mTypeRefs)) {
        delete map;
        mTypeRefs = nullptr;
    }
    if (auto *map = static_cast<RefMap *>(mGroupRefs)) {
        delete map;
        mGroupRefs = nullptr;
    }
    ClearRanges(&mFreeRanges.head);
    ClearRanges(&mPendingFreeRanges.head);
    return result;
}

uint8_t cGZDBSegmentPackedFile::Close()
{
    return CloseFile(1);
}

uint8_t cGZDBSegmentPackedFile::ReopenIfDirty()
{
    if (IsDirty() == 0) return 1;
    if ((mOptions & 0x10) == 0) return 0;
    uint8_t state = mOpenMode;
    if (CloseFile(0) == 0) return 0;
    return Open((state & 1) != 0, (state & 2) != 0);
}

uint8_t cGZDBSegmentPackedFile::Compact()
{
    mLock.Lock();
    EnsureLoaded();
    uint8_t result = 0;
    if (mCompacting == 0 && (mOpenMode & 3) != 0) {
        mCompacting = 1;
        result = CompactBody();
        mCompacting = 0;
    }
    mLock.Unlock();
    return result;
}

uint8_t cGZDBSegmentPackedFile::CompactBody()
{
    // Pending ranges join the free ranges.
    for (const auto &range : Ranges(&mPendingFreeRanges)) RangeTree::AddRange(&mFreeRanges, range.first, range.second);
    ClearRanges(&mPendingFreeRanges);

    if (mFreeRanges.size == 0) {
        if (mHeader.holeCount == 0) return 1;
        if (mHeader.holeOffset != 0 && mHeader.holeSize != 0) {
            // +0x184 (mFreeRanges), or +0x18c (mPendingFreeRanges) when bit 4 of mOptions is set.
            RangeTree &tree = (mOptions & 0x10u) != 0 ? mPendingFreeRanges : mFreeRanges;
            RangeTree::AddRange(&tree, mHeader.holeOffset, mHeader.holeSize);
            mFreeRangesDirty = 1;
        }
        mHeader.holeCount = 0;
        mHeader.holeOffset = 0;
        mHeader.holeSize = 0;
        mHeaderDirty = 1;
        if (mFreeRanges.size == 0 && mPendingFreeRanges.size == 0) return 1;
    }

    if ((mOpenMode & 2) == 0 || mOpenRecords.size != 0) return 0;

    if (mIndex->IsEmpty()) {
        ClearRanges(&mFreeRanges);
        ClearRanges(&mPendingFreeRanges);
        mHeader.holeCount = 0;
        mHeader.indexCount = 0;
        mHeader.indexOffset = 0;
        mHeader.indexSize = 0;
        mHeaderDirty = 1;
        mHeader.holeOffset = 0;
        mHeader.holeSize = 0;
        Flush();
        As<ifaces::cIGZFile>(&mFile)->SetLength(sizeof(DBPFHeader));
        return 1;
    }

    // The rewritten file goes next to this one, under names made from the prefix.
    uint8_t result = 0;
    cRZString pathB("TempDBSegmentPackedFile_");
    cRZString pathA("TempDBSegmentPackedFile_");
    cRZString directory;
    appbase::GetModuleDirectory(mPath.AsInterface(), directory.AsInterface());
    if (MakeTempFileIn(directory.AsInterface(), pathB.AsInterface(), nullptr)) {
        if (MakeTempFileIn(directory.AsInterface(), pathA.AsInterface(), nullptr)) {
            if (cRZFile::PathExists(*pathA.AsInterface())) PathDelete(pathA.AsInterface());
            auto *temp = new cGZDBSegmentPackedFile;
            cIGZDBSegmentPackedFile *tempFile = temp;
            tempFile->AddRef();
            if (tempFile->Init()) {
                cGZPersistDBSegment *tempSub = temp;
                auto *thisFile = As<ifaces::cIGZFile>(&mFile);
                tempFile->SetPath(*pathB.AsInterface());
                tempFile->SetBuffering(0x1000, 0x10000);
                tempSub->SetNamespace(mNamespace);
                tempFile->SetCompressAll(0);
                if (tempSub->Open(true, true)) {
                    thisFile->SetBuffering(0x1000, 0x10000);
                    uint32_t size = mIndex->GetTotalSize();
                    uint32_t where;
                    if (tempFile->AllocateSpace(&where, size)) temp->AddFreeRangeTo(where, size, 1);
                    uint32_t copied = CopyRecordsTo(tempSub, 0, 0, 1);
                    uint32_t count = mIndex->GetResourceKeyList(nullptr, nullptr);
                    if (copied == count) {
                        tempFile->SetOptions(2);
                        if (tempSub->Close()) {
                            tempFile->Shutdown();
                            uint32_t saved = mOptions;
                            mOptions = saved & ~1u;
                            if (Close()) {
                                // The segment cache forgets the entry it keeps for this path.
                                cGZPersistResourceKey key{0x86d4a89u, 0, StringKeyParser::Crc32(mPath.mString.c_str(), 1), 0};
                                if (mSegmentCache != nullptr) {
                                    As<ifaces::cIGZPersistDBSegment>(mSegmentCache)->DeleteRecord(&key);
                                }
                                if (cRZFile::MovePath(*mPath.AsInterface(), *pathA.AsInterface())) {
                                    if (cRZFile::MovePath(*pathB.AsInterface(), *mPath.AsInterface())) {
                                        result = Open(true, true);
                                    } else {
                                        cRZFile::MovePath(*pathA.AsInterface(), *mPath.AsInterface());
                                    }
                                }
                            }
                            mOptions = saved;
                        }
                    }
                    if (tempSub->IsOpen()) tempSub->Close();
                    thisFile->SetBuffering(static_cast<int32_t>(mReadBufferSize), static_cast<int32_t>(mWriteBufferSize));
                    tempFile->Shutdown();
                } else {
                    tempFile->Shutdown();
                }
            }
            tempFile->Release();
            if (cRZFile::PathExists(*pathA.AsInterface())) PathDelete(pathA.AsInterface());
        }
        if (cRZFile::PathExists(*pathB.AsInterface())) PathDelete(pathB.AsInterface());
    }
    return result;
}

// The key-list filter, which CopyRecordsTo's callers pass as a plain dword.
uint32_t cGZDBSegmentPackedFile::DoGetRecordCount(cIGZPersistResourceKeyFilter *filter)
{
    if (filter != nullptr) return DoGetResourceKeyList(nullptr, filter);
    LoadStoreIfAbsent(this);
    ifaces::cIGZDBPFIndex *store = mIndex;
    if (store == nullptr) return 0;
    return store->GetCount();
}

uint32_t cGZDBSegmentPackedFile::DoGetResourceKeyList(cIGZPersistResourceKeyList *list,
                                                      cIGZPersistResourceKeyFilter *filter)
{
    LoadStoreIfAbsent(this);
    ifaces::cIGZDBPFIndex *store = mIndex;
    if (store == nullptr) return 0;
    return store->GetResourceKeyList(list, reinterpret_cast<ifaces::cIGZPersistResourceKeyFilter *>(filter));
}

bool cGZDBSegmentPackedFile::DoTestForRecord(const cGZPersistResourceKey &record)
{
    LoadStoreIfAbsent(this);
    if (mIndex == nullptr) return false;
    const uint32_t *key = Words(record);
    KeyCopy keyCopy(key);
    if (mIndex->FindRecord(keyCopy.Get(), mMatchFlagA, mMatchFlagB) != nullptr) return true;
    KeyTree *tree = &mOpenRecords;
    KeyTreeNode *found;
    tree->Find(&found, key);
    return found != tree->head;
}

uint32_t cGZDBSegmentPackedFile::CopyRecordsTo(cIGZPersistDBSegment *other, cIGZPersistResourceKeyFilter *filter, uint32_t byteA, uint32_t byteB)
{
    mLock.Lock();
    Lock();
    uint32_t copied = 0;
    other->Lock();
    {
        // The key list lives in this scope so its block goes back to the allocator service after both segments unlock
        // and before the segment lock is released, as the original orders it.
        cIGZPersistResourceKeyList keys;
        if ((byteA & 0xff) != 0) {
            other->GetResourceKeyList(&keys, filter);
        } else {
            DoGetResourceKeyList(&keys, filter);
        }
        for (uint32_t i = 0; i < keys.size(); ++i) {
            uint8_t ok = CopyOneRecord(other, Words(keys[i]), byteA, byteB);
            if (ok != 0) ++copied;
        }
        other->Unlock();
        Unlock();
    }
    mLock.Unlock();
    return copied;
}

uint8_t cGZDBSegmentPackedFile::CopyOneRecord(void *other, const uint32_t *key, uint32_t intoThisWord, uint32_t keepWord)
{
    const uint8_t intoThis = static_cast<uint8_t>(intoThisWord);
    const uint8_t keep = static_cast<uint8_t>(keepWord);
    mLock.Lock();
    cIGZPersistDBSegment *mine = this;
    auto *theirs = static_cast<cIGZPersistDBSegment *>(other);
    const cGZPersistResourceKey &rkey = *AsKey(key);
    auto *allocator = &ts2_rva_10cb098;
    cIGZPersistDBSegment *source = intoThis != 0 ? theirs : mine;
    uint8_t result = 0;
    if (source->TestForRecord(rkey)) {
        bool plain = true;
        void *packed = nullptr;
        if (theirs->QueryInterface(cIGZDBSegmentPackedFile::kIid, &packed)) {
            // The packed source and destination: the other file's packed interface and this file, either way round.
            auto *otherFile = static_cast<cIGZDBSegmentPackedFile *>(packed);
            cIGZDBSegmentPackedFile *thisFile = this;
            cIGZDBSegmentPackedFile *from = intoThis != 0 ? otherFile : thisFile;
            cIGZDBSegmentPackedFile *to = intoThis != 0 ? thisFile : otherFile;
            if (from->IsRecordCompressed(key)) {
                uint32_t stored = from->GetRecordStoredSize(key);
                const uint32_t full = intoThis != 0 ? theirs->GetRecordSize(rkey) : LookupRecordEnd(key);
                if (stored != 0xffffffffu) {
                    void *data = allocator->Malloc(stored, 0);
                    if (from->ReadRecordData(key, data, &stored) != 0xffffffffu && to->WriteRecordData(key, data, stored) != 0) {
                        to->SetRecordFullSize(key, 1, full);
                        if (keep == 0) source->DeleteRecord(rkey);
                        result = 1;
                        plain = false;
                    }
                    if (data != nullptr) allocator->Free(data);
                }
            }
            otherFile->Release();
        }
        if (plain) {
            uint32_t size = source->GetRecordSize(rkey);
            if (size != 0xffffffffu) {
                void *data = allocator->Malloc(size, 0);
                cIGZPersistDBSegment *destination = intoThis != 0 ? mine : theirs;
                if (source->ReadRecord(rkey, data, &size) != 0 && destination->WriteRecord(rkey, data, size)) {
                    if (keep == 0) source->DeleteRecord(rkey);
                    result = 1;
                }
                if (data != nullptr) allocator->Free(data);
            }
        }
    }
    mLock.Unlock();
    return result;
}
