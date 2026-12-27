#include "hook/hooks.h"
#include "ts/cTSProductCatalogObjects.h"
#include "ts/cTSProductCatalogObjectsParser.h"

// The catalogue's roof patterns, user tool proxies, objects and neighbourhood decorations, and the parsers of the first two
// ones' scripts. The constructors are hooked: every object then has the compiler's tables, so nothing leads to the game's
// bodies of the rest (db/status/cTSProductCatalogObjects.jsonl). No class of the game derives from these.
namespace {

const HookSpec kHooks[] = {
    // ---- The products ----
    {"cTSProductRoofPattern_Construct", 0xc1655f, 32, 0x26c6e9d5,
     const_cast<uint8_t *>(&AN_cTSProductRoofPattern_Constructor)},
    {"cTSProductUserToolProxy_Construct", 0xc24c6e, 32, 0x8d8e328a,
     const_cast<uint8_t *>(&AN_cTSProductUserToolProxy_Constructor)},
    {"cTSProductObject_Construct", 0xc15270, 32, 0x57921234, const_cast<uint8_t *>(&AN_cTSProductObject_Constructor)},
    {"cTSProductNeighborhoodObject_Construct", 0xc16b86, 32, 0xed6fc0b1,
     const_cast<uint8_t *>(&AN_cTSProductNeighborhoodObject_Constructor)},
    // ---- The parsers ----
    {"cTSProductRoofPatternParser_Construct", 0xc1da3d, 32, 0x6ff9c268,
     const_cast<uint8_t *>(&AN_cTSProductRoofPatternParser_Constructor)},
    {"cTSProductUserToolProxyParser_Construct", 0xc1e16d, 32, 0xe502116f,
     const_cast<uint8_t *>(&AN_cTSProductUserToolProxyParser_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
