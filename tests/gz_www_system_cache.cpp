// NetworkFileCache, its entries and buffers. The original's side is the original's constructor, vtable and code; ours is
// tested through our compiler's vtable and through the image's vtable with our hook rows in it (Route). The files are
// real, in a directory of the run's own.
//
// Stood in for, on both sides: GetTempDirectory (0x1c1f9c) and CreateDirectories (0x1c4caf), both verified on their own,
// which would leave the run's directory (the second looks for every directory above); cRZFile::Read (0x1c2c6e) and
// Write (0x1c3bec) in the cases where a file cannot be read or written, Open (0x1c285d) to count the names tried.
//
// Narrowings:
//  - Times that come from the clock, and with them the numbers the cache's files are named with, are compared in
//    hundreds of seconds from now (gz_www_system_fakes.h), as the sides run one after the other; each entry's file is
//    told by its contents. The clock is read by GetTime (0x97c01a, at 0x97c01c), StoreData (0x97b629, at 0x97b6ee),
//    StoreFile (0x97b3f8, at 0x97b49d), MakeEntryFile (0x97bc49, at 0x97bc5b), MakeFileName (0x97be19, at 0x97be2a)
//    and LoadEntry (0x97c023, at 0x97c1c3); GetStoreTime (0x97bff8) returns what a store kept (0x97c00f).
//  - Null pointers are passed only where the original checks for them: the answer of ReadData (0x97b892, at
//    0x97b904), GetFileName (0x97ba50, at 0x97babf) and FindEntry (0x97bb7b, at 0x97bb9e), StoreData's data
//    (0x97b691) and MakeFileName's directory (0x97be4e). The others, as the URL (0x97b63c, 0x97b408), it reads
//    unchecked.
//  - StoreFile (0x97b3f8) gets no empty path with a URL: it hands the path to cRZFile::CopyPath (0x97b595) without
//    looking whether it is empty, and the copy is then of the current directory.
//  - 0x97c532 (slot 4) is folded with cRZNameLookup's (it only deletes through slot 0, 0x97c543) and not hooked: run
//    in both tables all the same.
#include "gz_www_system_fakes.h"

#include "app/ReportBlockers.h"
#include "rz/PathFileOps.h"
#include "rz/cRZHTTPFileCache.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <new>
#include <string>
#include <vector>

