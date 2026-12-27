#pragma once
// The memory report and its hook (lanes HQ, 261215b, 261215r): two statics of the framework's memory-tracking module,
// each built by an XC entry, plus the heap-report, stack-walker, symbol-formatter, and report-writer helpers.
//
// Both cRZMemoryHook and cRZMemoryReport are real polymorphic C++ classes with compiler-emitted vtables matching
// db/classes.jsonl slot-for-slot.
#include "game/owned.h" // TS2_OWNED_STATIC
#include "rz/RZBlockPool.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <list>
#include <unordered_map>
#include <vector>

class cRZOFStream;
struct _CONTEXT;
struct _MEMORYSTATUS;

// cRZMemoryHook (RTTI; one slot): the static at 0x10fda50 (XC slot 755, entry 0x140856: the constructor with the text
// at 0xe98100, then atexit(0xd9898d: `mov ecx, object; jmp 0xc69881`, the destructor)).
class cRZMemoryHook {
public:
    static constexpr uint32_t kVTable = 0xe9e7ac; // the game's
    static constexpr uint32_t kStatic = 0x10fda50;

    explicit cRZMemoryHook(const char *name); // 0xc696ce (thiscall, ret 4): the vtable only; the argument is unused
    ~cRZMemoryHook();                         // 0xc69881: the vtable stored again
    // Slot 0 is an empty body (`ret 0`, 0x140fe0, folded across the image); nothing calls it.
    virtual void UnidentifiedSlot0();
};
static_assert(sizeof(cRZMemoryHook) == 4, "cRZMemoryHook size");

// Interface stored at MemoryReportHeap::mObjectDumper (+0xdc), invoked when reportFlags & 0x10000 ("Objects").
struct MemoryReportObjectDumper {
    virtual void DumpObjects() = 0;
};

// Module name + image size summary collected by CollectModuleSizes (0x1bbf88, 0x24 bytes).
struct ModuleSummary {
    cRZString mName; // +0x00
    uint32_t mSize;  // +0x20
};
static_assert(sizeof(ModuleSummary) == 0x24, "ModuleSummary size");
static_assert(offsetof(ModuleSummary, mSize) == 0x20, "ModuleSummary layout");

// 0x1bbf88 (__stdcall): loads DbgHelp, sets SymSetOptions, enumerates modules via LoadSymbolModules, and populates out.
void __stdcall CollectModuleSizes(bool deferLoad, std::vector<ModuleSummary> *out);

// Stack-walker / symbol-resolver state (0x4 bytes; bit 0 = emit full source paths in FormatAddress, initialized to 1
// by 0x1baa70). The memory report allocates one into 0x1103060.
struct CountFromOne {
    CountFromOne(); // 0x1baa70

    // 0x1bc1fc: captures the current thread's callstack into outFrames (up to maxFrames), returning frame count.
    uint32_t CaptureCurrentStack(uint32_t *outFrames, uint32_t maxFrames);
    // 0x1bc789: walks frames from context using DbgHelp StackWalk, skipping frame 0, updating *inOutCount.
    void WalkStackFrames(_CONTEXT *context, uint32_t *outFrames, uint32_t *inOutCount, void *process, void *thread);
    // 0x1bacbd: resolves *address to "<file>(<line>): <symbol>[\n<source>]" (cached per address).
    void FormatAddress(cRZString *out, const uint32_t *address, uint32_t includeSource);

    uint32_t value;
};
static_assert(sizeof(CountFromOne) == 4, "CountFromOne size");

// Per-heap byte/count statistics (0x20 bytes; current at +0x08 and snapshot/delta at +0x28 of MemoryReportHeap).
struct HeapStats {
    int32_t mCurrentBytes;     // +0x00
    int32_t mPeakBytes;        // +0x04
    int32_t mFreeCount;        // +0x08
    int32_t mAllocCount;       // +0x0c
    int64_t mTotalAllocBytes;  // +0x10
    int32_t mOverheadBytes;    // +0x18
    // +0x1c, unused: UpdateSnapshot (0xc6c138) copies it with the rest and nothing else touches it.
    int32_t mUnused1C; // +0x1c

    // 0xc6ac0f: updates peak, current bytes, total alloc bytes, and alloc count.
    void RecordAlloc(int32_t peakCandidate, uint32_t size);
    // 0xc6bef7: computes delta (current - *this) for cumulative counters and copies mPeakBytes.
    void ComputeDelta(const HeapStats *current);
};
static_assert(sizeof(HeapStats) == 0x20, "HeapStats size");
static_assert(offsetof(HeapStats, mTotalAllocBytes) == 0x10 && offsetof(HeapStats, mOverheadBytes) == 0x18,
              "HeapStats layout");

// Per-callstack statistics (0x28 bytes; current at +0x190 and snapshot/delta at +0x1b8 of CallstackRecord).
struct CallstackStats {
    CallstackStats(); // 0xc695d5

