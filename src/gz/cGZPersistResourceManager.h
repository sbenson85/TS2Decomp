#pragma once
#include "gz/cIGZPersistResourceManager.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZCriticalSection.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <unordered_map>

// cGZPersistResourceManager, the game's resource manager: it maps resource keys to loaded resources (through its cache
// strategies), loads them from its database segments through the factory registered for their type, and saves them back.
// RVAs are 1.18.0.187. The game builds it only inside cTSPersistSystem's constructor (0x1d8b90), its one subclass.
//
// Faces as the game's (RTTI): cIGZPersistResourceManager at +0x00 (54 slots, vtable 0xe60274), rz::cRZSystemService at
// +0x04 (its cIGZSystemService face, 13 slots, 0xe60350) with cRZUnknownMT at +0x08 (6 slots, 0xe60388). 0xa8 bytes.
//   +0x20  lock A: the factory maps
//   +0x28  factory id -> factory (list head +0x2c, size +0x30)
//   +0x48  resource type -> factory id
//   +0x68  lock B: the segments and the default segment
//   +0x70  the segments, std::deque (element count +0x80)
//   +0x84  the default segment (counted)
//   +0x88  lock C: the cache strategies
//   +0x90  std::list of counted cache strategies (head, size; refuses to grow past 0x15555555)
//   +0x98  lock D: the new-key fields
//   +0xa0  the instance of the next new key
//   +0xa4  the group of new keys

// The deque at +0x70 (MSVC std::deque<uint32_t>). Element i is
// map[((offset + i) >> 2) & (mapSize - 1)][(offset + i) & 3]; mapSize is a power of two.
struct cGZPersistDeque {
    void *proxy;      // +0x00 (+0x70): iterator proxy whose first dword points back at the deque
    cIGZPersistDBSegment ***map; // +0x04 (+0x74): block pointers, four elements per block
    uint32_t mapSize; // +0x08 (+0x78)
    uint32_t offset;  // +0x0c (+0x7c): position of element 0 in the blocks
    uint32_t size;    // +0x10 (+0x80): element count
};
static_assert(sizeof(cGZPersistDeque) == 0x14, "cGZPersistDeque layout");

// Node of the hash maps at +0x28 and +0x48 (MSVC std::list layout under a hash map; key at +8,
// mapped value at +0xc).
struct cGZPersistListNode {
    cGZPersistListNode *next;
    cGZPersistListNode *prev;
    uint32_t key;
    union {
        uint32_t value;                      // the type map: a factory id
        cIGZPersistResourceFactory *factory; // the factory map
    };
};
static_assert(sizeof(cGZPersistListNode) == 0x10, "cGZPersistListNode layout");

// A resource key (type, group, instance, resource), as resources return it from slot 3 (by value). 16 bytes: the
// game's slot 3 implementations (e.g. 0x49e6c0) copy 16 bytes into the caller's key; a 12-byte key here let them
// write past our stack temporary (crash in neighbourhood save, runs46).
struct cGZPersistResourceKey {
    uint32_t type;
    uint32_t group;
    uint32_t instance;
    uint32_t resource;
};
static_assert(sizeof(cGZPersistResourceKey) == 0x10, "resource key layout");

// SaveResources' keys: {begin, end}.
struct cGZPersistResourceKeyRange {
    const cGZPersistResourceKey *begin;
    const cGZPersistResourceKey *end;
};

// A bucket of those maps: its first and last node in the list ({head, head} when empty).
struct cGZPersistBucket {
    cGZPersistListNode *first;
    cGZPersistListNode *last;
};

// The hash maps at +0x28 (factory id -> factory) and +0x48 (resource type -> factory id): the MSVC unordered_multimap
// layout of the game's STL, uint32_t keys hashed with FNV-1a over their four bytes. The manager holds them as the library
// type; this view of the layout is for cTSPersistSystem's raw tables and for tests.
struct cGZPersistHashMap {
    float maxLoadFactor;          // +0x00
    cGZPersistListNode *head;     // +0x04: list sentinel (end())
    uint32_t size;                // +0x08
    cGZPersistBucket *buckets;    // +0x0c: bucket vector begin
    cGZPersistBucket *bucketsEnd; // +0x10
    cGZPersistBucket *bucketsCap; // +0x14
    uint32_t mask;                // +0x18: bucket count - 1
    uint32_t maxIndex;            // +0x1c: bucket count

