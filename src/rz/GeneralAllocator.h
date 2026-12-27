#pragma once
#include "game/owned.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>

// The game's general-purpose memory allocator (1.18.0.187): Doug Lea's malloc 2.7 internals (boundary
// tags, 10 fast bins, an unsorted bin, 126 small/large bins with a binmap, a top chunk) extended by EA
// with "core blocks" (VirtualAlloc'd regions, reserved large and committed on demand, on a list),
// separately VirtualAlloc'd large blocks, an out-of-memory callback, trimming, and a recursive lock.
// The game has a global instance at RVA 0x10cb098 (malloc/free wrappers at 0x1be3b0/0x1be3a1) and the
// package code creates others. Functions are reimplemented from the binary; dlmalloc 2.7 (public
// domain) is only the map of the algorithm.
//
// Chunks: prev_size at +0, size at +4 (bit 0 PREV_INUSE, bit 1 IS_LARGE_BLOCK, bit 2 IN_FAST_BIN),
// fd at +8, bk at +0xc. Fast bins link through bk. Each core block ends with two fencepost chunks.

struct GeneralAllocatorLock {
    CRITICAL_SECTION criticalSection;
    int32_t count;                 // recursion depth, maintained by Lock/Unlock
};
static_assert(sizeof(CRITICAL_SECTION) == 0x18 && sizeof(GeneralAllocatorLock) == 0x1c, "the lock the allocator embeds");

class GeneralAllocator;
struct GeneralAllocatorCore;

// Callbacks an allocator calls (all __cdecl): the free function of a caller-provided core (at shutdown, for cores marked
// can-free), the out-of-memory handler (true: try again), and the assert and trace sinks.
using GeneralAllocatorCoreFree = bool(__cdecl *)(GeneralAllocator *allocator, GeneralAllocatorCore *core, uint32_t size, void *context);
using GeneralAllocatorOutOfMemory = bool(__cdecl *)(GeneralAllocator *allocator, uint32_t bytes, uint32_t paddedBytes, void *context);
using GeneralAllocatorAssert = void(__cdecl *)(const char *text, void *context);
using GeneralAllocatorTrace = void(__cdecl *)(const char *text);

struct GeneralAllocatorCore {
    uint8_t *firstChunk;           // +0x00 the first 8-aligned address past this header
    uint32_t committed;            // +0x04 bytes committed from the start of the core
    uint32_t reserved;             // +0x08 bytes reserved
    uint8_t allocatedWhole;        // +0x0c 1 if obtained committed in one piece (no incremental commit)
    uint8_t canFree;               // +0x0d released at shutdown
    uint8_t canTrim;               // +0x0e may be decommitted by TrimCore
    GeneralAllocatorCoreFree freeFunction; // +0x10 called with the core's reserved size and freeContext
    void *freeContext;             // +0x14
    GeneralAllocatorCore *next;    // +0x18
    GeneralAllocatorCore *prev;    // +0x1c
};
static_assert(sizeof(GeneralAllocatorCore) == 0x20 && offsetof(GeneralAllocatorCore, freeFunction) == 0x10, "core block header");

class GeneralAllocator {
public:
    // Constructor (0x1c655d): defaults, then Init with the same arguments. The default constructor leaves the object
    // untouched (zero storage, as the global's before its XC initialiser runs).
    GeneralAllocator() = default;
    GeneralAllocator(void *core, uint32_t size, uint32_t canFree, uint32_t canTrim, GeneralAllocatorCoreFree freeFunction, void *freeContext);
    // The hooked entry at 0x1c655d (thiscall, returns this; a constructor's address can't be taken) and the callers that
    // build an allocator in storage they own: placement-constructs with the constructor above, nothing else.
    GeneralAllocator *Construct(void *core, uint32_t size, uint32_t canFree, uint32_t canTrim, GeneralAllocatorCoreFree freeFunction, void *freeContext);

    // Public operations (each takes and releases the lock).
    void *Malloc(uint32_t bytes, uint32_t flags);              // 0x1c70cc
    void Free(void *mem);                                      // 0x1c6c5a
    void *Realloc(void *mem, uint32_t bytes, uint32_t flags);  // 0x1c7693
    bool Init(void *core, uint32_t size, uint32_t canFree, uint32_t canTrim, GeneralAllocatorCoreFree freeFunction, void *freeContext); // 0x1c6ece
    bool Shutdown();                                           // 0x1c7b90
    void SetOption(uint32_t option, int32_t value);            // 0x1c79b8
    uint32_t TrimCore(uint32_t pad);                           // 0x1c7cb7

