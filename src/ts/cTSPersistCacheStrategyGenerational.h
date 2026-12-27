#pragma once
#include "gz/cIGZPersistCacheStrategy.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/cRZRefCount.h"
#include "ts/PersistKey.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>

// cTSPersistCacheStrategyGenerational, the resource cache strategy with four generations (cIGZPersistCacheStrategy and
// cRZRefCountMT bases; 0x78 bytes). cTSPersistSystem::Init makes them. RVAs are 1.18.0.187.
//
// Standalone shape: our own vtables (the game's are 0xda7364, 24 slots, and 0xda73c8 for the base at +4), installed by
// our constructor (the game's 0x1fb300).
class cTSPersistCacheStrategyGenerational : public cIGZPersistCacheStrategy, public cRZRefCountMT {
public:
    static constexpr uint32_t kVTable = 0xda7364;
    static constexpr uint32_t kSubVTable = 0xda73c8;
    static constexpr uint32_t kObjectSize = 0x78;
    static const void *OwnVTable();
    static const void *OwnSubVTable();

    // The key hash is the sum of the four words, not noexcept (ts/PersistKey.h).
    using Key = PersistKey;
    struct Entry {
        cIGZPersistResource *mResource; // +0 counted
        uint8_t mGeneration;            // +4 the list it is in
        uint8_t mAge;                   // +5 evictions survived in this generation
        uint8_t mRecent;                // +6 used since its stamp was last set
        uint32_t mStamp;                // +8 the tick it was last used
    };
    // MSVC 14.40 containers, as the game's: its list splice and erase 0x1fc360, map erase 0x1fb250, rehash 0x1fc260,
    // insert 0x1fc200 and clear 0x1fc2f0 are their library instantiations.
    using Generation = std::list<Entry>;
    using Index = std::unordered_map<Key, Generation::iterator, PersistKeyHash, PersistKeyEqual>;

    // An eviction profile, chosen by SetProfile.
    struct Profile {
        uint32_t mMinimumAge;      // +0x00 ticks an unused entry survives an unforced eviction
        uint32_t mBudget;          // +0x04 entries per generation that AdvanceCounters has Evict walk
        uint32_t mPeriods[4];      // +0x08 calls of AdvanceCounters before each counter wraps
        uint32_t mPromoteAfter[4]; // +0x18 evictions survived before moving to the next generation (low byte)
    };

    // 0x1fb300: empty generations and index, no filter, profile 0, auto purge on, reference count 0.
    cTSPersistCacheStrategyGenerational();
    // The game constructor's shape (ecx: the caller's 0x78 bytes; answers them). Not inlined, so tests can stand in for
    // it and the image's 0x1fb300 together (shape::StandIn).
    static cTSPersistCacheStrategyGenerational *__fastcall Construct(void *memory, void *unusedEdx = nullptr);

