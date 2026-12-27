#include "gz/cGZDBSegmentDirectoryFiles.h"

// Our tables, constructor and the game-facing names the hook table and the vtable pairs use.
#pragma comment(linker, "/alternatename:_ts2_cGZDBSegmentDirectoryFiles_vftable=??_7cGZDBSegmentDirectoryFiles@@6BcIGZPersistDBSegmentDirectoryFiles@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSegmentDirectoryFiles_segment_vftable=??_7cGZDBSegmentDirectoryFiles@@6BcGZPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_cGZDBSegmentDirectoryFiles_Constructor=??0cGZDBSegmentDirectoryFiles@@QAE@XZ")

#include "app/AppServices2.h"
#include "app/SplitPath.h"
#include "game/import_slots.h"
#include "gz/cGZRegistry.h"
#include "gz/cIGZFileNameToResKeyConverter.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentNamespace.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZString.h"
#include "misc/HexParse.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZRefCount.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>

#include <windows.h>

namespace {

using A = cGZDBSegmentDirectoryFilesAdapters;

constexpr uint32_t kRegistryService = 0x25076b9e; // the registry's system service id
constexpr uint32_t kKeyListType = 0xa079ce1b;     // the cache record's type (the segment's class id)
constexpr uint32_t kCachedKeySize = 3 * sizeof(uint32_t); // a cached file's type, group and instance
constexpr uint32_t kCacheRead = 1;
constexpr uint32_t kCacheWrite = 2;
constexpr uint32_t kAccessRead = 1;
constexpr uint32_t kAccessWrite = 2;
constexpr uint32_t kAccessCreate = 3;
constexpr uint32_t kNoSize = 0xffffffffu;

// Eight hex digits at text, as the game reads them (a copy of the eight characters through strtoul).
uint32_t Hex8(const char *text)
{
    std::string digits(text, 8);
    return static_cast<uint32_t>(std::strtoul(digits.c_str(), nullptr, 16));
}

bool IsHexDigit(char c)
{
    // The game passes the char sign-extended; the C locale answers bytes from 0x80 "no" either way.
    return std::isxdigit(static_cast<unsigned char>(c)) != 0;
}

// 0x1ad622: head = the text before the first delimiter, which is erased from text with the delimiter. Without a
// delimiter the whole text moves to head and text is left empty.
void SplitAt(std::string &text, char delimiter, std::string &head)
{
    const size_t at = text.find(delimiter);
    if (at == std::string::npos) {
        head.erase(0);
        text.swap(head);
        return;
    }
    head.assign(text, 0, at);
    text.erase(0, at + 1);
}

// 0x1ad555: out = the text before the first delimiter, erased from text with the delimiter; out is empty and text
// unchanged when there is no delimiter.
void SplitOff(std::string &text, const char *delimiter, std::string &out)
{
    const size_t at = text.find(delimiter);
    if (at == std::string::npos) {
        out.erase(0);
        return;
    }
    out.assign(text, 0, at);
    text.erase(0, at + std::strlen(delimiter));
}

// The record was opened for writing or creating.
bool OpenForWriting(const DirOpenRecord &rec)
{
    const uint32_t access = rec.record->OpenMode();
    return access == cGZDBSDFRecord::kModeWrite || access == cGZDBSDFRecord::kModeCreate;
}

// The file's only open record is open for writing (a file with several open records never counts).
bool OnlyRecordWrites(const DirFileEntry &entry)
{
    return entry.open.size() == 1 && OpenForWriting(entry.open.front());
}

} // namespace

// ---- construction, reference counting ----

cGZDBSegmentDirectoryFiles::cGZDBSegmentDirectoryFiles()
{
    mRandom.Construct(0xffffffffu); // seeded from the clock
}

cGZDBSegmentDirectoryFiles::~cGZDBSegmentDirectoryFiles() noexcept
{
    cGZDBSegmentDirectoryFiles::Shutdown();
}

bool cGZDBSegmentDirectoryFiles::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid == kIdSelf) {
        cIGZPersistDBSegmentDirectoryFiles *face = this;
        *ppvObj = face;
        face->AddRef();
        return true;
    }
    return cGZPersistDBSegment::QueryInterface(riid, ppvObj);
}

uint32_t cGZDBSegmentDirectoryFiles::AddRef()
{
    return static_cast<uint32_t>(RZAtomicAdd(&mRefCount, 1));
}

uint32_t cGZDBSegmentDirectoryFiles::Release()
{
    const int32_t count = RZAtomicAdd(&mRefCount, -1);
    if (count != 0) return static_cast<uint32_t>(count);
    Destroy();
    return 0;
}

void cGZDBSegmentDirectoryFiles::Destroy()
{
    static_cast<cIGZPersistDBSegmentDirectoryFiles *>(this)->Shutdown();
    cGZPersistDBSegment::Destroy();
}

// ---- tables and helpers ----

void cGZDBSegmentDirectoryFiles::EnsureOpen()
{
    if ((mState & 3) != 0) return;
    if (!mAutoOpenRead && !mAutoOpenWrite) return;
    if (Open(mAutoOpenRead, mAutoOpenWrite)) return;
    // Opening for writing failed: try again read-only, when that was asked for at all.
    if (mAutoOpenWrite && mAutoOpenRead) Open(mAutoOpenRead, false);
}

