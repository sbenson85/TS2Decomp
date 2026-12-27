#pragma once
#include "game/owned.h"
#include "gz/cIGZOStream.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZAutoRef.h"
#include "rz/RZFileStreams.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZRefCountedLayout.h"
#include "rz/cGZAllocatorService.h" // cRZSystemService
#include "rz/cRZCriticalSection.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "rz/cRZThread.h"
#include "rz/cRZThreadSignal.h"
#include "rz/nGZLogInterfaces.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// The log service's classes (nGZLog, RVAs 1.18.0.187), under the original's RTTI names. Fields whose role isn't
// known are mUnidentified*, each with its evidence noted beside it.
class cRZOFStream;
class cIGZOStream;

// The game's level and group names and two switches, owned statics (game/owned.h): the hooked game reads its own.
TS2_OWNED_STATIC(const char *, 1085d64); // "ALL"
TS2_OWNED_STATIC(const char *, 1085d6c); // "ERROR"
TS2_OWNED_STATIC(const char *, 1085d74); // "WARNING"
TS2_OWNED_STATIC(const char *, 1085d7c); // "ALWAYS"
TS2_OWNED_STATIC(const char *, 1085d84); // "INFO"
TS2_OWNED_STATIC(const char *, 1085d8c); // "DEBUG"
TS2_OWNED_STATIC(const char *, 1085d94); // "NONE"
TS2_OWNED_STATIC(const char *, 1085d98); // "NoGroup"
TS2_OWNED_STATIC(const char *, 1085d9c); // "AnyGroup"
TS2_OWNED_STATIC(const char *, 1085da0); // "NoPreset": the formatter's default preset name
TS2_OWNED_STATIC(uint32_t, 1085da4);     // 1: how deep Write may nest per thread
TS2_OWNED_STATIC(uint8_t, 11074ba);      // 0: nonzero turns Log off
// The empty text LevelText gives for other levels is ts2_rva_d9b9d0 (rz/cRZString.h).

namespace nGZLog {

// The owned statics above by name.
inline const char *LevelNameAll() { return ts2_rva_1085d64; }
inline const char *LevelNameError() { return ts2_rva_1085d6c; }
inline const char *LevelNameWarning() { return ts2_rva_1085d74; }
inline const char *LevelNameAlways() { return ts2_rva_1085d7c; }
inline const char *LevelNameInfo() { return ts2_rva_1085d84; }
inline const char *LevelNameDebug() { return ts2_rva_1085d8c; }
inline const char *LevelNameNone() { return ts2_rva_1085d94; }
inline const char *NoGroupName() { return ts2_rva_1085d98; }
inline const char *AnyGroupName() { return ts2_rva_1085d9c; }
inline const char *NoPresetName() { return ts2_rva_1085da0; }
inline uint32_t MaxWriteNesting() { return ts2_rva_1085da4; }
inline bool LoggingDisabled() { return ts2_rva_11074ba != 0; }
inline const char *EmptyText() { return ts2_rva_d9b9d0; }

// A cRZString that can live in the standard containers the log classes use: the copy is the
// game's cRZString(const cRZString &, 0, npos) (0x141eb3), the destructor 0x141193.
struct LogString : cRZString {
    LogString() { Construct(); }
    LogString(const char *text) { Construct(text); }
    LogString(const LogString &other) { Construct(other, 0, 0xffffffffu); }
    LogString &operator=(const LogString &) = delete;
    ~LogString() { Destruct(); }
};
static_assert(sizeof(LogString) == 0x20, "LogString is a cRZString");

// 0x82fbf6 is library code (UCRT 10.0.22621's _time64; our code calls the CRT's _time64). Kept for its difftest, which
// pins the original's behaviour; nothing calls it. It was: (__cdecl) the game's C runtime _time64: seconds since 1970 from GetSystemTimeAsFileTime
// (through the game's import slot), stored to *out when it isn't null and returned. Times later than
// 0x793582aff seconds give -1.
int64_t __cdecl Time64(int64_t *out);

// 0x9cbcdb (__cdecl): the string hash of every log table: h = h * 33 + (signed char)c over the
// characters, starting at 0.
uint32_t __cdecl HashChars(const char *text);

// The hash of a log string key: HashChars over the key's ToChar() (slot 5 of its own vtable, as the
// original calls it).
struct LogStringHash {
    size_t operator()(const LogString &key) const;
};
// The key comparison: std::string's operator==, the library's 0x145ca4.
struct LogStringEq {
    bool operator()(const LogString &a, const LogString &b) const { return a.mString == b.mString; }
};

using NameSet = std::unordered_set<LogString, LogStringHash, LogStringEq>;            // 0x20 bytes, 32-byte elements
using LevelMap = std::unordered_map<LogString, uint32_t, LogStringHash, LogStringEq>; // 0x20 bytes, 36-byte elements

// The alias table (0x20 bytes, 64-byte elements): format names ("DebugFormat", "SingleLine", ...) to the format
// texts they stand for. The service builds one; its formatters share it. Deleting: 0xc9ca0e (sized delete, 0x20).
class AliasMap : public std::unordered_map<LogString, LogString, LogStringHash, LogStringEq> {
public:
    // 0xc9ce86 (ret 8): sets the alias for `key` to `value`, creating it first if there is none (a later call for the
    // same key replaces the text). Does nothing for a null value. The library's std::string::assign(const char *) is
    // what it calls (its match in db/library-matches.jsonl is also named append, which is wrong for this body).
    void Add(const char *key, const char *value);
    // 0xc9d452 (ret 8): empties `out`; when `name` has an alias, copies its text into `out` and answers 1, else 0.
    uint8_t Lookup(const char *name, cRZString *out);
    // 0xc9ead7 (ret 4): a "logPreset <name> <quoted text>" line on `stream` for every alias, in the table's order.
    void WritePresets(cIGZOStream *stream);
    // 0xc9d07a (ret 8; `this` not read): `out` = `text` in double quotes, line breaks and tabs written as \n and \t;
    // returns `out`.
    static cRZString *__stdcall QuoteText(const cRZString *text, cRZString *out); // __thiscall in the game; ecx unused
};
static_assert(sizeof(NameSet) == 0x20 && sizeof(AliasMap) == 0x20 && sizeof(LevelMap) == 0x20, "hash containers are 0x20 bytes");

// The hook row's entry point for the alias table's deleting destructor (the members are hooked directly).
struct AliasMapAdapters {
    static AliasMap *__fastcall DeletingDestructor(AliasMap *self, void *, uint32_t flags); // 0xc9ca0e
};

// 0x1b9cad (__cdecl): *out = GetCurrentThreadId() (through the game's import table).
void __cdecl StoreCurrentThreadId(uint32_t *out);

// ---- Helper objects -------------------------------------------------------------------------

// The time stamp the service takes at construction (0x58 bytes, constructor 0xc9c291).
struct cLogTimestamp {
    static constexpr uint32_t kSize = 0x58;
    // 0xc9c291: the stopwatch in mode 4, started, and its first reading (mElapsedLow); the low half of _time64();
    // the date and clock texts on, local time.
    cLogTimestamp();

    // Lane LY. 0xc9d137 (ret 4): the texts for a record's time (milliseconds on the stopwatch's scale), unless they
    // already are for that time. The wall-clock time is mTime plus the whole seconds since mElapsedLow (signed);
    // mFlag2 picks UTC (_gmtime64) over local time. With mFlag0 mDate gets "%Y/%m/%d"; with mFlag1 mClock gets
    // "%H:%M:%S:" and the milliseconds (the signed remainder, through ThreeDigits) and mElapsed the time since
    // mElapsedLow (FormatElapsed).
    void Update(int32_t milliseconds);
    // 0xc9cee5 (ret 8; `this` not read): three decimal digits of `value` (unsigned, the lowest three) and a NUL.
    static void __stdcall ThreeDigits(char *out, uint32_t value); // __thiscall in the game; ecx unused
    // 0xc9d1d8 (ret 8; `this` only passed on): "HH:MM:SS:mmm" of a signed millisecond count (hours modulo 24,
    // C's truncating division), the milliseconds through ThreeDigits.
    static void __stdcall FormatElapsed(int32_t milliseconds, char *out);
    // Lane LZ. 0xc9e950 (ret 4): takes `other`'s wall-clock time and start reading, and sets the stopwatch's count
    // to that reading (sign-extended).
    void CopyFrom(const cLogTimestamp *other);
    // 0xc9d4ef: the stopwatch's elapsed count (its own units), low 32 bits.
    uint32_t ElapsedMilliseconds();

