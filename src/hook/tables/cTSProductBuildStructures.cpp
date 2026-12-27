#include "hook/hooks.h"
#include "ts/cTSProductBuildStructures.h"
#include "ts/cTSProductBuildStructuresParser.h"

// The catalogue's build structures and the parsers of their scripts. The constructors are hooked: every object then has the
// compiler's tables, so nothing leads to the game's bodies of the rest (db/status/cTSProductBuildStructures.jsonl). No class
// of the game derives from these.
namespace {

const HookSpec kHooks[] = {
    // ---- The products ----
    {"cTSProductAwning_Construct", 0xc240a4, 32, 0x3c2bab88, const_cast<uint8_t *>(&AN_cTSProductAwning_Constructor)},
    {"cTSProductDeckFoundation_Construct", 0xc22e99, 32, 0x647b1e6b,
     const_cast<uint8_t *>(&AN_cTSProductDeckFoundation_Constructor)},
    {"cTSProductFireplace_Construct", 0xc23c03, 32, 0xdd664df3,
     const_cast<uint8_t *>(&AN_cTSProductFireplace_Constructor)},
    {"cTSProductModularStairs_Construct", 0xc2379b, 32, 0x9c3f72ac,
     const_cast<uint8_t *>(&AN_cTSProductModularStairs_Constructor)},
    {"cTSProductRoof_Construct", 0xc2473a, 32, 0x17bd79ba, const_cast<uint8_t *>(&AN_cTSProductRoof_Constructor)},
    // ---- The parsers ----
    {"cTSProductAwningParser_Construct", 0xc1c9a7, 32, 0x778003a3,
     const_cast<uint8_t *>(&AN_cTSProductAwningParser_Constructor)},
    {"cTSProductDeckFoundationParser_Construct", 0xc1b0ff, 32, 0x48fa3245,
     const_cast<uint8_t *>(&AN_cTSProductDeckFoundationParser_Constructor)},
    {"cTSProductFireplaceParser_Construct", 0xc1c34f, 32, 0x046f5d4e,
     const_cast<uint8_t *>(&AN_cTSProductFireplaceParser_Constructor)},
    {"cTSProductModularStairsParser_Construct", 0xc1bd0c, 32, 0x8d1abfd5,
     const_cast<uint8_t *>(&AN_cTSProductModularStairsParser_Constructor)},
    {"cTSProductRoofParser_Construct", 0xc1d540, 32, 0x981b1050,
     const_cast<uint8_t *>(&AN_cTSProductRoofParser_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