DirFileMap::iterator cGZDBSegmentDirectoryFiles::FindEntry(const cGZPersistResourceKey &key)
{
    auto it = mFiles.find(key);
    if (it != mFiles.end()) return it;
    const bool byInstance = mMatchInstanceOnly && key.resource == 0;
    if (mMatchResourceZero && key.resource != 0) {
        // A key with a resource part may stand for the file stored without one.
        const cGZPersistResourceKey plain{key.type, key.group, key.instance, 0};
        return mFiles.find(plain);
    }
    if (!byInstance) return mFiles.end();
    auto probe = mProbes.find(key.instance);
    if (probe == mProbes.end()) {
        // First time for this instance: the first file in table order with the same type, group and instance,
        // whatever its resource part, and the answer is cached either way.
        for (auto node = mFiles.begin(); node != mFiles.end(); ++node) {
            const cGZPersistResourceKey &k = node->first;
            if (k.type == key.type && k.group == key.group && k.instance == key.instance) {
                DirInstanceProbe &cached = mProbes[key.instance];
                cached.resource = k.resource;
                cached.found = true;
                return node;
            }
        }
        DirInstanceProbe &cached = mProbes[key.instance];
        cached.found = false;
        cached.resource = 0;
        return mFiles.end();
    }
    if (!probe->second.found) return mFiles.end();
    const cGZPersistResourceKey cachedKey{key.type, key.group, key.instance, probe->second.resource};
    return mFiles.find(cachedKey);
}

void cGZDBSegmentDirectoryFiles::EraseProbe(const cGZPersistResourceKey *key)
{
    mProbes.erase(key->instance);
}

void __fastcall cGZDBSegmentDirectoryFiles::ClearFiles(DirFileMap *files)
{
    files->clear();
}

void DirFileEntry::RemoveOpenRecord(const cIGZPersistDBRecord *face)
{
    for (auto it = open.begin(); it != open.end(); ++it) {
        if (it->Face() == face) {
            open.erase(it); // unlinks, then releases the record
            return;
        }
    }
}

void cGZDBSegmentDirectoryFiles::StartRefreshTimer()
{
    if (mTimer.IsActive()) return;
    const int32_t seconds = mRandom.RandomSint32RangeUniform(static_cast<int32_t>(mRefreshSeconds),
                                                             static_cast<int32_t>(mRefreshSeconds * 2));
    mTimer.SetCallback(&A::RefreshCallback, this);
    mTimer.StartOnce(static_cast<uint32_t>(seconds * 1000), static_cast<cIGZPersistDBSegmentDirectoryFiles *>(this));
}

// ---- cIGZPersistDBSegmentDirectoryFiles ----

cIGZPersistDBSegment *cGZDBSegmentDirectoryFiles::AsPersistDBSegment()
{
    return static_cast<cGZPersistDBSegment *>(this);
}

bool cGZDBSegmentDirectoryFiles::Init()
{
    if (!mInitialized) mInitialized = true;
    return true;
}

bool cGZDBSegmentDirectoryFiles::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    mTimer.Stop();
    if ((mState & 3) != 0) Close();
    mNextInstance = 1;
    mPath.mString.clear();
    mGroupID = 0;
    mSegmentID = 0;
    mHexLeading = true;
    mHexTrailing = false;
    delete mScan;
    mScan = nullptr;
    mExtensionMap.Clear();
    ClearFiles(&mFiles);
    mKeyConverter.Assign(nullptr);
    return cGZPersistDBSegment::Shutdown();
}

uint8_t cGZDBSegmentDirectoryFiles::Open(bool read, bool write)
{
    if ((mState & 3) != 0) return true;
    if (!mInitialized || mPath.mString.empty() || (!read && !write)) {
        Log("cGZDBSegmentDirectoryFiles::Open: Unable to open for one of various reasons.\n");
        mState = 0;
        return false;
    }
    mState = read ? 1u : 0u;
    if (write) {
        mState |= 2;
        if (mWriteNeedsDirectory && !as2::DirectoryExists(&mPath)) {
            Log("cGZDBSegmentDirectoryFiles::Open: Directory open for write access doesn't exist.\n");
            mState = 0;
            return false;
        }
    }
    if (mScan == nullptr) mScan = new DirectoryScan(&mPath, false, false, false);

    // The registry's "CN_DBSDF" entries name the extensions of each group's types.
    void *service = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(kRegistryService, cIGZRegistry::kIid, &service);
    auto *registry = static_cast<cIGZRegistry *>(service);
    if (registry != nullptr && !registry->Enumerate("CN_DBSDF", &A::AddRegisteredExtensions, this)) {
        registry->Release();
        return false;
    }
    const bool built = BuildKeyList();
    if (built && mAutoRefresh) StartRefreshTimer();
    if (registry != nullptr) registry->Release();
    return built;
}

const cIGZString *cGZDBSegmentDirectoryFiles::GetPathString()
{
    return &mPath;
}

void cGZDBSegmentDirectoryFiles::GetPath(cIGZString &path)
{
    path.FromChar(mPath.mString.data(), static_cast<uint32_t>(mPath.mString.size()));
}

bool cGZDBSegmentDirectoryFiles::SetPath(const cIGZString &path)
{
    if ((mState & 3) != 0) return false;
    if (path.IsEmpty()) return false;
    mPath = path;
    // ORIGINAL-BUG: with an empty path the game reads the byte before the string's buffer (index -1): inside this
    // object for inline storage, before the heap block otherwise. The byte decides whether a separator is appended, so
    // the garbage can change the result. Reached only when the string reports itself non-empty with no text; we treat
    // that copy as having no separator rather than read outside it.
    const std::string &text = mPath.mString;
    const char last = text.empty() ? '\0' : text.back();
    if (last != '\\' && last != '/') mPath.mString.push_back('\\');
    return true;
}

void cGZDBSegmentDirectoryFiles::SetGroupID(uint32_t group)
{
    mGroupID = group;
}

uint32_t cGZDBSegmentDirectoryFiles::GetGroupID()
{
    return mGroupID;
}

