// The person's motive-increment vector (std::vector<cMotiveInc>, +0x5ec): its reallocating insert. In its own file so
// Prim1D calls it rather than an inlined copy (Prim1D's test stands it in).
#include "simantics/PrimPerson.h"

#include <memory>
#include <new>
#include <stdexcept>
#include <vector>

// ---------------------------------------------------------------------------------------------------------------------
// 0x50da10, std::vector<cMotiveInc>::_Emplace_reallocate
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// cMotiveInc's copy constructor: installs cTSPersonMotiveInc's vtable and copies mMotive, mRate, mTarget (leaving +6 padding untouched).
void ConstructMotiveInc(MotiveInc *to, const MotiveInc &from)
{
    ::new (to) MotiveInc(from);
}

void CopyMotiveIncs(const MotiveInc *first, const MotiveInc *last, MotiveInc *to)
{
    for (; first != last; ++first, ++to) ConstructMotiveInc(to, *first);
}

} // namespace

MotiveInc *MotiveIncVector::EmplaceReallocate(MotiveInc *where, const MotiveInc *value)
{
    constexpr size_t kMaxSize = 0x0fffffff;
    const size_t oldSize = static_cast<size_t>(mLast - mFirst);
    // Unreachable in a 32-bit process (the size is an arithmetic shift of the byte distance); the library's check.
    if (oldSize == kMaxSize) throw std::length_error("vector too long");
    const size_t newSize = oldSize + 1;
    // The library's growth rule: 1.5 times the capacity, at least the new size, at most max_size.
    const size_t oldCapacity = static_cast<size_t>(mEnd - mFirst);
    size_t newCapacity;
    if (oldCapacity > kMaxSize - oldCapacity / 2) newCapacity = kMaxSize;
    else {
        const size_t geometric = oldCapacity + oldCapacity / 2;
        newCapacity = geometric < newSize ? newSize : geometric;
    }
    std::allocator<MotiveInc> allocator;
    MotiveInc *block = allocator.allocate(newCapacity);
    MotiveInc *inserted = block + (where - mFirst);
    ConstructMotiveInc(inserted, *value); // before the old elements move: value may be one of them
    CopyMotiveIncs(mFirst, where, block);
    CopyMotiveIncs(where, mLast, inserted + 1);
    // The elements need no destruction (cMotiveInc's destructor does nothing); the old block is freed.
    if (mFirst) allocator.deallocate(mFirst, oldCapacity);
    mFirst = block;
    mLast = block + newSize;
    mEnd = block + newCapacity;
    return inserted;
}

// ---------------------------------------------------------------------------------------------------------------------
// 0x50f4d0, std::vector<cMotiveInc>::_Reallocate_exactly
// ---------------------------------------------------------------------------------------------------------------------

void MotiveIncVector::ReallocateExactly(const uint32_t *newCapacity)
{
    std::allocator<MotiveInc> allocator;
    const size_t capacity = *newCapacity;
    const size_t size = static_cast<size_t>(mLast - mFirst);
    MotiveInc *block = allocator.allocate(capacity); // bad_array_new_length beyond max_size, as the library's
    CopyMotiveIncs(mFirst, mLast, block);
    if (mFirst) allocator.deallocate(mFirst, static_cast<size_t>(mEnd - mFirst));
    mFirst = block;
    mLast = block + size;
    mEnd = block + capacity;
}

// ---------------------------------------------------------------------------------------------------------------------
// 0x524d30, std::vector<cMotiveInc>::insert(where, count, value)
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// The person's vector seen as the library's (the same three pointers); cTSPersonMotiveInc's implicit copy constructor
// installs its vtable and copies fields only (leaving +6 padding untouched), its copy assignment preserves the vtable,
// and its destructor is trivial.
using MotiveIncStdVector = std::vector<MotiveInc>;
static_assert(sizeof(MotiveIncStdVector) == sizeof(MotiveIncVector), "std::vector layout");

} // namespace

MotiveInc **MotiveIncVector::InsertN(MotiveInc **out, MotiveInc *where, uint32_t count, const MotiveInc *value)
{
    auto &vector = *reinterpret_cast<MotiveIncStdVector *>(this);
    const auto inserted = vector.insert(vector.begin() + (where - mFirst), count, *value);
    *out = mFirst + (inserted - vector.begin());
    return out;
}