    // An empty map as the game's constructors build it: max load factor 1.0, an empty list whose sentinel is a fresh node
    // of `nodeSize` bytes, eight buckets, each empty (both ends the sentinel), mask 7.
    void Construct(uint32_t nodeSize);
    // The destructor of such a map with 0x10-byte nodes and plain values (std::unordered_map<uint32_t, uint32_t>, the
    // game's 0x15d6a0, a library match: ours is the same code).
    void Destroy();

};
static_assert(sizeof(cGZPersistHashMap) == 0x20, "cGZPersistHashMap layout");
static_assert(sizeof(std::unordered_multimap<uint32_t, uint32_t>) == sizeof(cGZPersistHashMap), "the maps' library type");
static_assert(sizeof(std::deque<cIGZPersistDBSegment *>) == sizeof(cGZPersistDeque), "the segment deque's library type");

// List node of the list at +0x90 (MSVC std::list layout; 12 bytes, value at +8).
struct cGZPersistValueNode {
    cGZPersistValueNode *next;
    cGZPersistValueNode *prev;
    cIGZPersistCacheStrategy *value;
};
static_assert(sizeof(cGZPersistValueNode) == 0xc, "cGZPersistValueNode layout");

class cGZPersistResourceManager : public cIGZPersistResourceManager, public rz::cRZSystemService {
public:
    static constexpr uint32_t kVTable = 0xe60274; // the game's
    static constexpr uint32_t kSize = 0xa8;
    static constexpr uint32_t kServiceId = 0x56b906e;
    static constexpr int32_t kPriority = 1000000;
    static constexpr uint32_t kIID = 0x656b8efc;

    // 0x9b3f30: the system service, the locks, the empty maps, deque and strategy list, then a basic cache strategy.
    cGZPersistResourceManager();
    ~cGZPersistResourceManager() override; // 0x9b4120; deleting 0x9b41d0 (its +8 thunk 0x9b41c4)

    // 0x9b3120 (__cdecl): the class factory (class 0x656b8f27).
    static cIGZUnknown *__cdecl Create();