namespace {

using namespace wwwfx;

const vtpair::Entry kVtPairs[] = {
    {"NetworkFileCache", NetworkFileCache::kVTable, &NetworkFileCache::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr size_t kSlots = 28;
const std::string kList = "FileCache.ini";

enum Route { kOwnTable, kHookRows };
constexpr Route kRoutes[] = {kOwnTable, kHookRows};
std::string RouteName(Route route) { return route == kOwnTable ? " (own table)" : " (hook rows)"; }

std::string Directory() { return SandboxFile("cache"); }
std::string InDirectory(const std::string &name) { return Directory() + "\\" + name; }

std::vector<std::string> Files(const std::string &directory)
{
    std::vector<std::string> names;
    WIN32_FIND_DATAA found;
    const HANDLE search = FindFirstFileA((directory + "\\*").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return names;
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) names.push_back(found.cFileName);
    } while (FindNextFileA(search, &found));
    FindClose(search);
    return names;
}
void RemoveDirectoryAndFiles(const std::string &directory)
{
    for (const std::string &name : Files(directory)) DeleteFileA((directory + "\\" + name).c_str());
    RemoveDirectoryA(directory.c_str());
}
bool IsThere(const std::string &path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool __cdecl StandTempDirectory(cIGZString *out)
{
    gSide->Log("temporary directory");
    const std::string directory = SandboxFile("");
    out->FromChar(directory.c_str(), static_cast<uint32_t>(directory.size()));
    return true;
}

uint32_t __cdecl StandCreateDirectories(cRZString *path)
{
    const std::string shown = path->mString.substr((std::min)(path->mString.size(), SandboxFile("").size()));
    gSide->Text("create directory", shown);
    return CreateDirectoryA(path->mString.c_str(), nullptr) != 0 ? 1 : 0;
}

struct World {
    explicit World(difftest::Context &ctx) { PrepareTimeZone(ctx); }
    WideFunctions files;
    shape::StandIn temporary{0x1c1f9c, &GetTempDirectory, &StandTempDirectory};
    shape::StandIn directories{0x1c4caf, &appbase::CreateDirectories, &StandCreateDirectories};
};

struct SideCache {
    Side &side;
    Route route;
    hookedtable::HookedTable hooked{NetworkFileCache::kVTable, kSlots};
    Noise<NetworkFileCache> memory;
    NetworkFileCache *cache;

    // `directory`: made and set, as cGZWWWSystem does.
    SideCache(Side &on, Route by, bool directory = true) : side(on), route(by)
    {
        RemoveDirectoryAndFiles(Directory());
        cache = Build(memory.bytes);
        if (directory) {
            const cRZString path(Directory());
            side.Log("directory %d", cache->SetDirectory(&path));
        }
    }
    ~SideCache()
    {
        side.Log("-- destructor");
        side.Code<void(__thiscall *)(NetworkFileCache *)>(0x97b318)(cache);
        DumpFiles();
        RemoveDirectoryAndFiles(Directory());
    }
    NetworkFileCache *Build(void *at) const
    {
        auto *built = side.Code<NetworkFileCache *(__thiscall *)(void *)>(0x97b24b)(at);
        if (side.ours && route == kHookRows) *reinterpret_cast<uint32_t *>(at) = hooked.Word();
        return built;
    }
    // Without the run's own directory, and with times as distances from now.
    static std::string Shown(const std::string &text)
    {
        const std::string root = SandboxFile("");
        std::string shown = text;
        for (size_t at; (at = shown.find(root)) != std::string::npos;) shown.replace(at, root.size(), "~\\");
        return WithTimesFromNow(shown);
    }
    void DumpFiles() const
    {
        std::vector<std::string> shown;
        for (const std::string &name : Files(Directory())) shown.push_back(Shown(name) + ": " + Shown(FileText(InDirectory(name))));
        std::sort(shown.begin(), shown.end());
        side.Log("%u files", static_cast<uint32_t>(shown.size()));
        for (const std::string &file : shown) side.Text("file", file);
    }
    void Dump(const NetworkFileCacheEntry &entry) const
    {
        side.Text("  name", Shown(entry.mFileName.mString));
        if (entry.mBuffer != nullptr) {
            side.Log("  buffer refs %u", entry.mBuffer->mRefs);
            side.Text("  data", std::string(entry.mBuffer->mData, entry.mBuffer->mSize));
        }
        side.Log("  size %u 28 %u lifetime %d stored %s used %s expires %s", entry.mSize, entry.mUnidentified28, entry.mLifetime,
                 TimeFromNow(entry.mStoreTime).c_str(), TimeFromNow(entry.mUseTime).c_str(), TimeFromNow(entry.mExpiryTime).c_str());
        if (!entry.mFileName.mString.empty()) side.Text("  in the file", FileText(cache->mDirectory.mString + entry.mFileName.mString));
    }
    void Dump() const
    {
        side.Log("cache: ready %d refs %u limits %u %u lifetime %d calls %u %u, %u entries", cache->mReady, cache->mRefCount, cache->mDiskLimit,
                 cache->mMemoryLimit, cache->mDefaultLifetime, cache->mCalls, cache->mCallsSinceSweep,
                 static_cast<uint32_t>(cache->mEntries.size()));
        side.Text("directory", Shown(cache->mDirectory.mString));
        side.Text("list", cache->mListFile);
        for (const auto &[url, entry] : cache->mEntries) {
            side.Text("entry", url);
            Dump(entry);
        }
    }

    // `copy` false: the cache takes the data over.
    bool Store(const std::string &url, const std::string &data, bool copy = true, bool flag = true, int32_t lifetime = 1000)
    {
        const cRZString address(url);
        auto *block = static_cast<char *>(std::malloc(data.size() + 1));
        std::memcpy(block, data.data(), data.size());
        const bool stored = cache->StoreData(&address, block, static_cast<uint32_t>(data.size()), copy, flag, lifetime);
        side.Log("stored %d", stored);
        if (copy || !stored) std::free(block);
        return stored;
    }
    bool StoreFile(const std::string &url, const std::string &path, bool copy, bool flag = true, int32_t lifetime = 1000)
    {
        const cRZString address(url), file(path);
        const bool stored = cache->StoreFile(&address, &file, copy, flag, lifetime);
        side.Log("stored %d", stored);
        return stored;
    }
    void Read(const std::string &url)
    {
        const cRZString address(url);
        NetworkFileCacheBuffer *buffer = nullptr;
        const bool read = cache->ReadData(&address, &buffer);
        side.Log("read %d", read);
        if (!read) return;
        side.Log("refs %u", buffer->mRefs);
        side.Text("data", std::string(buffer->mData, buffer->mSize));
        side.Log("left %u", side.Code<uint32_t(__thiscall *)(NetworkFileCacheBuffer *)>(0x97c506)(buffer));
    }
    void FileName(const std::string &url)
    {
        const cRZString address(url);
        cRZString path("left over");
        const bool named = cache->GetFileName(&address, &path);
        side.Log("named %d", named);
        side.Text("path", Shown(path.mString));
        if (named) side.Text("in it", FileText(path.mString));
    }
    // What the cache says of a URL.
    void Ask(const std::string &url)
    {
        const cRZString address(url);
        side.Log("contains %d", cache->Contains(&address));
        side.Log("in memory %d", cache->IsInMemory(&address));
        side.Log("on disk %d", cache->IsOnDisk(&address));
        side.Log("size %u stored %s", cache->GetSize(&address), TimeFromNow(cache->GetStoreTime(&address)).c_str());
        NetworkFileCacheEntry *found = nullptr;
        side.Log("found %d", cache->FindEntry(&address, &found));
        side.Log("found %d", cache->FindEntry(&address, nullptr));
        if (found != nullptr) Dump(*found);
        NetworkFileCacheEntry copy;
        side.Log("copied %d", cache->GetEntry(&address, &copy));
        Dump(copy);
    }
    NetworkFileCacheEntry *Entry(const std::string &url)
    {
        const auto found = cache->mEntries.find(cRZString(url));
        return found != cache->mEntries.end() ? &found->second : nullptr;
    }
    void Expire(const std::string &url)
    {
        if (NetworkFileCacheEntry *entry = Entry(url)) entry->mExpiryTime = static_cast<int32_t>(_time64(nullptr)) - 300;
    }
};

using Simple = bool(__thiscall *)(void *);
using OnName = bool(__thiscall *)(void *, const cRZString *);
using SizeOf = uint32_t(__thiscall *)(void *, const cRZString *);
using WriteFn = bool(__thiscall *)(void *, const cRZString *, const char *, uint32_t);

// 0x97b24b, 0x97c2f0 (Init), 0x97c7e4 (Shutdown), 0x97b799 (DropAll), 0x97b3d3 and 0x97b318 (the end), 0x97c01a (GetTime).
DIFF_TEST(WWWSystem_CacheLifetime, 0x97b24b)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (int i = 0; i < 8; ++i) {
            Compare(ctx, "cache, case " + std::to_string(i) + RouteName(route), [&](Side &side) {
                SideCache made(side, route, (i & 1) != 0);
                NetworkFileCache *cache = made.cache;
                const std::string own = SandboxFile("Maxis Network Cache");
                side.Log("this %d", cache == made.memory.Get());
                if (route == kOwnTable) side.Log("table %d", HasTable(side, cache, NetworkFileCache::kVTable, NetworkFileCache::OwnVTable()));
                made.Dump();
                side.Log("%d", cache->Shutdown()); // not ready: nothing is saved
                made.DumpFiles();
                if ((i & 2) != 0) RemoveDirectoryAndFiles(Directory()); // Init makes it again
                for (int again = 0; again < 2; ++again) {
                    side.Log("%d", cache->Init());
                    if (again == 0) MakeFile(cache->mDirectory.mString + "stray.cache", "left alone once the cache is ready");
                }
                side.Log("stray file %d", IsThere(cache->mDirectory.mString + "stray.cache"));
                side.Log("own directory %d", IsThere(own));
                made.Dump();
                side.Text("time", TimeFromNow(cache->GetTime()));
                for (int count = 0; count < 3; ++count) side.Log("%u", cache->AddRef());
                side.Log("%u", cache->Release());
                made.Store("http://host/a.html", "one");
                if ((i & 4) != 0) {
                    side.Log("%d", cache->Shutdown());
                    made.Dump();
                    made.DumpFiles();
                }
                side.Code<void(__thiscall *)(NetworkFileCache *)>(0x97b799)(cache);
                side.Log("%d", cache->Shutdown());
                RemoveDirectoryAndFiles(own);
            });
        }
        for (const uint32_t how : {0u, 1u, 2u, 3u, 4u, 5u}) {
            Compare(ctx, "cache freed, case " + std::to_string(how) + RouteName(route), [&](Side &side) {
                using Deleting = void *(__thiscall *)(void *, uint32_t);
                SideCache made(side, route); // for its table
                void *heap = ::operator new(sizeof(NetworkFileCache));
                NetworkFileCache *cache = made.Build(heap);
                if (how == 5) cache->AddRef();
                difftest::FreeRecorder frees;
                if (how < 4) side.Log("this %d", side.Code<Deleting>(0x97b3d3)(cache, how) == heap);
                else side.Log("%u", cache->Release());
                frees.Stop();
                const bool freed = frees.Freed(heap);
                side.Log("freed %d", freed);
                if (!freed) ::operator delete(heap);
            });
        }
    }
}

// 0x97b862, 0x97c6f3 (the directory), 0x97b87a, 0x97c756 (the list's name), 0x97c7d5, 0x97c7c6, 0x97c7b7 (the numbers).
DIFF_TEST(WWWSystem_CacheSettings, 0x97c6f3)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const char *directory : {"", "cache", "cache\\", "cache/", "cache\\below", "a file\\below"}) {
            Compare(ctx, std::string("cache directory ") + directory + RouteName(route), [&](Side &side) {
                SideCache made(side, route);
                MakeFile(SandboxFile("a file"));
                const cRZString path(*directory != '\0' ? SandboxFile(directory) : std::string());
                cRZString got("left over");
                side.Log("%d", made.cache->SetDirectory(&path));
                side.Log("%d", made.cache->GetDirectory(&got));
                side.Text("directory", SideCache::Shown(got.mString));
                side.Log("there %d", IsThere(got.mString));
                RemoveDirectoryA(InDirectory("below").c_str());
                RemoveFile(SandboxFile("a file"));
            });
        }
        for (const bool there : {false, true}) {
            Compare(ctx, "cache settings" + RouteName(route), [&](Side &side) {
                SideCache made(side, route);
                if (there) MakeFile(InDirectory(kList));
                const cRZString other("Other.ini");
                cRZString got("left over");
                side.Log("%d", made.cache->GetListFile(&got));
                side.Text("list", got);
                side.Log("%d", made.cache->SetListFile(&other));
                side.Log("%d", made.cache->GetListFile(&got));
                side.Text("list", got);
                side.Log("%d", made.cache->SetMemoryLimit(1));
                side.Log("%d", made.cache->SetDiskLimit(2));
                side.Log("%d", made.cache->SetDefaultLifetime(300));
                made.Dump();
                made.DumpFiles();
                made.Store("http://host/", "data", true, true, -1);
                made.Dump();
            });
        }
    }
}

