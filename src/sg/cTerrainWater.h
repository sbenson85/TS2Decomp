#pragma once
// nTSSG::cTerrain's water render parameters (lane 261112n, scenegraph row LT1c): the reader that fills the water geometry
// builder's paint thresholds and depth-to-alpha curve from the [WaterRenderParameters] section of the app's terrain
// ini files (the option 0x0c4f28ba's directory list, "Terrain.ini"), and the Load / Unload pair that runs it once.
//
// The statics it writes are the builder's (src/sg/cWaterGeometryBuilder.h declares them; Update reads them): the
// shallow and deep seabed depth bounds and their 254 / range scales, the beach's bounds and 255 / range scales, the
// beach width, its reciprocal and the whole tiles it covers, the beach intensity, and the curve 0x10da238.
//
// The class is declared in sg/cTerrain.h (with the cliff tunables and the pair that loads both).
#include "game/owned.h"
#include "sg/cTerrain.h"

#include <cstdint>

TS2_OWNED_STATIC(uint8_t, 10da1b4); // the parameters have been read (Load sets it, Unload clears it)
