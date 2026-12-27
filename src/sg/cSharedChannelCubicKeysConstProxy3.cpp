#include "sg/cSharedChannelCubicKeysConstProxy3.h"

#include "game/vtable.h"
#include "misc/X87.h"
#include "rz/cRZString.h"
#include "sg/cSGResource.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.math.h"
#include "sg/cSharedChannelCubicKeysProxyFamily.h"

#include <cmath>
#include <new>
#include <string>

// The constructor's hook symbol (the header's AN_cSharedChannelCubicKeysConstProxy3_Constructor).
#pragma comment(linker, "/alternatename:_AN_cSharedChannelCubicKeysConstProxy3_Constructor=??0cSharedChannelCubicKeysConstProxy3@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

using Proxy2 = cSharedChannelCubicKeysConstProxy2;
using Proxy3 = cSharedChannelCubicKeysConstProxy3;
using Proxy2Adapters = cSharedChannelCubicKeysConstProxy2Adapters;
using proxy4math::SseDiv;
using proxy4math::SseSub;

// The family's bodies take the element as image::ElementV3, the layout this class's fields mirror (the header's
// static_asserts); they reach every slot through the element's own vtable, so they act on this object as on the image's.
cSharedChannelCubicKeysProxyFamily *Family(Proxy3 *proxy) { return reinterpret_cast<cSharedChannelCubicKeysProxyFamily *>(proxy); }

bool Decoded(uint32_t desc) { return Proxy2::SizeIndex(desc) != 3 && Proxy2::ScaleIndex(desc) <= 4; }

const uint8_t *KeysOf(const image::Component *comps, uint32_t component)
{
    return static_cast<const uint8_t *>(comps[component].keys);
}

float TimeAt(const uint8_t *key) { return Proxy2::Time(Proxy2::ReadU32(key, 0)); }
float ValueAt(const uint8_t *key, float scale) { return Proxy2::Value(Proxy2::ReadU32(key, 0), scale); }

// A tangent scale times a span of key times, as the x87 multiplies them (fmul, then a float store). Both factors are
// floats with few significant bits (at most 10 and 15), so their product is exact in a double; the x87 then rounds it to
// a float once, by its rounding control (at any precision: the 24-bit fmul and the store round alike). So: the exact
// product, then the float the x87's rounding control picks, whatever the SSE rounding is. (With at most 25 significant
// bits, an inexact product is always halfway between two floats; the nearest branch keeps the general rule anyway.)
float X87Product(float scale, float span)
{
    const double exact = static_cast<double>(scale) * static_cast<double>(span);
    const float near = static_cast<float>(exact);
    if (static_cast<double>(near) == exact) return near;
    float lo = near, hi = near;
    if (static_cast<double>(near) < exact) hi = std::nextafter(near, INFINITY);
    else lo = std::nextafter(near, -INFINITY);
    switch ((x87::ControlWord() >> 10) & 3) {
    case 1: return lo;                     // down
    case 2: return hi;                     // up
    case 3: return exact > 0.0 ? lo : hi;  // toward zero
    default: {
        const double below = exact - static_cast<double>(lo), above = static_cast<double>(hi) - exact;
        if (below != above) return below < above ? lo : hi;
        return (proxy4math::ToBits(lo) & 1) == 0 ? lo : hi;
    }
    }
}

// Tangent in of key `index` (not the first): 4-byte keys the value difference to the previous key; 6- and 8-byte keys
// the scale word at +4 times the span from the previous key.
float TangentIn(const uint8_t *keys, uint32_t index, uint32_t size, float scale)
{
    if (size == 0) return SseSub(ValueAt(keys + index * 4, scale), ValueAt(keys + index * 4 - 4, scale));
    const uint32_t stride = Proxy2::Stride(size);
    const uint8_t *const key = keys + index * stride;
    const float scaleWord = reinterpret_cast<const Proxy3::Key *>(key)->ScaleIn();
    return X87Product(scaleWord, SseSub(TimeAt(key), TimeAt(key - stride)));
}

