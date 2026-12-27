#pragma once
// nTSSG::cAnimatable's animation-start primitives (lane 261126ae): primary slots 29 and 31, the two near-twin bodies that
// start a named animation on a target object's model. Each finds the target (an object id the owner's sim stack names),
// its model node and animated face, works out the animation's name from string tables (slot 29) or from the target's
// sim-object animation tables (slot 31, which falls back to string tables for a target without one), refuses a name the
// node already plays (after a debug dump when the singleton's trace switch is on), then has the model node build the
// animation tree and starts a track for it (class 0x9d0ce69) with the timing, blend and priority the operands and the
// sim's stack give. As with the look-at primitive (sg/AnimatableLookAt.h) the class is not declared yet: the bodies are
// the hooks' entry points, taking the object as the game hands it (`this` = the object base; the vbptr at +4). Hooked at
// their RVAs (src/hook/tables/AnimatableStartAnimation.cpp).
//
// Members they touch (a later cAnimatable members struct takes them over):
//   +0x004 the vbptr: word 2 the sim side ("the owner": slot 120 its sim object, whose slot 239 takes the error report), word 3 the
//          track list (slot 12 hands it the new track, slot 13 takes the 8-byte result back when it is set)
//   +0x144, +0x148 start ticks the operands may ask the animation to be timed from (0x7fffff00: none)
//   primary slot 23 checks the name (0: throw 0x73); slots 40-43 (slot 31 only) look a name up in the animation tables
#include <cstdint>

namespace nTSSG {

// The operand block both primitives are handed (the tree node's operands, read unaligned).
struct StartAnimationOperands {
    static constexpr int kIndex = 4;      // uint16: the animation's index in its table (entry = index + 1)
    static constexpr int kFlags = 6;      // bit 0 the channel bit, 1 the blend from stack word 2, 2 the index through the
                                          // sim's slot 30 (bounded by its slot 26), 3 the track's slot 12 bit, 4 the
                                          // priority from stack word 0, 5 the repeat count from stack word 1, 6 clear:
                                          // the blend-in mode, 7 clear: the track's slot 16 bit
    static constexpr int kBlend = 7;      // int8, in 32nds, when flag 1 is clear
    static constexpr int kTrackWord = 8;  // uint16 handed to the animation and the track's slot 10
    static constexpr int kTargetSlot = 0xa; // byte and word naming the target object to the sim stack's slot 7
    // Slot 29 only.
    static constexpr int kFlags29 = 0xe;  // bit 0 the channel bit from stack word 3, 1 the table object from stack word 5,
                                          // 2 / 3 time from +0x144 / +0x148, 4 the target's slot 221 after the start, 5 the
                                          // sim's definition, 6 a director controller, 7 clear: the track's slot 13 is 1.0
    // Slot 31 only.
    static constexpr int kTableKey = 0xd; // the animation table (0x80: the object's own list, primary slot 41)
    static constexpr int kWeight = 0xe;   // int8 percent (outside 0..100: 100)
    static constexpr int kLayer = 0xf;    // int8 clamped to 0..4 (4: layer 0, else 2n + 1)
    static constexpr int kSpeedFlags = 0x10; // bit 0 clear: the track's speed factor is 1.0, else 0
    static constexpr int kFlags31 = 0x13; // bit 0 the channel bit from stack word 3, 1 the facing from stack word 4, 2 the
                                          // table object from stack word 5, 3 the sim object's slot 121 word from stack
                                          // word 6, 4 / 5 time from +0x144 / +0x148, 6 the sim's definition, 7 the
                                          // target sim object's own definition (its slot 142)
};

struct cAnimatableStartAnimationBodies {
    // 0x276090 (primary slot 29, ret 8): starts the animation `operands` name on their target for the sim `sim`.
    // Returns 1 (also when the node builds no animation tree, which is reported to the owner). Throws (int16) 0x17 for a
    // missing target or table object, 0x41 for a missing interface, 8 for an index past the sim's list, 0x1c for a table
    // object without a sim object, 0x73 / 0x43 for a name primary slot 23 refuses or an empty name, 0x4e for a name the
    // node already plays and 0x70 for a repeat count of 0 or below -1.
    static __declspec(noinline) uint32_t __fastcall StartNamedAnimation(void *object, void *, void *sim,
                                                                        const uint8_t *operands);
    // 0x276ed0 (primary slot 31, ret 8): the same with the name from the target's animation tables, a weight, a layer,
    // a facing and the sim object's word. Also throws 0x4a for the object's own list without a sim object.
    static __declspec(noinline) uint32_t __fastcall StartKeyedAnimation(void *object, void *, void *sim,
                                                                        const uint8_t *operands);
};

} // namespace nTSSG
