// nGZSceneGraph's look-at and IK helpers (lane 261111i). See the header's "look-at and IK" section.
#include "sg/SGUtilities.h"

#include "compgeom/CompGeom.h"
#include "compgeom/ConvexMath.h"
#include "game/original.h"
#include "gz/cIGZCOM.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "misc/X87.h"
#include "rz/StaticGetters.h"  // GZCOM
#include "rz/StaticGetters2.h" // GetCachedObjectB: the string pool
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimResource.h"
#include "sg/cAnimTarget.h"
#include "sg/cBoneDataExtension.h"
#include "sg/cGeometryBuilder.h" // cIGZPersistSerializable2
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cIKChain.h"
#include "sg/cIKTarget.h"
#include "sg/cSharedChannelCubicKeys.h"
#include "sg/cStringPool.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <string>
#include <string.h> // _stricmp
#include "ifaces/cIAnimTarget.h"
#include "ifaces/cIGZPersistSerializable2.h"

namespace nGZSceneGraph {

namespace {

// ClampLookAngles' limits: .data words 0x1070f1c-0x1070f28, read by nothing else and written by nothing.
constexpr float kPitchLow = std::bit_cast<float>(0xbf63dec4u);  // -51 degrees
constexpr float kPitchHigh = std::bit_cast<float>(0x3f20d97cu); // 36 degrees
constexpr float kYawLimit = std::bit_cast<float>(0x3f9c61aau);  // 70 degrees
constexpr float kRollLimit = std::bit_cast<float>(0x3f32b8c2u); // 40 degrees

using nGZSceneDBAnim::cIAnimResourceConst;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIChoreoRequestAnim;
using nGZSceneDBAnim::cIIKChain;
using nGZSceneDBAnim::cIIKTarget;
using nGZSceneDBAnim::cISharedChannelCubicKeys;

// The look-at subject's head node.
constexpr uint32_t kHeadNodeId = 0xd08f50db;

// An IK target's kind (cIIKTarget::GetFlag): which node it is looked for under.
constexpr uint32_t kKindSelf = 1;  // the caller's node (FindIKTargetNode) or the subject (CanFindIKTargets)
constexpr uint32_t kKindOther = 2; // the request's first target (FindIKTargetNode) or `other` (CanFindIKTargets)
constexpr uint32_t kRootTargetId = 0x6e80a11a;

// The original's scalar operations with their operand order (a NaN pair gives the first operand's NaN, quieted).
using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::DivS;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::Negated;
using nGZCompGeom::convex::SubS;

// cvtps2pd; sqrtsd; cvtsd2ss: the square root in double, a NaN kept as it is (quieted). (The original calls the CRT's
// sqrt only below zero, which a sum of squares never is.)
float Root(float v) { return static_cast<float>(_mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(v)))); }

// The CRT's atan2 (0x831270, on the x87) of two floats widened to double, rounded back to float. A NaN operand comes
// back as itself (quieted); of two, the x87's choice (the larger significand, equal ones the positive).
// Matrix3ToEuler's narrowing: the x87's float store of atan2's st0, under the x87 rounding control (the double
// returned in st0 and cast is stored with fstp dword).
float Atan2(float y, float x)
{
    const double dy = y, dx = x;
    if (dy != dy && dx != dx) return static_cast<float>(nGZCompGeom::convex::X87Pick(dy, dx));
    if (dy != dy) return static_cast<float>(dy);
    if (dx != dx) return static_cast<float>(dx);
    return static_cast<float>(std::atan2(dy, dx));
}

// The same angle as a double (NaN operands as Atan2 picks them).
double Atan2Wide(float y, float x)
{
    const double dy = y, dx = x;
    if (dy != dy && dx != dx) return nGZCompGeom::convex::X87Pick(dy, dx);
    if (dy != dy) return dy;
    if (dx != dx) return dx;
    return std::atan2(dy, dx);
}

// LookAngles' narrowing: atan2's double stored to memory and narrowed by SSE (cvtpd2ps), under MXCSR's rounding, not
// the x87's (lane 261121c: under x87 rounding up and MXCSR nearest the two differ by an ulp).
float Atan2Sse(float y, float x)
{
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(Atan2Wide(y, x))));
}

// Matrix3ToEuler's gimbal threshold: entry 8 of the .data table at 0x10859e8 (read by 0xc643a0, written by nothing):
// 0x387f0000, about 6.08e-5.
constexpr float kEulerEpsilon = std::bit_cast<float>(0x387f0000u);

// A node transform (slots 53 / 54) as nGZCompGeom's rigid transform: the same seven floats (translation, then the
// rotation quaternion), copied by value.
nGZCompGeom::RigidTransform3 ToRigid(const cRigidTransform &t)
{
    static_assert(sizeof(nGZCompGeom::RigidTransform3) == sizeof t.mValues, "transform layouts");
    nGZCompGeom::RigidTransform3 rigid;
    std::memcpy(&rigid, t.mValues, sizeof rigid);
    return rigid;
}

bool HasFlag(cICompositionTreeNode *node, int32_t flag) { return flag >= 0 && node->TestFlag(static_cast<uint32_t>(flag)); }

// A held cell emptied before it is filled again (the cell cleared, then the old pointer Released).
void Drop(cITransformNode *&cell)
{
    if (cITransformNode *old = cell) {
        cell = nullptr;
        old->Release();
    }
}

