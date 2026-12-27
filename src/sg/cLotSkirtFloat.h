#pragma once
// nTSSG::cLotSkirt's float helpers, shared by its source files (sg/cLotSkirtHelpers.cpp, sg/cLotSkirtStages.cpp).
#include <cmath>

namespace nTSSG::skirt_float {

// a + b and a * b as SSE gives them with a first: when both are NaN the result is a's (quieted). The compiler is free to
// swap a commutative operation's operands (it does here, intrinsics included), which would hand back b's payload, so a
// NaN a is taken first explicitly; otherwise the order cannot show (one NaN propagates from either side).
inline float Add(float a, float b)
{
    return std::isnan(a) ? a + a : a + b;
}
inline float Mul(float a, float b)
{
    return std::isnan(a) ? a * a : a * b;
}

} // namespace nTSSG::skirt_float
