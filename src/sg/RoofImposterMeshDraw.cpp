// The lot imposter's roof drawing entry (src/sg/RoofImposterMesh.h; lane 261129m, row LT2a2d L6): DrawRoof, which sets
// the mesh builder up for one roof and switches on its kind to the shell writers of RoofImposterMesh*.cpp. Built for
// speed (/O2), as the original.
#include "sg/RoofImposterMeshParts.h"

#include "ifaces/tRoofObject.h"
#include "misc/UtilitiesC.h"
#include "world/WorldHeights.h"

namespace nTSSG {
namespace ImposterRoof {

using namespace detail;

namespace {

// The roof sits this far above the ground under its first corner (0xdc2080, added on the x87 to GroundHeightAt's
// st0 answer before the store to a float).
constexpr float kRoofLift = 0.275f;

} // namespace

void __cdecl DrawRoof(const tRoofObject *roof, cIIndexedMeshBuilder *mesh, const char *groupName)
{
    // The roof's first corner (x0, y0, level: +8) as a world point.
    const float lift = static_cast<float>(
        worldheights::GroundHeightAt(reinterpret_cast<const nTSWorld::WorldPoint *>(&roof->mX0)) + kRoofLift);
    // The leading word is 1 here and 0 in the identity put back at the end (the builder keeps it as it is).
    const AffineTransform3 lifted = {1, {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, lift}};
    mesh->Reset(true);
    mesh->SetTransform(&lifted);
    mesh->SetGroupName(groupName);
    switch (roof->mType) {
    case 1: DrawHalfGable(roof, mesh); break;
    case 2: DrawHalfHipped(roof, mesh); break;
    case 3:
    case 4: DrawGable(roof, mesh); break;
    case 5: DrawHipped(roof, mesh); break;
    case 6: DrawMansard(roof, mesh); break;
    case 7: DrawConical(roof, mesh); break;
    case 8: DrawDome(roof, mesh); break;
    case 9:
    case 0x16: DrawOctogonal(roof, mesh); break;
    case 0xa:
    case 0xb: DrawDiagonalGable(roof, mesh); break;
    case 0xc: DrawDiagonalHipped(roof, mesh); break;
    case 0xd: DrawDiagonalHalfGable(roof, mesh); break;
    case 0xe: DrawDiagonalHalfHipped(roof, mesh); break;
    case 0xf: DrawFlat(roof, mesh); break;
    case 0x10: DrawPagodaHipped(roof, mesh); break;
    case 0x11: DrawPagodaGable(roof, mesh); break;
    case 0x12: DrawPagodaHalfGable(roof, mesh); break;
    case 0x13: DrawDiagPagodaHipped(roof, mesh); break;
    case 0x14: DrawDiagPagodaGable(roof, mesh); break;
    case 0x15: DrawDiagPagodaHalfGable(roof, mesh); break;
    default: break; // any other kind (0 included): an empty group
    }
    const AffineTransform3 identity = {0, {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}};
    mesh->SetTransform(&identity);
    mesh->Finish();
}

} // namespace ImposterRoof
} // namespace nTSSG
