#pragma once
// Where a Freshness player puts the cells it starts: a 3 x 3 grid of places around the listener, each switched on or off,
// and the distances the cells are heard over. cFreshPlayer and cFreshDimensionPlayer hold the same two groups of members;
// the names are ours. Lane 261223r.
#include "audio/cIFresh.h"
#include "rz/cRZRandom.h"

#include <cstddef>
#include <cstdint>

namespace fresh {

// How far a cell is heard, and the grid point the last cell was put at.
struct CellRange {
    uint32_t mMinDistance = 100;  // +0: full volume up to here
    uint32_t mMaxDistance = 1000; // +4
    uint32_t mLastPlacedColumn = 0; // +8
    uint32_t mLastPlacedRow = 0;    // +0xc
};
static_assert(sizeof(CellRange) == 0x10, "CellRange size");

class PlacementGrid {
public:
    static constexpr uint32_t kSize = 3;

    // The points `spacing` apart on the listener's level: x grows with the column, z falls with the row.
    explicit PlacementGrid(int32_t spacing);

    // Each answers false for a column or row past the grid.
    bool SetLastColumn(uint32_t column);
    bool SetLastRow(uint32_t row);
    bool SetPointEnabled(uint32_t column, uint32_t row, bool enabled);
    bool SetPointPosition(uint32_t column, uint32_t row, int32_t x, int32_t y, int32_t z);

    // Puts a cell at a random point that is on, not the one the last cell was put at (unless that is the only one, or the
    // draw runs past the others). False when none is on: nothing is drawn or changed then.
    bool PlaceCell(cIFreshCellPlayer &player, CellRange &range, cRZRandom &random) const;

    uint32_t mLastColumn = kSize - 1; // +0: the columns and rows in use
    uint32_t mLastRow = kSize - 1;    // +4
    bool mRelative = true;            // +8: positions are relative to the listener
    // By column, then row. At first the middles of the four sides are on.
    bool mEnabled[kSize][kSize] = {{false, true, false}, {true, false, true}, {false, true, false}}; // +9
    int32_t mX[kSize][kSize];         // +0x14
    int32_t mY[kSize][kSize];         // +0x38
    int32_t mZ[kSize][kSize];         // +0x5c

private:
    uint32_t CountEnabled() const;
};
static_assert(sizeof(PlacementGrid) == 0x80, "PlacementGrid size");
static_assert(offsetof(PlacementGrid, mRelative) == 8 && offsetof(PlacementGrid, mEnabled) == 9
                  && offsetof(PlacementGrid, mX) == 0x14 && offsetof(PlacementGrid, mZ) == 0x5c,
              "PlacementGrid layout");

// The random number generator the players hold takes 0x18 bytes; its methods use the first 12. The other 12 follow the
// generator wherever the game holds one (cHitMan, cTSAudioSoundPlaylist, ...), and neither the constructor 0x1b8bc8 nor a
// method touches them, so they belong to the game's type.
struct FreshRandom : cRZRandom {
    uint32_t mUnused0c[3];
};
static_assert(sizeof(FreshRandom) == 0x18, "FreshRandom size");

} // namespace fresh
