#pragma once
// The corners of a tile, as tiles themselves (a corner has the coordinates of the tile it is the first corner of).
#include "world/cWorldDB.h"

#include <array>

namespace worldmath {

// In the order the game's corner iterator (0x7f19e0) goes round.
inline std::array<nTSWorld::WorldTile, 4> CornersOf(const nTSWorld::WorldTile &tile)
{
    return {{{tile.x, tile.y, tile.level},
             {tile.x + 1, tile.y, tile.level},
             {tile.x + 1, tile.y + 1, tile.level},
             {tile.x, tile.y + 1, tile.level}}};
}

// The tile, or the corner, `levels` further up.
inline nTSWorld::WorldTile Above(const nTSWorld::WorldTile &tile, int32_t levels = 1)
{
    return {tile.x, tile.y, tile.level + levels, tile.segments};
}

} // namespace worldmath
