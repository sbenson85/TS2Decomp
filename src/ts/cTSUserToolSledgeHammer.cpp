// The part of src/ts/cTSUserToolSledgeHammer.h that is built for speed.
#include "ts/cTSUserToolSledgeHammer.h"

namespace sledgehammer {

// 0x7ef740
bool __cdecl IsWallUnderDeck(const uint32_t *wallId) { return *wallId == 0x17 || *wallId == 0x10; }

} // namespace sledgehammer