cIGZPersistRESIDtoExtensionMap *cGZDBSegmentDirectoryFiles::GetExtensionMap()
{
    return &mExtensionMap;
}

bool cGZDBSegmentDirectoryFiles::CopyExtensionMap(cIGZPersistRESIDtoExtensionMap **out)
{
    auto *map = new cGZRESIDtoExtensionMap();
    map->AddRef();
    map->CopyFrom(mExtensionMap);
    *out = map;
    return true;
}

bool cGZDBSegmentDirectoryFiles::AddExtension(uint32_t type, const cIGZString &extension)
{
    return mExtensionMap.AddExtension(type, extension);
}

void cGZDBSegmentDirectoryFiles::SetHexInstanceDigits(bool leading, bool trailing)
{
    mHexLeading = leading;
    mHexTrailing = trailing;
}

void cGZDBSegmentDirectoryFiles::SetHashNameInstances(bool hash)
{
    mHashNameInstances = hash;
}

bool cGZDBSegmentDirectoryFiles::GetFileName(const cGZPersistResourceKey *key, cIGZString *out)
{
    EnsureOpen();
    auto it = FindEntry(*key);
    if (it == mFiles.end()) return false;
    out->Copy(it->second.name);
    return true;
}

bool cGZDBSegmentDirectoryFiles::GetFilePath(const cGZPersistResourceKey *key, cIGZString *out)
{
    cRZString name;
    if (!GetFileName(key, &name)) return false;
    out->Copy(mPath);
    out->Append(name.mString.data(), static_cast<uint32_t>(name.mString.size()));
    return true;
}

bool cGZDBSegmentDirectoryFiles::KeyFromFileName(const cIGZString *name, const cIGZString *extension,
                                                 cGZPersistResourceKey *out)
{
    cIGZPersistDBSegmentNamespace *ns = static_cast<cIGZPersistDBSegmentNamespace *>(mNamespace);
    if (mKeyConverter) {
        const cRZString base(name->Data(), name->Strlen());
        const cRZString ext(extension->Data(), extension->Strlen());
        cRZString path;
        JoinPath(&path, nullptr, nullptr, &base, &ext);
        if (!mKeyConverter->KeyFromFileName(&path, out, static_cast<cIGZPersistDBSegmentDirectoryFiles *>(this))) {
            return false;
        }
        if (ns != nullptr) ns->MapKeyOnLoad(out, out);
        return true;
    }

    uint32_t group = mGroupID;
    uint32_t instance = 0;
    bool parsed = false;
    const uint32_t length = name->Strlen();
    if (length >= 8) {
        if (mHexLeading) {
            // Leading hex digits: eight are the instance, sixteen the instance then the group.
            const char *text = name->ToChar();
            const int32_t limit = static_cast<int32_t>(length < 16 ? length : 16);
            int32_t digits = 0;
            while (digits < limit && IsHexDigit(text[digits])) ++digits;
            if (digits >= 8) {
                instance = Hex8(text);
                if (length >= 16 && digits >= 16) group = Hex8(text + 8);
                parsed = true;
            }
        }
        if (!parsed && mHexTrailing) {
            // Trailing hex digits (among the last sixteen): the same, counted from the end.
            const int32_t first = length >= 16 ? static_cast<int32_t>(length - 16) : 0;
            const char *text = name->ToChar();
            int32_t at = static_cast<int32_t>(length) - 1;
            while (at >= first && IsHexDigit(text[at])) --at;
            const uint32_t digits = length - static_cast<uint32_t>(at) - 1;
            if (digits >= 8) {
                if (digits < 16) {
                    instance = Hex8(text + length - 8);
                } else {
                    group = Hex8(text + length - 8);
                    instance = Hex8(text + length - 16);
                }
                parsed = true;
            }
        }
    }
    if (!parsed) {
        if (!mHashNameInstances) return false;
        instance = StringKeyParser::Crc24(name->ToChar(), false) | 0xff000000u;
    }
    uint32_t type;
    if (!mExtensionMap.GetTypeForExtension(*extension, &type)) return false;
    out->type = type;
    out->group = group;
    out->instance = instance;
    if (ns != nullptr) ns->MapKeyOnLoad(out, out);
    return true;
}

bool cGZDBSegmentDirectoryFiles::IsResourceFileName(const cIGZString *fileName)
{
    if (mKeyConverter) {
        return mKeyConverter->IsResourceFileName(fileName, static_cast<cIGZPersistDBSegmentDirectoryFiles *>(this));
    }
    cRZString base;
    cRZString ext;
    cGZPersistResourceKey key{};
    FileNameOf(fileName, &base, false);
    ExtensionOf(fileName, &ext);
    std::string &extension = ext.mString;
    if (!extension.empty() && extension[0] == '.') extension.erase(0, 1);
    return KeyFromFileName(&base, &ext, &key);
}

bool cGZDBSegmentDirectoryFiles::NewKey(uint32_t type, cGZPersistResourceKey *out)
{
    EnsureOpen();
    if (!mInitialized) return false;
    out->group = mGroupID;
    out->type = type;
    while (mNextInstance != 0xffffffffu) {
        out->instance = mNextInstance;
        ++mNextInstance;
        if (mFiles.find(*out) == mFiles.end()) return true;
    }
    return false;
}

uint32_t cGZDBSegmentDirectoryFiles::GetFileNames(cIGZString **names, uint32_t max)
{
    mLock.Lock();
    EnsureOpen();
    uint32_t n;
    if (names == nullptr) {
        n = static_cast<uint32_t>(mFiles.size());
    } else {
        n = 0;
        for (auto it = mFiles.begin(); it != mFiles.end() && n < max && names[n] != nullptr; ++it, ++n) {
            const std::string &text = it->second.name.mString;
            names[n]->FromChar(text.data(), static_cast<uint32_t>(text.size()));
        }
    }
    mLock.Unlock();
    return n;
}

