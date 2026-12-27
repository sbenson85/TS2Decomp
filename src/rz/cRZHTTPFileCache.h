#pragma once
// NetworkFileCache (0x80 bytes; RVAs 1.18.0.187): what cGZWWWSystem has loaded, by URL: in memory, in ".cache" files in
// one directory, or both. The list is kept in "FileCache.ini" there between sessions.
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

// A cached body in memory (0xc bytes), shared by count.
struct NetworkFileCacheBuffer {
    void AddRef() { ++mRefs; } // folded with another class's
    uint32_t Release();        // 0x97c506: returns the references left

    char *mData;        // +0 from malloc
    uint32_t mSize;     // +4
    uint16_t mRefs = 0; // +8
};
static_assert(sizeof(NetworkFileCacheBuffer) == 0xc, "NetworkFileCacheBuffer size");

// One URL's data. The times are in seconds since 1970.
struct NetworkFileCacheEntry {
    // DEVIATION(init): the original constructs the name only; each use then stores the other members.
    NetworkFileCacheEntry() = default;
    NetworkFileCacheEntry(const NetworkFileCacheEntry &) = default;       // the compiler's, 0x97b2ac
    NetworkFileCacheEntry &operator=(const NetworkFileCacheEntry &other); // 0x97b354

    cRZString mFileName;                       // +0x00 in the cache's directory; empty: in memory only
    NetworkFileCacheBuffer *mBuffer = nullptr; // +0x20 counted by hand; null: in the file only
    uint32_t mSize = 0;                        // +0x24
    // StoreData's flag: saved (0x97c801) and loaded (0x97c023), but no code acts on it
    uint32_t mUnidentified28 = 0; // +0x28
    int32_t mLifetime = 0;                     // +0x2c in seconds; below 0: for ever
    int32_t mStoreTime = 0;                    // +0x30
    int32_t mUseTime = 0;                      // +0x34
    int32_t mExpiryTime = 0;                   // +0x38
};
static_assert(sizeof(NetworkFileCacheEntry) == 0x3c, "NetworkFileCacheEntry size");
static_assert(offsetof(NetworkFileCacheEntry, mBuffer) == 0x20 && offsetof(NetworkFileCacheEntry, mExpiryTime) == 0x38,
              "NetworkFileCacheEntry layout");

class NetworkFileCache {
public:
    static constexpr uint32_t kVTable = 0xe5be74; // the game's
    static const void *OwnVTable();

    NetworkFileCache();          // 0x97b24b
    virtual ~NetworkFileCache(); // slot 0, 0x97b3d3 (the body 0x97b318)
    NetworkFileCache(const NetworkFileCache &) = delete;
    NetworkFileCache &operator=(const NetworkFileCache &) = delete;

    // slot 1, 0x97c2f0: makes the directory (without one: "Maxis Network Cache" in the temporary directory), loads the
    // list and removes the cache files that are not in it.
    virtual bool Init();
    virtual bool Shutdown();                                 // slot 2, 0x97c7e4: saves the list
    virtual uint32_t AddRef();                               // slot 3, folded 0x145260
    virtual uint32_t Release();                              // slot 4, folded 0x97c532
    virtual bool GetDirectory(cRZString *directory);         // slot 5, 0x97b862
    virtual bool SetDirectory(const cRZString *directory);   // slot 6, 0x97c6f3: made if need be; false without one
    virtual bool GetListFile(cRZString *name);               // slot 7, 0x97b87a
    virtual bool SetListFile(const cRZString *name);         // slot 8, 0x97c756: the old file is removed
    virtual bool SetMemoryLimit(uint32_t bytes);             // slot 9, 0x97c7d5
    virtual bool SetDiskLimit(uint32_t bytes);               // slot 10, 0x97c7c6
    virtual bool SetDefaultLifetime(int32_t seconds);        // slot 11, 0x97c7b7