// The subject's head node's parent and grandparent as transform nodes, counted in the cells. False when one is missing.
bool FindNeck(cICompositionTreeNode *head, cITransformNode *&parent, cITransformNode *&grandparent)
{
    // ORIGINAL-BUG: with no head node the original goes on as though both were found and calls through the empty
    // grandparent cell (a null fault).
    if (!head) return true;
    if (!head->GetParent()) return false;
    cICompositionTreeNode *up = head->GetParent();
    Drop(parent);
    if (!up->QueryInterface(cITransformNode::kIid, reinterpret_cast<void **>(&parent))) return false;
    if (!parent->GetParent()) return false;
    up = parent->GetParent();
    Drop(grandparent);
    return up->QueryInterface(cITransformNode::kIid, reinterpret_cast<void **>(&grandparent));
}

// ShowPlayingAnimations' label colour.
constexpr uint32_t kLabelColour = 0xffffff00;
// MakeIKTargetsFromNames' objects, made through GZCOM: the animation (cAnimResource, viewed as cIAnimResourceConst) in
// the caller's cell, its one target (cAnimTarget's face), a channel per named node (cSharedChannelCubicKeys) and the
// two channel types the channels are set to (cChannelTypeXYZ for the root, cChannelTypeQ for every other node).
constexpr uint32_t kAnimTargetIid = 0xa9de45ae;                                // cIAnimTarget, cAnimTarget's face
constexpr uint32_t kCubicKeysClass = 0x5d35d710, kCubicKeysIid = 0x7d35d70a;   // cISharedChannelCubicKeys
constexpr uint32_t kRootSpaceClass = 0x5b0aff38, kRootSpaceIid = 0xbb0aff2f;   // cChannelTypeXYZ
constexpr uint32_t kBoneSpaceClass = 0x1b115b24, kBoneSpaceIid = 0x1b115b28;   // cChannelTypeQ
constexpr uint32_t kRootSpaceKind = 0xfb5b3383, kBoneSpaceKind = 0x9b5b3506;   // the channels' target words
constexpr uint32_t kNewTargetKind = 1;                                         // the animation target's kind
constexpr uint32_t kRecordBits8To11 = 2;                                       // the animation record's bits 8-11
constexpr uint32_t kEulerOrder = 0x1020100;                                    // QuatToEuler's order word
constexpr float kDegreesPerRadian = std::bit_cast<float>(0x42652ee1u);        // 57.29578
constexpr const char *kSkippedSuffixes[] = {"_grip",   "target_surface", "_ikpole",     "_hair",      "_ikctr",
                                            "control0", "control1",      "control0rot", "control1rot"};

bool CreateObject(uint32_t classId, uint32_t iid, void **out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out)) != 0;
}

// nGZSceneDBAnim::cIChannelType (vftable 0xe62678; src/sg/cChannelType.h): the face a channel's SetTarget takes. Only
// its first slots are named here; nothing in this file calls them.
class cIChannelType {
public:
    virtual uint32_t ComponentCount() = 0; // 0
    virtual uint32_t Count() = 0;          // 1 (0x9dc260)
    virtual uint32_t ByteSize() = 0;       // 2 (0x9dc240)
};

// cIChannelTypeXYZ / cIChannelTypeQ (kRootSpaceIid / kBoneSpaceIid, the part at +0x28 of cChannelTypeXYZ / Q): no slots
// of their own, only the two virtual bases, so a vbptr at +0 whose word 1 is the persist face (the counted cIGZUnknown)
// and word 2 the cIChannelType face.
class cIChannelTypeSpace : public virtual cIGZPersistSerializable2, public virtual cIChannelType {};

// Whether `tag` ends in one of the suffixes the targets leave out (case blind).
bool SkippedName(const char *tag, size_t length)
{
    for (const char *suffix : kSkippedSuffixes) {
        const size_t n = std::strlen(suffix);
        if (length >= n && _stricmp(tag + (length - n), suffix) == 0) return true;
    }
    return false;
}

} // namespace

// 0xc63600
float *QuatInverse(float *out, const float *q)
{
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float norm = AddS(AddS(AddS(MulS(x, x), MulS(y, y)), MulS(z, z)), MulS(w, w));
    const float scale = DivS(1.0f, norm);
    out[0] = MulS(Negated(x), scale);
    out[1] = MulS(Negated(y), scale);
    out[2] = MulS(Negated(z), scale);
    out[3] = MulS(w, scale);
    return out;
}

// 0xc63690
float *QuatMultiply(float *out, const float *a, const float *b)
{
    const float ax = a[0], ay = a[1], az = a[2], aw = a[3];
    const float bx = b[0], by = b[1], bz = b[2], bw = b[3];
    out[0] = SubS(AddS(AddS(MulS(bw, ax), MulS(bx, aw)), MulS(ay, bz)), MulS(az, by));
    out[1] = AddS(AddS(SubS(MulS(by, aw), MulS(bz, ax)), MulS(ay, bw)), MulS(bx, az));
    out[2] = AddS(SubS(AddS(MulS(by, ax), MulS(bz, aw)), MulS(ay, bx)), MulS(bw, az));
    out[3] = SubS(SubS(SubS(MulS(bw, aw), MulS(bx, ax)), MulS(ay, by)), MulS(az, bz));
    return out;
}