bool cGZDBSegmentDirectoryFiles::SetKeyConverter(cIGZFileNameToResKeyConverter *converter)
{
    mKeyConverter.Assign(converter);
    return true;
}

cIGZFileNameToResKeyConverter *cGZDBSegmentDirectoryFiles::GetKeyConverter()
{
    return mKeyConverter.Get();
}

bool cGZDBSegmentDirectoryFiles::GetAutoRefresh()
{
    return mAutoRefresh;
}

bool cGZDBSegmentDirectoryFiles::SetAutoRefresh(bool enable, uint32_t seconds)
{
    if (mAutoRefresh != enable) {
        if (!enable) {
            mTimer.Stop();
        } else if (mInitialized) {
            StartRefreshTimer();
        }
        mAutoRefresh = enable;
    }
    mRefreshSeconds = seconds < 15 ? 15 : seconds;
    return true;
}

bool cGZDBSegmentDirectoryFiles::Refresh()
{
    if (!mInitialized) return false;
    bool changed = false;
    {
        DirectoryScan scan(&mPath, false, false, false);
        dscan::PathList files;
        if (scan.ListFiles(&files)) {
            const uint32_t count = GetFileNames(nullptr, 0);
            uint32_t kept = 0;
            for (auto it = files.begin(); it != files.end();) {
                if (!IsResourceFileName(&it->s)) {
                    it = files.erase(it);
                } else {
                    rzstring::LowerCase(it->s);
                    ++kept;
                    ++it;
                }
            }
            if (kept != 0 && count != 0) {
                // The table's names, each a cRZString.
                cIGZString **names = new cIGZString *[count];
                const auto name = [names](uint32_t i) { return static_cast<cRZString *>(names[i]); };
                for (uint32_t i = 0; i < count; ++i) names[i] = new cRZString;
                GetFileNames(names, count);
                for (uint32_t i = 0; i < count; ++i) rzstring::LowerCase(*name(i));

                // Listed files the table already knows are dropped from both sides.
                uint32_t matched = 0;
                for (auto it = files.begin(); it != files.end();) {
                    bool found = false;
                    for (uint32_t j = 0; j < count; ++j) {
                        if (names[j] == nullptr || name(j)->mString != it->s.mString) continue;
                        // ORIGINAL-BUG: the name is freed without its destructor (a long name's text leaks).
                        ::operator delete(names[j]);
                        names[j] = nullptr;
                        it = files.erase(it);
                        ++matched;
                        found = true;
                        break;
                    }
                    if (!found) ++it;
                }
                if (matched < count) {
                    changed = true;
                    for (uint32_t i = 0; i < count; ++i) {
                        if (names[i] != nullptr) FileChanged(name(i), false);
                    }
                }
                if (!files.empty()) {
                    changed = true;
                    for (dscan::Path &path : files) {
                        const cRZString copy(path.s.mString);
                        FileChanged(&copy, true);
                    }
                }
                for (uint32_t i = 0; i < count; ++i) delete name(i);
                delete[] names;
            }
        }
        if (mAutoRefresh) {
            const int32_t seconds = mRandom.RandomSint32RangeUniform(static_cast<int32_t>(mRefreshSeconds),
                                                                     static_cast<int32_t>(mRefreshSeconds * 2));
            mTimer.StartOnce(static_cast<uint32_t>(seconds * 1000), static_cast<cIGZPersistDBSegmentDirectoryFiles *>(this));
        }
    }
    return changed;
}

void cGZDBSegmentDirectoryFiles::SetMatchInstanceOnly(bool value)
{
    mMatchInstanceOnly = value;
}

void cGZDBSegmentDirectoryFiles::SetMatchResourceZero(bool value)
{
    mMatchResourceZero = value;
}

void cGZDBSegmentDirectoryFiles::Log(const char *)
{
}

bool cGZDBSegmentDirectoryFiles::OpenRecordForWrite(const cGZPersistResourceKey *key, cIGZPersistDBRecord **out)
{
    return OpenRecordFile(key, out, kAccessWrite);
}

bool cGZDBSegmentDirectoryFiles::OpenRecordFile(const cGZPersistResourceKey *key, cIGZPersistDBRecord **out,
                                                uint32_t access)
{
    EnsureOpen();
    if (!mInitialized || access == 0) {
        Log("cGZDBSegmentDirectoryFiles::OpenRecordInternal: Segment not intialized or the record access type is 0.\n");
        return false;
    }
    auto it = FindEntry(*key);
    const bool found = it != mFiles.end();
    if (!found) {
        if (access == kAccessRead) {
            Log("cGZDBSegmentDirectoryFiles::OpenRecordInternal: Trying to open a record for read access when it "
                "doesn't exist.\n");
            return false;
        }
    } else if (!it->second.open.empty()) {
        if (access == kAccessCreate || access == kAccessWrite) {
            Log("cGZDBSegmentDirectoryFiles::OpenRecordInternal: Trying to open a record for write access when it is "
                "already open.\n");
            return false;
        }
        if (it->second.open.front().record->OpenMode() != cGZDBSDFRecord::kModeRead) {
            Log("cGZDBSegmentDirectoryFiles::OpenRecordInternal: Trying to open a record for read access when it is "
                "already open for write access.\n");
            return false;
        }
    }

    cRZString name;
    if (access == kAccessCreate) {
        cRZString extension;
        GetFileNameAndExtension(key, &name, &extension);
        name.mString += '.';
        name.mString += extension.mString;
    } else {
        GetFileName(key, &name);
    }
    const cRZString path(mPath.mString + name.mString);

    // The record's child is the segment's cGZPersistDBSegment face; it starts with no references.
    auto *record = new cGZDBSDFRecord(static_cast<cGZPersistDBSegment *>(this));
    record->AddRef();
    bool ok = false;
    if (record->OpenFile(key, &path, access)) {
        DirFileEntry &entry = found ? it->second : mFiles.try_emplace(*key).first->second;
        record->AddRef(); // the open list's reference
        entry.open.emplace_front(record);
        if (!found) entry.name.mString = name.mString;
        // The query runs on a local seeded from the caller's slot, which is copied back found or not: the slot ends with
        // whatever the query left there (the original hands it the slot itself).
        void *face = *out;
        ok = record->QueryInterface(cGZPersistDBRecord::kIdRecord, &face);
        *out = static_cast<cIGZPersistDBRecord *>(face);
        if (!ok) {
            // ORIGINAL-BUG: the record is looked for at the exact key, not at the entry it joined: when FindEntry
            // matched another key (instance-only or resource-zero matching) the record stays in that entry's open
            // list, and an empty entry is inserted at this key.
            mFiles.try_emplace(*key).first->second.RemoveOpenRecord(static_cast<const cGZPersistDBRecord *>(record));
        }
    }
    record->Release();
    return ok;
}

