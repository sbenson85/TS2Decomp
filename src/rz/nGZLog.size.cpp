#include "rz/nGZLog.h"

#include "game/import_slots.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZUnknown.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZStopwatch.h"

#include <cstring>
#include <ctime>
#include <new>
#include <windows.h>
#include "gz/cIGZCriticalSection.h"
#include "gz/cIGZThreadSignal.h"

namespace nGZLog {
namespace {

// The game's import slots the log code calls through (game/import_slots.h).
using GetCurrentThreadIdFn = DWORD(WINAPI *)();
using GetCurrentProcessFn = HANDLE(WINAPI *)();
using GetSystemInfoFn = void(WINAPI *)(LPSYSTEM_INFO);
using LoadLibraryFn = HMODULE(WINAPI *)(const char *);
using GetProcAddressFn = FARPROC(WINAPI *)(HMODULE, const char *);
using GetSystemTimeAsFileTimeFn = void(WINAPI *)(LPFILETIME);
constexpr IatSlot kIatGetCurrentThreadId = &ts2_rva_d9a194, kIatGetCurrentProcess = &ts2_rva_d9a1b8;
constexpr IatSlot kIatGetSystemInfo = &ts2_rva_d9a1c4;
constexpr IatSlot kIatLoadLibraryA = &ts2_rva_d9a128, kIatGetProcAddress = &ts2_rva_d9a124;
constexpr IatSlot kIatGetSystemTimeAsFileTime = &ts2_rva_d9a2a4;

constexpr uint64_t kEpochDifference = 0x19db1ded53e8000ull; // 1601 to 1970 in 100 ns ticks
constexpr uint32_t kNoTimeout = 0xffffffff;

// The service's locks, signal and thread are called through their tables, as the original does (the helpers take
// a reference so the compiler cannot bind the call to the member's own type).
void Lock(cIGZCriticalSection &lock) { lock.Lock(); }
int32_t Unlock(cIGZCriticalSection &lock) { return lock.Unlock(); }
void Signal(cIGZThreadSignal &signal) { signal.Signal(); }
void SetThreadName(cRZThread &thread, const char *name) { thread.SetName(name); }
void StartThread(cRZThread &thread, cRZThread::Routine routine, void *data) { thread.StartRoutine(routine, data); }
void JoinThread(cRZThread &thread, uint32_t timeout) { thread.Join(timeout); }

} // namespace

int64_t __cdecl Time64(int64_t *out)
{
    FILETIME fileTime = {0, 0};
    ImportSlot<GetSystemTimeAsFileTimeFn, kIatGetSystemTimeAsFileTime>()(&fileTime);
    // 100 ns ticks since 1601 to seconds since 1970 (signed, so earlier times are negative).
    const uint64_t ticks = (static_cast<uint64_t>(fileTime.dwHighDateTime) << 32 | fileTime.dwLowDateTime) - kEpochDifference;
    int64_t seconds = static_cast<int64_t>(ticks) / 10000000;
    // Beyond 0x793582aff seconds (the year 3000) the result is -1.
    if (seconds > 0x793582aff) seconds = -1;
    if (out) *out = seconds;
    return seconds;
}

uint32_t __cdecl HashChars(const char *text)
{
    uint32_t hash = 0;
    for (; *text; ++text) hash = hash * 33 + static_cast<uint32_t>(static_cast<int32_t>(static_cast<signed char>(*text)));
    return hash;
}

size_t LogStringHash::operator()(const LogString &key) const
{
    // The original calls slot 5 of the key's own vtable.
    return HashChars(key.AsInterface()->ToChar());
}

void __cdecl StoreCurrentThreadId(uint32_t *out)
{
    *out = ImportSlot<GetCurrentThreadIdFn, kIatGetCurrentThreadId>()();
}

// ---- The alias table, the time stamp and the process probe ----

void AliasMap::Add(const char *key, const char *value)
{
    if (!value) return;
    LogString lookup(key);
    (*this)[lookup].mString.assign(value); // the library match is named append but this body is assign(const char *)
}

cLogTimestamp::cLogTimestamp()
{
    mStopwatch.Construct(4);
    mStopwatch.Start();
    uint64_t elapsed = 0;
    mStopwatch.ElapsedAs64(&elapsed);
    mElapsedHigh = 0;
    mElapsedLow = static_cast<uint32_t>(elapsed);
    int64_t now = 0;
    _time64(&now);
    mTime = static_cast<uint32_t>(now); // only the low half is kept
    mFlag0 = 1;
    mFlag1 = 1;
    mFlag2 = 0;
}

cLogProcessInfo::cLogProcessInfo()
{
    mProcess = ImportSlot<GetCurrentProcessFn, kIatGetCurrentProcess>()();
    SYSTEM_INFO info;
    ImportSlot<GetSystemInfoFn, kIatGetSystemInfo>()(&info);
    mProcessors = info.dwNumberOfProcessors;
    // imul with a signed 32-bit processor count.
    mScaled = static_cast<int64_t>(static_cast<int32_t>(info.dwNumberOfProcessors)) * 10000;
    mUnidentified00 = 0;
    mUnidentified04 = 0;
    mKernelTimeLow = 0;
    mKernelTimeHigh = 0;
    mUserTimeLow = 0;
    mUserTimeHigh = 0;
    mHasProcessTimes = 0;
    bool found = false;
    HMODULE kernel = ImportSlot<LoadLibraryFn, kIatLoadLibraryA>()("kernel32.dll");
    if (kernel) found = ImportSlot<GetProcAddressFn, kIatGetProcAddress>()(kernel, "GetProcessTimes") != nullptr;
    mHasProcessTimes = found ? 1 : 0;
}

AliasMap *__fastcall AliasMapAdapters::DeletingDestructor(AliasMap *self, void *, uint32_t flags)
{
    self->~AliasMap();
    if (flags & 1) ::operator delete(self, sizeof(AliasMap));
    return self;
}
cLogTimestamp *__fastcall cLogTimestampAdapters::Construct(void *memory, void *) { return ::new (memory) cLogTimestamp; }
cLogProcessInfo *__fastcall cLogProcessInfoAdapters::Construct(void *memory, void *) { return ::new (memory) cLogProcessInfo; }

// ---- The record, formatter and filter ----

// The compiler's tables for the three, under the C names the vt_pairs registry and the owned-statics check use.
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cGZLogRecord_vftable=??_7cGZLogRecord@nGZLog@@6BcIGZLogRecord@1@@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cGZLogRecord_unknown_vftable=??_7cGZLogRecord@nGZLog@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cGZLogFormatterText_vftable=??_7cGZLogFormatterText@nGZLog@@6BcIGZLogFormatter@1@@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cGZLogFormatterText_unknown_vftable=??_7cGZLogFormatterText@nGZLog@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cGZLogFilterGroupLevels_vftable=??_7cGZLogFilterGroupLevels@nGZLog@@6BcIGZLogFilterGroupLevels@1@@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cGZLogFilterGroupLevels_unknown_vftable=??_7cGZLogFilterGroupLevels@nGZLog@@6BcRZUnknown@@@")
// The service's: +0 (from cIGZSystemService) and the cIService face (the class's own, unqualified name).
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cService_vftable=??_7cService@nGZLog@@6BcIGZSystemService@@@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cService_service_vftable=??_7cService@nGZLog@@6B@")

cGZLogRecord::~cGZLogRecord() = default;
cGZLogFormatterText::~cGZLogFormatterText() = default;
cGZLogFilterGroupLevels::~cGZLogFilterGroupLevels() = default;

bool cGZLogRecord::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cIGZLogRecord::kIid) {
        *ppv = static_cast<cIGZLogRecord *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, ppv);
}
uint32_t cGZLogRecord::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cGZLogRecord::Release() { return cRZUnknown::Release(); }