    uint8_t mFlag0;          // 0x00 set to 1: Update writes the date
    uint8_t mFlag1;          // 0x01 set to 1: Update writes the clock time and the elapsed time
    uint8_t mFlag2;          // 0x02 cleared: local time; set: UTC
    // Padding: nothing that uses the object (the constructor 0xc9c291, Update 0xc9d137, CopyFrom 0xc9e950,
    // ElapsedMilliseconds 0xc9d4ef, the service's destructor 0xc9c843) reads or writes byte 3.
    uint8_t mPadding03; // 0x03
    uint32_t mTime;          // 0x04 low 32 bits of _time64(), seconds
    uint32_t mElapsedLow;    // 0x08 the stopwatch's reading (low half) when the object was built
    uint32_t mElapsedHigh;   // 0x0c cleared; the time Update last formatted
    char mDate[16];          // 0x10 not written by the constructor
    char mClock[16];         // 0x20 not written by the constructor
    char mElapsed[16];       // 0x30 not written by the constructor
    cRZStopwatch mStopwatch; // 0x40 mode 4, started
};
static_assert(sizeof(cLogTimestamp) == cLogTimestamp::kSize, "cLogTimestamp size");
static_assert(offsetof(cLogTimestamp, mTime) == 4 && offsetof(cLogTimestamp, mStopwatch) == 0x40, "cLogTimestamp layout");

// The process-times probe (0x30 bytes, constructor 0xc9c221): the process handle, the processor
// count, and whether kernel32 exports GetProcessTimes.
struct cLogProcessInfo {
    static constexpr uint32_t kSize = 0x30;
    // 0xc9c221: the process handle and processor count; the times cleared; then whether LoadLibraryA("kernel32.dll")
    // and GetProcAddress(.., "GetProcessTimes") both succeed.
    cLogProcessInfo();
    // Lane LZ. 0xc9cf24: with mHasProcessTimes, GetProcessTimes (the game's import slot) on mProcess; the kernel
    // and user times are kept, creation and exit dropped.
    void Sample();
    // 0xc9d2a2: (kernel + user) / mScaled, unsigned 64-bit, low 32 bits.
    uint32_t CpuTime() const;

    // +0x00, +0x04 and +0x0c are unused: the constructor (0xc9c221) clears the first two and skips the third, and
    // Sample (0xc9cf24), CpuTime (0xc9d2a2) and the service's destructor (0xc9c843), the only other users, touch none.
    uint32_t mUnidentified00;  // 0x00 cleared
    uint32_t mUnidentified04;  // 0x04 cleared
    uint8_t mHasProcessTimes;  // 0x08 1 when LoadLibraryA("kernel32.dll") and GetProcAddress(.., "GetProcessTimes") both succeed
    uint32_t mUnused0c;  // 0x0c never written (see above)
    uint32_t mKernelTimeLow;   // 0x10 cleared
    uint32_t mKernelTimeHigh;  // 0x14 cleared
    uint32_t mUserTimeLow;     // 0x18 cleared
    uint32_t mUserTimeHigh;    // 0x1c cleared
    void *mProcess;            // 0x20 GetCurrentProcess()
    uint32_t mProcessors;      // 0x24 dwNumberOfProcessors from GetSystemInfo
    int64_t mScaled;           // 0x28 processors (as a signed 32-bit) * 10000
};
static_assert(sizeof(cLogProcessInfo) == cLogProcessInfo::kSize, "cLogProcessInfo size");
static_assert(offsetof(cLogProcessInfo, mUnused0c) == 0x0c && offsetof(cLogProcessInfo, mProcess) == 0x20, "cLogProcessInfo layout");

// The hook rows' entry points for the two constructors (`this` in ecx, the dummy edx).
struct cLogTimestampAdapters {
    static cLogTimestamp *__fastcall Construct(void *memory, void *); // 0xc9c291
};
struct cLogProcessInfoAdapters {
    static cLogProcessInfo *__fastcall Construct(void *memory, void *); // 0xc9c221
};

// ---- The record, formatter and filter -------------------------------------------------------------------------

// nGZLog::cGZLogRecord (0x7c bytes, constructor 0xc9c1ed): the record the write path builds and hands to every output.
// Game vtables 0xeb473c (+0, 14 slots) and 0xeb4778 (the cRZUnknown at +4: QueryInterface thunk 0xc9e09f, destructor
// thunk 0xc9c9df).
class cGZLogRecord : public cIGZLogRecord, public cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x7c;
    static constexpr uint32_t kVTable = 0xeb473c;
    static constexpr uint32_t kUnknownVTable = 0xeb4778;
    static const void *OwnVTable();        // ours, +0
    static const void *OwnUnknownVTable(); // ours, +4

    cGZLogRecord() = default;         // 0xc9c1ed: the two strings; nothing else is written
    ~cGZLogRecord() override;         // 0xc9c7f1; deleting 0xc9ca5a (sized delete, 0x7c)
    cGZLogRecord(const cGZLogRecord &) = delete;
    cGZLogRecord &operator=(const cGZLogRecord &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xc9e06e: a null ppv fails; else kIid, else the base's
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZLogRecord (shared one-line bodies, not hooked)
    int32_t Level() override { return mLevel; }
    const char *Message() override { return mMessage; }
    const char *Group() override { return mGroup; }
    int32_t Time() override { return mTime; }
    int32_t Frame() override { return mFrame; }
    int32_t CpuTime() override { return mCpuTime; }
    int32_t ExtraNumber() override { return mExtraNumber; }
    int32_t SinceLast() override { return mSinceLast; }
    int32_t Number() override { return mNumber; }
    const char *File() override { return mFile; }
    int32_t Line() override { return mLine; }

    // 0xc9e5e6 (ret 8): the record Log (cIService slot 27) asks the outputs about: the level and the group, no message.
    void SetLevel(int32_t level, const char *group);
    // 0xc9e57b (ret 0x2c, lane LZ): fills a record for the write path (slot 28) and empties both strings.
    void Set(int32_t level, const char *group, const char *message, uint32_t threadId, int32_t number, int32_t time,
             int32_t cpuTime, int32_t extraNumber, int32_t frame, const char *file, int32_t line);

    // (cRZUnknown's reference count at +0x08)
    int32_t mLevel;              // 0x0c not written by the constructor
    // Two unused strings (+0x10, +0x34): built and destroyed with the record and emptied by Set (0xc9e57b), never
    // filled or read.
    cRZString mUnidentified10;   // 0x10
    const char *mMessage;        // 0x30 SetLevel clears it
    cRZString mUnidentified34;   // 0x34
    const char *mGroup;          // 0x54
    int32_t mTime;               // 0x58 milliseconds on the service's time stamp
    int32_t mCpuTime;            // 0x5c the process's CPU time (cLogProcessInfo::CpuTime)
    int32_t mExtraNumber;        // 0x60 the write path stores 0 (the formatter's 'C')
    int32_t mSinceLast;          // 0x64 the write path: time since the output's last record (0 for its first)
    int32_t mFrame;              // 0x68 the service's frame number
    int32_t mNumber;             // 0x6c the record number
    const char *mFile;           // 0x70 the source file
    int32_t mLine;               // 0x74 the source line
    uint32_t mThreadId;          // 0x78 the writing thread (no getter)
};
static_assert(sizeof(cGZLogRecord) == cGZLogRecord::kSize, "cGZLogRecord size");
static_assert(offsetof(cGZLogRecord, mRefCount) == 8 && offsetof(cGZLogRecord, mLevel) == 0x0c, "cGZLogRecord layout: cRZUnknown at +4");
static_assert(offsetof(cGZLogRecord, mUnidentified10) == 0x10 && offsetof(cGZLogRecord, mMessage) == 0x30, "cGZLogRecord layout");
static_assert(offsetof(cGZLogRecord, mUnidentified34) == 0x34 && offsetof(cGZLogRecord, mGroup) == 0x54, "cGZLogRecord layout");
static_assert(offsetof(cGZLogRecord, mTime) == 0x58 && offsetof(cGZLogRecord, mSinceLast) == 0x64, "cGZLogRecord layout");
static_assert(offsetof(cGZLogRecord, mFile) == 0x70 && offsetof(cGZLogRecord, mThreadId) == 0x78, "cGZLogRecord layout");

// nGZLog::cGZLogFormatterText (0x1bc bytes, constructor 0xc9c164). Game vtables 0xeb4794 (+0) and 0xeb47bc (the
// cRZUnknown at +4: QueryInterface thunk 0xc9e066, destructor thunk 0xc9c9d7). A level's format sits at
// LevelIndex(level).
class cGZLogFormatterText : public cIGZLogFormatter, public cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x1bc;
    static constexpr uint32_t kVTable = 0xeb4794;
    static constexpr uint32_t kUnknownVTable = 0xeb47bc;
    static const void *OwnVTable();        // ours, +0
    static const void *OwnUnknownVTable(); // ours, +4

