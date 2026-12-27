#pragma once
// nTSSG::cAnimatable's animation playback slots (lane 261126ac; RVAs 1.18.0.187): starting an animation track (primary
// slot 30, the SimAntics "play animation" primitive), stopping a model's animation tracks (slot 32, "stop animations")
// and fading one track out (slot 36). The class itself is
// not written yet (the scenegraph and animation campaign folds these bodies into it later); until then the bodies are
// hook-shaped statics on the game's vtables (0xdb0da4, 0xdb183c, 0xdb2408 all hold them: one class family).
//
// What the bodies touch of a cAnimatable (`object`):
//   +0x0  the primary vtable: slots 23 (a track name was chosen: text, cRZString), 36 (this file's StopTrack),
//         40 (a track name for a sim object), 41 (a track name from the sim's string list) and 42 (look the name up)
//   +0x4  the virtual-base table pointer: word 2 the owner side (its slot 120 the owner's sim object; slot 34 its lot,
//         127 "logs to the state service"), word 3 the track list (0 start, 2 add, 12 / 13 the next event, 15 find
//         by id, 29 the track for a key)
//   +0x144..+0x15c  PlayAnimation's members (AnimatablePlaybackMembers below)
// Nothing else of the object is read or written.
//
// The objects the bodies meet (slot numbers as called; the names are tentative where marked):
//   a track (an animation instance of the target's model): 28 its group bits (the low 29 compared), 29 its name,
//     31 its kind (7 and 9 are never stopped), 32 its sub-kind, 33 its controller; counted through its virtual base
//     (word 1: slots 1 / 2)
//   a controller: 7 stop (tick, 3, 1), 31 "may be removed" (al; tentative), 43 its channel (even = channel*2-2),
//     46 the track's side (al: compared with the owner's choice), 60 "already stopping" (al; tentative)
//   the model (the target's interface 0xfa1c39f7 through slot 9 with 0x5d4f2bc3): 3 remove a track, 14 track i,
//     23 the track count; word 2 of its virtual base answers the animated face (slot 24, interface 0x1aff3bd4)
//   the animated face: 1 report (tick, 0, stopped now, 0, 2), 13 flush, 54 the clock's owner (.14 clock, .11 tick)
#include <cstdint>

namespace nTSSG {

// The stop primitive's operand (8 words; byte offsets).
struct StopAnimationsOperands {
    static constexpr int kNameIndex = 4;    // u16: the string-list entry (or the sim's list index with flag 4)
    static constexpr int kFlags = 6;        // bit 0 the side wanted, 1 a short fade, 2 index through the sim's list,
                                            // 3 the side from the owner's stack (word 3), 4 a second sim object from the
                                            // owner's stack (word 5), 5 a long fade, 6 both sides
    static constexpr int kTargetScope = 7;  // with kTargetId: the target object, resolved by the owner's stack
    static constexpr int kTargetId = 8;     // u16
    static constexpr int kTrackKind = 0xa;  // the name's table kind (0x80: the sim's list, 0x86: the sim object's)
    static constexpr int kStopKind = 0xb;   // 0 stop the named tracks; 1..11 a kind of track (below)
    static constexpr int kChannel = 0xc;    // signed: > 0 only that channel's tracks
};

// The play primitive's operand (byte offsets).
struct PlayAnimationOperands {
    static constexpr int kNameIndex = 4;    // u16: the name's entry (or the sim's list index with flag 4)
    static constexpr int kFlags = 6;        // bit 0 the side wanted, 1 the speed from the owner's stack (word 2), 2 index
                                            // through the sim's list, 3 passed on (track slot 12), 4 the priority from
                                            // the owner's stack (word 0), 6 no speed match, 7 cleared: passed on (slot 16)
    static constexpr int kSpeed = 7;        // signed: the speed in 32nds (without flag 1 of kFlags)
    static constexpr int kTag = 8;          // u16: passed on (the list's start, track slot 10)
    static constexpr int kTrackKind = 0xa;  // the name's table kind (0x80: the sim's list)
    static constexpr int kFlags2 = 0xc;     // bit 0 the side from the owner's stack (word 3), 1 / 3 start offset from the
                                            // last start / last event, 2 the facing from the owner's stack (word 4), 4
                                            // the table from the sim object's slot 142, 5 cleared: passed on (slot 13)
    static constexpr int kTargetScope = 0xd;  // with kTargetId: an object the owner's stack resolves (else none)
    static constexpr int kTargetId = 0xe;     // u16
    static constexpr int kChannel = 0x10;     // signed, clamped to 0..3
    static constexpr int kWeight = 0x11;      // signed percent; outside (0, 100] it is 100
};

// The object's members the play primitive uses (byte offsets; names tentative).
struct AnimatablePlaybackMembers {
    static constexpr int kLastStartTick = 0x144;  // a tick, kNoTick when unset; reset by every start
    static constexpr int kLastEventTick = 0x148;  // likewise
    static constexpr int kLastEvent = 0x150;      // two words the track list hands out (slots 12 / 13)
    static constexpr int kLastEvent2 = 0x154;
    static constexpr int kLastTrackName = 0x158;  // cRZString: the started track's name (its slot 29)
    static constexpr uint32_t kNoTick = 0x7fffff00;
};

struct cAnimatablePlaybackBodies {
    // Slot 30 (0x277cf0, thiscall ret 8): the "play animation" primitive. With a track id kept in the sim (its slot
    // 18; the track list's slot 15 finds the track): when the sim object asks (slot 139) and the track answers slot 41,
    // the track is faded out through slot 36 (unless its controller is done or stopping) and 0 returned; otherwise its
    // object (slot 48) must still exist and 2 is returned once it has ended (slot 47 kNoTick), else 1. An id without a
    // track returns 0. Without an id, it picks the name (as StopAnimations does, slot 43 the last resort), keeps a new
    // id in the sim, has the track list start the track with the operand's settings and returns 2 or 1 the same way
    // (1 when the list starts none). Throws a short (0x41 no animated face, 0x42 no sim object, 8 a list index past the sim's list, 0x73 the
    // name refused, 0x43 an empty name, 0x17 the track's object gone, or the state service's code).
    static __declspec(noinline) uint32_t __fastcall PlayAnimation(void *object, void *, void *sim,
                                                                  const uint8_t *operands);
    // Slot 36 (0x26be70, thiscall ret 0xc): fades `track` out over `blend` ticks (through StartControllerBlend), or
    // stops it at `tick` when blend is not above 0, unless its controller is already stopping or its kind is 7 or 9.
    // Does not read the object.
    static __declspec(noinline) void __fastcall StopTrack(void *object, void *, void *track, uint32_t tick, float blend);
    // Slot 32 (0x278b30, thiscall ret 8): the "stop animations" primitive: the target object's model tracks chosen by
    // the operand (by kind, or by the name the operand picks) are stopped through this object's slot 36. Returns 1;
    // throws a short (0x17 no target, 0x41 no model / animated face, 0x1c no second sim object, 8 a list index past
    // the sim's list, 0x4a a list name without a sim object).
    static __declspec(noinline) uint32_t __fastcall StopAnimations(void *object, void *, void *sim,
                                                                   const uint8_t *operands);
};

} // namespace nTSSG
