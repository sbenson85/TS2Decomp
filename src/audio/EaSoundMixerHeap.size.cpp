// EA iSND mixer: the heap in the work buffer the game hands over. Callers hold the mixer lock.
#include "audio/EaSoundMixerInternal.h"

#include <cstring>

namespace isnd {

namespace {
constexpr int kAlignment = 16;
constexpr int kEntryBytes = sizeof(HeapBlock);

int EndOf(const HeapBlock &block) { return block.offset + block.size; }
} // namespace

// 0xea273: the base is aligned past the header; the limit leaves room for the alignment and four table entries.
void InitializeHeap(void *buffer, int size)
{
    Heap *const heap = static_cast<Heap *>(buffer);
    MixerHeap() = heap;
    heap->size = size;
    heap->blocks = reinterpret_cast<HeapBlock *>(static_cast<uint8_t *>(buffer) + size - kEntryBytes);
    const uintptr_t afterHeader = reinterpret_cast<uintptr_t>(heap + 1);
    heap->base = reinterpret_cast<uint8_t *>((afterHeader + kAlignment - 1) & ~uintptr_t(kAlignment - 1));
    const int usable = size - (kAlignment - 1);
    heap->limit = usable - 4 * kEntryBytes;
    heap->lowestFree = usable;
}

// 0xea252: cuts a free range at the heap's limit.
void ClampToHeap(const int *start, int *size)
{
    const int limit = MixerHeap()->limit;
    if (uint32_t(*start + *size) > uint32_t(limit)) *size = limit - *start;
}

// 0xea2ce: the first gap that is big enough, or the space after the last block.
void *HeapAllocate(int size)
{
    Heap &heap = *MixerHeap();
    const int needed = (size + kAlignment - 1) & ~(kAlignment - 1);

    int index = 0, start = 0;
    bool inGap = false;
    for (; index > heap.last; --index) {
        const HeapBlock &block = heap.blocks[index];
        start = index == 0 ? 0 : EndOf(heap.blocks[index + 1]);
        int room = block.offset - start;
        ClampToHeap(&start, &room);
        if (needed <= room) {
            inGap = true;
            break;
        }
    }
    if (inGap) {
        for (int i = heap.last; i < index; ++i) heap.blocks[i] = heap.blocks[i + 1];
    } else {
        start = index == 0 ? 0 : EndOf(heap.blocks[index + 1]);
        int room = heap.limit - start;
        ClampToHeap(&start, &room);
        if (needed > room) return nullptr;
    }

    heap.blocks[index] = {start, needed};
    --heap.last;
    heap.limit -= kEntryBytes;
    const int left = heap.limit - start - needed;
    if (left < heap.lowestFree) heap.lowestFree = left;
    return heap.base + start;
}

// 0xea3d0: a pointer that isn't a block of the heap is ignored.
void HeapFree(void *block)
{
    Heap &heap = *MixerHeap();
    const int offset = int(static_cast<uint8_t *>(block) - heap.base);
    for (int index = 0; index > heap.last; --index) {
        if (heap.blocks[index].offset != offset) continue;
        ++heap.last;
        heap.limit += kEntryBytes;
        for (int i = index; i > heap.last; --i) heap.blocks[i] = heap.blocks[i - 1];
        return;
    }
}

// 0xe975d
void *__cdecl CopyBytes(void *to, const void *from, size_t size) { return std::memcpy(to, from, size); }

// 0xeeba9
void GrowArray(void **block, int *capacity, int wanted, int elementSize)
{
    const int before = *capacity;
    if (before >= wanted) return;
    if (before == 0) *capacity = wanted;
    while (*capacity < wanted) *capacity *= 2;
    void *const old = *block, *const grown = HeapAllocate(*capacity * elementSize);
    if (old) {
        std::memcpy(grown, old, size_t(before * elementSize));
        HeapFree(old);
    }
    *block = grown;
}

// 0xecc2c
int HeapPercentUsed()
{
    if (!Initialized()) return kStatusNotStarted;
    const Heap &heap = *MixerHeap();
    return (heap.size - heap.lowestFree) * 100 / heap.size;
}

// 0xea2c9
int HeapUsage() { return HeapPercentUsed(); }

// 0xeafd0
void ClearMemory(void *memory, int size)
{
    if (size > 0) std::memset(memory, 0, size_t(size));
}

} // namespace isnd
