#include "sg/cSharedChannelCubicKeysConstProxy.h"

#include "ifaces/cIChannelHandler.h"
#include "ifaces/cIChannelType.h"
#include "rz/cRZString.h"
#include "sg/cSGResource.h"
#include "sg/cSharedChannelCubicKeysProxyFamily.h"

#include <new>
#include <string>

// The constructor's hook symbol (the header's AN_cSharedChannelCubicKeysConstProxy_Constructor).
#pragma comment(linker, "/alternatename:_AN_cSharedChannelCubicKeysConstProxy_Constructor=??0cSharedChannelCubicKeysConstProxy@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

using image::KeyV3;

// Out of line, so the hook row has a body to name.
cSharedChannelCubicKeysConstProxy::cSharedChannelCubicKeysConstProxy() {}

namespace {

using Proxy = cSharedChannelCubicKeysConstProxy;

// The family's bodies take the element as image::ElementV3, the layout this class's fields mirror (the header's
// static_asserts); they reach every slot through the element's own vtable, so they act on this object as on the image's.
cSharedChannelCubicKeysProxyFamily *Family(Proxy *proxy) { return reinterpret_cast<cSharedChannelCubicKeysProxyFamily *>(proxy); }

} // namespace

// ReadImage's call on each v3 element: the constructor in place, which stores the vtable and nothing else.
cSharedChannelCubicKeysConstProxy *cSharedChannelCubicKeysConstProxy::PlaceVTable()
{
    return new (this) cSharedChannelCubicKeysConstProxy;
}

// ---- cIGZUnknown and the referent ----

bool cSharedChannelCubicKeysConstProxy::QueryInterface(uint32_t riid, void **ppv) { return Family(this)->QueryInterface(riid, ppv); }
// The element lives as long as its image: no count.
uint32_t cSharedChannelCubicKeysConstProxy::AddRef() { return 1; }
uint32_t cSharedChannelCubicKeysConstProxy::Release() { return 1; }
void cSharedChannelCubicKeysConstProxy::Read(ifaces::cIGZPersistReader *) {}

// 0xa2a0c0. A new cRZString holding the class name (33 characters, so the std::string allocates a 0x30-byte buffer,
// capacity 0x2f), AddRef'd (string slot 1), then the type id and the count 2.
cPersistTypeInfo cSharedChannelCubicKeysConstProxy::GetTypeInfo()
{
    auto *const string = new ::cRZString("cSharedChannelCubicKeysConstProxy");
    cPersistTypeInfo info;
    info.mName = string;
    info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = 2;
    return info;
}

void cSharedChannelCubicKeysConstProxy::Write(ifaces::cIGZPersistWriter *) {}

// shared_vf_a29850 (folded with six other image-element classes): the owner's virtual base (the cISGResource face of
// the cAnimResourceConst), 0 without an owner. The referent slot is declared a word (other classes answer a number
// there), so the face is handed out as one.
void *cSharedChannelCubicKeysConstProxy::GetOwnerInfo()
{
    if (mOwner == nullptr) return 0;
    return static_cast<nGZSceneGraph::cISGResource *>(mOwner);
}

// ---- cISharedChannel: an element is read-only, so the setters do nothing ----

uint32_t cSharedChannelCubicKeysConstProxy::SetTarget(void *, uint32_t) { return 0; }
void cSharedChannelCubicKeysConstProxy::SetOwner(void *) {}
uint32_t cSharedChannelCubicKeysConstProxy::SetName(const char *) { return 0; }
std::string *cSharedChannelCubicKeysConstProxy::SetText(const char *) { return nullptr; }
void cSharedChannelCubicKeysConstProxy::Unidentified11(uint32_t) {}
bool cSharedChannelCubicKeysConstProxy::IsConstant() { return false; }
void cSharedChannelCubicKeysConstProxy::Collapse() {}
uint32_t cSharedChannelCubicKeysConstProxy::ForEachBetween(float, float, float, uint32_t) { return 0; }
ifaces::cIChannelType *cSharedChannelCubicKeysConstProxy::GetTarget() { return static_cast<ifaces::cIChannelType *>(mTarget); }
uint32_t cSharedChannelCubicKeysConstProxy::ChannelTypeId() { return mTargetWord; }

uint32_t cSharedChannelCubicKeysConstProxy::ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c)
{
    return Family(this)->ApplyCached(time, a, b, c);
}

// shared_vf_a29980 (also cEventChannelConstProxy's): asks slot 4 of the slot 15 object for a handler and returns what
// its slot 6 makes of `time`, the word, `out` and this element.
uint32_t cSharedChannelCubicKeysConstProxy::Apply(float time, int32_t *ids, void *out)
{
    ifaces::cIChannelHandler *const handler = GetTarget()->GetHandler();
    return handler->Apply(time, ids, out, this);
}