bool cGZLogFormatterText::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cIGZLogFormatter::kIid) {
        *ppv = static_cast<cIGZLogFormatter *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, ppv);
}
uint32_t cGZLogFormatterText::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cGZLogFormatterText::Release() { return cRZUnknown::Release(); }

bool cGZLogFilterGroupLevels::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cIGZLogFilter::kIid || riid == cIGZLogFilterGroupLevels::kIid) {
        *ppv = static_cast<cIGZLogFilterGroupLevels *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, ppv);
}
uint32_t cGZLogFilterGroupLevels::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cGZLogFilterGroupLevels::Release() { return cRZUnknown::Release(); }

// ---- The hook rows' entry points for the record, formatter and filter ----

cGZLogRecord *__fastcall cGZLogRecordAdapters::Construct(void *memory) { return ::new (memory) cGZLogRecord; }
void __fastcall cGZLogRecordAdapters::Destruct(cGZLogRecord *self) { self->cGZLogRecord::~cGZLogRecord(); }
cGZLogRecord *__fastcall cGZLogRecordAdapters::DeletingDestructor(cGZLogRecord *self, void *, uint32_t flags)
{
    self->cGZLogRecord::~cGZLogRecord();
    if (flags & 1) ::operator delete(self, cGZLogRecord::kSize);
    return self;
}
cGZLogRecord *__fastcall cGZLogRecordAdapters::DeletingDestructorThunk(cRZUnknown *face, void *, uint32_t flags)
{
    return DeletingDestructor(static_cast<cGZLogRecord *>(face), nullptr, flags);
}
bool __fastcall cGZLogRecordAdapters::QueryInterface(cGZLogRecord *self, void *, uint32_t riid, void **ppv)
{
    return self->cGZLogRecord::QueryInterface(riid, ppv);
}
bool __fastcall cGZLogRecordAdapters::QueryInterfaceThunk(cRZUnknown *face, void *, uint32_t riid, void **ppv)
{
    return static_cast<cGZLogRecord *>(face)->cGZLogRecord::QueryInterface(riid, ppv);
}

