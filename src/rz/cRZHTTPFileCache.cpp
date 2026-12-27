#include "rz/cRZHTTPFileCache.h"

#include "app/AppServices2.h"
#include "app/ExceptionReporter.h"
#include "app/ReportBlockers.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <limits>

#pragma comment(linker, "/alternatename:_NetworkFileCache_Constructor=??0NetworkFileCache@@QAE@XZ")
#pragma comment(linker, "/alternatename:_NetworkFileCache_Destructor=??1NetworkFileCache@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_NetworkFileCache_vftable=??_7NetworkFileCache@@6B@")

namespace {

constexpr const char *kDefaultDirectory = "Maxis Network Cache\\";
constexpr const char *kDefaultListFile = "FileCache.ini";
constexpr const char *kListSection = "Cache Entries";
constexpr const char *kListKeyFormat = "CacheEntry%05u";
constexpr const char *kListLineFormat = "%s,%s,%u,%u,%u,%d,%d,%d";
constexpr const char *kFileExtension = ".cache";
constexpr const char *kFilePattern = "*.cache";

constexpr uint32_t kCallsBetweenSweeps = 40;
constexpr uint32_t kMaxListedSize = 4000000;
constexpr int32_t kDefaultLifetime = -1;
constexpr int32_t kMaxFileNameTries = 10000;

// cRZFile::Open's arguments.
constexpr uint32_t kAccessRead = 1;
constexpr uint32_t kAccessWrite = 2;
constexpr uint32_t kCreateNew = 0;
constexpr uint32_t kOpenExisting = 2;
constexpr uint32_t kCreateAlways = 3;
constexpr uint32_t kShareRead = 1;

int32_t Now() { return static_cast<int32_t>(_time64(nullptr)); }

int32_t ExpiryTime(int32_t now, int32_t lifetime)
{
    if (lifetime < 0) return (std::numeric_limits<int32_t>::max)();
    return static_cast<int32_t>(static_cast<uint32_t>(now) + static_cast<uint32_t>(lifetime)); // wraps as 0x97b629
}

bool IsFileNameCharacter(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '.';
}

// Makes a new, empty file in the directory: a number that is not in use, the URL's extension and ".cache".
bool MakeNewFile(const std::string &directory, const cRZString &url, cRZString *name)
{
    int32_t number = Now();
    std::string extension;
    const size_t dot = url.mString.rfind('.');
    if (dot != std::string::npos) {
        const size_t length = url.mString.size() - dot;
        if (length >= 2 && length <= 8) extension = url.mString.substr(dot);
    }
    std::erase_if(extension, [](char c) { return !IsFileNameCharacter(c); });
    extension += kFileExtension;

    cRZFile file;
    for (int32_t i = 0; i < kMaxFileNameTries; ++i) {
        name->Sprintf("%d%s", number--, extension.c_str());
        file.SetPath(cRZString(directory + name->mString));
        if (file.Open(kAccessWrite, kCreateNew, kShareRead)) {
            file.Close();
            return true;
        }
    }
    return false;
}

} // namespace

uint32_t NetworkFileCacheBuffer::Release()
{
    if (mRefs > 1) return --mRefs;
    std::free(mData);
    delete this;
    return 0;
}

NetworkFileCacheEntry &NetworkFileCacheEntry::operator=(const NetworkFileCacheEntry &other)
{
    mFileName.mString = other.mFileName.mString; // the text only: the string object keeps its own reference count
    mBuffer = other.mBuffer;
    mSize = other.mSize;
    mUnidentified28 = other.mUnidentified28;
    mLifetime = other.mLifetime;
    mStoreTime = other.mStoreTime;
    mUseTime = other.mUseTime;
    mExpiryTime = other.mExpiryTime;
    return *this;
}

size_t NetworkFileCache::HashURL::operator()(const cRZString &url) const // 0x97b39c, on signed characters
{
    uint32_t hash = 0;
    for (const char c : url.mString) hash = (hash * 2) ^ static_cast<uint32_t>(static_cast<signed char>(c));
    return hash;
}

NetworkFileCache::NetworkFileCache() : mListFile(kDefaultListFile) {}

NetworkFileCache::~NetworkFileCache() { NetworkFileCache::Shutdown(); }

bool NetworkFileCache::Init()
{
    if (mReady) return true;
    if (mDirectory.mString.empty()) {
        GetTempDirectory(&mDirectory);
        mDirectory.mString += kDefaultDirectory;
    }
    if (!as2::DirectoryExists(&mDirectory)) appbase::CreateDirectories(&mDirectory);
    LoadList();
    RemoveStrayFiles();
    mReady = true;
    return true;
}

