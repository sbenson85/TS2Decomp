// The derived roof triangles: the snow, gable, half-gable, hipped, half-hipped and mansard templates, their
// constructors and slots (scenegraph row LT3i part 2; lanes 261116g, 261117f, 261117j, 261126ad, 261210b). See
// src/sg/RoofTriangles.h.
#include "sg/RoofTriangles.h"

#include "sg/RoofFaces.h"
#include "sg/cIndexedMeshBuilder.h"
#include "world/RoofMath.h"

#include <cstring>

// C names for the constructors, for the tests' stand-ins (declared in sg/RoofTriangles.h).
#pragma comment(linker, "/alternatename:_nTSSG_cBaseEvenTriangleFirst_Constructor=??0cBaseEvenTriangleFirst@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cBaseEvenTriangleSecond_Constructor=??0cBaseEvenTriangleSecond@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cBaseOddTriangleFirst_Constructor=??0cBaseOddTriangleFirst@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cBaseOddTriangleSecond_Constructor=??0cBaseOddTriangleSecond@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cSnowEvenTriangleFirst_Constructor=??0?$tTriangleSnow@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cSnowEvenTriangleSecond_Constructor=??0?$tTriangleSnow@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cSnowOddTriangleFirst_Constructor=??0?$tTriangleSnow@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cSnowOddTriangleSecond_Constructor=??0?$tTriangleSnow@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleFirstGable_Constructor=??0?$tTriangleGable@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleSecondGable_Constructor=??0?$tTriangleGable@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleFirstGable_Constructor=??0?$tTriangleGable@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleSecondGable_Constructor=??0?$tTriangleGable@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleFirstHalfGable_Constructor=??0?$tTriangleHalfGable@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleSecondHalfGable_Constructor=??0?$tTriangleHalfGable@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleFirstHalfGable_Constructor=??0?$tTriangleHalfGable@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleSecondHalfGable_Constructor=??0?$tTriangleHalfGable@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleFirstHipped_Constructor=??0?$tTriangleHipped@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleSecondHipped_Constructor=??0?$tTriangleHipped@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleFirstHipped_Constructor=??0?$tTriangleHipped@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleSecondHipped_Constructor=??0?$tTriangleHipped@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleFirstHalfHipped_Constructor=??0?$tTriangleHalfHipped@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIIIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleSecondHalfHipped_Constructor=??0?$tTriangleHalfHipped@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIIIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleFirstHalfHipped_Constructor=??0?$tTriangleHalfHipped@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIIIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleSecondHalfHipped_Constructor=??0?$tTriangleHalfHipped@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIIIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleFirstMansard_Constructor=??0?$tTriangleMansard@VcBaseEvenTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cEvenTriangleSecondMansard_Constructor=??0?$tTriangleMansard@VcBaseEvenTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleFirstMansard_Constructor=??0?$tTriangleMansard@VcBaseOddTriangleFirst@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")
#pragma comment(linker, "/alternatename:_nTSSG_cOddTriangleSecondMansard_Constructor=??0?$tTriangleMansard@VcBaseOddTriangleSecond@nTSSG@@@nTSSG@@QAE@IPAVcIIndexedMeshBuilder@nGZSceneGraph@@HIIHHHPBUtRoofHeightGrid@1@IIPBURoofEdgeRecord@1@I@Z")

