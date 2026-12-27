#pragma once
// A vector of counted pointers in the game allocator's storage (ServiceRefVector) with logging elements, shared by the tests
// of the vector itself (simantics_service_ref_vector.cpp) and of its callers (simantics_edith_object.cpp).
#include "difftest.h"
#include "rz/RZMemory.h"
#include "simantics/ServiceRefVector.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace cvw {

struct Counted {
    void **vt;
    uint32_t id;
    int32_t refs;
};

constexpr int kObjects = 8;

struct CountWorld {
    Counted objects[kObjects];
    std::vector<uint32_t> events;
    int throwAtAddRef = 0; // the Nth AddRef throws (0: none)
    int addRefCalls = 0;
};
inline CountWorld *gCounts = nullptr;

inline uint32_t __fastcall CountedAddRef(Counted *self, void *)
{
    gCounts->events.push_back(0x100u | self->id);
    if (++gCounts->addRefCalls == gCounts->throwAtAddRef) throw 0x77;
    ++self->refs;
    return 0;
}
inline uint32_t __fastcall CountedRelease(Counted *self, void *)
{
    gCounts->events.push_back(0x200u | self->id);
    --self->refs;
    return 0;
}
inline void *gCountedVt[3] = {nullptr, reinterpret_cast<void *>(&CountedAddRef), reinterpret_cast<void *>(&CountedRelease)};

inline uint32_t IdOf(const void *p)
{
    return p ? static_cast<const Counted *>(p)->id : 0;
}

inline void InitObjects(CountWorld &w, std::mt19937 &r)
{
    for (int i = 0; i < kObjects; ++i) w.objects[i] = {gCountedVt, static_cast<uint32_t>(i + 1), static_cast<int32_t>(r() % 5)};
}

// A vector with `size` random elements (some null) in a block of `capacity` elements (no block for capacity 0).
inline void BuildVector(CountWorld &w, std::mt19937 &r, ServiceRefVector &v, uint32_t size, uint32_t capacity)
{
    v.mFirst = v.mLast = v.mEnd = nullptr;
    if (capacity == 0) return;
    v.mFirst = static_cast<void **>(RZMemory::Malloc(capacity * 4));
    for (uint32_t i = 0; i < size; ++i) v.mFirst[i] = r() % 6 == 0 ? nullptr : &w.objects[r() % kObjects];
    v.mLast = v.mFirst + size;
    v.mEnd = v.mFirst + capacity;
}

inline void DescribeVector(const ServiceRefVector &v, std::vector<uint32_t> &out)
{
    out.push_back(v.mFirst != nullptr);
    out.push_back(static_cast<uint32_t>(v.mEnd - v.mFirst));
    out.push_back(static_cast<uint32_t>(v.mLast - v.mFirst));
    for (void **p = v.mFirst; p != v.mLast; ++p) out.push_back(IdOf(*p));
}

inline void DescribeWorld(const CountWorld &w, std::vector<uint32_t> &out)
{
    for (const Counted &o : w.objects) out.push_back(static_cast<uint32_t>(o.refs));
    out.push_back(0xe0e0e0e0u);
    out.insert(out.end(), w.events.begin(), w.events.end());
}

// Whether `block` (of `bytes`) is free again: the allocator hands it out for the next request of that size. The probe is given back.
inline bool IsFree(void *block, uint32_t bytes)
{
    void *const probe = RZMemory::Malloc(bytes);
    const bool free = probe == block;
    RZMemory::Free(probe);
    return free;
}

// While alive, the allocator service cache of the image (0x10c95d4, guard 0x10c95d8) holds an object with the game's own service
// vtable (slot 3 allocates, slot 4 frees, both through the game allocator), so the original's allocations meet ours.
struct AllocatorServiceScope {
    void **cache;
    int *guard;
    void *savedCache;
    int savedGuard;
    alignas(8) uint8_t object[16];
    explicit AllocatorServiceScope(difftest::Context &ctx) : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int>(0x10c95d8))
    {
        savedCache = *cache;
        savedGuard = *guard;
        std::memset(object, 0, sizeof(object));
        const void *vtable = ctx.image.At<void>(0xda3cd4);
        std::memcpy(object, &vtable, sizeof(vtable));
        *cache = object;
        *guard = INT32_MIN;
    }
    AllocatorServiceScope(const AllocatorServiceScope &) = delete;
    ~AllocatorServiceScope()
    {
        *cache = savedCache;
        *guard = savedGuard;
    }
};

} // namespace cvw
