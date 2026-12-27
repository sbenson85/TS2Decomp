#pragma once
#include "gz/cIGZPersistResourceKeyFilter.h"

#include <cstdint>

// cGZPersistResourceKeyFilterByGroup (12 bytes, the game's vtable 0xda6d98): a key filter that accepts keys of one group,
// built by the object-file references (cTSObjectFileRef.cpp) to list or forget one package's resources. Ours, with its
// own vtable of the type filter's five slots (cGZPersistResourceKeyFilterByType.h; the same shared bodies for
// QueryInterface 0x99b760, AddRef 0x148fb0, Release 0x723ae0 and the deleting destructor 0x1da0c0) but its own
// IsKeyIncluded (0x1f3d30: the key's group is the filter's). Built as the game builds it: count 0, the caller AddRefs it.
class cGZPersistResourceKeyFilterByGroup : public cIGZPersistResourceKeyFilter {
public:
    explicit cGZPersistResourceKeyFilterByGroup(uint32_t group) noexcept : mRefCount(0), mGroup(group) {}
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
    bool IsKeyIncluded(const uint32_t *key) override { return key[1] == mGroup; } // slot 3
    ~cGZPersistResourceKeyFilterByGroup() override = default;                    // slot 4

    uint32_t mRefCount; // +0x04
    uint32_t mGroup;    // +0x08
};
static_assert(sizeof(cGZPersistResourceKeyFilterByGroup) == 0xc, "group key filter layout");