// 0xc63380 (lane 261111k)
float *QuatRotate(float *out, const float *v, const float *q)
{
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float yy = MulS(y, y), xx = MulS(x, x), ww = MulS(w, w), zz = MulS(z, z);
    const float vz = v[2];
    const float yx = MulS(y, x), zx = MulS(z, x), wx = MulS(w, x), zy = MulS(z, y), wz = MulS(w, z);
    const float wwMinusXx = SubS(ww, xx);
    const float wy = MulS(w, y);
    const float vy = v[1];
    const float vz2 = AddS(vz, vz), vy2 = AddS(vy, vy);
    const float vx = v[0];
    const float vx2 = AddS(vx, vx);
    out[0] = AddS(AddS(MulS(SubS(SubS(AddS(ww, xx), yy), zz), vx), MulS(SubS(yx, wz), vy2)), MulS(AddS(wy, zx), vz2));
    out[1] = AddS(AddS(MulS(SubS(AddS(wwMinusXx, yy), zz), vy), MulS(AddS(wz, yx), vx2)), MulS(SubS(zy, wx), vz2));
    out[2] = AddS(AddS(MulS(AddS(zy, wx), vy2), MulS(SubS(zx, wy), vx2)), MulS(AddS(SubS(wwMinusXx, yy), zz), vz));
    return out;
}

namespace {

// The two functions below change and read MXCSR (SinCos87Float), so the compiler must keep their floating point where
// it is written.
#pragma fenv_access(on)

// A result the x87 stores as a float (fstp dword): rounded by the thread's x87 rounding control (fsincos rounds its
// extended result the same way first, which a directed rounding composes with), not SSE's. `v` is the true value
// rounded to double; `below` says the true value lies under v when v itself is exact to double precision (cos(x)
// rounds to 1 and sin(x) to x for tiny x != 0, where the x87's extended result still falls short of them).
float Float87(double v, int below)
{
    float f = static_cast<float>(v); // nearest
    if (v != v) return f;
    // -1: the true value is below double(f), +1 above, 0 on it.
    const int side = double(f) > v ? -1 : double(f) < v ? 1 : below;
    switch (x87::ControlWord() & 0xc00) {
    case 0x400: // down
        if (side < 0) f = std::nextafter(f, -INFINITY);
        break;
    case 0x800: // up
        if (side > 0) f = std::nextafter(f, INFINITY);
        break;
    case 0xc00: // toward zero
        if (f != 0.0f && (f > 0.0f ? side < 0 : side > 0)) f = std::nextafter(f, 0.0f);
        break;
    }
    return f;
}

// x87 fsincos of a float (the original loads it with fld and stores both results as floats). The x87 ignores precision
// control here, not its rounding control (Float87). A NaN comes back quieted in both; an infinity gives the default
// NaN in both. From 2^63 up the x87 leaves the operand unreduced and pushes nothing: the "cosine" store takes the
// operand itself and the "sine" store pops an empty register (the default NaN; the x87 stack is left one short, not
// reproduced). Below that the toolchain's double sine and cosine rounded to float: the x87 reduces by a 66-bit pi,
// which agrees to float precision while the operand's reduction error (about |x| * 2^-66) stays far under a float ulp
// of the result, that is for |x| below about 2^20. The x87 does not look at SSE's rounding mode, and the toolchain's
// sine, cosine and conversions do: they run at round-to-nearest, and MXCSR (mode and flags) is left as it came.
void SinCos87Float(float x, float &s, float &c)
{
    constexpr float kDefaultNaN = std::bit_cast<float>(0xffc00000u);
    const uint32_t bits = std::bit_cast<uint32_t>(x);
    const uint32_t magnitude = bits & 0x7fffffffu;
    if (magnitude > 0x7f800000u) {
        s = c = std::bit_cast<float>(bits | 0x00400000u);
    } else if (magnitude == 0x7f800000u) {
        s = c = kDefaultNaN;
    } else if (magnitude >= 0x5f000000u) { // 2^63
        c = x;
        s = kDefaultNaN;
    } else {
        const unsigned csr = _mm_getcsr();
        _mm_setcsr(csr & ~0x6000u);
        const double sine = std::sin(double(x)), cosine = std::cos(double(x));
        // |sin x| < |x| and cos x < 1 for x != 0.
        s = Float87(sine, x != 0.0f && sine == double(x) ? (x > 0.0f ? -1 : 1) : 0);
        c = Float87(cosine, x != 0.0f && cosine == 1.0 ? -1 : 0);
        _mm_setcsr(csr);
    }
}

#pragma fenv_access(off)

} // namespace

void SinCos87(float x, float &s, float &c)
{
    SinCos87Float(x, s, c);
}

// 0xc63510 (lane 261111k)
float *QuatFromAxisAngle(float *out, const float *axis, int32_t stride, float angle)
{
    float s, c;
    SinCos87(MulS(angle, 0.5f), s, c);
    const float x = axis[0], y = axis[stride], z = axis[stride * 2];
    const float sum = AddS(AddS(MulS(x, x), MulS(y, y)), MulS(z, z));
    // cvtps2pd; sqrtsd (the CRT's sqrt only below zero, which a sum of squares never is); 1.0 / it in double.
    const double length = _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(double(sum))));
    const float scale = MulS(static_cast<float>(_mm_cvtsd_f64(_mm_div_sd(_mm_set_sd(1.0), _mm_set_sd(length)))), s);
    out[0] = MulS(x, scale);
    out[1] = MulS(y, scale);
    out[3] = c;
    out[2] = MulS(z, scale);
    return out;
}

