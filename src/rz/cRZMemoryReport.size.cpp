#include "rz/cRZMemoryReport.h"

#include "app/ReportBlockers.h"
#include "app/ReportWrite.h"
#include "app/ReporterDump.h"
#include "app/SpecialFolders.h"
#include "game/import_slots.h"
#include "gz/GZFill.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/RZFileStreams.h"
#include "rz/RZWildcard.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZProcessMemoryInfo.h"

#include <windows.h>
#include <dbghelp.h>
#include <intrin.h>

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <new>

namespace {

constexpr IatSlot kIatGetCurrentThread = &ts2_rva_d9a190;

std::vector<MemoryReportHeap *> &RegisteredHeaps() { return ts2_rva_1103054; } // 0x1103054
CountFromOne *&ReportCount() { return ts2_rva_1103060; }                      // 0x1103060
cRZMemoryReport *&ConstructedReport() { return ts2_rva_1103064; }             // 0x1103064
MemoryReportWriter &GlobalReportWriter() { return ts2_rva_1103068; }          // 0x1103068
int32_t &GlobalReportWriterGuard() { return ts2_rva_110319c; }                // 0x110319c
appbase::DbgHelpTable &GlobalDbgHelp() { return appbase::ts2_rva_10cb000; }   // 0x10cb000

constexpr const char *kReportSeparator =
    "----------------------------------------------------------------------------\n";
constexpr size_t kInitialHeapCapacity = 30;
constexpr int32_t kPerAllocOverheadBytes = 0x24;
constexpr uint32_t kNpos = 0xffffffffu;
constexpr double kBytesToMegabytes = 1.0 / (1024.0 * 1024.0);
constexpr uint32_t kCallstackCacheCapacity = 16;

constexpr uint32_t kFlagCurrentAllocBytes = 0x00001u;
constexpr uint32_t kFlagTab = 0x00002u;
constexpr uint32_t kFlagCabDelta = 0x00004u;
constexpr uint32_t kFlagTabDelta = 0x00008u;
constexpr uint32_t kFlagCacDelta = 0x00010u;
constexpr uint32_t kFlagTacDelta = 0x00020u;
constexpr uint32_t kFlagAll = 0x0003fu;
constexpr uint32_t kFlagAppCab = 0x00400u;
constexpr uint32_t kFlagAppTab = 0x00800u;
constexpr uint32_t kFlagAppCabDelta = 0x01000u;
constexpr uint32_t kFlagAppTabDelta = 0x02000u;
constexpr uint32_t kFlagAppCacDelta = 0x04000u;
constexpr uint32_t kFlagAppTacDelta = 0x08000u;
constexpr uint32_t kFlagAppAll = 0x0fc00u;
constexpr uint32_t kFlagObjects = 0x10000u;

struct SymbolBuffer {
    IMAGEHLP_SYMBOL mHeader;
    char mNameTail[512];
};
static_assert(sizeof(STACKFRAME) == 0xa4, "STACKFRAME size");
static_assert(sizeof(IMAGEHLP_LINE) == 0x14, "IMAGEHLP_LINE size");

uint32_t HashCapturedStack(const CapturedStack *stack)
{
    uint32_t hash = 0;
    for (uint8_t i = 0; i < stack->mFrameCount; ++i) {
        hash += stack->mFrames[i] >> 2;
    }
    return hash;
}

bool CmpCurrentBytesDesc(const CallstackRecord *a, const CallstackRecord *b)
{
    return b->mCurrent.mCurrentBytes < a->mCurrent.mCurrentBytes;
}

bool CmpTotalBytesDesc(const CallstackRecord *a, const CallstackRecord *b)
{
    return b->mCurrent.mTotalAllocBytes < a->mCurrent.mTotalAllocBytes;
}

bool CmpDeltaCurrentBytesDesc(const CallstackRecord *a, const CallstackRecord *b)
{
    return b->mDelta.mCurrentBytes < a->mDelta.mCurrentBytes;
}

bool CmpDeltaTotalBytesDesc(const CallstackRecord *a, const CallstackRecord *b)
{
    return b->mDelta.mTotalAllocBytes < a->mDelta.mTotalAllocBytes;
}

bool CmpDeltaCurrentAllocsDesc(const CallstackRecord *a, const CallstackRecord *b)
{
    return (b->mDelta.mAllocCount - b->mDelta.mFreeCount) < (a->mDelta.mAllocCount - a->mDelta.mFreeCount);
}

bool CmpDeltaTotalAllocsDesc(const CallstackRecord *a, const CallstackRecord *b)
{
    return b->mDelta.mAllocCount < a->mDelta.mAllocCount;
}

} // namespace

cRZMemoryHook::cRZMemoryHook(const char *) {}

cRZMemoryHook::~cRZMemoryHook() {}

void cRZMemoryHook::UnidentifiedSlot0() {}

void __stdcall CollectModuleSizes(bool deferLoad, std::vector<ModuleSummary> *out)
{
    std::vector<appbase::ModuleInfo> modules;
    auto &dbg = GlobalDbgHelp();
    dbg.Load();

    using SymSetOptionsFn = DWORD(WINAPI *)(DWORD);
    const DWORD options = (deferLoad ? 0u : SYMOPT_DEFERRED_LOADS) | SYMOPT_LOAD_LINES;
    reinterpret_cast<SymSetOptionsFn>(dbg.symSetOptions)(options);

    appbase::LoadSymbolModules(dbg.process, dbg.processId, &modules);
    out->reserve(modules.size());
    for (const appbase::ModuleInfo &mod : modules) {
        ModuleSummary summary;
        summary.mName.mString.assign(mod.name.mString);
        summary.mSize = mod.size;
        out->push_back(summary);
    }
}

uint32_t CountFromOne::CaptureCurrentStack(uint32_t *outFrames, uint32_t maxFrames)
{
    CONTEXT ctx;
    std::memset(&ctx, 0, sizeof(ctx));
    ctx.Eip = reinterpret_cast<DWORD>(_ReturnAddress());
    ctx.Ebp = reinterpret_cast<DWORD>(&ctx);
    ctx.Esp = reinterpret_cast<DWORD>(&ctx);

    if (GlobalDbgHelp().Load() == 0) {
        return 0;
    }
    HANDLE thread = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentThread>()();
    uint32_t count = maxFrames;
    WalkStackFrames(&ctx, outFrames, &count, GlobalDbgHelp().process, thread);
    return count;
}

void CountFromOne::WalkStackFrames(_CONTEXT *context, uint32_t *outFrames, uint32_t *inOutCount, void *process,
                                   void *thread)
{
    using StackWalkFn = BOOL(WINAPI *)(DWORD, HANDLE, HANDLE, LPSTACKFRAME, PVOID, PVOID, PVOID, PVOID, PVOID);
    auto &dbg = GlobalDbgHelp();
    auto walk = reinterpret_cast<StackWalkFn>(dbg.stackWalk);
    uint32_t written = 0;
    if (walk != nullptr) {
        STACKFRAME frame;
        std::memset(&frame, 0, sizeof(frame));
        frame.AddrPC.Offset = context->Eip;
        frame.AddrPC.Mode = AddrModeFlat;
        frame.AddrFrame.Offset = context->Ebp;
        frame.AddrFrame.Mode = AddrModeFlat;
        frame.AddrStack.Offset = context->Esp;
        frame.AddrStack.Mode = AddrModeFlat;

        int32_t step = 0;
        while (written < *inOutCount) {
            if (!walk(IMAGE_FILE_MACHINE_I386, process, thread, &frame, context, nullptr, dbg.symFunctionTableAccess,
                      dbg.symGetModuleBase, nullptr)) {
                break;
            }
            if (frame.AddrFrame.Offset == 0) {
                break;
            }
            if (step > 0) {
                outFrames[written] = frame.AddrPC.Offset;
                ++written;
            }
            ++step;
            walk = reinterpret_cast<StackWalkFn>(dbg.stackWalk);
        }
    }
    *inOutCount = written;
}