    // cIGZUnknown (all three faces). QueryInterface, 0x9b5100: riid kIID stores this in *out and AddRefs it (through
    // slot 1); anything else is the cRZSystemService QueryInterface of the face at +4 (`out` is not checked). AddRef and
    // Release are the service's (the folded 0x145240 / 0x1a85b0).
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // 0x9b4d70: slot 4 with no segment.
    cGZRawBool GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                           uint32_t reserved) override;
    // 0x9b4e40: the cached resource (slot 49); otherwise loads it (slot 52, from `segment` when given), caches it (slot 50)
    // and asks it for `riid`. The loaded resource is released.
    cGZRawBool GetResourceFromSegment(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                                      uint32_t reserved, cIGZPersistDBSegment *segment) override;
    // 0x9b4d20: loads a new, uncached resource (slot 52) and asks it for `riid`.
    uint8_t GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                               uint32_t reserved) override;
    // 0x9b4c20: under lock C, takes the next instance under lock D, creates a resource (slot 51) for the key {type, new-key
    // group, instance, 0}, sets its key and asks it for `riid`; when that succeeds, caches it. (Lock D is entered twice.)
    uint8_t CreateResourceWithNewKey(uint32_t type, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved) override;
    // 0x9b4b70: under lock C, creates the resource for `key` (slot 51), sets its key and asks it for `riid`; when that
    // succeeds, caches it. The created resource is released either way.
    uint8_t GetNewResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                           uint32_t reserved) override;
    // 0x9b5460: a null resource: false. Otherwise under lock C, caches it under its key unless that key is cached.
    cGZRawBool CacheResource(cIGZPersistResource *resource) override;
    // 0x9b5430: gives the resource the key, then slot 8.
    cGZRawBool CacheResourceWithKey(const cGZPersistResourceKey &key, cIGZPersistResource *resource) override;
    // 0x9b5d30: under lock C, for the strategies in order while the answer is 0: one that holds the key removes it, and the
    // answer is its removal's.
    uint8_t ForgetResource(const cGZPersistResourceKey &key) override;
    // 0x9b4f80: under lock C, whether some strategy holds the key.
    uint8_t IsResourceCached(const cGZPersistResourceKey &key) override;
    // 0x9b5560: slot 13 for every key of the range (all are called); true when every one succeeded.
    uint8_t SaveResources(const cGZPersistResourceKeyRange &keys, cIGZPersistDBSegment *segment) override;
    // 0x9b55b0: gets the resource (slot 3) and saves it (slot 14); false when there is none.
    uint8_t SaveResource(const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment) override;
    // 0x9b5610: writes `resource` into `segment`. A record for the resource's key is reopened for writing (mode 3) and
    // emptied, otherwise one is created for `key`; the resource's factory (slot 24) writes it and the record is closed. A
    // record left open on failure is aborted.
    uint8_t SaveResourceTo(cIGZPersistResource *resource, const cGZPersistResourceKey &key,
                           cIGZPersistDBSegment *segment) override;
    // 0x9b59c0: under lock B, whether some segment has a record for the key.
    uint8_t TestForKey(const cGZPersistResourceKey &key) override;
    // 0x9b4d90: under lock C, the sum of the strategies' key listings.
    uint32_t GetCachedKeyList(cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter) override;
    // 0x9b4df0: slot 16 with a new type key filter, AddRef'd around the call.
    uint32_t GetCachedKeyListOfType(cIGZPersistResourceKeyList *list, uint32_t type) override;
    // 0x9b4970: under lock B, the sum of the segments' key listings.
    uint32_t GetResourceKeyList(cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter) override;
    // 0x9b49f0: slot 18 with a new type key filter, as slot 17.
    uint32_t GetResourceKeyListOfType(cIGZPersistResourceKeyList *list, uint32_t type) override;
    // 0x9b5380: registers a factory for a record type. A null factory is created through the framework
    // (GetClassObject(factoryId, factory iid)), a given one is AddRef'd; under lock A it goes into both maps.
    uint8_t RegisterFactory(uint32_t factoryId, uint32_t type, cIGZPersistResourceFactory *factory) override;
    // 0x9b5b20: under lock A, releases and erases every factory under the id, then every type that maps to it.
    uint8_t UnregisterFactory(uint32_t factoryId) override;
    // 0x9b47d0: under lock A, the factory registered for the type, AddRef'd.
    cGZRawBool FindFactoryByType(uint32_t type, cIGZPersistResourceFactory **out) override;
    // 0x9b4790: slot 22 for the key's type.
    cGZRawBool FindFactoryForKey(const cGZPersistResourceKey &key, cIGZPersistResourceFactory **out) override;
    // 0x9b47b0: slot 22 for the resource's type.
    cGZRawBool FindFactory(cIGZPersistResource *resource, cIGZPersistResourceFactory **out) override;
    // 0x9b4b50: under lock A, the number of factories.
    uint32_t GetFactoryCount() override;
    // 0x9b4b10: under lock A, factory `index` in map order (null past the end; not AddRef'd).
    cIGZPersistResourceFactory *GetFactoryAt(uint32_t index) override;
    // 0x1e36e0: a tail jump to slot 28.
    cGZRawBool AddSegment(cIGZPersistDBSegment *segment) override;
    // 0x9b52c0: under lock B, AddRefs the segment, removes it (slot 30) and pushes it to the front.
    cGZRawBool AddSegmentToFront(cIGZPersistDBSegment *segment) override;
    // 0x9b5200: as slot 28, pushing to the back.
    uint8_t AddSegmentToBack(cIGZPersistDBSegment *segment) override;
    // 0x9b5a60: under lock B, releases and erases the first occurrence of the segment.
    uint8_t RemoveSegment(cIGZPersistDBSegment *segment) override;
    // 0x9b5940: under lock B, whether the segment is in the deque.
    uint8_t IsSegmentRegistered(cIGZPersistDBSegment *segment) override;
    // 0x9b4890: under lock B, flushes every segment; true when all did.
    uint8_t FlushSegments() override;
    // 0x9b46f0: under lock B, the first segment with the id, AddRef'd into *out (null when none; `out` is required).
    uint8_t FindSegmentWithID(uint32_t segmentId, cIGZPersistDBSegment **out) override;
    // 0x9b4650: under lock B, the first segment with a record for the key, AddRef'd into *out (null when none).
    uint8_t FindSegmentWithKey(const cGZPersistResourceKey &key, cIGZPersistDBSegment **out) override;
    // 0x9b4f50: under lock B, the number of segments.
    uint32_t GetSegmentCount() override;
    // 0x9b4ed0: under lock B, segment `index` (null past the end; not AddRef'd).
    cIGZPersistDBSegment *GetSegmentAt(uint32_t index) override;
    // 0x9b45f0: no lock. Calls the predicate for the segments in order until it answers 0; the answer is the last call's.
    // A null predicate or no segments leaves eax as the caller had it in the original (undefined): 0 here.
    uint8_t ForEachSegment(cGZPersistSegmentPredicate predicate, uint32_t context) override;
    // 0x9b4520: no lock. Copies up to *count segments into `out`, each AddRef'd, and sets *count to the number copied (left
    // alone when `out` is null or *count is 0). Returns the number of segments.
    uint32_t GetSegments(cIGZPersistDBSegment **out, uint32_t *count) override;
    // 0x9b50a0: the key's segment (slot 34) opens the record, for writing (mode 3) when the low byte of `write` is set,
    // otherwise for reading (mode 1).
    uint8_t OpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **record, uint32_t write) override;
    // 0x9b43e0: closes *record and releases it; neither `this` nor the key is used.
    uint8_t CloseRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord *const *record) override;
    // 0x9b4290: under lock C, puts the strategy at the front of the list (AddRef'd) unless it is there already.
    uint8_t AddCacheStrategy(cIGZPersistCacheStrategy *cache) override;
    // 0x9b54e0: under lock C, removes and releases the strategy's first entry.
    uint8_t RemoveCacheStrategy(cIGZPersistCacheStrategy *cache) override;
    // 0x9b4ff0: under lock C, the OR of the strategies' auto-purge flags.
    uint8_t GetAutoPurge() override;
    // 0x9b5740: under lock C, sets every strategy's auto-purge flag.
    void SetAutoPurge(uint32_t on) override;
    // 0x9b4920: under lock C, advances every strategy's generation; the OR of their answers.
    uint8_t AdvanceCacheGenerations() override;
    // 0x9b5790: under lock B, replaces the default segment (the new one AddRef'd, the old one released).
    void SetDefaultSegment(cIGZPersistDBSegment *segment) override;
    // 0x9b4f20: under lock B, the default segment.
    cIGZPersistDBSegment *GetDefaultSegment() override;
    // 0x9b4400: under lock B, flushes the default segment if there is one; returns lock B's Unlock answer (a tail call).
    uint32_t FlushDefaultSegment() override;
    // 0x9b4a40: under lock C, the first strategy holding the key hands its resource over, which is asked for `riid`.
    uint8_t FindCachedResource(const cGZPersistResourceKey &key, uint32_t riid, void **out) override;
    // 0x9b4360: under lock C, adds the resource to the first strategy that accepts the key; false when none does.
    uint8_t AddToCache(const cGZPersistResourceKey &key, cIGZPersistResource *resource) override;
    // 0x9b44c0: a new resource of the key's type from its factory (slot 23).
    uint8_t CreateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                           uint32_t reserved) override;
    // 0x9b4430: the key's factory (slot 23) and `segment`, or the key's segment (slot 34) when it is null, then slot 53.
    uint8_t LoadResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved,
                         cIGZPersistDBSegment *segment) override;
    // 0x9b5140: does not use `this`. Opens the segment's record for the key and has the factory create the resource from it;
    // sets its key, asks it for `riid` and closes the record. On failure the record is aborted.
    uint8_t LoadResourceFromSegment(const cGZPersistResourceKey &key, cIGZPersistResourceFactory *factory,
                                    cIGZPersistDBSegment *segment, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved) override;

    // cIGZSystemService (+4). Shutdown, 0x9b57e0: under lock C each strategy is shut down and the list emptied; under lock
    // A every factory released and the factory map cleared (the type map is left as it is); under lock B each segment is
    // closed, shut down and released, the deque cleared, then the default segment flushed, closed, shut down and
    // released. True. cTSPersistSystem overrides it and calls this at its end.
    bool Shutdown() override;
    bool OnIdle(uint32_t counter) override;
    // OnIdle's body, 0x9b5040: under lock C, ORs every strategy's access answer into the counter's low byte, which is
    // the whole answer (a byte, not a 0 / 1).
    uint8_t IdleCacheStrategies(uint32_t counter);

    // The maps are the library's (the inserts are the game's multimap instantiations 0x9b3cf0 and 0x314ec0: FNV-1a
    // std::hash of the uint32 key, node 0x10); cGZPersistHashMap above describes their layout.
    using FactoryMap = std::unordered_multimap<uint32_t, cIGZPersistResourceFactory *>;
    using TypeMap = std::unordered_multimap<uint32_t, uint32_t>;
    using SegmentDeque = std::deque<cIGZPersistDBSegment *>;

    cRZCriticalSection mLockA;             // +0x20
    FactoryMap mFactories;                 // +0x28: factory id -> factory
    TypeMap mTypes;                        // +0x48: resource type -> factory id
    cRZCriticalSection mLockB;             // +0x68
    SegmentDeque mSegments;                // +0x70
    cIGZPersistDBSegment *mDefaultSegment; // +0x84
    cRZCriticalSection mLockC;             // +0x88
    cGZPersistValueNode *mStrategies;      // +0x90: the list's sentinel
    uint32_t mStrategyCount;               // +0x94
    cRZCriticalSection mLockD;             // +0x98
    uint32_t mNextInstance;                // +0xa0
    uint32_t mNewKeyGroup;                 // +0xa4

