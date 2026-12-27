// nGZSceneDBAnim::cSharedChannelCubicKeys: the handler forwarders, the constant-component checks, key insertion and the
// step merge (lane 261117k, row AN-1h part 2; declarations in cSharedChannelCubicKeys.h).
#include "sg/cSharedChannelCubicKeys.h"

#include "ifaces/cIChannelHandler.h"
#include "ifaces/cIChannelType.h"

namespace nGZSceneDBAnim {
// 0x9e33d0. The image passes the keys face or null for a null object; `this` is never null, so always the face.
uint32_t cSharedChannelCubicKeys::ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c)
{
    ifaces::cIChannelHandler *const handler = GetTarget()->GetHandler();
    return handler->Unidentified5(time, a, b, c, static_cast<cISharedChannelCubicKeys *>(this));
}

// 0x9e3370.
uint32_t cSharedChannelCubicKeys::Apply(float time, int32_t *ids, void *out)
{
    ifaces::cIChannelHandler *const handler = GetTarget()->GetHandler();
    return handler->Apply(time, ids, out, static_cast<cISharedChannelCubicKeys *>(this));
}

// 0x9e3470. The target and its handler are asked twice (once to check, once to call).
uint32_t cSharedChannelCubicKeys::ForEachBetween(float from, float to, float step, uint32_t visitor)
{
    if (GetTarget() == nullptr) return 0;
    if (GetTarget()->GetHandler() == nullptr) return 0;
    cISharedChannelCubicKeys *const face = this;
    return GetTarget()->GetHandler()->ForEachBetween(face, from, to, step, visitor);
}

// 0x9e4b00. The first key's value and tangents are all asked before either tangent is checked.
bool cSharedChannelCubicKeys::IsComponentConstant(uint32_t component)
{
    const int32_t count = KeyCount(component);
    if (count <= 0) return true;
    const float value = KeyValue(0, component);
    const float inTangent = KeyInTangent(0, component);
    const float outTangent = KeyOutTangent(0, component);
    if (inTangent != 0.0f || outTangent != 0.0f) return false;
    for (int32_t i = count - 1; i > 0; --i) {
        const uint32_t at = static_cast<uint32_t>(i);
        if (KeyValue(at, component) != value) return false;
        if (KeyInTangent(at, component) != 0.0f) return false;
        if (KeyOutTangent(at, component) != 0.0f) return false;
    }
    return true;
}

// 0x9e3600. The target's slot 3 is its component count.
bool cSharedChannelCubicKeys::IsConstant()
{
    const int32_t components = GetTarget()->KeyChannelCount();
    for (int32_t i = 0; i < components; ++i) {
        if (!IsComponentConstant(static_cast<uint32_t>(i))) {
            SetFlag(false);
            return false;
        }
    }
    SetFlag(true);
    return true;
}

// 0x9e4e20.
void cSharedChannelCubicKeys::Collapse()
{
    IsConstant();
    const int32_t components = GetTarget()->KeyChannelCount();
    for (int32_t c = 0; c < components; ++c) {
        const uint32_t component = static_cast<uint32_t>(c);
        if (!IsComponentConstant(component)) continue;
        for (int32_t i = KeyCount(component) - 1; i > 0; --i) EraseKey(static_cast<uint32_t>(i), component);
    }
}

// 0x9e49b0. Slot 52 is asked first (its answer unused). The place is the first key whose time `time` is not at or past
// (the first key for a NaN time). The latest time follows a later key.
void cSharedChannelCubicKeys::InsertKey(float time, float value, float inTangent, float outTangent, uint32_t channel,
                                        bool replace)
{
    KeyCount(channel);
    CubicKeyList &keys = Keys(channel);
    CubicKey *const begin = keys.data();
    CubicKey *const end = begin + keys.size();
    CubicKey *p = begin;
    while (p != end && time >= p->time) ++p;
    size_t at = static_cast<size_t>(p - begin);
    if (at >= 2 && time == p[-2].time && replace) {
        keys.erase(keys.begin() + (at - 1));
        --at;
    }
    keys.insert(keys.begin() + at, CubicKey{time, value, inTangent, outTangent});
    if (time > mMaxTime) mMaxTime = time;
}

// 0x9e4710. For each of the source's component 0 keys (time, value A, in-tangent B, out-tangent C): slot 50 finds the
// key at or before its time from the furthest index found so far (an unsigned maximum, so a -1 sticks); with none, the
// key is skipped. Otherwise the keys from there down whose time is at or past B are erased; the key left (if any) gets
// out-tangent C less its value, the one after (if any) in-tangent its value less A; then keys (B, C) and (time, C) and
// (time, A) are inserted (replacing), and slot 40 marks the change.
void cSharedChannelCubicKeys::MergeSteps(cISharedChannelCubicKeys *source, uint32_t component)
{
    const int32_t count = source->KeyCount(0);
    uint32_t furthest = 0;
    uint32_t start = 0;
    for (int32_t j = 0; j < count; ++j) {
        float value, in, out;
        const float time = source->GetKey(static_cast<uint32_t>(j), 0, &value, &in, &out);
        int32_t k = FindKey(time, start, component);
        if (static_cast<uint32_t>(k) > furthest) furthest = static_cast<uint32_t>(k);
        if (k >= 0) {
            do {
                if (!(KeyTime(static_cast<uint32_t>(k), component) >= in)) break;
                EraseKey(static_cast<uint32_t>(k), component);
            } while (--k >= 0);
            float before = out;
            if (k >= 0) {
                const float v = KeyValue(static_cast<uint32_t>(k), component);
                before = v;
                SetKeyOutTangent(out - v, static_cast<uint32_t>(k), component);
            }
            float after = value;
            if (k < KeyCount(component) - 1) {
                ++k;
                after = KeyValue(static_cast<uint32_t>(k), component);
                SetKeyInTangent(after - value, static_cast<uint32_t>(k), component);
            }
            InsertKey(in, out, out - before, 0.0f, component, true);
            InsertKey(time, out, 0.0f, 0.0f, component, true);
            InsertKey(time, value, 0.0f, after - value, component, true);
            MarkSteps();
        }
        start = furthest;
    }
}

} // namespace nGZSceneDBAnim