    // The slots that take a URL drop its entry, with the file, once it has expired.
    virtual bool Contains(const cRZString *url);   // slot 12, 0x97c34b
    virtual bool IsInMemory(const cRZString *url); // slot 13, 0x97c406
    virtual bool IsOnDisk(const cRZString *url);   // slot 14, 0x97c3a6
    // slot 15, 0x97b892: the data, read from the file if need be, with a reference for the caller.
    virtual bool ReadData(const cRZString *url, NetworkFileCacheBuffer **buffer);
    // slot 16, 0x97ba50: the path of the file, written from memory if need be.
    virtual bool GetFileName(const cRZString *url, cRZString *path);
    // slots 17, 18 (0x97bb7b, 0x97bb47): the entry or a copy of it, expired or not.
    virtual bool FindEntry(const cRZString *url, NetworkFileCacheEntry **entry);
    virtual bool GetEntry(const cRZString *url, NetworkFileCacheEntry *entry);
    virtual bool WriteToDisk(const cRZString *url);     // slot 19, 0x97b829
    virtual uint32_t GetSize(const cRZString *url);     // slot 20, 0x97bb25
    virtual int32_t GetStoreTime(const cRZString *url); // slot 21, 0x97bff8
    virtual uint32_t GetTime();                         // slot 22, 0x97c01a

    // slots 23, 24 (0x97b629, 0x97b3f8): replace the URL's entry. `lifetime` is in seconds, -1 for the default one.
    // Without `copy`, the cache takes over the data (from malloc), or the file if it is in the cache's directory.
    // `flag` is kept with the entry and has no effect; cGZWWWSystem::CacheResponse (0x97542b) always sets it.
    virtual bool StoreData(const cRZString *url, const char *data, uint32_t size, bool copy, bool flag,
                           int32_t lifetime);
    virtual bool StoreFile(const cRZString *url, const cRZString *path, bool copy, bool flag, int32_t lifetime);
    virtual bool Remove(const cRZString *url); // slot 25, 0x97c548
    // slots 26, 27 (0x97bc49, 0x97be19): make a new, empty file for the URL's data: its name in the cache's directory;
    // its path in `directory`, or in the cache's own.
    virtual bool MakeEntryFile(const cRZString *url, cRZString *name);
    virtual bool MakeFileName(const cRZString *url, cRZString *path, const cRZString *directory);

    void DropExpired();                              // 0x97b7c2
    void DropAll();                                  // 0x97b799: from memory only; the files stay
    uint32_t GetFileSize(const cRZString *name);     // 0x97bbaf: of a file in the directory, 0 without it
    bool WriteFile(const cRZString *name, const char *data, uint32_t size); // 0x97c9aa
    bool RemoveFile(const cRZString *name);          // 0x97c5a4: false for an empty name
    bool RemoveStrayFiles();                         // 0x97c605
    bool LoadList();                                 // 0x97c464
    bool SaveList();                                 // 0x97c801: what is in memory only is written to a file first
    // 0x97c023: one line of the list, "URL,file,size,flag,lifetime,stored,used,expires", into the cache `context`.
    static void __cdecl LoadEntry(const cIGZString *key, const cIGZString *line, void *context);

    struct HashURL {
        size_t operator()(const cRZString &url) const; // 0x97b39c
    };
    struct SameURL {
        bool operator()(const cRZString &a, const cRZString &b) const { return a.mString == b.mString; }
    };
    using EntryMap = std::unordered_map<cRZString, NetworkFileCacheEntry, HashURL, SameURL>;

