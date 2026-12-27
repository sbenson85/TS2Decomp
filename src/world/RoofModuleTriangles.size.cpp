// nTSRoofModule's triangles (src/world/RoofModuleTriangles.h), size-built as the original.
#include "world/RoofModuleTriangles.h"

#include "sg/RoofFaces.h"   // the lean tests
#include "world/RoofMath.h" // FromUnsigned

#include <algorithm>

namespace nTSRoofModule {

using nTSSG::NormalLeansNegX;
using nTSSG::NormalLeansNegY;
using nTSSG::NormalLeansPosX;
using nTSSG::NormalLeansPosY;
using nTSWorld::roof::FromUnsigned;

namespace {

// The first corner of each tile in the atlas. A tile's corners are at its index plus 0, 1, 10 and 11.
enum tTile : uint32_t {
    kTwoHipsTile = 0x00,
    kHipTile = 0x02,
    kRidgeTile = 0x04,
    kPlainTile = 0x3c,
    kHipAtRidgeTile = 0x42,
    kOtherPlainTile = 0x50,
    kTwoHipsFacingTile = 0x52,
};

// How far up a mansard's slopes go.
constexpr uint32_t kMansardSteps = 6;

// The tile corner at each of a triangle's corners (before mirroring), for each way the face can lean.
struct tTileCorners {
    uint32_t xNegative[3], xPositive[3], yNegative[3], yPositive[3];
};
template <class Base> constexpr tTileCorners kTileCorners = {};
template <>
constexpr tTileCorners kTileCorners<cBaseEvenTriangleFirst> = {{11, 0, 10}, {0, 11, 1}, {10, 1, 0}, {1, 10, 11}};
template <>
constexpr tTileCorners kTileCorners<cBaseEvenTriangleSecond> = {{11, 1, 0}, {0, 10, 11}, {10, 11, 1}, {1, 0, 10}};
template <>
constexpr tTileCorners kTileCorners<cBaseOddTriangleFirst> = {{11, 1, 10}, {0, 10, 1}, {10, 11, 0}, {1, 0, 11}};
template <>
constexpr tTileCorners kTileCorners<cBaseOddTriangleSecond> = {{1, 0, 10}, {10, 11, 1}, {11, 1, 0}, {0, 10, 11}};

// Whether a tile with one hip corner is mirrored: always, never, or by whether one given corner is the one on the hip.
struct tMirrorRule {
    enum { kAlways, kNever, kWhenOnHip, kUnlessOnHip } when;
    int corner = 0;