const std::string kUrls[] = {
    "http://host/a.html", "http://host/b.gif?x=1,2", "http://host/", "http://host/c.verylongextension", "http://host/d.a-b_c%", "nothing",
    "http://host/e.", "http://host/f.1234567", "http://host/g.12345678", "http://host/h.\x80\xffx", "\xe9\x01.Zz9",
    "http://host/i.z",
};

// 0x97b629 (StoreData), 0x97b892 (ReadData), 0x97ba50 (GetFileName), 0x97b829 (WriteToDisk), 0x97c548 (Remove), 0x97bc49
// (the names), 0x97c9aa (WriteFile), and every question: 0x97c34b, 0x97c406, 0x97c3a6, 0x97bb7b, 0x97bb47, 0x97bb25,
// 0x97bff8.
DIFF_TEST(WWWSystem_CacheStoreData, 0x97b629)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const std::string &url : kUrls) {
            for (int i = 0; i < 8; ++i) {
                Compare(ctx, "store data " + std::to_string(i) + " for " + url + RouteName(route), [&](Side &side) {
                    SideCache made(side, route);
                    const cRZString address(url);
                    const int32_t lifetimes[] = {1000, -1, -2, 0, 100, 0x7fffffff, 200, -1};
                    made.Store(url, "some data", (i & 1) != 0, (i & 2) != 0, lifetimes[i]);
                    made.Dump();
                    made.Ask(url);
                    if (i < 6) made.Read(url);
                    if (i != 1) {
                        side.Log("on disk %d", made.cache->WriteToDisk(&address));
                        made.FileName(url);
                    }
                    made.Read(url);
                    made.Ask(url);
                    made.Store(url, "other data, in place of the first");
                    made.Dump();
                    made.DumpFiles();
                    for (int again = 0; again < 2; ++again) side.Log("removed %d", made.cache->Remove(&address));
                    made.Ask(url);
                    made.DumpFiles();
                    side.Code<void(__thiscall *)(void *)>(0x97b799)(made.cache);
                });
            }
        }
        Compare(ctx, "store nothing" + RouteName(route), [&](Side &side) {
            SideCache made(side, route);
            const cRZString url("http://host/"), none("");
            side.Log("%d", made.cache->StoreData(&none, "x", 1, true, true, 100));
            made.Dump();
            made.Store(url.mString, "first");
            side.Log("%d", made.cache->StoreData(&url, nullptr, 1, true, true, 100)); // and what there was is gone
            made.Dump();
            made.Store(url.mString, "first");
            side.Log("%d", made.cache->StoreData(&url, "x", 0, true, true, 100));
            made.Dump();
            made.Read(url.mString);
            made.FileName(url.mString);
            side.Log("%d", made.cache->WriteToDisk(&url));
            made.Store(url.mString, "first");
            side.Log("%d", made.cache->GetFileName(&url, nullptr)); // not on disk, and not written for this
            made.Entry(url.mString)->mUseTime = 0;
            side.Log("%d", made.cache->ReadData(&url, nullptr)); // counts as a use
            made.Dump();
            made.Entry(url.mString)->mUseTime = 0;
            side.Log("%d", made.cache->GetFileName(&url, nullptr));
            made.Dump();
            side.Log("%d", made.cache->Remove(&url));
        });
        Compare(ctx, "expired data" + RouteName(route), [&](Side &side) {
            for (int question = 0; question < 5; ++question) {
                SideCache made(side, route);
                const cRZString url("http://host/x");
                made.Store(url.mString, "data");
                made.FileName(url.mString);
                made.Expire(url.mString);
                side.Log("size %u", made.cache->GetSize(&url)); // told all the same
                if (question == 0) side.Log("%d", made.cache->Contains(&url));
                if (question == 1) side.Log("%d", made.cache->IsInMemory(&url));
                if (question == 2) side.Log("%d", made.cache->IsOnDisk(&url));
                if (question == 3) made.Read(url.mString);
                if (question == 4) made.FileName(url.mString);
                made.Dump();
                made.DumpFiles();
            }
        });
    }
}