    int32_t mFreeCount;       // +0x00
    int32_t mAllocCount;      // +0x04
    int64_t mTotalAllocBytes; // +0x08
    int32_t mId;              // +0x10 (first alloc id / pointer; printed as "id: %d" by 0xc6c108)
    int32_t mPeakBytes;       // +0x14 (max alloc id / pointer seen in 0xc6aa50)
    int32_t mCurrentBytes;    // +0x18 (live bytes; printed as "curBytes: %d" by 0xc6c108)
    int32_t mMinBytes;        // +0x1c (min single-alloc size; initialized to 0x7fffffff by 0xc695d5)
    int32_t mMaxBytes;        // +0x20 (max single-alloc size)
    // +0x24, unused: UpdateSnapshot (0xc6c138) copies it with the rest and nothing else touches it.
    int32_t mUnused24; // +0x24

    // 0xc6aa50: updates peak, min/max size, current bytes, total alloc bytes, and alloc count.
    void RecordAlloc(int32_t allocId, uint32_t size);
    // 0xc6beaa: computes delta (current - *this) for cumulative counters and copies id/peak/min/max fields.
    void ComputeDelta(const CallstackStats *current);
    // 0xc6be6d: merges another CallstackStats into *this (sums counts/bytes, merges min/max).
    void Accumulate(const CallstackStats *other);
    // 0xc6c108: formats "id: %d, curBytes: %d, min/maxBytes: %d %d, curAlloc: %d, totAlloc: %d, totBytes: %ld"
    // (totBytes prints the low 32 bits of mTotalAllocBytes, matching original %ld).
    void FormatSummary(cIGZString *out) const;
};
static_assert(sizeof(CallstackStats) == 0x28, "CallstackStats size");
static_assert(offsetof(CallstackStats, mTotalAllocBytes) == 0x08 && offsetof(CallstackStats, mId) == 0x10 &&
                  offsetof(CallstackStats, mCurrentBytes) == 0x18 && offsetof(CallstackStats, mMinBytes) == 0x1c &&
                  offsetof(CallstackStats, mMaxBytes) == 0x20,
              "CallstackStats layout");

// Captured stack frame buffer (0xc4 bytes: 1-byte count + up to 48 return addresses).
struct CapturedStack {
    static constexpr uint32_t kMaxRawFrames = 64;
    static constexpr uint32_t kMaxStoredFrames = 48;

    uint8_t mFrameCount;                // +0x00
    uint32_t mFrames[kMaxStoredFrames]; // +0x04..+0xc3

    // 0xc6bf3b: captures up to maxFrames via CaptureCurrentStack, drops skipFrames, stores remaining frames.
    void Capture(CountFromOne *walker, uint32_t skipFrames, uint32_t maxFrames);
    // 0xc69a41: appends *frame if mFrameCount + 1 < 48.
    void PushFrame(const uint32_t *frame);
};
static_assert(sizeof(CapturedStack) == 0xc4, "CapturedStack size");
static_assert(offsetof(CapturedStack, mFrames) == 0x04, "CapturedStack layout");

struct MemoryReportHeap;

// One entry in MemoryReportHeap::mCallstacks (0x1e8 bytes; std::list node is 0x1f0 bytes).
struct CallstackRecord {
    CallstackRecord(); // 0xc69587

    CapturedStack mStack; // +0x000..+0x0c3
    // +0xc4..+0x18f, unused: no function of the memory report reads or writes these 0xcc bytes.
    uint8_t mUnusedC4[0xcc];
    CallstackStats mCurrent;  // +0x190 (node +0x198)
    CallstackStats mDelta;    // +0x1b8 (node +0x1c0)
    MemoryReportHeap *mHeap;  // +0x1e0
    // +0x1e4, unused: the tail word, read and written by nothing.
    uint32_t mUnused1E4;
};
static_assert(sizeof(CallstackRecord) == 0x1e8, "CallstackRecord size");
static_assert(offsetof(CallstackRecord, mCurrent) == 0x190 && offsetof(CallstackRecord, mDelta) == 0x1b8 &&
                  offsetof(CallstackRecord, mHeap) == 0x1e0,
              "CallstackRecord layout");

// Custom hash for allocation pointers in MemoryReportHeap::mAllocMap (0xc683dd).
struct AllocPtrHash {
    size_t operator()(uint32_t key) const noexcept
    {
        return ((((key ^ 0xffffff80u) & 0xffu) << 13 ^ (key & 0xff00u)) << 2) ^
               (((key & 0xff0000u) ^ (key >> 13)) >> 11);
    }
};

