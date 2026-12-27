// A crash in an image-free program prints where it happened, as an offset into the exe that the linker map
// (gmdc_decode.map, /MAP) names, then the process exits as it would have. No debugger is needed to read it.
//
// In an _unmapped program (CMakeLists.txt, ts2_unmapped_twin) an address of the game's image is where a hosted game has it,
// with nothing there, so using one crashes: the report then names the RVA and what was tried on it.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "crash_report.h"

#include <cstdio>

namespace {

constexpr uintptr_t kGameBase = 0xa0000000, kGameSpan = 0x02000000; // where a hosted game has the image, and more than its size

// What the access violation was trying to do. Without DEP the processor reports running an address as reading it.
const char *Attempt(const EXCEPTION_RECORD &r)
{
    constexpr ULONG_PTR kWrite = 1, kExecute = 8;
    const ULONG_PTR kind = r.ExceptionInformation[0];
    if (kind == kExecute || r.ExceptionInformation[1] == reinterpret_cast<ULONG_PTR>(r.ExceptionAddress)) return "executing";
    return kind == kWrite ? "writing" : "reading";
}

// How many of the `limit` words from `from` can be read: the stack may end before them, and esp may be anything.
unsigned ReadableWords(const uintptr_t *from, unsigned limit)
{
    constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                                PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY; // not PAGE_NOACCESS
    MEMORY_BASIC_INFORMATION region;
    if (!VirtualQuery(from, &region, sizeof region)) return 0;
    if (region.State != MEM_COMMIT || !(region.Protect & kReadable) || (region.Protect & PAGE_GUARD)) return 0;
    const uintptr_t end = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
    const uintptr_t words = (end - reinterpret_cast<uintptr_t>(from)) / sizeof *from;
    return words < limit ? unsigned(words) : limit;
}

} // namespace

void crashreport::Print(const EXCEPTION_POINTERS *info)
{
    const EXCEPTION_RECORD &r = *info->ExceptionRecord;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto at = reinterpret_cast<uintptr_t>(r.ExceptionAddress);
    std::fflush(stdout);
    std::fprintf(stderr, "crash: exception 0x%08lx at 0x%08x (exe offset 0x%08x, preferred 0x%08x)",
                 static_cast<unsigned long>(r.ExceptionCode), unsigned(at), unsigned(at - base),
                 unsigned(at - base + 0x400000));
    if (r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r.NumberParameters >= 2) {
        const uintptr_t address = r.ExceptionInformation[1];
        std::fprintf(stderr, ", %s 0x%08x", Attempt(r), unsigned(address));
        if (address - kGameBase < kGameSpan)
            std::fprintf(stderr, "\n  the game's image, which isn't here: %s image RVA 0x%x", Attempt(r),
                         unsigned(address - kGameBase));
    }
    const CONTEXT &c = *info->ContextRecord;
    std::fprintf(stderr, "\n  eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx\n", c.Eax,
                 c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp);
    // The words at the top of the stack: return addresses among them name the callers.
    const auto *stack = reinterpret_cast<const uintptr_t *>(c.Esp);
    std::fprintf(stderr, "  stack (exe offsets where in the image):");
    std::fflush(stderr); // what is known is out before the stack is read
    const unsigned words = ReadableWords(stack, 48);
    for (unsigned i = 0; i < words; ++i) {
        const uintptr_t w = stack[i];
        if (w >= base && w < base + 0x01000000) std::fprintf(stderr, " [%u]0x%08x", i, unsigned(w - base + 0x400000));
    }
    std::fprintf(stderr, "\n");
    std::fflush(stderr);
}

namespace {

LONG WINAPI Report(EXCEPTION_POINTERS *info)
{
    crashreport::Print(info);
    return EXCEPTION_CONTINUE_SEARCH;
}

struct Install {
    Install() { SetUnhandledExceptionFilter(&Report); }
} gInstall;

} // namespace