// 0xc63b20
void QuatToMatrix3(float *m, int32_t stride, const float *q)
{
    const float x = q[0], y = q[1], w = q[3], z = q[2];
    const float xx = MulS(x, x), wx = MulS(w, x), yy = MulS(y, y), zz = MulS(z, z), zx = MulS(z, x), zy = MulS(z, y);
    const float ww = MulS(w, w), yx = MulS(y, x), wz = MulS(w, z), wy = MulS(w, y);
    m[0] = SubS(SubS(AddS(ww, xx), yy), zz);
    const float a = AddS(wz, yx), b = SubS(yx, wz);
    m[stride] = AddS(a, a);
    const float c = SubS(zx, wy), d = AddS(wy, zx);
    m[stride * 2] = AddS(c, c);
    m[1] = AddS(b, b);
    const float e = SubS(ww, xx);
    m[stride + 1] = SubS(AddS(e, yy), zz);
    const float f = AddS(zy, wx), g = SubS(zy, wx);
    m[stride * 2 + 1] = AddS(f, f);
    m[2] = AddS(d, d);
    m[stride + 2] = AddS(g, g);
    m[stride * 2 + 2] = AddS(SubS(e, yy), zz);
}

// 0xc63c50
float *Matrix3ToEuler(float *out, const float *m, uint32_t order)
{
    const uint32_t i = order & 0xff, j = (order >> 8) & 0xff, h = (order >> 16) & 3;
    out[3] = std::bit_cast<float>(order);
    float last = 0.0f;
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    float first;
    if ((order & 3) == h) { // a repeated axis (i, j, i): k from bits 20-21
        const uint32_t k = (order >> 20) & 3;
        const float a = m[3 * i + j], b = m[3 * i + k];
        const float s = Root(AddS(MulS(b, b), MulS(a, a)));
        out[1] = Atan2(s, m[4 * i]);
        if (kEulerEpsilon >= std::fabs(s)) {
            first = Atan2(Negated(m[3 * j + k]), m[4 * j]);
        } else {
            first = Atan2(m[3 * i + j], m[3 * i + k]);
            out[0] = first;
            last = Atan2(m[3 * j + i], Negated(m[3 * k + i]));
        }
    } else { // three axes (i, j, k = h)
        const uint32_t k = h;
        const float a = m[3 * j + i], b = m[4 * i];
        const float c = Root(AddS(MulS(a, a), MulS(b, b)));
        out[1] = Atan2(Negated(m[3 * k + i]), c);
        if (kEulerEpsilon >= std::fabs(c)) {
            last = 0.0f;
            first = Atan2(Negated(m[3 * j + k]), m[4 * j]);
        } else {
            first = Atan2(m[3 * k + j], m[4 * k]);
            out[0] = first;
            last = Atan2(m[3 * j + i], m[4 * i]);
        }
    }
    // The sign: the order's top byte (signed), as stored in out[3] above.
    const float sign = static_cast<float>(static_cast<int8_t>(order >> 24));
    out[0] = MulS(sign, first);
    out[1] = MulS(sign, out[1]);
    out[2] = MulS(sign, last);
    return out;
}

// 0xc63af0
float *QuatToEuler(float *out, const float *q, uint32_t order)
{
    float m[9];
    QuatToMatrix3(m, 3, q);
    Matrix3ToEuler(out, m, order);
    return out;
}

namespace {

// 1.0 / the double root of a float, rounded to float (cvtps2pd; sqrtsd; divsd from 1.0; cvtpd2ps). The CRT's sqrt
// below zero is never reached: the callers pass sums of squares.
float InverseRoot(float v)
{
    const __m128d root = _mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(double(v)));
    return static_cast<float>(_mm_cvtsd_f64(_mm_div_sd(_mm_set_sd(1.0), root)));
}

} // namespace