void CountFromOne::FormatAddress(cRZString *out, const uint32_t *address, uint32_t includeSource)
{
    // ORIGINAL-BUG: 0x1bacbd: cache is keyed by address only, ignoring includeSource and walker->value.
    static std::map<uint32_t, cRZString> sCache;

    const uint32_t addr = *address;
    const auto cached = sCache.find(addr);
    if (cached != sCache.end()) {
        out->mString.assign(cached->second.mString);
        return;
    }

    appbase::LoadSymbolModulesOnce();
    auto &dbg = GlobalDbgHelp();

    using SymGetSymFn = BOOL(WINAPI *)(HANDLE, DWORD, PDWORD, PIMAGEHLP_SYMBOL);
    using UnDecorateFn = DWORD(WINAPI *)(PCSTR, PSTR, DWORD, DWORD);
    using SymGetLineFn = BOOL(WINAPI *)(HANDLE, DWORD, PDWORD, PIMAGEHLP_LINE);

    DWORD symDisp = 0;
    SymbolBuffer symBuf{};
    symBuf.mHeader.SizeOfStruct = sizeof(IMAGEHLP_SYMBOL) + 512;
    symBuf.mHeader.MaxNameLength = 512;

    if (!reinterpret_cast<SymGetSymFn>(dbg.symGetSymFromAddr)(dbg.process, addr, &symDisp, &symBuf.mHeader)) {
        cRZString modName;
        uint32_t section = 0;
        uint32_t offset = 0;
        appbase::FindModuleOfAddress(std::bit_cast<const void *>(addr), &modName, &section, &offset);
        out->Sprintf("unknown.cpp(??): 0x%04x:0x%08x %s", section, offset, modName.mString.c_str());
    } else {
        const char *symName = symBuf.mHeader.Name;
        char undecorated[512];
        if (dbg.unDecorateSymbolName != nullptr) {
            if (reinterpret_cast<UnDecorateFn>(dbg.unDecorateSymbolName)(symName, undecorated, sizeof(undecorated),
                                                                         0) != 0) {
                symName = undecorated;
            }
        }

        IMAGEHLP_LINE lineInfo{};
        lineInfo.SizeOfStruct = sizeof(IMAGEHLP_LINE);
        DWORD lineDisp = 0;
        if (!reinterpret_cast<SymGetLineFn>(dbg.symGetLineFromAddr)(dbg.process, addr, &lineDisp, &lineInfo)) {
            out->Sprintf("unknown.cpp(??): %s", symName);
        } else {
            if ((value & 1u) != 0) {
                out->Sprintf("%hs(%d): ", lineInfo.FileName, lineInfo.LineNumber);
            } else {
                cRZString shortName;
                cRZString fullFile(lineInfo.FileName);
                FileNameOf(&fullFile, &shortName, true);
                out->Sprintf("%hs(%d): ", shortName.mString.c_str(), lineInfo.LineNumber);
            }
            out->mString.append(symName);

            if (static_cast<uint8_t>(includeSource) != 0) {
                cRZString srcLine;
                int32_t lineIdx = static_cast<int32_t>(lineInfo.LineNumber) - 1;
                for (int32_t tries = 0; tries < 3; ++tries, --lineIdx) {
                    if (appbase::ReadFileLine(lineInfo.FileName, lineIdx, &srcLine) != 0) {
                        rzini::TrimBoth(srcLine);
                        if (!srcLine.mString.empty() && !srcLine.IsEqual("}", kNpos, true) &&
                            !srcLine.IsEqual("{", kNpos, true)) {
                            break;
                        }
                        srcLine.mString.clear();
                    }
                }
                if (!srcLine.mString.empty()) {
                    out->mString.append("\n", 1);
                    out->mString.append(srcLine.mString);
                }
            }
        }
    }

    sCache[addr].mString.assign(out->mString);
}

void HeapStats::RecordAlloc(int32_t peakCandidate, uint32_t size)
{
    if (mPeakBytes < peakCandidate) {
        mPeakBytes = peakCandidate;
    }
    mCurrentBytes += static_cast<int32_t>(size);
    mTotalAllocBytes += static_cast<int64_t>(static_cast<int32_t>(size));
    ++mAllocCount;
}

void HeapStats::ComputeDelta(const HeapStats *current)
{
    mFreeCount = current->mFreeCount - mFreeCount;
    mAllocCount = current->mAllocCount - mAllocCount;
    mTotalAllocBytes = current->mTotalAllocBytes - mTotalAllocBytes;
    mCurrentBytes = current->mCurrentBytes - mCurrentBytes;
    mOverheadBytes = current->mOverheadBytes - mOverheadBytes;
    mPeakBytes = current->mPeakBytes;
}

CallstackStats::CallstackStats()
    : mFreeCount(0), mAllocCount(0), mTotalAllocBytes(0), mId(0), mPeakBytes(0), mCurrentBytes(0), mMinBytes(0x7fffffff),
      mMaxBytes(0)
{
}

void CallstackStats::RecordAlloc(int32_t allocId, uint32_t size)
{
    if (mPeakBytes < allocId) {
        mPeakBytes = allocId;
    }
    const int32_t signedSize = static_cast<int32_t>(size);
    if (signedSize < mMinBytes) {
        mMinBytes = signedSize;
    }
    if (mMaxBytes < signedSize) {
        mMaxBytes = signedSize;
    }
    mCurrentBytes += signedSize;
    mTotalAllocBytes += static_cast<int64_t>(signedSize);
    ++mAllocCount;
}

void CallstackStats::ComputeDelta(const CallstackStats *current)
{
    mFreeCount = current->mFreeCount - mFreeCount;
    mAllocCount = current->mAllocCount - mAllocCount;
    mTotalAllocBytes = current->mTotalAllocBytes - mTotalAllocBytes;
    mCurrentBytes = current->mCurrentBytes - mCurrentBytes;
    mId = current->mId;
    mPeakBytes = current->mPeakBytes;
    mMinBytes = current->mMinBytes;
    mMaxBytes = current->mMaxBytes;
}

void CallstackStats::Accumulate(const CallstackStats *other)
{
    mFreeCount += other->mFreeCount;
    mAllocCount += other->mAllocCount;
    mTotalAllocBytes += other->mTotalAllocBytes;
    mCurrentBytes += other->mCurrentBytes;
    if (other->mMinBytes < mMinBytes) {
        mMinBytes = other->mMinBytes;
    }
    if (mMaxBytes < other->mMaxBytes) {
        mMaxBytes = other->mMaxBytes;
    }
}

void CallstackStats::FormatSummary(cIGZString *out) const
{
    out->Sprintf("id: %d, curBytes: %d, min/maxBytes: %d %d, curAlloc: %d, totAlloc: %d, totBytes: %ld", mId,
                 mCurrentBytes, mMinBytes, mMaxBytes, mAllocCount - mFreeCount, mAllocCount,
                 static_cast<long>(static_cast<int32_t>(mTotalAllocBytes)));
}

CallstackRecord::CallstackRecord() : mCurrent(), mDelta() {}

CallstackCache::CallstackCache(uint32_t capacity) : mEntries(), mCursor(nullptr), mCount(0)
{
    mEntries.resize(capacity);
    mCount = 0;
    mCursor = mEntries.data();
}

CallstackRecord *CallstackCache::Find(const CapturedStack *stack) const
{
    if (stack == nullptr || mCount == 0 || mEntries.empty()) {
        return nullptr;
    }
    const uint32_t hash = HashCapturedStack(stack);
    int32_t remaining = static_cast<int32_t>(mCount);

    const size_t size = mEntries.size();
    const size_t cursorIdx = static_cast<size_t>(mCursor - mEntries.data());
    size_t idx = (cursorIdx == 0) ? size : cursorIdx;

    while (idx > 0) {
        --idx;
        if (remaining < 1) {
            return nullptr;
        }
        const Entry &entry = mEntries[idx];
        if (hash == entry.mHash && entry.mStack != nullptr && entry.mStack->mFrameCount == stack->mFrameCount &&
            std::memcmp(entry.mStack->mFrames, stack->mFrames,
                        static_cast<size_t>(entry.mStack->mFrameCount) * sizeof(uint32_t)) == 0) {
            return entry.mRecord;
        }
        --remaining;
    }

    if (remaining > 0) {
        const Entry &last = mEntries[size - 1];
        // ORIGINAL-BUG: 0xc69d78: second loop after wrapping to mEntries.back() never decrements its iterator,
        // re-checking the last slot `remaining` times instead of walking backward through the wrapped tail.
        do {
            if (hash == last.mHash && last.mStack != nullptr && last.mStack->mFrameCount == stack->mFrameCount &&
                std::memcmp(last.mStack->mFrames, stack->mFrames,
                            static_cast<size_t>(last.mStack->mFrameCount) * sizeof(uint32_t)) == 0) {
                return last.mRecord;
            }
            --remaining;
        } while (remaining > 0);
    }
    return nullptr;
}

void CallstackCache::Insert(const CapturedStack *stack, CallstackRecord *record)
{
    const uint32_t hash = HashCapturedStack(stack);
    Entry *begin = mEntries.data();
    Entry *end = begin + mEntries.size();
    Entry *prev = (mCursor == begin) ? end : mCursor;
    --prev;

    // ORIGINAL-BUG (0xc699b5): duplicate check against previous slot skips insertion when `prev->mHash == hash` and
    // either `prev->mStack == nullptr`, or frame counts are equal (even with different frames), or frame counts differ
    // but the leading `prev->mStack->mFrameCount` frames match.
    bool shouldInsert = (hash != prev->mHash);
    if (!shouldInsert && prev->mStack != nullptr && prev->mStack->mFrameCount != stack->mFrameCount) {
        if (std::memcmp(prev->mStack->mFrames, stack->mFrames,
                        static_cast<size_t>(prev->mStack->mFrameCount) * sizeof(uint32_t)) != 0) {
            shouldInsert = true;
        }
    }

    if (shouldInsert) {
        mCursor->mHash = hash;
        mCursor->mStack = stack;
        mCursor->mRecord = record;
        ++mCursor;
        if (mCursor == end) {
            mCursor = begin;
        }
        if (mCount < mEntries.size()) {
            ++mCount;
        }
    }
}

void CapturedStack::Capture(CountFromOne *walker, uint32_t skipFrames, uint32_t maxFrames)
{
    // Deviation (guarded ORIGINAL-BUG 0xc6bf3b): original does not clamp maxFrames to 64 before walking into
    // rawFrames[64], overflowing the stack if maxFrames > 64; ours clamps to kMaxRawFrames.
    if (maxFrames > kMaxRawFrames) {
        maxFrames = kMaxRawFrames;
    }
    uint32_t rawFrames[kMaxRawFrames];
    const uint32_t captured = walker->CaptureCurrentStack(rawFrames, maxFrames);
    uint32_t keptCount = skipFrames < captured ? (captured - skipFrames) : 0u;
    // Deviation (guarded ORIGINAL-BUG 0xc6bf66): original does not clamp keptCount to 48, overflowing mFrames[48] if
    // captured - skipFrames > 48; ours clamps to kMaxStoredFrames.
    if (keptCount > kMaxStoredFrames) {
        keptCount = kMaxStoredFrames;
    }
    mFrameCount = static_cast<uint8_t>(keptCount);
    GZFillDwords(mFrames, 0, kMaxStoredFrames);
    for (uint32_t i = 0; i < keptCount; ++i) {
        mFrames[i] = rawFrames[skipFrames + i];
    }
}

