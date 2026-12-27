// The v4 key slots folded with cSharedChannelCubicKeysConstProxy3 (vtable 0xe68200): one body each, referenced only
// from the two classes' vtables, both ours (lanes 261116r and 261117c). Hooked under docs/verification.md row 29 and
// tested through both classes' table copies (anim_keys_v4.cpp, anim_keys_v5.cpp). Slot 18 is shared_vf_a2a1b0, also
// referenced only from these two vtables (the one-family rule). They are cSharedChannelCubicKeysConstProxy2's overrides
// (lane 261122r); the hook rows enter them through the adapters at the end, which Proxy3's elements reach too: Proxy3
// has the same layout (both mirror image::ElementV3), and every slot these bodies use is called virtually.
#include "sg/cSharedChannelCubicKeysConstProxy2.h"

#include "ifaces/cIChannelHandler.h"
#include "ifaces/cIChannelType.h"
#include "ifaces/cIChannelTypeSource.h"

namespace nGZSceneDBAnim {

// 0xa2b410. The time of key `index` (bits 0-14 of its first dword); 0 when the size index is 3.
float cSharedChannelCubicKeysConstProxy2::KeyTime(uint32_t index, uint32_t component)
{
    const uint32_t stride = Stride(SizeIndex(mComponents[component].desc));
    if (stride == 0) return 0.0f;
    return Time(ReadU32(Keys(component), index * stride));
}

// 0xa2acc0. The value of key `index` (bits 15-31, signed, times the scale). ORIGINAL-BUG: undecoded key types (size
// index 3, scale index 5-7) return the index argument's bits.
float cSharedChannelCubicKeysConstProxy2::KeyValue(uint32_t index, uint32_t component)
{
    const uint32_t desc = mComponents[component].desc;
    float scale;
    const uint32_t stride = Stride(SizeIndex(desc));
    if (stride == 0 || !Scale(ScaleIndex(desc), scale)) return Bits(index);
    return Value(ReadU32(Keys(component), index * stride), scale);
}

// 0xa2aae0. The index of the last key at or before `time`, searched from the hint (clamped to the last key): forward
// while the next key's time is not after `time`, backward while `time` is not after the key's. -1 before the first
// key or when there are no keys. A NaN time searches backward from the hint and finds nothing. With the size index 3
// (stride 0) every key is the first: forward finds the last index, backward -1.
int32_t cSharedChannelCubicKeysConstProxy2::FindKey(float time, uint32_t hint, uint32_t component)
{
    const uint32_t desc = mComponents[component].desc;
    const uint32_t count = desc & 0xffff;
    if (count == 0) return -1;
    if (hint >= count) hint = count - 1;
    const uint32_t stride = Stride(SizeIndex(desc));
    const uint8_t *const keys = Keys(component);
    const uint8_t *p = keys + stride * hint;
    if (time >= Time(ReadU32(p, 0))) {
        const uint8_t *const end = keys + stride * count;
        for (const uint8_t *q = p + stride; q != end; q += stride) {
            if (Time(ReadU32(q, 0)) > time) return static_cast<int32_t>(static_cast<uint32_t>(q - keys) / stride - 1);
        }
        return static_cast<int32_t>(count - 1);
    }
    while (p != keys) {
        p -= stride;
        if (time > Time(ReadU32(p, 0))) return static_cast<int32_t>(static_cast<uint32_t>(p - keys) / stride);
    }
    return -1;
}

// 0xa2b810: 0 when the target (slot 15, a virtual call) is null, else the count (descriptor bits 0-15).
int32_t cSharedChannelCubicKeysConstProxy2::KeyCount(uint32_t component)
{
    if (GetTarget() == nullptr) return 0;
    return static_cast<int32_t>(mComponents[component].desc & 0xffff);
}

// 0xa2a1b0, slot 18. Hands `time`, the word, `other` and this element to slot 6 of the object that slot 4 of the target
// (slot 15) returns, when `other`'s slot 5 object is that same target and slot 0 or, failing that, slot 4 of the two
// agree (other's object asked first each time). False when `other` is null or either object is. The target is asked
// three times and other's slot 5 twice, all virtual calls, in the original's order. The answer is a bool (al).
uint32_t cSharedChannelCubicKeysConstProxy2::Apply(float time, int32_t *ids, void *other)
{
    if (other == nullptr) return false;
    // `other`: the output, a cIChannelData; its slot 5 is its channel type.
    ifaces::cIChannelTypeSource *const source = static_cast<ifaces::cIChannelTypeSource *>(other);
    if (source->Type() == nullptr) return false;
    if (GetTarget() == nullptr) return false;
    ifaces::cIChannelType *const target = GetTarget();
    ifaces::cIChannelType *const theirs = source->Type();
    if (theirs != target) return false;
    const uint32_t theirCount = theirs->ComponentCount();
    if (theirCount != target->ComponentCount()) {
        ifaces::cIChannelHandler *const theirHandler = theirs->GetHandler();
        if (theirHandler != target->GetHandler()) return false;
    }
    ifaces::cIChannelHandler *const handler = GetTarget()->GetHandler();
    return static_cast<uint8_t>(handler->Apply(time, ids, other, this)) != 0;
}

// ---- adapters (also Proxy3's slots 46, 47, 50, 52 and 18) ----

float __fastcall cSharedChannelCubicKeysConstProxy2Adapters::KeyTime(Object *self, void *, uint32_t index,
                                                                    uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyTime(index, channel);
}
float __fastcall cSharedChannelCubicKeysConstProxy2Adapters::KeyValue(Object *self, void *, uint32_t index,
                                                                     uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyValue(index, channel);
}
int32_t __fastcall cSharedChannelCubicKeysConstProxy2Adapters::FindKey(Object *self, void *, float time, uint32_t hint,
                                                                      uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::FindKey(time, hint, channel);
}
int32_t __fastcall cSharedChannelCubicKeysConstProxy2Adapters::KeyCount(Object *self, void *, uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyCount(channel);
}
bool __fastcall cSharedChannelCubicKeysConstProxy2Adapters::Apply(Object *self, void *, float time, int32_t *ids,
                                                                 void *other)
{
    [[msvc::forceinline_calls]] return self->Object::Apply(time, ids, other) != 0;
}

} // namespace nGZSceneDBAnim
