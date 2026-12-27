#pragma once
// nTSSG::cAnimatable's reach primitive (lane 261126af): primary slot 34, the animation primitive that has a sim reach
// for an object (or a slot of a container, or the floor): it works out where the target lies relative to the sim,
// chooses the reach's animation names, and queues the reach as up to five tracks (the "-iktransjig" positioning
// pass, the approach, the transition, the reach itself and the follow-through), each placed with an IK transform. On
// later ticks the kept track says whether the reach has ended. As with the other cAnimatable bodies
// (sg/AnimatableLookAt.h) the class itself is not declared yet: the body is the hook's entry point, taking the object
// as the game hands it (`this` = the object base; the vbptr at +4). Hooked at its RVA (src/hook/tables/AnimatableReach.cpp).
//
// Members it touches (a later cAnimatable members struct takes them over; the play slot keeps the same ones):
//   +0x004 the vbptr: word 2 the sim side ("the owner": slot 120 its sim object; slots 34 and 53 give the attached
//          animation's last two settings), word 3 the track list. The lot comes from the model's scene node (its
//          virtual-base word 2, slot 34).
//   +0x144 / +0x148 the last start's and last event's ticks (kNoEnd after a reach)
//   +0x150 / +0x154 the approach track's event pair, +0x158 that track's name (a cRZString)
#include <cstdint>

namespace nTSSG {

// The reach operand block (the game's tree node operands, read unaligned).
struct ReachOperands {
    static constexpr int kTargetScope = 7;     // with kTargetId, resolved through the owner's sim object's slot 6
    static constexpr int kTargetId = 8;        // uint16
    static constexpr int kSlotIndex = 0xa;     // the container slot reached into (unless flag 1)
    static constexpr int kFlags = 0xd;         // bit 0 the slot index from stack word 0, 1 the side from stack word 3,
                                               // 2 the name tables owned by the sim object, 3 the approach entry from
                                               // kApproachEntry, 4 the generic reset pose
    static constexpr int kMode = 0xe;          // 0 take the target from where it lies, 1 put the held object into
                                               // the target container, else put it down on the floor
    static constexpr int kNameIndex = 0xf;     // uint16, the reach animation names (comma-separated pair)
    static constexpr int kResetEntry = 0x11;   // uint16, the reset pose's string table entry (less one)
    static constexpr int kApproachEntry = 0x13; // the approach animation's string table entry (less one)
};

struct AnimatableReachMembers {
    static constexpr int kLastStartTick = 0x144, kLastEventTick = 0x148, kLastEvent = 0x150, kLastEvent2 = 0x154,
                         kLastTrackName = 0x158;
    static constexpr uint32_t kNoEnd = 0x7fffff00;
};

struct cAnimatableReachBodies {
    // 0x27aae0 (ret 8): starts (or waits on) a reach for the sim `sim` described by `operands`. Returns 2 once the
    // reach's track has ended, 1 while it runs (or when the target is already in hand), 0 when there is no target or
    // the kept track failed. Throws (int16) 0x69 / 0x42 / 0x41 for a missing interface (0x41 also for a track that
    // reports -0x95), 0x1b for a slot index past the container's slots, 0x73 for a refused name, 0x71 for a missing
    // approach animation and 0x6e for an approach without an event.
    static __declspec(noinline) uint32_t __fastcall Reach(void *object, void *, void *sim, const uint8_t *operands);
};

} // namespace nTSSG
