// The free function 0x9de9b0 that cChannelStrategy::Evaluate (0x9de0d0, the strategy's slot 7) forwards to: a cubic
// keys channel's curve cut to zero over a time range (lane 261118c, row AN-2y).
#include "sg/cChannelStrategy.h"
#include "ifaces/cIChannelType.h"
#include "sg/cChannelUberSampling.h"
#include "sg/cSharedChannelCubicKeys.h"

#include <cstdint>

namespace nGZSceneDBAnim {

namespace {

void Insert(cISharedChannelCubicKeys *keys, float time, float value, float in, float out, uint32_t channel)
{
    keys->InsertKey(time, value, in, out, channel, true);
}

// a - b as the x87 computes it and stores it to a float: the exact difference rounded once to a float by the control
// word's rounding control, whatever its precision (a float difference rounded first to 53 or 64 bits rounds the same).
// Which NaN an x87 subtraction of two NaNs keeps is not modelled: every difference is only used when it is above 0.
float X87Difference(float a, float b)
{
    const uber::X87Rounding rounding;
    return a - b;
}

// Each key's tangents scaled by the time to its neighbour (in by the time from the key before, out by the time to the
// key after) where that time is positive: divided (`toUnit`) or multiplied back.
void ScaleTangents(cISharedChannelCubicKeys *keys, uint32_t channel, int32_t count, bool toUnit)
{
    for (int32_t j = 0; j < count; ++j) {
        float value, in, out;
        const float time = keys->GetKey(j, channel, &value, &in, &out);
        if (j != 0) {
            const float d = X87Difference(time, keys->KeyTime(j - 1, channel));
            if (d > 0.0f) keys->SetKeyInTangent(toUnit ? in / d : d * in, j, channel);
        }
        if (j < count - 1) {
            const float d = X87Difference(keys->KeyTime(j + 1, channel), time);
            if (d > 0.0f) keys->SetKeyOutTangent(toUnit ? out / d : d * out, j, channel);
        }
    }
}

void CutComponent(cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t channel)
{
    const int32_t n = keys->KeyCount(channel);
    keys->ReserveKeys(uint32_t(n) + 4, channel);
    if (t1 == 0.0f && t2 == end) { // the whole curve: one zero key
        keys->ClearKeys(channel);
        keys->AddKey(t1, 0.0f, 0.0f, 0.0f, channel, true);
        return;
    }
    // The curve's value and slope at both ends; at t1 the value and in-tangent of the first key at that time when
    // there is one (made per time unit by the time from the key before), else the slope per unit of the key span.
    int32_t hint = 0;
    float v1 = 0.0f, s1 = 0.0f, v2 = 0.0f, s2 = 0.0f;
    keys->Hermite(t1, &hint, channel, &v1, &s1);
    keys->Hermite(t2, &hint, channel, &v2, &s2);
    int32_t first = keys->FindKey(t1, 0u, channel);
    if (first != -1) {
        const float at = keys->KeyTime(first, channel);
        if (at == t1) {
            while (first > 0 && keys->KeyTime(first - 1, channel) == t1) --first;
            v1 = keys->KeyValue(first, channel);
            s1 = keys->KeyInTangent(first, channel);
            if (first > 0) {
                const float before = keys->KeyTime(first - 1, channel);
                s1 = s1 / (t1 - before);
            }
        } else if (first < n - 1) {
            const float next = keys->KeyTime(first + 1, channel);
            s1 = s1 / (next - at);
        }
    }
    const int32_t last = keys->FindKey(t2, uint32_t(first < 0 ? 0 : first), channel);
    if (last != -1 && last < n - 1) {
        const float at = keys->KeyTime(last, channel);
        const float d = X87Difference(keys->KeyTime(last + 1, channel), at);
        if (d > 0.0f) s2 = s2 / d;
    }
    ScaleTangents(keys, channel, n, true);
    // The keys strictly after t1 up to the one at or before t2 erased, from the last down.
    int32_t from = first;
    if (from != -1 && t1 > keys->KeyTime(from, channel)) ++from;
    if (from <= last && from < n && last >= 0) {
        const int32_t stop = from < 0 ? 0 : from;
        for (int32_t k = last; k >= stop; --k) keys->EraseKey(k, channel);
    }
    // The curve's value at t1 then a zero key; at t2 (when the range ends before `end`) a zero key then the value.
    if (t1 == 0.0f) {
        Insert(keys, t1, 0.0f, 0.0f, 0.0f, channel);
    } else {
        keys->MarkSteps();
        Insert(keys, t1, v1, s1, 0.0f, channel);
        Insert(keys, t1, 0.0f, 0.0f, 0.0f, channel);
    }
    if (end > t2) {
        keys->MarkSteps();
        Insert(keys, t2, 0.0f, 0.0f, 0.0f, channel);
        Insert(keys, t2, v2, 0.0f, s2, channel);
    }
    ScaleTangents(keys, channel, keys->KeyCount(channel), false);
}

} // namespace

// 0x9de9b0 (cdecl).
uint32_t ZeroKeyRange(cISharedChannelCubicKeys *keys, float t1, float t2, float end, uint32_t refuseEmpty)
{
    if (t1 > t2) return 0;
    if (uint8_t(refuseEmpty) != 0 && t1 == t2) return 0; // ucomiss: a NaN is not equal
    auto *const target = keys->GetTarget();
    const uint32_t count = target->KeyChannelCount();
    for (uint32_t channel = 0; channel < count; ++channel) CutComponent(keys, t1, t2, end, channel);
    return 0;
}

} // namespace nGZSceneDBAnim