// Files that cannot be made, written or read: 0x97c9aa, 0x97bbaf and 0x97b892.
DIFF_TEST(WWWSystem_CacheFileFailures, 0x97b892)
{
    const World world(ctx);
    const std::string url = "http://host/a.html";
    for (const Route route : kRoutes) {
        Compare(ctx, "no writing" + RouteName(route), [&](Side &side) {
            const shape::StandIn write(0x1c3bec, shape::OurVirtualBody<cRZFile>(&cRZFile::Write), &StandNoTransfer);
            SideCache made(side, route);
            made.Store(url, "data");
            made.FileName(url);
            made.Dump();
            const cRZString name("other.cache"), address(url);
            side.Log("written %d", side.Code<WriteFn>(0x97c9aa)(made.cache, &name, "abc", 3));
            side.Log("%d", made.cache->Remove(&address));
        });
        Compare(ctx, "no directory" + RouteName(route), [&](Side &side) {
            SideCache made(side, route);
            made.Store(url, "data");
            RemoveDirectoryAndFiles(Directory());
            made.FileName(url); // ten thousand names are tried; the last one stays
            made.Dump();
            const cRZString name("other.cache"), address(url);
            side.Log("written %d", side.Code<WriteFn>(0x97c9aa)(made.cache, &name, "abc", 3));
            side.Log("size %u", side.Code<SizeOf>(0x97bbaf)(made.cache, &name));
            side.Log("%d", made.cache->Remove(&address));
        });
        for (int i = 0; i < 4; ++i) {
            Compare(ctx, "unreadable " + std::to_string(i) + RouteName(route), [&](Side &side) {
                const std::string path = InDirectory("given.cache");
                SideCache made(side, route);
                MakeFile(path, "what is in the file");
                made.StoreFile(url, path, false);
                if (i == 0) RemoveFile(path);
                if (i == 1) MakeFile(path, "");
                if (i == 2) MakeFile(path, "it has grown since the cache was told of it");
                if (i == 3) {
                    const shape::StandIn read(0x1c2c6e, shape::OurVirtualBody<cRZFile>(&cRZFile::Read), &StandNoTransfer);
                    made.Read(url);
                } else {
                    made.Read(url);
                }
                made.Dump();
                made.DumpFiles();
                const cRZString address(url);
                side.Log("%d", made.cache->Remove(&address));
            });
        }
    }
}

