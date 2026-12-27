#include "hook/hooks.h"
#include "simantics/PrimSpatialHelpers.h"

namespace {

const HookSpec kHooks[] = {
    {"CanSnapIntoSlot", 0x7e8aa0, 32, 0x0cd02b0c, reinterpret_cast<void *>(&primspatial::SpatialChecks::CanSnapIntoSlot)},
    {"CheckSlotAttachment", 0x7ebb10, 32, 0x5d01643f, reinterpret_cast<void *>(&primspatial::SpatialChecks::CheckSlotAttachment)},
    {"GetTileWallMask", 0x546af0, 32, 0xe97a677c, reinterpret_cast<void *>(&primspatial::SpatialChecks::GetTileWallMask)},
    {"RotateOctantPair", 0x5795f0, 32, 0xe77bd07b, reinterpret_cast<void *>(&primspatial::SpatialChecks::RotateOctantPair)},
    {"FixedOffset2D_FromDirection", 0x45c160, 32, 0xd3932d1b, MemberAddress(&primspatial::FixedOffset2D::FromDirection)},
    {"MatchesMessageFilter", 0x57ea20, 32, 0xb7d81a37, reinterpret_cast<void *>(&primspatial::SpatialChecks::MatchesMessageFilter)},
};
REGISTER_HOOKS(kHooks);

} // namespace
