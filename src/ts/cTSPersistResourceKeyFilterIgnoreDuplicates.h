#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <set>

// cTSPersistResourceKeyFilterIgnoreDuplicates (0x1c bytes, the game's vtable 0xda62d4; in an anonymous namespace of the
// persist system): a key filter that accepts each matching key once. The persist system's ListKeys family builds it
// (cTSPersistSystem vf19, ListKeysOfType, ListKeys; constructor 0x1d8b10) and hands it to every segment, so a key that
// several segments hold is listed once. Slots: QueryInterface (the folded 0x99b760), AddRef (0x148fb0), Release
// (0x723ae0), IsKeyIncluded (0x1e1ff0) and the deleting destructor (0x1da2e0), the first three as the type filter's
// (gz/cGZPersistResourceKeyFilterByType.h).
//
// Ours so far: IsKeyIncluded, hooked on the game's objects (src/hook/tables/PersistKeyFilters.cpp). The builders in
// ts/cTSPersistSystem.cpp still make the game's object (its vtable) by hand; moving them to `new` of this class is the
// rest of the class's work.
class cTSPersistResourceKeyFilterIgnoreDuplicates : public cIGZUnknown {
public:
    // The keys seen are ordered by type, group, resource, then instance (the original's compare chain takes words 0,
    // 1, 3, 2, each unsigned).
    struct KeyLess {
        bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const
        {
            if (a.type != b.type) return a.type < b.type;
            if (a.group != b.group) return a.group < b.group;
            if (a.resource != b.resource) return a.resource < b.resource;
            return a.instance < b.instance;
        }
    };

    // As 0x1d8b10 leaves it: count 0, no key seen, neither field matched (mType and mGroup are left for the builder).
    cTSPersistResourceKeyFilterIgnoreDuplicates() : mRefCount(0), mMatchType(false), mMatchGroup(false) {}

    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != 0x8865cd89 && riid != 1) return false;
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override
    {
        if (mRefCount > 1) return --mRefCount;
        delete this;
        return 0;
    }
    // Slot 3, 0x1e1ff0 (ret 4): a key not seen before that matches the fields asked for (the type, the group, or
    // both); an accepted key is remembered. With neither field asked for, nothing is accepted.
    virtual bool IsKeyIncluded(const uint32_t *key);
    virtual ~cTSPersistResourceKeyFilterIgnoreDuplicates() = default; // slot 4

    uint32_t mRefCount;                                 // +0x04
    std::set<cGZPersistResourceKey, KeyLess> mSeen;     // +0x08 (head, size)
    uint32_t mType;                                     // +0x10: matched against the key's type
    uint32_t mGroup;                                    // +0x14: matched against the key's group
    bool mMatchType;                                    // +0x18
    bool mMatchGroup;                                   // +0x19
};
static_assert(offsetof(cTSPersistResourceKeyFilterIgnoreDuplicates, mSeen) == 0x8, "seen-key set offset");
static_assert(offsetof(cTSPersistResourceKeyFilterIgnoreDuplicates, mType) == 0x10, "type offset");
static_assert(offsetof(cTSPersistResourceKeyFilterIgnoreDuplicates, mMatchGroup) == 0x19, "group flag offset");
static_assert(sizeof(cTSPersistResourceKeyFilterIgnoreDuplicates) == 0x1c, "ignore-duplicates key filter layout");