bool NetworkFileCache::Shutdown()
{
    if (!mReady) return true;
    SaveList();
    DropAll();
    mReady = false;
    return true;
}

uint32_t NetworkFileCache::AddRef() { return ++mRefCount; }

uint32_t NetworkFileCache::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool NetworkFileCache::GetDirectory(cRZString *directory)
{
    directory->mString = mDirectory.mString;
    return true;
}

bool NetworkFileCache::SetDirectory(const cRZString *directory)
{
    std::string &text = mDirectory.mString;
    text = directory->mString;
    if (text.empty()) return false;
    if (text.back() != '\\' && text.back() != '/') text.push_back('\\');
    return as2::DirectoryExists(&mDirectory) || (appbase::CreateDirectories(&mDirectory) & 0xff) != 0;
}

bool NetworkFileCache::GetListFile(cRZString *name)
{
    name->mString = mListFile.mString;
    return true;
}

bool NetworkFileCache::SetListFile(const cRZString *name)
{
    const cRZString oldPath = PathOf(mListFile);
    if (cRZFile::PathExists(oldPath)) PathDelete(&oldPath);
    mListFile.mString = name->mString;
    return true;
}

bool NetworkFileCache::SetMemoryLimit(uint32_t bytes)
{
    mMemoryLimit = bytes;
    return true;
}

bool NetworkFileCache::SetDiskLimit(uint32_t bytes)
{
    mDiskLimit = bytes;
    return true;
}

bool NetworkFileCache::SetDefaultLifetime(int32_t seconds)
{
    mDefaultLifetime = seconds;
    return true;
}

bool NetworkFileCache::Contains(const cRZString *url) { return FindCurrent(*url, Now()) != mEntries.end(); }

bool NetworkFileCache::IsInMemory(const cRZString *url)
{
    const auto entry = FindCurrent(*url, Now());
    return entry != mEntries.end() && entry->second.mBuffer != nullptr;
}

bool NetworkFileCache::IsOnDisk(const cRZString *url)
{
    const auto entry = FindCurrent(*url, Now());
    return entry != mEntries.end() && !entry->second.mFileName.mString.empty();
}

bool NetworkFileCache::ReadData(const cRZString *url, NetworkFileCacheBuffer **buffer)
{
    CountCall();
    const int32_t now = Now();
    const auto found = FindCurrent(*url, now);
    if (found == mEntries.end()) return false;
    NetworkFileCacheEntry &entry = found->second;
    if (buffer != nullptr) {
        if (entry.mBuffer == nullptr && !LoadIntoMemory(&entry)) {
            Drop(found);
            return false;
        }
        entry.mBuffer->AddRef();
        *buffer = entry.mBuffer;
    }
    entry.mUseTime = now;
    return true;
}

bool NetworkFileCache::GetFileName(const cRZString *url, cRZString *path)
{
    CountCall();
    const int32_t now = Now();
    const auto found = FindCurrent(*url, now);
    if (found == mEntries.end()) return false;
    NetworkFileCacheEntry &entry = found->second;
    if (path != nullptr) {
        SaveFromMemory(*url, &entry);
        path->mString = mDirectory.mString;
        path->mString += entry.mFileName.mString;
    }
    entry.mUseTime = now;
    return !entry.mFileName.mString.empty();
}

bool NetworkFileCache::FindEntry(const cRZString *url, NetworkFileCacheEntry **entry)
{
    const auto found = mEntries.find(*url);
    if (found == mEntries.end()) return false;
    if (entry != nullptr) *entry = &found->second;
    return true;
}

bool NetworkFileCache::GetEntry(const cRZString *url, NetworkFileCacheEntry *entry)
{
    const auto found = mEntries.find(*url);
    if (found == mEntries.end()) return false;
    *entry = found->second;
    return true;
}

bool NetworkFileCache::WriteToDisk(const cRZString *url)
{
    cRZString path;
    return GetFileName(url, &path);
}

uint32_t NetworkFileCache::GetSize(const cRZString *url)
{
    NetworkFileCacheEntry *entry;
    return FindEntry(url, &entry) ? entry->mSize : 0;
}

int32_t NetworkFileCache::GetStoreTime(const cRZString *url)
{
    NetworkFileCacheEntry *entry;
    return FindEntry(url, &entry) ? entry->mStoreTime : 0;
}

