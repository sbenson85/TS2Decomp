// Owned statics of cTSUserToolRoof and RoofGeometryHelpers (standalone/owned_statics/README.md).
#include "game/owned.h"
#include "rz/cRZRandom.h"

#include <cstdint>

// ---- RVA-sorted owned statics (tools/py -I tools/ownedcheck.py --add; keep sorted by RVA) ----
TS2_OWNED_STATIC(int32_t, 10dd12c) = 0; // the tooltip style of the auto roof tool's refusals
TS2_OWNED_STATIC(uint32_t, 10de610) = 0xff00ee0b; // "ui_build_roof_mdown" sound key
TS2_OWNED_STATIC(uint32_t, 10de614) = 0xff94132a; // "ui_build_roof_mup" sound key
TS2_OWNED_STATIC(cRZRandom, 10deeb0){}; // RoofGeometryHelpers::RandomBit generator
