// nTSSG::cAnimatable's blend choices (lane 261127c): two of its own primary slots (sg/cIAnimatable.h,
// cAnimatableOwnVirtuals), called with `this` the object. Neither reads the object.
#include "sg/cAnimatableFaces.h"

#include "sg/cAnimResourceConst.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

// BlendMode: the request kind that takes the next mode up, and the animation target kind that picks the targeted modes.
constexpr int32_t kShiftedKind = 3;
constexpr uint32_t kTargetKind = 1;
constexpr int32_t kPlainMode = 3;
constexpr int32_t kTargetedMode = 5;

// BandCode's thresholds.
constexpr float kBand1 = 0.4f;
constexpr float kBand2 = 0.7f;
constexpr float kBand3 = 0.9f;
constexpr float kSecondHigh = 0.8f;
constexpr uint16_t kSecondHighBit = 4;
constexpr uint16_t kFlagClearBit = 8;

} // namespace

// 0x26db80 (primary 22)
int32_t __fastcall cAnimatableAdapters::BlendMode(void *, void *, int32_t kind,
                                                  nGZSceneDBAnim::cIAnimResource *animation)
{
    const int32_t shifted = kind == kShiftedKind ? 1 : 0;
    if (animation->FindTargetByKind(kTargetKind, 0)) return kTargetedMode + shifted;
    return kPlainMode + shifted;
}

// 0x26e080 (primary 35)
uint16_t __fastcall cAnimatableAdapters::BandCode(void *, void *, float first, float second, uint8_t flag)
{
    uint16_t code;
    if (first < kBand1)
        code = 0;
    else if (first < kBand2)
        code = 1;
    else if (first < kBand3)
        code = 2;
    else
        code = 3; // and NaN
    if (second > kSecondHigh) code += kSecondHighBit;
    if (!flag) code += kFlagClearBit;
    return code;
}

} // namespace animatable_faces
} // namespace nTSSG
