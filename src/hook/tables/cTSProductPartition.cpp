#include "hook/hooks.h"
#include "ts/cTSProductPartition.h"
#include "ts/cTSProductPartitionParser.h"

// The catalogue's partitions and the parsers of their scripts. The constructors are hooked: every object then has the
// compiler's tables, so nothing leads to the game's bodies of the rest (db/status/cTSProductPartition.jsonl). So are the
// destructors that derived classes run on their base part; the unwind code of those classes' constructors names them too.
namespace {

const HookSpec kHooks[] = {
    // ---- The products ----
    {"cTSProductPartition_Construct", 0xc1fc65, 32, 0x277e54ff,
     const_cast<uint8_t *>(&AN_cTSProductPartition_Constructor)},
    {"cTSProductPartition_Destruct", 0xc1fdcb, 32, 0xafa1e949, const_cast<uint8_t *>(&AN_cTSProductPartition_Destructor)},
    {"cTSProductWall_Construct", 0xc204ff, 32, 0x31ec5b13, const_cast<uint8_t *>(&AN_cTSProductWall_Constructor)},
    {"cTSProductWall_Destruct", 0xc2067f, 32, 0xb20f29a9, const_cast<uint8_t *>(&AN_cTSProductWall_Destructor)},
    {"cTSProductHalfWall_Construct", 0xc170be, 32, 0xf8d97e0f,
     const_cast<uint8_t *>(&AN_cTSProductHalfWall_Constructor)},
    {"cTSProductFence_Construct", 0xc157f4, 32, 0x336e594c, const_cast<uint8_t *>(&AN_cTSProductFence_Constructor)},
    {"cTSProductFenceArch_Construct", 0xc22549, 32, 0x3aeda8ea,
     const_cast<uint8_t *>(&AN_cTSProductFenceArch_Constructor)},
    // ---- The parsers ----
    {"cTSProductPartitionParser_Construct", 0xc2149a, 32, 0x4f098d52,
     const_cast<uint8_t *>(&AN_cTSProductPartitionParser_Constructor)},
    {"cTSProductPartitionParser_Destruct", 0xc2156c, 32, 0xeac156ee,
     const_cast<uint8_t *>(&AN_cTSProductPartitionParser_Destructor)},
    {"cTSProductWallParser_Construct", 0xc19b92, 32, 0xd05e421d,
     const_cast<uint8_t *>(&AN_cTSProductWallParser_Constructor)},
    {"cTSProductFenceParser_Construct", 0xc1a432, 32, 0xb248e8fc,
     const_cast<uint8_t *>(&AN_cTSProductFenceParser_Constructor)},
    {"cTSProductFenceArchParser_Construct", 0xc1ab57, 32, 0xe6ed9b5f,
     const_cast<uint8_t *>(&AN_cTSProductFenceArchParser_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
