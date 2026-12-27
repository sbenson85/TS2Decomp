#include "rz/RZBlockPool.h"

#include "rz/GeneralAllocator.h"
#include "rz/cRZCriticalSection.h"

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iterator>

// Our tables under C names (cRZSlabAllocatorAdapters, the header) and the constructors under C names for their hook
// rows: the game's 0x1bdd0e, 0x1bdce5 and 0x1bdd4e are these functions themselves.
#pragma comment(linker, "/alternatename:_ts2_cRZSlabAllocatorLargeBase_vftable=??_7?$cRZSlabAllocator@$0O@$0BA@@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZSlabAllocatorLarge_vftable=??_7cRZSlabAllocatorLarge@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZSlabAllocatorSmallBase_vftable=??_7?$cRZSlabAllocator@$08$0O@@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZSlabAllocatorSmall_vftable=??_7cRZSlabAllocatorSmall@@6B@")
#pragma comment(linker, "/alternatename:_cRZSlabAllocatorLargeBase_Constructor=??0?$cRZSlabAllocator@$0O@$0BA@@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZSlabAllocatorSmallBase_Constructor=??0?$cRZSlabAllocator@$08$0O@@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZSlabAllocatorSmall_Constructor=??0cRZSlabAllocatorSmall@@QAE@PAVcRZSlabAllocatorLarge@@@Z")

extern "C" const uint8_t ts2_cRZSlabAllocatorLargeBase_vftable;
extern "C" const uint8_t ts2_cRZSlabAllocatorLarge_vftable;
extern "C" const uint8_t ts2_cRZSlabAllocatorSmallBase_vftable;
extern "C" const uint8_t ts2_cRZSlabAllocatorSmall_vftable;

namespace {

// x86 shifts use the count modulo 32 (a log2 size below the unit wraps the unit count, as in the original).
uint32_t Shl(uint32_t value, uint32_t count) { return value << (count & 31); }

// The bits of a block `width` units wide (a power of two), (1 << width) - 1 as the original's x86 shift computes it: a
// block of a whole region or more (width 32 and up) shifts by a multiple of 32, that is by 0, and gets no bits.
uint32_t UnitMask(uint32_t width) { return width >= 32 ? 0 : (1u << width) - 1; }

// Distance in bytes from a region's start to a block (any block: the caller then checks it falls in the region). The
// block may lie in another allocation, so the addresses are subtracted as integers, not as pointers.
uint32_t OffsetIn(const uint8_t *region, const uint8_t *block)
{
    return static_cast<uint32_t>(std::bit_cast<uintptr_t>(block) - std::bit_cast<uintptr_t>(region));
}

} // namespace

template <int UnitLog2, int SourceLog2>
cRZSlabAllocator<UnitLog2, SourceLog2>::cRZSlabAllocator() : mNextUnit(0), mCurrent(mPartial.end())
{
}

template <int UnitLog2, int SourceLog2> uint8_t *cRZSlabAllocator<UnitLog2, SourceLog2>::Alloc(uint32_t log2Size)
{
    uint32_t k = log2Size - UnitLog2;
    for (;;) {
        auto it = mCurrent;
        if (it == mPartial.end()) {
            it = mPartial.begin();
            mCurrent = it;
        }
        if (it != mPartial.end()) {
            uint32_t width = Shl(1, k);
            uint32_t mask = UnitMask(width);
            uint32_t start = Shl(0x1f, k) & mNextUnit & 0x1f;
            uint32_t first = Shl(mask, start);
            do {
                uint32_t bits = first;
                for (uint32_t steps = 0; steps < 32; steps += width) {
                    if (!(it->second & bits)) {
                        // ORIGINAL-BUG: a block the size of a whole region (2^(granularity + 5)) has
                        // width 32, so its mask is (1 << 32) - 1 = 0 on x86: it always "fits" and no
                        // bits are set, so the region is handed out again.
                        uint32_t unit = start + steps;
                        it->second |= bits;
                        mCurrent = it;
                        mNextUnit = unit + width;
                        uint8_t *block = it->first + (Shl(unit, UnitLog2) & Shl(0x1f, UnitLog2));
                        if (it->second == 0xffffffffu) {
                            mCurrent = std::next(it);
                            mFull.insert({it->first, it->second});
                            mPartial.erase(mPartial.find(it->first));
                        }
                        return block;
                    }
                    // The next candidate (a rotation: bits is only non-zero when width is below 32).
                    bits = _rotl(bits, static_cast<int>(width));
                }
                if (++it == mPartial.end()) it = mPartial.begin();
            } while (it != mCurrent);
        }
        uint32_t bitmap = 0;
        uint8_t *region = NewRegion(&bitmap);
        if (!region) return nullptr;
        mCurrent = mPartial.insert({region, bitmap}).first;
    }
}

template <int UnitLog2, int SourceLog2> void cRZSlabAllocator<UnitLog2, SourceLog2>::Free(uint8_t *block, uint32_t log2Size)
{
    auto it = mPartial.upper_bound(block);
    if (it != mPartial.begin()) {
        --it;
        const uint32_t offset = OffsetIn(it->first, block);
        if (offset < kRegionSize) {
            ClearBits(&it->second, offset, log2Size);
            if (it->second != 0) return;
            ReleaseRegion(&it->second, it->first);
            if (it == mCurrent) ++mCurrent;
            mPartial.erase(mPartial.find(it->first));
            return;
        }
    }
    auto full = mFull.upper_bound(block);
    if (full == mFull.begin()) return;
    --full;
    const uint32_t offset = OffsetIn(full->first, block);
    if (offset >= kRegionSize) return;
    ClearBits(&full->second, offset, log2Size);
    mPartial.insert({full->first, full->second});
    mFull.erase(mFull.find(full->first));
}