    cGZLogFormatterText() = default;   // 0xc9c164
    ~cGZLogFormatterText() override;   // 0xc9c75e; deleting 0xc9ca38 (sized delete, 0x1bc)
    cGZLogFormatterText(const cGZLogFormatterText &) = delete;
    cGZLogFormatterText &operator=(const cGZLogFormatterText &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xc9e035: a null ppv fails; else kIid, else the base's
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZLogFormatter (lane LY)
    // Slot 3, 0xc9e426 (ret 8): looks the preset up in the alias table (none: nothing happens); found, the level's
    // format becomes its text and its preset name `preset`; level 7 sets all five, level 0 empties all five formats
    // and names them the game's "no preset" text (0x1085da0).
    void SetFormat(int32_t level, const char *preset) override;
    // Slot 4, 0xc9d121 (ret 4): Compose, then the output string.
    cRZString *Format(cIGZLogRecord *record) override;
    // Slot 5, 0xc9eb68 (ret 4): "logFormatter <name>\n", then "logFormatterPreset <name> <preset> <level name>\n" for
    // the levels 6, 5, 4, 3, 2.
    void Write(cIGZOStream *stream) override;
    // Slot 6, 0xc9e41e (ret 4): the name's text assigned (a tail jump to std::string::assign); returns that string.
    std::string *SetName(const char *name) override;
    // Slot 7 (shared 0xc9dd2e, not hooked): the name's text.
    const char *Name() override;
    // Slot 8, 0xc9cfa1: a new formatter with this one's alias table (SetAliasMap, which resets its formats through
    // slot 3), time stamp, formats and presets; the name is not copied.
    cGZLogFormatterText *Clone() override;

    // 0xc9e509 (ret 4): stores the alias table, then SetFormat(0, the "no preset" text).
    void SetAliasMap(AliasMap *aliases);
    // 0xc9e822 (ret 4): stores the time stamp object.
    void SetTimestamp(cLogTimestamp *timestamp);
    // 0xc9d711 (ret 4): empties the output and, when the record's level has a non-empty format, expands it into the
    // output: "%x" through Expand ('%' last is dropped), "\\\\", "\\n", "\\t" as escapes and "\\x" as x ('\\' last
    // is dropped), every other character as is.
    void Compose(cIGZLogRecord *record);
    // 0xc9d807 (ret 8): appends the field `code` names (N M G L F D t e c p f r C R %) of the record; unknown codes
    // append nothing.
    void Expand(cIGZLogRecord *record, char code);
    // 0xc9d3bb (ret 4; `this` not read): the format index of a level: 2 -> 0, 3 -> 1, 4 -> 2, 5 -> 4, 6 -> 3, any
    // other -1.
    static int32_t __stdcall LevelIndex(int32_t level);

    // (cRZUnknown's reference count at +0x08)
    cRZString mName;                    // 0x00c
    cRZString mFormats[5];              // 0x02c the format texts
    cRZString mPresets[5];              // 0x0cc the presets they came from
    cRZString mOutput;                  // 0x16c what Format composed
    cRZString mScratch;                 // 0x18c numbers are printed here first
    cLogTimestamp *mTimestamp = nullptr; // 0x1ac
    cRZCriticalSection mLock;           // 0x1b0
    AliasMap *mAliases = nullptr;       // 0x1b8
};
static_assert(sizeof(cGZLogFormatterText) == cGZLogFormatterText::kSize, "cGZLogFormatterText size");
static_assert(offsetof(cGZLogFormatterText, mRefCount) == 8 && offsetof(cGZLogFormatterText, mName) == 0xc, "cGZLogFormatterText layout: cRZUnknown at +4");
static_assert(offsetof(cGZLogFormatterText, mFormats) == 0x2c && offsetof(cGZLogFormatterText, mPresets) == 0xcc, "cGZLogFormatterText layout");
static_assert(offsetof(cGZLogFormatterText, mOutput) == 0x16c && offsetof(cGZLogFormatterText, mScratch) == 0x18c, "cGZLogFormatterText layout");
static_assert(offsetof(cGZLogFormatterText, mTimestamp) == 0x1ac && offsetof(cGZLogFormatterText, mLock) == 0x1b0 && offsetof(cGZLogFormatterText, mAliases) == 0x1b8, "cGZLogFormatterText layout");

// 0xc6aa35 (ownerless, __cdecl): the executable's "__export__GetMemoryReport" export (GetModuleHandleA(null),
// GetProcAddress, through the game's import slots) called with no arguments (a tail jump); null without one.
// The object "__export__GetMemoryReport" hands back. The game's executable has no such export, so nothing implements
// it; the formatter's 'R' (Expand, 0xc9d807), the only caller of MemoryReport (0xc6aa35), would use slot 9 alone: (the
// formatter's scratch string, 9, 0x39, 0), after which the scratch string is appended.
class cIUnidentifiedMemoryReport {
public:
    // Slots 0-8: never called (Expand uses slot 9 only, and nothing else gets the object); their arguments and
    // results are unknown, so they are declared without either.
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void Print(cRZString *out, uint32_t unidentified1, uint32_t unidentified2, uint32_t unidentified3) = 0; // slot 9
};
cIUnidentifiedMemoryReport *__cdecl MemoryReport();

// nGZLog::cGZLogFilterGroupLevels (0x54 bytes, constructor 0xc9c113). Game vtables 0xeb46f0 (+0) and 0xeb4720 (the
// cRZUnknown at +4: QueryInterface thunk 0xc9e02d, destructor thunk 0xc9c9cf). Levels compare signed; a smaller level
// is more important.
class cGZLogFilterGroupLevels : public cIGZLogFilterGroupLevels, public cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kVTable = 0xeb46f0;
    static constexpr uint32_t kUnknownVTable = 0xeb4720;
    static const void *OwnVTable();        // ours, +0
    static const void *OwnUnknownVTable(); // ours, +4

    cGZLogFilterGroupLevels() = default;   // 0xc9c113
    ~cGZLogFilterGroupLevels() override;   // 0xc9c724; deleting 0xc9c9ef (sized delete, 0x54)
    cGZLogFilterGroupLevels(const cGZLogFilterGroupLevels &) = delete;
    cGZLogFilterGroupLevels &operator=(const cGZLogFilterGroupLevels &) = delete;

    // cIGZUnknown (both faces)
    // 0xc9dff2: a null ppv fails; cIGZLogFilter's and cIGZLogFilterGroupLevels's ids hand out this, else the base's.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZLogFilter (lane LY)
    // Slot 3 (0x2b5d40, a body folded across classes, not hooked): Accept, through this object's vtable.
    bool AcceptFirst(cIGZLogRecord *record) override;
    // Slot 4, 0xc9dbfb (ret 4): true when the record's level is at most the AnyGroup level and at most the level of
    // the record's group (GroupLevel, through this object's vtable); the record's level is read again for the second
    // test.
    bool Accept(cIGZLogRecord *record) override;
    // Slot 5, 0xc9e96e (ret 4): writes the filter as configuration text: "logFilter <name>", then a
    // "logFilterLevel <name> <group> <level name>" line for AnyGroup, NoGroup and every group in the level table (in
    // its list order).
    void Write(cIGZOStream *stream) override;
    // Slot 6 (0xc1f263, a body folded across classes, not hooked): the name's text assigned; returns that string.
    std::string *SetName(const char *name) override;
    // Slot 7 (shared 0xc9dd2e, not hooked): the name's text.
    const char *Name() override;
    // Slot 8, 0xc9cf67: a new filter with this one's two levels and level table; the name is not copied.
    cGZLogFilterGroupLevels *Clone() override;

    // cIGZLogFilterGroupLevels
    // Slot 9, 0xc9cbf2 (ret 8): "AnyGroup" and "NoGroup" (the game's texts, compared case-insensitively) set those
    // levels; any other group's level goes into the table.
    void SetGroupLevel(const char *group, int32_t level) override;
    // Slot 10, 0xc9d322 (ret 4): the group's level from the table, else the NoGroup level.
    int32_t GroupLevel(const char *group) override;

    // (cRZUnknown's reference count at +0x08)
    cRZString mName;             // 0x0c
    int32_t mNoGroupLevel = 0;   // 0x2c
    int32_t mAnyGroupLevel = 7;  // 0x30
    LevelMap mLevels;            // 0x34 group -> level
};
static_assert(sizeof(cGZLogFilterGroupLevels) == cGZLogFilterGroupLevels::kSize, "cGZLogFilterGroupLevels size");
static_assert(offsetof(cGZLogFilterGroupLevels, mRefCount) == 8 && offsetof(cGZLogFilterGroupLevels, mName) == 0xc, "cGZLogFilterGroupLevels layout: cRZUnknown at +4");
static_assert(offsetof(cGZLogFilterGroupLevels, mNoGroupLevel) == 0x2c && offsetof(cGZLogFilterGroupLevels, mAnyGroupLevel) == 0x30, "cGZLogFilterGroupLevels layout");
static_assert(offsetof(cGZLogFilterGroupLevels, mLevels) == 0x34, "cGZLogFilterGroupLevels layout");