const char *cSharedChannelCubicKeysConstProxy::GetName() { return mName; }
uint32_t cSharedChannelCubicKeysConstProxy::CopySwappedNameTo(void *string) { return Family(this)->CopySwappedNameTo(static_cast<cINameSinkView *>(string)); }
uint32_t cSharedChannelCubicKeysConstProxy::GetNameCrc() { return mNameCrc; }
uint32_t cSharedChannelCubicKeysConstProxy::GetSwappedNameCrc() { return mSwappedNameCrc; }
const char *cSharedChannelCubicKeysConstProxy::GetText() { return mName3; }
int32_t cSharedChannelCubicKeysConstProxy::FindTextIndex() { return Family(this)->FindRecordIndex(); }
cIIKChain *cSharedChannelCubicKeysConstProxy::FindTextItem() { return Family(this)->FindRecord(); }
float cSharedChannelCubicKeysConstProxy::Duration() { return Family(this)->Duration(); }
// 0xa29f70 sets only al (eax's upper bytes are this pointer's).
uint32_t cSharedChannelCubicKeysConstProxy::ReplacesBase() { return Family(this)->Flag(); }
bool cSharedChannelCubicKeysConstProxy::GetFlag() { return (mConstantBits & 1) != 0; }

// ---- cISharedChannelCubicKeys: the editing slots do nothing ----

