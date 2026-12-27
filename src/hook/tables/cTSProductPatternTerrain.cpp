#include "hook/hooks.h"
#include "ts/cTSProductPatternTerrain.h"
#include "ts/cTSProductPatternTerrainParser.h"

// The catalogue's products known by a name (patterns, terrain paints, terrain sculpting brushes) and the parsers of their
// scripts. The constructors are hooked, and the factory the game's class registry has: every object then has the compiler's
// tables, so nothing leads to the game's bodies of the rest (db/status/cTSProductPatternTerrain.jsonl). No other class of the
// game derives from these.
namespace {

const HookSpec kHooks[] = {
    // ---- The products ----
    {"cTSProductStringID_Construct", 0xc1f3e4, 32, 0xd86eef3e, const_cast<uint8_t *>(&AN_cTSProductStringID_Constructor)},
    {"cTSProductPattern_Construct", 0xc14c5e, 32, 0x743c3dc5, const_cast<uint8_t *>(&AN_cTSProductPattern_Constructor)},
    {"cTSProductPattern_Create", 0xc14f1b, 32, 0x230abfb5, reinterpret_cast<void *>(&cTSProductPattern::Create)},
    {"cTSProductTerrainPaint_Construct", 0xc1607d, 32, 0xc12b802f,
     const_cast<uint8_t *>(&AN_cTSProductTerrainPaint_Constructor)},
    {"cTSProductTerrainSculptBrush_Construct", 0xc20cd5, 32, 0x9931f071,
     const_cast<uint8_t *>(&AN_cTSProductTerrainSculptBrush_Constructor)},
    // ---- The parsers ----
    {"cTSProductStringIDParser_Construct", 0xc187ad, 32, 0xd91eaf97,
     const_cast<uint8_t *>(&AN_cTSProductStringIDParser_Constructor)},
    {"cTSProductPatternParser_Construct", 0xc18a8b, 32, 0x39ede491,
     const_cast<uint8_t *>(&AN_cTSProductPatternParser_Constructor)},
    {"cTSProductTerrainPaintParser_Construct", 0xc0e8f2, 32, 0x6447d70d,
     const_cast<uint8_t *>(&AN_cTSProductTerrainPaintParser_Constructor)},
    {"cTSProductTerrainSculptBrushParser_Construct", 0xc0e98b, 32, 0xa3121b2d,
     const_cast<uint8_t *>(&AN_cTSProductTerrainSculptBrushParser_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