// The hook rows' entry points for the three (src/hook/tables/nGZLog.cpp): `this` in ecx (the primary, or the
// cRZUnknown face for the +4 thunks) and the dummy edx, each running the member qualified, never through the object's
// vtable.
struct cGZLogRecordAdapters {
    static cGZLogRecord *__fastcall Construct(void *memory);
    static void __fastcall Destruct(cGZLogRecord *self);
    static cGZLogRecord *__fastcall DeletingDestructor(cGZLogRecord *self, void *, uint32_t flags);
    static cGZLogRecord *__fastcall DeletingDestructorThunk(cRZUnknown *face, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cGZLogRecord *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall QueryInterfaceThunk(cRZUnknown *face, void *, uint32_t riid, void **ppv);
};
struct cGZLogFormatterTextAdapters {
    static cGZLogFormatterText *__fastcall Construct(void *memory);
    static void __fastcall Destruct(cGZLogFormatterText *self);
    static cGZLogFormatterText *__fastcall DeletingDestructor(cGZLogFormatterText *self, void *, uint32_t flags);
    static cGZLogFormatterText *__fastcall DeletingDestructorThunk(cRZUnknown *face, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cGZLogFormatterText *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall QueryInterfaceThunk(cRZUnknown *face, void *, uint32_t riid, void **ppv);
    static void __fastcall SetFormat(cGZLogFormatterText *self, void *, int32_t level, const char *preset);
    static cRZString *__fastcall Format(cGZLogFormatterText *self, void *, cIGZLogRecord *record);
    static void __fastcall Write(cGZLogFormatterText *self, void *, cIGZOStream *stream);
    static std::string *__fastcall SetName(cGZLogFormatterText *self, void *, const char *name);
    static cGZLogFormatterText *__fastcall Clone(cGZLogFormatterText *self);
};
struct cGZLogFilterGroupLevelsAdapters {
    static cGZLogFilterGroupLevels *__fastcall Construct(void *memory);
    static void __fastcall Destruct(cGZLogFilterGroupLevels *self);
    static cGZLogFilterGroupLevels *__fastcall DeletingDestructor(cGZLogFilterGroupLevels *self, void *, uint32_t flags);
    static cGZLogFilterGroupLevels *__fastcall DeletingDestructorThunk(cRZUnknown *face, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cGZLogFilterGroupLevels *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall QueryInterfaceThunk(cRZUnknown *face, void *, uint32_t riid, void **ppv);
    static bool __fastcall Accept(cGZLogFilterGroupLevels *self, void *, cIGZLogRecord *record);
    static void __fastcall Write(cGZLogFilterGroupLevels *self, void *, cIGZOStream *stream);
    static cGZLogFilterGroupLevels *__fastcall Clone(cGZLogFilterGroupLevels *self);
    static void __fastcall SetGroupLevel(cGZLogFilterGroupLevels *self, void *, const char *group, int32_t level);
    static int32_t __fastcall GroupLevel(cGZLogFilterGroupLevels *self, void *, const char *group);
};

// ---- The output back ends -------------------------------------------------------------------------------------

// The output back end base, nGZLog::cOutputBackEnd (0x44 bytes, constructor 0xc9f372, destructor 0xc9f3a8, deleting
// 0xc9f3e6). Vtable 0xeb4b48, which the four back ends share up to their own slots 5 (output a record) and 21 (flush).
// The one-line accessors (slots 1, 6-9, 12, 13, 15-17, 21-23) are shared bodies, not hooked. Members in
// src/rz/nGZLogOutput.cpp; the small slots (0, 2, 3, 4, 10, 11, 14, 18, 20) in src/rz/nGZLogBackEndSlots.size.cpp.
class cOutputBackEnd : public cIOutputBackEnd {
public:
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kVTable = 0xeb4b48;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    cOutputBackEnd();                       // 0xc9f372: nothing held, interval 1, the rest cleared
    ~cOutputBackEnd() noexcept(false) override; // 0xc9f3a8: the text, then the formatter, filter and stream released
    cOutputBackEnd(const cOutputBackEnd &) = delete;
    cOutputBackEnd &operator=(const cOutputBackEnd &) = delete;

    // Slot 0, 0xc9f4b9 (ret 8): matches the ids 1 and kIid (this stored, AddRef through slot 1); no null check.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1 (shared 0x148fb0)
    // Slot 2, 0xc9f4dd: above 1 (signed) the count drops and is returned; otherwise the deleting destructor and 0.
    uint32_t Release() override;
    // Slots 3 and 4, 0xc9f45b / 0xc9f484 (ret 4): false when disabled or without a formatter; with a filter, its
    // answer (its slot 3 or 4) for the record (the write path's accept test). The filter's slot 3 is a body folded
    // across classes that jumps to its own slot 4.
    bool AcceptFirst(cIGZLogRecord *record) override;
    bool Accept(cIGZLogRecord *record) override;
    cIGZLogFormatter *Formatter() override { return mFormatter.Get(); }
    void SetFormatter(cIGZLogFormatter *formatter) override { mFormatter = formatter; }
    cIGZLogFilter *Filter() override { return mFilter.Get(); }
    void SetFilter(cIGZLogFilter *filter) override { mFilter = filter; }
    // Slot 10, 0xc9f4f4 (ret 4): the name's text assigned (std::string::assign); returns that string.
    std::string *SetName(const char *name) override;
    // Slot 11, 0xc9f4ad: the name's text.
    const char *Name() override;
    void SetEnabled(uint8_t enabled) override { mEnabled = enabled; }
    uint8_t Enabled() override { return mEnabled; }
    // Slot 14, 0xc9f4fc (ret 4): the synch byte.
    void SetSynchronous(uint8_t synchronous) override;
    uint8_t Synchronous() override { return mSynchronous; }
    void SetFlushInterval(int32_t interval) override { mInterval = interval; }
    int32_t FlushInterval() override { return mInterval; }
    // Slot 18, 0xc9f446: counts a record; true when the count before it is a multiple of the flush interval.
    bool FlushDue() override;
    // Slot 19, 0xc9f506 (ret 4): writes "logReporterProp <name> -formatter <name> -filter <name> -flush <interval>
    // -synch <true|false> -enabled <true|false>\n" to the stream; a missing formatter or filter writes "\"\"".
    void WriteConfig(cIGZOStream *stream) override;
    // Slot 20, 0xc9f405 (ret 4): the filter's level for a group (its group-levels face, slot 10); 0 without a filter.
    int32_t GroupLevel(const char *group) override;
    void Flush() override {} // slot 21 (shared 0x140fe0): nothing
    uint32_t LastTime() override { return mLastTime; }
    void SetLastTime(uint32_t time) override { mLastTime = time; }

    uint32_t mRefCount = 0;                    // 0x04
    cRZAutoRefCount<cIGZOStream> mStream;      // 0x08 where the records go (the default back end)
    cRZAutoRefCount<cIGZLogFilter> mFilter;    // 0x0c
    cRZAutoRefCount<cIGZLogFormatter> mFormatter; // 0x10
    cRZString mText;                           // 0x14 the back end's name
    uint8_t mEnabled = 0;                      // 0x34
    uint8_t mSynchronous = 0;                  // 0x35 ("synch")
    int32_t mInterval = 1;                     // 0x38 flush every N records
    uint32_t mCounter = 0;                     // 0x3c records counted by FlushDue
    uint32_t mLastTime = 0;                    // 0x40 the time of the last record given (slots 22 / 23)
};

// nGZLog::cDefaultOutputBackEnd (0x44 bytes, vtable 0xeb4c08): writes each record's text to a stream.
class cDefaultOutputBackEnd : public cOutputBackEnd {
public:
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kVTable = 0xeb4c08;
    static const void *OwnVTable();

    // 0xc9f5df (ret 8): the base, the name set (the base's SetName, called directly), the stream held.
    cDefaultOutputBackEnd(const char *name, cIGZOStream *stream);
    ~cDefaultOutputBackEnd() noexcept(false) override; // 0xc9f65e; deleting 0xc9f683 (sized delete, 0x44)

    // Slot 5, 0xc9f6c1 (ret 4): with a stream: the formatter's text for the record (its slot 4) to the stream (slot
    // 15); a failed write drops the stream and turns this back end off (own slot 12 with 0); otherwise, when own
    // slot 18 says so, the stream is flushed (slot 3). The formatter is not checked: Accept turned records away
    // without one.
    void Output(cIGZLogRecord *record) override;
};

// nGZLog::cGZLogFileOutputBackEnd (0x68 bytes, vtable 0xeb4c70): the default back end on a log file (cRZOFStream).
class cGZLogFileOutputBackEnd : public cDefaultOutputBackEnd {
public:
    static constexpr uint32_t kSize = 0x68;
    static constexpr uint32_t kVTable = 0xeb4c70;
    static const void *OwnVTable();

