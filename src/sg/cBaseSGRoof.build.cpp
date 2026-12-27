// nTSSG::cBaseSGRoof's builders (src/sg/cBaseSGRoof.h; lane 261116d, row LT3d of docs/subsystems/scenegraph.md): slot 12
// the grid roof's edge sides, slot 13 the diagonal roof's; and RoofEdgeLine::IsOnLine (0x18eb90), a helper of slot 12's
// inner-ring test 0x3edd90. Built for speed (/O2), as the original; the floats in the image's SSE operand order
// (world/RoofMath.h).
#include "sg/cBaseSGRoof.h"
#include "sg/RoofCover.h"
#include "sg/RoofGlobals.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "misc/ClassesRound3.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "world/RoofMath.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstring>
#include "ifaces/cIIndexedMeshBuilder.h"
#include "ifaces/tRoofObject.h"

namespace nTSSG {

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::cIWorldDB;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::FromUnsigned;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

constexpr float kHalf = 0.5f; // 0xd9c694

// nTSSG::IsRoofPointCovered (0x3ed460, sg/RoofCover.h) for the roof object's id and level.
bool PointCovered(const tRoofObject *roof, const float *point)
{
    float height; // written only when not covered; never read here
    return IsRoofPointCovered(roof->mRoofId, point, int32_t(roof->mLevel), &height, 0);
}

// One side's quad: the four position indices in order, the side's normal index four times, the texture coordinate
// indices 0, 1, 9, 8 (set 0), between slots 28 and 29.
void AddQuad(cIIndexedMeshBuilder *mesh, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t normal)
{
    // receiver (every call below): nGZSceneGraph::cIIndexedMeshBuilder (the mesh handed in), through its own vtable.
    As<ifaces::cIIndexedMeshBuilder>(mesh)->MarkUnknown();
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddPositionIndex(a);
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddPositionIndex(b);
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddPositionIndex(c);
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddPositionIndex(d);
    for (int i = 0; i < 4; ++i) As<ifaces::cIIndexedMeshBuilder>(mesh)->AddNormalIndex(normal);
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddTexCoordIndex(0u, 0u);
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddTexCoordIndex(1u, 0u);
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddTexCoordIndex(9u, 0u);
    As<ifaces::cIIndexedMeshBuilder>(mesh)->AddTexCoordIndex(8u, 0u);
    As<ifaces::cIIndexedMeshBuilder>(mesh)->CommitGroup();
}

// A grid edge's midpoint: (m + p) + p, halved, per coordinate (sides 1 and 2, the matrix word first).
float MidpointMatrixFirst(float m, float p) { return MulS(AddS(AddS(m, p), p), kHalf); }
// The same, the point first: (p + m) + p, halved (sides 3 and 4).
float MidpointPointFirst(float p, float m) { return MulS(AddS(AddS(p, m), p), kHalf); }

// Slot 12's pieces. The grid is xs by ys vertices (the roof object's counts), half a tile apart, from the roof's
// lower corner (tRoofObject::GetMinX / GetMinY, the eaves included, read again for every edge). The original's
// loops are do-whiles behind the same test as their condition; plain for loops do the same.

constexpr float kInnerEdge = 3.5f;    // 0xdc1f4c: the inner ring's near line, vertex 7 (half-tile steps)
constexpr int32_t kInnerRoofType = 6; // tRoofObject::mType of the roofs with an inner ring of edges
constexpr int32_t kInnerFirst = 7;    // the inner ring's first edge
constexpr int32_t kInnerMargin = 8;   // its far line, 8 vertices short of the far side

struct EdgeBuild {
    cIIndexedMeshBuilder *mesh;
    const tRoofObject *roof;
    uint32_t ringOffset;
    uint32_t positionBase;
    uint32_t xs;
    uint32_t ys;
};

// step / 2 + start: a grid line's coordinate.
float GridLine(float step, float start) { return AddS(MulS(step, kHalf), start); }
// ((v + 1/2) + v) / 2: the middle of the edge from v to v + 1/2, as the original rounds it.
float EdgeMiddle(float v) { return MulS(AddS(AddS(v, kHalf), v), kHalf); }
// (v + v) / 2: the coordinate the edge runs along.
float EdgeLine(float v) { return MulS(AddS(v, v), kHalf); }

// nTSSG::IsRoofEdgeCovered (0x3ecf00, sg/RoofCover.h) for the roof object's id and level, the fifth word 0.
bool EdgeCovered(const tRoofObject *roof, const float *point)
{
    float height; // written by the callee, never read here
    return IsRoofEdgeCovered(roof->mRoofId, point, int32_t(roof->mLevel), &height, 0);
}

// The inner ring's edges: 0x3ecf00 first, then nTSSG::IsRoofInnerEdgeOnOtherRoof (0x3edd90) only when that says no.
bool InnerEdgeCovered(const tRoofObject *roof, const float *point)
{
    return EdgeCovered(roof, point) || IsRoofInnerEdgeOnOtherRoof(roof->mRoofId, point, int32_t(roof->mLevel));
}

// Side 1: the low-x edge, along y (rows 0 .. ys-2).
void AddLowXSide(const EdgeBuild &b, uint32_t normal)
{
    const uint32_t rows = b.ys - 1;
    for (uint32_t i = 0; i < rows; ++i) {
        const float point[2] = {EdgeLine(b.roof->GetMinX()), EdgeMiddle(GridLine(FromUnsigned(i), b.roof->GetMinY()))};
        if (EdgeCovered(b.roof, point)) continue;
        const uint32_t here = b.positionBase + i * b.xs;
        const uint32_t next = here + b.xs;
        AddQuad(b.mesh, here, next, next + b.ringOffset, next + (b.ringOffset - b.xs), normal);
    }
}

// Side 1's inner ring (roof type 6): the line x = xs - 8, along y (rows 7 .. ys-9).
void AddInnerLowXSide(const EdgeBuild &b, uint32_t normal)
{
    const int32_t column = int32_t(b.xs) - kInnerMargin;
    const int32_t end = int32_t(b.ys) - kInnerMargin;
    const float offset = MulS(float(column), kHalf);
    for (int32_t k = kInnerFirst; k < end; ++k) {
        const float point[2] = {EdgeLine(AddS(offset, b.roof->GetMinX())),
                                EdgeMiddle(GridLine(float(k), b.roof->GetMinY()))};
        if (InnerEdgeCovered(b.roof, point)) continue;
        const uint32_t here = uint32_t(column) + uint32_t(k) * b.xs + b.positionBase;
        const uint32_t next = here + b.xs;
        AddQuad(b.mesh, here, next, next + b.ringOffset, next + (b.ringOffset - b.xs), normal);
    }
}

// Side 2: the low-y edge, along x (columns 0 .. xs-2).
void AddLowYSide(const EdgeBuild &b, uint32_t normal)
{
    const uint32_t columns = b.xs - 1;
    for (uint32_t j = 0; j < columns; ++j) {
        const float point[2] = {EdgeMiddle(GridLine(FromUnsigned(j), b.roof->GetMinX())), EdgeLine(b.roof->GetMinY())};
        if (EdgeCovered(b.roof, point)) continue;
        const uint32_t ring = b.positionBase + b.ringOffset + j;
        AddQuad(b.mesh, b.positionBase + j, ring, ring + 1, ring + (1 - b.ringOffset), normal);
    }
}

// Side 2's inner ring: the line y = ys - 8, along x (columns 7 .. xs-9).
void AddInnerLowYSide(const EdgeBuild &b, uint32_t normal)
{
    const int32_t row = int32_t(b.ys) - kInnerMargin;
    const int32_t end = int32_t(b.xs) - kInnerMargin;
    const float offset = MulS(float(row), kHalf);
    for (int32_t k = kInnerFirst; k < end; ++k) {
        const float point[2] = {EdgeMiddle(GridLine(float(k), b.roof->GetMinX())),
                                EdgeLine(AddS(b.roof->GetMinY(), offset))};
        if (InnerEdgeCovered(b.roof, point)) continue;
        const uint32_t edge = uint32_t(k) + uint32_t(row) * b.xs;
        const uint32_t ring = edge + b.ringOffset + b.positionBase;
        AddQuad(b.mesh, b.positionBase + edge, ring, ring + 1, b.positionBase + edge + 1, normal);
    }
}

// Side 3: the high-x edge, along y.
void AddHighXSide(const EdgeBuild &b, uint32_t normal)
{
    const uint32_t rows = b.ys - 1;
    const float offset = MulS(FromUnsigned(b.xs - 1), kHalf);
    for (uint32_t i = 0; i < rows; ++i) {
        const float point[2] = {EdgeLine(AddS(b.roof->GetMinX(), offset)),
                                EdgeMiddle(GridLine(FromUnsigned(i), b.roof->GetMinY()))};
        if (EdgeCovered(b.roof, point)) continue;
        const uint32_t here = b.xs + b.positionBase - 1 + i * b.xs;
        AddQuad(b.mesh, here, here + b.ringOffset, here + b.xs + b.ringOffset, here + b.xs, normal);
    }
}

// Side 3's inner ring: the line x = 7, along y (rows 7 .. ys-9).
void AddInnerHighXSide(const EdgeBuild &b, uint32_t normal)
{
    const int32_t end = int32_t(b.ys) - kInnerMargin;
    for (int32_t k = kInnerFirst; k < end; ++k) {
        const float point[2] = {EdgeLine(AddS(b.roof->GetMinX(), kInnerEdge)),
                                EdgeMiddle(GridLine(float(k), b.roof->GetMinY()))};
        if (InnerEdgeCovered(b.roof, point)) continue;
        const uint32_t here = b.positionBase + uint32_t(kInnerFirst) + uint32_t(k) * b.xs;
        const uint32_t ring = here + b.ringOffset;
        AddQuad(b.mesh, here, ring, ring + b.xs, ring + (b.xs - b.ringOffset), normal);
    }
}

// Side 4: the high-y edge, along x.
void AddHighYSide(const EdgeBuild &b, uint32_t normal)
{
    const uint32_t columns = b.xs - 1;
    const uint32_t rows = b.ys - 1;
    const float offset = MulS(FromUnsigned(rows), kHalf);
    for (uint32_t j = 0; j < columns; ++j) {
        const float point[2] = {EdgeMiddle(GridLine(FromUnsigned(j), b.roof->GetMinX())),
                                EdgeLine(AddS(b.roof->GetMinY(), offset))};
        if (EdgeCovered(b.roof, point)) continue;
        const uint32_t edge = rows * b.xs + j;
        const uint32_t ring = b.ringOffset + edge + b.positionBase;
        AddQuad(b.mesh, b.positionBase + edge, b.positionBase + edge + 1, ring + 1, ring, normal);
    }
}

// Side 4's inner ring: the line y = 7, along x (columns 7 .. xs-9).
void AddInnerHighYSide(const EdgeBuild &b, uint32_t normal)
{
    const int32_t end = int32_t(b.xs) - kInnerMargin;
    for (int32_t k = kInnerFirst; k < end; ++k) {
        const float point[2] = {EdgeMiddle(GridLine(float(k), b.roof->GetMinX())),
                                EdgeLine(AddS(b.roof->GetMinY(), kInnerEdge))};
        if (InnerEdgeCovered(b.roof, point)) continue;
        const uint32_t edge = b.xs * uint32_t(kInnerFirst) + uint32_t(k);
        const uint32_t ring = b.ringOffset + edge + b.positionBase;
        AddQuad(b.mesh, b.positionBase + edge, b.positionBase + edge + 1, ring + 1, ring, normal);
    }
}

} // namespace