uint32_t __cdecl cGZDBSegmentDirectoryFiles::VolumeStamp(const cRZString &path)
{
    constexpr IatSlot kIatGetVolumeInformationA = &ts2_rva_d9a220;
    constexpr int32_t kModificationTime = 2;

    cRZString directory;
    directory.mString.assign(path.mString.data(), path.mString.size());
    if (!directory.mString.empty()) {
        const char last = directory.mString.back();
        if (last == '\\' || last == '/') directory.mString.pop_back();
    }

    cRZFileName name(directory);
    const cRZString *drive = name.GetDrive();
    BOOL answered;
    char fileSystem[MAX_PATH];
    DWORD maxComponentLength, flags = 0;
    {
        std::string root;
        const char *rootName = nullptr;
        if (!drive->mString.empty()) {
            root = drive->mString + '\\';
            rootName = root.c_str();
        }
        answered = ImportSlot<decltype(&GetVolumeInformationA), kIatGetVolumeInformationA>()(
            rootName, nullptr, 0, nullptr, &maxComponentLength, &flags, fileSystem, MAX_PATH);
    }
    // ORIGINAL-BUG: only the first four characters are compared, so any file system name starting with "NTFS" counts
    // as NTFS (harmless: Windows reports exactly "NTFS").
    if (answered && std::strncmp(fileSystem, "NTFS", 4) != 0) return 0;
    return PathFileTime(directory.AsInterface(), kModificationTime);
}

bool cGZDBSegmentDirectoryFiles::BuildKeyList()
{
    cRZString name;
    cRZString ext;
    cGZPersistResourceKey key{};
    dscan::PathList files;
    if (!as2::DirectoryExists(&mPath)) {
        cRZString message;
        Log(message.Sprintf("cGZDBSegmentDirectoryFiles::BuildKeyList: Directory doesn't exist: \"%s\"\n",
                            mPath.mString.c_str())
                ->ToChar());
        return false;
    }
    uint32_t stamp = VolumeStamp(mPath);
    cIGZPersistDBSegment *cache = static_cast<cIGZPersistDBSegment *>(mSegmentCache);
    cIGZPersistDBRecord *record = nullptr;

    bool scanned = true;
    if (cache != nullptr && stamp != 0) {
        cGZPersistResourceKey cacheKey{kKeyListType, 0, StringKeyParser::Crc32(mPath.mString.c_str(), true), 0};
        if (cache->OpenRecord(cacheKey, &record, kCacheRead)) {
            // The cached list: the stamp, the count, then each file's type, group and instance, name size and name.
            bool ok = false;
            uint32_t stored = 0;
            uint32_t count = 0;
            if (record->ReadBytes(&stored, 4) && stored == stamp && record->ReadBytes(&count, 4)) {
                ok = true;
                for (uint32_t i = 0; i < count; ++i) {
                    uint32_t length = 0;
                    if (!record->ReadBytes(&cacheKey, kCachedKeySize) || !record->ReadBytes(&length, 4)) {
                        ok = false;
                        break;
                    }
                    const cGZPersistResourceKey fileKey{cacheKey.type, cacheKey.group, cacheKey.instance, 0};
                    std::string &text = mFiles[fileKey].name.mString;
                    text.resize(length, '\0');
                    if (!record->ReadBytes(text.data(), length)) {
                        ok = false;
                        break;
                    }
                }
            }
            record->Close(); // also after a failed read
            scanned = !ok;
        }
    }

    if (scanned) {
        mScan->ListFiles(&files);
        for (dscan::Path &file : files) {
            char drive[256], directory[256], fileName[256], extension[256];
            appbase::SplitPath(file.s.mString.c_str(), drive, directory, fileName, extension);
            name.mString.assign(fileName, std::strlen(fileName));
            if (extension[0] != '\0') {
                ext.FromChar(extension + 1);
            } else {
                ext.mString.clear();
            }
            if (!KeyFromFileName(&name, &ext, &key)) continue;
            auto existing = mFiles.find(key);
            if (existing == mFiles.end()) {
                mFiles.try_emplace(key).first->second.name.mString = file.s.mString;
            } else {
                cRZString message;
                Log(message
                        .Sprintf("cGZDBSegmentDirectoryFiles::BuildKeyList: Duplicate resource key encountered: "
                                 "\"%s%s\" conflicts with existing \"%s\"\n",
                                 mPath.mString.c_str(), file.s.mString.c_str(),
                                 existing->second.name.mString.c_str())
                        ->ToChar());
            }
        }

        if (cache != nullptr && stamp != 0) {
            if (cIGZPersistDBRecord *old = record) {
                record = nullptr;
                old->Release();
            }
            const cGZPersistResourceKey cacheKey{kKeyListType, 0, StringKeyParser::Crc32(mPath.mString.c_str(), true),
                                                 0};
            if (cache->OpenRecord(cacheKey, &record, kCacheWrite)) {
                record->SetSize(0);
                uint32_t count = static_cast<uint32_t>(mFiles.size());
                bool ok = record->WriteBytes(&stamp, 4) && record->WriteBytes(&count, 4);
                for (auto it = mFiles.begin(); ok && it != mFiles.end(); ++it) {
                    const cGZPersistResourceKey &fileKey = it->first;
                    const uint32_t head[3] = {fileKey.type, fileKey.group, fileKey.instance};
                    const std::string &text = it->second.name.mString;
                    uint32_t length = static_cast<uint32_t>(text.size());
                    ok = record->WriteBytes(head, kCachedKeySize) && record->WriteBytes(&length, 4) &&
                         record->WriteBytes(text.data(), length);
                }
                if (ok) {
                    record->Close();
                } else {
                    record->Abort();
                }
            }
        }
    }
    if (record != nullptr) record->Release();
    return true;
}

