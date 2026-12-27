// nGZSceneDBAnim::cBlendFunction2: face slot 2, the curve built from its parameters (lane 261119b, row AN-3e).
#include "sg/cBlendFunction2Detail.h"

namespace nGZSceneDBAnim {

using namespace bf2;

namespace {

constexpr uint32_t kSentinelBits = 0x4efffffe; // "no end" (0xdb1404): the total is not reduced
constexpr float kOverlapCap = 50.0f;            // 0xdb13f4

float Sentinel() { return std::bit_cast<float>(kSentinelBits); }

void SetPiece(cIBlendInterval *piece, int32_t mode, float a, float b, float d)
{
    piece->SetMode(uint32_t(mode));
    piece->SetStart(a);
    piece->SetEnd(b);
    piece->SetDuration(d);
}

} // namespace

// 0xa1e960. The curve's pieces from its parameters (values a, b, c at the fade in's start, the hold and the fade out's
// end; the fade lengths `in` and `out`; the curve's `total` length; explicit fades of inLength / outLength from
// inValue / outValue, when set):
//   - kind 0: starts at 0; kind 1: starts half the fade in early, the fades counted half; kind 2: starts the whole fade
//     in early, only the explicit fades counted. False when the counted length is past the total (comiss; a NaN is
//     not); the hold gets what is left (kinds 0 and 1 leave a sentinel total alone). Other kinds: start 0, total as is.
//   - the pieces cleared (slot 8), the word (slot 3) and the start (slot 4) set.
//   - with `hold`, a fade without an explicit length (ucomiss: exactly 0) gets an overlap of min(total, in or out, 50).
//   - five pieces, each new from the framework and pushed through slot 5: the fade in (mode 0), the explicit fade in
//     (mode 5) or the overlap (mode 3, only when not 0), the hold (mode 1), the explicit fade out (mode 4) or the
//     overlap, the fade out (mode 2); the fades and the hold less half of each overlap.
bool cBlendFunction2::Build(uint32_t word, int32_t kind, float a, float b, float c, float in, float out,
                                float total, uint32_t holdWord, float inLength, float outLength, float inValue,
                                float outValue)
{
    const bool hold = static_cast<uint8_t>(holdWord) != 0;
    float start = 0.0f;
    bool fits = true;
    float counted;
    switch (kind) {
    case 2:
        counted = Add(inLength, outLength);
        start = FlipSign(in);
        fits = !(counted > total);
        total = Sub(total, counted);
        break;
    case 1:
    case 0:
        if (kind == 1) {
            start = Mul(FlipSign(in), 0.5f);
            counted = Mul(Add(in, out), 0.5f);
        } else {
            counted = Add(in, out);
        }
        counted = Add(Add(counted, inLength), outLength);
        fits = !(counted > total);
        if (!(total == Sentinel())) total = Sub(total, counted);
        break;
    default:
        break;
    }
    Clear();
    SetWord(word);
    SetStart(start);

    float overlapIn = 0.0f, overlapOut = 0.0f;
    if (hold) {
        if (inLength == 0.0f) overlapIn = MinS(total, MinS(in, kOverlapCap));
        if (outLength == 0.0f) overlapOut = MinS(total, MinS(out, kOverlapCap));
    }

    for (int32_t i = 0; i < 5; ++i) {
        IntervalRef ref;
        NewPiece(ref);
        cIBlendInterval *const piece = ref.Get();
        switch (i) {
        case 0:
            SetPiece(piece, 0, a, hold ? a : b, Sub(in, Mul(overlapIn, 0.5f)));
            break;
        case 1:
            if (inLength > 0.0f) SetPiece(piece, 5, inValue, b, inLength);
            else if (overlapIn == 0.0f) continue; // no piece: the new one released
            else SetPiece(piece, 3, a, b, overlapIn);
            break;
        case 2:
            SetPiece(piece, 1, b, b, Sub(Sub(total, Mul(overlapIn, 0.5f)), Mul(overlapOut, 0.5f)));
            break;
        case 3:
            if (outLength > 0.0f) SetPiece(piece, 4, b, outValue, outLength);
            else if (overlapOut == 0.0f) continue;
            else SetPiece(piece, 3, b, c, overlapOut);
            break;
        case 4:
            SetPiece(piece, 2, hold ? c : b, c, Sub(out, Mul(overlapOut, 0.5f)));
            break;
        }
        PushBack(ref.Get());
    }
    return fits;
}

} // namespace nGZSceneDBAnim
