#include "sg/SquareSnowRoofTypes.h"
#include "world/cBaseDiagonalRoof.h"

namespace nTSSG {

using nTSWorld::tRoofCorner;

uint8_t GridHipEdgesOf(const nTSWorld::tRoofObject &roof, uint32_t column, uint32_t row)
{
    const uint32_t rows = static_cast<uint32_t>(roof.YVertexCount());
    const uint32_t columns = static_cast<uint32_t>(roof.XVertexCount());
    return nTSWorld::RoofHipEdges(column, row, columns, rows);
}

// The half hip's rises are the roof's own corners (x1 > x0, y1 > y0); shared by the snow and plain classes.
uint8_t HalfHipEdgesOf(const nTSWorld::tRoofObject &roof, uint32_t column, uint32_t row)
{
    const bool risesX = roof.mX1 - roof.mX0 > 0;
    const bool risesY = roof.mY1 - roof.mY0 > 0;
    const uint32_t rows = static_cast<uint32_t>(roof.YVertexCount());
    const uint32_t columns = static_cast<uint32_t>(roof.XVertexCount());
    return nTSWorld::RoofHalfHipEdges(column, row, columns, rows, risesX, risesY);
}

uint8_t MansardHipEdgesOf(const nTSWorld::tRoofObject &roof, uint32_t column, uint32_t row)
{
    const uint32_t rows = static_cast<uint32_t>(roof.YVertexCount());
    const uint32_t columns = static_cast<uint32_t>(roof.XVertexCount());
    return nTSWorld::MansardHipEdges(column, row, columns, rows);
}

cGableRoofSnow::cGableRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves, int32_t type)
    : cGableSnowRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cGableRoofSnow::~cGableRoofSnow() { ClearParts(); }

cHalfGableRoofSnow::cHalfGableRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves, int32_t type)
    : cSquareSnowRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cHalfGableRoofSnow::~cHalfGableRoofSnow() { ClearParts(); }

cHippedRoofSnow::cHippedRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves, int32_t type)
    : cSquareSnowRoof(id, first, second, type)
{
    BuildRoof(id, hasEaves);
}

cHippedRoofSnow::~cHippedRoofSnow() { ClearParts(); }

cOctogonalRoofSnow::cOctogonalRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves, int32_t type)
    : cRoundSnowRoof(id, first, second, 1, type)
{
    InitializeRoof(*this, id, hasEaves);
    ResizeHeights();
}

cOctogonalRoofSnow::~cOctogonalRoofSnow() { ClearParts(); }

cConicalRoofSnow::cConicalRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves)
    : cRoundSnowRoof(id, first, second)
{
    InitializeRoof(*this, id, hasEaves);
    ResizeHeights();
}

cConicalRoofSnow::~cConicalRoofSnow() { ClearParts(); }

cDomeRoofSnow::cDomeRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves)
    : cRoundSnowRoof(id, first, second)
{
    InitializeRoof(*this, id, hasEaves);
    ResizeHeights();
}

cDomeRoofSnow::~cDomeRoofSnow() { ClearParts(); }

cHalfHippedRoofSnow::cHalfHippedRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves)
    : cSquareSnowRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cHalfHippedRoofSnow::~cHalfHippedRoofSnow() { ClearParts(); }

cMansardRoofSnow::cMansardRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves)
    : cSquareSnowRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cMansardRoofSnow::~cMansardRoofSnow() { ClearParts(); }

cTallGableRoofSnow::cTallGableRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves)
    : cGableSnowRoof(id, first, second)
{
    BuildRoof(id, hasEaves);
}

cTallGableRoofSnow::~cTallGableRoofSnow() { ClearParts(); }

cPagodaGableRoofSnow::cPagodaGableRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t)
    : cGableRoofSnow(id, first, second, 1, 0x11) {}

cPagodaGableRoofSnow::~cPagodaGableRoofSnow() { ClearParts(); }

cPagodaHalfGableRoofSnow::cPagodaHalfGableRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t)
    : cHalfGableRoofSnow(id, first, second, 1, 0x12) {}

cPagodaHalfGableRoofSnow::~cPagodaHalfGableRoofSnow() { ClearParts(); }

cPagodaHippedRoofSnow::cPagodaHippedRoofSnow(uint32_t id, const tRoofCorner &first, const tRoofCorner &second,
                                     uint8_t hasEaves)
    : cHippedRoofSnow(id, first, second, hasEaves, 0x10) {}

cPagodaHippedRoofSnow::~cPagodaHippedRoofSnow() { ClearParts(); }

} // namespace nTSSG
