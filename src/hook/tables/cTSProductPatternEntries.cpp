#include "cas/cTSProductPatternFactory.h"
#include "hook/hooks.h"
#include "world/cTSCANHEntry.h"
#include "world/cTSFenceEntry.h"
#include "world/cTSProductPatternEntry.h"
#include "world/cTSRoofPatternEntry.h"

// The pattern catalogue's entries and their persist factory. The constructors are hooked: every object then has the
// compiler's tables, so nothing leads to the game's bodies of the rest (db/status/cTSProductPatternEntries.jsonl). No
// class of the game derives from these.
namespace {

const HookSpec kHooks[] = {
    {"cTSProductPatternFactory_Construct", 0xc0e8c8, 32, 0x94dcade3,
     const_cast<uint8_t *>(&AN_cTSProductPatternFactory_Constructor)},
    {"cTSCANHEntry_Construct", 0xc9f7b0, 32, 0x14331070, const_cast<uint8_t *>(&AN_cTSCANHEntry_Constructor)},
    {"cTSFenceEntry_Construct", 0xc9f840, 32, 0x8fd7a5c1, const_cast<uint8_t *>(&AN_cTSFenceEntry_Constructor)},
    {"cTSProductPatternEntry_Construct", 0xc9fb80, 32, 0x2d84f1d4,
     const_cast<uint8_t *>(&AN_cTSProductPatternEntry_Constructor)},
    {"cTSRoofPatternEntry_Construct", 0xc9fc40, 32, 0x030c6636,
     const_cast<uint8_t *>(&AN_cTSRoofPatternEntry_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