cGZLogFormatterText *__fastcall cGZLogFormatterTextAdapters::Construct(void *memory) { return ::new (memory) cGZLogFormatterText; }
void __fastcall cGZLogFormatterTextAdapters::Destruct(cGZLogFormatterText *self) { self->cGZLogFormatterText::~cGZLogFormatterText(); }
cGZLogFormatterText *__fastcall cGZLogFormatterTextAdapters::DeletingDestructor(cGZLogFormatterText *self, void *, uint32_t flags)
{
    self->cGZLogFormatterText::~cGZLogFormatterText();
    if (flags & 1) ::operator delete(self, cGZLogFormatterText::kSize);
    return self;
}
cGZLogFormatterText *__fastcall cGZLogFormatterTextAdapters::DeletingDestructorThunk(cRZUnknown *face, void *, uint32_t flags)
{
    return DeletingDestructor(static_cast<cGZLogFormatterText *>(face), nullptr, flags);
}
bool __fastcall cGZLogFormatterTextAdapters::QueryInterface(cGZLogFormatterText *self, void *, uint32_t riid, void **ppv)
{
    return self->cGZLogFormatterText::QueryInterface(riid, ppv);
}
bool __fastcall cGZLogFormatterTextAdapters::QueryInterfaceThunk(cRZUnknown *face, void *, uint32_t riid, void **ppv)
{
    return static_cast<cGZLogFormatterText *>(face)->cGZLogFormatterText::QueryInterface(riid, ppv);
}
void __fastcall cGZLogFormatterTextAdapters::SetFormat(cGZLogFormatterText *self, void *, int32_t level, const char *preset)
{
    self->cGZLogFormatterText::SetFormat(level, preset);
}
cRZString *__fastcall cGZLogFormatterTextAdapters::Format(cGZLogFormatterText *self, void *, cIGZLogRecord *record)
{
    return self->cGZLogFormatterText::Format(record);
}
void __fastcall cGZLogFormatterTextAdapters::Write(cGZLogFormatterText *self, void *, cIGZOStream *stream)
{
    self->cGZLogFormatterText::Write(stream);
}
std::string *__fastcall cGZLogFormatterTextAdapters::SetName(cGZLogFormatterText *self, void *, const char *name)
{
    return self->cGZLogFormatterText::SetName(name);
}
cGZLogFormatterText *__fastcall cGZLogFormatterTextAdapters::Clone(cGZLogFormatterText *self) { return self->cGZLogFormatterText::Clone(); }

