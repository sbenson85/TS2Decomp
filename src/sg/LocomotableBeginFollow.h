#pragma once
// nTSSG::cLocomotable's BeginFollow (lane 261127r, cluster AN-LOCO-3): the cILocomotable face's slot 0, which turns a
// route into the live walk's step path. Hooks: src/hook/tables/LocomotableBeginFollow.cpp, tests:
// tests/sg_locomotable_begin_follow.cpp, status: db/status/LocomotableBeginFollow.jsonl. The route points are read
// with sg/LocomotableWalkStyle.h's helpers; the walk record is sg/LocomotableFollow.h's.
#include "sg/LocomotableFollow.h"

#include <cstdint>

namespace nTSSG {

struct cLocomotableBeginFollowBodies {
    static constexpr uint32_t kLocomotableFace = 0x374; // the cILocomotable face (vbptr word 4)

    // Face slot 0 (0x27f720 behind the vtordisp thunk 0x27f711, ret 0x4c; `face` is the cILocomotable face). The live
    // walk set up to follow the route of route A's points (slot 3 count, slot 4 point at; none without route A) then
    // route B's points baseB..lastB (none without route B):
    //   - a walk already running is ended (Advance with command 1); without a person face (cITSPerson) nothing more;
    //   - the choreo queue's loco handler gets its last loco set (the second-to-last for pose 0), whose stride for the
    //     person's gait weights (person data 0x70-0x75 in hundredths) is kept with the 20 weights;
    //   - the walk's values kept from the arguments (kind 1; the speeds only for a delay of 0 or more), its facing and
    //     its heading snapped to 45 degrees;
    //   - a new path (cubic strategy) of the route: one point (the first, or the object's position without a route)
    //     for fewer than two; else a turn into the first leg, each leg cut into steps of at most 0.2 (on the ground),
    //     a turn out at the end. A route within 0.25 of its start on one level is a quick walk (the path cut to its
    //     ends and queued at +0x08); one the walker can take standing whose turns are worth it is queued at +0x14
    //     with a one-point path at +0x18;
    //   - the path prepared, its length to mLeadLength (the legs' distance up to 0.75), and the step events made.
    static void __fastcall BeginFollow(void *face, void *, uint16_t pose, uint16_t halfBA, uint32_t phaseGuid,
                                       float facing, void *routeA, void *routeB, int32_t baseB, int32_t lastB,
                                       float heading, float scale, float delay, uint32_t segmentEndTick, float speed,
                                       float speed4C, float outBlendAC, float endSpeed, float tailB4, uint16_t halfC0,
                                       int16_t leadC2);
};

} // namespace nTSSG