// Tangent out of key `index` (not the last): 4-byte keys the value difference to the next key; 6-byte keys the scale
// word at +4, 8-byte keys the one at +6, times the span to the next key.
float TangentOut(const uint8_t *keys, uint32_t index, uint32_t size, float scale)
{
    if (size == 0) return SseSub(ValueAt(keys + index * 4 + 4, scale), ValueAt(keys + index * 4, scale));
    const uint32_t stride = Proxy2::Stride(size);
    const uint8_t *const key = keys + index * stride;
    const Proxy3::Key *const words = reinterpret_cast<const Proxy3::Key *>(key);
    const float scaleWord = size == 1 ? words->ScaleIn() : words->ScaleOut();
    return X87Product(scaleWord, SseSub(TimeAt(key + stride), TimeAt(key)));
}

bool FirstEdge(uint32_t index, uint32_t desc) { return index == 0 || static_cast<uint16_t>(desc) == 1; }

bool LastEdge(uint32_t index, uint32_t desc)
{
    const uint32_t count = desc & 0xffff;
    return index == count - 1 || count == 1;
}

} // namespace

// 0xa2c3e0 (ecx = the key).
float cSharedChannelCubicKeysConstProxy3::Key::ScaleIn() const
{
    return proxy4math::TangentScale(proxy4math::Word(reinterpret_cast<const uint8_t *>(this) + 4));
}

// 0xa2d9c0 (ecx = the key).
float cSharedChannelCubicKeysConstProxy3::Key::ScaleOut() const
{
    return proxy4math::TangentScale(proxy4math::Word(reinterpret_cast<const uint8_t *>(this) + 6));
}

// Out of line, so the hook row has a body to name.
cSharedChannelCubicKeysConstProxy3::cSharedChannelCubicKeysConstProxy3() {}

// 0xa2b910: ReadImage (0xa16630) calls it on each v5 element: the constructor in place, which stores the vtable and
// nothing else.
cSharedChannelCubicKeysConstProxy3 *cSharedChannelCubicKeysConstProxy3::PlaceVTable()
{
    return new (this) cSharedChannelCubicKeysConstProxy3;
}

// ---- cIGZUnknown and the referent ----

bool cSharedChannelCubicKeysConstProxy3::QueryInterface(uint32_t riid, void **ppv) { return Family(this)->QueryInterface(riid, ppv); }
// The element lives as long as its image: no count.
uint32_t cSharedChannelCubicKeysConstProxy3::AddRef() { return 1; }
uint32_t cSharedChannelCubicKeysConstProxy3::Release() { return 1; }
void cSharedChannelCubicKeysConstProxy3::Read(ifaces::cIGZPersistReader *) {}

// 0xa2da30. A new cRZString holding the class name (34 characters, so the std::string allocates a 0x30-byte buffer,
// capacity 0x2f), AddRef'd (string slot 1), then the type id and the count 2. The string block is freed if building the
// text throws.
cPersistTypeInfo cSharedChannelCubicKeysConstProxy3::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = new ::cRZString("cSharedChannelCubicKeysConstProxy3");
    info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = 2;
    return info;
}

void cSharedChannelCubicKeysConstProxy3::Write(ifaces::cIGZPersistWriter *) {}

// shared_vf_a29850 (folded with six other image-element classes): the owner's virtual base (the cISGResource face of
// the cAnimResourceConst), 0 without an owner. The referent slot is declared a word (other classes answer a number
// there), so the face is handed out as one.
void *cSharedChannelCubicKeysConstProxy3::GetOwnerInfo()
{
    if (mOwner == nullptr) return 0;
    return static_cast<nGZSceneGraph::cISGResource *>(mOwner);
}

// ---- cISharedChannel: an element is read-only, so the setters do nothing ----

uint32_t cSharedChannelCubicKeysConstProxy3::SetTarget(void *, uint32_t) { return 0; }
void cSharedChannelCubicKeysConstProxy3::SetOwner(void *) {}
uint32_t cSharedChannelCubicKeysConstProxy3::SetName(const char *) { return 0; }
std::string *cSharedChannelCubicKeysConstProxy3::SetText(const char *) { return nullptr; }
void cSharedChannelCubicKeysConstProxy3::Unidentified11(uint32_t) {}
bool cSharedChannelCubicKeysConstProxy3::IsConstant() { return false; }
void cSharedChannelCubicKeysConstProxy3::Collapse() {}
uint32_t cSharedChannelCubicKeysConstProxy3::ForEachBetween(float, float, float, uint32_t) { return 0; }
ifaces::cIChannelType *cSharedChannelCubicKeysConstProxy3::GetTarget() { return static_cast<ifaces::cIChannelType *>(mTarget); }
uint32_t cSharedChannelCubicKeysConstProxy3::ChannelTypeId() { return mTargetWord; }

