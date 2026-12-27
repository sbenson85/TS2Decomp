#pragma once

// nGZCompGeom's quaternion slerp (lane 261118c, row AN-2f; RVA 1.18.0.187), beside Dot4 0x1a6840 (compgeom/Rigid.h).
namespace nGZCompGeom {

// 0x1a6890 (__cdecl: out, t, a, b; returns out): the quaternion from a (t = 0) to b (t = 1), in SSE single precision with
// the original's operand order. a is negated first when |a - b|^2 > |a + b|^2 (ordered; both by Dot4) so the shorter arc
// is taken. Then, by the (possibly negated) inline dot product c:
//   - !(c + 1 > 0.001): nearly opposite (or a NaN): a turned a quarter turn in its own plane (sin of (1 - t) pi/2 and of
//     t pi/2), with the first component not scaled (ORIGINAL-BUG, see QuatSlerp4.cpp);
//   - !(1 - c > 0.001): nearly equal: (1 - t) a + t b;
//   - otherwise the slerp: sin((1 - t) w) / sin(w) a + sin(w t) / sin(w) b, w = acos(c) as a float.
// The libm acos and sin run in double on float arguments; every input is read before out is written (out may be a or b).
float *__cdecl QuatSlerp4(float *out, float t, const float *a, const float *b);

} // namespace nGZCompGeom