private:
    void ClearStrategyList();
};

static_assert(sizeof(cGZPersistResourceManager) == cGZPersistResourceManager::kSize, "cGZPersistResourceManager size");
static_assert(offsetof(cGZPersistResourceManager, mLockA) == 0x20, "mLockA");
static_assert(offsetof(cGZPersistResourceManager, mFactories) == 0x28, "mFactories");
static_assert(offsetof(cGZPersistResourceManager, mTypes) == 0x48, "mTypes");
static_assert(offsetof(cGZPersistResourceManager, mLockB) == 0x68, "mLockB");
static_assert(offsetof(cGZPersistResourceManager, mSegments) == 0x70, "mSegments");
static_assert(offsetof(cGZPersistResourceManager, mDefaultSegment) == 0x84, "mDefaultSegment");
static_assert(offsetof(cGZPersistResourceManager, mLockC) == 0x88, "mLockC");
static_assert(offsetof(cGZPersistResourceManager, mStrategies) == 0x90, "mStrategies");
static_assert(offsetof(cGZPersistResourceManager, mStrategyCount) == 0x94, "mStrategyCount");
static_assert(offsetof(cGZPersistResourceManager, mLockD) == 0x98, "mLockD");
static_assert(offsetof(cGZPersistResourceManager, mNextInstance) == 0xa0, "mNextInstance");
static_assert(offsetof(cGZPersistResourceManager, mNewKeyGroup) == 0xa4, "mNewKeyGroup");