    // 0xc9f60a (ret 0x10): unless deferOpen, opens `path` now (new cRZOFStream from a char string: text mode, order 0,
    // no auto flush, `append`); then the default back end with that stream, an empty mPath and mDeferOpen.
    // ORIGINAL-BUG: neither mPath nor mAppend is given the arguments: a deferred open (slot 5 or 25) opens an empty
    // path. The original leaves +0x64 as the allocation had it, so its append mode is indeterminate; ours zeroes
    // mAppend (no append) rather than read an uninitialised byte.
    cGZLogFileOutputBackEnd(const char *name, const char *path, uint8_t append, uint8_t deferOpen);
    ~cGZLogFileOutputBackEnd() noexcept(false) override; // 0xc9f669; deleting 0xc9f6a2 (sized delete, 0x68)

    // Slot 5, 0xc9f716 (ret 4): with mDeferOpen and no stream yet, opens mPath (OpenStream) and holds it; then
    // the default back end's Output.
    void Output(cIGZLogRecord *record) override;
    // Slot 25, 0xc9f763: unless mAppend is set and a stream is open, drops the stream and opens mPath again.
    virtual void Reopen();

    // new cRZOFStream on mPath (text mode, order 0, no auto flush, mAppend).
    cRZOFStream *OpenStream();

    cRZString mPath;          // 0x44 left empty by the constructor
    uint8_t mAppend = 0;      // 0x64 the original's constructor never writes it (see above)
    uint8_t mDeferOpen;       // 0x65
};

// nGZLog::cW32CaptionOutputBackEnd (0x6c bytes, constructor 0xc9b998, vtable 0xeb4508): shows the last record in the
// main window's caption. The caption is set from the log thread (Output) and shown on the main thread (Flush).
class cW32CaptionOutputBackEnd : public cOutputBackEnd {
public:
    static constexpr uint32_t kSize = 0x6c;
    static constexpr uint32_t kVTable = 0xeb4508;
    static const void *OwnVTable();

    // 0xc9b998 (ret 4): the base, the caption and the lock, then the name set (the base's SetName, called directly).
    explicit cW32CaptionOutputBackEnd(const char *name);
    ~cW32CaptionOutputBackEnd() noexcept(false) override; // 0xc9b9c7; deleting 0xc9b9ef (sized delete, 0x6c)

    // Slot 5, 0xc9baa4 (ret 4): under the lock: the caption = the formatter's text for the record (its slot 4),
    // cut to 0x50 characters, line breaks made spaces.
    void Output(cIGZLogRecord *record) override;
    // Slot 21, 0xc9ba0e: under the lock, with a caption: the framework is asked for its Win32 face (0x23ea70a1); a
    // main window that is set and IsWindow gets the caption (SetWindowTextA), which is then emptied.
    void Flush() override;

    cRZString mCaption;        // 0x44
    cRZCriticalSection mLock;  // 0x64
};

static_assert(sizeof(cOutputBackEnd) == cOutputBackEnd::kSize, "cOutputBackEnd size");
static_assert(offsetof(cOutputBackEnd, mRefCount) == 0x04 && offsetof(cOutputBackEnd, mStream) == 0x08, "cOutputBackEnd layout");
static_assert(offsetof(cOutputBackEnd, mFilter) == 0x0c && offsetof(cOutputBackEnd, mFormatter) == 0x10, "cOutputBackEnd layout");
static_assert(offsetof(cOutputBackEnd, mText) == 0x14 && offsetof(cOutputBackEnd, mEnabled) == 0x34, "cOutputBackEnd layout");
static_assert(offsetof(cOutputBackEnd, mSynchronous) == 0x35 && offsetof(cOutputBackEnd, mInterval) == 0x38, "cOutputBackEnd layout");
static_assert(offsetof(cOutputBackEnd, mCounter) == 0x3c && offsetof(cOutputBackEnd, mLastTime) == 0x40, "cOutputBackEnd layout");
static_assert(sizeof(cDefaultOutputBackEnd) == cDefaultOutputBackEnd::kSize, "cDefaultOutputBackEnd size");
static_assert(sizeof(cGZLogFileOutputBackEnd) == cGZLogFileOutputBackEnd::kSize, "cGZLogFileOutputBackEnd size");
static_assert(offsetof(cGZLogFileOutputBackEnd, mPath) == 0x44 && offsetof(cGZLogFileOutputBackEnd, mAppend) == 0x64, "cGZLogFileOutputBackEnd layout");
static_assert(offsetof(cGZLogFileOutputBackEnd, mDeferOpen) == 0x65, "cGZLogFileOutputBackEnd layout");
static_assert(sizeof(cW32CaptionOutputBackEnd) == cW32CaptionOutputBackEnd::kSize, "cW32CaptionOutputBackEnd size");
static_assert(offsetof(cW32CaptionOutputBackEnd, mCaption) == 0x44 && offsetof(cW32CaptionOutputBackEnd, mLock) == 0x64, "cW32CaptionOutputBackEnd layout");

// The hook rows' entry points for the back ends' virtual slots and deleting destructors (src/hook/tables/nGZLog.cpp):
// `this` in ecx and the dummy edx, each running the member qualified, never through the object's vtable. The
// constructors and destructors are hooked at their own symbols (the extern "C" names at the end of this header).
struct cOutputBackEndAdapters {
    static cOutputBackEnd *__fastcall DeletingDestructor(cOutputBackEnd *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cOutputBackEnd *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(cOutputBackEnd *self);
    static bool __fastcall AcceptFirst(cOutputBackEnd *self, void *, cIGZLogRecord *record);
    static bool __fastcall Accept(cOutputBackEnd *self, void *, cIGZLogRecord *record);
    static std::string *__fastcall SetName(cOutputBackEnd *self, void *, const char *name);
    static const char *__fastcall Name(cOutputBackEnd *self);
    static void __fastcall SetSynchronous(cOutputBackEnd *self, void *, uint8_t synchronous);
    static bool __fastcall FlushDue(cOutputBackEnd *self);
    static void __fastcall WriteConfig(cOutputBackEnd *self, void *, cIGZOStream *stream);
    static int32_t __fastcall GroupLevel(cOutputBackEnd *self, void *, const char *group);
};
struct cDefaultOutputBackEndAdapters {
    static cDefaultOutputBackEnd *__fastcall DeletingDestructor(cDefaultOutputBackEnd *self, void *, uint32_t flags);
    static void __fastcall Output(cDefaultOutputBackEnd *self, void *, cIGZLogRecord *record);
};
struct cGZLogFileOutputBackEndAdapters {
    static cGZLogFileOutputBackEnd *__fastcall DeletingDestructor(cGZLogFileOutputBackEnd *self, void *, uint32_t flags);
    static void __fastcall Output(cGZLogFileOutputBackEnd *self, void *, cIGZLogRecord *record);
    static void __fastcall Reopen(cGZLogFileOutputBackEnd *self);
};
struct cW32CaptionOutputBackEndAdapters {
    static cW32CaptionOutputBackEnd *__fastcall DeletingDestructor(cW32CaptionOutputBackEnd *self, void *, uint32_t flags);
    static void __fastcall Output(cW32CaptionOutputBackEnd *self, void *, cIGZLogRecord *record);
    static void __fastcall Flush(cW32CaptionOutputBackEnd *self);
};

// nGZLog::cRZStdAdapter (0x34 bytes, vtable 0xeb47d8): a text stream that sends what is written to it to the log
// service under its name. SetupLogging (0xc29d5a) registers two with the framework, "StdOut" (target 0) and "StdErr"
// (target 1). The base constructors (0x1b4f60 cRZOStream, 0x1b4fab cRZTextOStream) are ours by inheritance.
class cRZStdAdapter : public cRZTextOStream {
public:
    static constexpr uint32_t kVTable = 0xeb47d8;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    // 0xc9c2e2 (ret 8): the text stream, then the target and the name.
    cRZStdAdapter(uint32_t target, const char *name);
    // 0xc9c829: the name, then cRZTextOStream's destructor. The deleting destructor (slot 21, 0xc9ca79) frees 0x34.
    ~cRZStdAdapter() noexcept(false) override;

    // Slot 3 (0x140fe0, shared, not hooked): nothing. The original leaves eax as it found it; ours answers 0.
    uint32_t Flush() override;
    // Slot 14, 0xc9e523 (ret 4): writes `text` to the log service: the service is asked for (0x1bf8fb) and, when
    // there is one, gets the record through its cIService slot 28 (no file or line, the name as the group, level 4
    // for target 0 and 2 otherwise, `text` as the format with no arguments); 1, or 0 without a service. The service
    // reference is released (0x1be5d1) either way.
    uint8_t SetRZCharStr(const char *text) override;