bool cGZDBSegmentDirectoryFiles::FileChanged(const cRZString *fileName, bool added)
{
    EnsureOpen();
    if (!added) {
        for (auto it = mFiles.begin(); it != mFiles.end(); ++it) {
            if (!it->second.open.empty()) continue;
            cRZString lower(it->second.name.mString);
            rzstring::LowerCase(lower);
            if (lower.mString == fileName->mString) {
                mFiles.erase(it);
                return true;
            }
        }
        return false;
    }
    cRZString base;
    cRZString ext;
    cGZPersistResourceKey key{};
    FileNameOf(fileName, &base, false);
    ExtensionOf(fileName, &ext);
    if (!ext.mString.empty()) ext.mString.erase(0, 1); // the first character, whatever it is
    if (KeyFromFileName(&base, &ext, &key) && mFiles.find(key) == mFiles.end()) {
        mFiles.try_emplace(key).first->second.name.mString = fileName->mString;
    }
    return false;
}

bool cGZDBSegmentDirectoryFiles::GetFileNameFromKey(const cGZPersistResourceKey *key, cIGZString *name,
                                                    cIGZString *extension)
{
    cGZPersistResourceKey local = *key;
    if (mNamespace != nullptr) static_cast<cIGZPersistDBSegmentNamespace *>(mNamespace)->MapKeyForSave(key, &local);
    if (mKeyConverter) {
        return mKeyConverter->FileNameFromKey(&local, name, extension,
                                              static_cast<cIGZPersistDBSegmentDirectoryFiles *>(this));
    }
    if (!mExtensionMap.GetExtensionForType(local.type, extension)) {
        Log("cGZDBSegmentDirectoryFiles::GetFileNameFromKey: Unrecognized resource type.\n");
        return false;
    }
    if (local.group == mGroupID) {
        name->Sprintf("%8.8x", local.instance);
    } else {
        name->Sprintf("%8.8x%8.8x", local.instance, local.group);
    }
    return true;
}

bool cGZDBSegmentDirectoryFiles::GetFileNameAndExtension(const cGZPersistResourceKey *key, cIGZString *name,
                                                         cIGZString *extension)
{
    return GetFileNameFromKey(key, name, extension);
}

// ---- cGZPersistDBSegment (the +4 face) ----

bool cGZDBSegmentDirectoryFiles::AutoOpen(bool read, bool write)
{
    mAutoOpenRead = read;
    mAutoOpenWrite = write;
    return true;
}

bool cGZDBSegmentDirectoryFiles::IsOpen() const
{
    return (mState & 3) != 0;
}

bool cGZDBSegmentDirectoryFiles::IsWritable() const
{
    return ((mState >> 1) & 1) != 0;
}

uint8_t cGZDBSegmentDirectoryFiles::Close()
{
    if ((mState & 3) == 0) return true;
    for (auto &file : mFiles) {
        if (file.second.open.empty()) continue;
        for (DirOpenRecord &rec : file.second.open) rec.record->CloseFile(); // not checked for null
        file.second.open.clear(); // releases each record
    }
    mState = 0;
    mExtensionMap.Clear();
    ClearFiles(&mFiles);
    delete mScan;
    mScan = nullptr;
    return true;
}

uint32_t cGZDBSegmentDirectoryFiles::GetSegmentID() const
{
    return mGroupID;
}

bool cGZDBSegmentDirectoryFiles::SetSegmentID(const uint32_t *id)
{
    const bool first = mGroupID == 0;
    mSegmentID = *id;
    if (first) mGroupID = *id;
    return true;
}

bool cGZDBSegmentDirectoryFiles::DoTestForRecord(const cGZPersistResourceKey &key)
{
    EnsureOpen();
    return FindEntry(key) != mFiles.end();
}

uint32_t cGZDBSegmentDirectoryFiles::DoGetRecordSize(const cGZPersistResourceKey &key)
{
    EnsureOpen();
    if (!mInitialized) return kNoSize;
    auto it = FindEntry(key);
    if (it == mFiles.end()) {
        Log("cGZDBSegmentDirectoryFiles::DoGetRecordSize: Record is unknown.\n");
        return kNoSize;
    }
    uint32_t size = kNoSize;
    for (DirOpenRecord &rec : it->second.open) {
        if (OpenForWriting(rec)) size = rec.record->GetSize();
    }
    if (size != kNoSize) return size;
    const cRZString path(mPath.mString + it->second.name.mString);
    return cRZFile::LengthOfPath(path);
}