void CapturedStack::PushFrame(const uint32_t *frame)
{
    if (static_cast<uint32_t>(mFrameCount) + 1u < kMaxStoredFrames) {
        mFrames[mFrameCount] = *frame;
        ++mFrameCount;
    }
}

void __stdcall FilterCallstackFrames(const CapturedStack *in, SymbolFormatter *formatter,
                                     const std::vector<cRZString> *filters, CapturedStack *out, bool includeSource)
{
    if (filters->empty()) {
        *out = *in;
        return;
    }

    out->mFrameCount = 0;
    cRZString symLower;
    uint32_t kept = 0;
    const uint32_t count = in->mFrameCount;
    for (uint32_t i = 0; i < count; ++i) {
        formatter->FormatSingleFrame(&in->mFrames[i], includeSource ? 1u : 0u);
        symLower.mString.assign(formatter->mScratch[2].mString);
        rzstring::LowerCase(symLower);

        bool matched = false;
        for (const cRZString &pattern : *filters) {
            if (RZWildcard::Match(symLower.mString.c_str(), pattern.mString.c_str())) {
                matched = true;
                break;
            }
        }
        if (!matched) {
            out->PushFrame(&in->mFrames[i]);
            ++kept;
        }
    }

    for (uint32_t i = kept; i < CapturedStack::kMaxStoredFrames; ++i) {
        out->mFrames[i] = 0;
    }
}

MemoryReportHeap::MemoryReportHeap(uint32_t index, const char *name, bool trackCallstacks, bool trackDetails,
                                   uint32_t initialBuckets, MemoryReportObjectDumper *objectDumper)
    : mIndex(index), mName(name), mCurrent{}, mDelta{}, mTrackCallstacks(trackCallstacks), mTrackDetails(trackDetails),
      mAllocMap(), mCallstacks(), mCallstackMap(), mCache(kCallstackCacheCapacity), mFilteredStorage(), mFilteredMap(),
      mLock(), mObjectDumper(objectDumper)
{
    mCallstackMap.rehash(initialBuckets);
}

MemoryReportHeap::~MemoryReportHeap() = default;

void MemoryReportHeap::RecordAlloc(void *ptr, uint32_t size, CountFromOne *walker)
{
    const int32_t allocId = std::bit_cast<int32_t>(ptr);
    mCurrent.RecordAlloc(allocId, size);
    if (mTrackCallstacks) {
        static_cast<cIGZCriticalSection *>(&mLock)->Lock();
        CapturedStack stack;
        stack.Capture(walker, 8, 0x38);
        CallstackRecord *rec = mCache.Find(&stack);
        if (rec != nullptr) {
            rec->mCurrent.RecordAlloc(allocId, size);
        } else {
            const auto it = mCallstackMap.find(&stack);
            if (it == mCallstackMap.end()) {
                CallstackRecord fresh;
                fresh.mStack = stack;
                fresh.mCurrent.mId = allocId;
                fresh.mCurrent.RecordAlloc(allocId, size);
                fresh.mHeap = this;
                mCallstacks.push_back(fresh);
                rec = &mCallstacks.back();
                mCallstackMap[&rec->mStack] = rec;
            } else {
                rec = it->second;
                rec->mCurrent.RecordAlloc(allocId, size);
            }
            mCache.Insert(&rec->mStack, rec);
        }
        mAllocMap[static_cast<uint32_t>(allocId)] = rec;
        static_cast<cIGZCriticalSection *>(&mLock)->Unlock();
    }
}

void MemoryReportHeap::RecordFree(void *ptr, uint32_t size)
{
    const int32_t allocId = std::bit_cast<int32_t>(ptr);
    mCurrent.mCurrentBytes -= static_cast<int32_t>(size);
    ++mCurrent.mFreeCount;
    if (mTrackCallstacks) {
        static_cast<cIGZCriticalSection *>(&mLock)->Lock();
        const auto it = mAllocMap.find(static_cast<uint32_t>(allocId));
        if (it != mAllocMap.end()) {
            CallstackRecord *rec = it->second;
            if (rec->mCurrent.mId <= allocId) {
                rec->mCurrent.mCurrentBytes -= static_cast<int32_t>(size);
                ++rec->mCurrent.mFreeCount;
            }
            mAllocMap.erase(static_cast<uint32_t>(allocId));
        }
        static_cast<cIGZCriticalSection *>(&mLock)->Unlock();
    }
}

void MemoryReportHeap::CollectCallstacks(CallstackList *out)
{
    static_cast<cIGZCriticalSection *>(&mLock)->Lock();
    out->clear();
    out->reserve(mCallstacks.size());
    for (CallstackRecord &rec : mCallstacks) {
        out->push_back(&rec);
    }
    static_cast<cIGZCriticalSection *>(&mLock)->Unlock();
}

void MemoryReportHeap::SortCallstacks(CallstackList *list, uint32_t mode)
{
    static_cast<cIGZCriticalSection *>(&mLock)->Lock();
    switch (mode) {
    case kFlagCurrentAllocBytes:
        std::sort(list->begin(), list->end(), CmpCurrentBytesDesc);
        break;
    case kFlagTab:
        std::sort(list->begin(), list->end(), CmpTotalBytesDesc);
        break;
    case kFlagCabDelta:
        std::sort(list->begin(), list->end(), CmpDeltaCurrentBytesDesc);
        break;
    case kFlagTabDelta:
        std::sort(list->begin(), list->end(), CmpDeltaTotalBytesDesc);
        break;
    case kFlagCacDelta:
        std::sort(list->begin(), list->end(), CmpDeltaCurrentAllocsDesc);
        break;
    case kFlagTacDelta:
        std::sort(list->begin(), list->end(), CmpDeltaTotalAllocsDesc);
        break;
    default:
        break;
    }
    static_cast<cIGZCriticalSection *>(&mLock)->Unlock();
}

void MemoryReportHeap::FilterCallstacks(CallstackList *out, SymbolFormatter *formatter,
                                        const std::vector<cRZString> *filters, bool includeSource)
{
    mFilteredStorage.clear();
    mFilteredMap.clear();

    std::vector<CallstackRecord, ProcessHeapAllocator<CallstackRecord>> snapshot;
    static_cast<cIGZCriticalSection *>(&mLock)->Lock();
    const size_t total = mCallstacks.size();
    mFilteredStorage.reserve(total);
    snapshot.resize(total);
    std::copy(mCallstacks.begin(), mCallstacks.end(), snapshot.begin());
    static_cast<cIGZCriticalSection *>(&mLock)->Unlock();

    for (const CallstackRecord &rec : snapshot) {
        CapturedStack filtered;
        FilterCallstackFrames(&rec.mStack, formatter, filters, &filtered, includeSource);
        const auto it = mFilteredMap.find(&filtered);
        if (it == mFilteredMap.end()) {
            CallstackRecord copy = rec;
            copy.mStack = filtered;
            mFilteredStorage.push_back(copy);
            CallstackRecord *stored = &mFilteredStorage.back();
            mFilteredMap.emplace(&stored->mStack, stored);
        } else {
            CallstackRecord *existing = it->second;
            existing->mDelta.Accumulate(&rec.mDelta);
            existing->mCurrent.Accumulate(&rec.mCurrent);
        }
    }

    out->reserve(mFilteredStorage.size());
    out->clear();
    for (CallstackRecord &rec : mFilteredStorage) {
        out->push_back(&rec);
    }
}

void MemoryReportHeap::UpdateSnapshot(bool computeDelta)
{
    static_cast<cIGZCriticalSection *>(&mLock)->Lock();
    if (!computeDelta) {
        mDelta = mCurrent;
        for (CallstackRecord &rec : mCallstacks) {
            rec.mDelta = rec.mCurrent;
        }
    } else {
        mDelta.ComputeDelta(&mCurrent);
        for (CallstackRecord &rec : mCallstacks) {
            rec.mDelta.ComputeDelta(&rec.mCurrent);
        }
    }
    static_cast<cIGZCriticalSection *>(&mLock)->Unlock();
}

SymbolFormatter::SymbolFormatter(CountFromOne *walker) : mWalker(walker) {}

SymbolFormatter::~SymbolFormatter() = default;

void SymbolFormatter::FormatSingleFrame(const uint32_t *frame, uint32_t includeSource)
{
    mScratch[0].mString.clear();
    mWalker->FormatAddress(&mScratch[0], frame, includeSource);

    const std::string &full = mScratch[0].mString;
    size_t nlPos = full.find("\n");
    const size_t sepPos = full.find("):");
    if (nlPos == std::string::npos) {
        nlPos = full.size();
    }

    // ORIGINAL-BUG (0xc69ab8): if "):" is not found (sepPos == npos), sepPos + 1 wraps to 0 and sepPos + 2 wraps to 1.
    mScratch[1].mString.assign(full.substr(0, sepPos + 1));
    mScratch[2].mString.assign(full.substr(sepPos + 2, (nlPos - (sepPos + 1)) - 1));
    if (nlPos == full.size()) {
        mScratch[3].mString.clear();
    } else {
        mScratch[3].mString.assign(full.substr(nlPos + 1, (full.size() - nlPos) - 1));
    }
}

