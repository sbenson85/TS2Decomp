#include "sg/cSharedChannelCubicKeysConstProxy2.h"

#include "rz/cRZString.h"
#include "sg/cSGResource.h"
#include "sg/cSharedChannelCubicKeysProxyFamily.h"

#include <new>
#include <string>

// The constructor's hook symbol (the header's AN_cSharedChannelCubicKeysConstProxy2_Constructor).
#pragma comment(linker, "/alternatename:_AN_cSharedChannelCubicKeysConstProxy2_Constructor=??0cSharedChannelCubicKeysConstProxy2@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

using Proxy2 = cSharedChannelCubicKeysConstProxy2;

constexpr float kDerivedTangent = 0.030000001192092896f; // 0xe681f4 (0x3cf5c290, one ulp above 0.03f)
constexpr float kThree = 3.0f;                           // 0xd9ff30

// The derived tangent of 4-byte keys between key i - 1 and key i: each value scaled, then the difference times 0.03.
float Derived(const uint8_t *keys, uint32_t i, float scale)
{
    const float later = Proxy2::Value(Proxy2::ReadU32(keys, i * 4), scale);
    const float earlier = Proxy2::Value(Proxy2::ReadU32(keys, i * 4 - 4), scale);
    return (later - earlier) * kDerivedTangent;
}

// The family's bodies take the element as image::ElementV3, the layout this class's fields mirror (the header's
// static_asserts); they reach every slot through the element's own vtable, so they act on this object as on the image's.
cSharedChannelCubicKeysProxyFamily *Family(Proxy2 *proxy) { return reinterpret_cast<cSharedChannelCubicKeysProxyFamily *>(proxy); }

bool Decoded(uint32_t desc) { return Proxy2::SizeIndex(desc) != 3 && Proxy2::ScaleIndex(desc) <= 4; }

} // namespace

// Out of line, so the hook row has a body to name.
cSharedChannelCubicKeysConstProxy2::cSharedChannelCubicKeysConstProxy2() {}

// 0xa2a1a0: ReadImage (0xa16630) calls it on each v4 element: the constructor in place, which stores the vtable and
// nothing else.
cSharedChannelCubicKeysConstProxy2 *cSharedChannelCubicKeysConstProxy2::PlaceVTable()
{
    return new (this) cSharedChannelCubicKeysConstProxy2;
}

// ---- cIGZUnknown and the referent ----

bool cSharedChannelCubicKeysConstProxy2::QueryInterface(uint32_t riid, void **ppv) { return Family(this)->QueryInterface(riid, ppv); }
// The element lives as long as its image: no count.
uint32_t cSharedChannelCubicKeysConstProxy2::AddRef() { return 1; }
uint32_t cSharedChannelCubicKeysConstProxy2::Release() { return 1; }
void cSharedChannelCubicKeysConstProxy2::Read(ifaces::cIGZPersistReader *) {}

// 0xa2b830. A new cRZString holding the class name (34 characters, so the std::string allocates a 0x30-byte buffer,
// capacity 0x2f), AddRef'd (string slot 1), then the type id and the count 2.
cPersistTypeInfo cSharedChannelCubicKeysConstProxy2::GetTypeInfo()
{
    auto *const string = new ::cRZString("cSharedChannelCubicKeysConstProxy2");
    cPersistTypeInfo info;
    info.mName = string;
    info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = 2;
    return info;
}

void cSharedChannelCubicKeysConstProxy2::Write(ifaces::cIGZPersistWriter *) {}

// shared_vf_a29850 (folded with six other image-element classes): the owner's virtual base (the cISGResource face of
// the cAnimResourceConst), 0 without an owner. The referent slot is declared a word (other classes answer a number
// there), so the face is handed out as one.
void *cSharedChannelCubicKeysConstProxy2::GetOwnerInfo()
{
    if (mOwner == nullptr) return 0;
    return static_cast<nGZSceneGraph::cISGResource *>(mOwner);
}

// ---- cISharedChannel: an element is read-only, so the setters do nothing ----