// Hash & equality for CapturedStack pointers in MemoryReportHeap::mCallstackMap / mFilteredMap (0xc68410 / 0xc68436).
struct CapturedStackHash {
    size_t operator()(const CapturedStack *stack) const noexcept
    {
        uint32_t hash = 0;
        for (uint8_t i = 0; i < stack->mFrameCount; ++i) {
            hash += stack->mFrames[i] >> 2;
        }
        return hash;
    }
};

struct CapturedStackEqual {
    bool operator()(const CapturedStack *a, const CapturedStack *b) const noexcept
    {
        return a->mFrameCount == b->mFrameCount &&
               std::memcmp(a->mFrames, b->mFrames, static_cast<size_t>(a->mFrameCount) * sizeof(uint32_t)) == 0;
    }
};

using CallstackList = std::vector<CallstackRecord *, ProcessHeapAllocator<CallstackRecord *>>;

// 16-entry ring cache of recently seen callstacks (0x14 bytes, at +0x94 of MemoryReportHeap).
struct CallstackCache {
    struct Entry {
        uint32_t mHash;
        const CapturedStack *mStack;
        CallstackRecord *mRecord;
    };
    static_assert(sizeof(Entry) == 0x0c, "CallstackCache::Entry size");

    explicit CallstackCache(uint32_t capacity); // 0xc695a4

    // 0xc69cac: searches backward from mCursor for a matching CapturedStack, returning its CallstackRecord or nullptr.
    CallstackRecord *Find(const CapturedStack *stack) const;
    // 0xc69974: inserts (stack, record) at mCursor if different from the previous entry.
    void Insert(const CapturedStack *stack, CallstackRecord *record);

    std::vector<Entry, ProcessHeapAllocator<Entry>> mEntries; // +0x00..+0x0b
    Entry *mCursor;                                           // +0x0c
    uint32_t mCount;                                          // +0x10
};
static_assert(sizeof(CallstackCache) == 0x14, "CallstackCache size");
static_assert(offsetof(CallstackCache, mCursor) == 0x0c && offsetof(CallstackCache, mCount) == 0x10,
              "CallstackCache layout");

struct SymbolFormatter;

// 0xc69b87 (__stdcall): copies frames from `in` to `out`, omitting frames whose formatted symbol matches any wildcard in `filters`.
void __stdcall FilterCallstackFrames(const CapturedStack *in, SymbolFormatter *formatter,
                                     const std::vector<cRZString> *filters, CapturedStack *out, bool includeSource);

// One tracked heap registered in the global vector at 0x1103054 (0xe0 bytes).
struct MemoryReportHeap {
    using AllocMap = std::unordered_map<uint32_t, CallstackRecord *, AllocPtrHash, std::equal_to<uint32_t>,
                                        ProcessHeapAllocator<std::pair<const uint32_t, CallstackRecord *>>>;
    using CallstackMap =
        std::unordered_map<const CapturedStack *, CallstackRecord *, CapturedStackHash, CapturedStackEqual,
                           ProcessHeapAllocator<std::pair<const CapturedStack *const, CallstackRecord *>>>;

    // 0xc695f8: initializes heap metadata, maps (rehashes mCallstackMap to initialBuckets), 16-entry cache, and lock.
    MemoryReportHeap(uint32_t index, const char *name, bool trackCallstacks, bool trackDetails,
                     uint32_t initialBuckets, MemoryReportObjectDumper *objectDumper);
    // 0xc6981b: destroys lock and all process-heap containers.
    ~MemoryReportHeap();

    // 0xc6aa8c: records an allocation and (if mTrackCallstacks) captures/aggregates its callstack under mLock.
    void RecordAlloc(void *ptr, uint32_t size, CountFromOne *walker);
    // 0xc6ac2e: records a deallocation and (if mTrackCallstacks) updates the callstack record and erases ptr from mAllocMap.
    void RecordFree(void *ptr, uint32_t size);
    // 0xc6a4e5: fills `out` with pointers to every CallstackRecord in mCallstacks under mLock.
    void CollectCallstacks(CallstackList *out);
    // 0xc6bfa5: sorts `list` under mLock according to report flag mode (1, 2, 4, 8, 0x10, 0x20).
    void SortCallstacks(CallstackList *list, uint32_t mode);
    // 0xc6a852: filters callstacks using FilterCallstackFrames, merges duplicates into mFilteredStorage/mFilteredMap, fills out.
    void FilterCallstacks(CallstackList *out, SymbolFormatter *formatter, const std::vector<cRZString> *filters,
                          bool includeSource);
    // 0xc6c138: under mLock, either computes deltas (computeDelta != 0) or snapshots current -> delta (computeDelta == 0).
    void UpdateSnapshot(bool computeDelta);

