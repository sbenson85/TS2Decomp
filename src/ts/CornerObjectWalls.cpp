// The part of src/ts/CornerObjectWalls.h that is built for speed.
#include "ts/CornerObjectWalls.h"

#include "ifaces/cTSObject.h"
#include "world/WorldObjectQueries.h"

namespace cornerwalls {

// 0x7ddae0
bool __cdecl HasObjectWithWalls(const nTSWorld::WorldTile *tile, nTSWorld::cIWorldDB *world)
{
    if (!world->IsInterior(tile)) return false;
    const int32_t count = world->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<cTSObject *>(worldobjects::TileObject(i, tile, 1));
        if (object && worldobjects::HasTileCorners(object)) return true;
    }
    return false;
}

} // namespace cornerwalls
