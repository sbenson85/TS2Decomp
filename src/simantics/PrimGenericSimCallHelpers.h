#pragma once
// The helpers the GenericSimCall (0x58bc50) cases used to reach in the original: the stack-object marker check, the
// rectangle-list local of case 49, and the lot-transition attribute broadcast. They are replacements for their
// originals (hooked at the RVAs in db/status/SimAnticsGscHelpers.jsonl) and the gscorig:: wrappers call them.
#include <cstdint>

#include "ts/cTSObjectFootprint.h"

namespace gschelpers {

struct GscHelperAdapters {
    // 0x57ee10 (__cdecl, two arguments, result in al): the lot-transition broadcast. Returns 1 after posting the message,
    // 0 when no transition is active and the controller is not busy, and throws the short 0x9a when the lot has no family.
    static uint8_t __cdecl CheckAttribute(int32_t a, int32_t b);

    // 0x54b2d0 (__cdecl, one argument, result in al): whether the object's attribute table answers 0xd07b9ce9 to flag word
    // 0xcb and option bit 3 is set.
    static uint8_t __cdecl CheckStackObject(void *stackObject);

    // 0x57c6d0 (__thiscall) / 0x1d20f0 (__thiscall): the constructor and destructor of the empty rectangle list a case keeps
    // as a local (a RectBuffer: empty vector, extent (1, 1, -1, -1)).
    static RectBuffer *__fastcall ConstructRectList(RectBuffer *rects, void *);
    static void __fastcall DestructRectList(RectBuffer *rects, void *);
};

} // namespace gschelpers
