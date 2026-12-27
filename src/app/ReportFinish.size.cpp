#include "app/ReportFinish.h"

#include "app/ReportBlockers.h"
#include "game/import_slots.h"
#include "gz/GZCOM.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZTextConvert.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <cstring>

namespace appbase {
namespace {

constexpr IatSlot kIatGetCurrentThread = &ts2_rva_d9a190;
constexpr IatSlot kIatGetCurrentProcess = &ts2_rva_d9a1b8;
constexpr IatSlot kIatVerSetConditionMask = &ts2_rva_d9a268;
constexpr IatSlot kIatGlobalMemoryStatusEx = &ts2_rva_d9a26c;
constexpr IatSlot kIatGetComputerNameA = &ts2_rva_d9a270;
constexpr IatSlot kIatVerifyVersionInfoW = &ts2_rva_d9a274;
constexpr IatSlot kIatWsprintfA = &ts2_rva_d9a5bc;
constexpr IatSlot kIatGetFileVersionInfoA = &ts2_rva_d9a5e8;
constexpr IatSlot kIatVerQueryValueA = &ts2_rva_d9a5ec;
constexpr IatSlot kIatGetFileVersionInfoSizeA = &ts2_rva_d9a5f0;

constexpr uint32_t kMaxReportLength = 200000; // 0x30d40: the walk stops once the report file is this long
constexpr int kMaxFrames = 500;               // 0x1f4
constexpr uint32_t kMachineI386 = 0x14c;

} // namespace

// ---- 0x1bc29e ----

void ExceptionReporterObject::WriteCallStack(const CONTEXT *context)
{
    DbgHelpTable *const table = &GlobalDbgHelpTable();
    cRZString text;
    text.Construct();
    void *const process = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentProcess>()();
    void *const thread = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentThread>()();

    CONTEXT ctx;
    static_assert(sizeof(CONTEXT) == 0x2cc, "x86 CONTEXT");
    std::memcpy(&ctx, context, sizeof(ctx));

    text.Sprintf("\r\nCall stack:");
    WriteReportLine(text);
    if (!table->symGetSymFromAddr || !table->versionAtLeast51) {
        text.Sprintf("(Minimal info present due to outdated or absent DbgHelp.dll).");
        WriteReportLine(text);
    }

    StackFrame32 frame;
    std::memset(&frame, 0, sizeof(frame));
    frame.pc.offset = ctx.Eip;
    frame.stack.offset = ctx.Esp;
    frame.pc.mode = 3;
    frame.frame.offset = ctx.Ebp;
    frame.frame.mode = 3;
    frame.stack.mode = 3;

    using StackWalkFn = BOOL(WINAPI *)(DWORD, void *, void *, StackFrame32 *, CONTEXT *, void *, void *, void *, void *);
    using SymFromAddrFn = BOOL(WINAPI *)(void *, DWORD, DWORD *, ImageHelpSymbol *);
    using LineFromAddrFn = BOOL(WINAPI *)(void *, DWORD, DWORD *, ImageHelpLine *);
    using UndecorateFn = DWORD(WINAPI *)(const char *, char *, DWORD, DWORD);

    cIGZFile *const log = &mLog;
    for (int frameIndex = 0; frameIndex < kMaxFrames; ++frameIndex) {
        // The report file is a text file: slot 7 is its length.
        if (log->Length() >= kMaxReportLength) break;
        if (!table->stackWalk) break;
        if (!reinterpret_cast<StackWalkFn>(table->stackWalk)(kMachineI386, process, thread, &frame, &ctx, nullptr, table->symFunctionTableAccess,
                                                              table->symGetModuleBase, nullptr))
            break;
        if (!frame.frame.offset) break;

        DWORD displacement = 0;
        ImageHelpSymbol symbol; // not cleared: the lookup fills what is read
        symbol.sizeOfStruct = 0x218;
        symbol.maxNameLength = 0x200;
        bool haveSymbol = false;
        if (table->symGetSymFromAddr)
            haveSymbol = reinterpret_cast<SymFromAddrFn>(table->symGetSymFromAddr)(process, frame.pc.offset, &displacement, &symbol) != 0;

        const uintptr_t pc = frame.pc.offset;
        if (haveSymbol) {
            cRZString module;
            uint32_t section = 0, offset = 0;
            FindModuleOfAddress(reinterpret_cast<const void *>(pc), module.AsInterface(), &section, &offset);
            const char *name = symbol.name;
            char undecorated[0x200];
            if (table->unDecorateSymbolName &&
                reinterpret_cast<UndecorateFn>(table->unDecorateSymbolName)(symbol.name, undecorated, 0x200, 0))
                name = undecorated;
            text.Sprintf("0x%04x:0x%08x %s %hs() + %d", section, offset, module.mString.c_str(), name, displacement);
            WriteReportLine(text);
            if (table->symGetLineFromAddr) {
                ImageHelpLine line;
                line.sizeOfStruct = 0x14;
                // Every frame but the first is a return address: look up the call, one byte earlier.
                DWORD lineAddress = frameIndex == 0 ? frame.pc.offset : frame.pc.offset - 1;
                if (reinterpret_cast<LineFromAddrFn>(table->symGetLineFromAddr)(process, lineAddress, &displacement, &line)) {
                    cRZString source;
                    if (ReadFileLine(line.fileName, static_cast<int32_t>(line.lineNumber) - 1, &source) & 0xff) { // the original tests al only
                        reinterpret_cast<cRZIniStringHelpers *>(&source)->TrimBoth();
                        // ORIGINAL-BUG: prints the number one too high here (the other path prints it as it is).
                        text.Sprintf(" \"%hs\", line %d", line.fileName, line.lineNumber + 1);
                        WriteReportLine(text);
                        text.mString.assign(": ", 2);
                        text.mString.append(source.mString);
                        WriteReportLine(text);
                    } else {
                        text.Sprintf(" \"%hs\", line %d", line.fileName, line.lineNumber);
                        WriteReportLine(text);
                        text.mString.assign(": <unknown code>", 16);
                        WriteReportLine(text);
                    }
                    text.mString.clear();
                    WriteReportLine(text);
                }
            }
        } else {
            // No symbol (or no lookup): the module and section only.
            if (frameIndex == 0 && table->symGetSymFromAddr && table->versionAtLeast51) {
                text.Sprintf("(Debug information (.pdb files) appears to be absent).");
                WriteReportLine(text);
            }
            cRZString module;
            uint32_t section = 0, offset = 0;
            FindModuleOfAddress(reinterpret_cast<const void *>(pc), module.AsInterface(), &section, &offset);
            text.Sprintf("0x%04x:0x%08x %s.", section, offset, module.mString.c_str());
            WriteReportLine(text);
        }
    }
    text.Destruct();
}

// ---- cRZVersion ----

cRZVersion::cRZVersion(const cRZString *path)
    : mPath(*path, 0, static_cast<uint32_t>(-1)), mUnused24(0), mData(nullptr), mTranslation(nullptr)
{
}

cRZVersion::cRZVersion() : mPath(), mUnused24(0), mData(nullptr), mTranslation(nullptr)
{
    GetModulePath(mPath.AsInterface());
}

cRZVersion::~cRZVersion()
{
    if (mData) {
        delete[] mData;
        mData = nullptr;
    }
}

cRZVersion *cRZVersion::ConstructFromPath(const cRZString *path)
{
    return ::new (this) cRZVersion(path);
}

cRZVersion *cRZVersion::Construct()
{
    return ::new (this) cRZVersion();
}

void cRZVersion::Destruct()
{
    this->cRZVersion::~cRZVersion();
}

cRZVersion *cRZVersion::DeletingDestructor(uint32_t flags)
{
    this->cRZVersion::~cRZVersion();
    if (flags & 1) operator delete(this, kSize);
    return this;
}

cRZVersion *__fastcall cRZVersionAdapters::ConstructFromPath(void *memory, void *, const cRZString *path)
{
    return ::new (memory) cRZVersion(path);
}

cRZVersion *__fastcall cRZVersionAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cRZVersion();
}