void SymbolFormatter::FormatStackBlocks(const uint32_t *frames, uint32_t count, uint32_t includeSource, bool numbered)
{
    for (cRZString &s : mScratch) {
        s.mString.clear();
    }
    for (uint32_t i = 0; i < count; ++i) {
        FormatSingleFrame(&frames[i], includeSource);
        if (numbered) {
            mScratch[4].Sprintf("%2d ", static_cast<int32_t>(i));
        }
        const char *prefix = mScratch[4].mString.c_str();
        mScratch[5].mString.append(prefix);
        mScratch[5].mString.append(mScratch[1].mString.c_str());
        mScratch[5].mString.append("\n", 1);

        mScratch[6].mString.append(prefix);
        mScratch[6].mString.append(mScratch[2].mString.c_str());
        mScratch[6].mString.append("\n", 1);

        mScratch[7].mString.append(prefix);
        mScratch[7].mString.append(mScratch[3].mString.c_str());
        mScratch[7].mString.append("\n", 1);
    }
}

void SymbolFormatter::FormatFrames(const uint32_t *frames, uint32_t count, uint32_t flags, cIGZString *out)
{
    cRZString line;
    for (uint32_t i = 0; i < count; ++i) {
        line.mString.clear();
        mWalker->FormatAddress(&line, &frames[i], flags);
        out->Append(line);
        out->Append("\n", 1);
    }
}

int32_t __stdcall ComputePercent(int64_t part, int64_t total)
{
    if (total == 0) {
        return 0;
    }
    return static_cast<int32_t>((part * 100) / total);
}

void(__stdcall *MemoryReportWriter::sGlobalMemoryStatus)(_MEMORYSTATUS *) = &::GlobalMemoryStatus;

MemoryReportWriter::MemoryReportWriter()
    : mMinBytes(0), mMinAllocs(0), mMaxEntries(0), mIncludeDetails(0), mReportFlags(0), mModules(), mModuleSizeSum(0),
      mSymbolMemOverhead(0), mReportIndex(0), mFormatter(ReportCount()), mSeparator(kReportSeparator)
{
}

void MemoryReportWriter::FormatSignedMegabytes32(char *buf, size_t size, int32_t bytes)
{
    std::snprintf(buf, size, "%+16.5fMB", static_cast<double>(bytes) * kBytesToMegabytes);
}

void MemoryReportWriter::FormatSignedMegabytes64(char *buf, size_t size, int64_t bytes)
{
    std::snprintf(buf, size, "%+16.5fMB", static_cast<double>(bytes) * kBytesToMegabytes);
}

void MemoryReportWriter::FormatUnsignedMegabytes32(char *buf, size_t size, int32_t bytes)
{
    std::snprintf(buf, size, " %16.5fMB", static_cast<double>(bytes) * kBytesToMegabytes);
}

int32_t MemoryReportWriter::TotalTrackerOverheadBytes()
{
    // Each std::list<CallstackRecord> node is 0x1f0 bytes (0x3e * 8 = sizeof(CallstackRecord) + 8-byte links);
    // map entries are estimated at 8 bytes each.
    constexpr int32_t kCallstackNode8ByteUnits = 0x3e;
    constexpr int32_t kMapEntryEstimateBytes = 8;

    int32_t total = 0;
    for (const MemoryReportHeap *heap : RegisteredHeaps()) {
        const int32_t entries = static_cast<int32_t>(heap->mCallstacks.size()) * kCallstackNode8ByteUnits +
                                static_cast<int32_t>(heap->mCallstackMap.size()) +
                                static_cast<int32_t>(heap->mAllocMap.size());
        total += entries * kMapEntryEstimateBytes + static_cast<int32_t>(sizeof(MemoryReportHeap));
    }
    return total;
}

uint32_t MemoryReportWriter::EnsureModuleSizes()
{
    if (mSymbolMemOverhead == 0 && mReportFlags != 0) {
        rz::cRZProcessMemoryInfo before;
        mSymbolMemOverhead = before.PagefileBytes();

        CollectModuleSizes(true, &mModules);
        mModuleSizeSum = 0;
        for (const ModuleSummary &mod : mModules) {
            mModuleSizeSum += mod.mSize;
        }

        rz::cRZProcessMemoryInfo after;
        mSymbolMemOverhead = after.PagefileBytes() - mSymbolMemOverhead;
    }
    return mSymbolMemOverhead;
}

void MemoryReportWriter::WriteHeapSummary(cRZOFStream *stream, ExternalHeapEntry *extras, int32_t extraCount)
{
    int32_t totalBytes = 0;
    int32_t totalDelta = 0;
    int32_t totalCount = 0;
    int32_t totalStart = 0;

    char bytesBuf[80];
    char deltaBuf[80];
    char startBuf[80];
    char lineBuf[4096];

    stream->SetRZCharStr(
        "Module                            Bytes         BytesDelta   Count   BytesAvg         BytesStart\n");
    stream->SetRZCharStr(mSeparator);

    const auto &heaps = RegisteredHeaps();
    for (const MemoryReportHeap *heap : heaps) {
        FormatSignedMegabytes32(bytesBuf, sizeof(bytesBuf), heap->mCurrent.mCurrentBytes);
        FormatSignedMegabytes32(deltaBuf, sizeof(deltaBuf), heap->mDelta.mCurrentBytes);
        FormatSignedMegabytes32(startBuf, sizeof(startBuf), heap->mCurrent.mOverheadBytes);
        const int32_t liveCount = heap->mCurrent.mAllocCount - heap->mCurrent.mFreeCount;
        const float avg = (liveCount == 0) ? 0.0f : static_cast<float>(heap->mCurrent.mCurrentBytes / liveCount);
        std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s %s %7d %10.1f %s\n", heap->mName, bytesBuf, deltaBuf,
                      liveCount, static_cast<double>(avg), startBuf);
        stream->SetRZCharStr(lineBuf);

        totalBytes += heap->mCurrent.mCurrentBytes;
        totalDelta += heap->mDelta.mCurrentBytes;
        totalCount += liveCount;
        totalStart += heap->mCurrent.mOverheadBytes;
    }

    for (int32_t i = 0; i < extraCount; ++i) {
        ExternalHeapEntry &entry = extras[i];
        const int32_t delta = entry.mBytes - entry.mPrevBytes;
        FormatSignedMegabytes32(bytesBuf, sizeof(bytesBuf), entry.mBytes);
        FormatSignedMegabytes32(deltaBuf, sizeof(deltaBuf), delta);
        FormatSignedMegabytes32(startBuf, sizeof(startBuf), 0);
        const float avg = (entry.mCount == 0) ? 0.0f : static_cast<float>(entry.mBytes / entry.mCount);
        std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s %s %7d %10.1f %s\n", entry.mName, bytesBuf, deltaBuf,
                      entry.mCount, static_cast<double>(avg), startBuf);
        stream->SetRZCharStr(lineBuf);

        totalBytes += entry.mBytes;
        totalDelta += delta;
        totalCount += entry.mCount;
        entry.mPrevBytes = entry.mBytes;
    }

    stream->SetRZCharStr(mSeparator);
    FormatSignedMegabytes32(bytesBuf, sizeof(bytesBuf), totalBytes);
    FormatSignedMegabytes32(deltaBuf, sizeof(deltaBuf), totalDelta);
    FormatSignedMegabytes32(startBuf, sizeof(startBuf), totalStart);
    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s %s %7d %10.1f %s\n", "Totals:", bytesBuf, deltaBuf,
                  totalCount, 0.0, startBuf);
    stream->SetRZCharStr(lineBuf);

    stream->SetRZCharStr(mSeparator);
    stream->SetRZCharStr("Memory Allocation Deltas\n");
    stream->SetRZCharStr(mSeparator);
    stream->SetRZCharStr("Module                            Bytes         BytesDelta    Count\n");
    stream->SetRZCharStr(mSeparator);

    for (const MemoryReportHeap *heap : heaps) {
        FormatSignedMegabytes64(bytesBuf, sizeof(bytesBuf), heap->mCurrent.mTotalAllocBytes);
        FormatSignedMegabytes64(deltaBuf, sizeof(deltaBuf), heap->mDelta.mTotalAllocBytes);
        std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s %s %7d %7d\n", heap->mName, bytesBuf, deltaBuf,
                      heap->mCurrent.mAllocCount, heap->mDelta.mAllocCount);
        stream->SetRZCharStr(lineBuf);
    }
}

void MemoryReportWriter::WriteMachineMemory(cRZOFStream *stream)
{
    char mbBuf[80];
    char lineBuf[4096];

    stream->SetRZCharStr(mSeparator);
    stream->SetRZCharStr("MACHINE MEMORY\n");
    stream->SetRZCharStr(mSeparator);

    MEMORYSTATUS memStatus{};
    sGlobalMemoryStatus(&memStatus);

    rz::cRZProcessMemoryInfo procMem;
    FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), TotalTrackerOverheadBytes());
    const auto &heaps = RegisteredHeaps();
    const char *moduleName = heaps.empty() ? "App" : heaps[0]->mName;
    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s (in Module %s)\n", "Debug Mem Used ", mbBuf, moduleName);
    stream->SetRZCharStr(lineBuf);

    // EnsureModuleSizes() lazily populates mModules, mModuleSizeSum, and mSymbolMemOverhead on first query
    // when mReportFlags != 0; matching the original's call sites before each cached read.
    if (EnsureModuleSizes() != 0) {
        FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), static_cast<int32_t>(EnsureModuleSizes()));
        std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s\n", "Symbol Mem Used ", mbBuf);
        stream->SetRZCharStr(lineBuf);
    }

    EnsureModuleSizes();
    if (mModuleSizeSum != 0) {
        EnsureModuleSizes();
        FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), static_cast<int32_t>(mModuleSizeSum));
        std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s\n", "Module Mem Used ", mbBuf);
        stream->SetRZCharStr(lineBuf);
    }

    stream->SetRZCharStr(mSeparator);

    FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), static_cast<int32_t>(procMem.PagefileBytes()));
    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s\n", "VMem Used", mbBuf);
    stream->SetRZCharStr(lineBuf);

    FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), static_cast<int32_t>(procMem.PeakPagefileBytes()));
    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s\n", "VMem Peak", mbBuf);
    stream->SetRZCharStr(lineBuf);

    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %16d\n", "VMem Page Faults",
                  static_cast<int32_t>(procMem.PageFaultCount()));
    stream->SetRZCharStr(lineBuf);

    stream->SetRZCharStr(mSeparator);

    FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), static_cast<int32_t>(procMem.WorkingSetBytes()));
    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s\n", "PMem Used", mbBuf);
    stream->SetRZCharStr(lineBuf);

    FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), static_cast<int32_t>(procMem.PeakWorkingSetBytes()));
    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s\n", "PMem Peak", mbBuf);
    stream->SetRZCharStr(lineBuf);

    FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), static_cast<int32_t>(memStatus.dwAvailPhys));
    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s\n", "PMem Remaining", mbBuf);
    stream->SetRZCharStr(lineBuf);

    FormatUnsignedMegabytes32(mbBuf, sizeof(mbBuf), static_cast<int32_t>(memStatus.dwTotalPhys));
    std::snprintf(lineBuf, sizeof(lineBuf), "%-20.20s %s\n", "PMem Total", mbBuf);
    stream->SetRZCharStr(lineBuf);
}