// 0x97b3f8 (StoreFile) with 0x97bbaf (the size), 0x97bc49 (MakeEntryFile) and 0x97be19 (MakeFileName).
DIFF_TEST(WWWSystem_CacheStoreFile, 0x97b3f8)
{
    const World world(ctx);
    uint32_t stored = 0;
    const std::string given = InDirectory("given.cache");
    std::string upper = given;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; });
    const std::string paths[] = {given, upper, SandboxFile("elsewhere.dat"), SandboxFile("missing.dat"), InDirectory("missing.cache"),
                                 InDirectory("empty.cache"), SandboxFile("empty.dat")};
    for (const Route route : kRoutes) {
        for (const std::string &path : paths) {
            for (int i = 0; i < 4; ++i) {
                for (const std::string &url : {std::string("http://host/a.html"), std::string()}) {
                    const std::string log = Compare(ctx, "store file " + path + " " + std::to_string(i) + RouteName(route), [&](Side &side) {
                        SideCache made(side, route);
                        MakeFile(given, "the file in the cache's directory");
                        MakeFile(SandboxFile("elsewhere.dat"), "the file elsewhere");
                        MakeFile(InDirectory("empty.cache"), "");
                        MakeFile(SandboxFile("empty.dat"), "");
                        if (!url.empty()) made.Store(url, "what was there before");
                        made.StoreFile(url, path, (i & 1) != 0, (i & 2) != 0, (i & 2) != 0 ? -1 : 500);
                        made.Dump();
                        made.Read("http://host/a.html");
                        made.FileName("http://host/a.html");
                        made.Dump();
                        side.Code<void(__thiscall *)(void *)>(0x97b799)(made.cache);
                    });
                    if (log.find("read 1") != std::string::npos) ++stored;
                }
            }
        }
        for (const std::string &url : kUrls) {
            Compare(ctx, "make file name for " + url + RouteName(route), [&](Side &side) {
                SideCache made(side, route);
                const cRZString address(url), elsewhere(SandboxFile("")), nowhere(SandboxFile("no such directory\\"));
                for (const cRZString *directory : {static_cast<const cRZString *>(nullptr), &elsewhere, &nowhere}) {
                    if (directory == &nowhere && url != kUrls[0]) continue; // ten thousand tries
                    cRZString path("left over");
                    side.Log("%d", made.cache->MakeFileName(&address, &path, directory));
                    side.Text("path", SideCache::Shown(path.mString));
                    side.Text("in it", FileText(path.mString));
                    if (directory == &elsewhere) RemoveFile(path.mString);
                }
                for (int again = 0; again < 2; ++again) { // two in one second
                    cRZString name("left over");
                    side.Log("%d", made.cache->MakeEntryFile(&address, &name));
                    side.Text("name", SideCache::Shown(name.mString));
                }
                made.DumpFiles();
            });
        }
        for (const char *file : {"elsewhere.dat", "empty.dat"}) RemoveFile(SandboxFile(file));
    }
    if (stored == 0) ctx.Fail("no file was stored");
}