bool cGZDBSegmentDirectoryFiles::DoOpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out,
                                              uint32_t mode)
{
    EnsureOpen();
    uint32_t access;
    if ((mode & 2) != 0) {
        access = kAccessWrite;
    } else if ((mode & 1) != 0) {
        access = kAccessRead;
    } else {
        return false;
    }
    return OpenRecordFile(&key, out, access);
}

bool cGZDBSegmentDirectoryFiles::DoCreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out)
{
    const bool ok = OpenRecordFile(&key, out, kAccessCreate);
    if (ok) EraseProbe(&key); // a new file may answer an instance-only lookup that failed before
    return ok;
}

bool cGZDBSegmentDirectoryFiles::FinishRecord(cIGZPersistDBRecord *record, bool abort)
{
    auto it = FindEntry(record->GetKey());
    if (it == mFiles.end()) return false;
    for (DirOpenRecord &rec : it->second.open) {
        if (rec.Face() != record) continue;
        if (rec.record == nullptr) return false;
        if (abort) {
            rec.record->AbortFile();
        } else {
            rec.record->CloseFile();
        }
        it->second.RemoveOpenRecord(record);
        return true;
    }
    return false;
}

bool cGZDBSegmentDirectoryFiles::DoCloseRecord(cIGZPersistDBRecord *record)
{
    return FinishRecord(record, false);
}

bool cGZDBSegmentDirectoryFiles::DoAbortRecord(cIGZPersistDBRecord *record)
{
    return FinishRecord(record, true);
}

bool cGZDBSegmentDirectoryFiles::DoDeleteRecord(const cGZPersistResourceKey &key)
{
    EnsureOpen();
    if (!mInitialized) return false;
    auto it = FindEntry(key);
    if (it == mFiles.end()) {
        Log("cGZDBSegmentDirectoryFiles::DoDeleteRecord: Attempting to delete an unknown record.\n");
        return false;
    }
    if (!it->second.open.empty()) {
        Log("cGZDBSegmentDirectoryFiles::DoDeleteRecord: Attempting to delete a record that is already open.\n");
        return false;
    }
    const cRZString path(mPath.mString + it->second.name.mString);
    mFiles.erase(it);
    PathDelete(&path);
    EraseProbe(&key);
    return true;
}

uint32_t cGZDBSegmentDirectoryFiles::DoReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size)
{
    EnsureOpen();
    if (!mInitialized) {
        *size = 0;
        return kNoSize;
    }
    auto it = FindEntry(key);
    if (it == mFiles.end()) {
        Log("cGZDBSegmentDirectoryFiles::DoReadRecord: Record is unknown.\n");
        *size = 0;
        return kNoSize;
    }
    if (OnlyRecordWrites(it->second)) {
        Log("cGZDBSegmentDirectoryFiles::DoReadRecord: Trying to read a record that is already open for writing.\n");
        *size = 0;
        return kNoSize;
    }
    const cRZString path(mPath.mString + it->second.name.mString);
    if (data == nullptr) {
        *size = 0;
        return cRZFile::LengthOfPath(path);
    }
    cRZFile file(path);
    if (!file.Open(1, 2, 1)) {
        *size = 0;
        return kNoSize;
    }
    const uint32_t length = file.Length();
    if (length < *size) *size = length;
    file.ReadWithCount(data, *size);
    const uint32_t read = *size;
    file.Close();
    return read;
}

uint32_t cGZDBSegmentDirectoryFiles::DoGetRecordCount(cIGZPersistResourceKeyFilter *filter)
{
    return DoGetResourceKeyList(nullptr, filter);
}

uint32_t cGZDBSegmentDirectoryFiles::DoGetResourceKeyList(cIGZPersistResourceKeyList *list,
                                                          cIGZPersistResourceKeyFilter *filter)
{
    EnsureOpen();
    uint32_t count = 0;
    for (auto &file : mFiles) {
        if (filter != nullptr && !filter->IsKeyIncluded(&file.first.type)) continue;
        if (list != nullptr) list->push_back(file.first);
        ++count;
    }
    return count;
}

bool cGZDBSegmentDirectoryFiles::DoGetRecordChangeID(const cGZPersistResourceKey &key, uint32_t *changeId)
{
    if (!mInitialized) return false;
    auto it = FindEntry(key);
    if (it == mFiles.end()) return false;
    const bool writing = OnlyRecordWrites(it->second);
    *changeId = 0;
    const cRZString path(mPath.mString + it->second.name.mString);
    if (!writing) {
        const uint32_t length = cRZFile::LengthOfPath(path);
        if (length != kNoSize) {
            const uint32_t time = PathFileTime(&path, 2);
            if (time != 0) *changeId = time ^ length;
        }
    }
    return true;
}

// ---- hook entry points ----