    uint32_t mIndex;                                                      // +0x00
    const char *mName;                                                    // +0x04
    HeapStats mCurrent;                                                   // +0x08..+0x27
    HeapStats mDelta;                                                     // +0x28..+0x47
    bool mTrackCallstacks;                                                // +0x48
    bool mTrackDetails;                                                   // +0x49
    AllocMap mAllocMap;                                                   // +0x4c..+0x6b
    std::list<CallstackRecord, ProcessHeapAllocator<CallstackRecord>> mCallstacks; // +0x6c..+0x73
    CallstackMap mCallstackMap;                                           // +0x74..+0x93
    CallstackCache mCache;                                                // +0x94..+0xa7
    std::vector<CallstackRecord, ProcessHeapAllocator<CallstackRecord>> mFilteredStorage; // +0xa8..+0xb3
    CallstackMap mFilteredMap;                                            // +0xb4..+0xd3
    cRZCriticalSection mLock;                                             // +0xd4..+0xdb
    MemoryReportObjectDumper *mObjectDumper;                              // +0xdc..+0xdf
};
static_assert(sizeof(MemoryReportHeap) == 0xe0, "MemoryReportHeap size");
static_assert(offsetof(MemoryReportHeap, mCurrent) == 0x08 && offsetof(MemoryReportHeap, mDelta) == 0x28 &&
                  offsetof(MemoryReportHeap, mTrackCallstacks) == 0x48 &&
                  offsetof(MemoryReportHeap, mAllocMap) == 0x4c &&
                  offsetof(MemoryReportHeap, mCallstacks) == 0x6c &&
                  offsetof(MemoryReportHeap, mCallstackMap) == 0x74 && offsetof(MemoryReportHeap, mCache) == 0x94 &&
                  offsetof(MemoryReportHeap, mFilteredStorage) == 0xa8 &&
                  offsetof(MemoryReportHeap, mFilteredMap) == 0xb4 && offsetof(MemoryReportHeap, mLock) == 0xd4 &&
                  offsetof(MemoryReportHeap, mObjectDumper) == 0xdc,
              "MemoryReportHeap layout");

// Symbol-resolution formatter holding 8 scratch cRZStrings and a CountFromOne pointer (0x104 bytes).
struct SymbolFormatter {
    explicit SymbolFormatter(CountFromOne *walker); // 0xc697bf
    ~SymbolFormatter();                             // 0xc698db
    SymbolFormatter(const SymbolFormatter &) = delete;
    SymbolFormatter &operator=(const SymbolFormatter &) = delete;

    // 0xc69a5b: resolves *frame into mScratch[0] and splits file/line (mScratch[1]), symbol (mScratch[2]), source (mScratch[3]).
    void FormatSingleFrame(const uint32_t *frame, uint32_t includeSource);
    // 0xc6a343: formats `count` frames into multi-line blocks in mScratch[5..7] (files, symbols, source).
    void FormatStackBlocks(const uint32_t *frames, uint32_t count, uint32_t includeSource, bool numbered);
    // 0xc69e73: resolves each frame via FormatAddress and appends "<line>\n" to out.
    void FormatFrames(const uint32_t *frames, uint32_t count, uint32_t flags, cIGZString *out);

    cRZString mScratch[8]; // +0x00..+0xff (0=full, 1=file, 2=sym, 3=src, 4=prefix, 5=filesBlk, 6=symsBlk, 7=srcBlk)
    CountFromOne *mWalker; // +0x100
};
static_assert(sizeof(SymbolFormatter) == 0x104, "SymbolFormatter size");
static_assert(offsetof(SymbolFormatter, mWalker) == 0x100, "SymbolFormatter layout");

// External heap entry passed into WriteReport / WriteHeapSummary (0x10 bytes).
struct ExternalHeapEntry {
    const char *mName;
    int32_t mBytes;
    int32_t mCount;
    int32_t mPrevBytes;
};
static_assert(sizeof(ExternalHeapEntry) == 0x10, "ExternalHeapEntry size");

// 0xc69b5c (__stdcall): returns total == 0 ? 0 : (part * 100) / total.
int32_t __stdcall ComputePercent(int64_t part, int64_t total);

// Persistent report-writer state at 0x1103068 (0x134 bytes), lazily constructed by WriteReport (0xc69efd).
struct MemoryReportWriter {
    static constexpr uint32_t kStaticRva = 0x1103068;
    static constexpr uint32_t kInitGuardRva = 0x110319c;

    // GlobalMemoryStatus seam (defaults to ::GlobalMemoryStatus; tests redirect to a deterministic fake).
    static void(__stdcall *sGlobalMemoryStatus)(_MEMORYSTATUS *status);

    MemoryReportWriter(); // 0xc6972c
    MemoryReportWriter(const MemoryReportWriter &) = delete;
    MemoryReportWriter &operator=(const MemoryReportWriter &) = delete;