template <int UnitLog2, int SourceLog2>
void cRZSlabAllocator<UnitLog2, SourceLog2>::ClearBits(uint32_t *bitmap, uint32_t offset, uint32_t log2Size)
{
    uint32_t width = Shl(1, log2Size - UnitLog2);
    *bitmap &= ~Shl(UnitMask(width), offset >> UnitLog2);
}

template class cRZSlabAllocator<9, 14>;
template class cRZSlabAllocator<14, 16>;

uint8_t *cRZSlabAllocatorLarge::NewRegion(uint32_t * /*bitmap*/)
{
    return static_cast<uint8_t *>(GeneralAllocatorOs::virtualAlloc(nullptr, kRegionSize, MEM_COMMIT, PAGE_READWRITE));
}

void cRZSlabAllocatorLarge::ReleaseRegion(uint32_t * /*bitmap*/, uint8_t *region)
{
    GeneralAllocatorOs::virtualFree(region, 0, MEM_RELEASE);
}

cRZSlabAllocatorSmall::cRZSlabAllocatorSmall(cRZSlabAllocatorLarge *parent) : mParent(parent)
{
}

uint8_t *cRZSlabAllocatorSmall::NewRegion(uint32_t * /*bitmap*/)
{
    return mParent->Alloc(14);
}

void cRZSlabAllocatorSmall::ReleaseRegion(uint32_t * /*bitmap*/, uint8_t *region)
{
    mParent->Free(region, 14);
}

void __cdecl RZBlockPoolsCreate()
{
    // The original's operator new (library) throws, so its null checks are dead.
    auto *large = new cRZSlabAllocatorLarge();
    ts2_rva_10cb088 = large;
    ts2_rva_10cb08c = new cRZSlabAllocatorSmall(large);
}

void *__cdecl RZBlockPoolAlloc(uint32_t log2Size)
{
    // ORIGINAL-BUG: the pools are created before the lock is taken, so two threads making the first call at once can
    // both create them; one pair leaks and blocks handed out from it are later freed into the other (0x1be354, and
    // 0x1be3d6 below).
    if (!ts2_rva_10cb088) RZBlockPoolsCreate();
    cRZCriticalSection *lock = &ts2_rva_10cb090;
    lock->Lock();
    uint8_t *block = log2Size < 14 ? ts2_rva_10cb08c->Alloc(log2Size) : ts2_rva_10cb088->Alloc(log2Size);
    lock->Unlock();
    return block;
}

void __cdecl RZBlockPoolFree(void *block, uint32_t log2Size)
{
    if (!ts2_rva_10cb088) RZBlockPoolsCreate();
    cRZCriticalSection *lock = &ts2_rva_10cb090;
    lock->Lock();
    if (log2Size < 14) ts2_rva_10cb08c->Free(static_cast<uint8_t *>(block), log2Size);
    else ts2_rva_10cb088->Free(static_cast<uint8_t *>(block), log2Size);
    lock->Unlock();
}

// ---- the game's RVAs (src/hook/tables/RZBlockPool.cpp) ----

uint8_t *__fastcall cRZSlabAllocatorAdapters::LargeNewRegion(cRZSlabAllocatorLarge *self, void *, uint32_t *bitmap)
{
    [[msvc::forceinline_calls]] return self->cRZSlabAllocatorLarge::NewRegion(bitmap);
}

void __fastcall cRZSlabAllocatorAdapters::LargeReleaseRegion(cRZSlabAllocatorLarge *self, void *, uint32_t *bitmap, uint8_t *region)
{
    [[msvc::forceinline_calls]] return self->cRZSlabAllocatorLarge::ReleaseRegion(bitmap, region);
}

uint8_t *__fastcall cRZSlabAllocatorAdapters::SmallNewRegion(cRZSlabAllocatorSmall *self, void *, uint32_t *bitmap)
{
    [[msvc::forceinline_calls]] return self->cRZSlabAllocatorSmall::NewRegion(bitmap);
}

void __fastcall cRZSlabAllocatorAdapters::SmallReleaseRegion(cRZSlabAllocatorSmall *self, void *, uint32_t *bitmap, uint8_t *region)
{
    [[msvc::forceinline_calls]] return self->cRZSlabAllocatorSmall::ReleaseRegion(bitmap, region);
}

const void *cRZSlabAllocatorAdapters::LargeBaseVTable() { return &ts2_cRZSlabAllocatorLargeBase_vftable; }
const void *cRZSlabAllocatorAdapters::LargeVTable() { return &ts2_cRZSlabAllocatorLarge_vftable; }
const void *cRZSlabAllocatorAdapters::SmallBaseVTable() { return &ts2_cRZSlabAllocatorSmallBase_vftable; }
const void *cRZSlabAllocatorAdapters::SmallVTable() { return &ts2_cRZSlabAllocatorSmall_vftable; }
