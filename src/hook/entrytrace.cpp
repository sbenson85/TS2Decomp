// The recorder of the TS2_ENTRYTRACE build: see src/hook/entrytrace.h. CMakeLists.txt compiles this file without /Gh and
// puts it in ts2core.lib, so every program that links instrumented code has it (__penter's symbols pull it in).
//
// The TLS callback runs before the C runtime starts and again under the loader lock after every other thread has been
// stopped, perhaps inside the heap: only kernel32 calls and static buffers here, no CRT and no allocation.
#include "hook/entrytrace.h"

#include <windows.h>

#include <cstdint>

extern "C" {
// Read by __penter (src/hook/entrytrace.asm).
uint32_t gEntryTraceBase = 0;
uint32_t gEntryTraceSize = 0;
uint32_t *volatile gEntryTraceBits = nullptr;

extern IMAGE_DOS_HEADER __ImageBase; // the linker's: this module
}

namespace {

constexpr DWORD kWriterPeriodMs = 5000;

wchar_t gPath[MAX_PATH];
wchar_t gTempPath[MAX_PATH + 4];
CRITICAL_SECTION gDumpLock; // the writer thread against a caller's EntryTraceDump
char gText[1 << 16];
DWORD gTextUsed = 0;

const IMAGE_NT_HEADERS32 *Headers()
{
    return reinterpret_cast<const IMAGE_NT_HEADERS32 *>(reinterpret_cast<const uint8_t *>(&__ImageBase) + __ImageBase.e_lfanew);
}

uint32_t Words() { return (gEntryTraceSize + 31) / 32; }

wchar_t *AppendDecimal(wchar_t *out, uint32_t value, int digits)
{
    for (int i = digits - 1; i >= 0; --i, value /= 10) out[i] = static_cast<wchar_t>(L'0' + value % 10);
    out[digits] = 0;
    return out + digits;
}

// The output path, made at start-up: the program may change its current folder later.
void SetPath()
{
    wchar_t asked[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"TS2_ENTRYTRACE_OUT", asked, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        n = GetFullPathNameW(asked, MAX_PATH, gPath, nullptr);
        if (n == 0 || n >= MAX_PATH) n = 0;
    } else {
        n = 0;
    }
    if (n > 0) {
        const DWORD attributes = GetFileAttributesW(gPath);
        if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY)) return; // a file
        if (gPath[n - 1] != L'\\' && n + 1 < MAX_PATH) gPath[n++] = L'\\';
    } else {
        n = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), gPath, MAX_PATH);
        while (n > 0 && gPath[n - 1] != L'\\') --n;
    }
    constexpr DWORD kNameLength = 48; // ts2entries-20261224-120000-4294967295.txt and its zero
    if (n + kNameLength > MAX_PATH) {
        gPath[0] = 0;
        return;
    }
    SYSTEMTIME now;
    GetLocalTime(&now);
    wchar_t *out = gPath + n;
    for (const wchar_t *p = L"ts2entries-"; *p; ++p) *out++ = *p;
    out = AppendDecimal(out, now.wYear, 4);
    out = AppendDecimal(out, now.wMonth, 2);
    out = AppendDecimal(out, now.wDay, 2);
    *out++ = L'-';
    out = AppendDecimal(out, now.wHour, 2);
    out = AppendDecimal(out, now.wMinute, 2);
    out = AppendDecimal(out, now.wSecond, 2);
    *out++ = L'-';
    int digits = 1;
    for (DWORD v = GetCurrentProcessId(); v >= 10; v /= 10) ++digits;
    out = AppendDecimal(out, GetCurrentProcessId(), digits);
    for (const wchar_t *p = L".txt"; *p; ++p) *out++ = *p;
    *out = 0;
}

bool Flush(HANDLE file)
{
    DWORD written = 0;
    const bool ok = WriteFile(file, gText, gTextUsed, &written, nullptr) && written == gTextUsed;
    gTextUsed = 0;
    return ok;
}

void Put(const char *text)
{
    while (*text) gText[gTextUsed++] = *text++;
}

void PutHex(uint32_t value)
{
    int shift = 28;
    while (shift > 0 && !(value >> shift)) shift -= 4;
    for (; shift >= 0; shift -= 4) gText[gTextUsed++] = "0123456789abcdef"[(value >> shift) & 15];
}

void PutDecimal(uint32_t value)
{
    char digits[10];
    int n = 0;
    do digits[n++] = static_cast<char>('0' + value % 10);
    while (value /= 10);
    while (n) gText[gTextUsed++] = digits[--n];
}