int gOpened = 0;
bool __fastcall StandNoOpen(cRZFile *, void *, uint32_t, uint32_t, uint32_t)
{
    ++gOpened;
    return false;
}

// How many names 0x97be19 and 0x97bc49 try when no file can be made.
DIFF_TEST(WWWSystem_CacheNamesTried, 0x97be19)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        Compare(ctx, "names tried" + RouteName(route), [&](Side &side) {
            SideCache made(side, route);
            const shape::StandIn open(0x1c285d, shape::OurVirtualBody<cRZFile>(&cRZFile::Open), &StandNoOpen);
            const cRZString url("http://host/a.html");
            cRZString name;
            gOpened = 0;
            side.Log("%d", made.cache->MakeFileName(&url, &name, nullptr));
            side.Log("%d tried", gOpened);
            side.Log("%d", made.cache->MakeEntryFile(&url, &name));
            side.Log("%d tried", gOpened);
        });
    }
}

// 0x97b7c2: expired entries go with the 41st call that reads or stores.
DIFF_TEST(WWWSystem_CacheSweep, 0x97b7c2)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (uint32_t calls = 38; calls < 42; ++calls) {
            for (int how = 0; how < 7; ++how) {
                Compare(ctx, "sweep after " + std::to_string(calls) + ", case " + std::to_string(how) + RouteName(route), [&](Side &side) {
                    SideCache made(side, route);
                    MakeFile(InDirectory("given.cache"), "given");
                    for (const char *url : {"a", "b", "c", "d"}) made.Store(url, url);
                    made.FileName("c");
                    made.Expire("a");
                    made.Expire("c");
                    made.cache->mCallsSinceSweep = calls;
                    made.cache->mCalls = 100;
                    const cRZString other("other");
                    switch (how) {
                    case 0: made.Read("other"); break;
                    case 1: made.FileName("other"); break;
                    case 2: made.cache->Remove(&other); break;
                    case 3: made.Store("other", "x"); break;
                    case 4: made.StoreFile("other", InDirectory("given.cache"), false); break;
                    case 5: side.Code<void(__thiscall *)(void *)>(0x97b7c2)(made.cache); break;
                    default: made.Store("", "x"); break;
                    }
                    made.Dump();
                    made.DumpFiles();
                    side.Code<void(__thiscall *)(void *)>(0x97b799)(made.cache);
                });
            }
        }
    }
}

// Entries that expire a second ago, now and in a second: 0x97b7c2 (dropped?), 0x97c34b and 0x97b892 (there?).
DIFF_TEST(WWWSystem_CacheExpiresNow, 0x97b7c2)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const bool sweep : {false, true}) {
            Compare(ctx, "entries that expire now" + RouteName(route), [&](Side &side) {
                WithinOneSecond(side, [&](uint32_t now) {
                    SideCache made(side, route);
                    const std::string urls[] = {"a", "b", "c"};
                    for (uint32_t i = 0; i < 3; ++i) {
                        made.Store(urls[i], urls[i]);
                        made.Entry(urls[i])->mExpiryTime = static_cast<int32_t>(now - 1 + i);
                    }
                    if (sweep) side.Code<void(__thiscall *)(void *)>(0x97b7c2)(made.cache);
                    side.Log("%u left", static_cast<uint32_t>(made.cache->mEntries.size()));
                    for (const std::string &url : urls) {
                        const cRZString address(url);
                        side.Log("contains %d", made.cache->Contains(&address));
                    }
                    side.Log("%u left", static_cast<uint32_t>(made.cache->mEntries.size()));
                    side.Code<void(__thiscall *)(void *)>(0x97b799)(made.cache);
                });
            });
        }
    }
}