    // 0xc69dc0 / 0xc69df1 / 0xc69e25: format byte counts as megabytes into buf.
    void FormatSignedMegabytes32(char *buf, size_t size, int32_t bytes);
    void FormatSignedMegabytes64(char *buf, size_t size, int64_t bytes);
    void FormatUnsignedMegabytes32(char *buf, size_t size, int32_t bytes);
    // 0xc6a541: estimates memory used by the memory tracker's own containers across all heaps.
    int32_t TotalTrackerOverheadBytes();
    // 0xc6a7d2: lazily populates mModules / mModuleSizeSum / mSymbolMemOverhead when mReportFlags != 0.
    uint32_t EnsureModuleSizes();
    // 0xc6ae7d: writes the heap summary & allocation-deltas tables to stream.
    void WriteHeapSummary(cRZOFStream *stream, ExternalHeapEntry *extras, int32_t extraCount);
    // 0xc6b4a7: writes the MACHINE MEMORY section to stream.
    void WriteMachineMemory(cRZOFStream *stream);
    // 0xc6b802: formats and writes callstack files/symbols/source blocks for `record`.
    void WriteCallstackSymbols(cRZOFStream *stream, const CallstackRecord *record, bool includeSource);
    // 0xc6bcd9: writes the percentage/bytes/allocs header and summary line for `record`.
    void WriteCallstackStats(cRZOFStream *stream, const CallstackRecord *record, uint32_t mode);
    // 0xc6b893: writes filtered/thresholded callstack entries from `list` to stream.
    void WriteCallstackList(cRZOFStream *stream, const CallstackList *list, uint32_t mode, bool detailed);
    // 0xc6b242: writes a per-heap (or app-wide) callstack report file and (for mode 1) summary top entries.
    void WriteHeapCallstackReport(cRZOFStream *summaryStream, const cRZFileName *baseFile, MemoryReportHeap *heap,
                                  CallstackList *list, uint32_t mode, bool isApp,
                                  const std::vector<cRZString> *filters);
    // 0xc6ad49: aggregates top callstacks across all heaps and writes an app-wide callstack report.
    void WriteAppCallstackReport(cRZOFStream *summaryStream, const cRZFileName *baseFile, CallstackList scratchByVal,
                                 uint32_t mode, const std::vector<cRZString> *filters);
    // 0xc6ba27: drives per-heap and app-wide callstack reports for all enabled bits in reportFlags.
    void WriteDetailedReports(cRZOFStream *stream, const cRZFileName *baseFile, uint32_t reportFlags,
                              const std::vector<cRZString> *filterNames);
    // 0xc6a1cf: increments mReportIndex, opens "<baseDir>/MemoryReport<N>.txt", writes all sections.
    void Write(const cRZFileName *baseFile, ExternalHeapEntry *extras, int32_t extraCount, uint32_t reportFlags,
               const std::vector<cRZString> *filterNames);

    uint32_t mMinBytes;                  // +0x00
    uint32_t mMinAllocs;                 // +0x04
    uint32_t mMaxEntries;                // +0x08
    uint8_t mIncludeDetails;             // +0x0c
    uint32_t mReportFlags;               // +0x10
    std::vector<ModuleSummary> mModules; // +0x14..+0x1f
    uint32_t mModuleSizeSum;             // +0x20
    uint32_t mSymbolMemOverhead;         // +0x24
    uint32_t mReportIndex;               // +0x28
    SymbolFormatter mFormatter;          // +0x2c..+0x12f
    const char *mSeparator;              // +0x130
};
static_assert(sizeof(MemoryReportWriter) == 0x134, "MemoryReportWriter size");
static_assert(offsetof(MemoryReportWriter, mReportFlags) == 0x10 && offsetof(MemoryReportWriter, mModules) == 0x14 &&
                  offsetof(MemoryReportWriter, mModuleSizeSum) == 0x20 &&
                  offsetof(MemoryReportWriter, mSymbolMemOverhead) == 0x24 &&
                  offsetof(MemoryReportWriter, mReportIndex) == 0x28 &&
                  offsetof(MemoryReportWriter, mFormatter) == 0x2c && offsetof(MemoryReportWriter, mSeparator) == 0x130,
              "MemoryReportWriter layout");

// cRZMemoryReport (RTTI; 10 slots, vtable 0xe9e780): the static at 0x10fda2c (XC slot 754, entry 0x140871: the
// constructor, then atexit(0xd98997: `mov ecx, object; jmp 0xc69888`, the destructor)).
class cRZMemoryReport {
public:
    static constexpr uint32_t kVTable = 0xe9e780;
    static constexpr uint32_t kStatic = 0x10fda2c;
    static constexpr uint32_t kHeapsRva = 0x1103054;  // std::vector<MemoryReportHeap *>
    static constexpr uint32_t kCountRva = 0x1103060;  // CountFromOne *, allocated by the constructor
    static constexpr uint32_t kReportRva = 0x1103064; // cRZMemoryReport *, the constructed object (GetMemoryReport)