cGZLogFilterGroupLevels *__fastcall cGZLogFilterGroupLevelsAdapters::Construct(void *memory) { return ::new (memory) cGZLogFilterGroupLevels; }
void __fastcall cGZLogFilterGroupLevelsAdapters::Destruct(cGZLogFilterGroupLevels *self)
{
    self->cGZLogFilterGroupLevels::~cGZLogFilterGroupLevels();
}
cGZLogFilterGroupLevels *__fastcall cGZLogFilterGroupLevelsAdapters::DeletingDestructor(cGZLogFilterGroupLevels *self, void *,
                                                                                    uint32_t flags)
{
    self->cGZLogFilterGroupLevels::~cGZLogFilterGroupLevels();
    if (flags & 1) ::operator delete(self, cGZLogFilterGroupLevels::kSize);
    return self;
}
cGZLogFilterGroupLevels *__fastcall cGZLogFilterGroupLevelsAdapters::DeletingDestructorThunk(cRZUnknown *face, void *,
                                                                                         uint32_t flags)
{
    return DeletingDestructor(static_cast<cGZLogFilterGroupLevels *>(face), nullptr, flags);
}
bool __fastcall cGZLogFilterGroupLevelsAdapters::QueryInterface(cGZLogFilterGroupLevels *self, void *, uint32_t riid, void **ppv)
{
    return self->cGZLogFilterGroupLevels::QueryInterface(riid, ppv);
}
bool __fastcall cGZLogFilterGroupLevelsAdapters::QueryInterfaceThunk(cRZUnknown *face, void *, uint32_t riid, void **ppv)
{
    return static_cast<cGZLogFilterGroupLevels *>(face)->cGZLogFilterGroupLevels::QueryInterface(riid, ppv);
}
bool __fastcall cGZLogFilterGroupLevelsAdapters::Accept(cGZLogFilterGroupLevels *self, void *, cIGZLogRecord *record)
{
    return self->cGZLogFilterGroupLevels::Accept(record);
}
void __fastcall cGZLogFilterGroupLevelsAdapters::Write(cGZLogFilterGroupLevels *self, void *, cIGZOStream *stream)
{
    self->cGZLogFilterGroupLevels::Write(stream);
}
cGZLogFilterGroupLevels *__fastcall cGZLogFilterGroupLevelsAdapters::Clone(cGZLogFilterGroupLevels *self)
{
    return self->cGZLogFilterGroupLevels::Clone();
}
void __fastcall cGZLogFilterGroupLevelsAdapters::SetGroupLevel(cGZLogFilterGroupLevels *self, void *, const char *group,
                                                             int32_t level)
{
    self->cGZLogFilterGroupLevels::SetGroupLevel(group, level);
}
int32_t __fastcall cGZLogFilterGroupLevelsAdapters::GroupLevel(cGZLogFilterGroupLevels *self, void *, const char *group)
{
    return self->cGZLogFilterGroupLevels::GroupLevel(group);
}

void cGZLogRecord::SetLevel(int32_t level, const char *group)
{
    mMessage = nullptr;
    mLevel = level;
    mGroup = group;
}

// ---- The service ----