// The list between sessions: 0x97c801, 0x97c464, 0x97c023 (a line of it), 0x97c605 (the files not in it), 0x97c5a4.
DIFF_TEST(WWWSystem_CacheList, 0x97c801)
{
    const World world(ctx);
    const auto now = static_cast<int32_t>(_time64(nullptr));
    const std::string past = std::to_string(now - 1000), future = std::to_string(now + 1000);
    const std::string lines[] = {
        "http://host/,a.cache,5,1,1000," + past + "," + past + "," + future,
        "http://host/?x=1,2,3,a.cache,5,0,1000," + past + "," + past + "," + future,
        "http://host/,a.cache,5,1,1000," + future + "," + future + "," + future,
        "http://host/,a.cache,5,1,1000," + past + "," + past + "," + past,
        "http://host/,a.cache,4000000,7,-1," + past + "," + past + "," + future,
        "http://host/,a.cache,4000001,1,1000," + past + "," + past + "," + future,
        "http://host/,a.cache,-1,1,1000," + past + "," + past + "," + future,
        "http://host/,missing.cache,5,1,1000," + past + "," + past + "," + future,
        "http://host/,,5,1,1000," + past + "," + past + "," + future,
        ",a.cache,5,1,1000," + past + "," + past + "," + future,
        "a.cache,5,1,1000," + past + "," + past + "," + future,
        "no commas",
        "",
        ",,,,,,,",
        ",,,,,,",
        "http://host/,a.cache,five,x,1000,,-5,2147483647",
    };
    uint32_t loaded = 0;
    for (const Route route : kRoutes) {
        for (const std::string &line : lines) {
            const std::string log = Compare(ctx, "list line " + line + RouteName(route), [&](Side &side) {
                SideCache made(side, route);
                for (const char *file : {"a.cache", "b.cache", "c.cache", "c.txt"}) MakeFile(InDirectory(file), file);
                MakeFile(InDirectory(kList), "[Cache Entries]\r\nCacheEntry00000=" + line + "\r\nCacheEntry00001=second,b.cache,7,0,-1," + past +
                                                 "," + past + ",2147483647\r\n[Other]\r\nx=third,c.cache,7,0,-1,1,1,2147483647\r\n");
                side.Log("%d", made.cache->Init());
                made.Dump();
                made.DumpFiles();
                made.Read("http://host/");
                made.Read("second");
            });
            if (log.find("entry='http://host/'") != std::string::npos) ++loaded;
            Compare(ctx, "line " + line + RouteName(route), [&](Side &side) {
                SideCache made(side, route);
                MakeFile(InDirectory("a.cache"), "data");
                const cRZString key("a key"), text(line);
                using LoadFn = void(__cdecl *)(const cIGZString *, const cIGZString *, void *);
                for (int again = 0; again < 2; ++again) side.Code<LoadFn>(0x97c023)(&key, &text, made.cache); // the first one stays
                made.Dump();
                made.DumpFiles();
            });
        }
        for (int i = 0; i < 4; ++i) {
            Compare(ctx, "list saved " + std::to_string(i) + RouteName(route), [&](Side &side) {
                SideCache made(side, route);
                MakeFile(InDirectory(kList), "[Other]\r\nx=y\r\n");
                made.cache->mReady = true;
                for (size_t entry = 0; entry < i * size_t{4}; ++entry) {
                    made.Store(kUrls[entry % std::size(kUrls)], "data " + std::to_string(entry));
                }
                if (i == 2) made.FileName(kUrls[1]);
                if (i == 3) {
                    const shape::StandIn write(0x1c3bec, shape::OurVirtualBody<cRZFile>(&cRZFile::Write), &StandNoTransfer);
                    side.Log("%d", side.Code<Simple>(0x97c801)(made.cache)); // what cannot be written is left out
                }
                side.Log("%d", made.cache->Shutdown());
                made.DumpFiles();
                made.Dump();
                side.Log("%d", made.cache->Init());
                made.Dump();
                for (const std::string &url : kUrls) made.Read(url);
                side.Log("%d", made.cache->Shutdown());
            });
        }
        Compare(ctx, "helpers" + RouteName(route), [&](Side &side) {
            SideCache made(side, route);
            for (const char *file : {"a.cache", "b.cache", "c.txt"}) MakeFile(InDirectory(file), file);
            for (const char *file : {"", "a.cache", "missing"}) {
                const cRZString name(file);
                side.Log("size %u", side.Code<SizeOf>(0x97bbaf)(made.cache, &name));
                side.Log("removed %d", side.Code<OnName>(0x97c5a4)(made.cache, &name));
                made.DumpFiles();
            }
            side.Log("%d", side.Code<Simple>(0x97c605)(made.cache));
            made.DumpFiles();
            side.Log("list %d", side.Code<Simple>(0x97c464)(made.cache)); // none
            MakeFile(InDirectory(kList), "[Cache Entries]\r\nCacheEntry00000=no commas\r\n");
            side.Log("list %d", side.Code<Simple>(0x97c464)(made.cache));
            made.Dump();
        });
    }
    if (loaded == 0) ctx.Fail("no line was loaded");
}