void MemoryReportWriter::WriteCallstackSymbols(cRZOFStream *stream, const CallstackRecord *record, bool includeSource)
{
    mFormatter.FormatStackBlocks(record->mStack.mFrames, record->mStack.mFrameCount, includeSource ? 1u : 0u, true);
    stream->SetRZCharStr(mFormatter.mScratch[5].mString.c_str());
    stream->SetRZCharStr("\n");
    stream->SetRZCharStr(mFormatter.mScratch[6].mString.c_str());
    stream->SetRZCharStr("\n");
    if (includeSource) {
        stream->SetRZCharStr(mFormatter.mScratch[7].mString.c_str());
        stream->SetRZCharStr("\n");
    }
}

void MemoryReportWriter::WriteCallstackStats(cRZOFStream *stream, const CallstackRecord *record, uint32_t mode)
{
    cRZString summary;
    char mbBuf[4096];
    char lineBuf[4096];
    lineBuf[0] = '\0';

    const MemoryReportHeap *heap = record->mHeap;
    const CallstackStats *stats = nullptr;

    if (mode == kFlagCurrentAllocBytes || mode == kFlagCabDelta || mode == kFlagCacDelta) {
        stats = (mode == kFlagCurrentAllocBytes) ? &record->mCurrent : &record->mDelta;
        const HeapStats &hStats = (mode == kFlagCurrentAllocBytes) ? heap->mCurrent : heap->mDelta;
        const int32_t heapBytes = (hStats.mAllocCount - hStats.mFreeCount) * kPerAllocOverheadBytes + hStats.mCurrentBytes;
        const int32_t csBytes = (stats->mAllocCount - stats->mFreeCount) * kPerAllocOverheadBytes + stats->mCurrentBytes;
        FormatSignedMegabytes32(mbBuf, 80, csBytes);
        const int32_t pct = ComputePercent(csBytes, heapBytes);
        std::snprintf(lineBuf, sizeof(lineBuf), "%s bytes (%d%% of total, %d allocations) allocated here:", mbBuf, pct,
                      stats->mAllocCount - stats->mFreeCount);
        stats->FormatSummary(&summary);
    } else if (mode == kFlagTab || mode == kFlagTabDelta || mode == kFlagTacDelta) {
        stats = (mode == kFlagTab) ? &record->mCurrent : &record->mDelta;
        const HeapStats &hStats = (mode == kFlagTab) ? heap->mCurrent : heap->mDelta;
        const int32_t pct = ComputePercent(stats->mTotalAllocBytes, hStats.mTotalAllocBytes);
        FormatSignedMegabytes64(mbBuf, 80, stats->mTotalAllocBytes);
        std::snprintf(lineBuf, sizeof(lineBuf), "%s bytes (%d%% of total, %d allocations) allocated here:", mbBuf, pct,
                      stats->mAllocCount);
        stats->FormatSummary(&summary);
    }

    stream->SetRZCharStr(lineBuf);
    stream->SetRZCharStr("\n");
    stream->SetGZStr(&summary);
    stream->SetRZCharStr("\n");
}

void MemoryReportWriter::WriteCallstackList(cRZOFStream *stream, const CallstackList *list, uint32_t mode,
                                            bool detailed)
{
    int32_t entryIdx = 0;
    for (const CallstackRecord *rec : *list) {
        const int32_t currentIdx = entryIdx;
        ++entryIdx;
        if (currentIdx > static_cast<int32_t>(mMaxEntries)) {
            return;
        }

        switch (mode) {
        case kFlagCurrentAllocBytes: {
            const int32_t bytes =
                (rec->mCurrent.mAllocCount - rec->mCurrent.mFreeCount) * kPerAllocOverheadBytes + rec->mCurrent.mCurrentBytes;
            if (bytes < static_cast<int32_t>(mMinBytes)) {
                return;
            }
            break;
        }
        case kFlagTab: {
            if (rec->mCurrent.mTotalAllocBytes < static_cast<int64_t>(static_cast<int32_t>(mMinBytes))) {
                return;
            }
            break;
        }
        case kFlagCabDelta: {
            const int32_t bytes =
                (rec->mDelta.mAllocCount - rec->mDelta.mFreeCount) * kPerAllocOverheadBytes + rec->mDelta.mCurrentBytes;
            if (bytes < static_cast<int32_t>(mMinBytes)) {
                return;
            }
            break;
        }
        case kFlagTabDelta: {
            if (rec->mDelta.mTotalAllocBytes < static_cast<int64_t>(static_cast<int32_t>(mMinBytes))) {
                return;
            }
            break;
        }
        case kFlagCacDelta: {
            const int32_t allocs = rec->mDelta.mAllocCount - rec->mDelta.mFreeCount;
            if (allocs < static_cast<int32_t>(mMinAllocs)) {
                return;
            }
            break;
        }
        case kFlagTacDelta: {
            if (rec->mDelta.mAllocCount < static_cast<int32_t>(mMinAllocs)) {
                return;
            }
            break;
        }
        default:
            break;
        }

        if (detailed) {
            stream->SetRZCharStr(mSeparator);
        }
        const MemoryReportHeap *heap = rec->mHeap;
        stream->SetRZCharStr(" #");
        stream->SetSint32(entryIdx);
        stream->SetRZCharStr(" ");
        stream->SetRZCharStr(heap->mName);
        WriteCallstackStats(stream, rec, mode);
        if (detailed) {
            stream->SetRZCharStr("\n");
            const bool includeSource = (mIncludeDetails != 0) && heap->mTrackDetails;
            WriteCallstackSymbols(stream, rec, includeSource);
        }
    }
}

void MemoryReportWriter::WriteHeapCallstackReport(cRZOFStream *summaryStream, const cRZFileName *baseFile,
                                                  MemoryReportHeap *heap, CallstackList *list, uint32_t mode,
                                                  bool isApp, const std::vector<cRZString> *)
{
    alignas(cRZFileName) uint8_t fileStorage[sizeof(cRZFileName)];
    cRZFileName *outFile = cRZMemoryReport::CopyFileName(reinterpret_cast<cRZFileName *>(fileStorage), baseFile);

    cRZString fileName;
    fileName.mString = outFile->mName.mString + "_" + heap->mName + "_";
    if (isApp) {
        fileName.mString.append("App_", 4);
    }
    switch (mode) {
    case kFlagCurrentAllocBytes:
        fileName.mString.append("CurrentAllocBytes");
        break;
    case kFlagTab:
        fileName.mString.append("TotalAllocBytes");
        break;
    case kFlagCabDelta:
        fileName.mString.append("CurrentAllocByteDeltas");
        break;
    case kFlagTabDelta:
        fileName.mString.append("TotalAllocByteDeltas");
        break;
    case kFlagCacDelta:
        fileName.mString.append("CurrentAllocCountDeltas");
        break;
    case kFlagTacDelta:
        fileName.mString.append("TotalAllocCountDeltas");
        break;
    default:
        break;
    }

    outFile->SetName(&fileName, false);
    alignas(cRZString) uint8_t fullPathStorage[sizeof(cRZString)];
    cRZString *fullPath = outFile->GetFullPath(reinterpret_cast<cRZString *>(fullPathStorage));
    cRZOFStream detailStream(*fullPath, false, 0, false, false);
    fullPath->~cRZString();

    heap->SortCallstacks(list, mode);

    detailStream.SetRZCharStr("Module: ");
    detailStream.SetRZCharStr(heap->mName);
    detailStream.SetRZCharStr("\n");
    detailStream.SetRZCharStr(mSeparator);
    WriteCallstackList(&detailStream, list, mode, false);
    WriteCallstackList(&detailStream, list, mode, true);

    if (mode == kFlagCurrentAllocBytes && static_cast<int32_t>(mMaxEntries) > 0) {
        summaryStream->SetRZCharStr("Module: ");
        summaryStream->SetRZCharStr(heap->mName);
        summaryStream->SetRZCharStr("\n");
        summaryStream->SetRZCharStr(mSeparator);
        WriteCallstackList(summaryStream, list, kFlagCurrentAllocBytes, false);
    }

    outFile->~cRZFileName();
}

