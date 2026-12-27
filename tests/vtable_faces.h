// Shared helpers for tests of classes converted to real C++ inheritance (lanes 261122e, 261122g; docs/standalone-shape.md,
// "Converting a hand-built class to real inheritance"):
//   - our compiler's tables (vtables `??_7`, vbtables `??_8`) named for the linker, so a test can store them and map them
//     to the image's table of the same face: VTFACES_TABLES / VTFACES_MAP. A dumped word that is one of ours is
//     recorded as the image's, so both sides compare as one and a table at the wrong face does not;
//   - the slots-test call: one slot of the vtable an object carries, `this` the face, 0-3 stack words (CallSlot).
// Usage (a family's fixture):
//   #define MY_TABLES(X) X(MyVt, "??_7cFoo@ns@@6B@", 0xe00000) X(MyVbt, "??_8cFoo@ns@@7B@", 0xe00040)
//   VTFACES_TABLES(MY_TABLES);  // namespace scope, once per header; the `;` keeps testweaken.py parsing what follows
//   uint32_t VtWord(uint32_t w) { return VTFACES_MAP(MY_TABLES, w, base::VtWord(w)); }
// The symbols' names come from the object's symbol table (tools/matchcheck.py's Obj, or dumpbin /symbols); a wrong name
// fails the link, so a table can't silently drift.
#pragma once
#include "game/game.h"

#include <cstdint>

#define VTFACES_ALIAS_(n, sym, rva) __pragma(comment(linker, "/alternatename:_VTF_" #n "=" sym))
#define VTFACES_DECL_(n, sym, rva) extern "C" const uint8_t VTF_##n;
// Names each table for the linker and declares it (`VTF_<n>`).
#define VTFACES_TABLES(LIST) LIST(VTFACES_ALIAS_) LIST(VTFACES_DECL_)
#define VTFACES_CASE_(n, sym, rva)                                                                                       \
    if (w_ == uint32_t(uintptr_t(&VTF_##n))) return uint32_t(uintptr_t(GameAddress<void>(rva)));
// The image's table for a word that is one of LIST's, else `otherwise`.
#define VTFACES_MAP(LIST, word, otherwise)                                                                                \
    [&](uint32_t w_) -> uint32_t {                                                                                        \
        LIST(VTFACES_CASE_)                                                                                               \
        return otherwise;                                                                                                 \
    }(word)

namespace vtfaces {

// Slot `slot` of the vtable at `self` (the object's own: the game's on the original side, ours on ours).
inline void *SlotOf(const void *self, unsigned slot) { return (*static_cast<void *const *const *>(self))[slot]; }

// Calls slot `slot` of `self`'s vtable with `args` (0-7) stack words; returns eax. Thiscall through __fastcall: `this`
// in ecx, edx unused.
inline uint32_t CallSlot(void *self, unsigned slot, unsigned args, const uint32_t *a)
{
    void *const fn = SlotOf(self, slot);
    switch (args) {
    case 0: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fn)(self, nullptr);
    case 1: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fn)(self, nullptr, a[0]);
    case 2: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t)>(fn)(self, nullptr, a[0], a[1]);
    // 4-7 stack words (lane 261122r: the key-channel slots).
    case 4:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t)>(fn)(
            self, nullptr, a[0], a[1], a[2], a[3]);
    case 5:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(
            fn)(self, nullptr, a[0], a[1], a[2], a[3], a[4]);
    case 6:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                                       uint32_t)>(fn)(self, nullptr, a[0], a[1], a[2], a[3], a[4], a[5]);
    case 7:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                                       uint32_t, uint32_t)>(fn)(self, nullptr, a[0], a[1], a[2], a[3], a[4],
                                                                                a[5], a[6]);
    default:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t)>(fn)(self, nullptr, a[0],
                                                                                                        a[1], a[2]);
    }
}

// A slots-test case: the face (an index the test maps to an address), the slot, the stack words and what the slot
// answers ('v' nothing, 'd' a word, 'p' a pointer, 'b' a bool in al).
struct SlotCase {
    uint8_t face, slot, args;
    char ret;
};

} // namespace vtfaces