uint32_t cSharedChannelCubicKeysConstProxy3::ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c)
{
    return Family(this)->ApplyCached(time, a, b, c);
}

const char *cSharedChannelCubicKeysConstProxy3::GetName() { return mName; }
uint32_t cSharedChannelCubicKeysConstProxy3::CopySwappedNameTo(void *string) { return Family(this)->CopySwappedNameTo(static_cast<cINameSinkView *>(string)); }
uint32_t cSharedChannelCubicKeysConstProxy3::GetNameCrc() { return mNameCrc; }
uint32_t cSharedChannelCubicKeysConstProxy3::GetSwappedNameCrc() { return mSwappedNameCrc; }
const char *cSharedChannelCubicKeysConstProxy3::GetText() { return mName3; }
int32_t cSharedChannelCubicKeysConstProxy3::FindTextIndex() { return Family(this)->FindRecordIndex(); }
cIIKChain *cSharedChannelCubicKeysConstProxy3::FindTextItem() { return Family(this)->FindRecord(); }
float cSharedChannelCubicKeysConstProxy3::Duration() { return Family(this)->Duration(); }
// 0xa29f70 sets only al (eax's upper bytes are this pointer's).
uint32_t cSharedChannelCubicKeysConstProxy3::ReplacesBase() { return Family(this)->Flag(); }
bool cSharedChannelCubicKeysConstProxy3::GetFlag() { return (mConstantBits & 1) != 0; }

// ---- cISharedChannelCubicKeys: the editing slots do nothing ----

