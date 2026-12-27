// The snow layer's noise along the normals, 0x3f3060 (src/sg/SnowLayer.h). Built for speed (/O2), as the original.
#include "sg/SnowLayer.h"

#include "sg/RoofGlobals.h"

#include "numerics/PerlinNoise.h"
#include "world/RoofMath.h"

#include <cmath>
#include <cstring>
#include <vector>

namespace nTSSG {

namespace {

using nTSWorld::roof::AddS;
using nTSWorld::roof::MulS;
using nTSWorld::roof::SubS;

constexpr float kHalf = 0.5f;         // 0xd9c694
constexpr float kOne = 1.0f;          // 0xd9c698
constexpr double kHalfDouble = 0.5;   // 0xda1870
constexpr float kNoiseGain = 0.5f;    // the immediate 0x3f000000
constexpr int32_t kNoiseOctaves = 1;  // the immediate

// A double sum whose NaN, when both are, is a's (the addsd's destination; a comes from a float, so it is quiet).
double AddD(double a, double b)
{
    if (a != a) return a;
    return a + b;
}

SnowPoint &At(SnowPoints *points, uint32_t index) { return points->data()[index]; }

// The first pair's cross product, added before the base.
void AddFirstCross(SnowPoint &acc, const SnowPoint &base, const SnowPoint &a, const SnowPoint &b)
{
    acc.x = AddS(SubS(MulS(b.z, a.y), MulS(b.y, a.z)), base.x);
    acc.y = AddS(SubS(MulS(b.x, a.z), MulS(a.x, b.z)), base.y);
    acc.z = AddS(SubS(MulS(a.x, b.y), MulS(b.x, a.y)), base.z);
}

// A middle pair's cross product, added after the sum so far.
void AddMiddleCross(SnowPoint &acc, const SnowPoint &a, const SnowPoint &b)
{
    acc.x = AddS(acc.x, SubS(MulS(b.z, a.y), MulS(b.y, a.z)));
    acc.y = AddS(acc.y, SubS(MulS(b.x, a.z), MulS(b.z, a.x)));
    acc.z = AddS(acc.z, SubS(MulS(b.y, a.x), MulS(b.x, a.y)));
}

// The closing pair's (the last neighbour and the first).
void AddClosingCross(SnowPoint &acc, const SnowPoint &a, const SnowPoint &b)
{
    acc.x = AddS(acc.x, SubS(MulS(a.y, b.z), MulS(a.z, b.y)));
    acc.y = AddS(acc.y, SubS(MulS(a.z, b.x), MulS(a.x, b.z)));
    acc.z = AddS(acc.z, SubS(MulS(a.x, b.y), MulS(a.y, b.x)));
}

void CopyPoint(SnowPoints *points, uint32_t to, uint32_t from)
{
    SnowPoint *data = points->data();
    data[to] = data[from];
}

} // namespace

SnowPoint SnowBaseVector(bool corner)
{
    const float *source = corner ? roofdata::kSnowCornerVector : roofdata::kZeroVector;
    SnowPoint v;
    std::memcpy(&v, source, sizeof(v));
    return v;
}

SnowPoint SnowNeighbourNormal(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows, const SnowPoints *points,
                              const SnowPoint &p, const SnowPoint &base)
{
    const bool eight = ((x + y) & 1) == 0;
    const SnowOffset *offsets = eight ? kSnowEight : kSnowFour;
    const uint32_t n = eight ? 8u : 4u;
    std::vector<bool> found(n, false);
    SnowPoint d[8];
    for (uint32_t i = 0; i < n; ++i) {
        const int32_t nx = static_cast<int32_t>(x) + offsets[i].dx;
        const int32_t ny = static_cast<int32_t>(y) + offsets[i].dy;
        if (!SnowInBand(nx, ny, static_cast<int32_t>(columns), static_cast<int32_t>(rows))) continue;
        const SnowPoint &q = points->data()[static_cast<uint32_t>(ny) * columns + static_cast<uint32_t>(nx)];
        d[i].x = SubS(q.x, p.x);
        d[i].y = SubS(q.y, p.y);
        d[i].z = SubS(q.z, p.z);
        found[i] = true;
    }
    SnowPoint acc = base;
    if (found[0] && found[1]) AddFirstCross(acc, base, d[0], d[1]);
    for (uint32_t i = 1; i + 1 < n; ++i)
        if (found[i] && found[i + 1]) AddMiddleCross(acc, d[i], d[i + 1]);
    if (found[n - 1] && found[0]) AddClosingCross(acc, d[n - 1], d[0]);
    return acc;
}

void __cdecl SnowNoiseAlongNormals(uint32_t columns, uint32_t rows, SnowPoints *points,
                                   nGZSceneGraph::cIIndexedMeshBuilder *, nGZNumerics::cIPerlinNoise *noise, float scale)
{
    const int32_t cols = static_cast<int32_t>(columns), rws = static_cast<int32_t>(rows);
    for (uint32_t y = 0; y < rows; ++y) {
        for (uint32_t x = 0; x < columns; ++x) {
            const int32_t sx = static_cast<int32_t>(x), sy = static_cast<int32_t>(y);
            // Only the second ring in from the edge.
            if (sx >= 2 && sy >= 2 && sx < cols - 2 && sy < rws - 2) continue;
            if (sx < 1 || sy < 1 || sx >= cols - 1 || sy >= rws - 1) continue;
            const SnowPoint p = At(points, y * columns + x);
            SnowPoint acc;
            if (SnowCorner(x, y, columns, rows))
                acc = SnowBaseVector(true);
            else
                acc = SnowNeighbourNormal(x, y, columns, rows, points, p, SnowBaseVector(false));
            // The four vertices beside the corners keep their place.
            if ((sx == 2 || sx == cols - 3) && (sy == 1 || sy == rws - 2)) continue;
            const float length2 = AddS(AddS(MulS(acc.y, acc.y), MulS(acc.x, acc.x)), MulS(acc.z, acc.z));
            const float inverse = kOne / static_cast<float>(std::sqrt(static_cast<double>(length2)));
            const float n = noise->Fractal3(p.x, p.y, p.z, scale, kNoiseGain, kNoiseOctaves);
            const float lift =
                static_cast<float>(AddD(static_cast<double>(MulS(n, kHalf)), static_cast<double>(scale) * kHalfDouble));
            SnowPoint &pt = At(points, y * columns + x);
            pt.x = AddS(MulS(MulS(inverse, acc.x), lift), pt.x);
            pt.y = AddS(MulS(MulS(inverse, acc.y), lift), pt.y);
            pt.z = AddS(MulS(MulS(inverse, acc.z), lift), pt.z);
        }
    }
    // The vertices next to the four corners copied over their diagonal neighbours.
    CopyPoint(points, 2 * columns + 1, columns + 2);
    CopyPoint(points, 3 * columns - 2, 2 * columns - 3);
    CopyPoint(points, (rows - 3) * columns + 1, (rows - 2) * columns + 2);
    CopyPoint(points, (rows - 2) * columns - 2, (rows - 1) * columns - 3);
}

} // namespace nTSSG
