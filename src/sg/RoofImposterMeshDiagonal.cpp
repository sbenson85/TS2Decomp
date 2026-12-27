// The lot imposter's diagonal roof shells, drawn on the diamond of a diagonal roof type they build
// (src/sg/RoofImposterMesh.h).
#include "sg/RoofImposterMeshParts.h"


namespace nTSSG {
namespace ImposterRoof {

using namespace detail;

namespace {

constexpr float kSqrt2 = 1.4142135f;          // 0xdc1f38
constexpr float kDiagonalLowZ = -1.0f;        // the diagonal half gable's low edge (an immediate)
constexpr float kRoundBias = 12582912.0f; // 0xd9ff00: 1.5 * 2^23, a float's integer rounding bias

// The diagonal half hipped's vertex count along an axis (two per cell, plus one), worked out in floats as the original
// does: the doubled cell count rounded to an integer by adding the rounding bias and reading the float's bits, plus 1.
uint32_t DiagonalVertexCount(int32_t cells)
{
    const float count = nTSWorld::roof::FromUnsigned(static_cast<uint32_t>(cells));
    const float biased = AddS(AddS(count, count), kRoundBias);
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof bits);
    return bits - 0x4b400000u + 1u; // 0x4b400000: the bias's own bits
}

} // namespace

void __cdecl DrawDiagonalHalfGable(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const DiagonalType<nTSWorld::cDiagonalHalfGableRoofType> type(roof, kDiagonalHalfGable);

    // The slope runs across the diamond along axis1 (+0x25 set: the cells along it) or axis0; the flag of that axis
    // (+0x27 / +0x26) says which of the two edges across it is the high one.
    const bool slopeAlongAxis1 = roof->mRidgeAlongX != 0;
    const uint32_t cells = static_cast<uint32_t>(slopeAlongAxis1 ? type->mCountV : type->mCountU);
    const bool highFlag = slopeAlongAxis1 ? roof->mNoEavesY != 0 : roof->mNoEavesX != 0;

    const float pitch = PitchOf(roof);
    // Each cell along the diagonal is sqrt(2) long.
    const float rise = MulS(nTSWorld::roof::FromUnsigned(cells), MulS(AddS(pitch, pitch), kSqrt2));
    // The x87 sum of the drop (st0) and the float rise, stored as a float (one fadd on st0, as the original's at
    // 0x3f95c4, so it rounds once at the game's 24-bit precision; the drop is pure, so asking for it here is not seen).
    const float top = SubS(static_cast<float>(nTSWorld::RoofEavesDrop(pitch) + static_cast<double>(rise)), kOne);

    // The diamond's corners 1, 2, 3, 0 at the low (-1) or the high edge; the one normal leans away from the high edge.
    const float(&corner)[4][2] = type->mCorner;
    float z[4]; // by corner
    float nx, ny;
    if (slopeAlongAxis1) {
        const float edge03 = highFlag ? top : kDiagonalLowZ; // corners 0 and 3
        const float edge12 = highFlag ? kDiagonalLowZ : top; // corners 1 and 2
        z[0] = z[3] = edge03;
        z[1] = z[2] = edge12;
        nx = highFlag ? kDiagonalSlope : -kDiagonalSlope;
        ny = -nx;
    } else {
        const float edge23 = highFlag ? top : kDiagonalLowZ; // corners 2 and 3
        const float edge01 = highFlag ? kDiagonalLowZ : top; // corners 0 and 1
        z[2] = z[3] = edge23;
        z[0] = z[1] = edge01;
        nx = highFlag ? -kDiagonalSlope : kDiagonalSlope;
        ny = nx;
    }
    for (int i : {1, 2, 3, 0}) AddPoint(mesh, corner[i][0], corner[i][1], z[i]);
    AddNormal(mesh, nx, ny, kDiagonalSlope);
    AddFace(mesh, {0, 1, 2, 3}, 0);
}

void __cdecl DrawDiagonalGable(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const DiagonalType<nTSWorld::cDiagonalGableRoofType> type(roof, kDiagonalGable);

    // The ridge joins the middles of the diamond's edges 2-3 and 0-1 (+0x25 set, over the cells along axis1) or 0-3
    // and 1-2 (over the cells along axis0), half the run up: each cell along the diagonal is sqrt(2) long. Here the
    // drop is stored as a float first, and taken off twice.
    const bool ridgeAcrossAxis1 = roof->mRidgeAlongX != 0;
    const float pitch = PitchOf(roof);
    const float drop = static_cast<float>(nTSWorld::RoofEavesDrop(pitch));
    const uint32_t cells = static_cast<uint32_t>(ridgeAcrossAxis1 ? type->mCountV : type->mCountU);
    const float halfRun = MulS(nTSWorld::roof::FromUnsigned(cells), kHalf);
    const float top = SubS(SubS(MulS(halfRun, MulS(AddS(pitch, pitch), kSqrt2)), AddS(drop, drop)), kOne);

    const float(&c)[4][2] = type->mCorner;
    for (int i : {1, 2, 0, 3}) AddPoint(mesh, c[i][0], c[i][1], kDiagonalLowZ); // 0..3: corners 1, 2, 0, 3
    const float d = kDiagonalSlope;
    if (ridgeAcrossAxis1) {
        AddPoint(mesh, MulS(AddS(c[2][0], c[3][0]), kHalf), MulS(AddS(c[2][1], c[3][1]), kHalf), top); // 4
        AddPoint(mesh, MulS(AddS(c[1][0], c[0][0]), kHalf), MulS(AddS(c[0][1], c[1][1]), kHalf), top); // 5
        AddNormal(mesh, d, -d, d);
        AddNormal(mesh, -d, d, d);
        AddFace(mesh, {4, 5, 0, 1}, 0); // the slope on edge 1-2
        AddFace(mesh, {5, 4, 3, 2}, 1); // on edge 0-3
    } else {
        AddPoint(mesh, MulS(AddS(c[0][0], c[3][0]), kHalf), MulS(AddS(c[0][1], c[3][1]), kHalf), top); // 4
        AddPoint(mesh, MulS(AddS(c[2][0], c[1][0]), kHalf), MulS(AddS(c[1][1], c[2][1]), kHalf), top); // 5
        AddNormal(mesh, -d, -d, d);
        AddNormal(mesh, d, d, d);
        AddFace(mesh, {5, 4, 2, 0}, 0); // the slope on edge 0-1
        AddFace(mesh, {4, 5, 1, 3}, 1); // on edge 2-3
    }
}

void __cdecl DrawDiagonalHipped(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const DiagonalType<nTSWorld::cDiagonalHippedRoofType> type(roof, kDiagonalHipped);

    // The diagonal gable's ridge (see DrawDiagonalGable) pulled in at both ends along the diagonal by half the run
    // times sqrt(2), the hips' plan length, giving two end triangles and two slopes.
    const bool ridgeAcrossAxis1 = roof->mRidgeAlongX != 0;
    const uint32_t cells = static_cast<uint32_t>(ridgeAcrossAxis1 ? type->mCountV : type->mCountU);
    const float halfRun = MulS(nTSWorld::roof::FromUnsigned(cells), kHalf);
    const float hip = MulS(halfRun, kSqrt2);
    const float pitch = PitchOf(roof);
    const float drop = static_cast<float>(nTSWorld::RoofEavesDrop(pitch));
    const float top = SubS(SubS(MulS(MulS(AddS(pitch, pitch), kSqrt2), halfRun), AddS(drop, drop)), kOne);

    const float(&c)[4][2] = type->mCorner;
    for (int i : {1, 2, 0, 3}) AddPoint(mesh, c[i][0], c[i][1], kDiagonalLowZ); // 0..3: corners 1, 2, 0, 3
    const float d = kDiagonalSlope;
    if (ridgeAcrossAxis1) {
        const float in = MulS(hip, -kSlope); // the hip's plan length along each axis, negated
        AddPoint(mesh, AddS(MulS(AddS(c[2][0], c[3][0]), kHalf), in), AddS(MulS(AddS(c[3][1], c[2][1]), kHalf), in), top);
        AddPoint(mesh, SubS(MulS(AddS(c[1][0], c[0][0]), kHalf), in), SubS(MulS(AddS(c[0][1], c[1][1]), kHalf), in), top);
        AddNormal(mesh, -d, -d, d);
        AddNormal(mesh, d, d, d);
        AddNormal(mesh, d, -d, d);
        AddNormal(mesh, -d, d, d);
        AddFace(mesh, {5, 2, 0}, 0);    // the end on edge 0-1
        AddFace(mesh, {4, 1, 3}, 1);    // on edge 2-3
        AddFace(mesh, {4, 5, 0, 1}, 2); // the slope on edge 1-2
        AddFace(mesh, {5, 4, 3, 2}, 3); // on edge 0-3
    } else {
        const float inX = MulS(hip, -kSlope);
        const float inY = MulS(hip, kSlope);
        AddPoint(mesh, SubS(MulS(AddS(c[0][0], c[3][0]), kHalf), inX), SubS(MulS(AddS(c[0][1], c[3][1]), kHalf), inY), top);
        AddPoint(mesh, AddS(MulS(AddS(c[2][0], c[1][0]), kHalf), inX), AddS(MulS(AddS(c[1][1], c[2][1]), kHalf), inY), top);
        AddNormal(mesh, d, -d, d);
        AddNormal(mesh, -d, d, d);
        AddNormal(mesh, -d, -d, d);
        AddNormal(mesh, d, d, d);
        mesh->AddColour(kMagenta, 0u); // colour set 0, as DrawHipped's
        AddFace(mesh, {5, 0, 1}, 0);    // the end on edge 1-2
        AddFace(mesh, {4, 3, 2}, 1);    // on edge 0-3
        AddFace(mesh, {5, 4, 2, 0}, 2); // the slope on edge 0-1
        AddFace(mesh, {4, 5, 1, 3}, 3); // on edge 2-3
    }
}

void __cdecl DrawDiagonalHalfHipped(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const DiagonalType<nTSWorld::cDiagonalHalfHippedRoofType> type(roof);

    // DrawHalfHipped on the diamond: a hipped roof cut along its ridge, the cut on the diamond's edge 2-3 or 0-1 (+0x25
    // set; the edge by +0x26) or 0-3 or 1-2 (the edge by +0x27). The rise and the hip's run are worked out as there
    // from the type's vertex counts, the rise times sqrt(2) as each cell along the diagonal is.
    const bool cutAcrossAxis1 = roof->mRidgeAlongX != 0;
    const bool flagX = roof->mNoEavesX != 0;
    const bool flagY = roof->mNoEavesY != 0;
    const uint32_t xs = DiagonalVertexCount(type->mCountU);
    const uint32_t ys = DiagonalVertexCount(type->mCountV);
    const float countX = nTSWorld::roof::FromUnsigned(xs);
    const float countY = nTSWorld::roof::FromUnsigned(ys);
    const float shortRun = SubS(countY < countX ? countY : countX, kOne);
    const float halfY = nTSWorld::roof::FromUnsigned(ys >> 1);
    const float halfX = nTSWorld::roof::FromUnsigned(xs >> 1);
    const float halfRun = halfY > halfX ? halfY : halfX;
    const float pitch = PitchOf(roof);
    const float rise = MulS(MulS(halfRun < shortRun ? halfRun : shortRun, pitch), kSqrt2);
    // The x87 sum of the drop (st0) and the float rise, stored as a float (one fadd, as DrawHalfHipped's).
    const float height = static_cast<float>(nTSWorld::RoofEavesDrop(pitch) + static_cast<double>(rise));
    const float top = SubS(height, kOne);
    const float run = height / AddS(pitch, pitch); // a hip's run
    // Over the cap the ridge lies along the cut, a hip's run in from each end; otherwise it runs from the cut's middle
    // to a hip's run short of the far edge's middle.
    const bool alongCut = halfRun > shortRun;
    const float in = MulS(run, -kSlope); // the hip's run along each axis, negated
    const float out = MulS(run, kSlope);

    const float(&c)[4][2] = type->mCorner;
    for (int i : {1, 2, 3, 0}) AddPoint(mesh, c[i][0], c[i][1], kDiagonalLowZ); // 0..3: corners 1, 2, 3, 0
    const float d = kDiagonalSlope;
    if (cutAcrossAxis1) {
        if (flagX) { // the cut on edge 2-3
            if (alongCut) {
                AddPoint(mesh, AddS(in, c[2][0]), AddS(out, c[2][1]), top); // 4
                AddPoint(mesh, SubS(c[3][0], in), SubS(c[3][1], out), top); // 5
            } else {
                AddPoint(mesh, SubS(MulS(AddS(c[1][0], c[0][0]), kHalf), in), SubS(MulS(AddS(c[1][1], c[0][1]), kHalf), in), top);
                AddPoint(mesh, MulS(AddS(c[2][0], c[3][0]), kHalf), MulS(AddS(c[3][1], c[2][1]), kHalf), top);
            }
            AddNormal(mesh, d, -d, d);
            AddNormal(mesh, -d, d, d);
            AddNormal(mesh, -d, -d, d);
            if (alongCut) {
                AddFace(mesh, {0, 1, 4}, 0);
                AddFace(mesh, {2, 3, 5}, 1);
                AddFace(mesh, {0, 4, 5, 3}, 2);
            } else {
                AddFace(mesh, {0, 1, 5, 4}, 0);
                AddFace(mesh, {2, 3, 4, 5}, 1);
                AddFace(mesh, {0, 4, 3}, 2);
            }
        } else { // the cut on edge 0-1
            if (alongCut) {
                AddPoint(mesh, SubS(c[0][0], in), SubS(c[0][1], out), top); // 4
                AddPoint(mesh, AddS(in, c[1][0]), AddS(out, c[1][1]), top); // 5
            } else {
                AddPoint(mesh, AddS(MulS(AddS(c[2][0], c[3][0]), kHalf), in), AddS(MulS(AddS(c[3][1], c[2][1]), kHalf), in), top);
                AddPoint(mesh, MulS(AddS(c[1][0], c[0][0]), kHalf), MulS(AddS(c[1][1], c[0][1]), kHalf), top);
            }
            AddNormal(mesh, d, -d, d);
            AddNormal(mesh, -d, d, d);
            AddNormal(mesh, d, d, d);
            if (alongCut) {
                AddFace(mesh, {0, 1, 5}, 0);
                AddFace(mesh, {2, 3, 4}, 1);
                AddFace(mesh, {1, 2, 4, 5}, 2);
            } else {
                AddFace(mesh, {0, 1, 4, 5}, 0);
                AddFace(mesh, {2, 3, 5, 4}, 1);
                AddFace(mesh, {1, 2, 4}, 2);
            }
        }
    } else {
        if (flagY) { // the cut on edge 0-3
            if (alongCut) {
                AddPoint(mesh, SubS(c[0][0], in), SubS(c[0][1], in), top); // 4
                AddPoint(mesh, AddS(in, c[3][0]), AddS(in, c[3][1]), top); // 5
            } else {
                // ORIGINAL-BUG: the ridge's end at the cut is pulled in by a hip's run too (the other three shapes
                // leave it at the cut's middle), so the ridge stops short of the cut.
                AddPoint(mesh, AddS(MulS(AddS(c[2][0], c[1][0]), kHalf), in), AddS(MulS(AddS(c[1][1], c[2][1]), kHalf), out), top);
                AddPoint(mesh, SubS(MulS(AddS(c[0][0], c[3][0]), kHalf), in), SubS(MulS(AddS(c[0][1], c[3][1]), kHalf), out), top);
            }
            AddNormal(mesh, -d, -d, d);
            AddNormal(mesh, d, d, d);
            AddNormal(mesh, d, -d, d);
            if (alongCut) {
                AddFace(mesh, {0, 4, 3}, 0);
                AddFace(mesh, {1, 2, 5}, 1);
                AddFace(mesh, {0, 1, 5, 4}, 2);
            } else {
                AddFace(mesh, {0, 4, 5, 3}, 0);
                AddFace(mesh, {1, 2, 5, 4}, 1);
                AddFace(mesh, {0, 1, 4}, 2);
            }
        } else { // the cut on edge 1-2
            if (alongCut) {
                AddPoint(mesh, SubS(c[1][0], in), SubS(c[1][1], in), top); // 4
                AddPoint(mesh, AddS(in, c[2][0]), AddS(in, c[2][1]), top); // 5
            } else {
                AddPoint(mesh, SubS(MulS(AddS(c[0][0], c[3][0]), kHalf), in), SubS(MulS(AddS(c[0][1], c[3][1]), kHalf), out), top);
                AddPoint(mesh, MulS(AddS(c[2][0], c[1][0]), kHalf), MulS(AddS(c[1][1], c[2][1]), kHalf), top);
            }
            AddNormal(mesh, -d, -d, d);
            AddNormal(mesh, d, d, d);
            AddNormal(mesh, -d, d, d);
            if (alongCut) {
                AddFace(mesh, {0, 4, 3}, 0);
                AddFace(mesh, {1, 2, 5}, 1);
                AddFace(mesh, {2, 3, 4, 5}, 2);
            } else {
                AddFace(mesh, {0, 5, 4, 3}, 0);
                AddFace(mesh, {1, 2, 4, 5}, 1);
                AddFace(mesh, {2, 3, 4}, 2);
            }
        }
    }
}

} // namespace ImposterRoof
} // namespace nTSSG
