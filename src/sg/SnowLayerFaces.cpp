// The snow layer's faces, 0x3d9e80, and its four helpers (src/sg/SnowLayer.h). Built for speed (/O2), as the original.
#include "sg/SnowLayer.h"

#include "ifaces/cIWorldRoof.h"
#include "sg/cIndexedMeshBuilder.h"
#include "world/RoofMath.h"
#include "world/WorldService.h"

#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

namespace nTSSG {

namespace {

using nTSWorld::roof::AddS;
using nTSWorld::roof::MulS;

constexpr float kOne = 1.0f; // 0xd9c698
constexpr int32_t kSmoothingPasses = 5;

float InverseLength(float length2) { return kOne / static_cast<float>(std::sqrt(static_cast<double>(length2))); }

float SquareSum(const SnowPoint &v, bool xFirst)
{
    const float xx = MulS(v.x, v.x), yy = MulS(v.y, v.y), zz = MulS(v.z, v.z);
    return AddS(xFirst ? AddS(xx, yy) : AddS(yy, xx), zz);
}

// The product of a component and the inverse length, in the body's operand order (`inverseFirst`: inverse * c).
float Scaled(float c, float inverse, bool inverseFirst) { return inverseFirst ? MulS(inverse, c) : MulS(c, inverse); }

// One join of two vertices beside a corner: their normals' sum, normalised, to both. The square sum's order and each
// component's product order are the body's, which differ from join to join.
struct Join {
    bool xFirst;              // the square sum starts x * x + y * y (else y * y + x * x)
    bool inverseX, inverseY, inverseZ; // the component's product is inverse * c (else c * inverse)
};

void JoinNormals(SnowPoint *normals, uint32_t i, uint32_t j, const Join &join)
{
    const SnowPoint sum{AddS(normals[i].x, normals[j].x), AddS(normals[i].y, normals[j].y),
                        AddS(normals[i].z, normals[j].z)};
    const float inverse = InverseLength(SquareSum(sum, join.xFirst));
    const SnowPoint unit{Scaled(sum.x, inverse, join.inverseX), Scaled(sum.y, inverse, join.inverseY),
                         Scaled(sum.z, inverse, join.inverseZ)};
    normals[i] = unit;
    normals[j] = unit;
}

} // namespace

void __cdecl SmoothSnowNormals(uint32_t columns, uint32_t rows, const SnowPoints *from, SnowPoints *to)
{
    for (uint32_t y = 0; y < rows; ++y) {
        for (uint32_t x = 0; x < columns; ++x) {
            SnowPoint acc;
            if (SnowCorner(x, y, columns, rows)) {
                acc = SnowBaseVector(true);
            } else {
                acc = SnowBaseVector(false);
                const bool eight = ((x + y) & 1) == 0;
                const SnowOffset *offsets = eight ? kSnowEight : kSnowFour;
                const uint32_t n = eight ? 8u : 4u;
                for (uint32_t i = 0; i < n; ++i) {
                    const int32_t nx = static_cast<int32_t>(x) + offsets[i].dx;
                    const int32_t ny = static_cast<int32_t>(y) + offsets[i].dy;
                    if (!SnowInBand(nx, ny, static_cast<int32_t>(columns), static_cast<int32_t>(rows))) continue;
                    const SnowPoint &q = from->data()[static_cast<uint32_t>(ny) * columns + static_cast<uint32_t>(nx)];
                    acc.x = AddS(acc.x, q.x);
                    acc.y = AddS(acc.y, q.y);
                    acc.z = AddS(acc.z, q.z);
                }
            }
            const float inverse = InverseLength(SquareSum(acc, false));
            to->push_back(SnowPoint{MulS(acc.x, inverse), MulS(acc.y, inverse), MulS(acc.z, inverse)});
        }
    }
}

void __cdecl TakeRoofNormals(const SnowPoints *points, SnowPoints *normals, uint32_t columns, uint32_t rows,
                             int32_t level, PinnedNormals *pinned)
{
    // receiver: the world database (cIWorldDB): slot 36 its roofs' face
    auto *const roofs = As<ifaces::cIWorldRoof>(worldsvc::CachedWorldDB()->GetRoofs());
    const int32_t cols = static_cast<int32_t>(columns), rws = static_cast<int32_t>(rows);
    if (rws - 2 <= 2) return;
    for (int32_t y = 2; y < rws - 2; ++y) {
        for (int32_t x = 2; x < cols - 2; ++x) {
            const uint32_t index = static_cast<uint32_t>(y) * columns + static_cast<uint32_t>(x);
            SnowPoint normal; // left as it is when the roofs answer false, as the original's
            const SnowPoint &p = points->data()[index];
            // receiver: the roofs' cIWorldRoof face: slot 43 the roof normal at (x, y) on the level
            if (!roofs->RoofNormalAt(p.x, p.y, level, &normal.x)) continue;
            normals->data()[index] = normal;
            pinned->push_back(PinnedNormal{index, normal});
        }
    }
}

void __cdecl PinRoofNormals(const PinnedNormals *pinned, SnowPoints *normals)
{
    for (const PinnedNormal &record : *pinned) normals->data()[record.index] = record.normal;
}

void __cdecl SnowTexCoordAxis(const SnowPoint *normal, SnowPoint *out, const SnowPoint *fallback)
{
    uint32_t bits;
    std::memcpy(&bits, &normal->y, sizeof(bits));
    // The ordered integer line: negatives below zero by their magnitude (-0 is 0).
    const uint32_t ordered = (bits >> 31) ? 0u - (bits & 0x7fffffffu) : bits;
    const bool flat = ordered + 32u < 64u;
    const SnowPoint &from = flat ? *fallback : *normal;
    uint32_t y;
    std::memcpy(&y, &from.y, sizeof(y));
    y ^= 0x80000000u; // the sign flipped, a NaN's payload kept
    std::memcpy(&out->x, &y, sizeof(y));
    out->y = from.x;
    out->z = 0.0f;
    const SnowPoint axis = *out;
    const float inverse = InverseLength(SquareSum(axis, true));
    out->x = MulS(axis.x, inverse);
    out->y = MulS(axis.y, inverse);
    out->z = MulS(axis.z, inverse);
}

void __cdecl AddSnowGridFaces(uint32_t columns, uint32_t rows, SnowPoints *points,
                              nGZSceneGraph::cIIndexedMeshBuilder *mesh, int32_t level)
{
    // Declared so that they go as the original's do: the pinned list, then first, other, normals.
    SnowPoints normals, other, first;
    PinnedNormals pinned;
    for (uint32_t y = 0; y < rows; ++y) {
        for (uint32_t x = 0; x < columns; ++x) {
            const SnowPoint p = points->data()[y * columns + x];
            const SnowPoint base = SnowBaseVector(false);
            const SnowPoint acc = SnowCorner(x, y, columns, rows)
                                      ? SnowBaseVector(true)
                                      : SnowNeighbourNormal(x, y, columns, rows, points, p, base);
            const float inverse = InverseLength(SquareSum(acc, false));
            const SnowPoint unit{MulS(inverse, acc.x), MulS(inverse, acc.y), MulS(inverse, acc.z)};
            normals.push_back(unit);
            first.push_back(unit);
        }
    }
    TakeRoofNormals(points, &normals, columns, rows, level, &pinned);
    SnowPoints *from = &normals, *to = &other;
    for (int32_t pass = 0; pass < kSmoothingPasses; ++pass) {
        SmoothSnowNormals(columns, rows, from, to);
        std::swap(from, to);
        PinRoofNormals(&pinned, from);
        to->clear();
    }
    // The joins beside the corners, on the last pass's normals.
    SnowPoint *const last = from->data();
    const uint32_t c = columns, r = rows;
    JoinNormals(last, 2 * c, 2, Join{false, false, true, true});
    JoinNormals(last, c + 2, 2 * c + 1, Join{true, false, false, false});
    JoinNormals(last, c - 3, 3 * c - 1, Join{true, false, true, false});
    JoinNormals(last, 2 * c - 3, 3 * c - 2, Join{false, false, false, true});
    JoinNormals(last, (r - 3) * c, (r - 1) * c + 2, Join{false, true, true, false});
    JoinNormals(last, (r - 3) * c + 1, (r - 2) * c + 2, Join{false, true, true, false});
    JoinNormals(last, (r - 2) * c - 1, c * r - 3, Join{true, false, false, false});
    JoinNormals(last, (r - 2) * c - 2, (r - 1) * c - 3, Join{true, false, false, false});

    // ORIGINAL-BUG: the normals emitted are `normals`' (the fourth pass's, cleared after the fifth read it), not the
    // last pass's with its joins.
    const SnowPoint *point = points->data();
    const SnowPoint *const end = point + points->size();
    const SnowPoint *normal = normals.data();
    const SnowPoint *fallback = first.data();
    for (; point != end; ++point, ++normal, ++fallback) {
        // receiver: the mesh builder handed in: slots 9 AddPosition, 10 AddNormal, 11 AddTexCoord
        mesh->AddPosition(&point->x);
        mesh->AddNormal(&normal->x);
        SnowPoint axis;
        SnowTexCoordAxis(normal, &axis, fallback);
        const float coord[2] = {axis.x, axis.y};
        mesh->AddTexCoord(coord, 0);
    }
}

} // namespace nTSSG
