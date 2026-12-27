#pragma once
// The exception reporter's text report and the pieces it is built from: the module list, the
// register / stack / instruction dumps, the report itself (WriteReport) and the filter body that
// drives it (Report). Group ReportWrite. The earlier pieces (the call-stack walk, the system
// information, the DbgHelp table, module lookup, text-file lines) are in ReportFinish.h,
// ReporterDump.h and ReportBlockers.h.
#include "app/ExceptionReporter.h"
#include "app/ReporterDump.h"
#include "rz/cRZStopwatch.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#define NOMINMAX
#include <windows.h>

namespace appbase {

// ---- the loaded-module list (0x48-byte elements of a std::vector) ----

struct ModuleInfo {
    cRZString path; // 0x00: the module's full path
    cRZString name; // 0x20: its file name
    void *base;     // 0x40: load address
    uint32_t size;  // 0x44: image size

    ModuleInfo()
    {
        path.Construct();
        name.Construct();
        base = nullptr;
        size = 0;
    }
    ModuleInfo(const ModuleInfo &other) { CopyConstruct(&other); }
    ~ModuleInfo() { Destruct(); }
    ModuleInfo &operator=(const ModuleInfo &) = delete;

    // 0x1ba8df (__thiscall, ret 4): copies both strings (cRZString(src, 0, npos)), base and size.
    // Returns this.
    ModuleInfo *CopyConstruct(const ModuleInfo *other);
    // 0x1baabe (__thiscall): destroys the name, then the path.
    void Destruct();
};

static_assert(sizeof(ModuleInfo) == 0x48, "ModuleInfo size");
static_assert(offsetof(ModuleInfo, name) == 0x20 && offsetof(ModuleInfo, base) == 0x40, "ModuleInfo layout");

// 0x1bb2b6 (__cdecl): fills `modules` (cleared first) with the modules of the process through a
// Toolhelp snapshot (the DbgHelp table's CreateToolhelp32Snapshot / Module32First / Module32Next,
// which have to be present or the list stays empty). Returns whether the list is not empty (al
// only). When the table cannot be loaded, 0. When the snapshot cannot be made the result is
// undefined (the original returns its caller's ebx): 0 here.
uint8_t __cdecl EnumerateModulesToolhelp(std::vector<ModuleInfo> *modules, uint32_t processId);

// 0x1bb108 (__cdecl, the second half starts at 0x1bb126): the module list of a process. Toolhelp
// first; when that gives nothing, through PSAPI (EnumProcessModules, GetModuleInformation,
// GetModuleFileNameExA, GetModuleBaseNameA of the table) with `process`. Returns whether the list is
// not empty (al only).
// ORIGINAL-BUG: a failing GetModuleInformation leaves the module's base and size as they were
// (the previous module's, or the stack's garbage for the first).
uint8_t __cdecl EnumerateModules(std::vector<ModuleInfo> *modules, uint32_t processId, void *process);

// 0x1bb026 (__cdecl): fills `modules` through EnumerateModules and, when the table has SymLoadModule,
// loads every one into the symbol handler (SymLoadModule(process, 0, path, name, base, size); the
// path and name are copies with an extra NUL appended). The list is left filled.
void __cdecl LoadSymbolModules(void *process, uint32_t processId, std::vector<ModuleInfo> *modules);

// Game global flag: LoadSymbolModulesOnce has run (0x10caffd).
TS2_OWNED_STATIC(uint8_t, 10caffd);
inline uint8_t &SymbolsLoadedFlag() { return ts2_rva_10caffd; }

// 0x1bcf4a (__cdecl): once per process (the byte at 0x10caffd), loads the DbgHelp table, sets the
// symbol options to 0x14 and loads the symbols of every module of the process. Returns 1 (al only);
// 0 when the table cannot be loaded.
uint8_t __cdecl LoadSymbolModulesOnce();

// The member functions (0x1bcdd4, 0x1bd744, 0x1bcc6c, 0x1bd064, 0x1bd1de, 0x1c9211, 0x1bb410, 0x1bd69a)
// are declared on ExceptionReporterObject (app/ExceptionReporter.h) and cRZStopwatch (rz/cRZStopwatch.h);
// these details document their behavior:
// - WriteModules (0x1bcdd4): the "Loaded Modules" section. Loads the table (0 when it fails), sets the
//   symbol options to 0x14, loads the module list (LoadSymbolModules) and, when report level 3 is on,
//   writes one line per module. Returns 1.
// - WriteHexDump (0x1bd744, ret 0x18): writes `count` bytes as hex lines to the report. The first bytes
//   are skipped until `address` is a multiple of `align` (signed division; the bytes are skipped from
//   `data` too). A line is "0x%08x   " and `groupsPerLine` groups of `bytesPerGroup` bytes, each byte
//   "%02x" and each group followed by a space; `address` advances by a full line each time.
//   ORIGINAL-BUG: a last, incomplete line is never written.
// - WriteManualCallStack (0x1bcc6c, ret 4): manual stack walk used when DbgHelp is unavailable.
//   ORIGINAL-BUG: the context's frame pointer itself is read without a check, so a bad one crashes.
// - WriteInstructionData (0x1bd064, ret 4): "Instruction data" for the context's instruction pointer.
// - WriteStackData (0x1bd1de, ret 4): "Stack data" around the context's stack pointer.
// - cRZStopwatch::Wait (0x1c9211, ret 4): waits for `units` stopwatch units via Sleep(0).
// - WriteReport (0x1bb410, ret 4): opens the report file, checks max length, writes sections by level.
// - Report (0x1bd69a, ret 4): the unhandled-exception filter's body.

} // namespace appbase
