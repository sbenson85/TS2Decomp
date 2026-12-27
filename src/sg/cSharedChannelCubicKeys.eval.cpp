// nGZSceneDBAnim::cSharedChannelCubicKeys, the keys face's key search and evaluation (lane 261117k, row AN-1h part 2;
// declarations in cSharedChannelCubicKeys.h). Every float is single precision, in the original's order of operations
// (a NaN's payload follows the first operand).
#include "ifaces/cIChannelType.h"
#include "sg/cSharedChannelCubicKeys.h"

#include "game/vtable.h"

#include <cstring>

namespace nGZSceneDBAnim {
namespace {

// The first key at or after `p` (up to `end`) whose time is past `time` (a NaN key time never is).
const CubicKey *PastTime(const CubicKey *p, const CubicKey *end, float time)
{
    while (p != end && !(p->time > time)) ++p;
    return p;
}

// One key's value as its four bytes (no float load, so a signalling NaN stays as it is).
void CopyValue(float *out, const CubicKey &key) { std::memcpy(out, &key.value, sizeof(float)); }

// EvaluateRange's segment: the curve from key `p` at `time` toward the next key (when `time` is past p's and `index`
// is before the last), or flat at p.
float Segment(const CubicKey *p, float time, int32_t index, int32_t lastIndex)
{
    const float m0 = p->outTangent;
    const float t0 = p->time;
    const float v0 = p->value;
    const CubicKey *q = p;
    float tq = t0;
    if (time > t0 && index < lastIndex) {
        q = p + 1;
        tq = q->time;
    }
    const float u = tq > t0 ? (time - t0) / (tq - t0) : 0.0f;
    const float v1 = q->value;
    const float uu = u * u;
    const float b = (((v1 * 3.0f - v0 * 3.0f) - (m0 + m0)) - q->inTangent) * uu + (u * m0 + v0);
    const float a = (((v0 + v0) - (v1 + v1)) + m0) + q->inTangent;
    return b + a * (uu * u);
}

} // namespace

// 0x9e4520. The start is clamped to the last key; from there forward when `time` is at or past its time (to the last key
// not past `time`), else backward (to the first key at or before it). A NaN time searches backward and finds nothing.
int32_t cSharedChannelCubicKeys::FindKey(float time, uint32_t start, uint32_t channel)
{
    const CubicKeyList &keys = Keys(channel);
    const CubicKey *const begin = keys.data();
    const CubicKey *const end = begin + keys.size();
    const uint32_t count = static_cast<uint32_t>(end - begin);
    if (count == 0) return -1;
    const CubicKey *p = begin + (start < count ? start : count - 1);
    if (time >= p->time) return static_cast<int32_t>(PastTime(p + 1, end, time) - begin) - 1;
    while (p != begin) {
        --p;
        if (time >= p->time) return static_cast<int32_t>(p - begin);
    }
    return -1;
}

// 0x9e45b0. *first is written before *last on every path; the search for `t2` starts where the one for `t1` ended
// (the key found going backward, the first key when none was, the first key past `t1` going forward).
bool cSharedChannelCubicKeys::FindKeyRange(float t1, float t2, uint32_t start, uint32_t channel, int32_t *first,
                                               int32_t *last)
{
    const CubicKeyList &keys = Keys(channel);
    const CubicKey *const begin = keys.data();
    const CubicKey *const end = begin + keys.size();
    const uint32_t count = static_cast<uint32_t>(end - begin);
    if (count == 0) {
        *first = -1;
        *last = -1;
        return false;
    }
    const CubicKey *p = begin + (start < count ? start : count - 1);
    if (t1 >= p->time) {
        p = PastTime(p + 1, end, t1);
        *first = static_cast<int32_t>(p - begin) - 1;
    } else {
        *first = -1;
        while (p != begin) {
            --p;
            if (t1 >= p->time) {
                *first = static_cast<int32_t>(p - begin);
                break;
            }
        }
    }
    *last = static_cast<int32_t>(PastTime(p, end, t2) - begin) - 1;
    return true;
}

// 0x9e40d0. The list and its first key are taken before slot 50 runs, the count after. Before the first key: its value,
// index 0, false; at or after the last: its value, that index, false.
// ORIGINAL-BUG: 0x9e40d0 reads the first key of an empty list (slot 50 answers -1 for it).
bool cSharedChannelCubicKeys::Evaluate(float time, int32_t *index, uint32_t channel, float *out)
{
    const CubicKeyList &keys = Keys(channel);
    const CubicKey *const begin = keys.data();
    const int32_t k = FindKey(time, static_cast<uint32_t>(*index), channel);
    if (k == -1) {
        CopyValue(out, begin[0]);
        *index = 0;
        return false;
    }
    const int32_t last = static_cast<int32_t>(keys.size()) - 1;
    if (k >= last) {
        CopyValue(out, begin[last]);
        *index = last;
        return false;
    }
    const CubicKey &p0 = begin[k];
    const CubicKey &p1 = begin[k + 1];
    const float t0 = p0.time;
    const float t1 = p1.time;
    const float v0 = p0.value;
    const float m0 = p0.outTangent;
    const float u = t1 > t0 ? (time - t0) / (t1 - t0) : 0.0f;
    const float v1 = p1.value;
    const float a = (((v0 + v0) - (v1 + v1)) + m0) + p1.inTangent;
    const float b = ((v1 * 3.0f - v0 * 3.0f) - (m0 + m0)) - p1.inTangent;
    *out = ((a * u + b) * u + m0) * u + v0;
    *index = k;
    return true;
}

// 0x9e4200. Slot 51 finds the keys at or before `t1` and `t2` (from *start; *start becomes the first, or 0). Between them,
// a pair of keys with the same time is a step: when `hold` is below that time (or either is a NaN) the second point is
// held at the step's first key and time, else the first point moves past the step. Each point is then the curve from
// its key (EvaluateRange's Segment). The first point's key is taken from the list's first key as it stood before slot
// 51; the second's, and the indices, from the list after.
// ORIGINAL-BUG: 0x9e4200 reads the key before the first of an empty list (the first index found, -1, is not below the
// count less one), and walks past the second key when slot 51 hands back a first index above the second.
float *cSharedChannelCubicKeys::EvaluateRange(float t1, float t2, float hold, uint32_t *start, uint32_t channel,
                                                  float *v1, float *v2)
{
    const CubicKeyList &keys = Keys(channel);
    const CubicKey *const cached = keys.data();
    int32_t first;
    int32_t last;
    FindKeyRange(t1, t2, *start, channel, &first, &last);
    *start = static_cast<uint32_t>(first >= 0 ? first : 0);
    const int32_t lastIndex = static_cast<int32_t>(keys.size()) - 1;
    if (first >= lastIndex) {
        CopyValue(v1, cached[lastIndex]);
        CopyValue(v2, cached[lastIndex]);
        return v2;
    }
    if (last <= -1) {
        CopyValue(v1, cached[0]);
        CopyValue(v2, cached[0]);
        return v2;
    }
    const CubicKey *pLast = keys.data() + last;
    if (first <= -1) first = 0;
    const CubicKey *pFirst = cached + first;
    for (const CubicKey *cur = pFirst; cur != pLast;) {
        const float now = cur->time;
        const float next = cur[1].time;
        const CubicKey *const at = cur;
        ++cur;
        if (next != now) continue;
        if (!(hold >= next)) {
            pLast = at;
            last = static_cast<int32_t>(at - keys.data());
            t2 = next;
            break;
        }
        first = static_cast<int32_t>(cur - keys.data());
        t1 = next;
        pFirst = cur;
    }
    *v1 = Segment(pFirst, t1, first, lastIndex);
    *v2 = Segment(pLast, t2, last, lastIndex);
    return v2;
}

// 0x9e3e50. As the key proxy family's Hermite, through this face's own slots (the vbtable).
bool cSharedChannelCubicKeys::Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope)
{
    const int32_t k = FindKey(time, static_cast<uint32_t>(*index), channel);
    if (k == -1) {
        *value = KeyValue(0u, channel);
        *slope = KeyOutTangent(0u, channel);
        *index = 0;
        return false;
    }
    const int32_t last = KeyCount(channel) - 1;
    if (k >= last) {
        *value = KeyValue(static_cast<uint32_t>(last), channel);
        *slope = KeyInTangent(static_cast<uint32_t>(last), channel);
        *index = last;
        return false;
    }
    float v0, in0, m0, v1, m1, out1;
    const float t0 = GetKey(static_cast<uint32_t>(k), channel, &v0, &in0, &m0);
    const float t1 = GetKey(static_cast<uint32_t>(k + 1), channel, &v1, &m1, &out1);
    const float u = t1 > t0 ? (time - t0) / (t1 - t0) : 0.0f;
    const float a = ((v0 * 2.0f - v1 * 2.0f) + m0) + m1;
    const float b = ((v1 * 3.0f - v0 * 3.0f) - m0 * 2.0f) - m1;
    *value = ((a * u + b) * u + m0) * u + v0;
    const float c = ((v0 * 6.0f - v1 * 6.0f) + m0 * 3.0f) + m1 * 3.0f;
    const float d = ((v1 * 6.0f - v0 * 6.0f) - m0 * 4.0f) - m1 * 2.0f;
    *slope = (c * u + d) * u + m0;
    *index = k;
    return true;
}

