#pragma once
#include "game/owned.h"
#include "ts/cITSStringPool.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>

// cTSDirectoryCache (an anonymous-namespace class of the object-file reference code, the game's vtable 0xda6db0, 0x24
// bytes): per package group, the names of the package's resources that have one, so the object-file references
// (cTSObjectFileRef.h) can find a resource by name or name one without opening every record again. Each group's listing
// is filled the first time it is asked for (cTSObjectFileRef::GetListing, 0x1f3440) and forgotten whenever a reference
// changes the package (Forget, 0x1f3ca0). One cache exists while the persist system runs (Startup 0x1f3b70 / Shutdown
// 0x1f42b0, called from cTSPersistSystem's Init and Shutdown), held in 0x10cc13c next to the string pool its names live
// in (0x10cc140).
//
// The containers are the game's: the group map hashes the group itself (0x1f3ca0 and 0x1f3440 pass the key as the hash),
// the type and instance maps hash with the library's std::hash, and the name map hashes the pooled text's address
// (pooled text is unique per pool, StdHashTable::Find64 compares text and pool).
class cTSDirectoryCache {
public:
    static constexpr uint32_t kVTable = 0xda6db0;

    struct GroupHash {
        size_t operator()(uint32_t group) const noexcept { return group; }
    };
    struct PooledTextHash {
        size_t operator()(const cTSPooledString &name) const noexcept
        {
            return std::hash<const char *>{}(name.Text());
        }
    };
    // The named resources of one type in one package (0x40 bytes).
    struct TypeEntry {
        std::unordered_map<uint16_t, cTSPooledString> mNameByInstance;               // +0x00
        std::unordered_map<cTSPooledString, uint16_t, PooledTextHash> mInstanceByName; // +0x20
    };
    using Listing = std::unordered_map<uint32_t, TypeEntry>; // by resource type

    cTSDirectoryCache() = default;
    virtual ~cTSDirectoryCache(); // slot 0 (0x1f20a0, the deleting destructor)

    // 0x1f3ca0 (thiscall, ret 4): drops the group's listing, so the next lookup reads the package again. True.
    bool Forget(uint32_t group);

    // 0x1f3b70: the cache, and the string pool from the COM director (class 0xf074e038) with flag 1 set, so pooled names
    // outlive their last handle until PurgeUnused.
    static void Startup();
    // 0x1f42b0: deletes the cache, then purges and releases the string pool.
    static void Shutdown();

    std::unordered_map<uint32_t, Listing, GroupHash> mListings; // +0x04
};
static_assert(sizeof(cTSDirectoryCache::TypeEntry) == 0x40, "type entry: two maps");
static_assert(offsetof(cTSDirectoryCache::TypeEntry, mInstanceByName) == 0x20, "layout");
static_assert(sizeof(cTSDirectoryCache) == 0x24, "the size Startup allocates and the deleting destructor frees");
static_assert(offsetof(cTSDirectoryCache, mListings) == 4, "layout");

// Owned globals (standalone/owned_statics.cpp): the cache and the string pool of the object-file references.
TS2_OWNED_STATIC(cTSDirectoryCache *, 10cc13c);
TS2_OWNED_STATIC(cITSStringPool *, 10cc140);
inline cTSDirectoryCache *&DirectoryCache() { return ts2_rva_10cc13c; }
inline cITSStringPool *&ObjectStringPool() { return ts2_rva_10cc140; }

