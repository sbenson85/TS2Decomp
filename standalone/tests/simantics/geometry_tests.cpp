// The geometry the primitives share: facings and notches, tiles and positions, rotations.
#include "areas.h"

#include "simantics/PrimSpatialHelpers.h"
#include "simantics/SimGeometry.h"

#include <cmath>
#include <cstring>

namespace golden {
namespace {

std::string Pair(int32_t x, int32_t y) { return std::to_string(x) + " " + std::to_string(y); }

// Within the error of a few float operations.
bool Near(float actual, float expected) { return std::fabs(actual - expected) < 1e-5f; }

void Steps(Test &t)
{
    constexpr int kSteps[8][2] = {{-1, 0}, {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}};
    for (int direction = -8; direction < 16; ++direction) {
        primspatial::FixedOffset2D step{};
        const auto *const answer = step.FromDirection(direction);
        t.True("answers itself", answer == &step);
        const int *const expected = kSteps[direction & 7];
        t.Equal("the tile in direction " + std::to_string(direction), Pair(step.mX, step.mY),
                Pair(expected[0] * 65536, expected[1] * 65536));
    }
}

void QuarterTurns(Test &t)
{
    const char *const kExpected[8] = {"3 -5", "0 0", "5 3", "0 0", "-3 5", "0 0", "-5 -3", "0 0"};
    for (int octant = 0; octant < 16; ++octant) {
        int32_t first = 3, second = -5;
        primspatial::SpatialChecks::RotateOctantPair(octant, &first, &second);
        t.Equal("(3, -5) turned by " + std::to_string(octant), Pair(first, second), kExpected[octant & 7]);
    }
}

void Tiles(Test &t)
{
    const uint8_t bytes[3] = {12, 200, 3}; // 200 is -56: tiles outside the lot are negative
    int32_t tile[3] = {};
    simgeom::TileFromBytes(tile, bytes);
    t.Equal("the tile's x is the second byte", tile[0], -56);
    t.Equal("the tile's y is the first byte", tile[1], 12);
    t.Equal("levels count from zero", tile[2], 2);

    float centre[3] = {};
    int32_t level = 0;
    simgeom::TileCentre(centre, tile);
    std::memcpy(&level, &centre[2], sizeof level);
    t.Equal("the centre's x", centre[0], -55.5f);
    t.Equal("the centre's y", centre[1], 12.5f);
    t.Equal("the centre's level", level, 2);

    const int32_t fixed[2] = {0x28000, -0x4000};
    float position[3] = {};
    simgeom::PositionToFloats(position, fixed, 5);
    std::memcpy(&level, &position[2], sizeof level);
    t.Equal("2.5 tiles", position[0], 2.5f);
    t.Equal("minus a quarter tile", position[1], -0.25f);
    t.Equal("the level below", level, 4);

    float kept[3] = {1.0f, 2.0f, 3.0f};
    t.True("no slot", simgeom::ReadObjectVector(kept, nullptr) == kept);
    t.True("nothing was read", kept[0] == 1.0f && kept[1] == 2.0f && kept[2] == 3.0f);
}

void Notches(Test &t)
{
    constexpr int kOffsets[] = {2, 1, 0, 7, 6, 5, 4, 3, 2, 1, 0, -1, -2};
    for (int facing = 0; facing < 13; ++facing)
        t.Equal("facing " + std::to_string(facing), simgeom::FacingToNotchOffset(facing), kOffsets[facing]);
    t.Equal("a facing is 16 bits", simgeom::FacingToNotchOffset(0x10003), 7);
    t.Equal("notch 2 is no turn", simgeom::NotchAngle(2), 0.0f);
    t.True("notch 0 is a quarter turn", Near(simgeom::NotchAngle(0), 1.5707964f));
    t.True("notch 6 is half a turn back", Near(simgeom::NotchAngle(6), -3.1415927f));
    t.True("sine", Near(simgeom::SineOfFloat(0.5235988f), 0.5f));
    t.True("cosine", Near(simgeom::CosineOfFloat(1.0471976f), 0.5f));
}

void Rotations(Test &t)
{
    // Where the unit vector along x points after the turn of each notch.
    constexpr float kHalf = 0.70710677f;
    constexpr float kExpected[8][2] = {{0, 1},   {kHalf, kHalf},   {1, 0},  {kHalf, -kHalf},
                                       {0, -1},  {-kHalf, -kHalf}, {-1, 0}, {-kHalf, kHalf}};
    for (int notch = 0; notch < 8; ++notch) {
        const std::string name = "notch " + std::to_string(notch);
        float turn[4] = {};
        simgeom::NotchQuaternion(turn, notch);
        t.True(name + " turns about the vertical", turn[0] == 0.0f && turn[1] == 0.0f);
        t.True(name + " is a pure rotation", Near(turn[2] * turn[2] + turn[3] * turn[3], 1.0f));
        float arrow[3] = {1.0f, 0.0f, 2.0f};
        simgeom::RotateByQuaternion(arrow, turn);
        t.True(name + ": x", Near(arrow[0], kExpected[notch][0]));
        t.True(name + ": y", Near(arrow[1], kExpected[notch][1]));
        t.Equal(name + ": the height stays", arrow[2], 2.0f);
    }
    // A third of a turn about the diagonal carries each axis to the next.
    const float third[4] = {0.5f, 0.5f, 0.5f, 0.5f};
    float point[3] = {1.0f, 2.0f, 3.0f};
    simgeom::RotateByQuaternion(point, third);
    t.True("x takes z", Near(point[0], 3.0f));
    t.True("y takes x", Near(point[1], 1.0f));
    t.True("z takes y", Near(point[2], 2.0f));
}

} // namespace

Area GeometryTests()
{
    return {"Geometry", {
        {"the step in each direction", &Steps},
        {"quarter turns of an offset", &QuarterTurns},
        {"tiles and positions", &Tiles},
        {"facings, notches and angles", &Notches},
        {"rotations by quaternions", &Rotations},
    }};
}

} // namespace golden
