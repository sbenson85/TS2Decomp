#pragma once
// nTSSG::cTerrain's cliff tunables (lane 261112o, scenegraph row LT1d): the reader of the [CliffTunables] section of the
// app's terrain ini files (CliffAngleMin, default 35; CliffAngleMax, default 55; degrees), its Load / Unload, and the
// pair that loads and unloads both tunable sets (cliff, then water; unloading in reverse). The class is declared in
// sg/cTerrain.h.
//
// The statics: each angle's cosine (the angle times 3.14f over 180, in single precision, through the CRT's double cos,
// narrowed), and the scale 255 / (cos min - cos max) that maps a slope's cosine between the two to 0..255 (0 when the
// minimum's cosine is not above the maximum's, NaN included).
#include "game/owned.h"
#include "sg/cTerrain.h"

#include <cstdint>

TS2_OWNED_STATIC(uint8_t, 10da170); // the cliff tunables have been read (LoadCliffTunables sets it)
TS2_OWNED_STATIC(float, 10da174);   // cos(CliffAngleMax)
TS2_OWNED_STATIC(float, 10da178);   // cos(CliffAngleMin)
TS2_OWNED_STATIC(float, 10da17c);   // 255 / (cos min - cos max), or 0
TS2_OWNED_STATIC(uint8_t, 10d8dcc); // both tunable sets are loaded (LoadTunables sets it)

namespace nTSSG {
inline float CliffCosineMin() { return ts2_rva_10da178; }
inline float CliffCosineMax() { return ts2_rva_10da174; }
inline float CliffAlphaScale() { return ts2_rva_10da17c; }
} // namespace nTSSG
