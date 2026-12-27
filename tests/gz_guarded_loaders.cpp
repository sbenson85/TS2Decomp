// GZCOM's four guarded loader wrappers (0x145602 FreeLibrary, 0x145637 GetProcAddress, 0x14567e LoadLibraryA,
// 0x1456c0 LoadLibraryW) against the originals, the imports pointed at recorders: arguments, result and output word.
// Narrowed: the faulting import is run on ours only. The originals set their frames with the image's __SEH_prolog and
// their handler is in the mapped image, which the loader never registered (SafeSEH), so a fault there ends the process;
// their handlers (the except block of each, returning false) are what ours is checked for.

#include "difftest.h"

#include "gz/GZCOM.h"

#include <windows.h>

#include <cstdint>
#include <random>
#include <vector>

namespace {

std::vector<uintptr_t> gLog;
uintptr_t gAnswer;
bool gFault;

void Record(uintptr_t which, const void *a, const void *b = nullptr)
{
    gLog.push_back(which);
    gLog.push_back(reinterpret_cast<uintptr_t>(a));
    gLog.push_back(reinterpret_cast<uintptr_t>(b));
    if (gFault) RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
}
BOOL WINAPI FakeFree(void *module) { return Record(1, module), TRUE; }
void *WINAPI FakeProc(void *module, const char *name) { return Record(2, module, name), reinterpret_cast<void *>(gAnswer); }
void *WINAPI FakeLoadA(const char *name) { return Record(3, name), reinterpret_cast<void *>(gAnswer); }
void *WINAPI FakeLoadW(const wchar_t *name) { return Record(4, name), reinterpret_cast<void *>(gAnswer); }

struct Slot {
    void **slot;
    void *old;
    Slot(difftest::Context &ctx, uint32_t rva, const void *fake) : slot(ctx.image.At<void *>(rva)), old(*slot)
    {
        *slot = const_cast<void *>(fake);
    }
    ~Slot() { *slot = old; }
};

} // namespace

DIFF_TEST(GZCOM_GuardedLoaders, 0x145602)
{
    Slot free(ctx, 0xd9a120, reinterpret_cast<const void *>(&FakeFree));
    Slot proc(ctx, 0xd9a124, reinterpret_cast<const void *>(&FakeProc));
    Slot loadA(ctx, 0xd9a128, reinterpret_cast<const void *>(&FakeLoadA));
    Slot loadW(ctx, 0xd9a12c, reinterpret_cast<const void *>(&FakeLoadW));
    auto originalFree = ctx.Original<void(__cdecl *)(void *)>(0x145602);
    auto originalProc = ctx.Original<bool(__cdecl *)(void **, void *const *, const char *)>(0x145637);
    auto originalA = ctx.Original<bool(__cdecl *)(void **, const char *)>(0x14567e);
    auto originalW = ctx.Original<bool(__cdecl *)(void **, const wchar_t *)>(0x1456c0);
    std::mt19937 r(0x145602);
    static const char kName[] = "a";
    static const wchar_t kWide[] = L"b";
    gFault = false;
    for (int i = 0; i < 200; ++i) {
        gAnswer = i % 5 == 0 ? 0 : r();
        void *const module = reinterpret_cast<void *>(uintptr_t(r()));
        const int which = i % 4;
        void *outA = reinterpret_cast<void *>(0x11), *outB = reinterpret_cast<void *>(0x11);
        bool a = true, b = true;
        gLog.clear();
        if (which == 0) originalFree(module);
        if (which == 1) a = originalProc(&outA, &module, kName);
        if (which == 2) a = originalA(&outA, kName);
        if (which == 3) a = originalW(&outA, kWide);
        const std::vector<uintptr_t> log = gLog;
        gLog.clear();
        if (which == 0) GuardedFreeLibrary(module);
        if (which == 1) b = GuardedGetProcAddress(&outB, &module, kName);
        if (which == 2) b = GuardedLoadLibraryA(&outB, kName);
        if (which == 3) b = GuardedLoadLibraryW(&outB, kWide);
        ++ctx.cases;
        if (log != gLog || a != b || outA != outB) ctx.Fail("case %d wrapper %d differs", i, which);
    }
    // Ours alone: a fault in the import is swallowed, false is answered and the output word is left.
    gFault = true;
    void *out = reinterpret_cast<void *>(0x22);
    void *const module = nullptr;
    gLog.clear();
    GuardedFreeLibrary(module);
    ++ctx.cases;
    if (GuardedGetProcAddress(&out, &module, kName) || GuardedLoadLibraryA(&out, kName) || GuardedLoadLibraryW(&out, kWide) ||
        out != reinterpret_cast<void *>(0x22) || gLog.size() != 12)
        ctx.Fail("a faulting import was not answered with false");
    gFault = false;
}
