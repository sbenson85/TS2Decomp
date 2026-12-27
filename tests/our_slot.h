#pragma once
// The vtable route for a test that already compares a virtual member's original with the hook's adapter: the original side's
// call runs a third time with the function our class's own vtable holds in the slot where the game's vtable holds the
// original (docs/lane/test/shape-classes.md). The call is written once, for the original's address:
//
//   const auto original = ourslot::Route<Fn>(ctx, 0x577460, cTSTreeSim::kVTable, 38);
//   ... original(sim, args) ...     // the original; inside a Through scope, our slot
//
// HasSlot says whether the calls made since it was last cleared have a slot of ours at all (a function that is in no slot of
// the table has not: there is nothing to run a third time). Route never clears it: whoever asks HasSlot sets gHasSlot to false
// before the calls it asks about.
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include <cstdint>

namespace ourslot {

inline bool gThrough = false;
inline bool gHasSlot = false;

struct Through {
    Through() { gThrough = true; }
    ~Through() { gThrough = false; }
    Through(const Through &) = delete;
    Through &operator=(const Through &) = delete;
};

template <class Fn> struct Routed {
    Fn mOriginal, mOurs;
    template <class... A> auto operator()(A... args) const
    {
        gHasSlot = gHasSlot || mOurs != nullptr;
        return (gThrough && mOurs ? mOurs : mOriginal)(args...);
    }
};

// `vtableRva`: the game's table of the face, registered in tests/vt_pairs.cpp (without a registration the test fails).
template <class Fn> Routed<Fn> Route(difftest::Context &ctx, uint32_t rva, uint32_t vtableRva, unsigned slots)
{
    void *const *const ours = vtpair::OurTable(vtableRva);
    if (!ours) ctx.Fail("no table of ours is registered for 0x%x", vtableRva);
    const unsigned slot = shape::SlotOf(vtableRva, slots, rva);
    return {ctx.Original<Fn>(rva), ours && slot != ~0u ? reinterpret_cast<Fn>(ours[slot]) : nullptr};
}

} // namespace ourslot
