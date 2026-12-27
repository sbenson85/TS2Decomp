#pragma once
#include <cstdint>

// x87 precision for code of ours that models the original's x87 arithmetic in SSE2 doubles (lane PJ, notes/plan.md "x87").
//
// The original computes float maths on the x87, whose precision control rounds the significand of every fadd, fsub,
// fmul, fdiv and fsqrt (not loads, stores, the exponent range or transcendentals). The CRT starts threads at 53-bit, and
// the difftest harness runs there; the game creates its Direct3D 9 device without D3DCREATE_FPU_PRESERVE, so D3D9 sets
// 24-bit on that thread (check with the host's TS2HOST_X87PROBE). A double in SSE2 is what the x87 leaves at 53-bit
// for operands of 24 or 53 bits; at 24-bit, Round24 of each operation's double result is what the x87 leaves, as long
// as both operands have 24-bit significands (values loaded from floats, or earlier results at 24-bit): their products are
// exact in a double, and sums, quotients and square roots are rounded twice harmlessly (53 >= 2 * 24 + 2). An operand
// loaded from a double constant (fmul qword) breaks that: say so where it happens.
//
// So: compute each x87 operation in double, then x87::Rounded(result), which reads the calling thread's control word.
// 64-bit precision is not modelled (Rounded leaves the double, as at 53).
namespace x87 {

// The calling thread's x87 control word (fnstcw).
uint16_t ControlWord();

// True when the calling thread's x87 runs at 24-bit precision (precision control 00).
inline bool SinglePrecision() { return (ControlWord() & 0x300) == 0; }

// The significand rounded to 24 bits (nearest, ties to even), the exponent kept: no overflow or denormal at the float
// range, as on the x87. NaNs, infinities and zeros are returned as they are.
double Round24(double v);

// One x87 arithmetic result at the calling thread's precision: Round24(v) at 24-bit, v otherwise.
inline double Rounded(double v) { return SinglePrecision() ? Round24(v) : v; }

// a - b of two floats as the x87 leaves it stored back to a float (b in a register, as a float function's st0 result,
// `fsubr dword [a]`, then `fstp dword`), for code whose original subtracts on the x87 where ours would use subss (lane
// 261121c). At every precision that is the difference rounded once to a float in the x87's rounding direction (rounding
// first to 24, 53 or 64 bits and then to a float, in one direction, is the same; a denormal difference of two floats is
// exact), so it is subss under the x87's rounding control, MXCSR's denormal flushes (DAZ, FTZ) off and MXCSR left as it
// was. Two NaNs: the x87 keeps the one with the larger significand, on a tie the positive one (SSE would keep a). That
// holds because b is quiet, as a float function's st0 result always is (its load quieted it): its significand beats a
// signalling a's, as the x87's rule for a signalling NaN in memory wants. The only caller's b is GridHeight's
// (cWaterGeometryBuilder).
float SubStored(float a, float b);
// The same with a in the register and b in memory (`fsub dword [b]`). Two NaNs are not picked as the x87 would (SSE keeps
// a): the only caller, cLotImposterManager::IsFlat, compares |a - b| with 0.1, which no NaN's bits can change (lane
// 261121c's merge check). A caller that keeps the NaN needs the pick first (SubStored's; it does not depend on the order).
float SubStoredFromRegister(float a, float b);
// a + b of two floats a float function returned, as the x87 leaves it stored to a float (a in the register, `fadd dword
// [b]`, `fstp dword`): rounded once in the x87's direction, as SubStored's difference is (a denormal sum of two floats is
// exact), so addss under the x87's rounding control with MXCSR's flushes off. Two NaNs: SubStored's pick (both operands
// are quiet, each stored once from st0). Caller: cActiveAnimSkeletal::Step (the rig's angle plus the resource's).
float AddStored(float a, float b);
// a * b of two floats as the x87 leaves it stored to a float (a in the register, `fmul dword [b]`, `fstp dword`): the
// exact product rounded in the x87's direction, at 24-bit precision its significand first (so a product in the float
// denormals can round twice, as on the x87). Two NaNs are not picked as the x87 would (SSE keeps a): the only caller,
// cDisplayListDynamicRenderStrategy::ClearRects, compares the product with 1 and converts products of it to integers,
// which no NaN's bits can change. A caller that keeps the NaN needs SubStoredFromRegister's note.
float MulStoredFromRegister(float a, float b);
// 1 / x of a float as the x87 leaves it stored to a float (`fld1`, `fdivrp`, `fstp dword`): the quotient rounded in the
// x87's direction at its precision, then to a float in that direction (a denormal quotient at 24-bit rounds twice).
float ReciprocalStored(float x);

} // namespace x87
