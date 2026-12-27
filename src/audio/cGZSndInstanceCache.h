#pragma once
// cGZSndInstanceCache (lane 261225zr): the sound system's instance cache (class 0xbdf613b4, iid 0x3df613a1): lists of 32-bit
// values, each under a group's id. cGZSndSys makes one and hands it out (slots 45 and 46); no caller of its slots has been
// found, so what the values are isn't known. 0x10 bytes, /O1, vtable 0xe81288. RVAs 1.18.0.187.
//
// Only the constructor and the destructor name the vtable, and only the factory calls the constructor.
#include "gz/cIGZUnknown.h"
#include "rz/GameAllocator.h" // GZServiceAllocator

#include <cstdint>
#include <list>
#include <map>
#include <memory>

class cIGZSndInstanceCache : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x3df613a1;
    using InstanceList = std::list<uint32_t, GZServiceAllocator<uint32_t>>;

    virtual bool AddGroup(uint32_t group) = 0;                            // 3
    virtual bool RemoveGroup(uint32_t group) = 0;                         // 4
    virtual bool HasGroup(uint32_t group) = 0;                            // 5
    virtual bool AddInstance(uint32_t group, uint32_t instance) = 0;      // 6: once in a group, which is made when it is new
    virtual bool RemoveFirst(uint32_t group, uint32_t unused) = 0;        // 7: false without the group
    virtual bool HasInstances(uint32_t group, uint32_t unused) = 0;       // 8
    virtual InstanceList *GetInstances(uint32_t group) = 0;               // 9: null without the group
    virtual bool RemoveInstance(uint32_t instance) = 0;                   // 10: from every group
    virtual bool FindGroup(uint32_t instance, uint32_t *group) = 0;       // 11: the first that has it
};

class cGZSndInstanceCache : public cIGZSndInstanceCache {
public:
    static constexpr uint32_t kVTable = 0xe81288; // the game's

    cGZSndInstanceCache(); // 0xb272c3
    cGZSndInstanceCache(const cGZSndInstanceCache &) = delete;
    cGZSndInstanceCache &operator=(const cGZSndInstanceCache &) = delete;

    static cGZSndInstanceCache *__cdecl Create(); // 0xb2231d: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb27489
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0xb274ad

    bool AddGroup(uint32_t group) override;                          // slot 3, 0xb2739f
    bool RemoveGroup(uint32_t group) override;                       // slot 4, 0xb27541
    bool HasGroup(uint32_t group) override;                          // slot 5, 0xb27470
    bool AddInstance(uint32_t group, uint32_t instance) override;    // slot 6, 0xb2734c
    bool RemoveFirst(uint32_t group, uint32_t unused) override;      // slot 7, 0xb27515
    bool HasInstances(uint32_t group, uint32_t unused) override;     // slot 8, 0xb27455
    InstanceList *GetInstances(uint32_t group) override;             // slot 9, 0xb27436
    bool RemoveInstance(uint32_t instance) override;                 // slot 10, 0xb274c4
    bool FindGroup(uint32_t instance, uint32_t *group) override;     // slot 11, 0xb273ea

    virtual ~cGZSndInstanceCache();                                  // slot 12, 0xb2732d (0xb272dc)

private:
    uint32_t mRefCount = 0;                                     // +0x04
    std::map<uint32_t, std::unique_ptr<InstanceList>> mGroups;  // +0x08
};
static_assert(sizeof(cGZSndInstanceCache) == 0x10);
