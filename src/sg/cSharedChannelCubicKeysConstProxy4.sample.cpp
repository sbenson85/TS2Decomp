// cSharedChannelCubicKeysConstProxy4's sampler, slot 56 (AN-1f, lane 261117a): one time, one value, the key search
// resumed from the caller's index. The arithmetic is slot 54's (cSharedChannelCubicKeysConstProxy4.math.h); the original
// sets the x87 control word to chop around its computed key times, which ours convert with SSE truncation instead.
#include "sg/cSharedChannelCubicKeysConstProxy4.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.math.h"

#include <cstring>

namespace nGZSceneDBAnim {

using namespace proxy4math;

// 0xa2e060
bool cSharedChannelCubicKeysConstProxy4::Evaluate(float time, int32_t *index, uint32_t component, float *out)
{
    const image::Component &c = components[component];
    const uint32_t desc = c.desc;
    const uint32_t count = desc & 0xffff;
    const uint32_t type = (desc >> 16) & 0x1f;
    const uint32_t typeWord = type | ((desc >> 26) << 8);
    const uint8_t *const keys = static_cast<const uint8_t *>(c.keys);
    const uint32_t keyBytes = image::KeyBytesV6(type);
    const int32_t last = static_cast<int32_t>(count) - 1;

    // The start index, clamped to the last key when there are keys; the types without keys return its bits.
    uint32_t start = static_cast<uint32_t>(*index);
    int32_t found = -1;
    if (count != 0) {
        if (start >= count) start = count - 1;
        // slot 50's search, inlined in the original (not a virtual call)
        if (keyBytes != 0) found = cSharedChannelCubicKeysConstProxy4::FindKey(time, static_cast<uint32_t>(*index), component);
    }

    if (found == -1) {
        // Before the first key, or no keys: the first key's value (types without keys: the start's upper bits with the
        // type as the low byte).
        *out = Proxy4DecodeValue((start & ~0xffu) | type, keys);
        *index = 0;
        return false;
    }
    if (found >= last) {
        *out = Proxy4DecodeValue(typeWord, keys + keyBytes * static_cast<uint32_t>(last));
        *index = last;
        return false;
    }

    const uint32_t key = static_cast<uint32_t>(found);
    const uint32_t v0Bits = Proxy4KeyValueBits(type, keys, key);
    std::memcpy(out, &v0Bits, sizeof(v0Bits));
    const float t0 = Proxy4KeyTime(type, keys, key);
    const uint32_t next = key + 1;
    const float t1 = Proxy4KeyTime(type, keys, next);
    if (time != t0 && t1 > t0) {
        const float dt = SseSub(t1, t0);
        const float inv = SseDiv(kOne, dt);
        const float v0 = FromBits(v0Bits);
        const float v1 = FromBits(Proxy4KeyValueBits(type, keys, next));
        float m0;
        float m1;
        if (IsPackedType(type)) {
            PackedTangents(type, keys, key, next, dt, &m0, &m1);
        } else {
            // The int16 types and 0x10: both tangents are the span's rise.
            m0 = SseSub(v1, v0);
            m1 = m0;
        }
        const float s = SseMul(SseSub(time, t0), inv);
        const uint32_t bits = ToBits(proxy4math::Hermite(v0, v1, m0, m1, s, true));
        std::memcpy(out, &bits, sizeof(bits));
    }
    *index = found;
    return true;
}

} // namespace nGZSceneDBAnim