void MemoryReportWriter::WriteAppCallstackReport(cRZOFStream *summaryStream, const cRZFileName *baseFile,
                                                 CallstackList scratchByVal, uint32_t mode,
                                                 const std::vector<cRZString> *filters)
{
    // `top` holds CallstackRecord* pointers into each heap's std::list<CallstackRecord>, which stay valid across ops.
    CallstackList top;
    const uint32_t maxEntries = mMaxEntries;
    const size_t reserveCount =
        (maxEntries <= ((std::numeric_limits<size_t>::max)() / 2)) ? (static_cast<size_t>(maxEntries) * 2) : maxEntries;
    top.reserve(reserveCount);
    scratchByVal.clear();

    const auto &heaps = RegisteredHeaps();
    for (MemoryReportHeap *heap : heaps) {
        if (heap->mTrackCallstacks) {
            heap->CollectCallstacks(&scratchByVal);
            heap->SortCallstacks(&scratchByVal, mode);
            int32_t count = 0;
            for (CallstackRecord *rec : scratchByVal) {
                if (count > static_cast<int32_t>(maxEntries)) {
                    break;
                }
                top.push_back(rec);
                ++count;
            }
            heap->SortCallstacks(&top, mode);
            if (top.size() > maxEntries) {
                top.resize(maxEntries);
            }
        }
    }

    // ORIGINAL-BUG: 0xc6ad49: indexes heaps[0] unconditionally even if RegisteredHeaps() is empty.
    WriteHeapCallstackReport(summaryStream, baseFile, heaps[0], &top, mode, true, filters);
}

void MemoryReportWriter::WriteDetailedReports(cRZOFStream *stream, const cRZFileName *baseFile, uint32_t reportFlags,
                                              const std::vector<cRZString> *filterNames)
{
    if (reportFlags == 0) {
        return;
    }

    CallstackList collected;
    CallstackList filtered;
    CallstackList *activeList = &collected;

    const auto &heaps = RegisteredHeaps();
    for (MemoryReportHeap *heap : heaps) {
        if ((reportFlags & kFlagObjects) != 0) {
            // ORIGINAL-BUG: 0xc6ba27: dereferences heap->mObjectDumper without a null check when kFlagObjects is set.
            heap->mObjectDumper->DumpObjects();
        }
        if (heap->mTrackCallstacks) {
            heap->CollectCallstacks(&collected);
            if (!filterNames->empty()) {
                const bool includeSource = (mIncludeDetails != 0) && heap->mTrackDetails;
                heap->FilterCallstacks(&filtered, &mFormatter, filterNames, includeSource);
                activeList = &filtered;
            }
            if ((reportFlags & kFlagCurrentAllocBytes) != 0) {
                WriteHeapCallstackReport(stream, baseFile, heap, activeList, kFlagCurrentAllocBytes, false, filterNames);
            }
            if ((reportFlags & kFlagTab) != 0) {
                WriteHeapCallstackReport(stream, baseFile, heap, activeList, kFlagTab, false, filterNames);
            }
            if ((reportFlags & kFlagCabDelta) != 0) {
                WriteHeapCallstackReport(stream, baseFile, heap, activeList, kFlagCabDelta, false, filterNames);
            }
            if ((reportFlags & kFlagTabDelta) != 0) {
                WriteHeapCallstackReport(stream, baseFile, heap, activeList, kFlagTabDelta, false, filterNames);
            }
            if ((reportFlags & kFlagCacDelta) != 0) {
                WriteHeapCallstackReport(stream, baseFile, heap, activeList, kFlagCacDelta, false, filterNames);
            }
            if ((reportFlags & kFlagTacDelta) != 0) {
                WriteHeapCallstackReport(stream, baseFile, heap, activeList, kFlagTacDelta, false, filterNames);
            }
        }
    }

    if ((reportFlags & kFlagAppCab) != 0) {
        WriteAppCallstackReport(stream, baseFile, collected, kFlagCurrentAllocBytes, filterNames);
    }
    if ((reportFlags & kFlagAppTab) != 0) {
        WriteAppCallstackReport(stream, baseFile, collected, kFlagTab, filterNames);
    }
    if ((reportFlags & kFlagAppCabDelta) != 0) {
        WriteAppCallstackReport(stream, baseFile, collected, kFlagCabDelta, filterNames);
    }
    if ((reportFlags & kFlagAppTabDelta) != 0) {
        WriteAppCallstackReport(stream, baseFile, collected, kFlagTabDelta, filterNames);
    }
    if ((reportFlags & kFlagAppCacDelta) != 0) {
        WriteAppCallstackReport(stream, baseFile, collected, kFlagCacDelta, filterNames);
    }
    if ((reportFlags & kFlagAppTacDelta) != 0) {
        WriteAppCallstackReport(stream, baseFile, collected, kFlagTacDelta, filterNames);
    }
}

void MemoryReportWriter::Write(const cRZFileName *baseFile, ExternalHeapEntry *extras, int32_t extraCount,
                               uint32_t reportFlags, const std::vector<cRZString> *filterNames)
{
    ++mReportIndex;
    mReportFlags = reportFlags;

    alignas(cRZFileName) uint8_t fileStorage[sizeof(cRZFileName)];
    cRZFileName *outFile = cRZMemoryReport::CopyFileName(reinterpret_cast<cRZFileName *>(fileStorage), baseFile);

    cRZString name;
    name.Sprintf("%s%d", "MemoryReport", static_cast<int32_t>(mReportIndex));
    outFile->SetName(&name, false);

    cRZString ext(".txt");
    outFile->SetExtension(&ext, false);

    alignas(cRZString) uint8_t fullPathStorage[sizeof(cRZString)];
    cRZString *fullPath = outFile->GetFullPath(reinterpret_cast<cRZString *>(fullPathStorage));
    cRZOFStream stream(*fullPath, false, 0, false, false);
    fullPath->~cRZString();

    stream.SetRZCharStr(mSeparator);
    stream.SetRZCharStr("APP\n");
    stream.SetRZCharStr(mSeparator);

    WriteHeapSummary(&stream, extras, extraCount);

    stream.SetRZCharStr(mSeparator);

    WriteMachineMemory(&stream);
    WriteDetailedReports(&stream, outFile, reportFlags, filterNames);

    stream.Flush();
    outFile->~cRZFileName();
}

cRZMemoryReport::cRZMemoryReport() : mInReport(false), mEnabled(1), mFilterGeneration(0)
{
    // The original tests operator new's result before constructing (a null pointer is stored then); its operator new
    // throws instead of returning null, as ours does.
    ReportCount() = new CountFromOne;
    LoadGlobalDbgHelp();
    ConstructedReport() = this;
}

cRZMemoryReport::~cRZMemoryReport()
{
    // ORIGINAL-BUG: 0xc69888: destroys heap objects without clearing RegisteredHeaps(), leaving dangling pointers.
    auto &heaps = RegisteredHeaps();
    for (MemoryReportHeap *heap : heaps) {
        if (heap != nullptr) {
            heap->~MemoryReportHeap();
            ::operator delete(heap, sizeof(MemoryReportHeap));
        }
    }
}

void cRZMemoryReport::RegisterHeap(const char *name, uint32_t *outHeapId, bool trackCallstacks, bool trackDetails,
                                   uint32_t initialBuckets, MemoryReportObjectDumper *objectDumper)
{
    auto &heaps = RegisteredHeaps();
    if (heaps.capacity() < kInitialHeapCapacity) {
        heaps.reserve(kInitialHeapCapacity);
    }
    const uint32_t index = static_cast<uint32_t>(heaps.size());
    *outHeapId = index;

    void *raw = ::operator new(sizeof(MemoryReportHeap));
    MemoryReportHeap *heap =
        ::new (raw) MemoryReportHeap(index, name, trackCallstacks, trackDetails, initialBuckets, objectDumper);
    heaps.push_back(heap);

    rz::cRZProcessMemoryInfo memInfo;
    const uint32_t pagefile = memInfo.PagefileBytes();
    const uint32_t tracked = TotalTrackedBytes();
    heap->mCurrent.mOverheadBytes += static_cast<int32_t>(pagefile - tracked);
}

void cRZMemoryReport::RecordAlloc(int32_t heapId, uint32_t size, void *ptr)
{
    auto &heaps = RegisteredHeaps();
    heaps[static_cast<size_t>(heapId)]->RecordAlloc(ptr, size, ReportCount());
}

void cRZMemoryReport::RecordFree(int32_t heapId, uint32_t size, void *ptr)
{
    auto &heaps = RegisteredHeaps();
    heaps[static_cast<size_t>(heapId)]->RecordFree(ptr, size);
}

uint32_t cRZMemoryReport::ParseReportFlags(const char *spec)
{
    // Deviation (guarded ORIGINAL-BUG 0xc6a58e): original constructs std::string from spec without checking for null
    // (UB); ours returns 0 on nullptr.
    if (spec == nullptr) {
        return 0;
    }

    uint32_t flags = 0;
    const char *p = spec;
    cRZString token;
    while (*p != '\0') {
        while (*p == ';') {
            ++p;
        }
        if (*p == '\0') {
            break;
        }
        const char *start = p;
        while (*p != '\0' && *p != ';') {
            ++p;
        }
        token.mString.assign(start, static_cast<size_t>(p - start));

        if (token.IsEqual("CAB", false)) {
            flags |= kFlagCurrentAllocBytes;
        } else if (token.IsEqual("TAB", false)) {
            flags |= kFlagTab;
        } else if (token.IsEqual("CABD", false)) {
            flags |= kFlagCabDelta;
        } else if (token.IsEqual("TABD", false)) {
            flags |= kFlagTabDelta;
        } else if (token.IsEqual("CACD", false)) {
            flags |= kFlagCacDelta;
        } else if (token.IsEqual("TACD", false)) {
            flags |= kFlagTacDelta;
        }

        if (token.IsEqual("AppCAB", false)) {
            flags |= kFlagAppCab;
        } else if (token.IsEqual("AppTAB", false)) {
            flags |= kFlagAppTab;
        } else if (token.IsEqual("AppCABD", false)) {
            flags |= kFlagAppCabDelta;
        } else if (token.IsEqual("AppTABD", false)) {
            flags |= kFlagAppTabDelta;
        } else if (token.IsEqual("AppCACD", false)) {
            flags |= kFlagAppCacDelta;
        } else if (token.IsEqual("AppTACD", false)) {
            flags |= kFlagAppTacDelta;
        } else if (token.IsEqual("ALL", false)) {
            flags |= kFlagAll;
        } else if (token.IsEqual("AppALL", false)) {
            flags |= kFlagAppAll;
        } else if (token.IsEqual("Objects", false)) {
            flags |= kFlagObjects;
        } else if (token.IsEqual("NONE", false)) {
            flags = 0;
        }
    }
    return flags;
}

