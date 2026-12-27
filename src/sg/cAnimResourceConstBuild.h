#pragma once
// nGZSceneDBAnim::cAnimResourceConst's build from a source animation (face slot 62, 0xa12640) and the small helpers
// only it calls (lane 261120f, rows AN-5g to AN-5i).
//
// Key quantisers. A cubic key stores its values as fixed-point numbers (decoded by the key proxies: an int16 times
// 2^-n, or the top 17 bits of a dword, `int32 >> 15`, times 2^-n; src/sg/cSharedChannelCubicKeysConstProxy4.cpp).
// The build encodes them with these: a value above the range's top stores the top's code, below its bottom the
// bottom's, otherwise value * 2^n rounded half away from zero (SSE single precision: the product follows MXCSR's
// rounding, the rounding itself is +-0.5 then truncation). A NaN takes the negative branch: cvttss2si gives
// 0x80000000, so the stored field is 0. Codes are stored modulo the field (the 2^13 and 2^11 scales overflow an int16
// at the range's ends: 7 * 8192 = 0xe000 is stored as is).
//
// Name: S<i>_<n> = range +-(2^i - 1)-ish (the top and bottom are the image's constants), scale 2^n.
#include <cstdint>
#include <cstring>

namespace nGZSceneDBAnim {

// The build's shared helpers (cAnimResourceConstBuild*.cpp).
namespace build {
// n * stride + extra in 32 bits, -1 when either step carries (an array new's size, as the original computes it).
inline uint32_t ArraySize(uint32_t n, uint32_t stride, uint32_t extra)
{
    const uint64_t product = uint64_t(n) * stride;
    if (product > 0xffffffffu) return 0xffffffffu;
    const uint32_t size = uint32_t(product) + extra;
    return size < extra ? 0xffffffffu : size;
}
// A field of a packed record (unaligned).
template <class T> void Store(uint8_t *at, T value) { std::memcpy(at, &value, sizeof(T)); }
template <class T> T Load(const uint8_t *at)
{
    T value;
    std::memcpy(&value, at, sizeof(T));
    return value;
}
// P6-P8 (cAnimResourceConstBuildKeyLists.cpp). The resampling's frame count for a source `length` (ms) and the key
// count from which a component is resampled (computed once per channel, when it has components).
void ResampleCounts(float length, uint32_t &frames, uint32_t &minKeys);
// Component `component` of the channel's cubic keys `keys` (a cISharedChannelCubicKeys face) into its 8-byte record
// `out`. `channel` the step's channel, `type` its type word, `keysFlag` the keys' slot 53 byte.
void BuildComponentKeys(void *channel, void *keys, int32_t component, uint8_t *out, float length, uint32_t type,
                        uint8_t keysFlag, uint32_t frames, uint32_t minKeys);
} // namespace build

// A 16-bit key value (thiscall on the word, ret 4).
struct KeyWord16 {
    uint16_t bits;
    void SetS3_12(float x); // 0xa17120: [-6, 7], 2^12; top 0x7000, bottom 0xa000
    void SetS3_13(float x); // 0xa17190: [-6, 7], 2^13; top 0xe000, bottom 0x4000
    void SetS5_10(float x); // 0xa17200: [-30, 31], 2^10; top 0x7c00, bottom 0x8800
    void SetS5_11(float x); // 0xa17270: [-30, 31], 2^11; top 0xf800, bottom 0x1000
    void SetS8_7(float x);  // 0xa172e0: [-254, 255], 2^7; top 0x7f80, bottom 0x8100
    void SetS9_7(float x);  // 0xa17350: [-510, 511], 2^7; top 0xff80, bottom 0x0100
};

// A key dword whose bits 15-31 hold the value (bits 0-14 kept; thiscall on the dword, ret 4). The code is the full
// int shifted left 15 (the top and bottom codes are 0xe000 / 0xffff4000, 0xf800 / 0xffff1000, 0xff80 / 0xffff0100).
struct KeyDword17 {
    uint32_t bits;
    void SetS3_13(float x); // 0xa173c0: [-6, 7], 2^13
    void SetS5_11(float x); // 0xa17460: [-30, 31], 2^11
    void SetS9_7(float x);  // 0xa17500: [-510, 511], 2^7
};

// Where an Euler angle (degrees) falls against a key range (cdecl): 2 for zero (either sign), 1 for [bottom, 0),
// 3 for (0, top], 0 below the bottom, 4 above the top. A NaN returns its own bits (see the .cpp).
int __cdecl RangeClassS8_7(float x); // 0xa1ad40: [-254, 255]
int __cdecl RangeClassS9_7(float x); // 0xa1ada0: [-510, 511]

// The build itself: cAnimResourceConst's face slot 62 (0xa12640, `ret 0xc`, `this` the face at object + 0x2c) and its
// private phases (members since lane 261122m; declared in src/sg/cAnimResourceConst.h). It compiles a source animation
// (a cIAnimResource face: cAnimResource's at its +0xcc, or any other) into a fresh const image: the header (operator
// new 0x40, never freed here: the old image's blocks are not released either), its two names, the event keys
// (cEventKeyConst array with a count cookie), the header floats and flags, then the target records and their key
// channels. The flag byte lands in the header flags from bit 2 (the whole byte: see the .cpp). The error sink (slot 4)
// hears of a channel with too many frames. Returns true unless a channel was refused (al).

} // namespace nGZSceneDBAnim