    // 0xc696d9 (thiscall, returns this): the vtable, the lock, the fields; a CountFromOne into 0x1103060, the DbgHelp
    // table loaded (0x1bcc62), and the object's address into 0x1103064.
    cRZMemoryReport();

    // Slot 0 (0xc69955 scalar deleting dtor -> 0xc69888): destroys all heap reports in 0x1103054, mFilterNames, mLock.
    // ORIGINAL-BUG: 0xc69888: destroys heap objects without clearing the global heap vector (0x1103054), leaving
    // dangling pointers after destruction.
    virtual ~cRZMemoryReport();
    // Slot 1 (0xc6aca2): registers a new MemoryReportHeap in 0x1103054 and records initial pagefile overhead.
    virtual void RegisterHeap(const char *name, uint32_t *outHeapId, bool trackCallstacks, bool trackDetails,
                              uint32_t initialBuckets, MemoryReportObjectDumper *objectDumper);
    // Slot 2 (0xc69a1e): records an allocation on heap `heapId`.
    virtual void RecordAlloc(int32_t heapId, uint32_t size, void *ptr);
    // Slot 3 (0xc69e56): records a deallocation on heap `heapId`.
    virtual void RecordFree(int32_t heapId, uint32_t size, void *ptr);
    // Slot 4 (0xc6a573): parses semicolon-delimited report flag tokens into a bitmask.
    virtual uint32_t ParseReportFlags(const char *spec);
    // Slot 5 (0xc69efd): writes a memory report to `outputFile` if enabled and not already reporting.
    virtual void WriteReport(cRZFileName *outputFile, uint32_t reportFlags,
                             const std::vector<cRZString> *filterNames, uint32_t minBytes, uint32_t minAllocs,
                             uint32_t maxEntries, bool includeDetails, ExternalHeapEntry *extras, int32_t extraCount);
    // Slot 6 (folded 0x150f10): returns mEnabled.
    virtual bool IsEnabled() const;
    // Slot 7 (folded 0x1458b0, verified): returns mInReport.
    virtual bool IsReporting() const;
    // Slot 8 (folded 0x4dc940): clears mEnabled.
    virtual void Disable();
    // Slot 9 (0xc6a768): captures and formats the current callstack into `out`.
    virtual void DumpCallstack(cIGZString *out, uint32_t skipFrames, uint32_t maxFrames, uint32_t flags);

    // 0xc6c741 (cdecl): sums tracked bytes + overhead across all registered heaps in 0x1103054.
    static uint32_t __cdecl TotalTrackedBytes();

    // 0xc69761 (thiscall): copy-constructs a cRZFileName's 5 cRZString fields into raw memory `dst`.
    static cRZFileName *CopyFileName(cRZFileName *dst, const cRZFileName *src);

    bool mInReport;                      // +0x04 (re-entrancy guard in WriteReport; slot 7 reads it)
    cRZCriticalSection mLock;            // +0x08
    uint8_t mEnabled;                    // +0x10 (1; slot 6 reads it, slot 8 clears it)
    std::vector<cRZString> mFilterNames; // +0x14..+0x1f (lowercased filter list)
    uint32_t mFilterGeneration;          // +0x20 (incremented when mFilterNames changes)
};
static_assert(sizeof(cRZMemoryReport) == 0x24, "cRZMemoryReport size");
static_assert(offsetof(cRZMemoryReport, mInReport) == 0x04 && offsetof(cRZMemoryReport, mLock) == 0x08 &&
                  offsetof(cRZMemoryReport, mEnabled) == 0x10 && offsetof(cRZMemoryReport, mFilterNames) == 0x14 &&
                  offsetof(cRZMemoryReport, mFilterGeneration) == 0x20,
              "cRZMemoryReport layout");

TS2_OWNED_STATIC(std::vector<MemoryReportHeap *>, 1103054);
TS2_OWNED_STATIC(CountFromOne *, 1103060);
TS2_OWNED_STATIC(cRZMemoryReport *, 1103064);
TS2_OWNED_STATIC(MemoryReportWriter, 1103068);
TS2_OWNED_STATIC(int32_t, 110319c);

// 0x1bcc62 (cdecl, no arguments): the global DbgHelp table at 0x10cb000 loaded, `mov ecx, 0x10cb000; jmp 0x1bc8a7`.
uint8_t __cdecl LoadGlobalDbgHelp();

// The hook entry points (docs/standalone-shape.md): `this` in ecx.
struct cRZMemoryReportAdapters {
    static cRZMemoryHook *__fastcall ConstructHook(void *memory, void *edx, const char *name); // 0xc696ce
    static cRZMemoryReport *__fastcall ConstructReport(void *memory, void *edx);               // 0xc696d9
    static void __fastcall DestructReport(cRZMemoryReport *self, void *edx);                   // 0xc69888
    static cRZMemoryReport *__fastcall DeletingDestructReport(cRZMemoryReport *self, void *edx,
                                                              uint32_t flags);                 // 0xc69955
    static CountFromOne *__fastcall ConstructCount(void *memory, void *edx);                   // 0x1baa70

