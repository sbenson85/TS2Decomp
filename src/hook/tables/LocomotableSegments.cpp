#include "hook/hooks.h"
#include "sg/LocomotableSegments.h"

namespace {

using nTSSG::cLocomotableSegmentsBodies;
template <typename F> void *Fn(F f) { return reinterpret_cast<void *>(f); }

const HookSpec kHooks[] = {
    // cILocomotable (the face bodies behind the vtordisp thunks)
    {"nTSSG_cLocomotable_FaceFollowOneStep", 0x284550, 32, 0x6af6e45f, Fn(&cLocomotableSegmentsBodies::FaceFollowOneStep)},
    {"nTSSG_cLocomotable_FaceAdvance", 0x2829f0, 32, 0xb85a7770, Fn(&cLocomotableSegmentsBodies::FaceAdvance)},
    {"nTSSG_cLocomotable_CheckCollisions", 0x280db0, 32, 0x870faced, Fn(&cLocomotableSegmentsBodies::CheckCollisions)},
    {"nTSSG_cLocomotable_FaceIsWalking", 0x285c30, 30, 0xd5a74836, Fn(&cLocomotableSegmentsBodies::FaceIsWalking)},
    {"nTSSG_cLocomotable_FaceIsFollowing", 0x285ce0, 30, 0x51ed46cc, Fn(&cLocomotableSegmentsBodies::FaceIsFollowing)},
    {"nTSSG_cLocomotable_FacePositionAt", 0x285430, 32, 0xa33f4817, Fn(&cLocomotableSegmentsBodies::FacePositionAt)},
    {"nTSSG_cLocomotable_FaceSavedPositionAt", 0x2855c0, 32, 0xb76544b6, Fn(&cLocomotableSegmentsBodies::FaceSavedPositionAt)},
    {"nTSSG_cLocomotable_FaceDirectionAt", 0x2853b0, 32, 0xe40d3f9b, Fn(&cLocomotableSegmentsBodies::FaceDirectionAt)},
    {"nTSSG_cLocomotable_FaceSavedDirectionAt", 0x2853f0, 32, 0xd7f1c986, Fn(&cLocomotableSegmentsBodies::FaceSavedDirectionAt)},
    {"nTSSG_cLocomotable_PathPointAt", 0x284f80, 32, 0x43e82f2b, Fn(&cLocomotableSegmentsBodies::PathPointAt)},
    {"nTSSG_cLocomotable_WalkPhase", 0x284ef0, 30, 0xf7fb2279, Fn(&cLocomotableSegmentsBodies::WalkPhase)},
    // primary
    {"nTSSG_cLocomotable_vf48", 0x2869a0, 32, 0xe5d311d6, Fn(&cLocomotableSegmentsBodies::CanPlace)},
    {"nTSSG_cLocomotable_vf55", 0x286e10, 32, 0x83cbddb7, Fn(&cLocomotableSegmentsBodies::FinishWalk)},
    {"nTSSG_cLocomotable_vf58", 0x280c30, 32, 0x8ea7e404, Fn(&cLocomotableSegmentsBodies::TakeSegmentFrom08)},
    {"nTSSG_cLocomotable_vf59", 0x27f600, 32, 0x36fc8d09, Fn(&cLocomotableSegmentsBodies::TakeSegmentFrom14)},
    {"nTSSG_cLocomotable_vf60", 0x27f4d0, 32, 0x08713ca1, Fn(&cLocomotableSegmentsBodies::TakeSegmentFrom18)},
    // cIObject 77, and the blocker helper
    {"nTSSG_cLocomotable_ResetOptions", 0x285940, 32, 0x04cd08e2, Fn(&cLocomotableSegmentsBodies::ResetOptions)},
    {"nTSSG_cLocomotable_TellBlocker", 0x287b10, 32, 0xe73d68e3, Fn(&cLocomotableSegmentsBodies::TellBlocker)},
};
REGISTER_HOOKS(kHooks);

} // namespace