cService::cService() : rz::cRZSystemService(kServiceId, kPriority)
{
    mTimestamp = new cLogTimestamp;
    mProcessInfo = new cLogProcessInfo;
    StoreCurrentThreadId(&mThreadId);
    mOutputThreadId = 0;
    mRecordNumber = 0;

    // Room for twice the record count in each of the two lists (the first stays empty).
    mQueue.reserve(static_cast<uint32_t>(mRecordCount) * 2);
    mRecords.reserve(static_cast<uint32_t>(mRecordCount) * 2);

    // The record pool: each record is AddRef'd once and kept by raw pointer.
    for (int32_t i = 0; i < mRecordCount; ++i) {
        cGZLogRecord *record = new cGZLogRecord;
        record->AddRef();
        mRecords.push_back(record);
    }

    // Format names to format texts (a key added twice keeps the later text).
    mAliases = new AliasMap;
    mAliases->Add("AllTokens", "recordnum %r, date %D, time %t, elapsed %e, cputime %c, framenum %f, level %L, group %G, fileline %F, message %M, message(single line) %N");
    mAliases->Add(NoPresetName(), "");
    mAliases->Add("OldDebug", "%L: %G\n%M\n");
    mAliases->Add("OldTimestampOn", "%t %G: %M\n");
    mAliases->Add("OldTimestampOff", "%G: %M\n");
    mAliases->Add("DebugFormat", "#%r %t %f %L %G\n%F\n%M\n");
    mAliases->Add("DebugFormatNoFilename", "#%r %t %f %L %G\n%M\n");
    mAliases->Add("ServerFormat", "#%r %D %t %f\n%L %G\n%F\n%M\n");
    mAliases->Add("ServerFormatNoFilename", "#%r %D %t %f\n%L %G\n%M\n");
    mAliases->Add("SingleLine", "#%r %t %c %f %L %G %N\n");
    mAliases->Add("ShortTitle", "%L %G %N\n");
    mAliases->Add("MessageOnly", "%M\n");

    // The default formatter: formats 2 and 3 get "DebugFormat", 4 to 6 "DebugFormatNoFilename".
    cGZLogFormatterText *formatter = new cGZLogFormatterText;
    formatter->SetAliasMap(mAliases);
    formatter->SetTimestamp(mTimestamp);
    mFormatter = formatter;
    mFormatter->SetName("Default");
    mFormatter->SetFormat(2, "DebugFormat");
    mFormatter->SetFormat(3, "DebugFormat");
    mFormatter->SetFormat(4, "DebugFormatNoFilename");
    mFormatter->SetFormat(5, "DebugFormatNoFilename");
    mFormatter->SetFormat(6, "DebugFormatNoFilename");
    mFormatters.push_back(mFormatter);

    // The default filter.
    mFilter = new cGZLogFilterGroupLevels;
    mFilter->SetName("Default");
    mFilters.push_back(mFilter);

    mRunning = true;
    mOutputRunning = true;
    StartOutputThread();
}

bool cService::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIService::kIid) return rz::cRZSystemService::QueryInterface(riid, ppv);
    *ppv = static_cast<cIService *>(this); // no null check on ppv
    static_cast<cIGZSystemService *>(this)->AddRef();
    return true;
}
uint32_t cService::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cService::Release() { return rz::cRZSystemService::Release(); }

bool cService::Init()
{
    if (!mRegisteredForTick) {
        RZFramework()->AddToTick(this);
        mRegisteredForTick = true;
    }
    return true;
}

bool cService::Shutdown()
{
    StopOutputThread();
    if (mRegisteredForTick) {
        mRegisteredForTick = false;
        RZFramework()->RemoveFromTick(this);
    }
    Lock(mOutputsLock);
    mOutputs.clear();
    mFilters.clear();
    mFormatters.clear();
    Unlock(mOutputsLock);
    return true;
}

void cService::StartOutputThread()
{
    static_cast<cIGZSystemService *>(this)->AddRef(); // StopOutputThread's release
    SetThreadName(mThread, "cGZLogAsynchOutput");
    StartThread(mThread, &ThreadEntry, this);
}

uint32_t cService::StopOutputThread()
{
    mOutputRunning = false;
    Signal(mSignal);
    JoinThread(mThread, kNoTimeout);
    static_cast<cIService *>(this)->FlushOutputs();
    return static_cast<cIGZSystemService *>(this)->Release();
}

cIOutputBackEnd *cService::FindOutput(const char *name)
{
    for (const auto &output : mOutputs)
        if (_stricmp(output->Name(), name) == 0) return output.Get();
    return nullptr;
}

cIGZLogFilter *cService::FindFilter(const char *name)
{
    for (const auto &filter : mFilters)
        if (_stricmp(filter->Name(), name) == 0) return filter.Get();
    return nullptr;
}