void __fastcall cRZVersionAdapters::Destruct(cRZVersion *self, void *)
{
    self->cRZVersion::~cRZVersion();
}

cRZVersion *__fastcall cRZVersionAdapters::DeletingDestructor(cRZVersion *self, void *, uint32_t flags)
{
    return self->DeletingDestructor(flags);
}

void cRZVersion::Load()
{
    if (mData) return;
    cRZString narrow;
    RZText::ConvertStringToString(*mPath.AsInterface(), *narrow.AsInterface(), RZText::kSystemCodePage);
    DWORD handle;
    const DWORD size = ImportSlot<DWORD(WINAPI *)(const char *, DWORD *), kIatGetFileVersionInfoSizeA>()(narrow.mString.c_str(), &handle);
    if (size) {
        mData = new char[size];
        if (ImportSlot<BOOL(WINAPI *)(const char *, DWORD, DWORD, void *), kIatGetFileVersionInfoA>()(narrow.mString.c_str(), handle, size, mData)) {
            UINT length;
            void *translation = nullptr;
            if (ImportSlot<BOOL(WINAPI *)(const void *, const char *, void **, UINT *), kIatVerQueryValueA>()(
                    mData, "\\VarFileInfo\\Translation", &translation, &length)) {
                mTranslation = static_cast<uint16_t *>(translation);
            } else {
                delete[] mData;
                mData = nullptr;
            }
        }
    }
}

