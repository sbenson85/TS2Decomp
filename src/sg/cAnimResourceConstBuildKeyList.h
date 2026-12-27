#pragma once
// cAnimResourceConst::BuildFromSource's key list (P6-P8, src/sg/cAnimResourceConstBuildKeyLists.cpp and
// src/sg/cAnimResourceConstBuildMode1.cpp): the library's std::list of {time, value, in tangent, out tangent} (node
// 0x18; the body's unwind state 8 is std::list::_Tidy) and the SSE steps the walks share.
#include "sg/cAnimResourceConstBuild.h"
#include "sg/cChannelUberSampling.h" // fenv_access on: the SSE steps follow MXCSR's rounding

#include <cstdint>
#include <emmintrin.h>
#include <list>

namespace nGZSceneDBAnim::build::keylist {

struct Key {
    float time, value, in, out;
};
using KeyList = std::list<Key>;

// The walks follow the original's over the list's nodes: some are do-whiles that read the sentinel of an empty list,
// so they use MSVC's node directly (the sentinel's value is never constructed: it holds what operator new left there).
inline auto Sentinel(KeyList &list) { return list._Unchecked_end()._Ptr; }

inline int32_t Ftol(float x) { return static_cast<int32_t>(static_cast<int64_t>(x)); } // _ftol3: the low dword

// The original's float steps are SSE (under MXCSR); spelled with intrinsics so the compiler cannot move them to the
// x87 (it did for modf's results: fstp dword, fmul).
inline float ToFloat(double v) { return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v))); }
inline float MulS(float a, float b) { return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a), _mm_set_ss(b))); }
inline float AddS(float a, float b) { return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b))); }
inline float SubS(float a, float b) { return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a), _mm_set_ss(b))); }
inline float DivS(float a, float b) { return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a), _mm_set_ss(b))); }

constexpr float kInv360 = 1.0f / 360.0f; // 0xe667b8

// Mode 1 (src/sg/cAnimResourceConstBuildMode1.cpp).
void UnwrapMode1(KeyList &list);                                        // the rotation's unwrap, 9.7 bounds
uint32_t Tangents(KeyList &list, int32_t count, float scale);           // P7: the mode, 1 or 2
void Merge(KeyList &list);                                              // mode 1's neighbours merged
void StoreMode1(KeyList &list, uint32_t index, uint8_t *out);           // P8 mode 1: the array and its keys
void StoreMode2(KeyList &list, uint32_t index, uint8_t *out);           // P8 mode 2
bool StoreAlikeMode12(uint32_t index, float a, float b);                // the cut's formats of modes 1 and 2

} // namespace nGZSceneDBAnim::build::keylist