    bool Holds(const tCornerFlags (&flags)[3]) const
    {
        switch (when) {
        case kAlways: return true;
        case kNever: return false;
        case kWhenOnHip: return flags[corner][kOnHip];
        default: return !flags[corner][kOnHip];
        }
    }
};

struct tHipTraits {
    tMirrorRule yNegative, xNegative, xPositive, yPositive; // by the way the face leans
    // The lean that gives a triangle with two hip corners its other tile.
    bool (*takesFacingTile)(const float *normal);
};
template <class Base> constexpr tHipTraits kHipTraits = {};
template <>
constexpr tHipTraits kHipTraits<cBaseEvenTriangleFirst> = {{tMirrorRule::kWhenOnHip, 1},
                                                           {tMirrorRule::kNever},
                                                           {tMirrorRule::kUnlessOnHip, 0},
                                                           {tMirrorRule::kAlways},
                                                           &NormalLeansNegX};
template <>
constexpr tHipTraits kHipTraits<cBaseEvenTriangleSecond> = {{tMirrorRule::kAlways},
                                                            {tMirrorRule::kWhenOnHip, 1},
                                                            {tMirrorRule::kNever},
                                                            {tMirrorRule::kWhenOnHip, 0},
                                                            &NormalLeansPosX};
template <>
constexpr tHipTraits kHipTraits<cBaseOddTriangleFirst> = {{tMirrorRule::kNever},
                                                          {tMirrorRule::kAlways},
                                                          {tMirrorRule::kUnlessOnHip, 0},
                                                          {tMirrorRule::kWhenOnHip, 0},
                                                          &NormalLeansNegY};
template <>
constexpr tHipTraits kHipTraits<cBaseOddTriangleSecond> = {{tMirrorRule::kWhenOnHip, 1},
                                                           {tMirrorRule::kWhenOnHip, 0},
                                                           {tMirrorRule::kAlways},
                                                           {tMirrorRule::kNever},
                                                           &NormalLeansPosY};

} // namespace

// ---- helpers ----

uint32_t MirrorCorner(uint32_t corner, bool mirrored)
{
    if (!mirrored) return corner;
    switch (corner) {
    case 0: return 1;
    case 10: return 11;
    case 11: return 10;
    default: return 0;
    }
}

bool __cdecl OnHipLine(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows)
{
    const uint32_t half = std::min(columns / 2, rows / 2);
    const uint32_t fromRight = columns - x - 1;
    const uint32_t fromBottom = rows - y - 1;
    if (x <= half) return y <= half ? x == y : x == fromBottom;
    return y <= half ? y == fromRight : fromRight == fromBottom;
}

bool __cdecl OnHalfHipLine(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows, bool risesX, bool risesY)
{
    // The whole roof is twice as deep as the half, less the ridge they share. The half that falls is its far one.
    if (columns < rows) {
        columns = columns * 2 - 1;
        if (!risesX) x += columns / 2;
    } else {
        rows = rows * 2 - 1;
        if (!risesY) y += rows / 2;
    }
    return OnHipLine(x, y, columns, rows);
}

bool __cdecl OnMansardHipLine(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows)
{
    const int32_t inside = static_cast<int32_t>(std::min(columns / 2, rows / 2)) - 1;
    uint32_t steps = static_cast<uint32_t>(std::min(inside, static_cast<int32_t>(kMansardSteps)));
    if (steps == 0) steps = 1;
    const uint32_t fromRight = columns - x - 1;
    const uint32_t fromBottom = rows - y - 1;
    if (x <= steps) return y <= steps ? x == y : x == fromBottom;
    if (y <= steps) return y == fromRight;
    // ORIGINAL-BUG: the last corner is held to the full six steps, not to this roof's own: with a lower slope and an odd
    // number of vertices across, its hip runs one vertex further than the other three (0x7a7cf5).
    return fromRight == fromBottom && fromRight <= kMansardSteps;
}

// ---- cBasePolygon ----

void cBasePolygon::Emit()
{
    if (mOwner) mOwner->MarkUnknown();
    AddPositionIndices();
    AddNormalIndices();
    AddTexCoordIndices();
    if (mOwner) mOwner->CommitGroup();
}

void cBasePolygon::AddNormalIndices()
{
    for (int corner = 0; corner < 3; ++corner) mOwner->AddNormalIndex(mId);
}

// ---- cRoofTriangle and the four base triangles ----

cRoofTriangle::cRoofTriangle(const tRoofCell &cell)
    : cBasePolygon(cell.id, cell.owner), mFlipped(cell.flipped), mColumns(cell.columns), mRows(cell.rows),
      mColumn(cell.column), mRow(cell.row), mFirstVertex(cell.firstVertex), mHeights(cell.heights)
{
}

uint32_t cRoofTriangle::VertexIndex(tCorner corner) const
{
    return mFirstVertex + (mRow + corner.dy) * mColumns + mColumn + corner.dx;
}

float cRoofTriangle::HeightAt(tCorner corner) const
{
    return (*mHeights)[(mRow + corner.dy) * mColumns + mColumn + corner.dx];
}

void cRoofTriangle::AddCornerPositions(const tCorner (&corners)[3])
{
    if (mFlipped == 0) {
        for (int i = 0; i < 3; ++i) mOwner->AddPositionIndex(VertexIndex(corners[i]));
    } else {
        for (int i = 2; i >= 0; --i) mOwner->AddPositionIndex(VertexIndex(corners[i]));
    }
}

void cRoofTriangle::SetFaceNormal(const tCorner (&corners)[3], int origin)
{
    struct tEdge {
        float x, y, z;
    };
    const tCorner from = corners[origin];
    const auto edgeTo = [&](tCorner to) {
        return tEdge{static_cast<float>(static_cast<int32_t>(to.dx - from.dx)),
                     static_cast<float>(static_cast<int32_t>(to.dy - from.dy)), HeightAt(to) - HeightAt(from)};
    };
    const tEdge a = edgeTo(corners[(origin + 1) % 3]);
    const tEdge b = edgeTo(corners[(origin + 2) % 3]);
    mNormal[0] = a.y * b.z - a.z * b.y;
    mNormal[1] = a.z * b.x - a.x * b.z;
    mNormal[2] = a.x * b.y - a.y * b.x;
}

cBaseEvenTriangleFirst::cBaseEvenTriangleFirst(const tRoofCell &cell) : cRoofTriangle(cell)
{
    SetFaceNormal(kCorners, 0);
}
cBaseEvenTriangleSecond::cBaseEvenTriangleSecond(const tRoofCell &cell) : cRoofTriangle(cell)
{
    SetFaceNormal(kCorners, 0);
}
cBaseOddTriangleFirst::cBaseOddTriangleFirst(const tRoofCell &cell) : cRoofTriangle(cell)
{
    SetFaceNormal(kCorners, 0);
}
cBaseOddTriangleSecond::cBaseOddTriangleSecond(const tRoofCell &cell) : cRoofTriangle(cell)
{
    SetFaceNormal(kCorners, 2);
}

void cBaseEvenTriangleFirst::AddPositionIndices() { AddCornerPositions(kCorners); }
void cBaseEvenTriangleSecond::AddPositionIndices() { AddCornerPositions(kCorners); }
void cBaseOddTriangleFirst::AddPositionIndices() { AddCornerPositions(kCorners); }
void cBaseOddTriangleSecond::AddPositionIndices() { AddCornerPositions(kCorners); }

// ---- the gables ----

template <class Base>
tTriangleGable<Base>::tTriangleGable(const tRoofCell &cell, uint32_t tileVariant, bool mirrored, bool spansLargerHalf)
    : Base(cell)
{
    this->mMirrored = mirrored;
    this->mTileVariant = tileVariant;
    this->mSpansLargerHalf = spansLargerHalf;
    std::copy_n(this->mNormal, 3, this->mTileNormal);
}

// 0x7a3022
template <class Base> void tTriangleGable<Base>::AddTexCoordIndices()
{
    ChooseTile();
    if (NormalLeansNegX(this->mTileNormal)) return AddTileFacingXNegative();
    if (NormalLeansPosX(this->mTileNormal)) return AddTileFacingXPositive();
    if (NormalLeansNegY(this->mTileNormal)) return AddTileFacingYNegative();
    if (NormalLeansPosY(this->mTileNormal)) return AddTileFacingYPositive();
    // A level face: one point of the tile for all three corners.
    for (int corner = 0; corner < 3; ++corner) this->mOwner->AddTexCoordIndex(this->mTexCoord, 0);
}

// 0x7a8bd3
template <class Base> void tTriangleGable<Base>::SetTileNormal(float x, float y, float z)
{
    this->mTileNormal[0] = x;
    this->mTileNormal[1] = y;
    this->mTileNormal[2] = z;
}

// 0x7a52b1
template <class Base> void tTriangleGable<Base>::ChooseTile()
{
    if (CountRidgeCorners() != 0) {
        this->mMirrored = false;
        this->mTexCoord = kRidgeTile;
    } else {
        this->mTexCoord = this->mTileVariant == 0 ? kPlainTile : kOtherPlainTile;
    }
}

template <class Base> void tTriangleGable<Base>::AddTileCorners(const uint32_t (&corners)[3])
{
    for (const uint32_t corner : corners)
        this->mOwner->AddTexCoordIndex(MirrorCorner(corner, this->mMirrored) + this->mTexCoord, 0);
}

// 0x7a8be4, 0x7a8c4e, 0x7a8cb8, 0x7a8d22 (even first, even second, odd first, odd second)
template <class Base> void tTriangleGable<Base>::AddTileFacingXNegative()
{
    AddTileCorners(kTileCorners<Base>.xNegative);
}
// 0x7a8eca, 0x7a8f34, 0x7a8f9e, 0x7a8df6
template <class Base> void tTriangleGable<Base>::AddTileFacingXPositive()
{
    AddTileCorners(kTileCorners<Base>.xPositive);
}
// 0x7a8d8c, 0x7a8df6, 0x7a8e60, 0x7a8c4e
template <class Base> void tTriangleGable<Base>::AddTileFacingYNegative()
{
    AddTileCorners(kTileCorners<Base>.yNegative);
}
// 0x7a9008, 0x7a8d22, 0x7a9072, 0x7a8f34
template <class Base> void tTriangleGable<Base>::AddTileFacingYPositive()
{
    AddTileCorners(kTileCorners<Base>.yPositive);
}

// 0x7a9754, 0x7a97e7, 0x7a987c, 0x7a9910
template <class Base> int32_t tTriangleGable<Base>::CountRidgeCorners()
{
    const float ridge = Span();
    int32_t count = 0;
    for (int i = 0; i < 3; ++i) {
        if (this->HeightAt(Base::kCorners[i]) >= ridge) {
            this->mCornerFlags[i][kOnRidge] = true;
            ++count;
        }
    }
    return count;
}

// 0x7a7906 (even first), 0x7a7a63
template <class Base> float tTriangleGable<Base>::Span()
{
    const uint32_t halfRows = this->mRows / 2;
    const uint32_t halfColumns = this->mColumns / 2;
    return FromUnsigned(this->mSpansLargerHalf ? std::max(halfRows, halfColumns) : std::min(halfRows, halfColumns));
}

// 0x7a795e
template <class Base> float tTriangleHalfGable<Base>::Span()
{
    return FromUnsigned(std::min(this->mColumns - 1, this->mRows - 1));
}

// ---- the hipped triangles ----

// 0x7a52d8
template <class Base> void tTriangleHipped<Base>::ChooseTile()
{
    switch (CountHipCorners()) {
    case 2: return ChooseTwoHipsTile();
    case 1: return ChooseOneHipTile();
    default: return tTriangleGable<Base>::ChooseTile();
    }
}

template <class Base> template <class OnLine> int32_t tTriangleHipped<Base>::FlagHipCorners(OnLine onLine)
{
    int32_t count = 0;
    for (int i = 0; i < 3; ++i) {
        if (onLine(this->mColumn + Base::kCorners[i].dx, this->mRow + Base::kCorners[i].dy)) {
            this->mCornerFlags[i][kOnHip] = true;
            ++count;
        }
    }
    return count;
}

// 0x7a917a, 0x7a9318, 0x7a94b4, 0x7a9650
template <class Base> int32_t tTriangleHipped<Base>::CountHipCorners()
{
    return FlagHipCorners([this](uint32_t x, uint32_t y) { return OnHipLine(x, y, this->mColumns, this->mRows); });
}

// 0x7a99a4, 0x7a9a23, 0x7a9aa5, 0x7a9b29
template <class Base> void tTriangleHipped<Base>::ChooseOneHipTile()
{
    const int32_t ridgeCorners = this->CountRidgeCorners();
    if (ridgeCorners == 3) {
        this->mTexCoord = kRidgeTile;
        return;
    }
    this->mTexCoord = ridgeCorners != 0 ? kHipAtRidgeTile : kHipTile;

    const tHipTraits &traits = kHipTraits<Base>;
    if (NormalLeansNegY(this->mTileNormal)) this->mMirrored = traits.yNegative.Holds(this->mCornerFlags);
    else if (NormalLeansNegX(this->mTileNormal)) this->mMirrored = traits.xNegative.Holds(this->mCornerFlags);
    else if (NormalLeansPosX(this->mTileNormal)) this->mMirrored = traits.xPositive.Holds(this->mCornerFlags);
    else if (NormalLeansPosY(this->mTileNormal)) this->mMirrored = traits.yPositive.Holds(this->mCornerFlags);
}

// 0x7a9b9f, 0x7a9bd4, 0x7a9c09, 0x7a9c3e
template <class Base> void tTriangleHipped<Base>::ChooseTwoHipsTile()
{
    if (this->CountRidgeCorners() == 3) {
        this->mTexCoord = kRidgeTile;
        return;
    }
    this->mTexCoord = kHipTraits<Base>.takesFacingTile(this->mTileNormal) ? kTwoHipsFacingTile : kTwoHipsTile;
    this->mMirrored = false;
}

// 0x7a79a8
template <class Base> float tTriangleHalfHipped<Base>::Span()
{
    const uint32_t halfLength = std::max(this->mRows / 2, this->mColumns / 2);
    const uint32_t depth = std::min(this->mRows - 1, this->mColumns - 1);
    return FromUnsigned(std::min(halfLength, depth));
}

// 0x7a90dc, 0x7a927a, 0x7a9418, 0x7a95b0
template <class Base> int32_t tTriangleHalfHipped<Base>::CountHipCorners()
{
    return this->FlagHipCorners([this](uint32_t x, uint32_t y) {
        return OnHalfHipLine(x, y, this->mColumns, this->mRows, mRisesX, mRisesY);
    });
}

// 0x7a7a32
template <class Base> float tTriangleMansard<Base>::Span()
{
    const int32_t inside = static_cast<int32_t>(std::min(this->mRows / 2, this->mColumns / 2)) - 1;
    return static_cast<float>(std::min(inside, static_cast<int32_t>(kMansardSteps)));
}

// 0x7a91fa, 0x7a9398, 0x7a9532, 0x7a96d2
template <class Base> int32_t tTriangleMansard<Base>::CountHipCorners()
{
    return this->FlagHipCorners(
        [this](uint32_t x, uint32_t y) { return OnMansardHipLine(x, y, this->mColumns, this->mRows); });
}

ROOF_MODULE_FAMILY(template, cBaseEvenTriangleFirst)
ROOF_MODULE_FAMILY(template, cBaseEvenTriangleSecond)
ROOF_MODULE_FAMILY(template, cBaseOddTriangleFirst)
ROOF_MODULE_FAMILY(template, cBaseOddTriangleSecond)

// ---- the hooks' entry points ----

void __fastcall RoofModuleTriangleAdapters::EvenSecondAddPositionIndices(cBaseEvenTriangleSecond *self, void *)
{
    [[msvc::forceinline_calls]] self->cBaseEvenTriangleSecond::AddPositionIndices();
}
void __fastcall RoofModuleTriangleAdapters::OddSecondAddPositionIndices(cBaseOddTriangleSecond *self, void *)
{
    [[msvc::forceinline_calls]] self->cBaseOddTriangleSecond::AddPositionIndices();
}
uint32_t __fastcall RoofModuleTriangleAdapters::MirrorCorner(const cRoofTriangle *, void *, uint32_t corner,
                                                             bool mirrored)
{
    return nTSRoofModule::MirrorCorner(corner, mirrored);
}

} // namespace nTSRoofModule
