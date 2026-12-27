#pragma once
// Calling a vtable slot by number with dword arguments, the stack pointer checked around the call: a slot that pops
// more or fewer bytes than were pushed (a wrong arity on either side) leaves gStackSkew non-zero, which a slots test
// logs. The stack is put back after the call either way.
#include <cstdint>

namespace slotcall {

inline int32_t gStackSkew = 0;

inline uint32_t CallChecked(const void *fn, void *self, const uint32_t *args, uint32_t count)
{
    uint32_t result, before, after;
    __asm {
        mov before, esp
        mov ecx, count
        mov edx, args
    push_next:
        test ecx, ecx
        jz pushed
        dec ecx
        push dword ptr [edx + ecx * 4]
        jmp push_next
    pushed:
        mov ecx, self
        call fn
        mov result, eax
        mov after, esp
        mov esp, before
    }
    if (after != before) gStackSkew = int32_t(after - before);
    return result;
}

// Slot `slot` of the object `face` (__thiscall), with the arguments given.
template <class... A> uint32_t Slot(void *face, unsigned slot, A... a)
{
    static_assert(((sizeof(A) == 4) && ...), "dword arguments only");
    const uint32_t args[sizeof...(A) + 1] = {(uint32_t)(uintptr_t)a..., 0};
    return CallChecked((*static_cast<void ***>(face))[slot], face, args, uint32_t(sizeof...(A)));
}

} // namespace slotcall
