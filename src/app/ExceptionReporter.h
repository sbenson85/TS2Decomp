#pragma once
// The game's in-process exception reporter: the object embedded in the application at +0x98 (size
// 0x1ac). It is a plain value object (no vtable of its own; the cRZString at +0 carries the string
// vtable). The layout, the constructor and destructor, the small setters (src/app/AppBase.size.cpp) and the
// helpers they use.
#include "app/AppBase.h"
#include "app/SplitPath.h"
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"
#include "rz/cRZTextFile.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <vector>

struct _CONTEXT;
struct _EXCEPTION_POINTERS;

namespace appbase {

// 0x1c1c8c (__cdecl): the drive and directory of the path in `path` (read through its ToChar slot)
// are handed to `out`'s FromChar(text, length) slot (slot 3). Returns whether that text is not
// empty (al only).
uint8_t __cdecl GetModuleDirectory(cIGZString *path, cIGZString *out);


// 0x1bd001 (__cdecl): removes the process's unhandled-exception filter (sets it to null) and
// terminates the process with exit code 0xffffffff.
void __cdecl RemoveFilterAndTerminate();

// A broadcast listener as the reporter calls it (NotifyListener 0x1bd39f, slot 3). It is a cIGZMessageTarget2: the one the
// game adds is the application itself (cTSAppFW). Declared apart because NotifyListener hands back the whole word that
// DoMessage's bool comes in.
class ExceptionListener : public cIGZUnknown {
public:
    virtual uint32_t DoMessage(void *message) = 0; // slot 3
};

struct ExceptionReporterObject {
    static constexpr uint32_t kSize = 0x1ac;
    static constexpr uint32_t kInstanceGlobal = 0x10caff0; // the game's pointer to the live reporter
    // 0x1bd687 (stdcall, ret 4; mapped, not yet reimplemented): the unhandled-exception filter SetEnabled installs.
    static void *FilterStub();
    static constexpr uint32_t kLevelCount = 6;

    // 0x1ba914 (__thiscall): constructs the reporter in raw memory and installs the unhandled-
    // exception filter (SetEnabled(1)). Returns this.
    ExceptionReporterObject *Construct();
    // 0x1baae3 (__thiscall): removes the filter (SetEnabled(0)), clears the instance global and
    // destroys the members. No deleting version: the object is embedded in the application.
    void Destruct();

    // 0x1bd3d8 (__thiscall, ret 4): installs (enable true) or removes (false) the process-wide
    // unhandled-exception filter through SetUnhandledExceptionFilter, remembering the previous
    // filter and the state; does nothing when already in that state. Only the low byte of the argument
    // is tested. Returns 1 (al).
    uint8_t SetEnabled(uint32_t enable);
    // 0x1bd467 (__thiscall, ret 8): the report and dump names are assigned from the std::strings inside
    // the two cRZStrings given.
    void SetNames(const cRZString *report, const cRZString *dump);
    // 0x1bd48e (__thiscall, ret 4): the byte at +0x19a.
    void SetExecuteHandler(uint8_t value);
    // 0x1baff8 (__thiscall, ret 8): the byte of one report level. The game uses indices 0..5 only.
    void SetLevel(uint32_t index, uint8_t value);

    // 0x1bd42a (__thiscall, ret 4): the directory becomes a copy of the string in `directory`, with a
    // '\\' appended unless its last character is '\\' or '/'.
    // ORIGINAL-BUG: an empty directory makes the check read the byte before the text (for a small
    // string, the top byte of the vtable pointer; no crash, but the result depends on it).
    void SetDirectory(const cRZString *directory);
    // 0x1bac86 (__thiscall, ret 4): keeps a reference-counted listener for the broadcast: AddRef, AddRef again (the list node),
    // appended to the list, Release (one reference stays, held by the list).
    void AddListener(cIGZUnknown *listener);
    // 0x1bac12 (__thiscall, ret 0xc): "label: value" as a line of the report file. The first call
    // writes the "Extra Exception Data" header first. The third argument is unused.
    void AddExtraData(const char *label, const char *value, uint32_t unused);
    // 0x1bb00a (__thiscall): once the header was written, the closing line of that section.
    void WriteExtraDataEnd();
    // 0x1bd339 (__thiscall, ret 4): builds a message with the id, hands it to every listener
    // (0x1bd39f, errors in a listener are swallowed), then releases it.
    void Broadcast(uint32_t id);
    // 0x1bd39f (__thiscall, ret 8): listener->slot 3(message) inside an SEH __try that swallows any
    // exception. The result is the listener's, or unspecified after an exception.
    uint32_t NotifyListener(cIGZUnknown *listener, void *message);
    // 0x1bd49b (__thiscall, app/ReportBlockers.size.cpp): the report and dump file names from the directory, the names
    // and the local time.
    void NameFiles();
    // Writes one line to the report file (mLog).
    void WriteReportLine(const cRZString &text) { mLog.WriteLine(text.mString.c_str(), static_cast<uint32_t>(text.mString.size())); }
    // 0x1bcdd4 (__thiscall, app/ReportWrite.size.cpp): the "Loaded Modules" section.
    uint8_t WriteModules();
    // 0x1bd744 (__thiscall, app/ReportWrite.size.cpp): writes `count` bytes as hex lines to the report.
    void WriteHexDump(uint32_t address, const uint8_t *data, uint32_t count, int32_t groupsPerLine, int32_t bytesPerGroup, int32_t align);
    // 0x1bcc6c (__thiscall, app/ReportWrite.size.cpp): the manual stack walk used when DbgHelp is unavailable.
    void WriteManualCallStack(const _CONTEXT *context);
    // 0x1bd064 (__thiscall, app/ReportWrite.size.cpp): "Instruction data" around the context's instruction pointer.
    void WriteInstructionData(const _CONTEXT *context);
    // 0x1bd1de (__thiscall, app/ReportWrite.size.cpp): "Stack data" around the context's stack pointer.
    void WriteStackData(const _CONTEXT *context);
    // 0x1bc29e (__thiscall, app/ReportFinish.size.cpp): the "Call stack:" section using DbgHelp's StackWalk.
    void WriteCallStack(const _CONTEXT *context);
    // 0x1bb410 (__thiscall, app/ReportWrite.size.cpp): writes the text report file.
    void WriteReport(_EXCEPTION_POINTERS *info);
    // 0x1bd69a (__thiscall, app/ReportWrite.size.cpp): the unhandled-exception filter's body.
    uint32_t Report(_EXCEPTION_POINTERS *info);