uint32_t NetworkFileCache::GetTime() { return static_cast<uint32_t>(_time64(nullptr)); }

bool NetworkFileCache::StoreData(const cRZString *url, const char *data, uint32_t size, bool copy, bool flag,
                                 int32_t lifetime)
{
    if (url->mString.empty()) return false;
    Remove(url);
    if (data == nullptr || size == 0) return false;

    char *kept = const_cast<char *>(data);
    if (copy) {
        kept = static_cast<char *>(std::malloc(size));
        std::memcpy(kept, data, size);
    }
    NetworkFileCacheEntry entry;
    entry.mBuffer = new NetworkFileCacheBuffer{kept, size};
    entry.mBuffer->AddRef();
    entry.mSize = size;
    Insert(*url, &entry, flag, lifetime);
    return true;
}

bool NetworkFileCache::StoreFile(const cRZString *url, const cRZString *path, bool copy, bool flag, int32_t lifetime)
{
    if (url->mString.empty()) return false;
    Remove(url);

    // Read before the file's own name is replaced: the callers may give either.
    NetworkFileCacheEntry entry;
    FileNameOf(path, &entry.mFileName, true);
    if (!copy) {
        cRZString directory;
        appbase::GetModuleDirectory(const_cast<cRZString *>(path), &directory);
        copy = _stricmp(directory.mString.c_str(), mDirectory.mString.c_str()) != 0;
    }
    if (copy && MakeEntryFile(url, &entry.mFileName) && !cRZFile::CopyPath(*path, PathOf(entry.mFileName), 1)) {
        return false;
    }
    entry.mSize = GetFileSize(&entry.mFileName);
    if (entry.mSize == 0 || entry.mSize == 0xffffffff) return false;
    Insert(*url, &entry, flag, lifetime);
    return true;
}

bool NetworkFileCache::Remove(const cRZString *url)
{
    CountCall();
    const auto entry = mEntries.find(*url);
    if (entry != mEntries.end()) Drop(entry);
    return true;
}

bool NetworkFileCache::MakeEntryFile(const cRZString *url, cRZString *name)
{
    return MakeNewFile(mDirectory.mString, *url, name);
}

bool NetworkFileCache::MakeFileName(const cRZString *url, cRZString *path, const cRZString *directory)
{
    const std::string &in = directory != nullptr ? directory->mString : mDirectory.mString;
    cRZString name;
    const bool made = MakeNewFile(in, *url, &name);
    path->mString = in + name.mString;
    return made;
}

void NetworkFileCache::CountCall()
{
    ++mCalls;
    if (++mCallsSinceSweep > kCallsBetweenSweeps) DropExpired();
}

void NetworkFileCache::Drop(EntryMap::iterator entry)
{
    if (entry->second.mBuffer != nullptr) entry->second.mBuffer->Release();
    RemoveFile(&entry->second.mFileName);
    mEntries.erase(entry);
}

NetworkFileCache::EntryMap::iterator NetworkFileCache::FindCurrent(const cRZString &url, int32_t now)
{
    const auto entry = mEntries.find(url);
    if (entry == mEntries.end() || now < entry->second.mExpiryTime) return entry;
    Drop(entry);
    return mEntries.end();
}

bool NetworkFileCache::LoadIntoMemory(NetworkFileCacheEntry *entry)
{
    cRZFile file(PathOf(entry->mFileName));
    if (!file.Open(kAccessRead, kOpenExisting, kShareRead)) return false;
    const uint32_t size = file.Length();
    bool loaded = false;
    if (size != 0) {
        entry->mSize = size;
        entry->mBuffer = new NetworkFileCacheBuffer{static_cast<char *>(std::malloc(size)), size};
        entry->mBuffer->AddRef();
        loaded = file.Read(entry->mBuffer->mData, size);
    }
    file.Close();
    return loaded;
}

void NetworkFileCache::SaveFromMemory(const cRZString &url, NetworkFileCacheEntry *entry)
{
    if (entry->mBuffer == nullptr || !entry->mFileName.mString.empty()) return;
    if (MakeEntryFile(&url, &entry->mFileName) && !WriteFile(&entry->mFileName, entry->mBuffer->mData, entry->mSize)) {
        entry->mFileName.mString.clear();
    }
}

void NetworkFileCache::Insert(const cRZString &url, NetworkFileCacheEntry *entry, bool flag, int32_t lifetime)
{
    entry->mUnidentified28 = flag ? 1 : 0;
    entry->mLifetime = lifetime == kDefaultLifetime ? mDefaultLifetime : lifetime;
    entry->mStoreTime = entry->mUseTime = Now();
    entry->mExpiryTime = ExpiryTime(entry->mStoreTime, entry->mLifetime);
    mEntries.emplace(url, *entry);
}