// 0xc63790 (lane 261111l)
float *QuatSlerp(float *out, float t, const float *a, const float *b)
{
    const float b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const float a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const float dot = AddS(AddS(AddS(MulS(b0, a0), MulS(b1, a1)), MulS(b2, a2)), MulS(b3, a3));
    const int32_t sign = std::bit_cast<int32_t>(dot) >= 0 ? 1 : -1;
    const float absDot = std::bit_cast<float>(std::bit_cast<uint32_t>(dot) & 0x7fffffffu);
    constexpr float kSlerpLimit = std::bit_cast<float>(0x3f733333u); // 0.95f, .rdata 0xe64e88
    float r0, r1, r2, r3;
    if (kSlerpLimit > absDot) {
        const float c2 = SubS(b2, MulS(a2, dot)), c3 = SubS(b3, MulS(a3, dot));
        const float c0 = SubS(b0, MulS(a0, dot)), c1 = SubS(b1, MulS(a1, dot));
        // |dot| < 0.95 here, so 1 - dot * dot is positive and both atan2 operands are finite.
        const double s = _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(double(SubS(1.0f, MulS(dot, dot))))));
        const double angle = std::atan2(s, double(absDot));
        float sinv, cosv;
        SinCos87(static_cast<float>(_mm_cvtsd_f64(_mm_mul_sd(_mm_set_sd(angle), _mm_set_sd(double(t))))), sinv, cosv);
        const float sc = MulS(static_cast<float>(sign), cosv);
        const float sum = AddS(AddS(AddS(MulS(c1, c1), MulS(c0, c0)), MulS(c2, c2)), MulS(c3, c3));
        const float k = MulS(InverseRoot(sum), sinv);
        r3 = AddS(MulS(sc, a3), MulS(k, c3));
        r2 = AddS(MulS(k, c2), MulS(sc, a2));
        r1 = AddS(MulS(k, c1), MulS(sc, a1));
        r0 = AddS(MulS(k, c0), MulS(sc, a0));
    } else {
        const float u = MulS(SubS(1.0f, t), static_cast<float>(sign));
        const float n1 = AddS(MulS(a1, u), MulS(b1, t));
        const float n0 = AddS(MulS(a0, u), MulS(b0, t));
        const float n2 = AddS(MulS(a2, u), MulS(b2, t));
        const float n3 = AddS(MulS(a3, u), MulS(b3, t));
        const float r = InverseRoot(AddS(AddS(AddS(MulS(n1, n1), MulS(n0, n0)), MulS(n2, n2)), MulS(n3, n3)));
        r3 = MulS(r, n3);
        r2 = MulS(r, n2);
        r1 = MulS(r, n1);
        r0 = MulS(r, n0);
    }
    out[0] = r0;
    out[1] = r1;
    out[2] = r2;
    out[3] = r3;
    return out;
}

// 0xc64040 (lane 261111l)
void Matrix3RotationX(float *m, int32_t stride, float angle)
{
    float s, c;
    SinCos87(angle, s, c);
    m[0] = 1.0f;
    m[stride] = 0.0f;
    m[stride * 2] = 0.0f;
    m[1] = 0.0f;
    m[stride + 1] = c;
    m[stride * 2 + 1] = s;
    m[2] = 0.0f;
    m[stride + 2] = Negated(s);
    m[stride * 2 + 2] = c;
}

// 0xc640c0 (lane 261111l)
void Matrix3RotationY(float *m, int32_t stride, float angle)
{
    float s, c;
    SinCos87(angle, s, c);
    m[0] = c;
    m[stride] = 0.0f;
    m[stride * 2] = Negated(s);
    m[1] = 0.0f;
    m[stride + 1] = 1.0f;
    m[stride * 2 + 1] = 0.0f;
    m[2] = s;
    m[stride + 2] = 0.0f;
    m[stride * 2 + 2] = c;
}

// 0xc64140 (lane 261111l)
void Matrix3Multiply(float *out, const float *a, const float *b)
{
    float x[9], y[9];
    std::memcpy(x, a, sizeof x);
    std::memcpy(y, b, sizeof y);
    // Each sum starts from +0 (a real add: -0 products give +0) and keeps the original's operand order per product.
    auto sum = [](float p0, float p1, float p2) { return AddS(AddS(AddS(p0, 0.0f), p1), p2); };
    float r[9];
    r[8] = sum(MulS(y[6], x[2]), MulS(y[7], x[5]), MulS(y[8], x[8]));
    r[7] = sum(MulS(x[1], y[6]), MulS(x[4], y[7]), MulS(y[8], x[7]));
    r[6] = sum(MulS(x[0], y[6]), MulS(y[7], x[3]), MulS(x[6], y[8]));
    r[5] = sum(MulS(x[2], y[3]), MulS(x[5], y[4]), MulS(x[8], y[5]));
    r[4] = sum(MulS(x[1], y[3]), MulS(x[4], y[4]), MulS(y[5], x[7]));
    r[3] = sum(MulS(x[0], y[3]), MulS(y[4], x[3]), MulS(x[6], y[5]));
    r[2] = sum(MulS(y[0], x[2]), MulS(x[5], y[1]), MulS(x[8], y[2]));
    r[1] = sum(MulS(y[0], x[1]), MulS(x[4], y[1]), MulS(x[7], y[2]));
    r[0] = sum(MulS(y[0], x[0]), MulS(y[1], x[3]), MulS(x[6], y[2]));
    for (int i = 8; i >= 0; --i) out[i] = r[i];
}

namespace {

// The .data table 0xc643a0 reads (0x10859e8, 24 words, written by nothing): (2^i - 1) * 2^-22, exact in float.
constexpr float ToleranceEntry(int i) { return static_cast<float>(double((1u << i) - 1u) / 4194304.0); }
constexpr float kTolerances[24] = {
    ToleranceEntry(0),  ToleranceEntry(1),  ToleranceEntry(2),  ToleranceEntry(3),  ToleranceEntry(4),
    ToleranceEntry(5),  ToleranceEntry(6),  ToleranceEntry(7),  ToleranceEntry(8),  ToleranceEntry(9),
    ToleranceEntry(10), ToleranceEntry(11), ToleranceEntry(12), ToleranceEntry(13), ToleranceEntry(14),
    ToleranceEntry(15), ToleranceEntry(16), ToleranceEntry(17), ToleranceEntry(18), ToleranceEntry(19),
    ToleranceEntry(20), ToleranceEntry(21), ToleranceEntry(22), ToleranceEntry(23)};
static_assert(std::bit_cast<uint32_t>(kTolerances[8]) == 0x387f0000u);
static_assert(std::bit_cast<uint32_t>(kTolerances[23]) == 0x3ffffffeu);

} // namespace

