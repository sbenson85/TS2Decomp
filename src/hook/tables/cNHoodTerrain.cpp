// nTSSG::cNHoodTerrain (lanes 261212s & 261212u, world-lot WL-NTc/WL-NTd; src/sg/cNHoodTerrain.h): hooks only the COM
// factory (0x2a00c0). All other slots, ctor/dtors, owned helpers, cSubset, and
// cNHoodTerrainPaintAlphaTextureUpdateStrategy are in_effect: callers (trapped behind Hooks.nTSSG_cNHoodTerrain_Create=1).
#include "hook/hooks.h"
#include "sg/cNHoodTerrain.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cNHoodTerrain_Create", 0x2a00c0, 32, 0xee27483f, &nTSSG::cNHoodTerrain::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
