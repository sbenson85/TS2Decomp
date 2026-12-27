#include "simantics/RefCountedDeque.h"

#include "gz/cIGZUnknown.h"

#include <stdexcept>
#include <utility>

void __cdecl ThrowDequeRangeError()
{
    std::_Xout_of_range("invalid deque<T> subscript");
}

void RefCountedDeque::PushBack(void *const *itemRef)
{
    void *const item = *itemRef;
    mItems.push_back(item);
    if (item) static_cast<cIGZUnknown *>(item)->AddRef();
}

void RefCountedDeque::PopFront() noexcept
{
    void *const front = mItems.front();
    if (front) static_cast<cIGZUnknown *>(front)->Release();
    mItems.pop_front();
}

void RefCountedDeque::PopBack() noexcept
{
    void *const back = mItems.back();
    if (back) static_cast<cIGZUnknown *>(back)->Release();
    mItems.pop_back();
}

void RefCountedDeque::PushFront(void *item)
{
    mItems.push_front(item);
    if (item) static_cast<cIGZUnknown *>(item)->AddRef();
}

void RefCountedDeque::TruncateFrom(uint32_t index) noexcept
{
    while (Size() > index) PopBack();
}

void RefCountedDeque::Assign(const RefCountedDeque &other)
{
    TruncateFrom(other.Size());
    for (uint32_t i = 0; i < other.Size(); ++i) {
        void *const item = *other.At(i);
        if (i == Size()) {
            PushBack(&item);
            continue;
        }
        void *&slot = *At(i);
        if (slot == item) continue;
        void *const old = slot;
        slot = item;
        if (item) static_cast<cIGZUnknown *>(item)->AddRef();
        if (old) static_cast<cIGZUnknown *>(old)->Release();
    }
}

void RefCountedDeque::Clear() noexcept
{
    while (!mItems.empty()) {
        void *const back = mItems.back();
        if (back) static_cast<cIGZUnknown *>(back)->Release();
        mItems.pop_back();
    }
    // Frees the blocks and the map: the original's tidy leaves map and map size at 0.
    std::deque<void *>().swap(mItems);
}

void **RefCountedDeque::At(uint32_t index)
{
    return &mItems.at(index);
}
