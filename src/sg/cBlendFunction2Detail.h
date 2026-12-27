#pragma once
// Helpers shared by cBlendFunction2's three source files (lane 261119b): the SSE scalar operations in the original's
// operand order, the x87 steps, and the piece's slots whose st0 a body keeps (a double, not the interface's float).
#include "sg/cBlendFunction2.h"

#include "game/vtable.h"
#include "sg/cChannelUberSampling.h" // uber::X87Rounding, X87Result, X87Add (and fenv_access on)

#include <bit>
#include <cstring>
#include <emmintrin.h>
#include "ifaces/cIBlendInterval.h"

namespace nGZSceneDBAnim::bf2 {

// ---- SSE scalar arithmetic: of two NaNs the first operand's, quieted ----
inline float QuietNaN(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits |= 0x00400000u;
    std::memcpy(&v, &bits, 4);
    return v;
}
inline float Add(float a, float b) { return a != a ? QuietNaN(a) : a + b; }
inline float Sub(float a, float b) { return a != a ? QuietNaN(a) : a - b; }
inline float Mul(float a, float b) { return a != a ? QuietNaN(a) : a * b; }
// maxss / minss a, b: b when either is a NaN.
inline float MaxS(float a, float b) { return a > b ? a : b; }
inline float MinS(float a, float b) { return a < b ? a : b; }
// xorps with the sign mask: the sign bit only, NaNs too.
inline float FlipSign(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits ^= 0x80000000u;
    std::memcpy(&v, &bits, 4);
    return v;
}
// cvtsd2ss (MXCSR's rounding; under uber::X87Rounding the x87's, as an fstp to a float).
inline float ToFloat(double v) { return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v))); }

// ---- x87 steps (under uber::X87Rounding): st0 op a memory operand ----
// fmul by 0.5f: exact for any value the x87 holds here (a float's, or a double's in range).
inline double X87Half(double st) { return uber::X87Result(st * 0.5); }
// fsubr m: m - st0; of two NaNs the x87's pick.
inline double X87SubR(double st, double m)
{
    return uber::BothNaN(st, m) ? nGZCompGeom::convex::X87Pick(st, m) : uber::X87Result(m - st);
}

// ---- a piece's slots where the original keeps st0 as the piece leaves it (the interface declares them float, which
// rounds it to a float first) ----
inline double StartKept(cIBlendInterval *piece)
{
    return As<ifaces::cIBlendInterval>(piece)->Start(); // receiver: nGZSceneDBAnim::cIBlendInterval
}
inline double DurationKept(cIBlendInterval *piece)
{
    return As<ifaces::cIBlendInterval>(piece)->Duration(); // receiver: nGZSceneDBAnim::cIBlendInterval
}
inline double IntegralKept(cIBlendInterval *piece, float from, float to)
{
    return As<ifaces::cIBlendInterval>(piece)->Integral(from, to); // receiver: nGZSceneDBAnim::cIBlendInterval
}
inline double EndKept(cIBlendInterval *piece)
{
    return As<ifaces::cIBlendInterval>(piece)->End(); // receiver: nGZSceneDBAnim::cIBlendInterval
}
inline double EvaluateKept(cIBlendInterval *piece, float t)
{
    return As<ifaces::cIBlendInterval>(piece)->Evaluate(t); // receiver: nGZSceneDBAnim::cIBlendInterval
}
// A piece's st0 stored to a float, as the original's fstp leaves it (by the x87's rounding): where a body returns a
// piece's float, the interface's call in return position would be a tail call, st0 passed on unrounded.
inline float Stored(double st)
{
    uber::X87Rounding rounding;
    return ToFloat(st);
}
// Slot 12's st0 stored to a float: an fstp, by the x87's rounding (the interface's double, then a conversion, would
// round by MXCSR's).
inline float SolveStored(cIBlendInterval *piece, float from, float amount, float *at)
{
    return As<ifaces::cIBlendInterval>(piece)->Solve(from, amount, at); // receiver: nGZSceneDBAnim::cIBlendInterval
}

// A new piece from the framework (cIGZCOM slot 3 GetClassObject, cBlendInterval's class id and iid) into `ref`.
void NewPiece(cBlendFunction2::IntervalRef &ref);

} // namespace nGZSceneDBAnim::bf2
