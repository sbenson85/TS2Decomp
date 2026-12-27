#pragma once
// The image's look-at rotation (lane 261127d; called by the camera-man controller's view and the Sims 1 style motion).

#include "compgeom/CompGeom.h"

namespace nGZCompGeom {

// 0x1a50c0 (__cdecl, returns `out`): the row-major 3x3 rotation whose columns are the side, forward and up axes of a
// camera looking along `direction` with `up` above. The forward axis is the direction normalised; the up's part across it
// is normalised, the side axis is that cross the forward axis, and the up axis is the forward cross the side, each
// normalised. An up within 0.999 (as a cosine) of the forward axis or its opposite is replaced by a perpendicular in a
// coordinate plane. Every product, sum and difference keeps the original's operand order (NaN pairs), each length's
// square root is taken in double.
float *__cdecl LookMatrix(float *out, const Vec3 *direction, const Vec3 *up);

} // namespace nGZCompGeom