    uint32_t Target() const { return mTarget; }
    const cRZString &Name() const { return mName; }

private:
    uint32_t mTarget; // 0x10: 0 for StdOut, 1 for StdErr (the offsets are checked in the constructor)
    cRZString mName;  // 0x14: the log group the text goes to
};
static_assert(sizeof(cRZStdAdapter) == 0x34, "cRZStdAdapter is 0x34 bytes");

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx), qualified calls.
struct cRZStdAdapterAdapters {
    static cRZStdAdapter *__fastcall DeletingDestructor(cRZStdAdapter *self, void *, uint32_t flags);
    static uint8_t __fastcall SetRZCharStr(cRZStdAdapter *self, void *, const char *text);
};

// ---- The service -------------------------------------------------------------------------------

// nGZLog::cService (0xfc bytes; id 0x09b69c4e, priority 0x89543f) in the standalone shape (docs/standalone-shape.md):
// the compiler emits the three vtables (the game's: 0xeb4620 cIGZSystemService, 0xeb4658 cRZUnknownMT at +4, 0xeb4674
// cIService at +0x1c) and the adjustor thunks. The constructor (0xc9c309) builds the record pool, the default formatter
// and filter, the alias table of format names, and starts the asynchronous output thread; it is hooked to
// cServiceAdapters::Construct and our caller (cTSAppFW::AddApplicationServicesHere) builds the class directly.
// Named cService here (see the file comment).
class cService : public rz::cRZSystemService, public cIService {
public:
    static constexpr uint32_t kSize = 0xfc;
    static constexpr uint32_t kServiceId = 0x09b69c4e;
    static constexpr uint32_t kPriority = 0x89543f;
    static constexpr uint32_t kVTable = 0xeb4620;
    static constexpr uint32_t kUnknownVTable = 0xeb4658;
    static constexpr uint32_t kServiceVTable = 0xeb4674;
    static const void *OwnVTable();        // ours, +0
    static const void *OwnServiceVTable(); // ours, the cIService face (+0x1c)

    using OutputList = std::vector<cRZAutoRefCount<cIOutputBackEnd>>;
    using FilterList = std::vector<cRZAutoRefCount<cIGZLogFilter>>;
    using FormatterList = std::vector<cRZAutoRefCount<cIGZLogFormatter>>;
    using RecordList = std::vector<cGZLogRecord *>;

    cService(); // 0xc9c309
    // 0xc9c843: the default formatter dropped; every queued record and every pooled one released (no null check);
    // the alias table, the process probe (no null check) and the time stamp deleted; then the members back to front
    // (the pool's buffer, two locks, the nesting map, the thread, the signal, two locks, the default filter, formatter
    // and +0x84 released when set, the three lists, the queue's buffer, the name table, the first lock) and the
    // cRZSystemService base. Deleting: 0xc9ca98 (+4 slot 3, thunk 0xc9c9e7).
    ~cService() noexcept override;
    cService(const cService &) = delete;
    cService &operator=(const cService &) = delete;

    // cIGZUnknown, every face (the +4 / +0x1c ones through the compiler's thunks: QueryInterface 0xc9e0d2 / 0xc9e0da)
    // 0xc9e0a7 (ret 8): id 0x09b69c46 stores the cIService face (null stays null) without a null check on ppv and
    // AddRefs; other ids go to cRZSystemService::QueryInterface.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // shared 0x1cc320 (the service part's)
    uint32_t Release() override; // shared 0x1cd7a0 (the service part's)

    // cIGZSystemService
    // 0xc9db60 (slot 8): once only (mRegisteredForTick), adds this to the framework's tick list. Always true.
    bool Init() override;
    // 0xc9e82f (slot 9): StopOutputThread, takes this off the tick list if it was put there, then empties the three
    // lists under the output lock. Always true.
    bool Shutdown() override;
    // 0xc9dd3a (slot 10, ret 4): SetFrame (cIService slot 26) with the argument, then FlushOutputs (slot 29), both
    // through the table. Always true.
    bool OnTick(uint32_t frame) override;

    // cIService
    // Slots 3 (0xc9e943, ret 4) and 4 (0xc9dd21, ret 4): LevelText and ParseLevelText.
    const char *LevelName(int32_t level) override;
    int32_t ParseLevelName(const char *text) override;
    // Slot 5, 0xc9ceda (ret 8): AliasMap::Add on the service's alias table.
    void AddAlias(const char *key, const char *value) override;
    // Slots 6 (0xc9cb65) and 10 (0xc9caf5) (ret 4): when no formatter (filter) of that name exists, makes one (its
    // name set; a formatter also gets the alias table and time stamp), holds a reference across adding it to the list
    // (so the list's copy is the only reference left), and returns.
    void AddFormatter(const char *name) override;
    // Slot 7, 0xc9e3ea (ret 0xc): formatter `name`, held across its SetFormat(index, format).
    void SetFormatterFormat(const char *name, uint32_t index, const char *format) override;
    void SetLevelLimit(uint32_t level) override; // shared_vf_14a260 (+0x24 of the service = +8 of the face)
    // Slots 9 (0xc9e2da) and 20 (0xc9e6d7) (ret 0xc): sets `group`'s level on every filter whose name matches
    // `pattern` (RZWildcard::MatchCase, not case-sensitive), or on the filter of every output whose name matches.
    // Filters are asked for cIGZLogFilterGroupLevels first. While mCollectGroups is set, `group` is first recorded
    // in the name table (RecordGroupName). 1 when anything matched (slot 20: any output, even one whose filter
    // declines the interface).
    uint8_t SetFilterGroupLevel(const char *pattern, const char *group, int32_t level) override;
    void AddFilter(const char *name) override;
    // Slot 11, 0xc9cc74 (ret 8): adds the output back end `output` as `name`; 0 (nothing done) when an output of that
    // name (_stricmp) is already listed. The filter is the output's own, else the service's of that name, else a
    // clone of the default filter named `name` and listed; the formatter likewise. The output gets its name, formatter
    // and filter and is enabled, then is listed. All under the output lock; 1.
    uint8_t AddOutput(const char *name, cIOutputBackEnd *output) override;
    // Slot 12, 0xc9d3f5 (ret 8): under the output lock, output `name` is asked for cIOutputBackEnd into *ppv; returns
    // whether it answered, 0 when there is no such output.
    uint8_t QueryOutput(const char *name, void **ppv) override;
    // Slot 13, 0xc9e101 (ret 4): under the output lock, removes the first output called `name`; true when there was one.
    bool RemoveOutput(const char *name) override;
    // Slot 14, 0xc9e0e2: under the output lock, empties the list of outputs. Returns what the unlock returns.
    uint32_t ClearOutputs() override;
    // Slots 15 (0xc9e5fb), 18 (0xc9e669) and 19 (0xc9e7f2) (ret 8): output `name`, held across one setter.
    void SetOutputEnabled(const char *name, uint32_t enabled) override;
    // Slots 16 (0xc9e62b) and 17 (0xc9e699) (ret 8): output `name`, held across setting its filter (formatter) to
    // the one called `filter` (`formatter`), looked up after the AddRef; null when there is none.
    void SetOutputFilter(const char *name, const char *filter) override;
    void SetOutputFormatter(const char *name, const char *formatter) override;
    void SetOutputFlushInterval(const char *name, uint32_t interval) override;
    void SetOutputSynchronous(const char *name, uint32_t synchronous) override;
    uint8_t SetOutputGroupLevel(const char *pattern, const char *group, int32_t level) override;
    // Slots 21 and 22, 0xc9ce52 / 0xc9caba: a new default (stream) or log file back end under `name`, given to AddOutput
    // (slot 11, called through the table); its answer.
    uint8_t AddStreamOutput(const char *name, cIGZOStream *stream) override;
    uint8_t AddFileOutput(const char *name, const char *path, uint8_t append, uint8_t deferOpen) override;
    // Lane LZ (src/rz/nGZLogLifetime.size.cpp). Slot 23, 0xc9d505 (ret 4): turns the file name `name` into a
    // time-stamped one: "<stem> <date> <clock>.<extension>", the date ("%Y/%m/%d") with '/' and the clock
    // ("%H:%M:%S:mmm") with ':' written as '.', from a copy of the service's time stamp. The extension is the text from
    // the last '.' on (the dot included, so the result has two); the stem loses the character before that dot.
    void TimestampedName(cIGZString *name) override;
    // Slot 24, 0xc9eded (ret 4; a thunk to the body at 0xc9edf5): the configuration text on `stream`: the group names
    // (name lock) and presets, then every formatter's and filter's own text, then every output's (output lock), each
    // section under its header line.
    void WriteConfig(cIGZOStream *stream) override;
    // Slot 25, 0xc9d374 (ret 8): does nothing for a null callback; otherwise, under the name lock, calls
    // callback(arg, name) for every name in the name table, in the table's list order.
    void EnumerateNames(void *arg, NameCallback callback) override;
    void SetFrame(uint32_t frame) override; // shared_vf_470710 (+0xc0 of the service = +0xa4 of the face)
    // Slot 27, 0xc9db7e (ret 8): unless the level is above the limit (signed) or logging is off (the game's byte
    // global), a record on the stack (SetLevel(level, group)) is offered, under the output lock, to each output
    // (AcceptFirst) until one answers nonzero. 1 when one did.
    uint8_t Log(const char *group, int32_t level) override;
    // Lane LZ. Slot 28, 0xc9dd56 (ret 0x18): the write path. Nothing unless the service runs; the group is recorded in
    // the name table while mCollectGroups is set; nothing unless Log (slot 27) accepts (group, level), nor on the
    // output thread itself. Per thread a nesting count (mNesting, its lock) bounds re-entry by the game's dword global
    // 0x1085da4. Otherwise WriteRecord. The writing (constructing) thread then flushes (slot 29).
    void Write(const char *file, uint32_t line, const char *group, int32_t level, const char *format,
               va_list args) override;
    // Slot 29, 0xc9d04d: under the output lock, every output's Flush in order. Returns what the unlock returns.
    uint32_t FlushOutputs() override;