void cRZMemoryReport::WriteReport(cRZFileName *outputFile, uint32_t reportFlags,
                                  const std::vector<cRZString> *filterNames, uint32_t minBytes, uint32_t minAllocs,
                                  uint32_t maxEntries, bool includeDetails, ExternalHeapEntry *extras,
                                  int32_t extraCount)
{
    // Original checks the global ConstructedReport() singleton's enabled state rather than `this`.
    if (!ConstructedReport()->IsEnabled()) {
        return;
    }
    if (mInReport) {
        return;
    }
    mInReport = true;

    alignas(cRZString) uint8_t fullPathStorage[sizeof(cRZString)];
    cRZString *fullPath = outputFile->GetFullPath(reinterpret_cast<cRZString *>(fullPathStorage));
    DirectoryScan scan(fullPath, false, false, false);
    fullPath->~cRZString();

    cRZString dirPath(scan.mDirectory, 0, kNpos);
    if (folders::EnsureDirectory(&dirPath) != 0) {
        auto &heaps = RegisteredHeaps();
        for (MemoryReportHeap *heap : heaps) {
            heap->UpdateSnapshot(true);
        }

        if (GlobalReportWriterGuard() == 0) {
            ::new (&GlobalReportWriter()) MemoryReportWriter();
            GlobalReportWriterGuard() = 1;
        }
        auto &writer = GlobalReportWriter();
        writer.mMinBytes = minBytes;
        writer.mMinAllocs = minAllocs;
        writer.mMaxEntries = maxEntries;
        writer.mIncludeDetails = includeDetails ? 1u : 0u;

        if (!filterNames->empty()) {
            bool changed = filterNames->size() != mFilterNames.size();
            if (!changed) {
                for (size_t i = 0; i < filterNames->size(); ++i) {
                    cRZString lower((*filterNames)[i], 0, kNpos);
                    rzstring::LowerCase(lower);
                    if (lower.mString != mFilterNames[i].mString) {
                        changed = true;
                        break;
                    }
                }
            }
            if (changed) {
                mFilterNames.resize(filterNames->size());
                for (size_t i = 0; i < filterNames->size(); ++i) {
                    mFilterNames[i].mString.assign((*filterNames)[i].mString);
                    rzstring::LowerCase(mFilterNames[i]);
                }
                ++mFilterGeneration;
            }
        }

        writer.Write(outputFile, extras, extraCount, reportFlags, &mFilterNames);

        for (MemoryReportHeap *heap : heaps) {
            heap->UpdateSnapshot(false);
        }
    }

    mInReport = false;
}

bool cRZMemoryReport::IsEnabled() const { return mEnabled != 0; }

bool cRZMemoryReport::IsReporting() const { return mInReport; }

void cRZMemoryReport::Disable() { mEnabled = 0; }

void cRZMemoryReport::DumpCallstack(cIGZString *out, uint32_t skipFrames, uint32_t maxFrames, uint32_t flags)
{
    SymbolFormatter formatter(ReportCount());
    CapturedStack stack;
    stack.Capture(ReportCount(), skipFrames, maxFrames);
    out->Erase(0, kNpos);
    formatter.FormatFrames(stack.mFrames, stack.mFrameCount, flags, out);
}

uint32_t __cdecl cRZMemoryReport::TotalTrackedBytes()
{
    uint32_t total = 0;
    for (const MemoryReportHeap *heap : RegisteredHeaps()) {
        total += static_cast<uint32_t>((heap->mCurrent.mAllocCount - heap->mCurrent.mFreeCount) *
                                           kPerAllocOverheadBytes +
                                       heap->mCurrent.mOverheadBytes + heap->mCurrent.mCurrentBytes);
    }
    return total;
}

cRZFileName *cRZMemoryReport::CopyFileName(cRZFileName *dst, const cRZFileName *src)
{
    ::new (&dst->mDrive) cRZString(src->mDrive, 0, kNpos);
    ::new (&dst->mDir) cRZString(src->mDir, 0, kNpos);
    ::new (&dst->mName) cRZString(src->mName, 0, kNpos);
    ::new (&dst->mExt) cRZString(src->mExt, 0, kNpos);
    ::new (&dst->mFull) cRZString(src->mFull, 0, kNpos);
    return dst;
}

uint8_t __cdecl LoadGlobalDbgHelp() { return GlobalDbgHelp().Load(); }

// -----------------------------------------------------------------------------
// Hook adapters
// -----------------------------------------------------------------------------

cRZMemoryHook *__fastcall cRZMemoryReportAdapters::ConstructHook(void *memory, void *, const char *name)
{
    return ::new (memory) cRZMemoryHook(name);
}

cRZMemoryReport *__fastcall cRZMemoryReportAdapters::ConstructReport(void *memory, void *)
{
    return ::new (memory) cRZMemoryReport;
}

void __fastcall cRZMemoryReportAdapters::DestructReport(cRZMemoryReport *self, void *)
{
    self->cRZMemoryReport::~cRZMemoryReport();
}

cRZMemoryReport *__fastcall cRZMemoryReportAdapters::DeletingDestructReport(cRZMemoryReport *self, void *,
                                                                            uint32_t flags)
{
    self->cRZMemoryReport::~cRZMemoryReport();
    if ((flags & 1u) != 0) {
        ::operator delete(self, sizeof(cRZMemoryReport));
    }
    return self;
}

CountFromOne *__fastcall cRZMemoryReportAdapters::ConstructCount(void *memory, void *)
{
    return ::new (memory) CountFromOne;
}

uint32_t __fastcall cRZMemoryReportAdapters::CaptureCurrentStack(CountFromOne *self, void *, uint32_t *outFrames,
                                                                 uint32_t maxFrames)
{
    return self->CaptureCurrentStack(outFrames, maxFrames);
}

void __fastcall cRZMemoryReportAdapters::WalkStackFrames(CountFromOne *self, void *, _CONTEXT *context,
                                                         uint32_t *outFrames, uint32_t *inOutCount, void *process,
                                                         void *thread)
{
    self->WalkStackFrames(context, outFrames, inOutCount, process, thread);
}

void __fastcall cRZMemoryReportAdapters::FormatAddress(CountFromOne *self, void *, cRZString *out,
                                                       const uint32_t *address, uint32_t includeSource)
{
    self->FormatAddress(out, address, includeSource);
}

void __fastcall cRZMemoryReportAdapters::RegisterHeap(cRZMemoryReport *self, void *, const char *name,
                                                      uint32_t *outHeapId, bool trackCallstacks, bool trackDetails,
                                                      uint32_t initialBuckets, MemoryReportObjectDumper *objectDumper)
{
    self->cRZMemoryReport::RegisterHeap(name, outHeapId, trackCallstacks, trackDetails, initialBuckets, objectDumper);
}

void __fastcall cRZMemoryReportAdapters::RecordAlloc(cRZMemoryReport *self, void *, int32_t heapId, uint32_t size,
                                                     void *ptr)
{
    self->cRZMemoryReport::RecordAlloc(heapId, size, ptr);
}

void __fastcall cRZMemoryReportAdapters::RecordFree(cRZMemoryReport *self, void *, int32_t heapId, uint32_t size,
                                                    void *ptr)
{
    self->cRZMemoryReport::RecordFree(heapId, size, ptr);
}

uint32_t __fastcall cRZMemoryReportAdapters::ParseReportFlags(cRZMemoryReport *self, void *, const char *spec)
{
    return self->cRZMemoryReport::ParseReportFlags(spec);
}

void __fastcall cRZMemoryReportAdapters::WriteReport(cRZMemoryReport *self, void *, cRZFileName *outputFile,
                                                     uint32_t reportFlags, const std::vector<cRZString> *filterNames,
                                                     uint32_t minBytes, uint32_t minAllocs, uint32_t maxEntries,
                                                     bool includeDetails, ExternalHeapEntry *extras, int32_t extraCount)
{
    self->cRZMemoryReport::WriteReport(outputFile, reportFlags, filterNames, minBytes, minAllocs, maxEntries,
                                       includeDetails, extras, extraCount);
}

void __fastcall cRZMemoryReportAdapters::DumpCallstack(cRZMemoryReport *self, void *, cIGZString *out,
                                                       uint32_t skipFrames, uint32_t maxFrames, uint32_t flags)
{
    self->cRZMemoryReport::DumpCallstack(out, skipFrames, maxFrames, flags);
}

CallstackStats *__fastcall cRZMemoryReportAdapters::ConstructCallstackStats(void *memory, void *)
{
    return ::new (memory) CallstackStats();
}

CallstackRecord *__fastcall cRZMemoryReportAdapters::ConstructCallstackRecord(void *memory, void *)
{
    return ::new (memory) CallstackRecord();
}

CallstackCache *__fastcall cRZMemoryReportAdapters::ConstructCallstackCache(void *memory, void *, uint32_t capacity)
{
    return ::new (memory) CallstackCache(capacity);
}