void cSharedChannelCubicKeysConstProxy3::ReserveKeys(uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy3::AddKey(float, float, float, float, uint32_t, bool) {}
void cSharedChannelCubicKeysConstProxy3::InsertKey(float, float, float, float, uint32_t, bool) {}
void cSharedChannelCubicKeysConstProxy3::EraseKey(uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy3::ClearKeys(uint32_t) {}
void cSharedChannelCubicKeysConstProxy3::ClearAllKeys() {}
void cSharedChannelCubicKeysConstProxy3::SetKeyTime(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy3::SetKeyValue(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy3::SetKeyInTangent(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy3::SetKeyOutTangent(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy3::SetReplacesBase(bool) {}
void cSharedChannelCubicKeysConstProxy3::MarkSteps() {}
void cSharedChannelCubicKeysConstProxy3::Optimize(bool, bool, cISharedChannelCubicKeys *) {}
void cSharedChannelCubicKeysConstProxy3::ShiftKeyTimes(uint32_t) {}
void cSharedChannelCubicKeysConstProxy3::FitTangents(uint32_t, uint32_t) {}
int32_t cSharedChannelCubicKeysConstProxy3::KeyCapacity(uint32_t) { return 0; }

// 0xa2caf0. Stores the value, the tangent in and the tangent out, in that order; each tangent's edge test reads the
// descriptor again and its keys read the key pointer again (after the earlier stores). Returns the time of the key's
// first dword, read again after the stores. ORIGINAL-BUG: undecoded key types (size index 3, scale index 5-7) store
// nothing and return the index argument's bits.
float cSharedChannelCubicKeysConstProxy3::GetKey(uint32_t index, uint32_t component, float *value, float *tangentIn,
                                                 float *tangentOut)
{
    image::Component *const comps = mComponents;
    const uint32_t desc = comps[component].desc;
    if (!Decoded(desc)) return Proxy2::Bits(index);
    float scale;
    Proxy2::Scale(Proxy2::ScaleIndex(desc), scale);
    const uint32_t size = Proxy2::SizeIndex(desc);
    const uint8_t *const key = KeysOf(comps, component) + index * Proxy2::Stride(size);
    *value = ValueAt(key, scale);
    float in = 0.0f;
    if (!FirstEdge(index, comps[component].desc)) in = TangentIn(KeysOf(comps, component), index, size, scale);
    *tangentIn = in;
    float out = 0.0f;
    if (!LastEdge(index, comps[component].desc)) out = TangentOut(KeysOf(comps, component), index, size, scale);
    *tangentOut = out;
    return TimeAt(key);
}

// 0xa2c450. 0 for the first key and for single-key components (the descriptor's low word 1), else the tangent from the
// previous key. ORIGINAL-BUG: undecoded types return the index argument's bits.
float cSharedChannelCubicKeysConstProxy3::KeyInTangent(uint32_t index, uint32_t component)
{
    const uint32_t desc = mComponents[component].desc;
    if (!Decoded(desc)) return Proxy2::Bits(index);
    if (FirstEdge(index, desc)) return 0.0f;
    float scale;
    Proxy2::Scale(Proxy2::ScaleIndex(desc), scale);
    return TangentIn(KeysOf(mComponents, component), index, Proxy2::SizeIndex(desc), scale);
}

// 0xa2c790. 0 for the last key (index == count - 1, 32-bit) and for single-key components, else the tangent to the
// next key. ORIGINAL-BUG: undecoded types return the index argument's bits.
float cSharedChannelCubicKeysConstProxy3::KeyOutTangent(uint32_t index, uint32_t component)
{
    const uint32_t desc = mComponents[component].desc;
    if (!Decoded(desc)) return Proxy2::Bits(index);
    if (LastEdge(index, desc)) return 0.0f;
    float scale;
    Proxy2::Scale(Proxy2::ScaleIndex(desc), scale);
    return TangentOut(KeysOf(mComponents, component), index, Proxy2::SizeIndex(desc), scale);
}

// 0xa2b920. Hermite interpolation between the key FindKey (slot 50, a virtual call, the hint *index)
// returns and the next. The descriptor (count, size and scale) is read before the slot 50 call, the key block after it;
// the tangents' edge tests read the descriptor again. Before the first key the first value, from the last key on the
// last value (a signed compare against the count read first), both with false and the clamped index; between two keys
// the interpolated value, the key's index and true. The output is written before the index.
// ORIGINAL-BUG: with an undecoded scale (5-7) every value is the time argument (outside the keys) or the key fraction u
// (between them); with an undecoded key type both tangents are u.
bool cSharedChannelCubicKeysConstProxy3::Evaluate(float time, int32_t *index, uint32_t component, float *out)
{
    image::Component *const comps = mComponents;
    const uint32_t desc = comps[component].desc;
    const uint32_t scaleIndex = Proxy2::ScaleIndex(desc);
    const uint32_t size = Proxy2::SizeIndex(desc);
    const int32_t count = static_cast<int32_t>(desc & 0xffff);
    const int32_t found = FindKey(time, static_cast<uint32_t>(*index), component);
    float scale = 0.0f;
    const bool scaled = Proxy2::Scale(scaleIndex, scale);

    if (found == -1) {
        *out = scaled ? ValueAt(KeysOf(comps, component), scale) : time;
        *index = 0;
        return false;
    }
    const int32_t last = count - 1;
    const uint32_t stride = Proxy2::Stride(size);
    if (found >= last) {
        *out = scaled ? ValueAt(KeysOf(comps, component) + stride * static_cast<uint32_t>(last), scale) : time;
        *index = last;
        return false;
    }

    const uint8_t *const keys = KeysOf(comps, component);
    const uint32_t i0 = static_cast<uint32_t>(found), i1 = i0 + 1;
    const uint8_t *const key0 = keys + i0 * stride;
    const uint32_t word1 = Proxy2::ReadU32(keys, i1 * stride);
    const float t0 = TimeAt(key0), t1 = Proxy2::Time(word1);
    float u = 0.0f;
    if (t1 > t0) u = SseDiv(SseSub(time, t0), SseSub(t1, t0));

    float m0 = u, m1 = u;
    if (Proxy2::KeyType(desc) <= 0x12 && size != 3) {
        m0 = LastEdge(i0, comps[component].desc) ? 0.0f : TangentOut(keys, i0, size, scale);
        m1 = FirstEdge(i1, comps[component].desc) ? 0.0f : TangentIn(keys, i1, size, scale);
    }

    float v0 = u, v1 = u;
    if (scaled) {
        v0 = ValueAt(key0, scale);
        v1 = Proxy2::Value(word1, scale);
    }
    float result = v0;
    if (u != 0.0f) result = proxy4math::Hermite(v0, v1, m0, m1, u, true);
    *out = result;
    *index = found;
    return true;
}


// ---- the bodies shared with Proxy2 (one each in the image, cSharedChannelCubicKeysProxyShared.cpp): Proxy2's hooked
// entries, which take an element of either class (they read only the fields both mirror and call the element's slots
// through its own vtable) ----

namespace {
cSharedChannelCubicKeysConstProxy2 *Shared(cSharedChannelCubicKeysConstProxy3 *proxy)
{
    return reinterpret_cast<cSharedChannelCubicKeysConstProxy2 *>(proxy);
}
} // namespace

uint32_t cSharedChannelCubicKeysConstProxy3::Apply(float time, int32_t *ids, void *other)
{
    return Proxy2Adapters::Apply(Shared(this), nullptr, time, ids, other);
}
float cSharedChannelCubicKeysConstProxy3::KeyTime(uint32_t index, uint32_t channel)
{
    return Proxy2Adapters::KeyTime(Shared(this), nullptr, index, channel);
}
float cSharedChannelCubicKeysConstProxy3::KeyValue(uint32_t index, uint32_t channel)
{
    return Proxy2Adapters::KeyValue(Shared(this), nullptr, index, channel);
}
int32_t cSharedChannelCubicKeysConstProxy3::FindKey(float time, uint32_t hint, uint32_t channel)
{
    return Proxy2Adapters::FindKey(Shared(this), nullptr, time, hint, channel);
}
int32_t cSharedChannelCubicKeysConstProxy3::KeyCount(uint32_t channel)
{
    return Proxy2Adapters::KeyCount(Shared(this), nullptr, channel);
}

bool cSharedChannelCubicKeysConstProxy3::FindKeyRange(float, float, uint32_t, uint32_t, int32_t *, int32_t *)
{
    return false;
}

uint8_t cSharedChannelCubicKeysConstProxy3::HasSteps() { return 0; }

float *cSharedChannelCubicKeysConstProxy3::EvaluateRange(float, float, float, uint32_t *, uint32_t, float *, float *)
{
    return nullptr;
}

bool cSharedChannelCubicKeysConstProxy3::Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope)
{
    return Family(this)->Hermite(time, index, channel, value, slope);
}

void *cSharedChannelCubicKeysConstProxy3::Record() { return Family(this)->Record(); }
void cSharedChannelCubicKeysConstProxy3::Unidentified58(uint32_t, uint32_t) {}

// ---- adapters ----

SharedChannelTypeName *__fastcall cSharedChannelCubicKeysConstProxy3Adapters::GetTypeName(Object *self, void *,
                                                                                          SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = self->Object::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
float __fastcall cSharedChannelCubicKeysConstProxy3Adapters::GetKey(Object *self, void *, uint32_t index,
                                                                   uint32_t channel, float *value, float *inTangent,
                                                                   float *outTangent)
{
    [[msvc::forceinline_calls]] return self->Object::GetKey(index, channel, value, inTangent, outTangent);
}
float __fastcall cSharedChannelCubicKeysConstProxy3Adapters::KeyInTangent(Object *self, void *, uint32_t index,
                                                                         uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyInTangent(index, channel);
}
float __fastcall cSharedChannelCubicKeysConstProxy3Adapters::KeyOutTangent(Object *self, void *, uint32_t index,
                                                                          uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyOutTangent(index, channel);
}
bool __fastcall cSharedChannelCubicKeysConstProxy3Adapters::Evaluate(Object *self, void *, float time, int32_t *index,
                                                                    uint32_t channel, float *out)
{
    [[msvc::forceinline_calls]] return self->Object::Evaluate(time, index, channel, out);
}

} // namespace nGZSceneDBAnim