void NetworkFileCache::DropExpired()
{
    mCallsSinceSweep = 0;
    for (auto next = mEntries.begin(); next != mEntries.end();) {
        const auto entry = next++;
        if (entry->second.mExpiryTime <= _time64(nullptr)) Drop(entry);
    }
}

void NetworkFileCache::DropAll()
{
    for (auto &[url, entry] : mEntries) {
        if (entry.mBuffer != nullptr) entry.mBuffer->Release();
    }
    mEntries.clear();
}

uint32_t NetworkFileCache::GetFileSize(const cRZString *name)
{
    cRZFile file(PathOf(*name));
    if (!file.Open(kAccessRead, kOpenExisting, kShareRead)) return 0;
    const uint32_t size = file.Length();
    file.Close();
    return size;
}

bool NetworkFileCache::WriteFile(const cRZString *name, const char *data, uint32_t size)
{
    cRZFile file(PathOf(*name));
    if (!file.Open(kAccessWrite, kCreateAlways, kShareRead)) return false;
    const bool written = file.Write(data, size);
    file.Close();
    return written;
}

bool NetworkFileCache::RemoveFile(const cRZString *name)
{
    if (name->mString.empty()) return false;
    const cRZString path = PathOf(*name);
    PathDelete(&path);
    return true;
}

bool NetworkFileCache::RemoveStrayFiles()
{
    DirectoryScan scan(&mDirectory, false, false, false);
    const cRZString pattern(kFilePattern);
    scan.SetPattern(&pattern, false);
    dscan::PathList files;
    if (!scan.ListFiles(&files)) return true;
    for (const dscan::Path &file : files) {
        const bool listed = std::any_of(mEntries.begin(), mEntries.end(), [&file](const auto &entry) {
            return entry.second.mFileName.mString == file.s.mString;
        });
        if (!listed) RemoveFile(&file.s);
    }
    return true;
}

bool NetworkFileCache::LoadList()
{
    cRZIniFile file(PathOf(mListFile));
    return file.ForEachKey(cRZString(kListSection), &NetworkFileCache::LoadEntry, this);
}

bool NetworkFileCache::SaveList()
{
    const cRZString path = PathOf(mListFile);
    cRZIniFile file(path);
    PathDelete(&path);
    const cRZString section(kListSection);
    uint32_t saved = 0;
    for (auto &[url, entry] : mEntries) {
        SaveFromMemory(url, &entry);
        if (entry.mFileName.mString.empty()) continue;
        cRZString key;
        cRZString line;
        key.Sprintf(kListKeyFormat, saved++);
        line.Sprintf(kListLineFormat, url.mString.c_str(), entry.mFileName.mString.c_str(), entry.mSize,
                     entry.mUnidentified28, entry.mLifetime, entry.mStoreTime, entry.mUseTime, entry.mExpiryTime);
        file.SetString(section, key, line);
    }
    return true;
}

void __cdecl NetworkFileCache::LoadEntry(const cIGZString *, const cIGZString *line, void *context)
{
    auto *cache = static_cast<NetworkFileCache *>(context);
    enum Field { kURL, kFileName, kSize, kFlag, kLifetime, kStoreTime, kUseTime, kExpiryTime, kFieldCount };
    std::string fields[kFieldCount];
    const cRZString text(*line);
    fields[kURL] = text.mString;
    for (int i = kFieldCount - 1; i > kURL; --i) { // from the end: a URL may have commas
        const size_t comma = fields[kURL].rfind(',');
        if (comma == std::string::npos) return;
        fields[i] = fields[kURL].substr(comma + 1);
        fields[kURL].erase(comma);
    }
    const auto number = [&fields](Field field) { return std::atoi(fields[field].c_str()); };

    NetworkFileCacheEntry entry;
    entry.mFileName.mString = fields[kFileName];
    entry.mSize = static_cast<uint32_t>(number(kSize));
    entry.mUnidentified28 = static_cast<uint32_t>(number(kFlag));
    entry.mLifetime = number(kLifetime);
    entry.mStoreTime = number(kStoreTime);
    entry.mUseTime = number(kUseTime);
    entry.mExpiryTime = number(kExpiryTime);
    const int32_t now = Now();
    if (entry.mSize > kMaxListedSize || entry.mExpiryTime <= now) {
        cache->RemoveFile(&entry.mFileName);
        return;
    }
    entry.mStoreTime = (std::min)(entry.mStoreTime, now);
    entry.mUseTime = (std::min)(entry.mUseTime, now);
    if (cRZFile::PathExists(cache->PathOf(entry.mFileName))) cache->mEntries.emplace(cRZString(fields[kURL]), entry);
}

