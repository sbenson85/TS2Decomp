// nTSSG::cTerrain's water render parameters (lane 261112n, scenegraph row LT1c). See sg/cTerrainWater.h.
//
// The ini framework shared with the cliff tunables is sg/TerrainIniFiles.h.
#include "sg/cTerrainWater.h"

#include "game/game.h"
#include "rz/RZTextParse.h" // rztext::ParseDouble
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/TerrainIniFiles.h"
#include "sg/cWaterGeometryBuilder.h" // the paint thresholds this fills

#include <cstdint>
#include <cstring>
#include <vector>

namespace nTSSG {

// The parameter tables, outside the anonymous namespace so that they are inline variables: the compiler emits those as
// COMDATs, which the linker drops with the code that reads them (the image-free programs link this object but not that
// code, and a plain table's addresses of the game's statics would stay linked).
namespace terrainwater {

// One parameter: its key, the static it lands in and the value when the file lacks the key.
struct Parameter {
    const char *key;
    float *destination;
    float fallback;
};

// The seabed bounds, read before their scales are derived.
inline constexpr Parameter kSeabed[] = {
    {"ShallowPaintDepthMin", &ts2_rva_10da1b8, -0.1f},
    {"ShallowPaintDepthMax", &ts2_rva_100d138, 0.6f},
    {"DeepPaintDepthMin", &ts2_rva_100d13c, 0.4f},
    {"DeepPaintDepthMax", &ts2_rva_100d140, 1.2f},
};
// The beach's, read before theirs. The end depth's default is the start depth's -0.2 (0x3b87ad and 0x3b8597 load the
// same constant 0xdbe754), below the peak, so the ramp-down scale comes out negative.
inline constexpr Parameter kBeach[] = {
    {"BeachPaintStartDepth", &ts2_rva_10da1c8, -0.2f},
    {"BeachPaintPeakDepth", &ts2_rva_10da1cc, -0.02f},
    {"BeachPaintEndDepth", &ts2_rva_10da1d0, -0.2f},
    {"MaxBeachWidth", &ts2_rva_10da1dc, 0.8f},
    {"BeachIntensityFactor", &ts2_rva_10da1e8, 1.0f},
};

} // namespace terrainwater

namespace {

using terrainwater::Parameter;
using terrainwater::kSeabed;
using terrainwater::kBeach;

constexpr const char *kSection = "WaterRenderParameters";
constexpr const char *kCurveKey = "AlphaVsDepthCurve";

uint32_t BitsOf(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

bool ReadText(cRZIniFile *ini, const char *key, cRZString &value)
{
    return terrainini::ReadText(ini, kSection, key, value);
}

void ReadParameters(cRZIniFile *ini, const Parameter *parameters, size_t count, cRZString &value)
{
    for (size_t i = 0; i < count; ++i) {
        const Parameter &parameter = parameters[i];
        *parameter.destination = ReadText(ini, parameter.key, value)
                                     ? static_cast<float>(rztext::ParseDouble(value.ToChar()))
                                     : parameter.fallback;
    }
}

void ReadFile(cRZIniFile *ini, cRZString &value)
{
    ReadParameters(ini, kSeabed, std::size(kSeabed), value);
    // The ramps' scales, in single precision (SSE): 254 over each depth range.
    ts2_rva_10da1bc = 254.0f / (ts2_rva_100d13c - ts2_rva_10da1b8);
    ts2_rva_10da1c0 = 254.0f / (ts2_rva_100d138 - ts2_rva_100d13c);
    ts2_rva_10da1c4 = 254.0f / (ts2_rva_100d140 - ts2_rva_100d13c);

    ReadParameters(ini, kBeach, std::size(kBeach), value);
    ts2_rva_10da1d4 = 255.0f / (ts2_rva_10da1cc - ts2_rva_10da1c8);
    ts2_rva_10da1d8 = 255.0f / (ts2_rva_10da1d0 - ts2_rva_10da1cc);
    float width = ts2_rva_10da1dc;
    if (width <= 0.0f) { // a NaN width stays
        width = 0.8f;
        ts2_rva_10da1dc = width;
    }
    ts2_rva_10da1e0 = 1.0f / width;
    // The whole tiles the width covers: (width + 0.5) rounded to an integer through the float's bits (1.5 * 2^23 added,
    // then the mantissa read), one less when that integer less one is the width itself.
    const float biased = (width + 0.5f) + 12582912.0f;
    const int32_t rounded = static_cast<int32_t>(BitsOf(biased) + 0xb4c00000u);
    const int32_t below = rounded - 1;
    ts2_rva_10da1e4 = static_cast<float>(below) == width ? below : rounded;

    // The depth-to-alpha curve: the file's text, else the line from (0, 0) to (4, 255).
    auto &curve = DepthCurve();
    if (!ReadText(ini, kCurveKey, value) || !curve.ParseFromString(value)) {
        std::vector<startupobj::CurvePoint> points;
        points.push_back({0.0f, 0.0f});
        points.push_back({4.0f, 255.0f});
        curve.SetPoints(points);
    }
}

} // namespace

__declspec(noinline) void cTerrain::ReadWaterRenderParameters() // Load calls it: kept a call
{
    // From the last path to the first: every existing file sets every parameter, so the first path's wins.
    terrainini::ForEachIniFile(ReadFile);
}

bool cTerrain::LoadWaterRenderParameters()
{
    if (!ts2_rva_10da1b4) {
        ReadWaterRenderParameters();
        ts2_rva_10da1b4 = 1;
    }
    return true;
}

bool cTerrain::UnloadWaterRenderParameters()
{
    if (ts2_rva_10da1b4) ts2_rva_10da1b4 = 0;
    return true;
}

} // namespace nTSSG
