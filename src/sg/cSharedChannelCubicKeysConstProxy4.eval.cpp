// cSharedChannelCubicKeysConstProxy4's curve evaluator, slot 54 (AN-1e, lane 261116q), and the one-key value decoder it
// shares with slot 56. The SSE arithmetic is in cSharedChannelCubicKeysConstProxy4.math.h.
#include "sg/cSharedChannelCubicKeysConstProxy4.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.math.h"

#include <cstring>

namespace nGZSceneDBAnim {
namespace {

using namespace proxy4math;

// One evaluation at `time` from key `index`: the key's value when `time` is on it, before it or at or past the last key,
// else the Hermite cubic to the next key. Returned as bits (the key's value is passed through unchanged). The types
// without keys use `noKeyBits` (the second time's) as both the key's time and value; the next key's time, value and
// both tangents are 0 for them.
uint32_t EvaluateAt(uint32_t type, const uint8_t *keys, int32_t last, uint32_t index, float time, bool first,
                    uint32_t noKeyBits)
{
    const bool keyed = image::KeyBytesV6(type) != 0;
    float t0;
    uint32_t v0Bits;
    if (keyed) {
        t0 = Proxy4KeyTime(type, keys, index);
        v0Bits = Proxy4KeyValueBits(type, keys, index);
    } else {
        t0 = FromBits(noKeyBits);
        v0Bits = noKeyBits;
    }
    if (time == t0) return v0Bits;
    uint32_t next = index;
    if (time > t0 && static_cast<int32_t>(index) < last) next = index + 1;
    const float t1 = Proxy4KeyTime(type, keys, next);
    if (!(t1 > t0)) return v0Bits;

    const float dt = SseSub(t1, t0);
    const float inv = SseDiv(kOne, dt);
    const float v0 = FromBits(v0Bits);
    // From here next == index + 1, so the original's "no tangent at the last key / at key 0" tests never hold.
    float v1 = 0.0f;
    float m0 = 0.0f;
    float m1 = 0.0f;
    if (IsInt16Type(type) || type == 0x10) {
        // ORIGINAL-BUG: type 0x10's next value is read at keys + 2 * next, as if its keys were 2 bytes (they are 4).
        if (type == 0x10) {
            std::memcpy(&v1, keys + 2 * next, sizeof(v1));
        } else {
            v1 = FromBits(Proxy4KeyValueBits(type, keys, next));
        }
        m0 = SseSub(v1, v0);
        m1 = m0;
    } else if (IsPackedType(type)) {
        v1 = FromBits(Proxy4KeyValueBits(type, keys, next));
        PackedTangents(type, keys, index, next, dt, &m0, &m1);
    }

    const float s = SseMul(SseSub(time, t0), inv);
    return ToBits(Hermite(v0, v1, m0, m1, s, first));
}

} // namespace

// 0xa2dc00. Returned through st0 like the original's (noinline keeps it there), so a signalling NaN comes back quiet.
__declspec(noinline) float __fastcall Proxy4DecodeValue(uint32_t typeWord, const uint8_t *key)
{
    const uint32_t type = typeWord & 0xff;
    // The types without keys return the whole register's bits.
    if (image::KeyBytesV6(type) == 0) return FromBits(typeWord);
    return FromBits(Proxy4KeyValueBits(type, key, 0));
}

// 0xa2f3a0
float *cSharedChannelCubicKeysConstProxy4::EvaluateRange(float time1, float time2, float hold, uint32_t *start,
                                                         uint32_t component, float *value1, float *value2)
{
    const image::Component &c = components[component];
    const uint32_t desc = c.desc;
    const uint32_t count = desc & 0xffff;
    const uint32_t type = (desc >> 16) & 0x1f;
    const uint8_t *const keys = static_cast<const uint8_t *>(c.keys);
    const uint32_t keyBytes = image::KeyBytesV6(type);

    int32_t lo;
    int32_t hi;
    if (count == 0) {
        lo = -1;
        hi = -1;
    } else if (keyBytes == 0) {
        // ORIGINAL-BUG: the types without keys take the second time's bits as both key indices.
        lo = static_cast<int32_t>(ToBits(time2));
        hi = lo;
    } else {
        // slot 51's search, inlined in the original (not a virtual call)
        cSharedChannelCubicKeysConstProxy4::FindKeyRange(time1, time2, *start, component, &lo, &hi);
    }
    *start = lo >= 0 ? static_cast<uint32_t>(lo) : 0;
    const int32_t last = static_cast<int32_t>(count) - 1;

    if (lo >= last) {
        // At or past the last key: its value for both. ORIGINAL-BUG: with no keys this decodes "key -1", the bytes
        // before the keys.
        const uintptr_t at = reinterpret_cast<uintptr_t>(keys) +
                             static_cast<uintptr_t>(static_cast<int32_t>(keyBytes) * last);
        const float v = Proxy4DecodeValue(type | ((desc >> 26) << 8), reinterpret_cast<const uint8_t *>(at));
        *value1 = v;
        *value2 = v;
        return value2;
    }
    if (hi <= -1) {
        // Before the first key: its value for both.
        const float v = Proxy4DecodeValue((static_cast<uint32_t>(hi) & ~0xffu) | type, keys);
        *value1 = v;
        *value2 = v;
        return value2;
    }

    uint32_t index1 = lo >= 0 ? static_cast<uint32_t>(lo) : 0;
    float at1 = time1;
    uint32_t index2 = static_cast<uint32_t>(hi);
    float at2 = time2;
    if (index1 != index2) {
        // Runs of keys with equal times between the two: up to `hold` the first time moves past them, above it the
        // second stops before them. ORIGINAL-BUG: when the first key is past the second (time2 before time1's key)
        // this walks forward from the first key and never meets the second.
        float previous = Proxy4KeyTime(type, keys, index1);
        uint32_t next = index1;
        do {
            const uint32_t i = next;
            ++next;
            const float t = Proxy4KeyTime(type, keys, next);
            if (t == previous) {
                if (!(hold >= t)) {
                    index2 = i;
                    at2 = t;
                    break;
                }
                index1 = next;
                at1 = t;
            }
            previous = t;
        } while (next != static_cast<uint32_t>(hi));
    }

    const uint32_t noKeyBits = ToBits(at2);
    const uint32_t r1 = EvaluateAt(type, keys, last, index1, at1, true, noKeyBits);
    std::memcpy(value1, &r1, sizeof(r1));
    const uint32_t r2 = EvaluateAt(type, keys, last, index2, at2, false, noKeyBits);
    std::memcpy(value2, &r2, sizeof(r2));
    return value2;
}

} // namespace nGZSceneDBAnim
