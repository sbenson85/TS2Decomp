#pragma once
// Shared by the Create-a-Sim container tests (cas_skin_filters.cpp, cas_body_part_system_part_mesh.cpp): the allocator
// service with a log of its blocks, and the net count of heap blocks of a call.
#include "difftest.h"
#include "free_recorder.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

namespace castest {

// The heap blocks a call makes less those it frees.
template <class F> long long BlocksOf(F &&call)
{
    difftest::AllocationCounter counter;
    call();
    counter.Stop();
    return counter.Blocks();
}

// Stands for the allocator service (the cache 0x10c95d4 and its guard): the containers' node blocks, logged by size.
struct LoggedAllocator {
    static inline std::vector<int64_t> log; // +size: an allocation; -1 - size: a free
    static inline std::map<void *, uint32_t> live;

    static void *__fastcall Alloc(void *, void *, uint32_t bytes)
    {
        const difftest::NotCounted quiet;
        void *const block = std::malloc(bytes);
        std::memset(block, 0xcd, bytes);
        log.push_back(bytes);
        live[block] = bytes;
        return block;
    }
    static void __fastcall Free(void *, void *, void *block)
    {
        const difftest::NotCounted quiet;
        const auto it = live.find(block);
        log.push_back(it == live.end() ? INT64_MIN : -1 - int64_t(it->second));
        if (it == live.end()) return;
        live.erase(it);
        std::free(block);
    }

    explicit LoggedAllocator(difftest::Context &ctx) : mCache(ctx.image.At<void *>(0x10c95d4)), mGuard(ctx.image.At<int>(0x10c95d8))
    {
        std::memcpy(mTable, ctx.image.At<void>(0xda3cd4), sizeof(mTable));
        mTable[3] = reinterpret_cast<const void *>(&Alloc);
        mTable[4] = reinterpret_cast<const void *>(&Free);
        mSavedCache = *mCache;
        mSavedGuard = *mGuard;
        *mCache = &mObject;
        *mGuard = INT32_MIN;
        log.clear();
        live.clear();
    }
    LoggedAllocator(const LoggedAllocator &) = delete;
    LoggedAllocator &operator=(const LoggedAllocator &) = delete;
    ~LoggedAllocator()
    {
        *mCache = mSavedCache;
        *mGuard = mSavedGuard;
    }

private:
    void **mCache;
    int *mGuard;
    void *mSavedCache;
    int mSavedGuard;
    const void *mTable[8];
    const void *const *mObject = mTable;
};

} // namespace castest
