#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

struct cGZPersistResourceKey;
struct cGZPersistResourceKeyRange;
class cIGZPersistCacheStrategy;
class cIGZPersistDBRecord;
class cIGZPersistDBSegment;
class cIGZPersistResource;
class cIGZPersistResourceFactory;
class cIGZPersistResourceKeyFilter;
class cIGZPersistResourceKeyList;

// A yes/no answer of which only the low byte (al) means anything: these slots hand another slot's whole return register
// on (3 returns slot 4's, 9 slot 8's, 23 and 24 slot 22's, 27 slot 28's), so both ends are declared as the register.
// Callers test static_cast<uint8_t>(answer).
using cGZRawBool = uint32_t;

// ForEachSegment's callback: it goes on while the callback answers non-zero.
using cGZPersistSegmentPredicate = uint8_t(__cdecl *)(cIGZPersistDBSegment *segment, uint32_t context);

// cIGZPersistResourceManager (54 slots): resources by key, from the registered caches or loaded from the database
// segments through the factory for their type. Implemented by cGZPersistResourceManager (game vtable 0xe60274) and its
// only subclass cTSPersistSystem (vtable 0xda5d74, which appends slots 54..57). Slot order = declaration order. Byte
// answers are uint8_t, so a raw byte goes through unnormalised. `ret N` per slot = 4 * the argument count. The names are
// ours, from what the implementation does; callers of other objects keep using the generated
// ifaces::cIGZPersistResourceManager view (same ABI).
class cIGZPersistResourceManager : public cIGZUnknown {
public:
    // 3
    virtual cGZRawBool GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved) = 0;
    // 4
    virtual cGZRawBool GetResourceFromSegment(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                                              uint32_t reserved, cIGZPersistDBSegment *segment) = 0;
    // 5
    virtual uint8_t GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                                       uint32_t reserved) = 0;
    // 6
    virtual uint8_t CreateResourceWithNewKey(uint32_t type, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved) = 0;
    // 7
    virtual uint8_t GetNewResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                                   uint32_t reserved) = 0;
    virtual cGZRawBool CacheResource(cIGZPersistResource *resource) = 0;                                          // 8
    virtual cGZRawBool CacheResourceWithKey(const cGZPersistResourceKey &key, cIGZPersistResource *resource) = 0; // 9
    virtual uint8_t ForgetResource(const cGZPersistResourceKey &key) = 0;                                         // 10
    virtual uint8_t IsResourceCached(const cGZPersistResourceKey &key) = 0;                                       // 11
    virtual uint8_t SaveResources(const cGZPersistResourceKeyRange &keys, cIGZPersistDBSegment *segment) = 0;     // 12
    virtual uint8_t SaveResource(const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment) = 0;            // 13
    // 14
    virtual uint8_t SaveResourceTo(cIGZPersistResource *resource, const cGZPersistResourceKey &key,
                                   cIGZPersistDBSegment *segment) = 0;
    virtual uint8_t TestForKey(const cGZPersistResourceKey &key) = 0;                                             // 15
    virtual uint32_t GetCachedKeyList(cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter) = 0;   // 16
    virtual uint32_t GetCachedKeyListOfType(cIGZPersistResourceKeyList *list, uint32_t type) = 0;                 // 17
    virtual uint32_t GetResourceKeyList(cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter) = 0; // 18
    virtual uint32_t GetResourceKeyListOfType(cIGZPersistResourceKeyList *list, uint32_t type) = 0;               // 19
    virtual uint8_t RegisterFactory(uint32_t factoryId, uint32_t type, cIGZPersistResourceFactory *factory) = 0;  // 20
    virtual uint8_t UnregisterFactory(uint32_t factoryId) = 0;                                                    // 21
    virtual cGZRawBool FindFactoryByType(uint32_t type, cIGZPersistResourceFactory **out) = 0;                    // 22
    // 23
    virtual cGZRawBool FindFactoryForKey(const cGZPersistResourceKey &key, cIGZPersistResourceFactory **out) = 0;
    virtual cGZRawBool FindFactory(cIGZPersistResource *resource, cIGZPersistResourceFactory **out) = 0;          // 24
    virtual uint32_t GetFactoryCount() = 0;                                                                       // 25
    virtual cIGZPersistResourceFactory *GetFactoryAt(uint32_t index) = 0;                                         // 26
    virtual cGZRawBool AddSegment(cIGZPersistDBSegment *segment) = 0;                                             // 27
    virtual cGZRawBool AddSegmentToFront(cIGZPersistDBSegment *segment) = 0;                                      // 28
    virtual uint8_t AddSegmentToBack(cIGZPersistDBSegment *segment) = 0;                                          // 29
    virtual uint8_t RemoveSegment(cIGZPersistDBSegment *segment) = 0;                                             // 30
    virtual uint8_t IsSegmentRegistered(cIGZPersistDBSegment *segment) = 0;                                       // 31
    virtual uint8_t FlushSegments() = 0;                                                                          // 32
    virtual uint8_t FindSegmentWithID(uint32_t segmentId, cIGZPersistDBSegment **out) = 0;                        // 33
    virtual uint8_t FindSegmentWithKey(const cGZPersistResourceKey &key, cIGZPersistDBSegment **out) = 0;         // 34
    virtual uint32_t GetSegmentCount() = 0;                                                                       // 35
    virtual cIGZPersistDBSegment *GetSegmentAt(uint32_t index) = 0;                                               // 36
    virtual uint8_t ForEachSegment(cGZPersistSegmentPredicate predicate, uint32_t context) = 0;                   // 37
    virtual uint32_t GetSegments(cIGZPersistDBSegment **out, uint32_t *count) = 0;                                // 38
    // 39
    virtual uint8_t OpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **record, uint32_t write) = 0;
    virtual uint8_t CloseRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord *const *record) = 0;        // 40
    virtual uint8_t AddCacheStrategy(cIGZPersistCacheStrategy *cache) = 0;                                        // 41
    virtual uint8_t RemoveCacheStrategy(cIGZPersistCacheStrategy *cache) = 0;                                     // 42
    virtual uint8_t GetAutoPurge() = 0;                                                                           // 43
    virtual void SetAutoPurge(uint32_t on) = 0;                                                                   // 44
    virtual uint8_t AdvanceCacheGenerations() = 0;                                                                // 45
    virtual void SetDefaultSegment(cIGZPersistDBSegment *segment) = 0;                                            // 46
    virtual cIGZPersistDBSegment *GetDefaultSegment() = 0;                                                        // 47
    virtual uint32_t FlushDefaultSegment() = 0;                                                                   // 48
    // 49
    virtual uint8_t FindCachedResource(const cGZPersistResourceKey &key, uint32_t riid, void **out) = 0;
    virtual uint8_t AddToCache(const cGZPersistResourceKey &key, cIGZPersistResource *resource) = 0;              // 50
    // 51
    virtual uint8_t CreateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                                   uint32_t reserved) = 0;
    // 52
    virtual uint8_t LoadResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags, uint32_t reserved,
                                 cIGZPersistDBSegment *segment) = 0;
    // 53
    virtual uint8_t LoadResourceFromSegment(const cGZPersistResourceKey &key, cIGZPersistResourceFactory *factory,
                                            cIGZPersistDBSegment *segment, uint32_t riid, void **out, uint32_t loadFlags,
                                            uint32_t reserved) = 0;
};
