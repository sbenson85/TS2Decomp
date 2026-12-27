// The polygon, the cell and the four base triangles (scenegraph row LT3i, lanes 261116g, 261210b); the derived
// triangles are in src/sg/RoofTriangles.slots.cpp. See src/sg/RoofTriangles.h.
#include "sg/RoofTriangles.h"

#include "sg/cIndexedMeshBuilder.h"
#include "world/RoofMath.h"

namespace nTSSG {

namespace {

using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

// The cell's shrunken coordinate: v - 2, clamped to [0, limit - 2] (the lower bound tested first, signed).
int32_t ClampInto(int32_t v, int32_t limit)
{
    const int32_t moved = static_cast<int32_t>(static_cast<uint32_t>(v) - 2u);
    if (moved < 0) return 0;
    const int32_t last = static_cast<int32_t>(static_cast<uint32_t>(limit) - 2u);
    return moved > last ? last : moved;
}

} // namespace

// ---- cBasePolygon ----

cBasePolygon::cBasePolygon(uint32_t id, cIIndexedMeshBuilder *owner) : mId(id), mOwner(owner) // counts the owner
{
}

void cBasePolygon::AddNormalIndices()
{
    mOwner->AddNormalIndex(mId);
    mOwner->AddNormalIndex(mId);
    mOwner->AddNormalIndex(mId);
}

void cBasePolygon::BeginGroup()
{
    // The original tests the owner first (0x413e23 test ecx, ecx; je to the ret), though Emit's polygons always have
    // one.
    if (mOwner) mOwner->MarkUnknown();
}

void cBasePolygon::EndGroup()
{
    // The same null test as BeginGroup (0x4145e3 test ecx, ecx; je to the ret).
    if (mOwner) mOwner->CommitGroup();
}

void cBasePolygon::Emit()
{
    BeginGroup();
    AddPositionIndices();
    AddNormalIndices();
    AddTexCoordIndices();
    EndGroup();
}

// ---- cRoofTriangle ----

cRoofTriangle::cRoofTriangle(ROOF_TRIANGLE_CTOR_ARGS)
    : cBasePolygon(id, owner), mFlipped(flipped), mColumns(xs), mRows(ys), mColumn(column), mRow(row),
      mFirstVertex(firstVertex), mHeights(heights)
{
}

uint32_t cRoofTriangle::CornerIndex(int32_t dx, int32_t dy) const
{
    return static_cast<uint32_t>(mRow + dy) * mColumns + static_cast<uint32_t>(mFirstVertex + mColumn + dx);
}

void cRoofTriangle::AddCornerPositions(const int32_t (&corners)[3][2])
{
    if (mFlipped == 0) {
        for (int i = 0; i < 3; ++i) mOwner->AddPositionIndex(CornerIndex(corners[i][0], corners[i][1]));
    } else {
        for (int i = 2; i >= 0; --i) mOwner->AddPositionIndex(CornerIndex(corners[i][0], corners[i][1]));
    }
}

void cRoofTriangle::AddCornerTexCoords(const int32_t (&corners)[3][2])
{
    if (mFlipped != 0) return;
    for (uint32_t set = 0; set < 2; ++set) {
        for (int i = 0; i < 3; ++i) mOwner->AddTexCoordIndex(CornerIndex(corners[i][0], corners[i][1]), set);
    }
}

void cRoofTriangle::AddCornerNormals(const int32_t (&corners)[3][2])
{
    if (mFlipped != 0) return;
    for (int i = 0; i < 3; ++i) mOwner->AddNormalIndex(CornerIndex(corners[i][0], corners[i][1]));
}

float cRoofTriangle::Corners::At(int32_t dx, int32_t dy) const
{
    const uint32_t index = static_cast<uint32_t>(row + dy) * static_cast<uint32_t>(stride) +
                           static_cast<uint32_t>(column) + static_cast<uint32_t>(dx);
    return data[static_cast<int32_t>(index)];
}

cRoofTriangle::Corners cRoofTriangle::CellCorners() const
{
    Corners c{mHeights->mBegin, static_cast<int32_t>(mColumns), mColumn, mRow};
    const int32_t innerColumns = static_cast<int32_t>(mColumns - 4u);
    const int32_t innerRows = static_cast<int32_t>(mRows - 4u);
    const int32_t count = static_cast<int32_t>(mHeights->mEnd - mHeights->mBegin);
    if (static_cast<int32_t>(static_cast<uint32_t>(innerRows) * static_cast<uint32_t>(innerColumns)) == count) {
        c.stride = innerColumns;
        c.column = ClampInto(mColumn, innerColumns);
        c.row = ClampInto(mRow, innerRows);
    }
    return c;
}

// ---- the base triangles ----

cBaseEvenTriangleFirst::cBaseEvenTriangleFirst(ROOF_TRIANGLE_CTOR_ARGS)
    : cRoofTriangle(id, owner, flipped, xs, ys, column, row, firstVertex, heights)
{
    const Corners c = CellCorners();
    const float base = c.At(0, 0);
    const float up = SubS(c.At(0, 1), base);
    const float diagonal = SubS(c.At(1, 1), base);
    mNormal[0] = SubS(up, diagonal);
    mNormal[1] = SubS(MulS(diagonal, 0.0f), up);
    mNormal[2] = 1.0f;
}
void cBaseEvenTriangleFirst::AddPositionIndices() { AddCornerPositions(kCorners); }
void cBaseEvenTriangleFirst::AddTexCoordIndices() { AddCornerTexCoords(kCorners); }

cBaseEvenTriangleSecond::cBaseEvenTriangleSecond(ROOF_TRIANGLE_CTOR_ARGS)
    : cRoofTriangle(id, owner, flipped, xs, ys, column, row, firstVertex, heights)
{
    const Corners c = CellCorners();
    const float base = c.At(0, 0);
    const float across = SubS(c.At(1, 0), base);
    const float diagonal = SubS(c.At(1, 1), base);
    mNormal[0] = SubS(MulS(diagonal, 0.0f), across);
    mNormal[1] = SubS(across, diagonal);
    mNormal[2] = 1.0f;
}
void cBaseEvenTriangleSecond::AddPositionIndices() { AddCornerPositions(kCorners); }
void cBaseEvenTriangleSecond::AddTexCoordIndices() { AddCornerTexCoords(kCorners); }

cBaseOddTriangleFirst::cBaseOddTriangleFirst(ROOF_TRIANGLE_CTOR_ARGS)
    : cRoofTriangle(id, owner, flipped, xs, ys, column, row, firstVertex, heights)
{
    const Corners c = CellCorners();
    const float base = c.At(0, 0);
    const float across = SubS(c.At(1, 0), base);
    const float up = SubS(c.At(0, 1), base);
    mNormal[0] = SubS(MulS(up, 0.0f), across);
    mNormal[1] = SubS(MulS(across, 0.0f), up);
    mNormal[2] = 1.0f;
}
void cBaseOddTriangleFirst::AddPositionIndices() { AddCornerPositions(kCorners); }
void cBaseOddTriangleFirst::AddTexCoordIndices() { AddCornerTexCoords(kCorners); }

cBaseOddTriangleSecond::cBaseOddTriangleSecond(ROOF_TRIANGLE_CTOR_ARGS)
    : cRoofTriangle(id, owner, flipped, xs, ys, column, row, firstVertex, heights)
{
    const Corners c = CellCorners();
    const float upper = c.At(0, 1);
    const float across = SubS(c.At(1, 1), upper);
    const float down = SubS(c.At(1, 0), upper);
    mNormal[0] = SubS(MulS(across, -1.0f), MulS(down, 0.0f));
    mNormal[1] = SubS(down, across);
    mNormal[2] = 1.0f;
}
void cBaseOddTriangleSecond::AddPositionIndices() { AddCornerPositions(kCorners); }
void cBaseOddTriangleSecond::AddTexCoordIndices() { AddCornerTexCoords(kCorners); }

} // namespace nTSSG