    cRZString mDirectory;     // 0x00: drive and directory of the executable (the constructor fills it)
    cRZString mReportName;    // 0x20: "Exception Report" (set by SetNames)
    cRZString mDumpName;      // 0x40: "Minidump"
    cRZString mReportFile;    // 0x60: report name + ".txt"
    cRZString mDumpFile;      // 0x80: dump name + ".mdmp"
    cRZTextFile mLog;         // 0xa0: the report file
    uint8_t mLevels[kLevelCount]; // 0x194: one byte per report level (SetLevel), all 1 after construction
    uint8_t mExecuteHandler;         // 0x19a: set, the filter answers 1 (execute the handler) without chaining
    uint8_t mEnabled;         // 0x19b: SetEnabled's state
    uint8_t mExtraStarted;    // 0x19c: the extra-data header was written; bytes +0x19d..+0x19f are never written
    std::list<void *> mListeners; // 0x1a0: cIGZUnknown pointers (the constructor is list<uint32_t>'s: same code)
    void *mPreviousFilter;    // 0x1a8: the filter SetEnabled replaced

private:
    // 0x1bd1de's SEH-guarded body (no objects with destructors in this function).
    void StackDataBody(cRZString *text, std::vector<char> *bytes, uintptr_t esp);
};

// The hook-ABI forwarders of the setters (__thiscall as __fastcall).
struct ExceptionReporterAdapters {
    static uint8_t __fastcall SetEnabled(ExceptionReporterObject *self, void *, uint32_t enable);
    static void __fastcall SetNames(ExceptionReporterObject *self, void *, const cRZString *report, const cRZString *dump);
    static void __fastcall SetExecuteHandler(ExceptionReporterObject *self, void *, uint8_t value);
    static void __fastcall SetLevel(ExceptionReporterObject *self, void *, uint32_t index, uint8_t value);
};

static_assert(sizeof(ExceptionReporterObject) == ExceptionReporterObject::kSize, "reporter size");
static_assert(offsetof(ExceptionReporterObject, mReportName) == 0x20, "reporter layout");
static_assert(offsetof(ExceptionReporterObject, mReportFile) == 0x60, "reporter layout");
static_assert(offsetof(ExceptionReporterObject, mDumpFile) == 0x80, "reporter layout");
static_assert(offsetof(ExceptionReporterObject, mLog) == 0xa0, "reporter layout");
static_assert(offsetof(ExceptionReporterObject, mLevels) == 0x194, "reporter layout");
static_assert(offsetof(ExceptionReporterObject, mEnabled) == 0x19b, "reporter layout");
static_assert(offsetof(ExceptionReporterObject, mListeners) == 0x1a0, "reporter layout");
static_assert(offsetof(ExceptionReporterObject, mPreviousFilter) == 0x1a8, "reporter layout");

} // namespace appbase

// The game's filter stub (0x1bd687, mapped, not yet reimplemented): an address FilterStub hands out for
// SetUnhandledExceptionFilter; ExceptionReporter.size.cpp itself never calls it.
TS2_OWNED_STATIC(const uint8_t, 1bd687)[];
// The game's pointer to the live reporter (ExceptionReporterObject::kInstanceGlobal).
TS2_OWNED_STATIC(appbase::ExceptionReporterObject *, 10caff0);
