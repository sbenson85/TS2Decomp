// The lot imposter's round roof shells: the cone, the dome and the octagonal pyramid (src/sg/RoofImposterMesh.h).
#include "sg/RoofImposterMeshParts.h"

#include "misc/X87.h"

#include <cmath>

namespace nTSSG {
namespace ImposterRoof {

using namespace detail;

namespace {

// The round shells' arithmetic. Their extents and x middles are computed on the x87 (the getters' st0 results) and
// stored as floats; their angles step in floats through the CRT's sin / cos in double (ours by toolchain).
constexpr float kAngleStep = 0.19634955f;  // 0xdc207c: pi / 16
constexpr float kDomeStart = 1.5707964f;   // the dome's first ring (the equator), pi / 2 as a float
constexpr float kConeNormalZ = 0.25f;      // 0xda03e0: the cone normal's z squared before normalising (0.5 * 0.5)
constexpr float kOctagonStep = 3.0f;       // 0xd9ff30
constexpr uint32_t kRingPoints = 32;   // the cone's and each dome ring's points
constexpr uint32_t kDomeRings = 9;     // the equator to the pole
constexpr uint32_t kOctagonPoints = 8;

// hi - lo on the x87 (lo the getter's st0, `fsubr dword [hi]`), stored as a float.
float ExtentX87(float hi, float lo) { return x87::SubStored(hi, lo); }

// (a + b) * 0.5 on the x87 (a in st0, `fadd dword [b]`, `fmul dword [0.5]`), stored once as a float: the sum is not
// rounded to a float first, so a sum beyond the float range still halves back into it.
float MiddleX87(float a, float b)
{
    const double sum = x87::Rounded(static_cast<double>(a) + b);
    if (sum != sum) return x87::AddStored(a, b); // the NaN the x87 keeps (halving keeps it too)
    return static_cast<float>(sum * 0.5);
}

float Cos(float angle) { return static_cast<float>(std::cos(static_cast<double>(angle))); }
float Sin(float angle) { return static_cast<float>(std::sin(static_cast<double>(angle))); }
float Sqrt(float v) { return static_cast<float>(std::sqrt(static_cast<double>(v))); }

// The circle the cone and dome stand on: radius half the footprint's diagonal, centred on its middle.
struct Circle {
    float radius, cx, cy;
    explicit Circle(const Footprint &f)
    {
        const float width = ExtentX87(f.maxX, f.minX);
        const float depth = ExtentX87(f.maxY, f.minY);
        radius = MulS(Sqrt(AddS(MulS(depth, depth), MulS(width, width))), kHalf);
        cy = MulS(AddS(f.maxY, f.minY), kHalf);
        cx = MiddleX87(f.minX, f.maxX);
    }
};

} // namespace

void __cdecl DrawConical(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const Circle base(f);
    const float apex = MulS(base.radius, PitchOf(roof));

    // The ring (0..31), each point's normal (cos, sin, 0.5) normalised: the same lean whatever the real pitch.
    float angle = 0.0f;
    for (uint32_t i = 0; i < kRingPoints; ++i) {
        const float c = Cos(angle);
        const float s = Sin(angle);
        AddPoint(mesh, AddS(MulS(c, base.radius), base.cx), AddS(MulS(s, base.radius), base.cy), 0.0f);
        const float scale = kOne / Sqrt(AddS(AddS(MulS(s, s), MulS(c, c)), kConeNormalZ));
        AddNormal(mesh, MulS(scale, c), MulS(scale, s), MulS(scale, kHalf));
        angle = AddS(angle, kAngleStep);
    }
    AddPoint(mesh, base.cx, base.cy, apex); // 32, the apex
    AddNormal(mesh, 0.0f, 0.0f, 1.0f);
    AddPoint(mesh, base.cx, base.cy, 0.0f); // 33, the floor's middle
    AddNormal(mesh, 0.0f, 0.0f, -1.0f);

    for (uint32_t i = 0; i < kRingPoints; ++i) AddSmoothFace(mesh, {32u, i, (i + 1) & 31});
    for (uint32_t i = 0; i < kRingPoints; ++i) AddSmoothFace(mesh, {33u, (i + 1) & 31, i});
}

void __cdecl DrawDome(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const Circle base(f);

    // Ring k (points 32k..32k+31) at the elevation pi/2 - k pi/16 from the vertical: the equator first, the last ring
    // 32 copies of the pole. The normals are the unit sphere's at each point.
    float polar = kDomeStart;
    for (uint32_t ring = 0; ring < kDomeRings; ++ring) {
        const float cosPolar = Cos(polar);
        const float z = MulS(cosPolar, base.radius);
        const float sinPolar = Sin(polar);
        const float cosPolarSq = MulS(cosPolar, cosPolar);
        float angle = 0.0f;
        for (uint32_t i = 0; i < kRingPoints; ++i) {
            const float c = Cos(angle);
            const float s = Sin(angle);
            AddPoint(mesh, AddS(MulS(MulS(c, base.radius), sinPolar), base.cx),
                     AddS(MulS(MulS(s, base.radius), sinPolar), base.cy), z);
            const float ny = MulS(s, sinPolar);
            const float nx = MulS(sinPolar, c);
            const float scale = kOne / Sqrt(AddS(AddS(MulS(ny, ny), MulS(nx, nx)), cosPolarSq));
            AddNormal(mesh, MulS(scale, nx), MulS(scale, ny), MulS(scale, cosPolar));
            angle = AddS(angle, kAngleStep);
        }
        polar = SubS(polar, kAngleStep);
    }
    AddPoint(mesh, base.cx, base.cy, 0.0f); // 288, the floor's middle
    AddNormal(mesh, 0.0f, 0.0f, -1.0f);

    for (uint32_t band = 0; band < (kDomeRings - 1) * kRingPoints; band += kRingPoints) {
        for (uint32_t i = 0; i < kRingPoints; ++i) {
            const uint32_t next = (i + 1) & 31;
            AddSmoothFace(mesh, {band + i, band + next, band + kRingPoints + next, band + kRingPoints + i});
        }
    }
    // ORIGINAL-BUG: the floor fans from point 256 (the first copy of the pole) instead of 288, the floor's middle it
    // has just added with its downward normal: the "floor" is a second, inward-facing cone from the pole to the equator
    // with the pole's normals, and point 288 and normal 288 go unused.
    for (uint32_t i = 0; i < kRingPoints; ++i) AddSmoothFace(mesh, {256u, (i + 1) & 31, i});
}

void __cdecl DrawOctogonal(const tRoofObject *roof, cIIndexedMeshBuilder *mesh)
{
    const Footprint f(roof);
    const float cx = MiddleX87(f.minX, f.maxX);
    const float cy = MulS(AddS(f.maxY, f.minY), kHalf);
    const float width = ExtentX87(f.maxX, f.minX);
    const float apex = MulS(MulS(Sqrt(AddS(MulS(width, width), MulS(width, width))), kHalf), PitchOf(roof));

    // The ring: from the x extent less 1 alone (the y extent is ignored), a half-width and a second half-width cut by
    // whole steps of 3, the pair then scaled out by (length + 0.5) / length.
    const double spanX87 = x87::Rounded(static_cast<double>(f.maxX) - f.minX);
    const float span = spanX87 != spanX87 ? ExtentX87(f.maxX, f.minX) // the NaN the x87 keeps; less 1 keeps it
                                          : static_cast<float>(x87::Rounded(spanX87 - 1.0));
    const float steps = static_cast<float>(std::floor(static_cast<double>(span / kOctagonStep)));
    const float halfSpan = MulS(span, kHalf);
    const float halfCut = MulS(SubS(span, AddS(steps, steps)), kHalf);
    const float length = Sqrt(AddS(MulS(halfSpan, halfSpan), MulS(halfCut, halfCut)));
    const float stretch = AddS(length, kHalf) / length;
    const float a = MulS(stretch, halfSpan);
    const float b = MulS(stretch, halfCut);
    const float ring[kOctagonPoints][2] = {{b, -a}, {a, -b}, {a, b}, {b, a}, {-b, a}, {-a, b}, {-a, -b}, {-b, -a}};

    // Each side's normal: the cross product of the two edges from the apex to its ends (relative to the apex).
    const float down = -apex;
    for (uint32_t i = 0; i < kOctagonPoints; ++i) {
        const float *const p = ring[i];
        const float *const q = ring[(i + 1) & 7];
        const float nx = SubS(MulS(down, p[1]), MulS(down, q[1]));
        const float ny = SubS(MulS(down, q[0]), MulS(down, p[0]));
        const float nz = SubS(MulS(p[0], q[1]), MulS(p[1], q[0]));
        const float scale = kOne / Sqrt(AddS(AddS(MulS(ny, ny), MulS(nx, nx)), MulS(nz, nz)));
        AddNormal(mesh, MulS(scale, nx), MulS(scale, ny), MulS(scale, nz));
        AddPoint(mesh, AddS(p[0], cx), AddS(cy, p[1]), 0.0f);
    }
    AddPoint(mesh, cx, cy, apex); // 8, the apex
    AddPoint(mesh, cx, cy, 0.0f); // 9, the floor's middle
    AddNormal(mesh, 0.0f, 0.0f, -1.0f); // 8

    for (uint32_t i = 0; i < kOctagonPoints; ++i) AddFace(mesh, {8u, i, (i + 1) & 7}, i);
    for (uint32_t i = 0; i < kOctagonPoints; ++i) AddFace(mesh, {9u, (i + 1) & 7, i}, 8);
}

} // namespace ImposterRoof
} // namespace nTSSG
