// Differential tests for slot 14 (the snow top faces) of the half gable, half hipped, hipped and mansard square snow
// roofs (lane 261117p, scenegraph row LT3g2; src/sg/SquareSnowTopFaces.cpp): 0x3e2740, 0x3e35a0, 0x3e4490, 0x3e5380,
// each through its class's image vtable. The runner, its inputs, stand-ins, throws and path counters are
// tests/sg_snow_top_faces_fixture.h's (shared with the gable's 0x3e1810 in tests/sg_snow_roof_top_faces.cpp); the half
// gable never asks SnowGridSide nor tests an edge, so its side and edge counters are not required.
#include "sg_gable_roof_common.h"
#include "sg/SquareSnowRoofTypes.h"
#include "sg_snow_top_faces_fixture.h"

#include "sg/SquareSnowRoofTypes.h"

#include <cstdint>

namespace sgroof {
namespace {

constexpr uint32_t kHalfGableVTables[1] = {0xdc0974};  // cHalfGableRoofSnow
constexpr uint32_t kHalfHippedVTables[1] = {0xdc0b08}; // cHalfHippedRoofSnow
constexpr uint32_t kHippedVTables[1] = {0xdc04a8};     // cHippedRoofSnow
constexpr uint32_t kMansardVTables[1] = {0xdc07e0};    // cMansardRoofSnow

template <class Roof> void OurTop(uint8_t *block, Mesh *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    reinterpret_cast<Roof *>(block)->Roof::AddTopFaces(mesh, positionBase, normalIndex);
}

} // namespace
} // namespace sgroof

DIFF_TEST(HalfGableRoofSnow_SnowTopFaces, 0x3e2740)
{
    static const sgroof::snowtop::Body kBody = {"half gable snow top faces", 0x3e2740, sgroof::kHalfGableVTables, 1,
                                                &sgroof::OurTop<nTSSG::cHalfGableRoofSnow>, false};
    sgroof::snowtop::RunTopFaces(ctx, kBody);
}

DIFF_TEST(HalfHippedRoofSnow_SnowTopFaces, 0x3e35a0)
{
    static const sgroof::snowtop::Body kBody = {"half hipped snow top faces", 0x3e35a0, sgroof::kHalfHippedVTables, 1,
                                                &sgroof::OurTop<nTSSG::cHalfHippedRoofSnow>, true};
    sgroof::snowtop::RunTopFaces(ctx, kBody);
}

DIFF_TEST(HippedRoofSnow_SnowTopFaces, 0x3e4490)
{
    static const sgroof::snowtop::Body kBody = {"hipped snow top faces", 0x3e4490, sgroof::kHippedVTables, 1,
                                                &sgroof::OurTop<nTSSG::cHippedRoofSnow>, true};
    sgroof::snowtop::RunTopFaces(ctx, kBody);
}

DIFF_TEST(MansardRoofSnow_SnowTopFaces, 0x3e5380)
{
    static const sgroof::snowtop::Body kBody = {"mansard snow top faces", 0x3e5380, sgroof::kMansardVTables, 1,
                                                &sgroof::OurTop<nTSSG::cMansardRoofSnow>, true};
    sgroof::snowtop::RunTopFaces(ctx, kBody);
}