// 0xc643a0 (lane 261111l)
float ToleranceForBits(int32_t bits) { return kTolerances[bits]; }

// 0xae43c0
bool ClampLookAngles(const float *in, float *out)
{
    // The copy as the original makes it (the first two words read together, then the third), so an `out` overlapping
    // `in` ends up the same; the limits then test what `in` holds after the copy.
    uint32_t first[2];
    std::memcpy(first, in, sizeof first);
    std::memcpy(out, first, sizeof first);
    uint32_t third;
    std::memcpy(&third, in + 2, sizeof third);
    std::memcpy(out + 2, &third, sizeof third);
    bool held = false;
    const float pitch = in[0];
    if (kPitchLow > pitch) {
        out[0] = kPitchLow;
        held = true;
    } else if (pitch > kPitchHigh) {
        out[0] = kPitchHigh;
        held = true;
    }
    const float yaw = in[1];
    if (-kYawLimit > yaw) {
        out[1] = -kYawLimit;
        held = true;
    } else if (yaw > kYawLimit) {
        out[1] = kYawLimit;
        held = true;
    }
    const float roll = in[2];
    if (-kRollLimit > roll) {
        out[2] = -kRollLimit;
        return true;
    }
    if (roll > kRollLimit) {
        out[2] = kRollLimit;
        return true;
    }
    return held;
}

// 0xae4780
void LookAngles(bool yUp, const float *d, float *out)
{
    const float xx = MulS(d[0], d[0]);
    if (yUp) {
        const float length = Root(AddS(xx, MulS(d[2], d[2])));
        out[0] = Atan2Sse(Negated(d[1]), length);
        out[1] = Atan2Sse(d[0], d[2]); // read again: `out` may be `d`
    } else {
        const float length = Root(AddS(xx, MulS(d[1], d[1])));
        out[0] = Atan2Sse(Negated(d[2]), length);
        out[1] = Atan2Sse(Negated(d[0]), d[1]);
    }
    out[2] = 0.0f;
}

// 0xae4490
bool CanLookAt(cIChoreoQueue *subject, cICompositionTreeNode *frame, const float *point)
{
    const bool able = subject->HasSkeleton();
    const bool yUp = LookAtClassIsNotDefault(subject);
    cICompositionTreeNode *const head = subject->IKTargetNodeConst(static_cast<int32_t>(kHeadNodeId));
    cITransformNode *parent = nullptr, *grandparent = nullptr;
    bool canLook = false;
    if (able && FindNeck(head, parent, grandparent)) {
        // The neck: the grandparent's world transform moved to the parent's position and turned by the subject's turn.
        nGZCompGeom::RigidTransform3 neck = ToRigid(grandparent->GetWorldTransform());
        const cRigidTransform local = parent->GetLocalTransform();
        nGZCompGeom::Vec3 at{local.mValues[0], local.mValues[1], local.mValues[2]};
        neck.TransformPoint(&at);
        neck.translation = at;
        float turned[4];
        QuatMultiply(turned, neck.rotation, subject->HeadLocalTransform()->rotation);
        std::memcpy(neck.rotation, turned, sizeof turned);
        nGZCompGeom::RigidTransform3 inverse = neck;
        inverse.Invert();

        // The point in the neck's frame.
        nGZCompGeom::RigidTransform3 target = ToRigid(frame->GetWorldTransform());
        nGZCompGeom::Vec3 p{point[0], point[1], point[2]};
        target.TransformPoint(&p);
        target.translation = p;
        target.Compose(&inverse);

        const float direction[3] = {target.translation.x, target.translation.y, target.translation.z};
        float angles[3], held[3];
        LookAngles(yUp, direction, angles);
        canLook = !ClampLookAngles(angles, held);
    }
    if (grandparent) grandparent->Release();
    if (parent) parent->Release();
    return canLook;
}

// 0xae75c0
cITransformNode *FindNodeByNameConst(const char *name, cICompositionTreeNode *node, int32_t skipFlag)
{
    cITransformNode *held = nullptr;
    cITransformNode *found = nullptr;
    const char *tag;
    if (node->QueryInterface(cITransformNode::kIid, reinterpret_cast<void **>(&held)) &&
        (tag = GetNodeTag(node)) != nullptr && _stricmp(tag, name) == 0) {
        found = held;
    } else {
        const cChildRange children = node->GetChildrenConst();
        for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd;
             child = child->GetNextSiblingConst()) {
            if (HasFlag(child, skipFlag)) continue;
            if ((found = FindNodeByNameConst(name, child, skipFlag)) != nullptr) break;
        }
    }
    if (held) held->Release();
    return found;
}

// 0xae76f0
cITransformNode *FindNodeByTagCrc(uint32_t crc, cICompositionTreeNode *node, int32_t skipFlag)
{
    cITransformNode *held = nullptr;
    cITransformNode *found = nullptr;
    bool match = false;
    if (node->QueryInterface(cITransformNode::kIid, reinterpret_cast<void **>(&held))) {
        cIStringPool *const pool = static_cast<cIStringPool *>(GetCachedObjectB());
        match = pool->GetCrc(node->GetTagHandle()) == crc;
    }
    if (match) {
        found = held;
    } else {
        const cChildRange children = node->GetChildren();
        for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
            if (HasFlag(child, skipFlag)) continue;
            if ((found = FindNodeByTagCrc(crc, child, skipFlag)) != nullptr) break;
        }
    }
    if (held) held->Release();
    return found;
}