    // 0xc9e8eb (__cdecl): the text for a log level: levels 0, 2, 3, 4, 5, 6 and 7 are "NONE", "ERROR", "WARNING",
    // "ALWAYS", "INFO", "DEBUG" and "ALL" (game string globals); any other level (1 included) gives the game's empty string.
    static const char *__cdecl LevelText(int32_t level);
    // 0xc9dc38 (__cdecl): the level a text names: -1 for null; otherwise the first of those texts (in the order 2, 3,
    // 4, 5, 6, 0, 7) that the argument contains, case-insensitively, or -1.
    static int32_t __cdecl ParseLevelText(const char *text);

    // The lookups by name (ret 4): the first element of the list whose name matches case-insensitively (_stricmp),
    // or null. The end of the list is read again on every pass.
    cIOutputBackEnd *FindOutput(const char *name);     // 0xc9d4bc
    cIGZLogFilter *FindFilter(const char *name);       // 0xc9d2bc
    cIGZLogFormatter *FindFormatter(const char *name); // 0xc9d2ef

    void StartOutputThread(); // 0xc9e880: AddRef this, name the thread, start it on ThreadEntry
    // 0xc9e8b9: clears the running flag, signals the thread, waits for it (no time-out), flushes the outputs (cIService
    // slot 29) and releases this (the reference StartOutputThread took). Returns what the release returns.
    uint32_t StopOutputThread();

    // Lane LZ (src/rz/nGZLogLifetime.size.cpp).
    // 0xc9e159: the output thread's loop. Records its thread id; while running, or while the last pass left records
    // queued, waits on the signal (no time-out) and, when that answers 1, under the queue lock takes as many records as
    // were queued when it started, each from the front: held (AddRef), handed to every output that is not synchronous
    // and accepts it (Accept) for output (Output), each output's calls inside catch(...), under the output lock; then
    // returned to the pool and released. An empty queue resets the signal.
    void OutputThread();
    // 0xc9e8ab (ret 4): the thread procedure StartOutputThread passes: OutputThread on `service`, then 0.
    static uint32_t __stdcall ThreadEntry(void *service);
    // 0xc9d020 (ret 4): under the pool lock the record goes back on the pool's list (push_back).
    void ReturnRecord(cGZLogRecord *record);

private:
    // Records `group` in the name table while mCollectGroups is set, unless it is "NoGroup" or "AnyGroup" (inlined in
    // slots 9 and 20).
    void RecordGroupName(const char *group);
    // Slot 28's record: the number, text, times and frame, offered to every output (inlined in 0xc9dd56).
    void WriteRecord(const char *file, uint32_t line, const char *group, int32_t level, const char *format, va_list args,
                     uint32_t threadId);

public:
    // The declaration order is the original's construction order, so the compiler's destruction order is the
    // original's too.
    bool mRegisteredForTick = false;           // 0x20 Init put this on the framework's tick list
    uint32_t mLevelLimit = 7;                  // 0x24 the level Log accepts up to (SetLevelLimit)
    cRZCriticalSection mNamesLock;             // 0x28 the name table and the alias table's presets
    NameSet mNames;                            // 0x30 group names seen
    uint32_t mQueueCount = 0;                  // 0x50
    RecordList mQueue;                         // 0x54 reserved for 2 * mRecordCount entries, left empty
    OutputList mOutputs;                       // 0x60
    FilterList mFilters;                       // 0x6c
    FormatterList mFormatters;                 // 0x78
    // Unused: the constructor (0xc9c309) clears this reference and the destructor (0xc9c843) releases it; nothing sets
    // it.
    cRZAutoRefCount<cIGZUnknown> mUnidentified84; // 0x84
    cRZAutoRefCount<cIGZLogFormatter> mFormatter; // 0x88 the default formatter (cGZLogFormatterText)
    cRZAutoRefCount<cIGZLogFilter> mFilter;       // 0x8c the default filter (cGZLogFilterGroupLevels)
    cRZCriticalSection mOutputsLock;           // 0x90 the three lists
    uint32_t mThreadId;                        // 0x98 the constructing thread
    uint32_t mOutputThreadId;                  // 0x9c cleared
    cRZCriticalSection mQueueLock;             // 0xa0
    cRZThreadSignal mSignal{1};                // 0xa8 a manual-reset event (the output thread resets it when the queue empties)
    cRZThread mThread;                         // 0xb0
    bool mOutputRunning;                       // 0xb8 set at the end of the constructor
    int32_t mRecordCount = 100;                // 0xbc
    uint32_t mFrame = 0;                       // 0xc0 (SetFrame)
    std::map<uint32_t, uint32_t> mNesting;     // 0xc4 per thread id, how deep Write is
    cRZCriticalSection mNestingLock;           // 0xcc
    cLogTimestamp *mTimestamp;                 // 0xd4
    cLogProcessInfo *mProcessInfo;             // 0xd8
    uint32_t mRecordNumber;                    // 0xdc cleared
    cRZCriticalSection mPoolLock;              // 0xe0
    RecordList mRecords;                       // 0xe8 the record pool (mRecordCount cGZLogRecord, each AddRef'd once)
    bool mCollectGroups = true;                // 0xf4 group names given to the write path and the level setters are recorded
    AliasMap *mAliases;                        // 0xf8 format name -> format text
};
static_assert(sizeof(cService) == cService::kSize, "cService size");
static_assert(offsetof(cService, mServiceId) == 0xc && offsetof(cService, mRegisteredForTick) == 0x20, "cService layout: the service part at +0");
static_assert(offsetof(cService, mLevelLimit) == 0x24 && offsetof(cService, mUnidentified84) == 0x84 && offsetof(cService, mOutputRunning) == 0xb8, "cService layout");
static_assert(offsetof(cService, mFrame) == 0xc0 && offsetof(cService, mCollectGroups) == 0xf4, "cService layout");
static_assert(offsetof(cService, mNames) == 0x30 && offsetof(cService, mQueue) == 0x54 && offsetof(cService, mOutputs) == 0x60, "cService layout");
static_assert(offsetof(cService, mFormatter) == 0x88 && offsetof(cService, mOutputsLock) == 0x90 && offsetof(cService, mSignal) == 0xa8, "cService layout");
static_assert(offsetof(cService, mThread) == 0xb0 && offsetof(cService, mNesting) == 0xc4 && offsetof(cService, mTimestamp) == 0xd4, "cService layout");
static_assert(offsetof(cService, mRecords) == 0xe8 && offsetof(cService, mAliases) == 0xf8, "cService layout");

// 0xc9d22a (__cdecl): `format` printed into `buffer` (_vsnprintf). A text of exactly `size` characters (no room
// for the NUL) is printed again into a new block (malloc) of size + 1; a -1 answer (too long) prints into blocks
// of twice the size (the previous one freed) until it fits or the size reaches 100000 (the last attempt's block
// is returned anyway). Returns the text's buffer.
char *__cdecl FormatText(char *buffer, uint32_t size, const char *format, va_list args);

// The hooks' entry points for the class's members (docs/standalone-shape.md): `this` in ecx, the dummy edx, qualified
// calls. The cIService slots take that face (the service is at face - 0x1c).
struct cServiceAdapters {
    static cService *__fastcall Construct(void *memory, void *);                     // 0xc9c309
    static void __fastcall Destruct(cService *self, void *);                         // 0xc9c843
    static cService *__fastcall DeletingDestructor(cService *self, void *, uint32_t flags); // 0xc9ca98
    static cService *__fastcall DeletingDestructorFromUnknown(rz::cRZUnknownMT *unknown, void *, uint32_t flags); // 0xc9c9e7
    static bool __fastcall QueryInterface(cService *self, void *, uint32_t riid, void **ppv);   // 0xc9e0a7
    static bool __fastcall QueryInterfaceFromUnknown(rz::cRZUnknownMT *unknown, void *, uint32_t riid, void **ppv); // 0xc9e0d2
    static bool __fastcall QueryInterfaceFromService(cIService *face, void *, uint32_t riid, void **ppv); // 0xc9e0da
    static bool __fastcall Init(cService *self, void *);                             // 0xc9db60
    static bool __fastcall Shutdown(cService *self, void *);                         // 0xc9e82f
    static bool __fastcall OnTick(cService *self, void *, uint32_t frame);           // 0xc9dd3a
    // 0xc9f33e (ret 8): the library's vector erase, one copy the image's linker folded for all three lists: the
    // elements after `where` are copy-assigned down, the last is destroyed and the list shortens by one; *out
    // receives `where`. The hook row takes the cIGZUnknown instantiation, since the image passes any of the three
    // (references to single-inheritance cIGZUnknown interfaces, the same layout and the same AddRef / Release).
    template <class T>
    static void __fastcall EraseOutput(std::vector<cRZAutoRefCount<T>> *list, void *, cRZAutoRefCount<T> **out,
                                       cRZAutoRefCount<T> *where)
    {
        list->erase(list->begin() + (where - list->data()));
        *out = where;
    }

