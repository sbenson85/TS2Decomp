// The own-function entry recorder (src/hook/entrytrace.h; a TS2_ENTRYTRACE build only: this file is empty in every other
// build). Not a differential test (no original function): rva 0. __penter must give back every register, the flags, the
// x87 stack and the SSE registers, at a place's first call and at later ones, and record exactly the return address.
// (That each instrumented function calls __penter first is the compiler's; tools/entrycov.py checks it in the exe.)
#if TS2_ENTRYTRACE
#include "difftest.h"

#include "hook/entrytrace.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <random>

extern "C" void __cdecl _penter();

namespace {

struct State {
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax; // pushad's order, from the lowest address
    uint32_t flags;
    double st[3];
    alignas(16) uint32_t xmm[8][4];
};

State gIn, gOut;
uint32_t gSavedEsp, gStackAfter;
uint32_t gReturnAddress;

// Loads gIn into the registers, calls __penter from one fixed place and stores what came back in gOut. The stack pointer
// is compared by itself (gStackAfter); esp of State is unused.
__declspec(naked) void __cdecl CallPenter()
{
    __asm {
        pushad
        mov gReturnAddress, offset after
        movups xmm0, gIn.xmm[0]
        movups xmm1, gIn.xmm[16]
        movups xmm2, gIn.xmm[32]
        movups xmm3, gIn.xmm[48]
        movups xmm4, gIn.xmm[64]
        movups xmm5, gIn.xmm[80]
        movups xmm6, gIn.xmm[96]
        movups xmm7, gIn.xmm[112]
        fld gIn.st[16]
        fld gIn.st[8]
        fld gIn.st[0]
        mov gSavedEsp, esp
        push gIn.flags
        mov edi, gIn.edi
        mov esi, gIn.esi
        mov ebp, gIn.ebp
        mov ebx, gIn.ebx
        mov edx, gIn.edx
        mov ecx, gIn.ecx
        mov eax, gIn.eax
        popfd
        call _penter
    after:
        mov gOut.eax, eax
        mov gStackAfter, esp
        mov esp, gSavedEsp
        pushfd
        pop gOut.flags
        cld
        mov gOut.edi, edi
        mov gOut.esi, esi
        mov gOut.ebp, ebp
        mov gOut.ebx, ebx
        mov gOut.edx, edx
        mov gOut.ecx, ecx
        fstp gOut.st[0]
        fstp gOut.st[8]
        fstp gOut.st[16]
        movups gOut.xmm[0], xmm0
        movups gOut.xmm[16], xmm1
        movups gOut.xmm[32], xmm2
        movups gOut.xmm[48], xmm3
        movups gOut.xmm[64], xmm4
        movups gOut.xmm[80], xmm5
        movups gOut.xmm[96], xmm6
        movups gOut.xmm[112], xmm7
        popad
        ret
    }
}

} // namespace

DIFF_TEST(HostEntryTrace_Registers, 0)
{
    constexpr uint32_t kFlags = 0x8d5; // CF PF AF ZF SF OF: the arithmetic flags (DF stays clear, as the ABI has it)
    std::mt19937 rng(20261224);
    for (int i = 0; i < 2000; ++i, ++ctx.cases) {
        for (uint32_t *p = &gIn.edi; p <= &gIn.eax; ++p) *p = rng();
        gIn.flags = 0x202 | (rng() & kFlags); // the fixed bit and IF
        for (double &d : gIn.st) d = static_cast<int32_t>(rng()) / 256.0;
        for (auto &x : gIn.xmm)
            for (uint32_t &word : x) word = rng();
        CallPenter();
        if (gOut.eax != gIn.eax || gOut.ebx != gIn.ebx || gOut.ecx != gIn.ecx || gOut.edx != gIn.edx || gOut.esi != gIn.esi ||
            gOut.edi != gIn.edi || gOut.ebp != gIn.ebp)
            ctx.Fail("call %d: a general register changed", i);
        if ((gOut.flags ^ gIn.flags) & kFlags) ctx.Fail("call %d: flags %x, want %x", i, gOut.flags, gIn.flags);
        if (gStackAfter != gSavedEsp) ctx.Fail("call %d: the stack pointer moved by %d", i, static_cast<int>(gStackAfter - gSavedEsp));
        if (std::memcmp(gOut.st, gIn.st, sizeof gIn.st) != 0) ctx.Fail("call %d: the x87 stack changed", i);
        if (std::memcmp(gOut.xmm, gIn.xmm, sizeof gIn.xmm) != 0) ctx.Fail("call %d: an SSE register changed", i);
    }
    if (!EntryTraceSeen(gReturnAddress)) ctx.Fail("the return address was not recorded");
    if (EntryTraceSeen(gReturnAddress - 1) || EntryTraceSeen(gReturnAddress + 1)) ctx.Fail("a neighbour was recorded");
    if (EntryTraceSeen(0) || EntryTraceSeen(~0u)) ctx.Fail("an address outside the module reads as recorded");
}
#endif
