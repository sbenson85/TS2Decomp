// Owned statics of the object tool's helpers (standalone/owned_statics/README.md).
#include "ts/ObjectToolQueries.h"
#include "ts/cTSUserToolObject.h"

// The image's cells are empty until their static initialisers copy the pointers at 0x1011cdc and 0x1011ce0 into them.
TS2_OWNED_STATIC(const char *, 10dc94c){"CT - Get Link Data"};
TS2_OWNED_STATIC(const char *, 10dc950){"Slot Redirection"};
TS2_OWNED_STATIC(const char *, 1023ba0) = "objectPlacementIconGood";
TS2_OWNED_STATIC(const char *, 1023ba4) = "objectPlacementIconBad";

// Sound keys: the image's cells are zero until their static initialisers hash the names.
TS2_OWNED_STATIC(uint32_t, 10de5dc) = 0xff600621; // "ui_object_plop"
TS2_OWNED_STATIC(uint32_t, 10de5e0) = 0xffc6c0ba; // "ui_object_rotate"
TS2_OWNED_STATIC(uint32_t, 10de5e4) = 0xffa66a5a; // "ui_object_pickup"
TS2_OWNED_STATIC(uint32_t, 10de5f8) = 0xff3f944b; // "ui_build_door_green"
TS2_OWNED_STATIC(uint32_t, 10de5fc) = 0xffa0efde; // "ui_build_door_plop"
