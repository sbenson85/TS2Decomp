// Owned statics of the camera and small Build-mode tools (standalone/owned_statics/README.md).
#include "ts/cTSUserToolCamera.h"
#include "ts/cTSUserToolFlattenLot.h"
#include "ts/cTSUserToolFloorLevel.h"
#include "ts/cTSUserToolStairsRailing.h"

#include <windows.h>

// The import slot of SetDIBits, which only the camera's arrow cursor calls (as game/import_slots.h).
TS2_OWNED_STATIC(void *, d9a0a0) = reinterpret_cast<void *>(::SetDIBits);

// ---- sound keys: 0xff000000 | the 24-bit checksum of the name ----
TS2_OWNED_STATIC(uint32_t, 10de620) = 0xff33ce06; // "ui_build_rail_plop"
TS2_OWNED_STATIC(uint32_t, 10de624) = 0xffb186e5; // "ui_build_terrain_level_mdown"
TS2_OWNED_STATIC(uint32_t, 10de628) = 0xffe1b8a0; // "ui_build_terrain_level_mup"
TS2_OWNED_STATIC(uint32_t, 10de650) = 0xffee5d18; // "ui_flatten_lot"