// 0x9e53d0. Per component (the target's count asked once): `previous` starts at 0; a matching key whose time less 1 is
// not `previous` is moved there and `previous` becomes 0, every other key leaves its time in `previous`. The integer
// part is truncated (a NaN or a huge time gives INT_MIN, remainder -48).
void cSharedChannelCubicKeys::ShiftKeyTimes(uint32_t mode)
{
    const int32_t components = GetTarget()->KeyChannelCount();
    for (int32_t c = 0; c < components; ++c) {
        CubicKeyList &keys = Keys(static_cast<uint32_t>(c));
        CubicKey *const end = keys.data() + keys.size();
        float previous = 0.0f;
        for (CubicKey *p = keys.data(); p != end; ++p) {
            const float time = p->time;
            const int32_t r = static_cast<int32_t>(time) % 100;
            const bool match = mode == 33 ? r == 67 : (r == 34 || r == 67);
            float kept = time;
            if (match) {
                const float earlier = time - 1.0f;
                if (!(previous == earlier)) {
                    p->time = earlier;
                    kept = 0.0f;
                }
            }
            previous = kept;
        }
    }
}

// 0x9e55c0. Keys index..index+3 (k0..k3): their times as fractions u1, u2 of k0..k3, the slopes between their values,
// and from them k0's outgoing and k3's incoming tangents. Nothing is checked (equal times divide by zero).
void cSharedChannelCubicKeys::FitTangents(uint32_t index, uint32_t channel)
{
    CubicKey *const k = Keys(channel).data() + index;
    const float t0 = k[0].time;
    const float span = k[3].time - t0;
    const float u1 = (k[1].time - t0) / span;
    const float u2 = (k[2].time - t0) / span;
    const float s1 = (k[1].value - k[0].value) / (u1 - 0.0f);
    const float s2 = (k[2].value - k[1].value) / (u2 - u1);
    const float a = (s2 - s1) / (u2 - 0.0f);
    const float s3 = (k[3].value - k[2].value) / (1.0f - u2);
    const float b = (s3 - s2) / (1.0f - u1) - a;
    k[0].outTangent = (s1 - a * u1) + (b * u2) * u1;
    const float sum = u2 + u1;
    k[3].inTangent = ((3.0f - (sum + sum)) + u2 * u1) * b + ((2.0f - u1) * a + s1);
}

} // namespace nGZSceneDBAnim
