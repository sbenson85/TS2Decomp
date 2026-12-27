#include "hook/hooks.h"
#include "world/cWorldCurvedPool.h"

namespace {

const HookSpec kHooks[] = {
    {"cWorldCurvedPool_Create", 0x812ed0, 32, 0xc85926ad, &nTSWorld::cWorldCurvedPoolAdapters::Create},
    {"PoolRect_Intersects", 0x19d510, 32, 0x579dca80, &nTSWorld::cWorldCurvedPoolAdapters::PoolRectIntersects},
};
REGISTER_HOOKS(kHooks);

} // namespace