    bool mReady = false;                                // +0x04 between Init and Shutdown
    uint32_t mRefCount = 0;                             // +0x08
    cRZString mDirectory;                               // +0x0c with a closing separator
    cRZString mListFile;                                // +0x2c
    EntryMap mEntries;                                  // +0x4c
    uint32_t mDiskLimit = 3000000;                      // +0x6c (tentative: nothing reads it, nor the next one)
    uint32_t mMemoryLimit = 500000;                     // +0x70 (tentative)
    int32_t mDefaultLifetime = 5 * 24 * 60 * 60;        // +0x74
    uint32_t mCalls = 0;                                // +0x78 of the slots that read or store
    uint32_t mCallsSinceSweep = 0;                      // +0x7c

private:
    void CountCall(); // now and then, DropExpired
    void Drop(EntryMap::iterator entry);
    EntryMap::iterator FindCurrent(const cRZString &url, int32_t now);
    bool LoadIntoMemory(NetworkFileCacheEntry *entry);
    // Writes the data of an entry without a file to a new one. The entry stays without when that fails.
    void SaveFromMemory(const cRZString &url, NetworkFileCacheEntry *entry);
    void Insert(const cRZString &url, NetworkFileCacheEntry *entry, bool flag, int32_t lifetime);
    cRZString PathOf(const cRZString &name) const { return cRZString(mDirectory.mString + name.mString); }
};
static_assert(sizeof(NetworkFileCache) == 0x80, "NetworkFileCache size");
static_assert(offsetof(NetworkFileCache, mReady) == 4 && offsetof(NetworkFileCache, mDirectory) == 0xc &&
                  offsetof(NetworkFileCache, mListFile) == 0x2c && offsetof(NetworkFileCache, mEntries) == 0x4c &&
                  offsetof(NetworkFileCache, mDiskLimit) == 0x6c && offsetof(NetworkFileCache, mCalls) == 0x78,
              "NetworkFileCache layout");

extern "C" const uint8_t NetworkFileCache_Constructor; // 0x97b24b
extern "C" const uint8_t NetworkFileCache_Destructor;  // 0x97b318
extern "C" const OwnedVTable ts2_NetworkFileCache_vftable;
inline const void *NetworkFileCache::OwnVTable() { return &ts2_NetworkFileCache_vftable; }

struct NetworkFileCacheAdapters {
    using Self = NetworkFileCache;
    using Entry = NetworkFileCacheEntry;
    using Buffer = NetworkFileCacheBuffer;

    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall Init(Self *self);
    static bool __fastcall Shutdown(Self *self);
    static bool __fastcall GetDirectory(Self *self, void *, cRZString *directory);
    static bool __fastcall SetDirectory(Self *self, void *, const cRZString *directory);
    static bool __fastcall GetListFile(Self *self, void *, cRZString *name);
    static bool __fastcall SetListFile(Self *self, void *, const cRZString *name);
    static bool __fastcall SetMemoryLimit(Self *self, void *, uint32_t bytes);
    static bool __fastcall SetDiskLimit(Self *self, void *, uint32_t bytes);
    static bool __fastcall SetDefaultLifetime(Self *self, void *, int32_t seconds);
    static bool __fastcall Contains(Self *self, void *, const cRZString *url);
    static bool __fastcall IsInMemory(Self *self, void *, const cRZString *url);
    static bool __fastcall IsOnDisk(Self *self, void *, const cRZString *url);
    static bool __fastcall ReadData(Self *self, void *, const cRZString *url, Buffer **buffer);
    static bool __fastcall GetFileName(Self *self, void *, const cRZString *url, cRZString *path);
    static bool __fastcall FindEntry(Self *self, void *, const cRZString *url, Entry **entry);
    static bool __fastcall GetEntry(Self *self, void *, const cRZString *url, Entry *entry);
    static bool __fastcall WriteToDisk(Self *self, void *, const cRZString *url);
    static uint32_t __fastcall GetSize(Self *self, void *, const cRZString *url);
    static int32_t __fastcall GetStoreTime(Self *self, void *, const cRZString *url);
    static uint32_t __fastcall GetTime(Self *self);
    static bool __fastcall StoreData(Self *self, void *, const cRZString *url, const char *data, uint32_t size, bool copy,
                                     bool flag, int32_t lifetime);
    static bool __fastcall StoreFile(Self *self, void *, const cRZString *url, const cRZString *path, bool copy, bool flag,
                                     int32_t lifetime);
    static bool __fastcall Remove(Self *self, void *, const cRZString *url);
    static bool __fastcall MakeEntryFile(Self *self, void *, const cRZString *url, cRZString *name);
    static bool __fastcall MakeFileName(Self *self, void *, const cRZString *url, cRZString *path,
                                        const cRZString *directory);
};