uint8_t cRZVersion::GetPath(cRZString *out) const
{
    reinterpret_cast<RZStringSlot *>(&out->mString)->Assign(mPath.mString);
    return 1;
}

uint8_t cRZVersion::GetHostName(cRZString *out, const cRZString *fallback) const
{
    char buffer[0x200];
    DWORD length = sizeof(buffer);
    if (ImportSlot<decltype(&GetComputerNameA), kIatGetComputerNameA>()(buffer, &length)) {
        out->mString.assign(buffer, std::strlen(buffer));
        return 1;
    }
    if (fallback) {
        out->mString.assign(fallback->mString);
    } else {
        out->mString.assign("localhost", 9);
    }
    return 0;
}

uint8_t cRZVersion::QueryValue(cRZString *out, const char *name)
{
    if (!mData) {
        Load();
        if (!mData) return 0;
    }
    char block[0x100];
    ImportSlot<int(__cdecl *)(char *, const char *, ...), kIatWsprintfA>()(block, "\\StringFileInfo\\%04lx%04lx\\%s", mTranslation[0], mTranslation[1], name);
    void *value = nullptr; // only read when the query succeeds
    UINT length;
    const bool found =
        ImportSlot<BOOL(WINAPI *)(const void *, const char *, void **, UINT *), kIatVerQueryValueA>()(mData, block, &value, &length) != 0;
    if (found)
        out->mString.assign(static_cast<const char *>(value));
    else
        out->mString.erase(0);
    return found;
}

uint8_t cRZVersion::GetDescription(cRZString *out)
{
    return QueryValue(out, "FileDescription");
}

uint8_t cRZVersion::GetFileVersion(cRZString *out)
{
    return QueryValue(out, "FileVersion");
}

uint8_t cRZVersion::GetDebugVersion(cRZString *out)
{
    return QueryValue(out, "Debug Version");
}

uint8_t __cdecl VerifyWindowsVersion(uint32_t major, uint32_t minor, uint32_t servicePackMajor)
{
    OSVERSIONINFOEXW info;
    std::memset(&info, 0, sizeof(info)); // the original sets every field one by one
    info.dwOSVersionInfoSize = sizeof(info);
    info.dwMajorVersion = major & 0xffff; // the original reads each argument as a 16-bit word
    info.dwMinorVersion = minor & 0xffff;
    info.wServicePackMajor = static_cast<WORD>(servicePackMajor);
    auto setCondition = ImportSlot<ULONGLONG(WINAPI *)(ULONGLONG, DWORD, BYTE), kIatVerSetConditionMask>();
    ULONGLONG mask = setCondition(0, VER_MAJORVERSION, VER_GREATER_EQUAL);
    mask = setCondition(mask, VER_MINORVERSION, VER_GREATER_EQUAL);
    mask = setCondition(mask, VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL);
    return ImportSlot<BOOL(WINAPI *)(OSVERSIONINFOEXW *, DWORD, ULONGLONG), kIatVerifyVersionInfoW>()(
               &info, VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, mask) != 0;
}

uint8_t cRZVersion::GetSystemVersion(cIGZString *out) const
{
    const uint8_t atLeast10 = VerifyWindowsVersion(10, 0, 0);
    // ORIGINAL-BUG: formats the test's result where the major version belongs.
    out->Sprintf("Windows NT %u.%u", static_cast<uint32_t>(atLeast10), 0);
    return 1;
}