void cBaseSGRoof::AddDiagonalEdgeFaces(cIIndexedMeshBuilder *mesh, uint32_t ringOffset, uint32_t normalIndex,
                                       uint32_t positionBase, const float *origin)
{
    // receiver: nTSSG::cBaseSGRoof (this, through the subclass's own vtable): slot 18 its roof object.
    const tRoofObject *roof = GetRoofObject();
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(roof)->XVertexCount()); // receiver: nTSWorld::tRoofObject (its own vtable)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(roof)->YVertexCount()); // receiver: nTSWorld::tRoofObject

    struct Ref : ScopedRef {
        ~Ref() { ReleaseObject(); }
    } world;
    AcquireWorldDBRef(&world);
    // ORIGINAL-BUG: 0x3e9d8d asks the world database for its roof manager without a null test (a failed lookup leaves the
    // reference null).
    // receiver: nTSWorld::cIWorldDB (the framework's world database service): slot 36, the answer unused.
    static_cast<cIWorldDB *>(world.mObject)->GetRoofs();

    const uint32_t rows = ys - 1;
    const uint32_t columns = xs - 1;

    // Side 1: along the grid's second axis (m2, m3) from the origin.
    for (uint32_t i = 0; i < rows; ++i) {
        const float *m = roofdata::kDiagonalStep;
        const float m2 = m[2];
        const float m3 = m[3];
        const float f = FromUnsigned(i);
        const float y = AddS(MulS(f, m3), origin[1]);
        const float x = AddS(MulS(f, m2), origin[0]);
        const float point[2] = {MidpointMatrixFirst(m2, x), MidpointMatrixFirst(m3, y)};
        if (PointCovered(roof, point)) continue;
        const uint32_t here = positionBase + i * xs;
        const uint32_t next = here + xs;
        AddQuad(mesh, here, next, next + ringOffset, next + (ringOffset - xs), normalIndex);
    }
    ++normalIndex;

    // Side 2: along the first axis (m0, m1) from the origin.
    for (uint32_t j = 0; j < columns; ++j) {
        const float *m = roofdata::kDiagonalStep;
        const float m0 = m[0];
        const float m1 = m[1];
        const float f = FromUnsigned(j);
        const float y = AddS(MulS(f, m1), origin[1]);
        const float x = AddS(MulS(f, m0), origin[0]);
        const float point[2] = {MidpointMatrixFirst(m0, x), MidpointMatrixFirst(m1, y)};
        if (PointCovered(roof, point)) continue;
        const uint32_t ring = positionBase + ringOffset + j;
        AddQuad(mesh, positionBase + j, ring, ring + 1, ring + (1 - ringOffset), normalIndex);
    }
    ++normalIndex;

    // Side 3: along the second axis from the far end of the first.
    if (rows != 0) {
        const float far = FromUnsigned(columns);
        for (uint32_t k = 0; k < rows; ++k) {
            const float *m = roofdata::kDiagonalStep;
            const float f = FromUnsigned(k);
            const float y = AddS(AddS(MulS(far, m[1]), origin[1]), MulS(f, m[3]));
            const float x = AddS(AddS(MulS(far, m[0]), origin[0]), MulS(f, m[2]));
            const float point[2] = {MidpointPointFirst(x, m[2]), MidpointPointFirst(y, m[3])};
            if (PointCovered(roof, point)) continue;
            const uint32_t here = positionBase - 1 + xs + k * xs;
            AddQuad(mesh, here, here + ringOffset, here + (ringOffset + xs), here + xs, normalIndex);
        }
    }
    ++normalIndex;

    // Side 4: along the first axis from the far end of the second.
    if (columns != 0) {
        const float far = FromUnsigned(rows);
        for (uint32_t c = 0; c < columns; ++c) {
            const float *m = roofdata::kDiagonalStep;
            const float f = FromUnsigned(c);
            const float x = AddS(AddS(MulS(f, m[0]), origin[0]), MulS(far, m[2]));
            const float y = AddS(AddS(MulS(f, m[1]), origin[1]), MulS(far, m[3]));
            const float point[2] = {MidpointPointFirst(x, m[0]), MidpointPointFirst(y, m[1])};
            if (PointCovered(roof, point)) continue;
            const uint32_t edge = xs * rows + c;
            const uint32_t ring = ringOffset + edge + positionBase;
            AddQuad(mesh, positionBase + edge, positionBase + edge + 1, ring + 1, ring, normalIndex);
        }
    }
}

