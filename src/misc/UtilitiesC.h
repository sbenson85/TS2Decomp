#pragma once
#include <cstdint>

#include "rz/MessageIdSet.h"
#include "rz/Singleton_20ddfb.h"

namespace math {
struct Quaternion; // misc/Quaternion.h
}

class cIGZMessageServer2;
class cIGZMessageTarget2;

// Helpers of the UtilitiesC group. RVAs are 1.18.0.187. Most owners are not identified; the names
// say what each function does.

// A holder with a single object pointer, filled by the service object through one of two queries
// with their own identifiers. The same 4-byte layout as ServiceHolder and ScopedRef.
struct ServiceQueryHolder {
    void *mObject;

    // 0x20dbd8 (__thiscall, ret 0): clears mObject, queries the service with the identifiers
    // 0xa417445e (first parameter) and 0x5a4 (second), output mObject. Returns this. Nothing happens
    // beyond the clear when there is no service object.
    ServiceQueryHolder *QueryWithIdsA();

    // 0x2365e3 (__thiscall, ret 0): as QueryWithIdsA, with the identifiers 0xcba95d2d (first) and
    // 0x4ba8123a (second).
    ServiceQueryHolder *QueryWithIdsB();

    // 0x20dbb3 (__thiscall, ret 0): as QueryWithIdsA, with the identifiers 0xc2c2eb0f (first) and
    // 0x22c2eb1f (second); the query GetCachedServiceObjectB (0x9c5baa) makes into its local.
    ServiceQueryHolder *QueryWithIdsC();

    // Lets go of the queried reference: ScopedRef::ReleaseObject (0x1cbd79) on the same 4-byte holder. mObject is
    // not cleared.
    void ReleaseObject() { ScopedRef{mObject}.ReleaseObject(); }
};

static_assert(sizeof(ServiceQueryHolder) == 4, "ServiceQueryHolder layout");

// 0x2366b8 (__cdecl, no arguments): returns game global 0x10cc648 (a cached object). When it is null,
// the object is queried with ServiceQueryHolder::QueryWithIdsB (0x2365e3), stored in the global, and
// the local reference is released with ScopedRef::ReleaseObject (0x1cbd79). Re-reads the global.
void *GetCachedServiceObjectC();

// 0x9c5bd6 (__cdecl, no arguments): the same as GetCachedServiceObjectC with the cache global 0x10f51ac
// and ServiceQueryHolder::QueryWithIdsA (0x20dbd8).
void *GetCachedServiceObjectD();

// A 3x3 matrix with a translation, as stored in an object: the flags word at +0 (not touched here), the
// matrix at +4 (row-major, nine floats) and the translation at +0x28.
struct AffineTransform3 {
    uint32_t mFlags; // nGZCompGeom transform flags word; unused by TransformPoint
    float mMatrix[9];
    float mOffset[3];

    // 0x19c820 (__thiscall, ret 8): out = matrix * in + offset, in single precision. Operands are
    // read before out is written, so out may be in. Each component is computed as
    // ((y*m[i][1] + x*m[i][0]) + z*m[i][2]) + offset[i].
    void TransformPoint(float *out, const float *in) const;

    // 0x19d130 (__thiscall, ret 8): the frame's rotation from the quaternion q, times `scale`. The flags keep bit 0 and
    // get bit 1 (rotation); the matrix is q's rotation matrix, and when `scale` is not nearly 1 (its ordered ulp difference
    // outside [-32, 31]: nGZCompGeom::NearlyEqual) bit 2 (scaled) is set and all nine elements are multiplied by it. The offset is
    // not touched.
    void SetRotationAndScale(const math::Quaternion *q, float scale);

    // 0x19d1f0 (__thiscall, ret 0xc): the frame's matrix becomes the diagonal scale (x, y, z) (Matrix3x3::MakeScale,
    // 0x1a5810). The flags keep bit 0 and get 0xc (bits 2 and 3, the rotation bit 1 is cleared). The offset is not touched.
    void SetScale(float x, float y, float z);
};

static_assert(sizeof(AffineTransform3) == 0x34, "AffineTransform3 layout");