    static uint32_t __fastcall CaptureCurrentStack(CountFromOne *self, void *edx, uint32_t *outFrames,
                                                   uint32_t maxFrames); // 0x1bc1fc
    static void __fastcall WalkStackFrames(CountFromOne *self, void *edx, _CONTEXT *context, uint32_t *outFrames,
                                           uint32_t *inOutCount, void *process, void *thread); // 0x1bc789
    static void __fastcall FormatAddress(CountFromOne *self, void *edx, cRZString *out, const uint32_t *address,
                                         uint32_t includeSource); // 0x1bacbd

    static void __fastcall RegisterHeap(cRZMemoryReport *self, void *edx, const char *name, uint32_t *outHeapId,
                                        bool trackCallstacks, bool trackDetails, uint32_t initialBuckets,
                                        MemoryReportObjectDumper *objectDumper); // 0xc6aca2
    static void __fastcall RecordAlloc(cRZMemoryReport *self, void *edx, int32_t heapId, uint32_t size,
                                       void *ptr); // 0xc69a1e
    static void __fastcall RecordFree(cRZMemoryReport *self, void *edx, int32_t heapId, uint32_t size,
                                      void *ptr); // 0xc69e56
    static uint32_t __fastcall ParseReportFlags(cRZMemoryReport *self, void *edx,
                                                const char *spec); // 0xc6a573
    static void __fastcall WriteReport(cRZMemoryReport *self, void *edx, cRZFileName *outputFile, uint32_t reportFlags,
                                       const std::vector<cRZString> *filterNames, uint32_t minBytes, uint32_t minAllocs,
                                       uint32_t maxEntries, bool includeDetails, ExternalHeapEntry *extras,
                                       int32_t extraCount); // 0xc69efd
    static void __fastcall DumpCallstack(cRZMemoryReport *self, void *edx, cIGZString *out, uint32_t skipFrames,
                                         uint32_t maxFrames, uint32_t flags); // 0xc6a768

    static CallstackStats *__fastcall ConstructCallstackStats(void *memory, void *edx); // 0xc695d5
    static CallstackRecord *__fastcall ConstructCallstackRecord(void *memory, void *edx); // 0xc69587
    static CallstackCache *__fastcall ConstructCallstackCache(void *memory, void *edx, uint32_t capacity); // 0xc695a4
    static CallstackRecord *__fastcall CacheFind(const CallstackCache *self, void *edx,
                                                 const CapturedStack *stack); // 0xc69cac
    static void __fastcall CacheInsert(CallstackCache *self, void *edx, const CapturedStack *stack,
                                       CallstackRecord *record); // 0xc69974
    static void __fastcall HeapStatsRecordAlloc(HeapStats *self, void *edx, int32_t peakCandidate,
                                                uint32_t size); // 0xc6ac0f
    static void __fastcall CallstackStatsRecordAlloc(CallstackStats *self, void *edx, int32_t allocId,
                                                     uint32_t size); // 0xc6aa50
    static void __fastcall ComputeCallstackDelta(CallstackStats *self, void *edx,
                                                 const CallstackStats *current); // 0xc6beaa
    static void __fastcall AccumulateCallstackStats(CallstackStats *self, void *edx,
                                                    const CallstackStats *other); // 0xc6be6d
    static void __fastcall FormatCallstackSummary(const CallstackStats *self, void *edx,
                                                  cIGZString *out); // 0xc6c108
    static void __fastcall ComputeHeapDelta(HeapStats *self, void *edx,
                                            const HeapStats *current); // 0xc6bef7
    static void __fastcall PushStackFrame(CapturedStack *self, void *edx, const uint32_t *frame); // 0xc69a41

    static MemoryReportHeap *__fastcall ConstructHeap(void *memory, void *edx, uint32_t index, const char *name,
                                                      bool trackCallstacks, bool trackDetails, uint32_t initialBuckets,
                                                      MemoryReportObjectDumper *objectDumper); // 0xc695f8
    static void __fastcall DestructHeap(MemoryReportHeap *self, void *edx);                    // 0xc6981b
    static void __fastcall HeapRecordAlloc(MemoryReportHeap *self, void *edx, void *ptr, uint32_t size,
                                           CountFromOne *walker); // 0xc6aa8c
    static void __fastcall HeapRecordFree(MemoryReportHeap *self, void *edx, void *ptr, uint32_t size); // 0xc6ac2e
    static void __fastcall HeapCollectCallstacks(MemoryReportHeap *self, void *edx,
                                                 CallstackList *out); // 0xc6a4e5
    static void __fastcall HeapSortCallstacks(MemoryReportHeap *self, void *edx, CallstackList *list,
                                              uint32_t mode); // 0xc6bfa5
    static void __fastcall HeapFilterCallstacks(MemoryReportHeap *self, void *edx, CallstackList *out,
                                                SymbolFormatter *formatter, const std::vector<cRZString> *filters,
                                                bool includeSource); // 0xc6a852
    static void __fastcall UpdateHeapSnapshot(MemoryReportHeap *self, void *edx,
                                              bool computeDelta); // 0xc6c138