CallstackRecord *__fastcall cRZMemoryReportAdapters::CacheFind(const CallstackCache *self, void *,
                                                               const CapturedStack *stack)
{
    return self->Find(stack);
}

void __fastcall cRZMemoryReportAdapters::CacheInsert(CallstackCache *self, void *, const CapturedStack *stack,
                                                     CallstackRecord *record)
{
    self->Insert(stack, record);
}

void __fastcall cRZMemoryReportAdapters::HeapStatsRecordAlloc(HeapStats *self, void *, int32_t peakCandidate,
                                                              uint32_t size)
{
    self->RecordAlloc(peakCandidate, size);
}

void __fastcall cRZMemoryReportAdapters::CallstackStatsRecordAlloc(CallstackStats *self, void *, int32_t allocId,
                                                                   uint32_t size)
{
    self->RecordAlloc(allocId, size);
}

void __fastcall cRZMemoryReportAdapters::ComputeCallstackDelta(CallstackStats *self, void *,
                                                               const CallstackStats *current)
{
    self->ComputeDelta(current);
}

void __fastcall cRZMemoryReportAdapters::AccumulateCallstackStats(CallstackStats *self, void *,
                                                                  const CallstackStats *other)
{
    self->Accumulate(other);
}

void __fastcall cRZMemoryReportAdapters::FormatCallstackSummary(const CallstackStats *self, void *, cIGZString *out)
{
    self->FormatSummary(out);
}

void __fastcall cRZMemoryReportAdapters::ComputeHeapDelta(HeapStats *self, void *, const HeapStats *current)
{
    self->ComputeDelta(current);
}

void __fastcall cRZMemoryReportAdapters::PushStackFrame(CapturedStack *self, void *, const uint32_t *frame)
{
    self->PushFrame(frame);
}

MemoryReportHeap *__fastcall cRZMemoryReportAdapters::ConstructHeap(void *memory, void *, uint32_t index,
                                                                    const char *name, bool trackCallstacks,
                                                                    bool trackDetails, uint32_t initialBuckets,
                                                                    MemoryReportObjectDumper *objectDumper)
{
    return ::new (memory) MemoryReportHeap(index, name, trackCallstacks, trackDetails, initialBuckets, objectDumper);
}

void __fastcall cRZMemoryReportAdapters::DestructHeap(MemoryReportHeap *self, void *)
{
    self->~MemoryReportHeap();
}

void __fastcall cRZMemoryReportAdapters::HeapRecordAlloc(MemoryReportHeap *self, void *, void *ptr, uint32_t size,
                                                         CountFromOne *walker)
{
    self->RecordAlloc(ptr, size, walker);
}

void __fastcall cRZMemoryReportAdapters::HeapRecordFree(MemoryReportHeap *self, void *, void *ptr, uint32_t size)
{
    self->RecordFree(ptr, size);
}

void __fastcall cRZMemoryReportAdapters::HeapCollectCallstacks(MemoryReportHeap *self, void *, CallstackList *out)
{
    self->CollectCallstacks(out);
}

void __fastcall cRZMemoryReportAdapters::HeapSortCallstacks(MemoryReportHeap *self, void *, CallstackList *list,
                                                            uint32_t mode)
{
    self->SortCallstacks(list, mode);
}

void __fastcall cRZMemoryReportAdapters::HeapFilterCallstacks(MemoryReportHeap *self, void *, CallstackList *out,
                                                              SymbolFormatter *formatter,
                                                              const std::vector<cRZString> *filters, bool includeSource)
{
    self->FilterCallstacks(out, formatter, filters, includeSource);
}

void __fastcall cRZMemoryReportAdapters::UpdateHeapSnapshot(MemoryReportHeap *self, void *, bool computeDelta)
{
    self->UpdateSnapshot(computeDelta);
}

SymbolFormatter *__fastcall cRZMemoryReportAdapters::ConstructFormatter(void *memory, void *, CountFromOne *walker)
{
    return ::new (memory) SymbolFormatter(walker);
}

void __fastcall cRZMemoryReportAdapters::DestructFormatter(SymbolFormatter *self, void *)
{
    self->~SymbolFormatter();
}

void __fastcall cRZMemoryReportAdapters::FormatSingleFrame(SymbolFormatter *self, void *, const uint32_t *frame,
                                                           uint32_t includeSource)
{
    self->FormatSingleFrame(frame, includeSource);
}

void __fastcall cRZMemoryReportAdapters::FormatStackBlocks(SymbolFormatter *self, void *, const uint32_t *frames,
                                                           uint32_t count, uint32_t includeSource, bool numbered)
{
    self->FormatStackBlocks(frames, count, includeSource, numbered);
}

void __fastcall cRZMemoryReportAdapters::FormatFrames(SymbolFormatter *self, void *, const uint32_t *frames,
                                                      uint32_t count, uint32_t flags, cIGZString *out)
{
    self->FormatFrames(frames, count, flags, out);
}

MemoryReportWriter *__fastcall cRZMemoryReportAdapters::ConstructWriter(void *memory, void *)
{
    return ::new (memory) MemoryReportWriter();
}

void __fastcall cRZMemoryReportAdapters::FormatSignedMegabytes32(MemoryReportWriter *self, void *, char *buf,
                                                                 size_t size, int32_t bytes)
{
    self->FormatSignedMegabytes32(buf, size, bytes);
}

void __fastcall cRZMemoryReportAdapters::FormatSignedMegabytes64(MemoryReportWriter *self, void *, char *buf,
                                                                 size_t size, int64_t bytes)
{
    self->FormatSignedMegabytes64(buf, size, bytes);
}

void __fastcall cRZMemoryReportAdapters::FormatUnsignedMegabytes32(MemoryReportWriter *self, void *, char *buf,
                                                                   size_t size, int32_t bytes)
{
    self->FormatUnsignedMegabytes32(buf, size, bytes);
}

int32_t __fastcall cRZMemoryReportAdapters::TotalTrackerOverheadBytes(MemoryReportWriter *self, void *)
{
    return self->TotalTrackerOverheadBytes();
}

uint32_t __fastcall cRZMemoryReportAdapters::EnsureModuleSizes(MemoryReportWriter *self, void *)
{
    return self->EnsureModuleSizes();
}

void __fastcall cRZMemoryReportAdapters::WriteHeapSummary(MemoryReportWriter *self, void *, cRZOFStream *stream,
                                                          ExternalHeapEntry *extras, int32_t extraCount)
{
    self->WriteHeapSummary(stream, extras, extraCount);
}

void __fastcall cRZMemoryReportAdapters::WriteMachineMemory(MemoryReportWriter *self, void *, cRZOFStream *stream)
{
    self->WriteMachineMemory(stream);
}

void __fastcall cRZMemoryReportAdapters::WriteCallstackSymbols(MemoryReportWriter *self, void *, cRZOFStream *stream,
                                                               const CallstackRecord *record, bool includeSource)
{
    self->WriteCallstackSymbols(stream, record, includeSource);
}

void __fastcall cRZMemoryReportAdapters::WriteCallstackStats(MemoryReportWriter *self, void *, cRZOFStream *stream,
                                                             const CallstackRecord *record, uint32_t mode)
{
    self->WriteCallstackStats(stream, record, mode);
}

void __fastcall cRZMemoryReportAdapters::WriteCallstackList(MemoryReportWriter *self, void *, cRZOFStream *stream,
                                                            const CallstackList *list, uint32_t mode, bool detailed)
{
    self->WriteCallstackList(stream, list, mode, detailed);
}

void __fastcall cRZMemoryReportAdapters::WriteHeapCallstackReport(MemoryReportWriter *self, void *,
                                                                  cRZOFStream *summaryStream,
                                                                  const cRZFileName *baseFile, MemoryReportHeap *heap,
                                                                  CallstackList *list, uint32_t mode, bool isApp,
                                                                  const std::vector<cRZString> *filters)
{
    self->WriteHeapCallstackReport(summaryStream, baseFile, heap, list, mode, isApp, filters);
}

void __fastcall cRZMemoryReportAdapters::WriteAppCallstackReport(MemoryReportWriter *self, void *,
                                                                 cRZOFStream *summaryStream,
                                                                 const cRZFileName *baseFile,
                                                                 CallstackList scratchByVal, uint32_t mode,
                                                                 const std::vector<cRZString> *filters)
{
    self->WriteAppCallstackReport(summaryStream, baseFile, std::move(scratchByVal), mode, filters);
}

void __fastcall cRZMemoryReportAdapters::WriteDetailedReports(MemoryReportWriter *self, void *, cRZOFStream *stream,
                                                              const cRZFileName *baseFile, uint32_t reportFlags,
                                                              const std::vector<cRZString> *filterNames)
{
    self->WriteDetailedReports(stream, baseFile, reportFlags, filterNames);
}

void __fastcall cRZMemoryReportAdapters::WriteWriter(MemoryReportWriter *self, void *, const cRZFileName *baseFile,
                                                     ExternalHeapEntry *extras, int32_t extraCount,
                                                     uint32_t reportFlags, const std::vector<cRZString> *filterNames)
{
    self->Write(baseFile, extras, extraCount, reportFlags, filterNames);
}

cRZFileName *__fastcall cRZMemoryReportAdapters::CopyFileName(void *dst, void *, const cRZFileName *src)
{
    return cRZMemoryReport::CopyFileName(static_cast<cRZFileName *>(dst), src);
}

void __fastcall cRZMemoryReportAdapters::CaptureStack(CapturedStack *self, void *, CountFromOne *walker,
                                                      uint32_t skipFrames, uint32_t maxFrames)
{
    self->Capture(walker, skipFrames, maxFrames);
}