    // Internals.
    void *MallocInternal(uint32_t bytes, uint32_t flags);      // 0x1c7104
    void FreeInternal(void *mem);                              // 0x1c6cc1
    void *ReallocInternal(void *mem, uint32_t bytes, uint32_t flags); // 0x1c76cf
    bool AddCore(void *core, uint32_t size, uint32_t canFree, uint32_t canTrim, GeneralAllocatorCoreFree freeFunction, void *freeContext); // 0x1c66ce
    uint8_t *CreateCore(uint32_t size);                        // 0x1c67ee: a new VirtualAlloc'd core; returns its first chunk
    uint8_t *ExtendCore(uint32_t nb);                          // 0x1c6aa0: commit more of a core (or a new one)
    void MallocConsolidate();                                  // 0x1c6981
    GeneralAllocatorCore *FindCore(const void *p);             // 0x1c6c2b
    bool FreeCore(GeneralAllocatorCore *core);                 // 0x1c6c8a
    bool IsAtCoreEnd(uint8_t *chunk);                          // 0x1c6e05
    uint32_t HaveFastChunks() const;                           // 0x1c6e39
    void SetFreeChunk(uint8_t *chunk, uint32_t size);          // 0x1c6954 (`this` unused)
    void LinkCore(GeneralAllocatorCore *core, GeneralAllocatorCore *head); // 0x1c7043 (`this` unused)
    void UnlinkCore(GeneralAllocatorCore *core);               // 0x1c7e38 (`this` unused)
    void *OsAlloc(uint32_t size, uint32_t *allocated);         // 0x1c7060
    void OsFree(void *p, uint32_t size);                       // 0x1c7097 (`this` unused)
    void SetMaxFast(uint32_t bytes);                           // 0x1c794d
    void SetTop(uint8_t *chunk, uint32_t keepOldTop);          // 0x1c7977

    // Free functions (cdecl).
    static uint32_t LargeBinIndex(uint32_t size);              // 0x1c6e44
    static void SetFenceposts(uint8_t *chunk, uint32_t prevInUse); // 0x1c6916
    static void SetFencepostsAt(uint8_t *chunk, uint32_t size); // 0x1c792f
    static uint8_t *InitCoreChunk(uint8_t *chunk, uint32_t size, uint32_t flags); // 0x1c70ab
    static void *ChunkToMem(uint8_t *chunk);                   // 0x1c6e31
    static uint8_t *LargeBlockChunk(uint8_t *footer);          // 0x1c6eb2
    static uint32_t PageSize();                                // 0x1c6eb9
    static GeneralAllocatorLock *CreateLock(GeneralAllocatorLock *lock); // 0x1c763d
    static void DestroyLock(GeneralAllocatorLock *lock);      // 0x1c7654
    static int32_t LockCount(GeneralAllocatorLock *lock);     // 0x1c765f
    static int32_t Lock(GeneralAllocatorLock *lock);          // 0x1c7667
    static int32_t Unlock(GeneralAllocatorLock *lock);        // 0x1c767c
    static void DebugString(const char *text);                // 0x1c7cac
    // 0x1c6970 (__cdecl, two arguments): the default assert callback: DebugString(first argument), then a breakpoint (int3).
    static void DefaultAssert(const char *text, void *context);
    // Layout (offsets from the object).
    uint8_t mInitialized;          // +0x000
    uint32_t mMaxFast;             // +0x004 bit 0: fast chunks present
    uint8_t *mFastBins[10];        // +0x008 (index = size >> 3, so the array is addressed from `this`)
    uint8_t mBins[0x400];          // +0x030 bin_at(i) = this + 0x28 + 8 * i: fd at +8, bk at +0xc
    uint32_t mBinmap[4];           // +0x430
    uint8_t *mTop;                 // +0x440
    uint8_t *mLastRemainder;       // +0x444
    GeneralAllocatorCore mCores;   // +0x448 list head (next = +0x460, prev = +0x464)
    uint32_t mCheckingEnabled;     // +0x468 set by option 1 unless mCheckingLocked; cleared by Init/Shutdown; no other reader
    uint8_t mCheckingLocked;       // +0x46c blocks option 1 from enabling checking; only ever cleared
    uint8_t mCanGrow;              // +0x46d new cores and large blocks may be allocated
    uint32_t mTraceFlags;          // +0x470 trace state (the constructor zeroes it; nothing reads it)
    uint8_t mTraceFill[2];         // +0x474 the constructor stores 9 and 0xa
    uint32_t mReallocFreeState;    // +0x478 cleared around Realloc's internal free
    uint32_t mTraceCounters[2];    // +0x47c trace counters (the constructor zeroes them)
    uint8_t mTraceCountersTail;    // +0x484
    int32_t mLargeBlockCount;      // +0x488
    uint32_t mLargeBlockBytes;     // +0x48c
    int32_t mMaxLargeBlocks;       // +0x490
    uint32_t mLargeBlockThreshold; // +0x494
    uint8_t mTopDown;              // +0x498 MEM_TOP_DOWN for large blocks
    alignas(4) uint8_t mLargeBlocks[0x10]; // +0x49c list head chunk (fd +0x4a4, bk +0x4a8)
    uint32_t mLargeBlockSpare[2];  // +0x4ac the constructor zeroes both words; nothing reads them
    GeneralAllocatorOutOfMemory mOutOfMemory; // +0x4b4 called with (bytes, bytes + 0x40, mOutOfMemoryContext)
    void *mOutOfMemoryContext;     // +0x4b8
    uint32_t mOutOfMemoryRetries;  // +0x4bc
    GeneralAllocatorAssert mAssertCallback; // +0x4c0 default: DefaultAssert (stored as the address of the game's function)
    void *mAssertContext;          // +0x4c4 the allocator
    GeneralAllocatorTrace mTraceCallback; // +0x4c8 default: DebugString
    void *mTraceContext;           // +0x4cc the allocator
    uint32_t mTrimThreshold;       // +0x4d0
    uint32_t mTopPad;              // +0x4d4
    uint8_t *mInitialTop;          // +0x4d8
    uint32_t mPageSize;            // +0x4dc
    uint32_t mCoreMinimum;         // +0x4e0
    uint32_t mCoreIncrement;       // +0x4e4
    uint8_t mOptionFlag;           // +0x4e8 set by option 11; nothing reads it
    GeneralAllocatorLock *mLock;   // +0x4ec
    GeneralAllocatorLock mLockStorage; // +0x4f0
    uint32_t mReserved;            // +0x50c the constructor zeroes it
    uint32_t mMagic;               // +0x510 0xabcddedd (constructor)
    uint8_t mFillByte;             // +0x514 0xfe (constructor)
};
static_assert(offsetof(GeneralAllocator, mFastBins) == 0x008 && offsetof(GeneralAllocator, mBins) == 0x030, "allocator layout");
static_assert(offsetof(GeneralAllocator, mBinmap) == 0x430, "allocator layout");
static_assert(offsetof(GeneralAllocator, mCores) == 0x448, "allocator layout");
static_assert(offsetof(GeneralAllocator, mCheckingEnabled) == 0x468 && offsetof(GeneralAllocator, mCanGrow) == 0x46d, "allocator layout");
static_assert(offsetof(GeneralAllocator, mReallocFreeState) == 0x478 && offsetof(GeneralAllocator, mTraceCountersTail) == 0x484, "allocator layout");
static_assert(offsetof(GeneralAllocator, mLargeBlockCount) == 0x488, "allocator layout");
static_assert(offsetof(GeneralAllocator, mLargeBlocks) == 0x49c && offsetof(GeneralAllocator, mLargeBlockSpare) == 0x4ac, "allocator layout");
static_assert(offsetof(GeneralAllocator, mOutOfMemory) == 0x4b4, "allocator layout");
static_assert(offsetof(GeneralAllocator, mAssertCallback) == 0x4c0 && offsetof(GeneralAllocator, mTraceContext) == 0x4cc, "allocator layout");
static_assert(offsetof(GeneralAllocator, mTrimThreshold) == 0x4d0, "allocator layout");
static_assert(offsetof(GeneralAllocator, mOptionFlag) == 0x4e8, "allocator layout");
static_assert(offsetof(GeneralAllocator, mLock) == 0x4ec, "allocator layout");
static_assert(offsetof(GeneralAllocator, mLockStorage) == 0x4f0, "allocator layout");
static_assert(offsetof(GeneralAllocator, mMagic) == 0x510 && sizeof(GeneralAllocator) == 0x518, "allocator layout");

