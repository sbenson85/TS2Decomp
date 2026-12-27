#include "app/ReporterDump.h"

#include "game/import_slots.h"
#include "rz/PathFileOps.h"
#include "rz/RZTextConvert.h"
#include "rz/cRZString.h"

#define NOMINMAX
#include <windows.h>

#include <cstring>
#include <vector>

namespace appbase {
namespace {

// Import address table slots in the image.
constexpr IatSlot kIatGetProcAddress = &ts2_rva_d9a124, kIatLoadLibraryA = &ts2_rva_d9a128, kIatGetModuleFileNameA = &ts2_rva_d9a16c;
constexpr IatSlot kIatCloseHandle = &ts2_rva_d9a17c, kIatGetCurrentThreadId = &ts2_rva_d9a194, kIatCreateFileA = &ts2_rva_d9a1ac;
constexpr IatSlot kIatSetFilePointer = &ts2_rva_d9a1b0, kIatGetCurrentProcess = &ts2_rva_d9a1b8, kIatGetCurrentProcessId = &ts2_rva_d9a1bc;
constexpr IatSlot kIatGetFileVersionInfoA = &ts2_rva_d9a5e8, kIatVerQueryValueA = &ts2_rva_d9a5ec,
                  kIatGetFileVersionInfoSizeA = &ts2_rva_d9a5f0;

void *LoadLib(const char *name)
{
    return ImportSlot<void *(WINAPI *)(const char *), kIatLoadLibraryA>()(name);
}

void *GetProc(void *module, const char *name)
{
    return ImportSlot<void *(WINAPI *)(void *, const char *), kIatGetProcAddress>()(module, name);
}

struct Entry {
    void **slot;
    const char *name;
};

} // namespace

// ---- 0x1bc0c2 ----

uint8_t __cdecl QueryModuleVersion(void *module, uint32_t *fileVersion, uint32_t *productVersion)
{
    char path[0x104];
    if (!ImportSlot<DWORD(WINAPI *)(void *, char *, DWORD), kIatGetModuleFileNameA>()(module, path, 0x104)) return 0;
    DWORD handle = 0;
    DWORD size = ImportSlot<DWORD(WINAPI *)(const char *, DWORD *), kIatGetFileVersionInfoSizeA>()(path, &handle);
    if (!size) return 0;
    std::vector<char> data(size);
    if (!ImportSlot<BOOL(WINAPI *)(const char *, DWORD, DWORD, void *), kIatGetFileVersionInfoA>()(path, 0, size, data.data())) return 0;
    void *rawInfo = nullptr;
    UINT length = 0;
    if (!ImportSlot<BOOL(WINAPI *)(const void *, const char *, void **, UINT *), kIatVerQueryValueA>()(data.data(), "\\", &rawInfo, &length)) return 0;
    VS_FIXEDFILEINFO fixed{};
    std::memcpy(&fixed, rawInfo, sizeof(fixed));
    fileVersion[0] = HIWORD(fixed.dwFileVersionMS);
    fileVersion[1] = LOWORD(fixed.dwFileVersionMS);
    fileVersion[2] = HIWORD(fixed.dwFileVersionLS);
    fileVersion[3] = LOWORD(fixed.dwFileVersionLS);
    productVersion[0] = HIWORD(fixed.dwProductVersionMS);
    productVersion[1] = LOWORD(fixed.dwProductVersionMS);
    productVersion[2] = HIWORD(fixed.dwProductVersionLS);
    productVersion[3] = LOWORD(fixed.dwProductVersionLS);
    return 1;
}

// ---- 0x1bc8a7 ----

uint8_t DbgHelpTable::Load()
{
    uint8_t &done = DbgHelpDoneFlag();
    if (done) return 1;

    std::memset(this, 0, sizeof(*this));
    processId = ImportSlot<DWORD(WINAPI *)(), kIatGetCurrentProcessId>()();
    process = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentProcess>()();

    // Every slot is zero from here (the memset above), so the original's "only if not yet set"
    // tests are all true and are not repeated.
    dbghelp = LoadLib("DbgHelp.dll");
    if (dbghelp) {
        uint32_t fileVersion[4], productVersion[4];
        if (QueryModuleVersion(dbghelp, fileVersion, productVersion) &&
            (fileVersion[0] > 5 || (fileVersion[0] == 5 && fileVersion[1] >= 1)))
            versionAtLeast51 = 1;
    } else {
        dbghelp = LoadLib("ImageHlp.dll");
    }

    const Entry required[] = {
        {&symInitialize, "SymInitialize"}, {&symCleanup, "SymCleanup"}, {&symSetOptions, "SymSetOptions"},
        {&stackWalk, "StackWalk"}, {&symFunctionTableAccess, "SymFunctionTableAccess"}, {&symGetModuleBase, "SymGetModuleBase"},
        {&symGetSymFromAddr, "SymGetSymFromAddr"}, {&symGetLineFromAddr, "SymGetLineFromAddr"},
    };
    const Entry optional[] = {{&symLoadModule, "SymLoadModule"}, {&unDecorateSymbolName, "UnDecorateSymbolName"}, {&miniDumpWriteDump, "MiniDumpWriteDump"}};
    // Without a module nothing is looked up (and SymInitialize stays null).
    if (dbghelp) {
        for (const Entry &e : required) {
            *e.slot = GetProc(dbghelp, e.name);
            if (!*e.slot) return 0;
        }
        for (const Entry &e : optional) *e.slot = GetProc(dbghelp, e.name);
    }

    ntdll = LoadLib("NTDLL.dll");
    if (ntdll) ntOpenThread = GetProc(ntdll, "NtOpenThread");
    kernel32 = LoadLib("kernel32.dll");
    tlhelp32 = LoadLib("tlhelp32.dll");
    if (kernel32 || tlhelp32) {
        // Each is looked up in kernel32.dll first (a null module handle is passed as it is), then tlhelp32.dll.
        const Entry toolhelp[] = {{&createToolhelp32Snapshot, "CreateToolhelp32Snapshot"}, {&module32First, "Module32First"},
                                  {&module32Next, "Module32Next"}, {&thread32First, "Thread32First"}, {&thread32Next, "Thread32Next"}};
        for (const Entry &e : toolhelp) {
            *e.slot = GetProc(kernel32, e.name);
            if (!*e.slot) *e.slot = GetProc(tlhelp32, e.name);
        }
    }
    psapi = LoadLib("psapi.dll");
    if (psapi) {
        enumProcessModules = GetProc(psapi, "EnumProcessModules");
        getModuleFileNameExA = GetProc(psapi, "GetModuleFileNameExA");
        getModuleBaseNameA = GetProc(psapi, "GetModuleBaseNameA");
        getModuleInformation = GetProc(psapi, "GetModuleInformation");
    }

    // SymInitialize(process, NULL, FALSE) through the table (null when no module loaded: crash).
    if (!reinterpret_cast<BOOL(WINAPI *)(void *, const char *, BOOL)>(symInitialize)(process, nullptr, FALSE)) return 0;
    done = 1;
    return 1;
}

uint8_t __fastcall ReporterDumpAdapters::LoadDbgHelp(DbgHelpTable *table, void *)
{
    return table->Load();
}

// ---- 0x1bd87a ----

void __fastcall ReporterDumpAdapters::WriteMiniDump(ExceptionReporterObject *self, void *, _EXCEPTION_POINTERS *info)
{
    DbgHelpTable *table = &GlobalDbgHelpTable();
    if (!table->Load()) return;
    if (!table->miniDumpWriteDump) return;

    HANDLE process = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentProcess>()();
    DWORD processId = ImportSlot<DWORD(WINAPI *)(), kIatGetCurrentProcessId>()();
    struct ExceptionInformation { // MINIDUMP_EXCEPTION_INFORMATION
        DWORD threadId;
        _EXCEPTION_POINTERS *pointers;
        BOOL clientPointers;
    } exception;
    exception.threadId = ImportSlot<DWORD(WINAPI *)(), kIatGetCurrentThreadId>()();
    exception.pointers = info;
    exception.clientPointers = TRUE;

    cRZString name;
    RZText::ConvertStringToString(*self->mDumpFile.AsInterface(), *name.AsInterface(), -1);
    void *file = ImportSlot<void *(WINAPI *)(const char *, DWORD, DWORD, void *, DWORD, DWORD, void *), kIatCreateFileA>(
        )(name.mString.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_FLAG_WRITE_THROUGH, nullptr);
    if (file) {
        ImportSlot<DWORD(WINAPI *)(void *, LONG, LONG *, DWORD), kIatSetFilePointer>()(file, 0, nullptr, FILE_END);
        reinterpret_cast<BOOL(WINAPI *)(void *, DWORD, void *, DWORD, void *, void *, void *)>(table->miniDumpWriteDump)(
            process, processId, file, 0 /* MiniDumpNormal */, &exception, nullptr, nullptr);
        ImportSlot<BOOL(WINAPI *)(void *), kIatCloseHandle>()(file);
    }
}

} // namespace appbase