cIGZLogFormatter *cService::FindFormatter(const char *name)
{
    for (const auto &formatter : mFormatters)
        if (_stricmp(formatter->Name(), name) == 0) return formatter.Get();
    return nullptr;
}

const char *cService::LevelText(int32_t level)
{
    switch (level) {
    case 0: return LevelNameNone();
    case 2: return LevelNameError();
    case 3: return LevelNameWarning();
    case 4: return LevelNameAlways();
    case 5: return LevelNameInfo();
    case 6: return LevelNameDebug();
    case 7: return LevelNameAll();
    default: return EmptyText();
    }
}

int32_t cService::ParseLevelText(const char *text)
{
    if (!text) return -1;
    LogString haystack(text);
    // The first of these level texts the argument contains (case-insensitively) wins.
    const struct {
        const char *name;
        int32_t level;
    } order[] = {{LevelNameError(), 2}, {LevelNameWarning(), 3}, {LevelNameAlways(), 4}, {LevelNameInfo(), 5},
                 {LevelNameDebug(), 6}, {LevelNameNone(), 0}, {LevelNameAll(), 7}};
    for (const auto &entry : order)
        if (haystack.Find(entry.name, 0, false) != -1) return entry.level;
    return -1;
}

const char *cService::LevelName(int32_t level) { return LevelText(level); }
int32_t cService::ParseLevelName(const char *text) { return ParseLevelText(text); }
void cService::AddAlias(const char *key, const char *value) { mAliases->Add(key, value); }

void cService::AddFormatter(const char *name)
{
    if (FindFormatter(name)) return;
    cGZLogFormatterText *formatter = new cGZLogFormatterText;
    formatter->SetName(name);
    formatter->SetAliasMap(mAliases);
    formatter->SetTimestamp(mTimestamp);
    cRZAutoRefCount<cIGZLogFormatter> held(formatter);
    mFormatters.push_back(held);
}

void cService::SetFormatterFormat(const char *name, uint32_t index, const char *format)
{
    cIGZLogFormatter *formatter = FindFormatter(name);
    if (!formatter) return;
    formatter->AddRef();
    formatter->SetFormat(static_cast<int32_t>(index), format);
    formatter->Release();
}

void cService::SetLevelLimit(uint32_t level) { mLevelLimit = level; }

void cService::AddFilter(const char *name)
{
    if (FindFilter(name)) return;
    cGZLogFilterGroupLevels *filter = new cGZLogFilterGroupLevels;
    filter->SetName(name);
    cRZAutoRefCount<cIGZLogFilter> held(filter);
    mFilters.push_back(held);
}

uint8_t cService::QueryOutput(const char *name, void **ppv)
{
    Lock(mOutputsLock);
    uint8_t answered = 0;
    if (cIOutputBackEnd *output = FindOutput(name)) answered = output->QueryInterface(cIOutputBackEnd::kIid, ppv);
    Unlock(mOutputsLock);
    return answered;
}

bool cService::RemoveOutput(const char *name)
{
    Lock(mOutputsLock);
    bool removed = false;
    for (auto it = mOutputs.begin(); it != mOutputs.end(); ++it) {
        if (_stricmp((*it)->Name(), name) == 0) {
            mOutputs.erase(it);
            removed = true;
            break;
        }
    }
    Unlock(mOutputsLock);
    return removed;
}

uint32_t cService::ClearOutputs()
{
    Lock(mOutputsLock);
    mOutputs.clear();
    return static_cast<uint32_t>(Unlock(mOutputsLock));
}

void cService::SetOutputEnabled(const char *name, uint32_t enabled)
{
    cIOutputBackEnd *output = FindOutput(name);
    if (!output) return;
    output->AddRef();
    output->SetEnabled(static_cast<uint8_t>(enabled));
    output->Release();
}

void cService::SetOutputFilter(const char *name, const char *filter)
{
    cIOutputBackEnd *output = FindOutput(name);
    if (!output) return;
    output->AddRef();
    output->SetFilter(FindFilter(filter));
    output->Release();
}

