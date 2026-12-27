// Owned statics of ParticleCommands (standalone/owned_statics/README.md).
#include "game/owned.h"
#include "gz/CommandParser.h"

// ---- RVA-sorted owned statics (tools/py -I tools/ownedcheck.py --add; keep sorted by RVA) ----
// The names in a table's order: by length, then by the bytes from the last one backwards (gz/CommandParser.h).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fd180){{{"decal", 0}, {"modulate", 7}, {"additive", 4}, {"depthDecal", 3}, {"depthDecalMasked", 3}, {"decalIgnoreDepth", 2}, {"decalInvertDepth", 1}, {"additiveIgnoreDepth", 6}, {"additiveInvertDepth", 5}}}; // particles' `texture -draw`
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fd18c){{{"dirX", 2}, {"dirY", 3}, {"dirZ", 4}, {"zPole", 6}, {"camera", 0}, {"ground", 1}, {"source", 5}, {"horDirX", 7}, {"horDirY", 8}, {"horDirZ", 9}}}; // particles' `align`
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fd198){{{"absolute", 0}, {"proportional", 1}, {"invProportional", 2}}}; // particles' `-screwRadiusToSpeed` and `-screwAngleToSpeed`
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fd204){{{"dirX", 2}, {"dirY", 3}, {"dirZ", 4}, {"camera", 0}, {"ground", 1}, {"default", 0}}}; // metaParticles' `align`
