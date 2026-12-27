#pragma once
#include "game/owned.h"
#include "rz/cRZCriticalSection.h"

#include <windows.h>

#include <cstdint>
#include <map>

// The game's power-of-two block pools (1.18.0.187; RTTI cRZSlabAllocatorLarge / cRZSlabAllocatorSmall, both derived
// from the template cRZSlabAllocator<unit log2, source log2>), used for blocks of 512 bytes to 512 KB:
//   - the large pool (global at RVA 0x10cb088) reserves 512 KB regions with VirtualAlloc and hands
//     out 16 KB-granular blocks;
//   - the small pool (global at RVA 0x10cb08c) splits 16 KB blocks taken from the large pool into
//     512-byte-granular blocks.
// A region's 32 units are tracked by a bitmap. Regions with free units are in `partial`, full ones in
// `full`: std::map<region address, bitmap> with a process-heap allocator (MSVC 14.40's tree, the same
// library code as the game's). A block of 2^n bytes takes 2^(n - granularity) consecutive units,
// aligned to its size; the search starts after the last block handed out and rotates through each
// region's bitmap.
//
// Real classes (lane 261203b): the compiler lays the four vtables (ours in every build; the game's 0xda3c68 / 0xda3c74
// / 0xda3c80 / 0xda3c8c are their pairs to the differential tests, tests/vt_pairs.cpp). The game's constructor RVAs
// are hooked to the constructors themselves (C names at the end), the region slots to cRZSlabAllocatorAdapters.

template <class T> struct ProcessHeapAllocator {
    using value_type = T;
    ProcessHeapAllocator() = default;
    template <class U> ProcessHeapAllocator(const ProcessHeapAllocator<U> &) {}
    T *allocate(size_t n) { return static_cast<T *>(HeapAlloc(GetProcessHeap(), 0, n * sizeof(T))); } // 0x1be421
    void deallocate(T *p, size_t) { HeapFree(GetProcessHeap(), 0, p); }                                  // 0x1be435
    template <class U> bool operator==(const ProcessHeapAllocator<U> &) const { return true; }
    template <class U> bool operator!=(const ProcessHeapAllocator<U> &) const { return false; }
};

// Region start -> the region's bitmap (bit i: unit i in use).
using RZRegionMap = std::map<uint8_t *, uint32_t, std::less<uint8_t *>, ProcessHeapAllocator<std::pair<uint8_t *const, uint32_t>>>;
static_assert(sizeof(RZRegionMap) == 8, "region map layout: head, size");

// A pool handing out blocks of 2^UnitLog2 bytes and multiples, carved from 32-unit regions its subclass supplies.
// SourceLog2 is the RTTI's second argument (16 for the large pool, 14 for the small one: the granularity of the
// region source, the OS's 64 KB allocation granularity and the large pool's 16 KB units; tentative), unused here.
template <int UnitLog2, int SourceLog2> class cRZSlabAllocator {
public:
    static constexpr uint32_t kRegionSize = 0x20u << UnitLog2;

    cRZSlabAllocator(); // 0x1bdd0e (<14, 16>), 0x1bdce5 (<9, 14>)

    // A block of 2^log2Size bytes (null when no region can be had): 0x1bdd69 (<9, 14>), 0x1bdeb8 (<14, 16>).
    uint8_t *Alloc(uint32_t log2Size);
    // Gives a block back (one this pool did not hand out is ignored): 0x1be050 (<9, 14>), 0x1be133 (<14, 16>).
    void Free(uint8_t *block, uint32_t log2Size);
    // Clears a block's units in a bitmap (`this` unused): 0x1be26e (<9, 14>), 0x1be295 (<14, 16>).
    void ClearBits(uint32_t *bitmap, uint32_t offset, uint32_t log2Size);

    // Slot 0: a fresh region (null when none); `bitmap` is the new region's initial bitmap, left 0 by both pools.
    virtual uint8_t *NewRegion(uint32_t *bitmap) = 0;
    // Slot 1: gives an empty region back.
    virtual void ReleaseRegion(uint32_t *bitmap, uint8_t *region) = 0;

    RZRegionMap mPartial;            // +0x04 regions with free units
    RZRegionMap mFull;               // +0x0c full regions
    uint32_t mNextUnit;              // +0x14 where the next search starts (unit index, any value; masked)
    RZRegionMap::iterator mCurrent;  // +0x18 the region of `partial` the next search starts at
};