uint8_t cRZVersion::GetMemory(uint32_t *totalMegabytes, uint32_t *availableMegabytes) const
{
    if (const uint32_t total = ts2_rva_10cb6a8) {
        *totalMegabytes = total;
        *availableMegabytes = ts2_rva_10cb6ac;
        return 1;
    }
    MEMORYSTATUSEX status;
    std::memset(&status, 0, sizeof(status)); // the original leaves it unset when the call fails; a working call fills it all
    // DEVIATION(ub-fix): 0x1c9c01 passes 0x20 (sizeof(MEMORYSTATUS)), so GlobalMemoryStatusEx fails and retail reports
    // uninitialized stack garbage (usually over 384 MB). Zeroed, that length made ours report 0 MB, which turns off the
    // audio preload (>= 384 MB) and takes cTSObjectFolder's low-memory branch.
    status.dwLength = sizeof(MEMORYSTATUSEX);
    ImportSlot<BOOL(WINAPI *)(MEMORYSTATUSEX *), kIatGlobalMemoryStatusEx>()(&status);
    *totalMegabytes = static_cast<uint32_t>(status.ullTotalPhys >> 20);
    *availableMegabytes = static_cast<uint32_t>(status.ullAvailPhys >> 20);
    // Rounded up to a multiple of 4 (0 stays 0).
    *totalMegabytes = ((*totalMegabytes - 1) | 3) + 1;
    *availableMegabytes = ((*availableMegabytes - 1) | 3) + 1;
    return 1;
}

bool cRZVersion::GetProcessorVendor(cRZString *out) const
{
    char vendor[0x100];
    if (!processor::ProcessorVendor(vendor, sizeof(vendor))) {
        out->mString.erase(0);
        return false;
    }
    out->mString.assign(vendor, std::strlen(vendor));
    return true;
}

uint32_t cRZVersion::GetProcessorSpeed() const { return processor::MeasureClockSpeed(0).normalizedMegahertz; }

uint32_t cRZVersion::GetProcessorSignature(uint32_t registers[4]) const { return processor::ProcessorSignature(registers); }

bool cRZVersion::GetLoginName(cRZString *out, const cRZString *fallback) const
{
    char name[0x200];
    DWORD length = sizeof(name);
    if (::GetUserNameA(name, &length)) {
        out->mString.assign(name, std::strlen(name));
        return true;
    }
    if (fallback) {
        out->mString.assign(fallback->mString);
    } else {
        out->mString.assign("?", 1);
    }
    return false;
}

void __cdecl SetSystemMemoryOverride(uint32_t totalMegabytes, uint32_t availableMegabytes)
{
    ts2_rva_10cb6a8 = totalMegabytes;
    ts2_rva_10cb6ac = availableMegabytes;
}

// ---- 0x1bb94c ----

void __stdcall WriteSystemInfo(cRZString *out)
{
    cRZVersion version;
    cRZString text;
    text.Construct();
    std::string &s = out->mString;
    constexpr char kCrLf[] = "\r\n";
    auto addLine = [&](const char *heading, size_t headingLength) {
        s.append(heading, headingLength);
        s.append(text.mString);
        s.append(kCrLf, 2);
    };

    if (version.GetPath(&text)) addLine("Application/module path: ", 25);
    if (version.GetDescription(&text)) addLine("Application/module version name: ", 33);
    if (version.GetFileVersion(&text)) addLine("Application/module version: ", 28);
    if (version.GetDebugVersion(&text) && !text.mString.empty()) addLine("Application/module debug version: ", 34);
    if (version.GetSystemVersion(text.AsInterface()) && !text.mString.empty()) addLine("System version: ", 16);
    uint32_t total, available;
    if (version.GetMemory(&total, &available)) {
        s.append("System memory: ", 15);
        text.Sprintf("%u Megabytes total, %u Megabytes free.", total, available);
        s.append(text.mString);
        s.append(kCrLf, 2);
    }
    s.append("Application/module configuration: ", 34);
    s.append("ReleaseSRT", 10);
    s.append(kCrLf, 2);
    text.Destruct();
}

} // namespace appbase