// 0xae37c0
bool FindIKTargetNode(cICompositionTreeNode *owner, cIChoreoRequestAnim *rig, cIIKTarget *target, uint32_t *id,
                      cICompositionTreeNode **node, void **bone)
{
    *node = nullptr;
    *bone = nullptr;
    const uint32_t kind = target->GetFlag();
    if (kind == kKindOther) {
        if (!rig->TargetCount()) return false;
        // The request's first target is a scene node.
        *node = static_cast<cICompositionTreeNode *>(rig->Target(0));
    } else if (kind == kKindSelf) {
        *node = owner;
    }
    if (!*node) return true;

    cIChoreoRequest *const request = rig;
    const bool mirrored = request->IsMirrored();
    auto nameId = [&] { return mirrored ? target->GetCrc2() : target->GetCrc1(); };
    const uint32_t first = nameId();
    if (first == 0) {
        (*node)->FindExtension(cIBoneDataExtension::kIid, bone, nullptr);
        return *node != nullptr;
    }
    if (first == kRootTargetId) {
        *id = first;
        (*node)->FindExtension(cIBoneDataExtension::kIid, bone, nullptr);
        return true;
    }
    // (The original also makes an empty cRZString here and destroys it unused: nothing to see from outside.)
    *id = nameId(); // asked again
    if (void *const face = AnimatedFaceOf(*node)) {
        // The animated face is the node's choreography queue: the first id, not the stored one.
        cIBoneDataExtension *boneData = nullptr;
        *node = static_cast<cIChoreoQueue *>(face)->IKTargetPair(static_cast<int32_t>(first), &boneData);
        *bone = boneData;
        return *node != nullptr;
    }
    cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(request->Node());
    *node = FindNodeByTagCrc(*id, *node, queue->SkipFlag());
    if (*node) (*node)->FindExtension(cIBoneDataExtension::kIid, bone, nullptr);
    return *node != nullptr;
}

// 0xae3fb0
bool CanFindIKTargets(cIChoreoQueue *subject, cICompositionTreeNode *other, cIAnimResourceConst *resource,
                      bool mirrored, bool *otherMissing)
{
    cICompositionTreeNode *model = nullptr;
    subject->GetOwner()->QueryInterface(cICompositionTreeNode::kIid, reinterpret_cast<void **>(&model));
    cIChoreoQueue *const otherQueue = other ? static_cast<cIChoreoQueue *>(AnimatedFaceOf(other)) : nullptr;

    // Every IK target of every chain of every animation target must have its node.
    const auto check = [&]() -> bool {
        const uint32_t animTargetCount = resource->TargetCount();
        for (uint32_t i = 0; i < animTargetCount; ++i) {
            ifaces::cIAnimTarget *const animTarget = resource->GetTarget(i);
            const uint32_t chainCount = animTarget->ChainsCount();
            for (uint32_t j = 0; j < chainCount; ++j) {
                cIIKChain *const chain = static_cast<cIIKChain *>(animTarget->ChainsAt(j));
                // The subject node the chain hangs from.
                const uint32_t at = mirrored ? chain->GetSwappedName8Crc() : chain->GetName8Crc();
                if (at != 0 && !subject->IKTargetNodeConst(static_cast<int32_t>(at))) {
                    *otherMissing = false;
                    return false;
                }
                const uint32_t targetCount = chain->GetTargetCount();
                for (uint32_t k = 0; k < targetCount; ++k) {
                    cIIKTarget *const target = chain->GetTargetAt(k);
                    const uint32_t kind = target->GetFlag();
                    cIChoreoQueue *finder; // the queue whose IK target nodes are looked through, if any
                    if (kind == kKindOther) {
                        if (!other) {
                            *otherMissing = true;
                            return false;
                        }
                        finder = otherQueue;
                    } else if (kind == kKindSelf) {
                        if (!model) continue;
                        finder = subject;
                    } else {
                        continue;
                    }
                    const uint32_t id = mirrored ? target->GetCrc2() : target->GetCrc1();
                    if (id == 0) continue;
                    if (id == kRootTargetId) return true;
                    cICompositionTreeNode *found;
                    if (finder) {
                        found = finder->IKTargetNodeConst(static_cast<int32_t>(id));
                    } else {
                        // Only `other` with no animated face: by the target's name.
                        // ORIGINAL-BUG: a null name is copied all the same (a null fault in the copy).
                        const std::string name(mirrored ? target->GetSwappedName() : target->GetName());
                        found = FindNodeByNameConst(name.c_str(), other, subject->SkipFlag());
                    }
                    if (!found) {
                        *otherMissing = kind == kKindOther;
                        return false;
                    }
                }
            }
        }
        return true;
    };
    const bool result = check();
    if (model) model->Release();
    return result;
}

