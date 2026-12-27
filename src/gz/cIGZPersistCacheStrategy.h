#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

struct cGZPersistResourceKey;
class cIGZPersistResourceKeyFilter;
class cIGZPersistResourceKeyList;

// cIGZPersistCacheStrategy (interface id 0x6bb923e4): one of the resource manager's caches, a store of loaded resources by
// key. Slots 3..17 as the manager calls them; cGZPersistCacheStrategyBasic and cTSPersistCacheStrategyGenerational derive
// from it. Byte answers are uint8_t, so a raw byte goes through unnormalised.
class cIGZPersistCacheStrategy : public cIGZUnknown {
public:
    virtual void Init() = 0;                                                                        // 3
    virtual void Shutdown() = 0;                                                                    // 4
    virtual void SetKeyFilter(cIGZUnknown *filter) = 0;                                             // 5
    virtual cIGZUnknown *GetKeyFilter() = 0;                                                        // 6
    virtual uint8_t Get(const cGZPersistResourceKey &key, void **out) = 0;                          // 7
    virtual uint8_t Add(const cGZPersistResourceKey &key, cIGZUnknown *resource) = 0;               // 8
    virtual uint8_t Remove(const cGZPersistResourceKey &key) = 0;                                   // 9
    virtual uint8_t Contains(const cGZPersistResourceKey &key) = 0;                                 // 10
    virtual uint8_t IsKeyAccepted(const cGZPersistResourceKey &key) = 0;                            // 11
    virtual uint32_t GetKeys(cIGZPersistResourceKeyList *keys, cIGZPersistResourceKeyFilter *filter) = 0; // 12
    virtual uint32_t GetKeysOfType(cIGZPersistResourceKeyList *keys, uint32_t type) = 0;            // 13
    virtual uint8_t OnAccess(uint32_t counter) = 0;                                                 // 14
    virtual uint8_t GetAutoPurge() = 0;                                                             // 15
    virtual void SetAutoPurge(uint32_t on) = 0;                                                     // 16: the low byte counts
    virtual uint8_t AdvanceGeneration() = 0;                                                        // 17
};
