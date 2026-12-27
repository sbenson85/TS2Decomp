// nTSSG::cTerrain's cliff tunables and the pair that loads both tunable sets (lane 261112o, scenegraph row LT1d). See
// sg/cTerrainCliff.h.
//
// The ini framework is sg/TerrainIniFiles.h. The cosine is the toolchain's CRT cos: the original calls the CRT's SSE2 entry _libm_sse2_cos_precise 0x8309c0 (a library
// match of our libucrt's object) on the float widened to double, and narrows the result; ours compiles to the same entry.
#include "sg/cTerrainCliff.h"

#include "game/original.h"
#include "rz/RZTextParse.h" // rztext::ParseDouble
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/TerrainIniFiles.h"
#include "sg/cTerrainWater.h"

#include <cmath>

namespace nTSSG {
namespace {

constexpr const char *kSection = "CliffTunables";

// One angle's cosine: the key's value in degrees (or the default when the section lacks the key), turned into radians
// in single precision with the original's 3.14 (0xdbe4e4) and 180 (0xdbe4ec), the cosine taken in double and narrowed.
float AngleCosine(cRZIniFile *ini, const char *key, float fallback, cRZString &value)
{
    const float degrees = terrainini::ReadText(ini, kSection, key, value)
                              ? static_cast<float>(rztext::ParseDouble(value.ToChar()))
                              : fallback;
    const float radians = degrees * 3.14f / 180.0f;
    return static_cast<float>(std::cos(static_cast<double>(radians)));
}

void ReadFile(cRZIniFile *ini, cRZString &value)
{
    ts2_rva_10da178 = AngleCosine(ini, "CliffAngleMin", 35.0f, value);
    const float maxCosine = AngleCosine(ini, "CliffAngleMax", 55.0f, value);
    ts2_rva_10da174 = maxCosine;
    // comiss / jbe: an unordered pair (a NaN cosine) takes the zero.
    const float minCosine = ts2_rva_10da178;
    ts2_rva_10da17c = minCosine > maxCosine ? 255.0f / (minCosine - maxCosine) : 0.0f;
}

} // namespace

__declspec(noinline) void cTerrain::ReadCliffTunables() // Load calls it: kept a call
{
    terrainini::ForEachIniFile(ReadFile);
}

__declspec(noinline) bool cTerrain::LoadCliffTunables() // LoadTunables calls it: kept a call
{
    if (!ts2_rva_10da170) {
        ReadCliffTunables();
        ts2_rva_10da170 = 1;
    }
    return true;
}

__declspec(noinline) bool cTerrain::UnloadCliffTunables() // UnloadTunables calls it: kept a call
{
    if (ts2_rva_10da170) ts2_rva_10da170 = 0;
    return true;
}

__declspec(noinline) bool cTerrain::LoadTunables() // cTerrain vf3 0x295b30 calls it
{
    if (!ts2_rva_10d8dcc) {
        LoadCliffTunables();
        LoadWaterRenderParameters();
        ts2_rva_10d8dcc = 1;
    }
    return true;
}

__declspec(noinline) bool cTerrain::UnloadTunables() // ReleaseManagers calls it; stood in there
{
    if (ts2_rva_10d8dcc) {
        UnloadWaterRenderParameters();
        UnloadCliffTunables();
        ts2_rva_10d8dcc = 0;
    }
    return true;
}

} // namespace nTSSG