// The large pool: 16 KB units in 512 KB regions from VirtualAlloc. Constructed inline by RZBlockPoolsCreate.
class cRZSlabAllocatorLarge : public cRZSlabAllocator<14, 16> {
public:
    uint8_t *NewRegion(uint32_t *bitmap) override;                 // 0x1be007
    void ReleaseRegion(uint32_t *bitmap, uint8_t *region) override; // 0x1be216
};

// The small pool: 512-byte units in 16 KB regions, each a block of the large pool.
class cRZSlabAllocatorSmall : public cRZSlabAllocator<9, 14> {
public:
    explicit cRZSlabAllocatorSmall(cRZSlabAllocatorLarge *parent); // 0x1bdd4e

    uint8_t *NewRegion(uint32_t *bitmap) override;                 // 0x1be01e
    void ReleaseRegion(uint32_t *bitmap, uint8_t *region) override; // 0x1be22a

    cRZSlabAllocatorLarge *mParent; // +0x1c
};

static_assert(sizeof(cRZSlabAllocatorLarge) == 0x1c, "large pool layout");
static_assert(sizeof(cRZSlabAllocatorSmall) == 0x20, "small pool layout");

// The region slots at the game's RVAs (__thiscall as __fastcall; each runs our member on a pool built with either
// table).
struct cRZSlabAllocatorAdapters {
    static uint8_t *__fastcall LargeNewRegion(cRZSlabAllocatorLarge *self, void *, uint32_t *bitmap);
    static void __fastcall LargeReleaseRegion(cRZSlabAllocatorLarge *self, void *, uint32_t *bitmap, uint8_t *region);
    static uint8_t *__fastcall SmallNewRegion(cRZSlabAllocatorSmall *self, void *, uint32_t *bitmap);
    static void __fastcall SmallReleaseRegion(cRZSlabAllocatorSmall *self, void *, uint32_t *bitmap, uint8_t *region);
    // Our four tables, for the vtable pairs (tests/vt_pairs.cpp).
    static const void *LargeBaseVTable();
    static const void *LargeVTable();
    static const void *SmallBaseVTable();
    static const void *SmallVTable();
};

// The game's tables (RVAs), for the tests.
inline constexpr uint32_t kRZSlabAllocatorLargeBaseVTable = 0xda3c68;
inline constexpr uint32_t kRZSlabAllocatorLargeVTable = 0xda3c74;
inline constexpr uint32_t kRZSlabAllocatorSmallBaseVTable = 0xda3c80;
inline constexpr uint32_t kRZSlabAllocatorSmallVTable = 0xda3c8c;

// The constructors as C names for their hook rows (`??0`, RZBlockPool.size.cpp, /alternatename): 0x1bdd0e, 0x1bdce5
// (__thiscall, return this) and 0x1bdd4e (__thiscall (parent), returns this).
extern "C" const uint8_t cRZSlabAllocatorLargeBase_Constructor;
extern "C" const uint8_t cRZSlabAllocatorSmallBase_Constructor;
extern "C" const uint8_t cRZSlabAllocatorSmall_Constructor;

// The pools (created on first use by RZBlockPoolsCreate; null until then) and the lock the global entry points take (a
// cRZCriticalSection built by an XC static initialiser in game, by standalone/owned_statics.cpp in an image-free one).
TS2_OWNED_STATIC(cRZSlabAllocatorLarge *, 10cb088);
TS2_OWNED_STATIC(cRZSlabAllocatorSmall *, 10cb08c);
TS2_OWNED_STATIC(cRZCriticalSection, 10cb090);

// The global entry points (__cdecl): 0x1be449 creates both pools; 0x1be354 allocates a block of
// 2^log2Size bytes (small pool below 16 KB), 0x1be3d6 frees one; both under the critical section at
// RVA 0x10cb090.
void __cdecl RZBlockPoolsCreate();
void *__cdecl RZBlockPoolAlloc(uint32_t log2Size);
void __cdecl RZBlockPoolFree(void *block, uint32_t log2Size);
