#include "hook/hooks.h"
#include "world/RoofHelpers.h"
#include "world/RoofPreview.h"

namespace {

const HookSpec kHooks[] = {
    {"roofpreview_AddTextureCorners", 0x7a30aa, 32, 0xb1d24c81,
     reinterpret_cast<void *>(&roofpreview::AddTextureCorners)},
    {"roofpreview_BuildHalfHipHeights", 0x7a52fe, 32, 0x2065c8bb,
     reinterpret_cast<void *>(&roofpreview::BuildHalfHipHeights)},
    {"roofpreview_BuildHipHeights", 0x7a5415, 32, 0xe6c666b4, reinterpret_cast<void *>(&roofpreview::BuildHipHeights)},
    {"roofpreview_BuildHippedPagodaHeights", 0x7a5612, 32, 0x0f51a805,
     reinterpret_cast<void *>(&roofpreview::BuildHippedPagodaHeights)},
    {"roofplacement_PlaceStraightWalls", 0x7a6f55, 32, 0x840e872a,
     reinterpret_cast<void *>(&roofplacement::PlaceStraightWalls)},
    {"roofplacement_AngleOf", 0x7a7b19, 32, 0x1b6e1c6f, reinterpret_cast<void *>(&roofplacement::AngleOf)},
    {"roofplacement_OffsetAcross", 0x7a7b4c, 32, 0xe4039201, reinterpret_cast<void *>(&roofplacement::OffsetAcross)},
    {"roofplacement_AreTilesAroundFree", 0x7a7d60, 32, 0x50fe9b29,
     reinterpret_cast<void *>(&roofplacement::AreTilesAroundFree)},
    {"roofplacement_IsDormer", 0x7a7e44, 32, 0x88bfcbe2, reinterpret_cast<void *>(&roofplacement::IsDormer)},
    {"roofplacement_PlaceDiagonalGableWalls", 0x7a7e6c, 32, 0x46c72967,
     reinterpret_cast<void *>(&roofplacement::PlaceDiagonalGableWalls)},
    {"roofplacement_PlaceDiagonalHalfRoofWalls", 0x7a8067, 32, 0x623055d8,
     reinterpret_cast<void *>(&roofplacement::PlaceDiagonalHalfRoofWalls)},
    {"roofplacement_PlaceGableWalls", 0x7a844e, 32, 0xa9492a28,
     reinterpret_cast<void *>(&roofplacement::PlaceGableWalls)},
    {"roofplacement_RemoveRoofs", 0x7a8958, 32, 0x29aaab63, reinterpret_cast<void *>(&roofplacement::RemoveRoofs)},
    {"roofplacement_AddRoof", 0x7a9c73, 32, 0x1aba16d7, reinterpret_cast<void *>(&roofplacement::AddRoof)},
    {"roofplacement_RoofFootprint", 0x8000b0, 32, 0xc8779bf4, reinterpret_cast<void *>(&roofplacement::RoofFootprint)},
};
REGISTER_HOOKS(kHooks);

} // namespace