bool WriteEntries(HANDLE file)
{
    bool ok = true;
    gTextUsed = 0;
    Put("# ts2entries 1 host ");
    PutHex(Headers()->FileHeader.TimeDateStamp);
    Put("\n");
    const uint32_t first = gEntryTraceBase - static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&__ImageBase));
    const uint32_t words = Words();
    uint32_t count = 0;
    for (uint32_t i = 0; i < words; ++i) {
        for (uint32_t bits = gEntryTraceBits[i]; bits; bits &= bits - 1) {
            DWORD bit;
            _BitScanForward(&bit, bits);
            PutHex(first + i * 32 + bit);
            Put("\n");
            ++count;
            if (gTextUsed > sizeof gText - 64) ok = Flush(file) && ok;
        }
    }
    Put("# end ");
    PutDecimal(count);
    Put("\n");
    return Flush(file) && ok;
}

// Written beside the file and moved over it, so that a process ended in the middle leaves the last whole one.
bool Dump()
{
    if (!gEntryTraceBits || !gPath[0]) return false;
    const HANDLE file = CreateFileW(gTempPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const bool ok = WriteEntries(file);
    CloseHandle(file);
    return ok && MoveFileExW(gTempPath, gPath, MOVEFILE_REPLACE_EXISTING);
}

uint32_t Count()
{
    uint32_t count = 0;
    const uint32_t words = Words();
    for (uint32_t i = 0; i < words; ++i)
        for (uint32_t bits = gEntryTraceBits[i]; bits; bits &= bits - 1) ++count;
    return count;
}

DWORD WINAPI Writer(void *)
{
    for (uint32_t last = 0;;) {
        Sleep(kWriterPeriodMs);
        const uint32_t now = Count(); // bits are only ever set, so the same count is the same set
        if (now != last && EntryTraceDump()) last = now;
    }
}

void NTAPI OnProcess(void *, DWORD reason, void *)
{
    if (reason == DLL_PROCESS_ATTACH) EntryTraceInit();
    // Not EntryTraceDump: a thread stopped while it held the lock never gives it back, and no other thread is left.
    if (reason == DLL_PROCESS_DETACH) Dump();
}

} // namespace

// The program's TLS callback list: the loader calls OnProcess before the program's entry point, and at ExitProcess.
#pragma comment(linker, "/INCLUDE:__tls_used")
#pragma comment(linker, "/INCLUDE:_gEntryTraceTls")
#pragma section(".CRT$XLB", long, read)
extern "C" __declspec(allocate(".CRT$XLB")) const PIMAGE_TLS_CALLBACK gEntryTraceTls;
extern "C" __declspec(allocate(".CRT$XLB")) const PIMAGE_TLS_CALLBACK gEntryTraceTls = &OnProcess;

bool EntryTraceInit()
{
    if (gEntryTraceBits) return true;
    // The span of the module's executable sections, in addresses of one bit each (an eighth of the code's size).
    const IMAGE_NT_HEADERS32 *nt = Headers();
    const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
    uint32_t lo = ~0u, hi = 0;
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (!(section->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const uint32_t end = section->VirtualAddress + section->Misc.VirtualSize;
        if (section->VirtualAddress < lo) lo = section->VirtualAddress;
        if (end > hi) hi = end;
    }
    if (lo >= hi) return false;
    InitializeCriticalSection(&gDumpLock);
    SetPath();
    lstrcpynW(gTempPath, gPath, MAX_PATH);
    lstrcatW(gTempPath, L".tmp");
    gEntryTraceBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&__ImageBase)) + lo;
    gEntryTraceSize = hi - lo;
    gEntryTraceBits = static_cast<uint32_t *>(VirtualAlloc(nullptr, Words() * 4, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    return gEntryTraceBits != nullptr;
}

bool EntryTraceDump()
{
    if (!gEntryTraceBits) return false;
    EnterCriticalSection(&gDumpLock);
    const bool ok = Dump();
    LeaveCriticalSection(&gDumpLock);
    return ok;
}

const char *StartEntryTraceWriter()
{
    if (!EntryTraceInit()) return "entrytrace: no memory for its bitmap; off";
    if (!EntryTraceDump()) return "entrytrace: cannot write its file (TS2_ENTRYTRACE_OUT, else beside the program)";
    if (const HANDLE thread = CreateThread(nullptr, 0, &Writer, nullptr, 0, nullptr)) CloseHandle(thread);
    return "entrytrace: on; writing ts2entries-*.txt beside the host (or TS2_ENTRYTRACE_OUT)";
}

bool EntryTraceSeen(uintptr_t returnAddress)
{
    const uint32_t bit = static_cast<uint32_t>(returnAddress) - gEntryTraceBase;
    return gEntryTraceBits && bit < gEntryTraceSize && ((gEntryTraceBits[bit / 32] >> (bit % 32)) & 1);
}
