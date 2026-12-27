#include "sg/AnimPathsCommon.h"

#include "rz/RZMemory.h"

namespace nGZSceneDBAnim::paths {

void *PoolTake(Pool &pool)
{
    uint8_t *element = static_cast<uint8_t *>(pool.freeList);
    if (!element) {
        void **const block = static_cast<void **>(RZMemory::Malloc(pool.blockSize + 8));
        block[0] = pool.blocks;
        uint8_t *const first = Bytes(block + 1);
        pool.blocks = block;
        const uint32_t count = pool.blockSize / pool.elementSize;
        // With a count of 0 this is first - elementSize, as in the original (never so in game).
        uint8_t *const last = first + uint32_t((count - 1) * pool.elementSize);
        for (uint8_t *p = first; p < last; p += pool.elementSize) {
            void *next = p + pool.elementSize;
            std::memcpy(p, &next, sizeof(next));
        }
        void *nullNext = nullptr;
        std::memcpy(last, &nullNext, sizeof(nullNext));
        element = first;
    }
    void *nextFree = nullptr;
    std::memcpy(&nextFree, element, sizeof(nextFree));
    pool.freeList = nextFree;
    return element;
}

void PoolGive(Pool &pool, void *element)
{
    if (!element) return;
    std::memcpy(element, &pool.freeList, sizeof(pool.freeList));
    pool.freeList = element;
}

} // namespace nGZSceneDBAnim::paths