    static SymbolFormatter *__fastcall ConstructFormatter(void *memory, void *edx,
                                                          CountFromOne *walker); // 0xc697bf
    static void __fastcall DestructFormatter(SymbolFormatter *self, void *edx);  // 0xc698db
    static void __fastcall FormatSingleFrame(SymbolFormatter *self, void *edx, const uint32_t *frame,
                                             uint32_t includeSource); // 0xc69a5b
    static void __fastcall FormatStackBlocks(SymbolFormatter *self, void *edx, const uint32_t *frames, uint32_t count,
                                             uint32_t includeSource, bool numbered); // 0xc6a343
    static void __fastcall FormatFrames(SymbolFormatter *self, void *edx, const uint32_t *frames, uint32_t count,
                                        uint32_t flags, cIGZString *out); // 0xc69e73

    static MemoryReportWriter *__fastcall ConstructWriter(void *memory, void *edx); // 0xc6972c
    static void __fastcall FormatSignedMegabytes32(MemoryReportWriter *self, void *edx, char *buf, size_t size,
                                                   int32_t bytes); // 0xc69dc0
    static void __fastcall FormatSignedMegabytes64(MemoryReportWriter *self, void *edx, char *buf, size_t size,
                                                   int64_t bytes); // 0xc69df1
    static void __fastcall FormatUnsignedMegabytes32(MemoryReportWriter *self, void *edx, char *buf, size_t size,
                                                     int32_t bytes); // 0xc69e25
    static int32_t __fastcall TotalTrackerOverheadBytes(MemoryReportWriter *self, void *edx); // 0xc6a541
    static uint32_t __fastcall EnsureModuleSizes(MemoryReportWriter *self, void *edx);        // 0xc6a7d2
    static void __fastcall WriteHeapSummary(MemoryReportWriter *self, void *edx, cRZOFStream *stream,
                                            ExternalHeapEntry *extras, int32_t extraCount); // 0xc6ae7d
    static void __fastcall WriteMachineMemory(MemoryReportWriter *self, void *edx, cRZOFStream *stream); // 0xc6b4a7
    static void __fastcall WriteCallstackSymbols(MemoryReportWriter *self, void *edx, cRZOFStream *stream,
                                                 const CallstackRecord *record, bool includeSource); // 0xc6b802
    static void __fastcall WriteCallstackStats(MemoryReportWriter *self, void *edx, cRZOFStream *stream,
                                               const CallstackRecord *record, uint32_t mode); // 0xc6bcd9
    static void __fastcall WriteCallstackList(MemoryReportWriter *self, void *edx, cRZOFStream *stream,
                                              const CallstackList *list, uint32_t mode, bool detailed); // 0xc6b893
    static void __fastcall WriteHeapCallstackReport(MemoryReportWriter *self, void *edx, cRZOFStream *summaryStream,
                                                    const cRZFileName *baseFile, MemoryReportHeap *heap,
                                                    CallstackList *list, uint32_t mode, bool isApp,
                                                    const std::vector<cRZString> *filters); // 0xc6b242
    static void __fastcall WriteAppCallstackReport(MemoryReportWriter *self, void *edx, cRZOFStream *summaryStream,
                                                   const cRZFileName *baseFile, CallstackList scratchByVal,
                                                   uint32_t mode, const std::vector<cRZString> *filters); // 0xc6ad49
    static void __fastcall WriteDetailedReports(MemoryReportWriter *self, void *edx, cRZOFStream *stream,
                                                const cRZFileName *baseFile, uint32_t reportFlags,
                                                const std::vector<cRZString> *filterNames); // 0xc6ba27
    static void __fastcall WriteWriter(MemoryReportWriter *self, void *edx, const cRZFileName *baseFile,
                                       ExternalHeapEntry *extras, int32_t extraCount, uint32_t reportFlags,
                                       const std::vector<cRZString> *filterNames); // 0xc6a1cf
    static cRZFileName *__fastcall CopyFileName(void *dst, void *edx, const cRZFileName *src); // 0xc69761
    static void __fastcall CaptureStack(CapturedStack *self, void *edx, CountFromOne *walker, uint32_t skipFrames,
                                        uint32_t maxFrames); // 0xc6bf3b
};
