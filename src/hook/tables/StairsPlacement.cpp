#include "hook/hooks.h"
#include "world/StairsPlacement.h"

namespace {

const HookSpec kHooks[] = {
    {"stairsplacement_PlaceFlight", 0x795875, 32, 0x5d72f8e6, reinterpret_cast<void *>(&stairsplacement::PlaceFlight)},
    {"stairsplacement_LevelTile", 0x795539, 32, 0xf8d94f21, reinterpret_cast<void *>(&stairsplacement::LevelTile)},
    {"stairsplacement_IsWallInTheWay", 0x79765f, 32, 0x806bf683, reinterpret_cast<void *>(&stairsplacement::IsWallInTheWay)},
    {"stairsplacement_IsFrontQuadrant", 0x7950e6, 32, 0xa2619452, reinterpret_cast<void *>(&stairsplacement::IsFrontQuadrant)},
    {"stairsplacement_CornersFromFront", 0x79511f, 32, 0x09e5c33c, reinterpret_cast<void *>(&stairsplacement::CornersFromFront)},
    {"stairsplacement_StepEnds", 0x795239, 32, 0xe9f09e9e, reinterpret_cast<void *>(&stairsplacement::StepEnds)},
};
REGISTER_HOOKS(kHooks);

} // namespace