uint32_t cSharedChannelCubicKeysConstProxy2::SetTarget(void *, uint32_t) { return 0; }
void cSharedChannelCubicKeysConstProxy2::SetOwner(void *) {}
uint32_t cSharedChannelCubicKeysConstProxy2::SetName(const char *) { return 0; }
std::string *cSharedChannelCubicKeysConstProxy2::SetText(const char *) { return nullptr; }
void cSharedChannelCubicKeysConstProxy2::Unidentified11(uint32_t) {}
bool cSharedChannelCubicKeysConstProxy2::IsConstant() { return false; }
void cSharedChannelCubicKeysConstProxy2::Collapse() {}
uint32_t cSharedChannelCubicKeysConstProxy2::ForEachBetween(float, float, float, uint32_t) { return 0; }
ifaces::cIChannelType *cSharedChannelCubicKeysConstProxy2::GetTarget() { return static_cast<ifaces::cIChannelType *>(mTarget); }
uint32_t cSharedChannelCubicKeysConstProxy2::ChannelTypeId() { return mTargetWord; }

uint32_t cSharedChannelCubicKeysConstProxy2::ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c)
{
    return Family(this)->ApplyCached(time, a, b, c);
}

const char *cSharedChannelCubicKeysConstProxy2::GetName() { return mName; }
uint32_t cSharedChannelCubicKeysConstProxy2::CopySwappedNameTo(void *string) { return Family(this)->CopySwappedNameTo(static_cast<cINameSinkView *>(string)); }
uint32_t cSharedChannelCubicKeysConstProxy2::GetNameCrc() { return mNameCrc; }
uint32_t cSharedChannelCubicKeysConstProxy2::GetSwappedNameCrc() { return mSwappedNameCrc; }
const char *cSharedChannelCubicKeysConstProxy2::GetText() { return mName3; }
int32_t cSharedChannelCubicKeysConstProxy2::FindTextIndex() { return Family(this)->FindRecordIndex(); }
cIIKChain *cSharedChannelCubicKeysConstProxy2::FindTextItem() { return Family(this)->FindRecord(); }
float cSharedChannelCubicKeysConstProxy2::Duration() { return Family(this)->Duration(); }
// 0xa29f70 sets only al (eax's upper bytes are this pointer's).
uint32_t cSharedChannelCubicKeysConstProxy2::ReplacesBase() { return Family(this)->Flag(); }
bool cSharedChannelCubicKeysConstProxy2::GetFlag() { return (mConstantBits & 1) != 0; }

// ---- cISharedChannelCubicKeys: the editing slots do nothing ----

