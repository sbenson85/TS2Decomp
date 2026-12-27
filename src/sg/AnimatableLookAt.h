#pragma once
// nTSSG::cAnimatable's look-at primitive (lane 261126z): primary slot 33, the animation primitive that turns an
// animatable's head toward a target (another object's bounding box or slot, the camera, or a point the target's model
// names) by starting a look-at controller and a track for it. As with the cObject bodies (sg/cObjectShadowSetup.h),
// the class itself is not declared yet: the body is the hook's entry point, taking the object as the game hands it
// (`this` = the object base; the vbptr at +4). Hooked at its RVA (src/hook/tables/AnimatableLookAt.cpp).
//
// Members it touches (a later cAnimatable members struct takes them over):
//   +0x004 the vbptr: word 2 the sim side (called "the owner" below; its slot 120 is the owner's sim object, slot 24 the
//          interface lookup; slots 34 and 127 are asked too, purpose not pinned down), word 3 the track list (slot 1 the
//          report, slot 2 adds a track, slot 14 / 23 the channels, slot 17 finds a track)
//   +0x198 the tick of the last start, +0x19c how many starts that tick has seen (more than 25 throws 0x95)
#include <cstdint>

namespace nTSSG {

// The look-at operand block the primitive is handed (the game's tree node operands, read unaligned).
struct LookAtOperands {
    static constexpr int kFlags = 4;         // bit 0 channel mode, 1 a9, 2 a13, 3 angle 1 from the stack, 4 the hold
                                             // time from the stack, 5 skip the level check, 6 skip the can-look check,
                                             // 7 the camera
    static constexpr int kStackSlot = 5;     // the operand that names the target object (byte, word)
    static constexpr int kStackIndex = 6;
    static constexpr int kAngle1 = 8;        // in half-degrees
    static constexpr int kAngle2 = 9;
    static constexpr int kHoldTime = 0xa;    // int16; -1 for ever
    static constexpr int kPointIndex = 0xc;  // the target model's slot / bone / joint index
    static constexpr int kTrackWord = 0xd;   // uint16 handed to the track's slot 10
    static constexpr int kPointKind = 0x12;  // 0 the bounding box, 1-3 the kinds of point the model names
    static constexpr int kFlags2 = 0x13;     // bit 0 / 1 angle 2 from the stack (2 or 1), bit 2 clear: track slot 13
};

struct cAnimatableLookAtBodies {
    // 0x279630 (ret 8): starts a look at `operands`'s target for the running tree's stack frame `sim`
    // (cTSTreeStackElem; its triple, sg/AnimatablePlaybackCommon.h TripleOf, goes to the new track and the report). Returns 1 when the look started (or channel mode updated the channels), 0 when the
    // owner is busy or the target cannot be looked at (then reported to the track list). Throws (int16) 0x41, 0x42 for
    // a missing interface, 0x17 for a missing target, 0x1b for an index past the target's points, 0x4b for a target
    // without a model, 0x51 for an angle that is not positive and 0x95 for too many starts in one tick.
    static __declspec(noinline) uint32_t __fastcall StartLookAt(void *object, void *, void *sim,
                                                                const uint8_t *operands);
};

} // namespace nTSSG