void cSharedChannelCubicKeysConstProxy::ReserveKeys(uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy::AddKey(float, float, float, float, uint32_t, bool) {}
void cSharedChannelCubicKeysConstProxy::InsertKey(float, float, float, float, uint32_t, bool) {}
void cSharedChannelCubicKeysConstProxy::EraseKey(uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy::ClearKeys(uint32_t) {}
void cSharedChannelCubicKeysConstProxy::ClearAllKeys() {}
void cSharedChannelCubicKeysConstProxy::SetKeyTime(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy::SetKeyValue(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy::SetKeyInTangent(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy::SetKeyOutTangent(float, uint32_t, uint32_t) {}
void cSharedChannelCubicKeysConstProxy::SetReplacesBase(bool) {}
void cSharedChannelCubicKeysConstProxy::MarkSteps() {}
void cSharedChannelCubicKeysConstProxy::Optimize(bool, bool, cISharedChannelCubicKeys *) {}
void cSharedChannelCubicKeysConstProxy::ShiftKeyTimes(uint32_t) {}
void cSharedChannelCubicKeysConstProxy::FitTangents(uint32_t, uint32_t) {}
int32_t cSharedChannelCubicKeysConstProxy::KeyCapacity(uint32_t) { return 0; }

// 0xa2a000: value, tangent in and tangent out through the pointers, in that order; the time is returned.
float cSharedChannelCubicKeysConstProxy::GetKey(uint32_t index, uint32_t channel, float *value, float *inTangent,
                                                float *outTangent)
{
    const KeyV3 &key = Keys(channel)[index];
    *value = key.value;
    *inTangent = key.tangentIn;
    *outTangent = key.tangentOut;
    return key.time;
}

// 0xa29fe0
float cSharedChannelCubicKeysConstProxy::KeyTime(uint32_t index, uint32_t channel) { return Keys(channel)[index].time; }
// 0xa29f80
float cSharedChannelCubicKeysConstProxy::KeyValue(uint32_t index, uint32_t channel) { return Keys(channel)[index].value; }
// 0xa29fa0
float cSharedChannelCubicKeysConstProxy::KeyInTangent(uint32_t index, uint32_t channel)
{
    return Keys(channel)[index].tangentIn;
}
// 0xa29fc0
float cSharedChannelCubicKeysConstProxy::KeyOutTangent(uint32_t index, uint32_t channel)
{
    return Keys(channel)[index].tangentOut;
}

// 0xa29ee0. The index of the last key at or before `time`, searched from the hint (clamped to the last key): forward
// while the next key's time is not after `time`, backward while `time` is not after the key's. -1 before the first
// key or when there are no keys. A NaN time searches backward from the hint and finds nothing; a NaN key time stops
// neither search.
int32_t cSharedChannelCubicKeysConstProxy::FindKey(float time, uint32_t hint, uint32_t channel)
{
    const uint32_t count = mComponents[channel].desc;
    if (count == 0) return -1;
    const KeyV3 *const keys = Keys(channel);
    const KeyV3 *p = keys + (hint < count ? hint : count - 1);
    if (time >= p->time) {
        const KeyV3 *const end = keys + count;
        for (const KeyV3 *q = p + 1; q != end; ++q) {
            if (q->time > time) return static_cast<int32_t>(q - keys) - 1;
        }
        return static_cast<int32_t>(count - 1);
    }
    while (p != keys) {
        --p;
        if (time > p->time) return static_cast<int32_t>(p - keys);
    }
    return -1;
}

bool cSharedChannelCubicKeysConstProxy::FindKeyRange(float, float, uint32_t, uint32_t, int32_t *, int32_t *)
{
    return false;
}

// 0xa2a060: 0 without the class object (slot 15), else the component's key count.
int32_t cSharedChannelCubicKeysConstProxy::KeyCount(uint32_t channel)
{
    if (GetTarget() == nullptr) return 0;
    return static_cast<int32_t>(mComponents[channel].desc);
}

uint8_t cSharedChannelCubicKeysConstProxy::HasSteps() { return 0; }

float *cSharedChannelCubicKeysConstProxy::EvaluateRange(float, float, float, uint32_t *, uint32_t, float *, float *)
{
    return nullptr;
}

bool cSharedChannelCubicKeysConstProxy::Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope)
{
    return Family(this)->Hermite(time, index, channel, value, slope);
}

// 0xa29c60. Hermite interpolation between the key FindKey (slot 50, the hint *index) returns and the next. Before the
// first key the first value, from the last key on the last value, both with false and the clamped index; between two
// keys the interpolated value, the key's index and true. The output is written before the index. The key block is
// read before the FindKey call, the count after it.
bool cSharedChannelCubicKeysConstProxy::Evaluate(float time, int32_t *index, uint32_t channel, float *out)
{
    const KeyV3 *const keys = Keys(channel);
    const int32_t found = FindKey(time, static_cast<uint32_t>(*index), channel);
    if (found == -1) {
        *out = keys[0].value;
        *index = 0;
        return false;
    }
    const int32_t last = static_cast<int32_t>(mComponents[channel].desc) - 1;
    if (found >= last) {
        *out = keys[last].value;
        *index = last;
        return false;
    }
    const KeyV3 &k0 = keys[found];
    const KeyV3 &k1 = keys[found + 1];
    float t = 0.0f;
    if (k1.time > k0.time) t = (time - k0.time) / (k1.time - k0.time);
    const float v0 = k0.value;
    const float m0 = k0.tangentOut;
    const float v1 = k1.value;
    const float m1 = k1.tangentIn;
    const float three = 3.0f /* 0xd9ff30 */;
    const float a = v0 + v0 - (v1 + v1) + m0 + m1;
    const float b = v1 * three - v0 * three - (m0 + m0) - m1;
    *out = ((a * t + b) * t + m0) * t + v0;
    *index = found;
    return true;
}

void *cSharedChannelCubicKeysConstProxy::Record() { return Family(this)->Record(); }
void cSharedChannelCubicKeysConstProxy::Unidentified58(uint32_t, uint32_t) {}

// ---- adapters ----

SharedChannelTypeName *__fastcall cSharedChannelCubicKeysConstProxyAdapters::GetTypeName(Object *self, void *,
                                                                                         SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = self->Object::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
float __fastcall cSharedChannelCubicKeysConstProxyAdapters::GetKey(Object *self, void *, uint32_t index,
                                                                  uint32_t channel, float *value, float *inTangent,
                                                                  float *outTangent)
{
    [[msvc::forceinline_calls]] return self->Object::GetKey(index, channel, value, inTangent, outTangent);
}
float __fastcall cSharedChannelCubicKeysConstProxyAdapters::KeyTime(Object *self, void *, uint32_t index,
                                                                   uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyTime(index, channel);
}
float __fastcall cSharedChannelCubicKeysConstProxyAdapters::KeyValue(Object *self, void *, uint32_t index,
                                                                    uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyValue(index, channel);
}
float __fastcall cSharedChannelCubicKeysConstProxyAdapters::KeyInTangent(Object *self, void *, uint32_t index,
                                                                        uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyInTangent(index, channel);
}
float __fastcall cSharedChannelCubicKeysConstProxyAdapters::KeyOutTangent(Object *self, void *, uint32_t index,
                                                                         uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyOutTangent(index, channel);
}
int32_t __fastcall cSharedChannelCubicKeysConstProxyAdapters::FindKey(Object *self, void *, float time, uint32_t hint,
                                                                     uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::FindKey(time, hint, channel);
}
int32_t __fastcall cSharedChannelCubicKeysConstProxyAdapters::KeyCount(Object *self, void *, uint32_t channel)
{
    [[msvc::forceinline_calls]] return self->Object::KeyCount(channel);
}
bool __fastcall cSharedChannelCubicKeysConstProxyAdapters::Evaluate(Object *self, void *, float time, int32_t *index,
                                                                   uint32_t channel, float *out)
{
    [[msvc::forceinline_calls]] return self->Object::Evaluate(time, index, channel, out);
}

} // namespace nGZSceneDBAnim
