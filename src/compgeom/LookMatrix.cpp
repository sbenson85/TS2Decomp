// nGZCompGeom::LookMatrix (0x1a50c0, lane 261127d). See compgeom/LookMatrix.h.
#include "compgeom/LookMatrix.h"

#include "compgeom/ConvexMath.h"
#include "compgeom/Rigid.h" // Dot87

#include <cmath>

namespace nGZCompGeom {

namespace {

using convex::AddS;
using convex::MulS;
using convex::Negated;
using convex::SubS;

constexpr float kParallel = 0.999f; // 0xda20b0: |up . direction| above it is "up along the direction"

// The reciprocal of the length whose square is `sumSq` (the square root in double, then 1 / the float).
float InverseLength(float sumSq)
{
    return 1.0f / static_cast<float>(std::sqrt(static_cast<double>(sumSq)));
}

} // namespace

float *__cdecl LookMatrix(float *out, const Vec3 *direction, const Vec3 *up)
{
    // The forward axis: the direction normalised.
    const float forwardScale = InverseLength(AddS(AddS(MulS(direction->x, direction->x), MulS(direction->y, direction->y)),
                                                  MulS(direction->z, direction->z)));
    const Vec3 f = {MulS(direction->x, forwardScale), MulS(direction->y, forwardScale), MulS(direction->z, forwardScale)};

    // The up vector normalised, and how far it lies along the forward axis (the x87 dot, rounded to float).
    const float upScale = InverseLength(AddS(AddS(MulS(up->x, up->x), MulS(up->y, up->y)), MulS(up->z, up->z)));
    const Vec3 u = {MulS(up->x, upScale), MulS(up->y, upScale), MulS(up->z, upScale)};
    float along = static_cast<float>(Dot87(&u.x, &f.x));

    // An up (nearly) along the forward axis is replaced by a perpendicular in a coordinate plane, chosen by the
    // forward axis's largest component: (z, 0, -x) when z is the largest, else (y, -x, 0); nothing is then removed.
    Vec3 r = u;
    if (std::fabs(along) > kParallel) {
        const float larger = std::fabs(f.y) > std::fabs(f.x) ? std::fabs(f.y) : std::fabs(f.x);
        const float negX = Negated(f.x);
        if (std::fabs(f.z) > larger) {
            const float scale = InverseLength(AddS(AddS(MulS(f.z, f.z), 0.0f), MulS(negX, negX)));
            r = {MulS(scale, f.z), MulS(scale, 0.0f), MulS(scale, negX)};
        } else {
            const float scale = InverseLength(AddS(AddS(MulS(f.y, f.y), MulS(negX, negX)), 0.0f));
            r = {MulS(scale, f.y), MulS(scale, negX), MulS(scale, 0.0f)};
        }
        along = 0.0f;
    }

    // The up's part across the forward axis, normalised.
    r = {SubS(r.x, MulS(f.x, along)), SubS(r.y, MulS(f.y, along)), SubS(r.z, MulS(f.z, along))};
    const float rScale = InverseLength(AddS(AddS(MulS(r.y, r.y), MulS(r.x, r.x)), MulS(r.z, r.z)));
    const Vec3 n = {MulS(rScale, r.x), MulS(rScale, r.y), MulS(rScale, r.z)};

    // The side axis: n x f, normalised.
    const Vec3 s = {SubS(MulS(n.z, f.y), MulS(n.y, f.z)), SubS(MulS(n.x, f.z), MulS(n.z, f.x)),
                    SubS(MulS(n.y, f.x), MulS(n.x, f.y))};
    const float sScale = InverseLength(AddS(AddS(MulS(s.y, s.y), MulS(s.x, s.x)), MulS(s.z, s.z)));
    const Vec3 side = {MulS(sScale, s.x), MulS(s.y, sScale), MulS(s.z, sScale)};

    // The up axis: f x side, normalised.
    const Vec3 v = {SubS(MulS(side.y, f.z), MulS(side.z, f.y)), SubS(MulS(side.z, f.x), MulS(side.x, f.z)),
                    SubS(MulS(side.x, f.y), MulS(side.y, f.x))};
    const float vScale = InverseLength(AddS(AddS(MulS(v.y, v.y), MulS(v.x, v.x)), MulS(v.z, v.z)));

    // Columns side, forward, up (row-major 3x3).
    out[0] = side.x;
    out[3] = side.y;
    out[6] = side.z;
    out[1] = f.x;
    out[4] = f.y;
    out[7] = f.z;
    out[2] = MulS(vScale, v.x);
    out[5] = MulS(vScale, v.y);
    out[8] = MulS(vScale, v.z);
    return out;
}

} // namespace nGZCompGeom
