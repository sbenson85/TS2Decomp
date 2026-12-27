#include "app/AppServices2.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "rz/cGZAllocatorService.h"
#include "simantics/PrimTCommon.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <functional>
#include <new>
#include <stdexcept>
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/cITSGlobals.h"

using namespace primT;

// ---------------------------------------------------------------------------------------------------------
// The array the object keeps: three pointers (first, last, end of storage) of 16-bit values, a std::vector<short>
// laid out the same way whose storage comes from the allocator service. The game's own (unoptimised) copies of the
// vector operations are reproduced here, because their growth rule is visible in the capacity: 1.5x, at least the
// size needed (0x47b780, 0x52bf90).
// ---------------------------------------------------------------------------------------------------------

namespace {

struct ShortVec {
    int16_t *mFirst; // +0
    int16_t *mLast;  // +4
    int16_t *mEnd;   // +8

    uint32_t Size() const { return static_cast<uint32_t>(mLast - mFirst); }
    uint32_t Capacity() const { return static_cast<uint32_t>(mEnd - mFirst); }
};

constexpr uint32_t kMaxCount = 0x7fffffff;

// The grown capacity: 1.5 times the old one (the maximum when that would overflow), at least `needed`.
uint32_t GrownCapacity(uint32_t capacity, uint32_t needed)
{
    const uint32_t half = capacity >> 1;
    if (capacity > kMaxCount - half) return kMaxCount;
    const uint32_t grown = capacity + half;
    return grown < needed ? needed : grown;
}

int16_t *AllocateShorts(uint32_t count)
{
    return static_cast<int16_t *>(as2::AllocateViaAllocatorService(count * 2, 0));
}

void ReleaseOld(ShortVec &v)
{
    if (v.mFirst) FreeThroughAllocatorService(v.mFirst, v.Capacity());
}

// 0x47b780 (__thiscall, one stack argument for the position, one for the value pointer): insertion into a full
// vector. Returns the new position of the element.
int16_t *InsertGrow(ShortVec &v, int16_t *pos, int16_t value)
{
    const uint32_t size = v.Size();
    if (size == kMaxCount) std::_Xlength_error("vector too long");
    const uint32_t newCapacity = GrownCapacity(v.Capacity(), size + 1);
    int16_t *fresh = AllocateShorts(newCapacity);
    int16_t *placed = fresh + (pos - v.mFirst);
    *placed = value;
    int16_t *out = fresh;
    for (int16_t *in = v.mFirst; in != pos; ++in) *out++ = *in;
    if (pos != v.mLast) {
        out = placed + 1;
        for (int16_t *in = pos; in != v.mLast; ++in) *out++ = *in;
    }
    ReleaseOld(v);
    v.mFirst = fresh;
    v.mLast = fresh + size + 1;
    v.mEnd = fresh + newCapacity;
    return placed;
}

// 0x57bc90: insert(pos, value).
void Insert(ShortVec &v, int16_t *pos, int16_t value)
{
    if (v.mLast == v.mEnd) {
        InsertGrow(v, pos, value);
        return;
    }
    if (pos == v.mLast) {
        *v.mLast = value;
        ++v.mLast;
        return;
    }
    const int16_t copy = value;
    int16_t *oldLast = v.mLast;
    *oldLast = oldLast[-1];
    ++v.mLast;
    std::memmove(pos + 1, pos, static_cast<size_t>(oldLast - 1 - pos) * 2);
    *pos = copy;
}

// 0x5799b0: push_back.
void PushBack(ShortVec &v, int16_t value)
{
    if (v.mLast != v.mEnd) {
        *v.mLast = value;
        ++v.mLast;
    } else {
        InsertGrow(v, v.mLast, value);
    }
}

// 0x5a9ca0: erase(pos) of one element.
void Erase(ShortVec &v, int16_t *pos)
{
    std::memmove(pos, pos + 1, static_cast<size_t>(v.mLast - (pos + 1)) * 2);
    --v.mLast;
}

// 0x57b6f0: resize(count); new elements are zero (0x52bf90 and 0x57bbb0 both clear them: the value argument the
// caller passes, a stack byte it never set, is ignored).
void Resize(ShortVec &v, uint32_t count)
{
    const uint32_t size = v.Size();
    if (count < size) {
        v.mLast = v.mFirst + count;
    } else if (count > size) {
        if (count > v.Capacity()) {
            if (count >= 0x80000000u) std::_Xlength_error("vector too long");
            const uint32_t newCapacity = GrownCapacity(v.Capacity(), count);
            int16_t *fresh = AllocateShorts(newCapacity);
            std::memset(fresh + size, 0, static_cast<size_t>(count - size) * 2);
            for (uint32_t i = 0; i < size; ++i) fresh[i] = v.mFirst[i];
            ReleaseOld(v);
            v.mFirst = fresh;
            v.mLast = fresh + count;
            v.mEnd = fresh + newCapacity;
        } else {
            std::memset(v.mLast, 0, static_cast<size_t>(count - size) * 2);
            v.mLast += count - size;
        }
    }
}

#pragma pack(push, 1)
struct Prim76Params {
    const void *mVptr;     // +0x00
    uint8_t mReserved;     // +0x04
    uint8_t mOp;           // +0x05
    uint8_t mTargetFlag;   // +0x06
    int16_t mListIndex;    // +0x07
    uint8_t mValScope;     // +0x09
    uint16_t mValId;       // +0x0a
    uint8_t mArgScope;     // +0x0c
    uint16_t mArgId;       // +0x0d
};
#pragma pack(pop)
static_assert(offsetof(Prim76Params, mOp) == 5);
static_assert(offsetof(Prim76Params, mTargetFlag) == 6);
static_assert(offsetof(Prim76Params, mListIndex) == 7);
static_assert(offsetof(Prim76Params, mValScope) == 9);
static_assert(offsetof(Prim76Params, mValId) == 0xa);
static_assert(offsetof(Prim76Params, mArgScope) == 0xc);
static_assert(offsetof(Prim76Params, mArgId) == 0xd);

// cTSObject slots 265 and 266: one of the object's arrays, and how many it has.
struct ObjectArraysView : padslots::PadAfter<cIGZUnknown, 262> {
    virtual ShortVec *GetObjectArray(uint32_t index) = 0; // slot 265
    virtual uint32_t GetObjectArrayCount() = 0;          // slot 266
};

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x76
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimTObject::Prim76(void *frame, const PrimParamView *param)
{
    (void)frame;
    const auto *p = reinterpret_cast<const Prim76Params *>(param);
    void *table = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectTable());
    void *target = this;
    if (p->mTargetFlag != 0) {
        void *sub = &mSecondary;
        void *source = reinterpret_cast<void *>(As<ifaces::cTSTreeSim>(sub)->GetTopFrame());
        const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(source)->GetStackObjectId());
        target = As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(id));
        if (!target) Raise(8);
    }

    const int16_t number = p->mListIndex;
    const int16_t count = static_cast<int16_t>(As<ObjectArraysView>(target)->GetObjectArrayCount());
    if (number < 0 || count <= number) Raise(0x6c);
    ShortVec *vec = As<ObjectArraysView>(target)->GetObjectArray(static_cast<uint32_t>(static_cast<uint16_t>(number)));
    if (!vec) Raise(0x6c);

    SimDataRef firstDest;
    firstDest.Reset();
    const int16_t value = Read(p->mValScope, p->mValId, &firstDest);

    switch (p->mOp) {
    case 0: // clear
        vec->mLast = vec->mFirst;
        return 1;
    case 1: { // length
        if (!firstDest.HasData()) Raise(0x13);
        if (!firstDest.Set(static_cast<int32_t>(vec->Size()))) Raise(0x14);
        return 1;
    }
    case 2: // resize
        Resize(*vec, static_cast<uint32_t>(static_cast<int32_t>(value)));
        return 1;
    case 3: // fill
        for (int16_t *it = vec->mFirst; it != vec->mLast; ++it) *it = value;
        return 1;
    case 4: // insert at the front
        Insert(*vec, vec->mFirst, value);
        return 1;
    case 5: // append
        PushBack(*vec, value);
        return 1;
    case 6: { // insert before an index
        const int16_t index = Read(p->mArgScope, p->mArgId);
        if (index < 0 || static_cast<uint32_t>(static_cast<int32_t>(index)) >= vec->Size()) Raise(0x6d);
        Insert(*vec, vec->mFirst + index, value);
        return 1;
    }
    case 7: // erase the front
        if (vec->Size() == 0) Raise(0x6d);
        Erase(*vec, vec->mFirst);
        return 1;
    case 8: // erase the back
        if (vec->Size() == 0) Raise(0x6d);
        --vec->mLast;
        return 1;
    case 9: { // erase at an index
        const int16_t index = Read(p->mArgScope, p->mArgId);
        if (index < 0 || static_cast<uint32_t>(static_cast<int32_t>(index)) >= vec->Size()) Raise(0x6d);
        Erase(*vec, vec->mFirst + index);
        return 1;
    }
    case 10: { // find
        SimDataRef foundDest;
        foundDest.Reset();
        const int16_t start = Read(p->mArgScope, p->mArgId, &foundDest);
        if (start < 0 || static_cast<uint32_t>(static_cast<int32_t>(start)) >= vec->Size()) return 0;
        int16_t *found = std::find(vec->mFirst + start, vec->mLast, value);
        if (found == vec->mLast) return 0;
        if (!foundDest.HasData()) Raise(0x13);
        if (!foundDest.Set(static_cast<int32_t>(found - vec->mFirst))) Raise(0x14);
        return 1;
    }
    case 11: { // swap
        const int16_t other = Read(p->mArgScope, p->mArgId);
        if (value < 0 || static_cast<uint32_t>(static_cast<int32_t>(value)) >= vec->Size()) Raise(0x6d);
        if (other < 0 || static_cast<uint32_t>(static_cast<int32_t>(other)) >= vec->Size()) Raise(0x6d);
        std::swap(vec->mFirst[value], vec->mFirst[other]);
        return 1;
    }
    case 12: // sort, descending
        std::sort(vec->mFirst, vec->mLast, std::greater<int16_t>());
        return 1;
    case 13: // sort, ascending
        std::sort(vec->mFirst, vec->mLast, std::less<int16_t>());
        return 1;
    default:
        Raise(1);
    }
}
