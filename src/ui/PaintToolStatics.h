#pragma once
// What every terrain paint tool (ts/cTSUserToolTerrainPaint.h) and every water tool (ts/cTSUserToolWater.h)
// shares: a counted object loaded with the first tool of its kind, which is let go with the lot. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cIGZBuffer.h"

TS2_OWNED_STATIC(bool, 10dce78);          // the paint tool's is loaded (cTSUserToolTerrainPaint::LoadStatics)
TS2_OWNED_STATIC(cIGZBuffer *, 10dce84);  // and here: the brush's mask
TS2_OWNED_STATIC(bool, 10dceb0);          // the water tool's is loaded (cTSUserToolWater::LoadStatics)
TS2_OWNED_STATIC(cIGZBuffer *, 10dcebc);  // and here: the brush's mask

bool __cdecl ReleaseTerrainPaintStatics(); // 0x690e7a: always true
bool __cdecl ReleaseWaterStatics();        // 0x691825: always true