    static const char *__fastcall LevelName(cIService *face, void *, int32_t level);
    static int32_t __fastcall ParseLevelName(cIService *face, void *, const char *text);
    static void __fastcall AddAlias(cIService *face, void *, const char *key, const char *value);
    static void __fastcall AddFormatter(cIService *face, void *, const char *name);
    static void __fastcall SetFormatterFormat(cIService *face, void *, const char *name, uint32_t index, const char *format);
    static uint8_t __fastcall SetFilterGroupLevel(cIService *face, void *, const char *pattern, const char *group, int32_t level);
    static void __fastcall AddFilter(cIService *face, void *, const char *name);
    static uint8_t __fastcall AddOutput(cIService *face, void *, const char *name, cIOutputBackEnd *output);
    static uint8_t __fastcall QueryOutput(cIService *face, void *, const char *name, void **ppv);
    static bool __fastcall RemoveOutput(cIService *face, void *, const char *name);
    static uint32_t __fastcall ClearOutputs(cIService *face, void *);
    static void __fastcall SetOutputEnabled(cIService *face, void *, const char *name, uint32_t enabled);
    static void __fastcall SetOutputFilter(cIService *face, void *, const char *name, const char *filter);
    static void __fastcall SetOutputFormatter(cIService *face, void *, const char *name, const char *formatter);
    static void __fastcall SetOutputFlushInterval(cIService *face, void *, const char *name, uint32_t interval);
    static void __fastcall SetOutputSynchronous(cIService *face, void *, const char *name, uint32_t synchronous);
    static uint8_t __fastcall SetOutputGroupLevel(cIService *face, void *, const char *pattern, const char *group, int32_t level);
    static uint8_t __fastcall AddStreamOutput(cIService *face, void *, const char *name, cIGZOStream *stream); // 0xc9ce52
    static uint8_t __fastcall AddFileOutput(cIService *face, void *, const char *name, const char *path, uint8_t append,
                                            uint8_t deferOpen);                            // 0xc9caba
    static void __fastcall TimestampedName(cIService *face, void *, cIGZString *name);
    static void __fastcall WriteConfig(cIService *face, void *, cIGZOStream *stream);
    static void __fastcall EnumerateNames(cIService *face, void *, void *arg, NameCallback callback);
    static uint8_t __fastcall Log(cIService *face, void *, const char *group, int32_t level);
    static void __fastcall Write(cIService *face, void *, const char *file, uint32_t line, const char *group, int32_t level,
                                 const char *format, va_list args);
    static uint32_t __fastcall FlushOutputs(cIService *face, void *);
};

} // namespace nGZLog

// cRZStdAdapter's table and constructor / destructor under C names (nGZLogLifetime.size.cpp, /alternatename): the hook rows
// call them directly.
extern "C" const OwnedVTable ts2_nGZLog_cRZStdAdapter_vftable; // ??_7cRZStdAdapter@nGZLog@@6B@
extern "C" const uint8_t nGZLog_cRZStdAdapter_Constructor;      // 0xc9c2e2
extern "C" const uint8_t nGZLog_cRZStdAdapter_Destructor;       // 0xc9c829
inline const void *nGZLog::cRZStdAdapter::OwnVTable() { return &ts2_nGZLog_cRZStdAdapter_vftable; }

// The record's, formatter's and filter's own tables under C names (nGZLog.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_nGZLog_cGZLogRecord_vftable, ts2_nGZLog_cGZLogRecord_unknown_vftable;
extern "C" const OwnedVTable ts2_nGZLog_cGZLogFormatterText_vftable, ts2_nGZLog_cGZLogFormatterText_unknown_vftable;
extern "C" const OwnedVTable ts2_nGZLog_cGZLogFilterGroupLevels_vftable, ts2_nGZLog_cGZLogFilterGroupLevels_unknown_vftable;
inline const void *nGZLog::cGZLogRecord::OwnVTable() { return &ts2_nGZLog_cGZLogRecord_vftable; }
inline const void *nGZLog::cGZLogRecord::OwnUnknownVTable() { return &ts2_nGZLog_cGZLogRecord_unknown_vftable; }
inline const void *nGZLog::cGZLogFormatterText::OwnVTable() { return &ts2_nGZLog_cGZLogFormatterText_vftable; }
inline const void *nGZLog::cGZLogFormatterText::OwnUnknownVTable() { return &ts2_nGZLog_cGZLogFormatterText_unknown_vftable; }
inline const void *nGZLog::cGZLogFilterGroupLevels::OwnVTable() { return &ts2_nGZLog_cGZLogFilterGroupLevels_vftable; }
inline const void *nGZLog::cGZLogFilterGroupLevels::OwnUnknownVTable() { return &ts2_nGZLog_cGZLogFilterGroupLevels_unknown_vftable; }

// The service's own tables at +0 and on its cIService face, under C names (nGZLog.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_nGZLog_cService_vftable, ts2_nGZLog_cService_service_vftable;
inline const void *nGZLog::cService::OwnVTable() { return &ts2_nGZLog_cService_vftable; }
inline const void *nGZLog::cService::OwnServiceVTable() { return &ts2_nGZLog_cService_service_vftable; }

// The output back ends' tables, constructors and destructors under C names (nGZLogOutput.cpp, /alternatename): the
// hook rows call the constructors and destructors directly.
extern "C" const OwnedVTable ts2_nGZLog_cOutputBackEnd_vftable, ts2_nGZLog_cDefaultOutputBackEnd_vftable;
extern "C" const OwnedVTable ts2_nGZLog_cGZLogFileOutputBackEnd_vftable, ts2_nGZLog_cW32CaptionOutputBackEnd_vftable;
extern "C" const uint8_t nGZLog_cOutputBackEnd_Constructor, nGZLog_cOutputBackEnd_Destructor;               // 0xc9f372, 0xc9f3a8
extern "C" const uint8_t nGZLog_cDefaultOutputBackEnd_Constructor, nGZLog_cDefaultOutputBackEnd_Destructor; // 0xc9f5df, 0xc9f65e
extern "C" const uint8_t nGZLog_cGZLogFileOutputBackEnd_Constructor, nGZLog_cGZLogFileOutputBackEnd_Destructor;       // 0xc9f60a, 0xc9f669
extern "C" const uint8_t nGZLog_cW32CaptionOutputBackEnd_Constructor, nGZLog_cW32CaptionOutputBackEnd_Destructor; // 0xc9b998, 0xc9b9c7
inline const void *nGZLog::cOutputBackEnd::OwnVTable() { return &ts2_nGZLog_cOutputBackEnd_vftable; }
inline const void *nGZLog::cDefaultOutputBackEnd::OwnVTable() { return &ts2_nGZLog_cDefaultOutputBackEnd_vftable; }
inline const void *nGZLog::cGZLogFileOutputBackEnd::OwnVTable() { return &ts2_nGZLog_cGZLogFileOutputBackEnd_vftable; }
inline const void *nGZLog::cW32CaptionOutputBackEnd::OwnVTable() { return &ts2_nGZLog_cW32CaptionOutputBackEnd_vftable; }
