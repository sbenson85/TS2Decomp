#pragma once
#include "game/vtable.h"
#include "rz/GameAllocator.h" // GZServiceAllocator

#include <cstdint>
#include <vector>
#include "ifaces/cGZPersistDBSegment.h"
#include "ifaces/cIGZPersistDBSegment.h"

// The game's vectors of counted pointers that grow through the allocator service. Their range insert (0x1d6520) is library
// code (db/library-matches.jsonl: vector::_Insert_counted_range), so this is the toolchain's vector over the same three
// pointers. The element has a copy and no move, as the original's: growing counts the elements again and releases the old
// ones. Slot 1 of the object counts, slot 2 releases; a null is left alone.
struct CountedRefElement {
    void *mObject = nullptr;

    CountedRefElement() = default;
    explicit CountedRefElement(void *object) : mObject(object)
    {
        if (mObject) As<ifaces::cIGZPersistDBSegment>(mObject)->AddRef();
    }
    CountedRefElement(const CountedRefElement &other) : mObject(other.mObject)
    {
        if (mObject) As<ifaces::cIGZPersistDBSegment>(mObject)->AddRef();
    }
    CountedRefElement &operator=(const CountedRefElement &other)
    {
        void *const old = mObject;
        if (other.mObject) As<ifaces::cIGZPersistDBSegment>(other.mObject)->AddRef();
        mObject = other.mObject;
        if (old) As<ifaces::cGZPersistDBSegment>(old)->Release();
        return *this;
    }
    ~CountedRefElement()
    {
        if (mObject) As<ifaces::cGZPersistDBSegment>(mObject)->Release();
    }
};
static_assert(sizeof(CountedRefElement) == 4, "a counted pointer");

using CountedServiceVector = std::vector<CountedRefElement, GZServiceAllocator<CountedRefElement>>;
static_assert(sizeof(CountedServiceVector) == 12, "the game's three pointers");

using CountedHeapVector = std::vector<CountedRefElement>;
static_assert(sizeof(CountedHeapVector) == 12, "the game's three pointers");

// insert(end, first, first + count) on a vector the game owns (`vector` is its three pointers).
inline void AppendCounted(void *vector, void *const *first, uint32_t count)
{
    auto *const target = static_cast<CountedServiceVector *>(vector);
    const auto *const from = reinterpret_cast<const CountedRefElement *>(first);
    target->insert(target->end(), from, from + count);
}

// resize(slots, nullptr) on a vector the game owns (`vector` is its three pointers; library code 0x4992c0).
inline void ResizeCounted(void *vector, uint32_t slots)
{
    auto *const target = static_cast<CountedServiceVector *>(vector);
    const CountedRefElement empty;
    target->resize(slots, empty);
}

// reserve(count) on an operator-new-backed vector of counted pointers (`vector` is its three pointers; library code 0x158da0).
inline void ReserveCountedHeap(void *vector, uint32_t count)
{
    static_cast<CountedHeapVector *>(vector)->reserve(count);
}
