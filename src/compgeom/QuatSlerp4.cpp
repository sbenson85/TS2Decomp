// nGZCompGeom::QuatSlerp4 (0x1a6890, lane 261118c). See compgeom/QuatSlerp4.h.
#include "compgeom/QuatSlerp4.h"

#include "compgeom/ConvexMath.h"
#include "compgeom/Rigid.h"

#include <cmath>

namespace nGZCompGeom {

namespace {

constexpr float kOne = 1.0f;           // 0xd9c698
constexpr float kNear = 0.001f;        // 0xda20dc
constexpr float kQuarterTurn = 1.5707964f; // 0xda20ec

float SinF(float x) { return static_cast<float>(std::sin(static_cast<double>(x))); }

} // namespace

float *__cdecl QuatSlerp4(float *out, float t, const float *a, const float *b)
{
    using convex::AddS;
    using convex::MulS;
    using convex::Negated;
    using convex::SubS;

    float c = AddS(AddS(AddS(MulS(a[1], b[1]), MulS(a[0], b[0])), MulS(a[2], b[2])), MulS(a[3], b[3]));
    float aa[4] = {a[0], a[1], a[2], a[3]};
    float bb[4] = {b[0], b[1], b[2], b[3]};
    float sum[4];
    float diff[4];
    for (int i = 0; i < 4; ++i) {
        diff[i] = SubS(a[i], b[i]);
        sum[i] = AddS(a[i], b[i]);
    }
    const float sumSq = Dot4(sum, sum);
    const float diffSq = Dot4(diff, diff);
    if (diffSq > sumSq) {
        c = Negated(c);
        for (float &v : aa) v = Negated(v);
    }

    const float om = SubS(kOne, t);
    if (!(AddS(c, kOne) > kNear)) {
        const float s0 = SinF(MulS(om, kQuarterTurn));
        const float s1 = SinF(MulS(t, kQuarterTurn));
        // ORIGINAL-BUG: 0x1a6a96 stores a's third component, unscaled, as the first; the three others are the first
        // three of a s0 + (-a1, a0, -a3, a2) s1 (0x1a6ab9, 0x1a6ac2, 0x1a6ac7), so the fourth is lost.
        const float r1 = SubS(MulS(aa[0], s0), MulS(aa[1], s1));
        const float r2 = AddS(MulS(aa[0], s1), MulS(aa[1], s0));
        const float r3 = SubS(MulS(aa[2], s0), MulS(aa[3], s1));
        out[0] = aa[2];
        out[1] = r1;
        out[2] = r2;
        out[3] = r3;
        return out;
    }

    float k0 = om;
    float k1 = t;
    if (SubS(kOne, c) > kNear) {
        const float angle = static_cast<float>(std::acos(static_cast<double>(c)));
        const float inv = kOne / SinF(angle);
        k0 = MulS(SinF(MulS(om, angle)), inv);
        k1 = MulS(SinF(MulS(angle, t)), inv);
    }
    float r[4];
    for (int i = 0; i < 4; ++i) r[i] = AddS(MulS(k0, aa[i]), MulS(k1, bb[i]));
    for (int i = 0; i < 4; ++i) out[i] = r[i];
    return out;
}

} // namespace nGZCompGeom