    // Slot 0, the folded 0x1fc060 (ret 8): riid 1 or 0x6bb923e4 answers this, AddRef'd through slot 1.
    bool QueryInterface(uint32_t riid, void **out) override;
    // Slots 1 and 2 (0x1b9640, 0x1fc090): the cRZRefCountMT base's.
    uint32_t AddRef() override;
    uint32_t Release() override;
    // Slot 3, the folded 0x140fe0, a bare ret.
    void Init() override;
    // Slot 4, 0x1fc140: a forced eviction of everything through slot 23, then Clear through slot 18.
    void Shutdown() override;
    // Slot 5, the folded 0x1fc100 (ret 4): a different filter is AddRef'd, stored, and the old one released.
    void SetKeyFilter(cIGZUnknown *filter) override; // a cIGZPersistResourceKeyFilter
    // Slot 6, the folded 0x169f60.
    cIGZUnknown *GetKeyFilter() override;
    // Slot 7, 0x1fbf00 (ret 8): an indexed entry with a resource is touched (stamp = tick, recent), moved to the back of
    // its generation, and its resource handed out AddRef'd: true. An entry without one is dropped: false.
    uint8_t Get(const cGZPersistResourceKey &key, void **out) override;
    // Slot 8, 0x1fb580 (ret 8): a key not indexed: the resource is AddRef'd, given the key, appended to generation 0
    // (recent, stamped with the tick), counted and indexed: true.
    uint8_t Add(const cGZPersistResourceKey &key, cIGZUnknown *resource) override; // a cIGZPersistResource
    // Slot 9, 0x1fc160 (ret 4): drops the indexed entry (index first, then the resource's release, then the list node).
    uint8_t Remove(const cGZPersistResourceKey &key) override;
    // Slot 10, 0x1fbff0 (ret 4): whether the key is indexed.
    uint8_t Contains(const cGZPersistResourceKey &key) override;
    // Slot 11, 0x1fb790 (ret 4): whether the filter accepts the key; true without a filter.
    uint8_t IsKeyAccepted(const cGZPersistResourceKey &key) override;
    // Slot 12, 0x1fbde0 (ret 8): counts the indexed resources whose key the filter accepts (no filter: all), in index
    // order, appending the keys to `keys` when given.
    uint32_t GetKeys(cIGZPersistResourceKeyList *keys, cIGZPersistResourceKeyFilter *filter) override;
    // Slot 13, 0x1fbe70 (ret 8): GetKeys through slot 12 with a new cGZPersistResourceKeyFilterByType(type).
    uint32_t GetKeysOfType(cIGZPersistResourceKeyList *keys, uint32_t type) override;
    // Slot 14, 0x1fc040 (ret 4, the argument unused): with auto purge on, AdvanceCounters(false) through slot 22. True.
    uint8_t OnAccess(uint32_t unused) override;
    // Slots 15 and 16, the folded 0x1fc030 / 0x1fc0f0.
    uint8_t GetAutoPurge() override;
    void SetAutoPurge(uint32_t on) override;
    // Slot 17, 0x1fb830: advances the tick, then up to eight forced evictions through slot 23, stopping at the first
    // that evicts nothing. Whether any evicted.
    uint8_t AdvanceGeneration() override;
    // Slot 18, 0x1fb7b0: releases every entry's resource (no null test) generation by generation, empties the lists and
    // the index, and zeroes the count.
    virtual void Clear();
    // Slot 19, the folded 0x1fc0e0 (ret 4): stores a word nothing here reads.
    // UNKNOWN: its meaning; 0x1fc0e0 writes +0x74.
    virtual void SetUnidentified74(uint32_t value);
    // Slot 20, the folded 0x1fc130 (ret 4): the number of entries an unforced eviction leaves cached.
    virtual void SetCountLimit(uint32_t limit);
    // Slot 21, 0x1fc0a0 (ret 4): selects profile 0, 1 or 2 (ignored otherwise).
    virtual void SetProfile(uint32_t which);
    // Slot 22, 0x1fbd90 (ret 4): advances the four counters like an odometer over the profile's periods (counter 0
    // wraps at once when `force`), then evicts through slot 23, unforced, from one generation more than the number of
    // counters that wrapped. Answers that eviction's result.
    virtual bool AdvanceCounters(uint8_t force);
    // Slot 23, 0x1fb870 (ret 0xc). Without force, nothing happens while the count is within the limit (false; the tick
    // is not advanced). Otherwise generations 0 .. min(levels, 4) - 1 are walked front to back, at most `budget` entries
    // each (the walk rotates the list to resume at the next entry). An entry whose resource has fewer than 2 uses is
    // restamped if recent, and evicted when forced or older than the profile's minimum age: its index entry is erased
    // (found by its key, or by a scan of the index when the key does not lead to it), the resource released, the node
    // and the count dropped; without force the walk stops once the count is within the limit. Any other entry is marked
    // recent if in use, and in generations 0..2 ages; at the generation's threshold it moves to the back of the next
    // generation and is indexed there. Advances the tick; whether anything was evicted.
    virtual bool Evict(int32_t levels, uint8_t force, uint32_t budget);

    // 0x1fb4f0: releases the filter and destroys the index and the generations (the resources are not released).
    ~cTSPersistCacheStrategyGenerational() override;

    Generation mGenerations[4];               // +0x0c
    Index mIndex;                             // +0x2c
    cIGZPersistResourceKeyFilter *mKeyFilter; // +0x4c
    uint32_t mTick;                           // +0x50
    uint32_t mCount;                          // +0x54
    uint32_t mCountLimit;                     // +0x58
    const Profile *mProfile;                  // +0x5c
    uint32_t mCounters[4];                    // +0x60
    uint8_t mAutoPurge;                       // +0x70
    uint32_t mUnidentified74;                 // +0x74 UNKNOWN: only slot 19 writes it
};
static_assert(sizeof(cTSPersistCacheStrategyGenerational::Entry) == 0xc, "generational entry");
static_assert(sizeof(cTSPersistCacheStrategyGenerational::Profile) == 0x28, "eviction profile");
static_assert(sizeof(cTSPersistCacheStrategyGenerational) == cTSPersistCacheStrategyGenerational::kObjectSize, "size");
static_assert(offsetof(cTSPersistCacheStrategyGenerational, mGenerations) == 0x0c, "generations");
static_assert(offsetof(cTSPersistCacheStrategyGenerational, mIndex) == 0x2c, "index");
static_assert(offsetof(cTSPersistCacheStrategyGenerational, mKeyFilter) == 0x4c, "filter");
static_assert(offsetof(cTSPersistCacheStrategyGenerational, mTick) == 0x50, "tick");
static_assert(offsetof(cTSPersistCacheStrategyGenerational, mProfile) == 0x5c, "profile");
static_assert(offsetof(cTSPersistCacheStrategyGenerational, mAutoPurge) == 0x70, "auto purge");

extern "C" const uint8_t ts2_cTSPersistCacheStrategyGenerational_vftable;
extern "C" const uint8_t ts2_cTSPersistCacheStrategyGenerational_sub_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSPersistCacheStrategyGenerational_vftable=??_7cTSPersistCacheStrategyGenerational@@6BcIGZPersistCacheStrategy@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistCacheStrategyGenerational_sub_vftable=??_7cTSPersistCacheStrategyGenerational@@6BcRZRefCountMT@@@")
inline const void *cTSPersistCacheStrategyGenerational::OwnVTable()
{
    return &ts2_cTSPersistCacheStrategyGenerational_vftable;
}
inline const void *cTSPersistCacheStrategyGenerational::OwnSubVTable()
{
    return &ts2_cTSPersistCacheStrategyGenerational_sub_vftable;
}