void cBaseSGRoof::AddEdgeFaces(cIIndexedMeshBuilder *mesh, uint32_t ringOffset, uint32_t normalIndex,
                               uint32_t positionBase)
{
    // receiver: nTSSG::cBaseSGRoof (this, through the subclass's own vtable): slot 18 its roof object.
    const tRoofObject *roof = GetRoofObject();
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(roof)->XVertexCount()); // receiver: nTSWorld::tRoofObject (its own vtable)
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(roof)->YVertexCount()); // receiver: nTSWorld::tRoofObject

    struct Ref : ScopedRef {
        ~Ref() { ReleaseObject(); }
    } world;
    AcquireWorldDBRef(&world);
    // ORIGINAL-BUG: 0x3e8a4e asks the world database for its roof manager without a null test (a failed lookup leaves the
    // reference null).
    // receiver: nTSWorld::cIWorldDB (the framework's world database service): slot 36, the answer unused.
    static_cast<cIWorldDB *>(world.mObject)->GetRoofs();

    // One side after another, each with the next normal; a roof of type 6 adds its inner ring's side after each
    // (the type read again each time).
    const EdgeBuild b{mesh, roof, ringOffset, positionBase, xs, ys};
    AddLowXSide(b, normalIndex);
    if (roof->mType == kInnerRoofType) AddInnerLowXSide(b, normalIndex);
    ++normalIndex;
    AddLowYSide(b, normalIndex);
    if (roof->mType == kInnerRoofType) AddInnerLowYSide(b, normalIndex);
    ++normalIndex;
    AddHighXSide(b, normalIndex);
    if (roof->mType == kInnerRoofType) AddInnerHighXSide(b, normalIndex);
    ++normalIndex;
    AddHighYSide(b, normalIndex);
    if (roof->mType == kInnerRoofType) AddInnerHighYSide(b, normalIndex);
}

namespace {

// A float's bits as a signed integer ordered like the floats (sign and magnitude to two's complement; -0 is 0).
uint32_t OrderedBits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits >> 31 ? 0u - (bits & 0x7fffffffu) : bits;
}

} // namespace

bool RoofEdgeLine::IsOnLine(const float *point) const
{
    const float ex = SubS(point[0], x), ey = SubS(point[1], y);
    const float dot = AddS(MulS(dx, ex), MulS(dy, ey));
    const float lengths = MulS(AddS(MulS(ey, ey), MulS(ex, ex)), AddS(MulS(dx, dx), MulS(dy, dy)));
    // the distance in units in the last place, wrapping as the original's 32-bit subtraction does
    const int32_t ulps = int32_t(OrderedBits(MulS(dot, dot)) - OrderedBits(lengths));
    return ulps >= -32 && ulps < 32;
}

} // namespace nTSSG