using Adapters = NetworkFileCacheAdapters;

NetworkFileCache *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->NetworkFileCache::~NetworkFileCache();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(NetworkFileCache));
    return self;
}

bool __fastcall Adapters::Init(Self *self)
{
    return self->Self::Init();
}

bool __fastcall Adapters::Shutdown(Self *self)
{
    return self->Self::Shutdown();
}

bool __fastcall Adapters::GetDirectory(Self *self, void *, cRZString *directory)
{
    return self->Self::GetDirectory(directory);
}

bool __fastcall Adapters::SetDirectory(Self *self, void *, const cRZString *directory)
{
    return self->Self::SetDirectory(directory);
}

bool __fastcall Adapters::GetListFile(Self *self, void *, cRZString *name)
{
    return self->Self::GetListFile(name);
}

bool __fastcall Adapters::SetListFile(Self *self, void *, const cRZString *name)
{
    return self->Self::SetListFile(name);
}

bool __fastcall Adapters::SetMemoryLimit(Self *self, void *, uint32_t bytes)
{
    return self->Self::SetMemoryLimit(bytes);
}

bool __fastcall Adapters::SetDiskLimit(Self *self, void *, uint32_t bytes)
{
    return self->Self::SetDiskLimit(bytes);
}

bool __fastcall Adapters::SetDefaultLifetime(Self *self, void *, int32_t seconds)
{
    return self->Self::SetDefaultLifetime(seconds);
}

bool __fastcall Adapters::Contains(Self *self, void *, const cRZString *url)
{
    return self->Self::Contains(url);
}

bool __fastcall Adapters::IsInMemory(Self *self, void *, const cRZString *url)
{
    return self->Self::IsInMemory(url);
}

bool __fastcall Adapters::IsOnDisk(Self *self, void *, const cRZString *url)
{
    return self->Self::IsOnDisk(url);
}

bool __fastcall Adapters::ReadData(Self *self, void *, const cRZString *url, Buffer **buffer)
{
    return self->Self::ReadData(url, buffer);
}

bool __fastcall Adapters::GetFileName(Self *self, void *, const cRZString *url, cRZString *path)
{
    return self->Self::GetFileName(url, path);
}

bool __fastcall Adapters::FindEntry(Self *self, void *, const cRZString *url, Entry **entry)
{
    return self->Self::FindEntry(url, entry);
}

bool __fastcall Adapters::GetEntry(Self *self, void *, const cRZString *url, Entry *entry)
{
    return self->Self::GetEntry(url, entry);
}

bool __fastcall Adapters::WriteToDisk(Self *self, void *, const cRZString *url)
{
    return self->Self::WriteToDisk(url);
}

uint32_t __fastcall Adapters::GetSize(Self *self, void *, const cRZString *url)
{
    return self->Self::GetSize(url);
}

int32_t __fastcall Adapters::GetStoreTime(Self *self, void *, const cRZString *url)
{
    return self->Self::GetStoreTime(url);
}

uint32_t __fastcall Adapters::GetTime(Self *self)
{
    return self->Self::GetTime();
}

bool __fastcall Adapters::StoreData(Self *self, void *, const cRZString *url, const char *data, uint32_t size,
                                    bool copy, bool flag, int32_t lifetime)
{
    return self->Self::StoreData(url, data, size, copy, flag, lifetime);
}

bool __fastcall Adapters::StoreFile(Self *self, void *, const cRZString *url, const cRZString *path, bool copy,
                                    bool flag, int32_t lifetime)
{
    return self->Self::StoreFile(url, path, copy, flag, lifetime);
}

bool __fastcall Adapters::Remove(Self *self, void *, const cRZString *url)
{
    return self->Self::Remove(url);
}

bool __fastcall Adapters::MakeEntryFile(Self *self, void *, const cRZString *url, cRZString *name)
{
    return self->Self::MakeEntryFile(url, name);
}

bool __fastcall Adapters::MakeFileName(Self *self, void *, const cRZString *url, cRZString *path,
                                       const cRZString *directory)
{
    return self->Self::MakeFileName(url, path, directory);
}
