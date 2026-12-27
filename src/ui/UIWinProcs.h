#pragma once
#include <cstddef>
#include <cstdint>

// UI window-procedure style functions (RVAs 1.18.0.187). `this` is the object the original is called with:
// for a subobject slot, the subobject's address (the vtable slot's own `ecx`), not the start of the most
// derived object. Offsets below are from that `this`.

// The cIGZWinMsgBox subobject of cGZWinMsgBox, at +252 (0xfc) of the object (its primary vtable is 0xe56868).
class cGZWinMsgBoxAt252 {
public:
    // Slot 6 of this subobject (named vf252_6), 0x9529e5 (11 bytes): `this - 0xfc` becomes the object, then it
    // tail-jumps to the object's primary vtable slot 5 (at 0x14) with the object as `this`. Nothing is pushed,
    // so the result is whatever that slot returns, in eax, unchanged.
    uint32_t ForwardToTeardown();
};
