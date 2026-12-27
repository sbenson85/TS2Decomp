#include "hook/hooks.h"
#include "world/RoofGeometryHelpers.h"

namespace {

const HookSpec kHooks[] = {
    {"roofgeometry_AddDiagonalVertices", 0x7a2d6a, 32, 0xa60295de, reinterpret_cast<void *>(&roofgeometry::AddDiagonalVertices)},
    {"roofgeometry_AddStraightVertices", 0x7a2ee1, 32, 0x02265f1d, reinterpret_cast<void *>(&roofgeometry::AddStraightVertices)},
    {"roofgeometry_BuildCone", 0x7a3e9a, 32, 0xdc43f9c4, reinterpret_cast<void *>(&roofgeometry::BuildCone)},
    {"roofgeometry_BuildDome", 0x7a445f, 32, 0x6ded1554, reinterpret_cast<void *>(&roofgeometry::BuildDome)},
    {"roofgeometry_BuildOctagon", 0x7a4a70, 32, 0x21a8cc59, reinterpret_cast<void *>(&roofgeometry::BuildOctagon)},
    {"roofgeometry_BuildMansardHeights", 0x7a54cf, 32, 0x3e9bd6da, reinterpret_cast<void *>(&roofgeometry::BuildMansardHeights)},
    {"roofgeometry_AddGableFaces", 0x7a5968, 32, 0x136323bc, reinterpret_cast<void *>(&roofgeometry::AddGableFaces)},
    {"roofgeometry_AddHalfGableFaces", 0x7a5d29, 32, 0x4b4f5fde, reinterpret_cast<void *>(&roofgeometry::AddHalfGableFaces)},
    {"roofgeometry_AddHalfHippedFaces", 0x7a60d7, 32, 0x497a9a3c, reinterpret_cast<void *>(&roofgeometry::AddHalfHippedFaces)},
    {"roofgeometry_AddHippedFaces", 0x7a6422, 32, 0xd4c4815e, reinterpret_cast<void *>(&roofgeometry::AddHippedFaces)},
    {"roofgeometry_AddMansardFaces", 0x7a6934, 32, 0xe4e29feb, reinterpret_cast<void *>(&roofgeometry::AddMansardFaces)},
    {"roofgeometry_PlaceAutoRoof", 0x7a6c69, 32, 0xadd9557a, reinterpret_cast<void *>(&roofgeometry::PlaceAutoRoof)},
    {"roofgeometry_IsWithinSizeLimit", 0x7a7e09, 32, 0x53ad8f7b, reinterpret_cast<void *>(&roofgeometry::IsWithinSizeLimit)},
    {"roofgeometry_IsDiamond", 0x7e20a0, 32, 0x29e9704d, reinterpret_cast<void *>(&roofgeometry::IsDiamond)},
    {"roofgeometry_RoofOutline", 0x7ffe30, 32, 0xa1b0ab18, reinterpret_cast<void *>(&roofgeometry::RoofOutline)},
};
REGISTER_HOOKS(kHooks);

} // namespace
