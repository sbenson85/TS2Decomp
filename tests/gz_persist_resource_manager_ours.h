#pragma once
// Our side of the resource manager tests: calls the hook adapter (what the game would reach) with the same argument
// words the original gets. The adapters are __fastcall (this, unused edx, args), which a __thiscall call matches.
#include "gz/cGZPersistResourceManager.h"
#include "shape.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

template <class R, class... P, class... A>
R Ours(R(__fastcall *adapter)(P...), void *self, A... args)
{
    static_assert(sizeof...(P) == sizeof...(A) + 2, "adapter argument count");
    static_assert(((sizeof(A) <= sizeof(uint32_t)) && ...), "every argument is one stack word");
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(adapter)(self, args...);
}

// The body behind a vtable entry: an adjustor thunk (`sub ecx, n; jmp body`) is followed, so a patch lands where a
// qualified call lands too; a vcall thunk is refused (it is no body, and a patch there would never be hit).
inline void *ManagerEntryBody(void *code, unsigned slot)
{
    const auto *b = static_cast<const uint8_t *>(code);
    const unsigned subLength = b[0] == 0x83 && b[1] == 0xe9 ? 3 : b[0] == 0x81 && b[1] == 0xe9 ? 6 : 0;
    if (subLength && b[subLength] == 0xe9) {
        int32_t relative;
        std::memcpy(&relative, b + subLength + 1, sizeof relative);
        b += subLength + 5 + relative;
        code = const_cast<uint8_t *>(b);
    }
    uint32_t offset;
    // Primary slot 27's body is itself `return AddSegmentToFront(segment)`, a virtual tail call to slot 28 with a
    // thunk's bytes: the one entry allowed to look like one.
    if (shape::VcallThunkOffset(code, &offset) && !(slot == 27 && offset == 28 * 4)) {
        std::fprintf(stderr, "OurManagerBody: %p is a vcall thunk (slot %u), not a body\n", code, offset / 4);
        std::fflush(stderr);
        std::abort();
    }
    return code;
}

// The function our cGZPersistResourceManager's vtable at byte offset `face` holds at `slot` (what a subclass inherits,
// and what a qualified call to it reaches). Face 0 is the manager's own interface, face 4 the system service.
inline void *OurManagerBody(unsigned slot, unsigned face = 0)
{
    static void **tables[2];
    if (!tables[0]) {
        void *p = ::operator new(cGZPersistResourceManager::kSize);
        std::memset(p, 0, cGZPersistResourceManager::kSize);
        cGZPersistResourceManager *const manager = cGZPersistResourceManagerAdapters::Construct(p, nullptr);
        tables[0] = shape::VTableAt(p, 0);
        tables[1] = shape::VTableAt(p, 4);
        cGZPersistResourceManagerAdapters::Destruct(manager, nullptr);
        ::operator delete(p);
    }
    return ManagerEntryBody(tables[face / 4][slot], slot);
}