void cSharedChannelCubicKeysConstProxy2::ReserveKeys(uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy2::AddKey(float, float, float, float, uint32_t, bool) {}
void cSharedChannelCubicKeysConstProxy2::InsertKey(float, float, float, float, uint32_t, bool) {}
void cSharedChannelCubicKeysConstProxy2::EraseKey(uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy2::ClearKeys(uint32_t) {}
void cSharedChannelCubicKeysConstProxy2::ClearAllKeys() {}
void cSharedChannelCubicKeysConstProxy2::SetKeyTime(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy2::SetKeyValue(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy2::SetKeyInTangent(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy2::SetKeyOutTangent(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy2::SetReplacesBase(bool) {}
void cSharedChannelCubicKeysConstProxy2::MarkSteps() {}
void cSharedChannelCubicKeysConstProxy2::Optimize(bool, bool, cISharedChannelCubicKeys *) {}
void cSharedChannelCubicKeysConstProxy2::ShiftKeyTimes(uint32_t) {}
void cSharedChannelCubicKeysConstProxy2::FitTangents(uint32_t, uint32_t) {}
int32_t cSharedChannelCubicKeysConstProxy2::KeyCapacity(uint32_t) { return 0; }

// 0xa2b4e0. Stores the value, then the tangents (4-byte keys: out then in, both 0; 6-byte: the one tangent, out then
// in; 8-byte: in, then out), each field read just before its store; then reads the key's first dword again and
// returns its time. ORIGINAL-BUG: undecoded key types (size index 3, scale index 5-7) store nothing and return the
// index argument's bits.
float cSharedChannelCubicKeysConstProxy2::GetKey(uint32_t index, uint32_t component, float *value, float *tangentIn,
                                                 float *tangentOut)
{
    const uint32_t desc = mComponents[component].desc;
    if (!Decoded(desc)) return Bits(index);
    float scale;
    Scale(ScaleIndex(desc), scale);
    const uint8_t *const keys = Keys(component);
    const uint32_t at = index * Stride(SizeIndex(desc));
    *value = Value(ReadU32(keys, at), scale);
    switch (SizeIndex(desc)) {
    case 0:
        *tangentOut = 0.0f;
        *tangentIn = 0.0f;
        break;
    case 1: {
        const float tangent = Tangent(ReadS16(keys, at + 4));
        *tangentOut = tangent;
        *tangentIn = tangent;
        break;
    }
    default:
        *tangentIn = Tangent(ReadS16(keys, at + 4));
        *tangentOut = Tangent(ReadS16(keys, at + 6));
        break;
    }
    return Time(ReadU32(keys, at));
}

// 0xa2aec0. 4-byte keys: 0 for the first key and for single-key components (the descriptor's low word 1), else the
// derived tangent from the previous key. 6- and 8-byte keys: the short at +4. ORIGINAL-BUG: undecoded types return the
// index argument's bits.
float cSharedChannelCubicKeysConstProxy2::KeyInTangent(uint32_t index, uint32_t component)
{
    const uint32_t desc = mComponents[component].desc;
    if (!Decoded(desc)) return Bits(index);
    const uint8_t *const keys = Keys(component);
    const uint32_t size = SizeIndex(desc);
    if (size != 0) return Tangent(ReadS16(keys, index * Stride(size) + 4));
    if (index == 0 || static_cast<uint16_t>(desc) == 1) return 0.0f;
    float scale;
    Scale(ScaleIndex(desc), scale);
    return Derived(keys, index, scale);
}

// 0xa2b160. 4-byte keys: 0 for the last key and for single-key components, else the derived tangent to the next key.
// 6-byte keys: the short at +4; 8-byte keys: the short at +6. ORIGINAL-BUG: undecoded types return the index's bits.
float cSharedChannelCubicKeysConstProxy2::KeyOutTangent(uint32_t index, uint32_t component)
{
    const uint32_t desc = mComponents[component].desc;
    if (!Decoded(desc)) return Bits(index);
    const uint8_t *const keys = Keys(component);
    const uint32_t size = SizeIndex(desc);
    if (size == 1) return Tangent(ReadS16(keys, index * 6 + 4));
    if (size == 2) return Tangent(ReadS16(keys, index * 8 + 6));
    const uint32_t count = desc & 0xffff;
    if (index == count - 1 || count == 1) return 0.0f;
    float scale;
    Scale(ScaleIndex(desc), scale);
    return Derived(keys, index + 1, scale);
}

// 0xa2a260. Hermite interpolation between the key FindKey (slot 50, a virtual call, the hint *index)
// returns and the next. The descriptor (count, size and scale) is read before the slot 50 call, the key block after it;
// the 4-byte keys' tangent conditions read the descriptor again. Before the first key the first value, from the last
// key on the last value (a signed compare against the count read first), both with false and the clamped index; between
// two keys the interpolated value, the key's index and true. The output is written before the index.
// ORIGINAL-BUG: with an undecoded scale (5-7) every value is the bits of the `index` pointer; with an undecoded key type
// the tangents are the time (out) and the pointer's bits (in).
bool cSharedChannelCubicKeysConstProxy2::Evaluate(float time, int32_t *index, uint32_t component, float *out)
{
    image::Component *const comps = mComponents;
    const uint32_t desc = comps[component].desc;
    const uint32_t scaleIndex = ScaleIndex(desc);
    const uint32_t size = SizeIndex(desc);
    const int32_t count = static_cast<int32_t>(desc & 0xffff);
    const int32_t found = FindKey(time, static_cast<uint32_t>(*index), component);
    const uint8_t *const keys = static_cast<const uint8_t *>(comps[component].keys);
    uint32_t pointer;
    std::memcpy(&pointer, &index, sizeof(pointer));
    float scale = 0.0f;
    const bool scaled = Scale(scaleIndex, scale);

    if (found == -1) {
        *out = scaled ? Value(ReadU32(keys, 0), scale) : Bits(pointer);
        *index = 0;
        return false;
    }
    const int32_t last = count - 1;
    const uint32_t stride = Stride(size);
    if (found >= last) {
        *out = scaled ? Value(ReadU32(keys, stride * static_cast<uint32_t>(last)), scale) : Bits(pointer);
        *index = last;
        return false;
    }

    const uint32_t i0 = static_cast<uint32_t>(found), i1 = i0 + 1;
    const uint32_t word0 = ReadU32(keys, i0 * stride);
    const uint32_t word1 = ReadU32(keys, i1 * stride);
    const float t0 = Time(word0), t1 = Time(word1);
    float u = 0.0f;
    if (t1 > t0) u = (time - t0) / (t1 - t0);

    float m0, m1;
    switch (scaleIndex << 2 | size) {
    case 0x0:
    case 0x4:
    case 0x8:
    case 0xc:
    case 0x10: {
        const uint32_t now = comps[component].desc;
        const uint32_t n = now & 0xffff;
        m0 = (i0 == n - 1 || n == 1) ? 0.0f : Derived(keys, i1, scale);
        m1 = (i1 == 0 || static_cast<uint16_t>(now) == 1) ? 0.0f : Derived(keys, i1, scale);
        break;
    }
    case 0x1:
    case 0x5:
    case 0x9:
    case 0xd:
    case 0x11:
        m0 = Tangent(ReadS16(keys, i0 * 6 + 4));
        m1 = Tangent(ReadS16(keys, i1 * 6 + 4));
        break;
    case 0x2:
    case 0x6:
    case 0xa:
    case 0xe:
    case 0x12:
        m0 = Tangent(ReadS16(keys, i0 * 8 + 6));
        m1 = Tangent(ReadS16(keys, i1 * 8 + 4));
        break;
    default:
        m0 = time;
        m1 = Bits(pointer);
        break;
    }

    float v0 = Bits(pointer), v1 = Bits(pointer);
    if (scaled) {
        v0 = Value(word0, scale);
        v1 = Value(word1, scale);
    }
    float result = v0;
    if (u != 0.0f) {
        const float a = v0 + v0 - (v1 + v1) + m0 + m1;
        const float b = v1 * kThree - v0 * kThree - (m0 + m0) - m1;
        result = ((a * u + b) * u + m0) * u + v0;
    }
    *out = result;
    *index = found;
    return true;
}

bool cSharedChannelCubicKeysConstProxy2::FindKeyRange(float, float, uint32_t, uint32_t, int32_t *, int32_t *)
{
    return false;
}

uint8_t cSharedChannelCubicKeysConstProxy2::HasSteps() { return 0; }

float *cSharedChannelCubicKeysConstProxy2::EvaluateRange(float, float, float, uint32_t *, uint32_t, float *, float *)
{
    return nullptr;
}

bool cSharedChannelCubicKeysConstProxy2::Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope)
{
    return Family(this)->Hermite(time, index, channel, value, slope);
}

void *cSharedChannelCubicKeysConstProxy2::Record() { return Family(this)->Record(); }
void cSharedChannelCubicKeysConstProxy2::Unidentified58(uint32_t, uint32_t) {}

// ---- adapters ----

SharedChannelTypeName *__fastcall cSharedChannelCubicKeysConstProxy2Adapters::GetTypeName(Object *self, void *,
                                                                                          SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = self->Object::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
float __fastcall cSharedChannelCubicKeysConstProxy2Adapters::GetKey(Object *self, void *, uint32_t index,
                                                                   uint32_t channel, float *value, float *inTangent,
                                                                   float *outTangent)
{
    [[msvc::forceinline_calls]] return self->Object::GetKey(index, channel, value, inTangent, outTangent);
}
float __fastcall cSharedChannelCubicKeysConstProxy2Adapters::KeyInTangent(Object *self, void *, uint32_t index,
                                                                         uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyInTangent(index, channel);
}
float __fastcall cSharedChannelCubicKeysConstProxy2Adapters::KeyOutTangent(Object *self, void *, uint32_t index,
                                                                          uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyOutTangent(index, channel);
}
bool __fastcall cSharedChannelCubicKeysConstProxy2Adapters::Evaluate(Object *self, void *, float time, int32_t *index,
                                                                    uint32_t channel, float *out)
{
    [[msvc::forceinline_calls]] return self->Object::Evaluate(time, index, channel, out);
}

} // namespace nGZSceneDBAnim
