#include "hook/hooks.h"
#include "sg/LocomotableMotion.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cLocomotable_vf65", 0x283830, 32, 0x3d97061f, reinterpret_cast<void *>(&nTSSG::cLocomotableMotionBodies::PointsMeet)},
    {"nTSSG_cLocomotable_vf64", 0x282430, 32, 0x1b14dd1a, reinterpret_cast<void *>(&nTSSG::cLocomotableMotionBodies::DistanceAt)},
    {"nTSSG_cLocomotable_vf62", 0x285740, 32, 0x7b7673cf, reinterpret_cast<void *>(&nTSSG::cLocomotableMotionBodies::PositionAt)},
    {"nTSSG_cLocomotable_vf63", 0x285080, 32, 0xbca56ca1, reinterpret_cast<void *>(&nTSSG::cLocomotableMotionBodies::DirectionAt)},
    {"nTSSG_cLocomotable_vf67", 0x282a30, 32, 0x167e744a, reinterpret_cast<void *>(&nTSSG::cLocomotableMotionBodies::DistanceToObject)},
    {"nTSSG_cLocomotable_vf66", 0x282c20, 32, 0x902d06bf, reinterpret_cast<void *>(&nTSSG::cLocomotableMotionBodies::FirstCollision)},
};
REGISTER_HOOKS(kHooks);

} // namespace