// The hook entries' entry points (docs/standalone-shape.md): `this` in ecx, the object built with the game's tables or
// ours, each running the member qualified, never through the object's vtable. Shutdown and OnIdle are slots of the face
// at +4, which is their `this`. The deleting destructor 0x9b41d0 has none: only the game's +8 vtable reaches it.
struct cGZPersistResourceManagerAdapters {
    static cGZPersistResourceManager *__fastcall Construct(void *memory, void *edx); // 0x9b3f30
    static void __fastcall Destruct(cGZPersistResourceManager *self, void *edx);     // 0x9b4120
    static bool __fastcall QueryInterface(cGZPersistResourceManager *self, void *edx, uint32_t riid, void **out);
    static uint8_t __fastcall Shutdown(cIGZSystemService *face, void *edx);
    static uint8_t __fastcall OnIdle(cIGZSystemService *face, void *edx, uint32_t counter);
    static cGZRawBool __fastcall GetResource(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved);
    static cGZRawBool __fastcall GetResourceFromSegment(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall GetPrivateResource(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved);
    static uint8_t __fastcall CreateResourceWithNewKey(cGZPersistResourceManager *self, void *edx, uint32_t type, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved);
    static uint8_t __fastcall GetNewResource(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved);
    static cGZRawBool __fastcall CacheResource(cGZPersistResourceManager *self, void *edx, cIGZPersistResource *resource);
    static cGZRawBool __fastcall CacheResourceWithKey(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, cIGZPersistResource *resource);
    static uint8_t __fastcall ForgetResource(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key);
    static uint8_t __fastcall IsResourceCached(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key);
    static uint8_t __fastcall SaveResources(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKeyRange &keys, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall SaveResource(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall SaveResourceTo(cGZPersistResourceManager *self, void *edx, cIGZPersistResource *resource, const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall TestForKey(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key);
    static uint32_t __fastcall GetCachedKeyList(cGZPersistResourceManager *self, void *edx, cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter);
    static uint32_t __fastcall GetCachedKeyListOfType(cGZPersistResourceManager *self, void *edx, cIGZPersistResourceKeyList *list, uint32_t type);
    static uint32_t __fastcall GetResourceKeyList(cGZPersistResourceManager *self, void *edx, cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter);
    static uint32_t __fastcall GetResourceKeyListOfType(cGZPersistResourceManager *self, void *edx, cIGZPersistResourceKeyList *list, uint32_t type);
    static uint8_t __fastcall RegisterFactory(cGZPersistResourceManager *self, void *edx, uint32_t factoryId, uint32_t type, cIGZPersistResourceFactory *factory);
    static uint8_t __fastcall UnregisterFactory(cGZPersistResourceManager *self, void *edx, uint32_t factoryId);
    static cGZRawBool __fastcall FindFactoryByType(cGZPersistResourceManager *self, void *edx, uint32_t type, cIGZPersistResourceFactory **out);
    static cGZRawBool __fastcall FindFactoryForKey(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, cIGZPersistResourceFactory **out);
    static cGZRawBool __fastcall FindFactory(cGZPersistResourceManager *self, void *edx, cIGZPersistResource *resource, cIGZPersistResourceFactory **out);
    static uint32_t __fastcall GetFactoryCount(cGZPersistResourceManager *self, void *edx);
    static cIGZPersistResourceFactory *__fastcall GetFactoryAt(cGZPersistResourceManager *self, void *edx, uint32_t index);
    static cGZRawBool __fastcall AddSegment(cGZPersistResourceManager *self, void *edx, cIGZPersistDBSegment *segment);
    static cGZRawBool __fastcall AddSegmentToFront(cGZPersistResourceManager *self, void *edx, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall AddSegmentToBack(cGZPersistResourceManager *self, void *edx, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall RemoveSegment(cGZPersistResourceManager *self, void *edx, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall IsSegmentRegistered(cGZPersistResourceManager *self, void *edx, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall FlushSegments(cGZPersistResourceManager *self, void *edx);
    static uint8_t __fastcall FindSegmentWithID(cGZPersistResourceManager *self, void *edx, uint32_t segmentId, cIGZPersistDBSegment **out);
    static uint8_t __fastcall FindSegmentWithKey(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, cIGZPersistDBSegment **out);
    static uint32_t __fastcall GetSegmentCount(cGZPersistResourceManager *self, void *edx);
    static cIGZPersistDBSegment *__fastcall GetSegmentAt(cGZPersistResourceManager *self, void *edx, uint32_t index);
    static uint8_t __fastcall ForEachSegment(cGZPersistResourceManager *self, void *edx, cGZPersistSegmentPredicate predicate, uint32_t context);
    static uint32_t __fastcall GetSegments(cGZPersistResourceManager *self, void *edx, cIGZPersistDBSegment **out, uint32_t *count);
    static uint8_t __fastcall OpenRecord(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, cIGZPersistDBRecord **record, uint32_t write);
    static uint8_t __fastcall CloseRecord(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, cIGZPersistDBRecord *const *record);
    static uint8_t __fastcall AddCacheStrategy(cGZPersistResourceManager *self, void *edx, cIGZPersistCacheStrategy *cache);
    static uint8_t __fastcall RemoveCacheStrategy(cGZPersistResourceManager *self, void *edx, cIGZPersistCacheStrategy *cache);
    static uint8_t __fastcall GetAutoPurge(cGZPersistResourceManager *self, void *edx);
    static void __fastcall SetAutoPurge(cGZPersistResourceManager *self, void *edx, uint32_t on);
    static uint8_t __fastcall AdvanceCacheGenerations(cGZPersistResourceManager *self, void *edx);
    static void __fastcall SetDefaultSegment(cGZPersistResourceManager *self, void *edx, cIGZPersistDBSegment *segment);
    static cIGZPersistDBSegment *__fastcall GetDefaultSegment(cGZPersistResourceManager *self, void *edx);
    static uint32_t __fastcall FlushDefaultSegment(cGZPersistResourceManager *self, void *edx);
    static uint8_t __fastcall FindCachedResource(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, uint32_t riid, void **out);
    static uint8_t __fastcall AddToCache(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, cIGZPersistResource *resource);
    static uint8_t __fastcall CreateResource(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved);
    static uint8_t __fastcall LoadResource(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved, cIGZPersistDBSegment *segment);
    static uint8_t __fastcall LoadResourceFromSegment(cGZPersistResourceManager *self, void *edx, const cGZPersistResourceKey &key, cIGZPersistResourceFactory *factory, cIGZPersistDBSegment *segment, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved);
};
