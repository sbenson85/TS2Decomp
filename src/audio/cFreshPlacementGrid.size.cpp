// The placement grid of the Freshness players (lane 261223r): see audio/cFreshPlacementGrid.h.
#include "audio/cFreshPlacementGrid.h"

namespace fresh {

PlacementGrid::PlacementGrid(int32_t spacing)
{
    for (int32_t column = 0; column < static_cast<int32_t>(kSize); ++column)
        for (int32_t row = 0; row < static_cast<int32_t>(kSize); ++row) {
            mX[column][row] = spacing * (column - 1);
            mY[column][row] = 0;
            mZ[column][row] = spacing * (1 - row);
        }
}

bool PlacementGrid::SetLastColumn(uint32_t column)
{
    if (column >= kSize) return false;
    mLastColumn = column;
    return true;
}

bool PlacementGrid::SetLastRow(uint32_t row)
{
    if (row >= kSize) return false;
    mLastRow = row;
    return true;
}

bool PlacementGrid::SetPointEnabled(uint32_t column, uint32_t row, bool enabled)
{
    if (column >= kSize || row >= kSize) return false;
    mEnabled[column][row] = enabled;
    return true;
}

bool PlacementGrid::SetPointPosition(uint32_t column, uint32_t row, int32_t x, int32_t y, int32_t z)
{
    if (column >= kSize || row >= kSize) return false;
    mX[column][row] = x;
    mY[column][row] = y;
    mZ[column][row] = z;
    return true;
}

uint32_t PlacementGrid::CountEnabled() const
{
    uint32_t count = 0;
    for (uint32_t column = 0; column <= mLastColumn; ++column)
        for (uint32_t row = 0; row <= mLastRow; ++row)
            if (mEnabled[column][row]) ++count;
    return count;
}

// The one body of both players' copies (0xb0fdc3, 0xb12144).
bool PlacementGrid::PlaceCell(cIFreshCellPlayer &player, CellRange &range, cRZRandom &random) const
{
    constexpr uint32_t kDrawPerPoint = 1000;
    const uint32_t enabled = CountEnabled();
    if (enabled == 0) return false;

    // The draw counts the last point too, but the walk leaves it out: the last share of the draw keeps the place.
    uint32_t skip = random.RandomUint32Uniform(enabled * kDrawPerPoint) / kDrawPerPoint;
    uint32_t placedColumn = range.mLastPlacedColumn, placedRow = range.mLastPlacedRow;
    bool found = false;
    for (uint32_t column = 0; column <= mLastColumn && !found; ++column)
        for (uint32_t row = 0; row <= mLastRow; ++row) {
            const bool isLast = column == range.mLastPlacedColumn && row == range.mLastPlacedRow;
            if (!mEnabled[column][row] || isLast) continue;
            if (skip == 0) {
                placedColumn = column;
                placedRow = row;
                found = true;
                break;
            }
            --skip;
        }

    range.mLastPlacedColumn = placedColumn;
    range.mLastPlacedRow = placedRow;
    player.SetRelative(mRelative);
    player.SetDistances(range.mMinDistance, range.mMaxDistance);
    player.SetPosition(mX[placedColumn][placedRow], mY[placedColumn][placedRow], mZ[placedColumn][placedRow]);
    return true;
}

} // namespace fresh
