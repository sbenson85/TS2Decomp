#pragma once
// The hook rows' route into a real class. A real class's own objects carry our compiler's table, so its hook rows
// (adapters at the image's entries) are reached in game only by objects that carry the image's table: those the
// game's own code builds or finishes building with an inline store (cTSPerson's 0x5144a0 stores cDebugStream's
// table over a cRZOFStream it constructed). HookedTable is that table as the game sees it once the hooks are in: the
// image's table with every entry whose body has a hook row replaced by what the row installs (the others stay the
// original's code). A test stores it in an object our constructor built and runs the slots, so each adapter runs
// against the original's entry.
//
// DeleteHeapCopy runs a deleting destructor on a heap copy of an object and says whether it freed the copy
// (difftest::FreeRecorder sees the image's frees and ours alike), so the flags test of a deleting destructor is seen.
#include "difftest.h"
#include "game/game.h"
#include "hook/hooks.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

namespace hookedtable {

inline const HookSpec *HookAt(uint32_t rva)
{
    for (const HookSpec *h : RegisteredHooks())
        if (h->rva == rva) return h;
    return nullptr;
}

struct HookedTable {
    std::vector<void *> slots;
    size_t hooked = 0; // entries replaced

    HookedTable(uint32_t tableRva, size_t count) : slots(count)
    {
        std::memcpy(slots.data(), GameAddress<void>(tableRva), count * sizeof(void *));
        const uintptr_t base = reinterpret_cast<uintptr_t>(GameAddress<void>(0));
        for (void *&slot : slots) {
            if (const HookSpec *h = HookAt(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slot) - base))) {
                slot = h->replacement;
                ++hooked;
            }
        }
    }
    uint32_t Word() const { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slots.data())); }
};

// Calls slot `slot` (a deleting destructor) of a heap copy of the `bytes` bytes at `object` with `flags`. Returns
// whether the call returned the copy; `freed` says whether it freed it. A copy it left is freed here.
inline bool DeleteHeapCopy(const void *object, size_t bytes, int slot, uint32_t flags, bool &freed)
{
    using Deleting = void *(__thiscall *)(void *, uint32_t);
    void *heap = ::operator new(bytes);
    std::memcpy(heap, object, bytes);
    const void *const *vt = *static_cast<const void *const *const *>(heap);
    void *result;
    {
        difftest::FreeRecorder frees;
        result = reinterpret_cast<Deleting>(const_cast<void *>(vt[slot]))(heap, flags);
        frees.Stop();
        freed = frees.Freed(heap);
    }
    if (!freed) ::operator delete(heap);
    return result == heap;
}

} // namespace hookedtable
