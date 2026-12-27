#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/PersistKey.h"

#include <cstdint>

class cIGZPersistResource;

// cITSPersistContext (interface id 0x105231cf): a set of loaded resources, indexed by resource key, that is saved and
// released together.
class cITSPersistContext : public cIGZUnknown {
public:
    virtual uint8_t GetResource(const PersistKey *key, uint32_t iid, void **out) = 0;                             // 3
    virtual bool AddResource(cIGZPersistResource *resource, uint8_t dirty, uint32_t priority, uint32_t mask) = 0; // 4
    virtual bool RemoveResource(const PersistKey *key) = 0;                                                       // 5
    virtual uint8_t DeleteResource(const PersistKey *key) = 0;                                                    // 6
    virtual uint8_t FindIndexedResource(const PersistKey *key, uint32_t iid, void **out) = 0;                     // 7
    virtual bool HasResource(const PersistKey *key) = 0;                                                          // 8
    virtual bool RemoveGroup(const uint32_t *group) = 0;                                                          // 9
    virtual bool SetDirty(const PersistKey *key, uint32_t dirty) = 0;                                             // 10
    virtual bool GetDirty(const PersistKey *key, uint8_t *out) = 0;                                               // 11
    virtual bool SetMask(const PersistKey *key, uint32_t mask) = 0;                                               // 12
    virtual bool GetMask(const PersistKey *key, uint32_t *out) = 0;                                               // 13
    virtual uint8_t Save(uint8_t force, uint32_t mask) = 0;                                                       // 14
    virtual bool Clear() = 0;                                                                                     // 15
    virtual uint8_t ReleaseResources(uint32_t mask) = 0;                                                          // 16
};