A::Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}
uint32_t __fastcall A::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}
bool __fastcall A::Init(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Init();
}
bool __fastcall A::Shutdown(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Shutdown();
}
uint8_t __fastcall A::Open(Self *self, void *, bool read, bool write)
{
    [[msvc::forceinline_calls]] return self->Self::Open(read, write);
}
void __fastcall A::GetPath(Self *self, void *, cIGZString &path)
{
    [[msvc::forceinline_calls]] self->Self::GetPath(path);
}
bool __fastcall A::SetPath(Self *self, void *, const cIGZString &path)
{
    [[msvc::forceinline_calls]] return self->Self::SetPath(path);
}
bool __fastcall A::CopyExtensionMap(Self *self, void *, cIGZPersistRESIDtoExtensionMap **out)
{
    [[msvc::forceinline_calls]] return self->Self::CopyExtensionMap(out);
}
bool __fastcall A::AddExtension(Self *self, void *, uint32_t type, const cIGZString &extension)
{
    [[msvc::forceinline_calls]] return self->Self::AddExtension(type, extension);
}
void __fastcall A::SetHexInstanceDigits(Self *self, void *, bool leading, bool trailing)
{
    [[msvc::forceinline_calls]] self->Self::SetHexInstanceDigits(leading, trailing);
}
void __fastcall A::SetHashNameInstances(Self *self, void *, bool hash)
{
    [[msvc::forceinline_calls]] self->Self::SetHashNameInstances(hash);
}
bool __fastcall A::GetFileName(Self *self, void *, const Key *key, cIGZString *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetFileName(key, out);
}
bool __fastcall A::GetFilePath(Self *self, void *, const Key *key, cIGZString *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetFilePath(key, out);
}
bool __fastcall A::KeyFromFileName(Self *self, void *, const cIGZString *name, const cIGZString *extension, Key *out)
{
    [[msvc::forceinline_calls]] return self->Self::KeyFromFileName(name, extension, out);
}
bool __fastcall A::IsResourceFileName(Self *self, void *, const cIGZString *fileName)
{
    [[msvc::forceinline_calls]] return self->Self::IsResourceFileName(fileName);
}
bool __fastcall A::NewKey(Self *self, void *, uint32_t type, Key *out)
{
    [[msvc::forceinline_calls]] return self->Self::NewKey(type, out);
}
uint32_t __fastcall A::GetFileNames(Self *self, void *, cIGZString **names, uint32_t max)
{
    [[msvc::forceinline_calls]] return self->Self::GetFileNames(names, max);
}
bool __fastcall A::SetKeyConverter(Self *self, void *, cIGZFileNameToResKeyConverter *converter)
{
    [[msvc::forceinline_calls]] return self->Self::SetKeyConverter(converter);
}
bool __fastcall A::SetAutoRefresh(Self *self, void *, bool enable, uint32_t seconds)
{
    [[msvc::forceinline_calls]] return self->Self::SetAutoRefresh(enable, seconds);
}
bool __fastcall A::Refresh(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Refresh();
}
void __fastcall A::SetMatchInstanceOnly(Self *self, void *, bool value)
{
    [[msvc::forceinline_calls]] self->Self::SetMatchInstanceOnly(value);
}
bool __fastcall A::OpenRecordForWrite(Self *self, void *, const Key *key, Record **out)
{
    [[msvc::forceinline_calls]] return self->Self::OpenRecordForWrite(key, out);
}
bool __fastcall A::OpenRecordFile(Self *self, void *, const Key *key, Record **out, uint32_t access)
{
    [[msvc::forceinline_calls]] return self->Self::OpenRecordFile(key, out, access);
}
bool __fastcall A::BuildKeyList(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::BuildKeyList();
}
bool __fastcall A::FileChanged(Self *self, void *, const cRZString *fileName, bool added)
{
    [[msvc::forceinline_calls]] return self->Self::FileChanged(fileName, added);
}
bool __fastcall A::GetFileNameFromKey(Self *self, void *, const Key *key, cIGZString *name, cIGZString *extension)
{
    [[msvc::forceinline_calls]] return self->Self::GetFileNameFromKey(key, name, extension);
}
bool __fastcall A::GetFileNameAndExtension(Self *self, void *, const Key *key, cIGZString *name,
                                           cIGZString *extension)
{
    [[msvc::forceinline_calls]] return self->Self::GetFileNameAndExtension(key, name, extension);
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
bool __fastcall A::SetSegmentID(Segment *self, void *, const uint32_t *id)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::SetSegmentID(id);
}
void __fastcall A::Destroy(Segment *self, void *)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(self)->Self::Destroy();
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
uint32_t __fastcall A::DoGetRecordCount(Segment *self, void *, Filter *filter)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoGetRecordCount(filter);
}
uint32_t __fastcall A::DoGetResourceKeyList(Segment *self, void *, cIGZPersistResourceKeyList *list, Filter *filter)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoGetResourceKeyList(list, filter);
}
bool __fastcall A::DoGetRecordChangeID(Segment *self, void *, const Key &key, uint32_t *changeId)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(self)->Self::DoGetRecordChangeID(key, changeId);
}

void __cdecl A::RefreshCallback(void *data)
{
    static_cast<Self *>(data)->Refresh();
}

void __cdecl A::AddRegisteredExtensions(const cIGZString *key, const cIGZString *value, void *data)
{
    Self *self = static_cast<Self *>(data);
    if (hexparse::ParseHex32(key->ToChar()) != self->mGroupID) return;
    // value: "type:extension" pairs separated by commas; ":filenameasinstanceid" after an extension turns on
    // instances hashed from the name.
    cRZString list(value->Data(), value->Strlen());
    cRZString item;
    cRZString typeText;
    for (;;) {
        SplitAt(list.mString, ',', item.mString);
        rzini::TrimBoth(item);
        if (item.mString.empty()) break;
        rzstring::LowerCase(item);
        SplitOff(item.mString, ":", typeText.mString);
        const uint32_t type = hexparse::ParseHex32(typeText.mString.c_str());
        const size_t at = item.mString.find(":filenameasinstanceid");
        if (at != std::string::npos) {
            self->SetHashNameInstances(true);
            item.mString.erase(at);
        }
        self->mExtensionMap.AddExtension(type, item);
        if (item.mString.empty() || list.mString.empty()) break;
    }
}
