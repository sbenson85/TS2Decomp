// nGZLog::cService's write path, output thread and destructor, with the helpers they use (lane LZ, F4b).
#include "rz/nGZLog.h"

#include "app/AppDebugger.h"
#include "game/import_slots.h"
#include "gz/cIGZCriticalSection.h"
#include "gz/cIGZThreadSignal.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZStringSub.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <windows.h>

// cRZStdAdapter's table and constructor / destructor under C names (the header's externs).
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cRZStdAdapter_vftable=??_7cRZStdAdapter@nGZLog@@6B@")
#pragma comment(linker, "/alternatename:_nGZLog_cRZStdAdapter_Constructor=??0cRZStdAdapter@nGZLog@@QAE@IPBD@Z")
#pragma comment(linker, "/alternatename:_nGZLog_cRZStdAdapter_Destructor=??1cRZStdAdapter@nGZLog@@UAE@XZ")

namespace nGZLog {
namespace {

constexpr IatSlot kIatGetProcessTimes = &ts2_rva_d9a42c;
using GetProcessTimesFn = BOOL(WINAPI *)(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME, LPFILETIME);

constexpr uint32_t kTextBufferSize = 0x400;
constexpr int32_t kMaxTextSize = 100000;
constexpr uint32_t kLevelForTarget0 = 4;
constexpr uint32_t kLevelForOtherTargets = 2;
constexpr char kDateSeparator = '/';
constexpr char kClockSeparator = ':';
constexpr char kDot = '.';
constexpr uint32_t kWhole = 0xffffffffu;

// The service's locks and signal are called through their interfaces, as the original does (a reference, so the
// compiler cannot bind the call to the member's own type).
void Lock(cIGZCriticalSection &lock) { lock.Lock(); }
void Unlock(cIGZCriticalSection &lock) { lock.Unlock(); }
uint32_t Wait(cIGZThreadSignal &signal, uint32_t timeout) { return signal.Wait(timeout); }
void Reset(cIGZThreadSignal &signal) { signal.Reset(); }

// Replaces every `from` in `text` with `to`.
void ReplaceAll(std::string &text, char from, char to)
{
    for (uint32_t i = 0; i < text.size(); ++i)
        if (text[i] == from) text[i] = to;
}

// The write path's output step for one output, inside the original's catch(...) (built /EHa, so it also takes
// structured exceptions; here __except, in a function with nothing to unwind).
void OfferRecord(cIOutputBackEnd *output, cGZLogRecord *record, uint32_t time)
{
    __try {
        if (output->Accept(record)) {
            const uint32_t last = output->LastTime();
            record->mSinceLast = last != 0 ? static_cast<int32_t>(time - last) : 0;
            output->SetLastTime(time);
            output->Output(record);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// The output thread's step for one output, also inside catch(...).
void DeliverRecord(cIOutputBackEnd *output, cGZLogRecord *record)
{
    __try {
        if (output->Accept(record)) output->Output(record);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// A cRZString the substring helpers build in place (they construct `out` themselves); destroyed with the scope.
union StringResult {
    cRZString s;
    StringResult() {}
    ~StringResult() { s.Destruct(); }
};

} // namespace

// The body of the write path once the nesting count allows it.
void cService::WriteRecord(const char *file, uint32_t line, const char *group, int32_t level, const char *format,
                              va_list args, uint32_t threadId)
{
    const uint32_t number = ++mRecordNumber;
    char buffer[kTextBufferSize] = {};
    const char *text = args ? FormatText(buffer, kTextBufferSize, format, args) : format;
    mProcessInfo->Sample();
    const uint32_t cpuTime = mProcessInfo->CpuTime();
    const uint32_t frame = mFrame;
    const uint32_t time = mTimestamp->ElapsedMilliseconds();

    cGZLogRecord record;
    record.Set(level, group, text, threadId, static_cast<int32_t>(number), static_cast<int32_t>(time),
               static_cast<int32_t>(cpuTime), 0, static_cast<int32_t>(frame), file, static_cast<int32_t>(line));

    Lock(mOutputsLock);
    for (const auto &output : mOutputs) OfferRecord(output.Get(), &record, time);
    Unlock(mOutputsLock);

    if (text != buffer && text != format) std::free(const_cast<char *>(text));
    if (threadId == mThreadId) FlushOutputs();
}

// ---- helpers ----------------------------------------------------------------------------------------------------

void cLogTimestamp::CopyFrom(const cLogTimestamp *other)
{
    mTime = other->mTime;
    mElapsedLow = other->mElapsedLow;
    mStopwatch.SetCount(static_cast<int32_t>(mElapsedLow));
}

uint32_t cLogTimestamp::ElapsedMilliseconds()
{
    uint64_t elapsed = 0;
    mStopwatch.ElapsedAs64(&elapsed);
    return static_cast<uint32_t>(elapsed);
}

void cLogProcessInfo::Sample()
{
    if (!mHasProcessTimes) return;
    FILETIME creation, exit, kernel, user;
    ImportSlot<GetProcessTimesFn, kIatGetProcessTimes>()(static_cast<HANDLE>(mProcess), &creation, &exit, &kernel,
                                                         &user);
    mKernelTimeLow = kernel.dwLowDateTime;
    mKernelTimeHigh = kernel.dwHighDateTime;
    mUserTimeLow = user.dwLowDateTime;
    mUserTimeHigh = user.dwHighDateTime;
}


uint32_t cLogProcessInfo::CpuTime() const
{
    const uint64_t kernel = static_cast<uint64_t>(mKernelTimeHigh) << 32 | mKernelTimeLow;
    const uint64_t user = static_cast<uint64_t>(mUserTimeHigh) << 32 | mUserTimeLow;
    return static_cast<uint32_t>((kernel + user) / static_cast<uint64_t>(mScaled));
}

void cGZLogRecord::Set(int32_t level, const char *group, const char *message, uint32_t threadId, int32_t number,
                     int32_t time, int32_t cpuTime, int32_t extraNumber, int32_t frame, const char *file, int32_t line)
{
    mFrame = frame;
    mTime = time;
    mCpuTime = cpuTime;
    mExtraNumber = extraNumber;
    mLevel = level;
    mNumber = number;
    mMessage = message;
    mGroup = group;
    mUnidentified34.mString.clear();
    mUnidentified10.mString.clear();
    mFile = file;
    mLine = line;
    mThreadId = threadId;
}

char *__cdecl FormatText(char *buffer, uint32_t size, const char *format, va_list args)
{
    int32_t length = static_cast<int32_t>(size);
    int result = _vsnprintf(buffer, length, format, args);
    if (result >= length) {
        // Exactly `size` characters: printed again with room for the NUL.
        char *block = static_cast<char *>(std::malloc(length + 1));
        _vsnprintf(block, length + 1, format, args);
        return block;
    }
    char *text = buffer;
    char *block = nullptr;
    while (result < 0) {
        length *= 2;
        text = block;
        if (length >= kMaxTextSize) break; // ORIGINAL-BUG: returns the last, unterminated attempt
        std::free(block);
        block = static_cast<char *>(std::malloc(length));
        result = _vsnprintf(block, length, format, args);
        text = block;
    }
    return text;
}

void cService::ReturnRecord(cGZLogRecord *record)
{
    Lock(mPoolLock);
    mRecords.push_back(record);
    Unlock(mPoolLock);
}

// ---- cIService slots 23 and 28 --------------------------------------------------------------------------------

void cService::TimestampedName(cIGZString *name)
{
    cLogTimestamp stamp;
    stamp.CopyFrom(mTimestamp);
    LogString date;
    LogString clock;
    stamp.Update(static_cast<int32_t>(stamp.mElapsedLow));
    date.mString.append(stamp.mDate);
    stamp.Update(static_cast<int32_t>(stamp.mElapsedLow));
    clock.mString.append(stamp.mClock);
    ReplaceAll(date.mString, kDateSeparator, kDot);
    ReplaceAll(clock.mString, kClockSeparator, kDot);

    cRZString stem(*name);
    LogString extension;
    const uint32_t dot = static_cast<uint32_t>(stem.mString.rfind(kDot, kWhole));
    if (dot != kWhole) {
        if (dot < stem.Strlen()) {
            // From the dot on, counted with the argument's own length.
            StringResult piece;
            Sub(stem).Right(&piece.s, name->Strlen() - dot);
            extension.mString = piece.s.mString;
        }
        if (dot != 0) {
            // ORIGINAL-BUG: the stem stops one character short of the dot.
            StringResult piece;
            Sub(stem).Left(&piece.s, dot - 1);
            stem.mString = piece.s.mString;
        }
    }
    stem.mString.append(" ", 1);
    stem.mString.append(date.mString);
    stem.mString.append(" ", 1);
    stem.mString.append(clock.mString);
    stem.mString.append(".", 1);
    stem.mString.append(extension.mString);
    *name = *stem.AsInterface();
}

void cService::Write(const char *file, uint32_t line, const char *group, int32_t level, const char *format, va_list args)
{
    if (!IsServiceRunning()) return;
    if (mCollectGroups) {
        Lock(mNamesLock);
        {
            LogString key(group);
            mNames.insert(key);
        }
        Unlock(mNamesLock);
    }
    if (!Log(group, level)) return;
    uint32_t threadId = 0;
    StoreCurrentThreadId(&threadId);
    if (threadId == mOutputThreadId) return;

    Lock(mNestingLock);
    uint32_t &depth = mNesting[threadId];
    Unlock(mNestingLock);
    if (depth++ < MaxWriteNesting()) WriteRecord(file, line, group, level, format, args, threadId);
    --depth;
}

// ---- the output thread ------------------------------------------------------------------------------------------

void cService::OutputThread()
{
    StoreCurrentThreadId(&mOutputThreadId);
    bool more = false;
    while (mOutputRunning || more) {
        if (Wait(mSignal, kWhole) != 1) continue;
        Lock(mQueueLock);
        // As many records as were queued when the pass started, each from the front.
        for (int32_t left = static_cast<int32_t>(mQueueCount); left > 0; --left) {
            cRZAutoRefCount<cGZLogRecord> record(mQueue[0]);
            for (int32_t i = 1; i < static_cast<int32_t>(mQueueCount); ++i) mQueue[i - 1] = mQueue[i];
            mQueue.pop_back();
            --mQueueCount;
            Lock(mOutputsLock);
            for (const auto &output : mOutputs)
                if (!output->Synchronous()) DeliverRecord(output.Get(), record.Get());
            Unlock(mOutputsLock);
            ReturnRecord(record.Get());
        }
        more = mQueueCount != 0;
        if (!more) Reset(mSignal);
        Unlock(mQueueLock);
    }
}

uint32_t __stdcall cService::ThreadEntry(void *service)
{
    static_cast<cService *>(service)->OutputThread();
    return 0;
}

// ---- destruction ------------------------------------------------------------------------------------------------

// The members and the bases go after the body, back to front.
cService::~cService() noexcept
{
    mFormatter = nullptr;
    for (cGZLogRecord *record : mQueue) record->Release();
    for (cGZLogRecord *record : mRecords) record->Release();
    delete mAliases;
    ::operator delete(mProcessInfo, cLogProcessInfo::kSize); // no null check: the constructor always makes one
    if (mTimestamp) ::operator delete(mTimestamp, cLogTimestamp::kSize); // the stopwatch's destructor does nothing
}

// ---- the std adapter --------------------------------------------------------------------------------------------

cRZStdAdapter::cRZStdAdapter(uint32_t target, const char *name) : mTarget(target), mName(name)
{
    static_assert(offsetof(cRZStdAdapter, mTarget) == 0x10 && offsetof(cRZStdAdapter, mName) == 0x14,
                  "cRZStdAdapter layout");
}

cRZStdAdapter::~cRZStdAdapter() noexcept(false) = default;

uint32_t cRZStdAdapter::Flush()
{
    return 0;
}

uint8_t cRZStdAdapter::SetRZCharStr(const char *text)
{
    appdebugger::LogServiceHolder holder;
    holder.Acquire();
    uint8_t written = 0;
    if (holder.mService) {
        const uint32_t level = mTarget == 0 ? kLevelForTarget0 : kLevelForOtherTargets;
        holder.mService->Write(nullptr, 0u, mName.ToChar(), static_cast<int32_t>(level), text, nullptr);
        written = 1;
    }
    holder.Release();
    return written;
}

cRZStdAdapter *__fastcall cRZStdAdapterAdapters::DeletingDestructor(cRZStdAdapter *self, void *, uint32_t flags)
{
    self->cRZStdAdapter::~cRZStdAdapter();
    if (flags & 1) ::operator delete(self, sizeof(cRZStdAdapter));
    return self;
}

uint8_t __fastcall cRZStdAdapterAdapters::SetRZCharStr(cRZStdAdapter *self, void *, const char *text)
{
    return self->cRZStdAdapter::SetRZCharStr(text);
}

} // namespace nGZLog