// Everything, in any order.
DIFF_TEST(WWWSystem_CacheRandomCalls, 0x97ba50)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (uint32_t seed = 0; seed < 60; ++seed) {
            Compare(ctx, "cache calls, seed " + std::to_string(seed) + RouteName(route), [&](Side &side) {
                Rng rng(seed);
                SideCache made(side, route);
                side.Log("%d", made.cache->Init());
                for (int step = 0; step < 16; ++step) {
                    const uint32_t action = Below(rng, 11);
                    const std::string &url = kUrls[Below(rng, 6)];
                    const cRZString address(url);
                    const std::string data = "data " + std::to_string(step);
                    side.Log("-- %u", action);
                    switch (action) {
                    case 0:
                    case 1: made.Store(url, data, action == 0, Below(rng, 2) != 0, static_cast<int32_t>(Below(rng, 5)) * 100 - 100); break;
                    case 2:
                        MakeFile(InDirectory("given.cache"), data);
                        made.StoreFile(url, InDirectory("given.cache"), Below(rng, 2) != 0);
                        break;
                    case 3: made.Read(url); break;
                    case 4: made.FileName(url); break;
                    case 5: made.Ask(url); break;
                    case 6: side.Log("%d", made.cache->Remove(&address)); break;
                    case 7: made.Expire(url); break;
                    case 8:
                        side.Log("%d", made.cache->Shutdown());
                        side.Log("%d", made.cache->Init());
                        break;
                    case 9: made.cache->mCallsSinceSweep = 40; break;
                    default: side.Log("%d", made.cache->WriteToDisk(&address)); break;
                    }
                }
                made.Dump();
                made.DumpFiles();
            });
        }
    }
}

// ---- the records ----

// 0x97b354 (an entry assigned), 0x97b39c (the map's hash).
DIFF_TEST(WWWSystem_CacheRecords, 0x97b354)
{
    Compare(ctx, "entry", [&](Side &side) {
        NetworkFileCacheBuffer buffer = {};
        NetworkFileCacheEntry entry;
        entry.mFileName.mString = "a name that is longer than the string itself";
        entry.mFileName.mRefCount = 5;
        entry.mBuffer = &buffer;
        entry.mSize = 1;
        entry.mUnidentified28 = 2;
        entry.mLifetime = 3;
        entry.mStoreTime = 4;
        entry.mUseTime = 5;
        entry.mExpiryTime = 6;
        const auto dump = [&](const NetworkFileCacheEntry &made) {
            side.Text("name", made.mFileName);
            side.Log("refs %u", made.mFileName.mRefCount);
            side.Log("%d %u %u %d %d %d %d", made.mBuffer == &buffer, made.mSize, made.mUnidentified28, made.mLifetime, made.mStoreTime,
                     made.mUseTime, made.mExpiryTime);
        };
        using AssignFn = NetworkFileCacheEntry *(__thiscall *)(NetworkFileCacheEntry *, const NetworkFileCacheEntry *);
        NetworkFileCacheEntry other;
        other.mFileName.mRefCount = 9;
        side.Log("this %d", side.Code<AssignFn>(0x97b354)(&other, &entry) == &other);
        dump(other);
    });
    Compare(ctx, "hash", [&](Side &side) {
        using HashFn = uint32_t(__thiscall *)(const void *, const cRZString *);
        const NetworkFileCache::HashURL hash;
        for (const std::string &url : kUrls) {
            const cRZString text(url + url);
            side.Log("%08x", side.Code<HashFn>(0x97b39c)(&hash, &text));
        }
        const cRZString none("");
        side.Log("%08x", side.Code<HashFn>(0x97b39c)(&hash, &none));
    });
}

DIFF_TEST(WWWSystem_CacheBufferRelease, 0x97c506)
{
    Compare(ctx, "buffer", [&](Side &side) {
        const auto release = side.Code<uint32_t(__thiscall *)(NetworkFileCacheBuffer *)>(0x97c506);
        auto *buffer = new NetworkFileCacheBuffer{static_cast<char *>(std::malloc(40)), 40};
        for (int i = 0; i < 3; ++i) buffer->AddRef();
        for (int i = 0; i < 3; ++i) {
            const void *data = buffer->mData;
            difftest::FreeRecorder frees;
            const uint32_t left = release(buffer);
            frees.Stop();
            side.Log("%u: data freed %d buffer freed %d", left, frees.Freed(data), frees.Freed(buffer));
        }
        auto *unheld = new NetworkFileCacheBuffer{nullptr, 0};
        side.Log("%u", release(unheld));
    });
}

} // namespace