void cService::SetOutputFormatter(const char *name, const char *formatter)
{
    cIOutputBackEnd *output = FindOutput(name);
    if (!output) return;
    output->AddRef();
    output->SetFormatter(FindFormatter(formatter));
    output->Release();
}

void cService::SetOutputFlushInterval(const char *name, uint32_t interval)
{
    cIOutputBackEnd *output = FindOutput(name);
    if (!output) return;
    output->AddRef();
    output->SetFlushInterval(static_cast<int32_t>(interval));
    output->Release();
}

void cService::SetOutputSynchronous(const char *name, uint32_t synchronous)
{
    cIOutputBackEnd *output = FindOutput(name);
    if (!output) return;
    output->AddRef();
    output->SetSynchronous(static_cast<uint8_t>(synchronous));
    output->Release();
}

void cService::EnumerateNames(void *arg, NameCallback callback)
{
    if (!callback) return;
    Lock(mNamesLock);
    for (const LogString &name : mNames) callback(arg, name.mString.c_str());
    Unlock(mNamesLock);
}

void cService::SetFrame(uint32_t frame) { mFrame = frame; }

uint8_t cService::Log(const char *group, int32_t level)
{
    if (level > static_cast<int32_t>(mLevelLimit)) return 0;
    if (LoggingDisabled()) return 0;
    cGZLogRecord record;
    record.SetLevel(level, group);
    uint8_t answered = 0;
    Lock(mOutputsLock);
    for (const auto &output : mOutputs) {
        if (output->AcceptFirst(&record)) {
            answered = 1;
            break;
        }
    }
    Unlock(mOutputsLock);
    return answered;
}

uint32_t cService::FlushOutputs()
{
    Lock(mOutputsLock);
    for (const auto &output : mOutputs) output->Flush();
    return static_cast<uint32_t>(Unlock(mOutputsLock));
}

// ---- The hooks' entry points ----

cService *__fastcall cServiceAdapters::Construct(void *memory, void *) { return ::new (memory) cService; }
void __fastcall cServiceAdapters::Destruct(cService *self, void *) { self->cService::~cService(); }
cService *__fastcall cServiceAdapters::DeletingDestructor(cService *self, void *, uint32_t flags)
{
    self->cService::~cService();
    if (flags & 1) ::operator delete(self, sizeof(cService));
    return self;
}
cService *__fastcall cServiceAdapters::DeletingDestructorFromUnknown(rz::cRZUnknownMT *unknown, void *, uint32_t flags)
{
    return DeletingDestructor(static_cast<cService *>(unknown), nullptr, flags);
}
bool __fastcall cServiceAdapters::QueryInterface(cService *self, void *, uint32_t riid, void **ppv)
{
    return self->cService::QueryInterface(riid, ppv);
}
bool __fastcall cServiceAdapters::QueryInterfaceFromUnknown(rz::cRZUnknownMT *unknown, void *, uint32_t riid, void **ppv)
{
    return static_cast<cService *>(unknown)->cService::QueryInterface(riid, ppv);
}
bool __fastcall cServiceAdapters::QueryInterfaceFromService(cIService *face, void *, uint32_t riid, void **ppv)
{
    return static_cast<cService *>(face)->cService::QueryInterface(riid, ppv);
}
bool __fastcall cServiceAdapters::Init(cService *self, void *)
{
    return self->cService::Init();
}
bool __fastcall cServiceAdapters::Shutdown(cService *self, void *)
{
    return self->cService::Shutdown();
}
bool __fastcall cServiceAdapters::OnTick(cService *self, void *, uint32_t frame)
{
    return self->cService::OnTick(frame);
}

