// Owned statics of EffectCommands (standalone/owned_statics/README.md).
#include "game/owned.h"
#include "gz/CommandParser.h"

// ---- RVA-sorted owned statics (tools/py -I tools/ownedcheck.py --add; keep sorted by RVA) ----
// The names in a table's order: by length, then by the bytes from the last one backwards (gz/CommandParser.h).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fd1e8){{{"decal", 0}, {"modulate", 2}, {"additive", 1}, {"decalNoOverlap", 4}, {"decalInvertDepth", 3}}}; // decal's `texture -draw`
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fd268){{{"sineY", 1}, {"random", 0}}}; // shake's `table`
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fd284){{{"pool", 1}, {"user2", 5}, {"user3", 6}, {"user4", 7}, {"hottub", 4}, {"normal", 2}}}; // water's `surface -style`
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fd2a0){{{"tint", 2}, {"blend", 1}, {"skybox", 5}, {"additive", 0}, {"brighten", 3}, {"cameraView", 4}}}; // screen's `mode`