// 0xae2e70
void ShowPlayingAnimations(cICompositionTreeNode *node, const char *display)
{
    cIChoreoQueue *queue = nullptr;
    if (node->FindExtension(cIChoreoQueue::kIid, reinterpret_cast<void **>(&queue), nullptr)) {
        ClearNodeTextLabels(node, display);
        const uint32_t tagColour = kLabelColour;
        AddNodeTextLabel(node, display, &tagColour, GetNodeTag(node));
        const int32_t count = queue->RequestCount();
        for (int32_t i = 0; i < count; ++i) {
            cIChoreoRequest *const request = queue->RequestAt(i);
            if (!request) continue;
            request->AddRef();
            if (request->HasStarted() && !request->IsDone()) {
                cIChoreoRequestAnim *clip = nullptr;
                if (request->QueryInterface(cIChoreoRequestAnim::kIid, reinterpret_cast<void **>(&clip))) {
                    auto *const resource = static_cast<nGZSceneDBAnim::cIAnimResource *>(clip->Animation());
                    const char *const name = resource ? resource->GetName() : nullptr;
                    if (name && *name) {
                        const uint32_t colour = kLabelColour;
                        AddNodeTextLabel(node, display, &colour, name);
                    }
                }
                if (clip) clip->Release();
            }
            request->Release();
        }
    }
    if (queue) queue->Release();
}

// 0xae6290
bool MakeIKTargetsFromNames(cIChoreoQueue *animatable, void **out)
{
    CreateObject(nGZSceneDBAnim::cAnimResource::kTypeId, cIAnimResourceConst::kIid, out);
    ifaces::cIAnimTarget *animTarget = nullptr;
    CreateObject(nGZSceneDBAnim::cAnimTarget::kTypeId, kAnimTargetIid, reinterpret_cast<void **>(&animTarget));
    // ORIGINAL-BUG: neither creation is checked: a failed one faults on the calls that follow.
    cIAnimResourceConst *const animation = static_cast<cIAnimResourceConst *>(*out);
    animation->AddTarget(animTarget);
    animTarget->SetKind(kNewTargetKind);
    animation->SetWord0AsFloat(0.0f);
    animation->SetRecordField8Bits8To11(kRecordBits8To11);

    bool result = false;
    cICompositionTreeNode *model = nullptr;
    // (The owner is asked twice: once for the test, once for the model.)
    if (animatable->GetOwner() &&
        animatable->GetOwner()->QueryInterface(cICompositionTreeNode::kIid, reinterpret_cast<void **>(&model))) {
        cIChannelTypeSpace *rootSpace = nullptr;
        CreateObject(kRootSpaceClass, kRootSpaceIid, reinterpret_cast<void **>(&rootSpace));
        cICompositionTreeNode *const root = animatable->Skeleton();
        cIChannelTypeSpace *boneSpace = nullptr;
        CreateObject(kBoneSpaceClass, kBoneSpaceIid, reinterpret_cast<void **>(&boneSpace));
        // The walk's parent bone data, or null (FirstIKTarget and NextIKTarget always write it).
        cIBoneDataExtension *parentBone = nullptr;
        for (cICompositionTreeNode *node = animatable->FirstIKTarget(&parentBone); node;
             node = animatable->NextIKTarget(&parentBone)) {
            const char *const tag = GetNodeTag(node);
            if (!tag) continue;
            const size_t length = std::strlen(tag);
            if (length == 0 || SkippedName(tag, length)) continue;

            cISharedChannelCubicKeys *channel = nullptr;
            CreateObject(kCubicKeysClass, kCubicKeysIid, reinterpret_cast<void **>(&channel));
            // ORIGINAL-BUG: a failed creation is called through null.
            float values[3];
            if (node == root) {
                // The root's channel: its translation.
                channel->SetTarget(static_cast<cIChannelType *>(rootSpace), kRootSpaceKind);
                cRigidTransform local = node->GetLocalTransform();
                std::memcpy(values, local.Translation(), sizeof values);
            } else {
                // Every other node's: its rotation relative to its parent bone's, as Euler angles in degrees.
                channel->SetTarget(static_cast<cIChannelType *>(boneSpace), kBoneSpaceKind);
                cRigidTransform local = node->GetLocalTransform();
                float rotation[4];
                std::memcpy(rotation, local.mValues + 3, sizeof rotation);
                if (parentBone) {
                    float inverse[4];
                    QuatInverse(inverse, parentBone->GetQuaternion());
                    QuatMultiply(rotation, inverse, rotation);
                }
                float euler[3];
                QuatToEuler(euler, rotation, kEulerOrder);
                for (int i = 0; i < 3; ++i) values[i] = MulS(euler[i], kDegreesPerRadian);
            }
            channel->SetName(tag);
            for (uint32_t axis = 0; axis < 3; ++axis) channel->ReserveKeys(1, axis);
            for (uint32_t axis = 0; axis < 3; ++axis) channel->AddKey(0.0f, values[axis], 0.0f, 0.0f, axis, true);
            channel->SetReplacesBase(true);
            channel->IsConstant(); // (the answer is not used)
            animTarget->AddChannel(channel);
            if (channel) channel->Release();
        }
        result = animTarget->ChannelsCount() != 0;
        if (boneSpace) boneSpace->Release();
        if (rootSpace) rootSpace->Release();
    }
    if (model) model->Release();
    if (animTarget) As<ifaces::cIGZPersistSerializable2>(animTarget)->Release();
    return result;
}

} // namespace nGZSceneGraph