// The cIService slots (the face is the service's +0x1c).
static cService *ServiceOf(cIService *face) { return static_cast<cService *>(face); }
const char *__fastcall cServiceAdapters::LevelName(cIService *, void *, int32_t level) { return cService::LevelText(level); }
int32_t __fastcall cServiceAdapters::ParseLevelName(cIService *, void *, const char *text)
{
    return cService::ParseLevelText(text);
}
void __fastcall cServiceAdapters::AddAlias(cIService *face, void *, const char *key, const char *value)
{
    ServiceOf(face)->cService::AddAlias(key, value);
}
void __fastcall cServiceAdapters::AddFormatter(cIService *face, void *, const char *name) { ServiceOf(face)->cService::AddFormatter(name); }
void __fastcall cServiceAdapters::SetFormatterFormat(cIService *face, void *, const char *name, uint32_t index,
                                                        const char *format)
{
    ServiceOf(face)->cService::SetFormatterFormat(name, index, format);
}
uint8_t __fastcall cServiceAdapters::SetFilterGroupLevel(cIService *face, void *, const char *pattern, const char *group,
                                                            int32_t level)
{
    return ServiceOf(face)->cService::SetFilterGroupLevel(pattern, group, level);
}
void __fastcall cServiceAdapters::AddFilter(cIService *face, void *, const char *name) { ServiceOf(face)->cService::AddFilter(name); }
uint8_t __fastcall cServiceAdapters::AddOutput(cIService *face, void *, const char *name, cIOutputBackEnd *output)
{
    return ServiceOf(face)->cService::AddOutput(name, output);
}
uint8_t __fastcall cServiceAdapters::QueryOutput(cIService *face, void *, const char *name, void **ppv)
{
    return ServiceOf(face)->cService::QueryOutput(name, ppv);
}
bool __fastcall cServiceAdapters::RemoveOutput(cIService *face, void *, const char *name)
{
    return ServiceOf(face)->cService::RemoveOutput(name);
}
uint32_t __fastcall cServiceAdapters::ClearOutputs(cIService *face, void *) { return ServiceOf(face)->cService::ClearOutputs(); }
void __fastcall cServiceAdapters::SetOutputEnabled(cIService *face, void *, const char *name, uint32_t enabled)
{
    ServiceOf(face)->cService::SetOutputEnabled(name, enabled);
}
void __fastcall cServiceAdapters::SetOutputFilter(cIService *face, void *, const char *name, const char *filter)
{
    ServiceOf(face)->cService::SetOutputFilter(name, filter);
}
void __fastcall cServiceAdapters::SetOutputFormatter(cIService *face, void *, const char *name, const char *formatter)
{
    ServiceOf(face)->cService::SetOutputFormatter(name, formatter);
}
void __fastcall cServiceAdapters::SetOutputFlushInterval(cIService *face, void *, const char *name, uint32_t interval)
{
    ServiceOf(face)->cService::SetOutputFlushInterval(name, interval);
}
void __fastcall cServiceAdapters::SetOutputSynchronous(cIService *face, void *, const char *name, uint32_t synchronous)
{
    ServiceOf(face)->cService::SetOutputSynchronous(name, synchronous);
}
uint8_t __fastcall cServiceAdapters::SetOutputGroupLevel(cIService *face, void *, const char *pattern, const char *group,
                                                            int32_t level)
{
    return ServiceOf(face)->cService::SetOutputGroupLevel(pattern, group, level);
}
void __fastcall cServiceAdapters::TimestampedName(cIService *face, void *, cIGZString *name)
{
    ServiceOf(face)->cService::TimestampedName(name);
}
void __fastcall cServiceAdapters::WriteConfig(cIService *face, void *, cIGZOStream *stream) { ServiceOf(face)->cService::WriteConfig(stream); }
void __fastcall cServiceAdapters::EnumerateNames(cIService *face, void *, void *arg, NameCallback callback)
{
    ServiceOf(face)->cService::EnumerateNames(arg, callback);
}
uint8_t __fastcall cServiceAdapters::Log(cIService *face, void *, const char *group, int32_t level)
{
    return ServiceOf(face)->cService::Log(group, level);
}
void __fastcall cServiceAdapters::Write(cIService *face, void *, const char *file, uint32_t line, const char *group,
                                           int32_t level, const char *format, va_list args)
{
    ServiceOf(face)->cService::Write(file, line, group, level, format, args);
}
uint32_t __fastcall cServiceAdapters::FlushOutputs(cIService *face, void *) { return ServiceOf(face)->cService::FlushOutputs(); }

} // namespace nGZLog
