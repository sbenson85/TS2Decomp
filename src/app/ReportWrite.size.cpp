#include "app/ReportWrite.h"

#include "app/AppBase.h"
#include "app/ReportBlockers.h"
#include "app/ReportFinish.h"
#include "app/ReportText.h"
#include "game/import_slots.h"
#include "rz/cRZString.h"

#include <tlhelp32.h>

#include <cstdlib>
#include <cstring>
#include <intrin.h>

namespace appbase {
namespace {

constexpr IatSlot kIatSleep = &ts2_rva_d9a144;
constexpr IatSlot kIatCloseHandle = &ts2_rva_d9a17c;
constexpr IatSlot kIatGetCurrentThreadId = &ts2_rva_d9a194;
constexpr IatSlot kIatSetUnhandledExceptionFilter = &ts2_rva_d9a1b4;
constexpr IatSlot kIatGetLocalTime = &ts2_rva_d9a1c8;
constexpr IatSlot kIatIsBadReadPtr = &ts2_rva_d9a1d0;
constexpr IatSlot kIatIsBadWritePtr = &ts2_rva_d9a1d4;

constexpr uint32_t kSymbolOptions = 0x14;
constexpr uint32_t kMaxReportLength = 0x30d40;

struct PsapiModuleInfo { // MODULEINFO
    void *baseOfDll;
    DWORD sizeOfImage;
    void *entryPoint;
};

// One byte appended to the vector, the read of it guarded: false when it faults. Kept free of objects
// with destructors so that it can hold the __try.
bool TryAppendByte(std::vector<char> *bytes, const char *at)
{
    __try {
        bytes->push_back(*at);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

} // namespace

// ---- ModuleInfo: 0x1ba8df, 0x1baabe ----

ModuleInfo *ModuleInfo::CopyConstruct(const ModuleInfo *other)
{
    path.Construct(other->path, 0, static_cast<uint32_t>(-1));
    name.Construct(other->name, 0, static_cast<uint32_t>(-1));
    base = other->base;
    size = other->size;
    return this;
}

void ModuleInfo::Destruct()
{
    name.Destruct();
    path.Destruct();
}

// ---- 0x1bb2b6 ----

uint8_t __cdecl EnumerateModulesToolhelp(std::vector<ModuleInfo> *modules, uint32_t processId)
{
    // (The original also constructs and destroys an unused string here.)
    modules->clear();
    DbgHelpTable *const table = &GlobalDbgHelpTable();
    if (!table->Load()) return 0;
    if (table->createToolhelp32Snapshot && table->module32First && table->module32Next) {
        static_assert(sizeof(MODULEENTRY32) == 0x224, "MODULEENTRY32 size");
        MODULEENTRY32 entry;
        std::memset(reinterpret_cast<uint8_t *>(&entry) + 4, 0, 0x220);
        entry.dwSize = 0x224;
        ModuleInfo info;
        void *const snapshot = reinterpret_cast<void *(WINAPI *)(DWORD, DWORD)>(table->createToolhelp32Snapshot)(TH32CS_SNAPMODULE, processId);
        if (snapshot == INVALID_HANDLE_VALUE) return 0; // the original returns its caller's ebx here
        BOOL more = reinterpret_cast<BOOL(WINAPI *)(void *, MODULEENTRY32 *)>(table->module32First)(snapshot, &entry);
        while (more) {
            info.path.mString.assign(entry.szExePath, std::strlen(entry.szExePath));
            info.name.mString.assign(entry.szModule, std::strlen(entry.szModule));
            info.base = entry.modBaseAddr;
            info.size = entry.modBaseSize;
            modules->push_back(info);
            more = reinterpret_cast<BOOL(WINAPI *)(void *, MODULEENTRY32 *)>(table->module32Next)(snapshot, &entry);
        }
        ImportSlot<BOOL(WINAPI *)(void *), kIatCloseHandle>()(snapshot);
    }
    return !modules->empty();
}

// ---- 0x1bb108 ----

uint8_t __cdecl EnumerateModules(std::vector<ModuleInfo> *modules, uint32_t processId, void *process)
{
    if (EnumerateModulesToolhelp(modules, processId)) return 1;

    // The PSAPI route (0x1bb126).
    modules->clear();
    DbgHelpTable *const table = &GlobalDbgHelpTable();
    if (!table->Load()) return 0;
    if (!table->enumProcessModules || !table->getModuleFileNameExA || !table->getModuleBaseNameA || !table->getModuleInformation) return 0;

    ModuleInfo info;
    constexpr uint32_t kBufferSize = 0x10000;
    void **const handles = static_cast<void **>(std::malloc(kBufferSize));
    char *const buffer = static_cast<char *>(std::malloc(kBufferSize));
    DWORD needed = 0;
    // The module's information keeps its stack slot between modules: a failing GetModuleInformation
    // leaves the previous module's numbers in it (for the first module, whatever the stack held).
    PsapiModuleInfo moduleInfo;
    std::memset(&moduleInfo, 0, sizeof(moduleInfo)); // the first module's garbage is not reproduced
    if (reinterpret_cast<BOOL(WINAPI *)(void *, void **, DWORD, DWORD *)>(table->enumProcessModules)(process, handles, kBufferSize, &needed) &&
        needed <= kBufferSize && (needed & 0xfffffffc) != 0) {
        for (uint32_t i = 0; i < needed / 4; ++i) {
            reinterpret_cast<BOOL(WINAPI *)(void *, void *, PsapiModuleInfo *, DWORD)>(table->getModuleInformation)(process, handles[i], &moduleInfo, 0xc);
            info.base = moduleInfo.baseOfDll;
            info.size = moduleInfo.sizeOfImage;
            buffer[0] = 0;
            reinterpret_cast<DWORD(WINAPI *)(void *, void *, char *, DWORD)>(table->getModuleFileNameExA)(process, handles[i], buffer, kBufferSize);
            info.path.mString.assign(buffer, std::strlen(buffer));
            buffer[0] = 0;
            reinterpret_cast<DWORD(WINAPI *)(void *, void *, char *, DWORD)>(table->getModuleBaseNameA)(process, handles[i], buffer, kBufferSize);
            info.name.mString.assign(buffer, std::strlen(buffer));
            modules->push_back(info);
        }
    }
    std::free(buffer);
    std::free(handles);
    return !modules->empty();
}

// ---- 0x1bb026 ----

void __cdecl LoadSymbolModules(void *process, uint32_t processId, std::vector<ModuleInfo> *modules)
{
    DbgHelpTable *const table = &GlobalDbgHelpTable();
    if (!table->symLoadModule) return;
    // (The original also constructs and destroys an unused string here.)
    EnumerateModules(modules, processId, process);
    for (size_t i = 0; i < modules->size(); ++i) {
        const ModuleInfo &module = (*modules)[i];
        cRZString image, shortName;
        image.Construct(module.path, 0, static_cast<uint32_t>(-1));
        image.mString.push_back('\0');
        shortName.Construct(module.name, 0, static_cast<uint32_t>(-1));
        shortName.mString.push_back('\0');
        reinterpret_cast<uint32_t(WINAPI *)(void *, void *, const char *, const char *, void *, uint32_t)>(table->symLoadModule)(
            process, nullptr, image.mString.c_str(), shortName.mString.c_str(), module.base, module.size);
        shortName.Destruct();
        image.Destruct();
    }
}

// ---- 0x1bcf4a ----

uint8_t __cdecl LoadSymbolModulesOnce()
{
    uint8_t &loaded = SymbolsLoadedFlag();
    if (loaded) return 1;
    DbgHelpTable *const table = &GlobalDbgHelpTable();
    if (!table->Load()) return 0;
    reinterpret_cast<uint32_t(WINAPI *)(uint32_t)>(table->symSetOptions)(kSymbolOptions);
    std::vector<ModuleInfo> modules;
    LoadSymbolModules(table->process, table->processId, &modules);
    loaded = 1;
    return 1;
}

// ---- 0x1bcdd4 ----

uint8_t ExceptionReporterObject::WriteModules()
{
    DbgHelpTable *const table = &GlobalDbgHelpTable();
    if (!table->Load()) return 0;
    reinterpret_cast<uint32_t(WINAPI *)(uint32_t)>(table->symSetOptions)(kSymbolOptions);
    std::vector<ModuleInfo> modules;
    LoadSymbolModules(table->process, table->processId, &modules);
    if (mLevels[3]) {
        cRZString text;
        text.Sprintf("\r\nLoaded Modules");
        WriteReportLine(text);
        text.Sprintf("   Address          Size Module             Path");
        WriteReportLine(text);
        text.Sprintf("   ----------------------------------------------------------------------------------------------");
        WriteReportLine(text);
        for (const ModuleInfo &module : modules) {
            text.Sprintf("   0x%08x %10u %-18.18s %s", module.base, module.size, module.name.mString.c_str(), module.path.mString.c_str());
            WriteReportLine(text);
        }
    }
    return 1;
}

// ---- 0x1bd744 ----

void ExceptionReporterObject::WriteHexDump(uint32_t address, const uint8_t *data, uint32_t count, int32_t groupsPerLine,
                                           int32_t bytesPerGroup, int32_t align)
{
    while (static_cast<int32_t>(address) % align != 0 && count != 0) {
        ++address;
        ++data;
        --count;
    }
    cRZString line, piece;
    line.Construct();
    piece.Construct();
    line.Sprintf("0x%08x   ", address);
    int32_t group = 0;
    uint32_t index = 0;
    if (count != 0) {
        do {
            int32_t inGroup = 0;
            while (inGroup < bytesPerGroup && index < count) {
                piece.Sprintf("%02x", static_cast<uint32_t>(data[index]));
                line.mString.append(piece.mString);
                ++inGroup;
                ++index;
            }
            line.mString.push_back(' ');
            ++group;
            if (group >= groupsPerLine) {
                WriteReportLine(line);
                address += static_cast<uint32_t>(groupsPerLine * bytesPerGroup);
                line.Sprintf("0x%08x   ", address);
                group = 0;
            }
            // ORIGINAL-BUG: a last line that is not full (fewer than groupsPerLine groups) is dropped here.
        } while (index < count);
    }
    piece.Destruct();
    line.Destruct();
}

// ---- 0x1bcc6c ----

void ExceptionReporterObject::WriteManualCallStack(const CONTEXT *context)
{
    CONTEXT copy;
    static_assert(sizeof(CONTEXT) == 0x2cc, "x86 CONTEXT");
    std::memcpy(&copy, context, sizeof(copy));
    cRZString text;
    text.Sprintf("Call stack:");
    WriteReportLine(text);
    text.Sprintf("Address     Frame     Logical addr  Module.");
    WriteReportLine(text);
    uintptr_t ebp = copy.Ebp;
    uintptr_t eip = copy.Eip;
    for (;;) {
        cRZString module;
        uint32_t section = 0, offset = 0;
        FindModuleOfAddress(reinterpret_cast<const void *>(eip), module.AsInterface(), &section, &offset);
        text.Sprintf("0x%08x  0x%08x  0x%04x:0x%08x %s.", static_cast<unsigned int>(eip), static_cast<unsigned int>(ebp), section, offset,
                     module.mString.c_str());
        WriteReportLine(text);
        // ORIGINAL-BUG: the first frame pointer (the context's) is read without a check.
        const uint32_t *const frame = reinterpret_cast<const uint32_t *>(ebp);
        const uintptr_t returnAddress = frame[1];
        const uintptr_t current = ebp;
        ebp = frame[0];
        const bool stop = (ebp & 3) != 0 || ebp <= current ||
                          ImportSlot<BOOL(WINAPI *)(void *, UINT_PTR), kIatIsBadWritePtr>()(reinterpret_cast<void *>(ebp), 8) != 0;
        if (stop) break;
        eip = returnAddress;
    }
}

// ---- 0x1bd064 ----

void ExceptionReporterObject::WriteInstructionData(const CONTEXT *context)
{
    cRZString text;
    text.Construct();
    std::vector<char> bytes;
    const uintptr_t eip = context->Eip;
    uintptr_t shownStart = eip - 0x80;
    const uintptr_t end = eip + 0x80;
    if (ImportSlot<BOOL(WINAPI *)(const void *, UINT_PTR), kIatIsBadReadPtr>()(reinterpret_cast<const void *>(eip), 1) == 0) {
        text.Sprintf("\r\nInstruction data: (EIP is 0x%08x)", static_cast<unsigned int>(eip));
        WriteReportLine(text);
        bool any = false;
        for (uintptr_t at = eip - 0x80; at < end; ++at) {
            if (TryAppendByte(&bytes, reinterpret_cast<const char *>(at))) any = true;
            else if (!any) ++shownStart; // leading unreadable bytes are not shown
        }
        WriteHexDump(static_cast<uint32_t>(shownStart), reinterpret_cast<const uint8_t *>(bytes.data()), static_cast<uint32_t>(bytes.size()), 0x20, 1, 1);
    } else {
        text.Sprintf("   Instruction data is not readable -- Unable to get the EIP.");
        WriteReportLine(text);
    }
    text.Destruct();
}

// ---- 0x1bd1de ----

void ExceptionReporterObject::StackDataBody(cRZString *text, std::vector<char> *bytes, uintptr_t esp)
{
    __try {
        const uintptr_t base = __readfsdword(4);  // the stack base of the thread information block
        const uintptr_t limit = __readfsdword(8); // the stack limit
        if (esp >= limit && esp < base) {
            const uintptr_t low = esp - 0x180;
            const uintptr_t start = limit >= low ? limit : low;
            const uintptr_t high = esp + 0x180;
            const uintptr_t end = high >= base ? base : high;
            for (uintptr_t at = start; at < end; ++at) bytes->push_back(*reinterpret_cast<const char *>(at));
            WriteHexDump(static_cast<uint32_t>(start), reinterpret_cast<const uint8_t *>(bytes->data()), static_cast<uint32_t>(bytes->size()), 8, 4, 4);
        } else {
            text->Sprintf("   Stack data is not readable -- invalid range.");
            WriteReportLine(*text);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        text->Sprintf("   Stack data is not readable -- exception during read.");
        WriteReportLine(*text);
    }
}

void ExceptionReporterObject::WriteStackData(const CONTEXT *context)
{
    std::vector<char> bytes;
    cRZString text;
    text.Construct();
    const uintptr_t esp = context->Esp;
    text.Sprintf("\r\nStack data: (ESP is 0x%08x)", static_cast<unsigned int>(esp));
    WriteReportLine(text);
    StackDataBody(&text, &bytes, esp);
    text.Destruct();
}

// ---- 0x1bb410 ----

void ExceptionReporterObject::WriteReport(EXCEPTION_POINTERS *info)
{
    const CONTEXT *const context = info->ContextRecord;
    const EXCEPTION_RECORD *const record = info->ExceptionRecord;
    cIGZFile *const log = &mLog;
    log->SetPath(*mReportFile.AsInterface());
    if (!log->Open(3, 3, 1)) return;

    cRZString text;
    if (log->Length() > kMaxReportLength) {
        log->Flush();
        log->Close();
        RemoveFilterAndTerminate();
    }

    if (mLevels[0]) {
        SYSTEMTIME time;
        ImportSlot<void(WINAPI *)(SYSTEMTIME *), kIatGetLocalTime>()(&time);
        text.Sprintf("Exception time: %02d/%02d/%d, at %02d:%02d:%02d.", static_cast<uint32_t>(time.wMonth), static_cast<uint32_t>(time.wDay),
                     static_cast<uint32_t>(time.wYear), static_cast<uint32_t>(time.wHour), static_cast<uint32_t>(time.wMinute),
                     static_cast<uint32_t>(time.wSecond));
        WriteReportLine(text);
        if (mLevels[0]) {
            cRZString description;
            description.Construct();
            DescribeExceptionCode(record->ExceptionCode, &description);
            text.Sprintf("Exception code: 0x%08X (%d) %s.", record->ExceptionCode, record->ExceptionCode, description.mString.c_str());
            WriteReportLine(text);
            description.Destruct();
            if (mLevels[0]) {
                const uint32_t thread = ImportSlot<DWORD(WINAPI *)(), kIatGetCurrentThreadId>()();
                text.Sprintf("Current thread ID: %u (0x%08x).", thread, thread);
                WriteReportLine(text);
                if (mLevels[0]) {
                    cRZString system;
                    WriteSystemInfo(&system);
                    text.Sprintf("Version information:");
                    WriteReportLine(text);
                    text.Sprintf("%s", system.mString.c_str());
                    WriteReportLine(text);
                }
            }
        }
    }

    if (mLevels[5]) {
        log->Flush();
        mExtraStarted = 0;
        Broadcast(0xb627ad4);
        WriteExtraDataEnd();
    }

    {
        cRZString module;
        uint32_t section, offset;
        FindModuleOfAddress(record->ExceptionAddress, module.AsInterface(), &section, &offset);
        if (mLevels[0]) {
            text.Sprintf("Exception module:  %s.", module.mString.c_str());
            WriteReportLine(text);
            text.Sprintf("Exception address: 0x%08x. Section:Offset: 0x%02x:0x%08x.", record->ExceptionAddress, section, offset);
            WriteReportLine(text);
        }
    }

    if (mLevels[2]) {
        text.Sprintf("\r\nRegisters");
        WriteReportLine(text);
        text.Sprintf("   EAX: %08x\r\n   EBX: %08x\r\n   ECX: %08x\r\n   EDX: %08x\r\n   ESI: %08x\r\n   EDI: %08x", context->Eax, context->Ebx, context->Ecx,
                     context->Edx, context->Esi, context->Edi);
        WriteReportLine(text);
        text.Sprintf("   CS:EIP: %04x:%08x", context->SegCs, context->Eip);
        WriteReportLine(text);
        text.Sprintf("   SS:ESP: %04x:%08x  EBP:%08x", context->SegSs, context->Esp, context->Ebp);
        WriteReportLine(text);
        text.Sprintf("   DS:%04x  ES:%04x  FS:%04x  GS:%04x", context->SegDs, context->SegEs, context->SegFs, context->SegGs);
        WriteReportLine(text);
        text.Sprintf("   Flags: %08x", context->EFlags);
        WriteReportLine(text);
    }

    if (mLevels[1]) {
        if (GlobalDbgHelpTable().Load() && WriteModules()) {
            WriteCallStack(context);
        } else {
            text.Sprintf("DbgHelp.dll load failed. Attempting manual stack walk...");
            WriteReportLine(text);
            WriteManualCallStack(context);
        }
        if (mLevels[1]) {
            WriteStackData(context);
            if (mLevels[1]) WriteInstructionData(context);
        }
    }

    if (mLevels[5]) {
        log->Flush();
        mExtraStarted = 0;
        Broadcast(0xb627ad5);
        WriteExtraDataEnd();
    }
    log->Flush();
    log->Close();
}

// ---- 0x1bd69a ----

uint32_t ExceptionReporterObject::Report(EXCEPTION_POINTERS *info)
{
    using SetFilter = void *(WINAPI *)(void *);
    const SetFilter setFilter = ImportSlot<SetFilter, kIatSetUnhandledExceptionFilter>();
    setFilter(mPreviousFilter);
    NameFiles();
    Broadcast(0xb627ad2);
    WriteMiniDump(this, nullptr, info);
    WriteReport(info);
    Broadcast(0xb627ad3);
    setFilter(ExceptionReporterObject::FilterStub());
    cRZStopwatch stopwatch;
    stopwatch.Construct(4);
    stopwatch.Wait(1000);
    uint32_t result;
    if (mExecuteHandler) {
        result = 1;
    } else if (DebuggerPresentCached()) {
        void *const previous = mPreviousFilter;
        if (previous) result = reinterpret_cast<uint32_t(WINAPI *)(EXCEPTION_POINTERS *)>(previous)(info);
        else result = 0;
    } else {
        RemoveFilterAndTerminate();
        result = 0;
    }
    return result;
}

} // namespace appbase

// ---- 0x1c9211 ----

void cRZStopwatch::Wait(uint32_t units) const
{
    cRZStopwatch watch;
    watch.Construct(mMode);
    watch.Start();
    while (watch.Elapsed() < units) ImportSlot<void(WINAPI *)(DWORD), &ts2_rva_d9a144>()(0);
}
