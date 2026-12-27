#include "hook/hooks.h"
#include "world/cWallGraph.h"
#include "world/WorldWallSnap.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSWorld_cWallGraph_cWallGraph", 0x805650, 32, 0xb6a2fc72, reinterpret_cast<void *>(&nTSWorld::cWallGraphAdapters::Construct)},
    {"nTSWorld_cWallGraph_Create", 0x806a30, 32, 0xd71144ef, reinterpret_cast<void *>(&nTSWorld::cWallGraph::Create)},
    {"FUN_a07e2db0", 0x7e2db0, 32, 0x3ea3c77c, reinterpret_cast<void *>(&worldwalls::NearestWallSegmentOnGround)},
    {"FUN_a07e2de0", 0x7e2de0, 32, 0x7d52c5a1, reinterpret_cast<void *>(&worldwalls::NearestWallSegment)},
};
REGISTER_HOOKS(kHooks);

} // namespace