// The global instance, owned (docs/standalone-shape.md, "Owned statics"): the image's in the hooked game (built by the
// XC static initialiser of src/app/StaticInitHT.cpp, slot 3), standalone/owned_statics.cpp's in an image-free program
// (built there the same way: Construct(nullptr, 0, 1, 0, nullptr, nullptr), Shutdown at exit).
TS2_OWNED_STATIC(GeneralAllocator, 10cb098);

// 0x10cb5b0: the start-up slot (XC slot 4) that points at the general allocator, nothing else reads it. Image-free: the address.
TS2_OWNED_STATIC(void *, 10cb5b0);

// The OS memory functions the allocator uses, replaceable by tests (defaults: the Windows ones).
namespace GeneralAllocatorOs {
using VirtualAllocFn = decltype(&::VirtualAlloc);
using VirtualFreeFn = decltype(&::VirtualFree);
using VirtualQueryFn = decltype(&::VirtualQuery);
extern VirtualAllocFn virtualAlloc;
extern VirtualFreeFn virtualFree;
extern VirtualQueryFn virtualQuery;
} // namespace GeneralAllocatorOs

// The two default callbacks the constructor stores (mAssertCallback and mTraceCallback), owned as functions: the game's
// in the hooked game (hooked to ours; the stored words must be the image's addresses, which the allocator difftest
// compares), our own in an image-free program (standalone/owned_statics.cpp aliases them to GeneralAllocator::DefaultAssert
// and DebugString). Only their addresses are used.
TS2_OWNED_STATIC(void __cdecl, 1c6970)(const char *text, void *context); // GeneralAllocator::DefaultAssert
TS2_OWNED_STATIC(void __cdecl, 1c7cac)(const char *text);                // GeneralAllocator::DebugString
inline GeneralAllocatorAssert DefaultAssertCallback() { return &ts2_rva_1c6970; }
inline GeneralAllocatorTrace DefaultTraceCallback() { return &ts2_rva_1c7cac; }
