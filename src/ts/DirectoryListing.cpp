#include "rz/PathFileOps.h"
#include "ts/DirectoryListing.h"

#include "game/import_slots.h"
#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZString.h"
#include "rz/DirectoryScan.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFileName.h"

#include <cstring>
#include <new>
#include <string>

#include <windows.h>
#include "ifaces/cIGZPersistResourceManager.h"

namespace {

constexpr IatSlot kIatGetVolumeInformationA = &ts2_rva_d9a220;

void Append(std::vector<char> &block, const char *text, size_t size)
{
    block.insert(block.end(), text, text + size);
}

} // namespace

DirectoryListing::DirectoryListing(const cRZString *path, ifaces::cIGZPersistResourceManager *system)
    : mCursor(nullptr)
{
    // The persist system's default segment (primary slot 47) holds the cache.
    cIGZPersistDBSegment *store = system ? As<cIGZPersistDBSegment>(system->GetDefaultSegment()) : nullptr;
    mPath.mString = path->mString;
    if (!mPath.mString.empty()) {
        const char last = mPath.mString.back();
        if (last != '\\' && last != '/') mPath.mString.push_back('\\');
    }

    const cGZPersistResourceKey key{kCacheType, 0, StringKeyParser::Crc32(mPath.mString.c_str(), 1), 0};
    uint32_t stamp = FolderStamp(&mPath);
    bool cached = false;
    if (store && stamp) {
        cIGZPersistDBRecord *record = nullptr;
        if (store->OpenRecord(key, &record, 1)) {
            uint32_t stored = 0;
            if (static_cast<uint8_t>(record->ReadBytes(&stored, 4)) && stamp == stored) {
                const uint32_t size = record->GetSize() - 4;
                // Two bytes more than the record holds: zeros that end the last string and the block.
                mBuffer.resize(size + 2);
                if (static_cast<uint8_t>(record->ReadBytes(mBuffer.data(), size)))
                    cached = mPath.AsInterface()->IsEqual(mBuffer.data(), 0xffffffffu, false);
            }
            record->Close();
        }
        if (record) record->Release();
    }

    if (!cached) {
        // Our directory scan (lane LV), built and destroyed through its adapters: the addressable entry points that
        // tests stand in for, as for the image's 0x1c48da / 0x1c49eb.
        alignas(DirectoryScan) uint8_t scanMemory[sizeof(DirectoryScan)];
        DirectoryScan *scan = DirectoryScanAdapters::Construct(scanMemory, nullptr, &mPath, false, false, false);
        scan->Scan();
        mBuffer.clear();
        mEntries.clear();
        Append(mBuffer, mPath.mString.data(), mPath.mString.size());
        mBuffer.push_back(0);
        const uint32_t count = scan->mCount;
        for (uint32_t i = 0; i < count; ++i) {
            const dscan::Entry *entry = scan->EntryAt(i);
            mBuffer.push_back(static_cast<char>(static_cast<uint8_t>(entry->mKind) | 0x80));
            const std::string &name = entry->mName.mString;
            Append(mBuffer, name.data(), name.size());
            mBuffer.push_back(0);
        }
        mBuffer.push_back(0);
        DirectoryScanAdapters::Destruct(scan, nullptr);
    }

    // The entries follow the path string, up to the empty string at the end.
    const char *text = mBuffer.data();
    text += std::strlen(text) + 1;
    while (*text) {
        mEntries.push_back(text);
        text += std::strlen(text) + 1;
    }

    if (store && !cached && stamp) {
        cIGZPersistDBRecord *record = nullptr;
        if (store->OpenRecord(key, &record, 2)) {
            if (static_cast<uint8_t>(record->WriteBytes(&stamp, 4)) &&
                static_cast<uint8_t>(record->WriteBytes(mBuffer.data(), static_cast<uint32_t>(mBuffer.size()))))
                record->Close();
            else
                record->Abort();
        }
        if (record) record->Release();
    }
}

DirectoryListing::~DirectoryListing() = default;

bool DirectoryListing::First()
{
    mCursor = mEntries.data();
    return mCursor != mEntries.data() + mEntries.size();
}

bool DirectoryListing::Next()
{
    ++mCursor;
    return mCursor != mEntries.data() + mEntries.size();
}

cRZString DirectoryListing::EntryPath() const
{
    cRZString path(mPath.mString.data(), static_cast<uint32_t>(mPath.mString.size()));
    const char *name = *mCursor + 1;
    path.mString.append(name, std::strlen(name));
    return path;
}

uint32_t DirectoryListing::EntryKind() const
{
    return static_cast<uint8_t>(**mCursor) & 0x7f;
}

uint32_t __cdecl DirectoryListing::FolderStamp(const cRZString *folder)
{
    cRZString path;
    path.mString.assign(folder->mString.data(), folder->mString.size());
    if (!path.mString.empty()) {
        const char last = path.mString.back();
        if (last == '\\' || last == '/') path.mString.pop_back();
    }

    cRZFileName name(path);
    const cRZString *drive = name.GetDrive();
    BOOL answered;
    char fileSystem[MAX_PATH];
    DWORD maxComponent, flags;
    {
        std::string root;
        const char *rootName = nullptr;
        if (!drive->mString.empty()) {
            root = drive->mString + '\\';
            rootName = root.c_str();
        }
        answered = ImportSlot<decltype(&GetVolumeInformationA), kIatGetVolumeInformationA>()(rootName, nullptr, 0, nullptr,
            &maxComponent, &flags, fileSystem, MAX_PATH);
    }
    uint32_t stamp;
    if (answered && std::strncmp(fileSystem, "NTFS", 4) != 0)
        stamp = 0;
    else
        stamp = PathFileTime(path.AsInterface(), 2);
    return stamp;
}

DirectoryListing *__fastcall DirectoryListingAdapters::Construct(DirectoryListing *self, void *, const cRZString *path,
                                                             ifaces::cIGZPersistResourceManager *system)
{
    return new (self) DirectoryListing(path, system);
}

void __fastcall DirectoryListingAdapters::Destruct(DirectoryListing *self, void *)
{
    self->~DirectoryListing();
}
