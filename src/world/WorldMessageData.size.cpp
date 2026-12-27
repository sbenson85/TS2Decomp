#include "world/WorldMessageData.h"

// Size-built (/O1) QueryInterface members of the world message data classes (WorldMessageData.h).

namespace nTSWorld {

bool cTerrainRectElevationChange::QueryInterface(uint32_t riid, void **ppv) { return QueryInterfaceAs(kIid, riid, ppv); }
bool cAwningUpdateData::QueryInterface(uint32_t riid, void **ppv) { return QueryInterfaceAs(kIid, riid, ppv); }

// 0x6b5965
cSupportChanged::cSupportChanged(bool added, int32_t supporter, const WorldTile *tile, int32_t objectId)
    : cSupportChanged(added, supporter, tile->x, tile->y, tile->level, static_cast<uint8_t>(tile->segments), objectId)
{
}

} // namespace nTSWorld
