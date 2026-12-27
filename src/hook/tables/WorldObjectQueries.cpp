#include "hook/hooks.h"
#include "world/WorldObjectQueries.h"

namespace {

const HookSpec kHooks[] = {
    {"WorldObjects_CollectFootprintSegments", 0x7de9f0, 32, 0x0d46412b,
     reinterpret_cast<void *>(&worldobjects::CollectFootprintSegments)},
    {"WorldObjects_FirstObjectOnTile", 0x7deff0, 32, 0x7251e87c,
     reinterpret_cast<void *>(&worldobjects::FirstObjectOnTile)},
    {"WorldObjects_TileHasKind68Object", 0x7dfad0, 32, 0x131cd927,
     reinterpret_cast<void *>(&worldobjects::TileHasKind68Object)},
    {"WorldObjects_TileHasBlockingObject", 0x7dfc60, 32, 0x7251e87c,
     reinterpret_cast<void *>(&worldobjects::TileHasBlockingObject)},
    {"WorldObjects_TileHasPlainObject", 0x7dfdf0, 32, 0x168de933,
     reinterpret_cast<void *>(&worldobjects::TileHasPlainObject)},
    {"WorldObjects_ObjectOnTileAfter", 0x7e33d0, 32, 0x3642ff71,
     reinterpret_cast<void *>(&worldobjects::ObjectOnTileAfter)},
    {"WorldObjects_ObjectOnTileBefore", 0x7e3e50, 32, 0xadd3bd67,
     reinterpret_cast<void *>(&worldobjects::ObjectOnTileBefore)},
};
REGISTER_HOOKS(kHooks);

} // namespace