namespace nTSSG {

namespace {

using nTSWorld::roof::FromUnsigned;

// The normal's x or y beyond -0.1 or 0.1 picks the facing (the image's two constants).
constexpr float kFacing = 0.1f;

bool Raised(const tTriangleEdge &e) { return (e.flags >> 2 & 1u) != 0; }
int32_t Marked(const tTriangleEdge &e) { return static_cast<int32_t>(e.flags & 1u); }
bool Hip(const tTriangleEdge &e) { return (e.flags >> 1 & 1u) != 0; }

bool Leans(tLean lean, const float *normal)
{
    switch (lean) {
    case tLean::kNegX: return NormalLeansNegX(normal);
    case tLean::kNegY: return NormalLeansNegY(normal);
    case tLean::kPosX: return NormalLeansPosX(normal);
    default: return NormalLeansPosY(normal);
    }
}

} // namespace

// ---- the per-class tables ----

// clang-format off
template <> struct tGableTraitsOf<cBaseEvenTriangleFirst> {
    static constexpr tGableTraits k = {
        {0, 9, 0x5a}, true,
        {{tGablePick::kSingle, 1, 0, 1, 0}, {tGablePick::kPair, 0, 1, 0, 2},
         {tGablePick::kPair, 1, 0, 1, 2}, {tGablePick::kSingle, 0, 1, 0, 0}},
        {{0xb, 0, 0xa}, {0, 0xb, 1}, {0xa, 1, 0}, {1, 0xa, 0xb}},
        {0, 1}};
};
template <> struct tGableTraitsOf<cBaseEvenTriangleSecond> {
    static constexpr tGableTraits k = {
        {9, 0x63, 0x5a}, true,
        {{tGablePick::kPair, 2, 1, 1, 2}, {tGablePick::kSingle, 0, 0, 1, 0},
         {tGablePick::kSingle, 2, 1, 0, 0}, {tGablePick::kPair, 0, 0, 0, 1}},
        {{0xb, 1, 0}, {0, 0xa, 0xb}, {0xa, 0xb, 1}, {1, 0, 0xa}},
        {0, 2}};
};
template <> struct tGableTraitsOf<cBaseOddTriangleFirst> {
    static constexpr tGableTraits k = {
        {0, 0x63, 0x5a}, false,
        {{tGablePick::kSingle, 1, 1, 0, 0}, {tGablePick::kPair, 2, 0, 0, 2},
         {tGablePick::kSingle, 2, 0, 1, 0}, {tGablePick::kPair, 1, 1, 0, 1}},
        {{0xb, 1, 0xa}, {0, 0xa, 1}, {0xa, 0xb, 0}, {1, 0, 0xb}},
        {1, 2}};
};
template <> struct tGableTraitsOf<cBaseOddTriangleSecond> {
    static constexpr tGableTraits k = {
        {0, 9, 0x63}, false,
        {{tGablePick::kPair, 0, 0, 0, 1}, {tGablePick::kSingle, 2, 1, 0, 0},
         {tGablePick::kPair, 2, 1, 1, 2}, {tGablePick::kSingle, 0, 0, 1, 0}},
        {{1, 0, 0xa}, {0xa, 0xb, 1}, {0xb, 1, 0}, {0, 0xa, 0xb}},
        {0, 2}};
};

// The hipped triangles' (slot 18: form, hip, a, b, edge, byte; slot 19: lean, ridge, edge, a, b).
constexpr uint8_t kNoHip = tHipPick::kNoHip;
template <> struct tHippedTraitsOf<cBaseEvenTriangleFirst> {
    static constexpr tHippedTraits k = {
        {{tHipPick::kHip, 1, 0, 0, 0, 1}, {tHipPick::kPair, kNoHip, 0, 2, 0, 0},
         {tHipPick::kHip, 0, 0, 0, 1, 0}, {tHipPick::kPair, kNoHip, 1, 2, 1, 1}},
        {{tLean::kNegX, true, 0, 0, 2}, {tLean::kPosY, false, 1, 1, 2}}};
};
template <> struct tHippedTraitsOf<cBaseEvenTriangleSecond> {
    static constexpr tHippedTraits k = {
        {{tHipPick::kPair, kNoHip, 0, 1, 0, 1}, {tHipPick::kHip, kNoHip, 0, 0, 0, 0},
         {tHipPick::kPair, kNoHip, 1, 2, 2, 0}, {tHipPick::kHip, 0, 0, 0, 2, 1}},
        {{tLean::kNegY, false, 0, 0, 1}, {tLean::kPosX, true, 2, 1, 2}}};
};
template <> struct tHippedTraitsOf<cBaseOddTriangleFirst> {
    static constexpr tHippedTraits k = {
        {{tHipPick::kPair, kNoHip, 0, 1, 1, 0}, {tHipPick::kPair, kNoHip, 0, 2, 2, 1},
         {tHipPick::kHipEither, 2, 0, 0, 1, 1}, {tHipPick::kHip, 1, 0, 0, 2, 0}},
        {{tLean::kNegY, true, 1, 0, 1}, {tLean::kNegX, false, 2, 0, 2}}};
};
template <> struct tHippedTraitsOf<cBaseOddTriangleSecond> {
    static constexpr tHippedTraits k = {
        {{tHipPick::kHip, kNoHip, 0, 0, 0, 0}, {tHipPick::kHip, 0, 0, 0, 2, 1},
         {tHipPick::kPair, kNoHip, 0, 1, 0, 1}, {tHipPick::kPair, kNoHip, 1, 2, 2, 0}},
        {{tLean::kPosX, false, 0, 0, 1}, {tLean::kPosY, true, 2, 1, 2}}};
};
// clang-format on

// ---- cRoofTriangle's shared slot bodies ----

float cRoofTriangle::GableSpan() const
{
    const float columns = FromUnsigned(mColumns >> 1);
    const float rows = FromUnsigned(mRows >> 1);
    return columns < rows ? columns : rows;
}

float cRoofTriangle::HalfGableSpan() const
{
    const float columns = FromUnsigned(mColumns - 1u);
    const float rows = FromUnsigned(mRows - 1u);
    return columns < rows ? columns : rows;
}

float cRoofTriangle::HalfHippedSpan() const
{
    const float rows = FromUnsigned(mRows >> 1);
    const float columns = FromUnsigned(mColumns >> 1);
    const float larger = rows <= columns ? columns : rows;
    const float span = HalfGableSpan();
    return span <= larger ? span : larger;
}

float cRoofTriangle::MansardSpan() const
{
    const uint32_t rows = mRows >> 1;
    const uint32_t columns = mColumns >> 1;
    const float n = static_cast<float>(static_cast<int32_t>((rows < columns ? rows : columns) - 1u));
    return n <= 6.0f ? n : 6.0f;
}

uint32_t cRoofTriangle::MirrorCorner(uint32_t corner, uint8_t mirrored) const
{
    if (!mirrored) return corner;
    switch (corner) {
    case 0: return 1;
    case 0xa: return 0xb;
    case 0xb: return 0xa;
    default: return 0;
    }
}

// ---- the snow triangles (lane 261117j) ----

template <class Base>
tTriangleSnow<Base>::tTriangleSnow(ROOF_TRIANGLE_CTOR_ARGS)
    : Base(id, owner, flipped, xs, ys, column, row, firstVertex, heights)
{
}

template <class Base> void tTriangleSnow<Base>::AddNormalIndices() { this->AddCornerNormals(Base::kCorners); }

// ---- the gables ----

// The gable fields in the original's order: the byte, the word, mTexCoord, the cleared bytes, the records cleared
// (each its half-word, then its word), the count, the records copied, the normal copied.
template <class Base>
tTriangleGable<Base>::tTriangleGable(ROOF_GABLE_CTOR_ARGS)
    : Base(id, owner, flipped, xs, ys, column, row, firstVertex, heights)
{
    this->mMirrored = static_cast<uint8_t>(mirrored);
    this->mUnidentified3c = unidentified3c;
    this->mTexCoord = 0x3c;
    this->mCleared[0] = 0;
    this->mCleared[1] = 0;
    this->mCleared[2] = 0;
    for (tTriangleEdge &e : this->mEdges) {
        e.half = 0;
        e.flags = 0;
    }
    this->mCount = count;
    if (edges) std::memcpy(this->mEdges, edges, sizeof this->mEdges);
    std::memcpy(this->mNormalCopy, this->mNormal, sizeof this->mNormalCopy);
}

template <class Base> void tTriangleGable<Base>::AddTexCoordIndices()
{
    const tGableTraits &t = tGableTraitsOf<Base>::k;
    if (this->mFlipped == 1) {
        for (uint32_t coord : t.flippedCoords) this->mOwner->AddTexCoordIndex(coord, 0);
        return;
    }
    ChooseTexCoord();
    const float x = this->mNormalCopy[0];
    const float y = this->mNormalCopy[1];
    if (x < -kFacing)
        AddCornersXNegative();
    else if (x > kFacing)
        AddCornersXPositive();
    else if (y < -kFacing)
        AddCornersYNegative();
    else if (y > kFacing)
        AddCornersYPositive();
    else
        for (int i = 0; i < 3; ++i) this->mOwner->AddTexCoordIndex(t.fixedTexCoord ? 0x3cu : this->mTexCoord, 0);
}

template <class Base> void tTriangleGable<Base>::SetNormalCopy(float x, float y, float z)
{
    this->mNormalCopy[0] = x;
    this->mNormalCopy[1] = y;
    this->mNormalCopy[2] = z;
}

template <class Base> void tTriangleGable<Base>::ChooseTexCoord()
{
    const int32_t marked = CountMarked();
    const int32_t raised = CountRaised();
    const uint8_t both = PairRaised();
    if (marked != 0) {
        this->mMirrored = 0;
        this->mTexCoord = 4;
    } else {
        this->mTexCoord = 0x3c;
    }
    if (static_cast<uint32_t>(raised) - 1u > 1u) return;
    const float x = this->mNormal[0];
    const float y = this->mNormal[1];
    if (x < -kFacing)
        PickXNegative(marked, raised, both);
    else if (x > kFacing)
        PickXPositive(marked, raised, both);
    else if (y < -kFacing)
        PickYNegative(marked, raised, both);
    else if (y > kFacing)
        PickYPositive(marked, raised, both);
}

template <class Base>
void tTriangleGable<Base>::Pick(int32_t marked, int32_t raised, uint8_t both, const tGablePick &p)
{
    const tTriangleEdge *e = this->mEdges;
    if (p.form == tGablePick::kPair) {
        if (raised == 1) {
            if (this->mCount == 1 && Raised(e[p.edge])) {
                this->mMirrored = p.byte;
                this->mTexCoord = marked == 1 ? 0x1a : 0x14;
            }
        } else if (raised == 2) {
            if (Raised(e[p.other]) && Raised(e[p.last])) {
                this->mMirrored = 0;
                this->mTexCoord = marked == 1 ? 6 : 0x2e;
            }
        }
    } else if (both != 0) {
        this->mMirrored = p.byte;
        this->mTexCoord = marked == 2 ? 0x2a : 0x16;
    } else if (raised != 2) {
        if (this->mCount == 2 && Raised(e[p.edge])) {
            this->mMirrored = 0;
            this->mTexCoord = marked == 2 ? 6 : 0x2e;
        } else if (Raised(e[p.edge])) {
            this->mMirrored = p.other;
            this->mTexCoord = marked == 2 ? 0x1a : 0x14;
        }
    }
}

template <class Base> void tTriangleGable<Base>::PickXPositive(int32_t marked, int32_t raised, uint8_t both)
{
    Pick(marked, raised, both, tGableTraitsOf<Base>::k.picks[0]);
}
template <class Base> void tTriangleGable<Base>::PickXNegative(int32_t marked, int32_t raised, uint8_t both)
{
    Pick(marked, raised, both, tGableTraitsOf<Base>::k.picks[1]);
}
template <class Base> void tTriangleGable<Base>::PickYPositive(int32_t marked, int32_t raised, uint8_t both)
{
    Pick(marked, raised, both, tGableTraitsOf<Base>::k.picks[2]);
}
template <class Base> void tTriangleGable<Base>::PickYNegative(int32_t marked, int32_t raised, uint8_t both)
{
    Pick(marked, raised, both, tGableTraitsOf<Base>::k.picks[3]);
}

template <class Base> void tTriangleGable<Base>::AddCorners(const uint8_t (&corners)[3])
{
    for (uint8_t corner : corners)
        this->mOwner->AddTexCoordIndex(this->MirrorCorner(corner, this->mMirrored) + this->mTexCoord, 0);
}

template <class Base> void tTriangleGable<Base>::AddCornersXNegative() { AddCorners(tGableTraitsOf<Base>::k.corners[0]); }
template <class Base> void tTriangleGable<Base>::AddCornersXPositive() { AddCorners(tGableTraitsOf<Base>::k.corners[1]); }
template <class Base> void tTriangleGable<Base>::AddCornersYNegative() { AddCorners(tGableTraitsOf<Base>::k.corners[2]); }
template <class Base> void tTriangleGable<Base>::AddCornersYPositive() { AddCorners(tGableTraitsOf<Base>::k.corners[3]); }

template <class Base> int32_t tTriangleGable<Base>::CountMarked()
{
    Span(); // unused, but the original makes the call
    const tTriangleEdge *e = this->mEdges;
    return Marked(e[0]) + Marked(e[1]) + Marked(e[2]);
}

template <class Base> int32_t tTriangleGable<Base>::CountRaised()
{
    const tTriangleEdge *e = this->mEdges;
    return static_cast<int32_t>(Raised(e[0])) + static_cast<int32_t>(Raised(e[1])) + static_cast<int32_t>(Raised(e[2]));
}

template <class Base> bool tTriangleGable<Base>::PairRaised()
{
    const tGableTraits &t = tGableTraitsOf<Base>::k;
    return Raised(this->mEdges[t.pair[0]]) && Raised(this->mEdges[t.pair[1]]);
}

template <class Base> float tTriangleGable<Base>::Span() { return this->GableSpan(); }

// ---- the half gables ----

template <class Base>
tTriangleHalfGable<Base>::tTriangleHalfGable(ROOF_GABLE_CTOR_ARGS)
    : tTriangleGable<Base>(id, owner, flipped, xs, ys, column, row, firstVertex, heights, unidentified3c, mirrored,
                           edges, count)
{
}

template <class Base> float tTriangleHalfGable<Base>::Span() { return this->HalfGableSpan(); }

// ---- the hipped triangles (lanes 261117f, 261126ad) ----

template <class Base>
tTriangleHipped<Base>::tTriangleHipped(ROOF_GABLE_CTOR_ARGS)
    : tTriangleGable<Base>(id, owner, flipped, xs, ys, column, row, firstVertex, heights, unidentified3c, mirrored,
                           edges, count)
{
}

template <class Base> void tTriangleHipped<Base>::ChooseTexCoord()
{
    switch (CountHips()) {
    case 2: return ChooseTwoHips();
    case 1: return ChooseOneHip();
    default: return tTriangleGable<Base>::ChooseTexCoord();
    }
}

template <class Base> int32_t tTriangleHipped<Base>::CountHips()
{
    const tTriangleEdge *e = this->mEdges;
    return static_cast<int32_t>(Hip(e[0])) + static_cast<int32_t>(Hip(e[1])) + static_cast<int32_t>(Hip(e[2]));
}

template <class Base> void tTriangleHipped<Base>::ChooseOneHip()
{
    const int32_t marked = this->CountMarked();
    const int32_t raised = this->CountRaised();
    const uint8_t both = this->PairRaised();
    this->mTexCoord = marked ? 0x42 : 2;
    static constexpr tLean kOrder[4] = {tLean::kNegY, tLean::kNegX, tLean::kPosX, tLean::kPosY};
    for (int k = 0; k < 4; ++k) {
        if (Leans(kOrder[k], this->mNormalCopy)) return PickOne(marked, raised, both, tHippedTraitsOf<Base>::k.one[k]);
    }
}

template <class Base>
void tTriangleHipped<Base>::PickOne(int32_t marked, int32_t raised, uint8_t both, const tHipPick &p)
{
    const tTriangleEdge *e = this->mEdges;
    const uint32_t two = marked ? 0x56 : 0x18;
    const uint32_t one = marked ? 0x40 : 0x3e;
    if (p.form == tHipPick::kPair) {
        if (raised == 2) {
            if (Raised(e[p.a]) && Raised(e[p.b])) {
                this->mMirrored = p.byte;
                this->mTexCoord = two;
                return;
            }
        } else if (raised == 1 && this->mCount == 1 && Raised(e[p.edge])) {
            this->mTexCoord = one;
        }
        this->mMirrored = p.byte;
        return;
    }
    if (p.hip != tHipPick::kNoHip && !Hip(e[p.hip])) {
        if (p.form == tHipPick::kHipEither && raised == 1 && this->mCount == 1 &&
            (Raised(e[p.edge]) || Raised(e[p.hip]))) {
            this->mTexCoord = one;
            return;
        }
        this->mMirrored = !p.byte;
        return;
    }
    if (both) {
        this->mTexCoord = marked ? 0x2a : 0x28;
        this->mMirrored = p.byte;
        return;
    }
    if (raised == 1 && Raised(e[p.edge])) {
        if (this->mCount == 2) {
            this->mTexCoord = two;
        } else if (this->mCount == 1) {
            this->mTexCoord = one;
        }
    }
    this->mMirrored = p.byte;
}

template <class Base> void tTriangleHipped<Base>::ChooseTwoHips()
{
    this->CountMarked(); // unused, but the original makes the call
    const int32_t raised = this->CountRaised();
    this->mTexCoord = 0;
    const tTriangleEdge *e = this->mEdges;
    for (const tHipTest &t : tHippedTraitsOf<Base>::k.two) {
        if (!Leans(t.lean, this->mNormalCopy)) continue;
        if (t.ridge) {
            if (raised == 1) {
                if (Raised(e[t.edge])) {
                    this->mMirrored = 0;
                    this->mTexCoord = 8;
                    return;
                }
            } else if (raised == 2 && Raised(e[t.a]) && Raised(e[t.b])) {
                this->mTexCoord = 0x2c;
                this->mMirrored = 1;
                return;
            }
            this->mTexCoord = 0x52;
            this->mMirrored = 0;
        } else if (raised == 2) {
            if (Raised(e[t.a]) && Raised(e[t.b])) {
                this->mTexCoord = 0x2c;
                this->mMirrored = 0;
            }
        } else if (raised == 1 && Raised(e[t.edge])) {
            this->mMirrored = 1;
            this->mTexCoord = 8;
        }
        return;
    }
}

// ---- the half hipped and mansard triangles ----

template <class Base>
tTriangleHalfHipped<Base>::tTriangleHalfHipped(ROOF_HALF_HIPPED_CTOR_ARGS)
    : tTriangleHipped<Base>(id, owner, flipped, xs, ys, column, row, firstVertex, heights, unidentified3c, mirrored,
                            edges, count),
      mRisesX(static_cast<uint8_t>(risesX)), mRisesY(static_cast<uint8_t>(risesY))
{
}

template <class Base> float tTriangleHalfHipped<Base>::Span() { return this->HalfHippedSpan(); }

template <class Base>
tTriangleMansard<Base>::tTriangleMansard(ROOF_GABLE_CTOR_ARGS)
    : tTriangleHipped<Base>(id, owner, flipped, xs, ys, column, row, firstVertex, heights, unidentified3c, mirrored,
                            edges, count)
{
}

template <class Base> float tTriangleMansard<Base>::Span() { return this->MansardSpan(); }

#define ROOF_TRIANGLE_INSTANTIATE(Base)                                                                                \
    template class tTriangleSnow<Base>;                                                                                \
    template class tTriangleGable<Base>;                                                                               \
    template class tTriangleHalfGable<Base>;                                                                           \
    template class tTriangleHipped<Base>;                                                                              \
    template class tTriangleHalfHipped<Base>;                                                                          \
    template class tTriangleMansard<Base>;
ROOF_TRIANGLE_FAMILY(ROOF_TRIANGLE_INSTANTIATE)
#undef ROOF_TRIANGLE_INSTANTIATE

} // namespace nTSSG
