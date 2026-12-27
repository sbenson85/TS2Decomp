// The key proxy family's shared bodies (lane 261117e, row AN-1g2 part 2; declarations and the vtable facts in the
// header). Every call goes through the element's own vtable, so each class's table reaches its own slots.
#include "sg/cSharedChannelCubicKeysProxyFamily.h"

#include "ifaces/cIAnimTarget.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cIKChain.h"

#include <cstring>

namespace nGZSceneDBAnim {

namespace {

// View of the vtable slots owned by the four unreplaced cSharedChannelCubicKeysConstProxy (v3-v6) classes that share
// these bodies. The family struct itself only describes the common ElementV3 data head and carries no vtable of its own.
class cIProxySelfView {
public:
    virtual void UnidentifiedSlot0() = 0;
    virtual uint32_t AddRef() = 0;                                                               // slot 1
    virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;  virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;  virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0; virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void *ChannelType() = 0;                                                             // slot 15
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0; virtual void UnidentifiedSlot37() = 0; virtual void UnidentifiedSlot38() = 0; virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0; virtual void UnidentifiedSlot41() = 0; virtual void UnidentifiedSlot42() = 0; virtual void UnidentifiedSlot43() = 0;
    virtual void UnidentifiedSlot44() = 0;
    virtual float KeyAt(uint32_t keyIndex, uint32_t component, float *value, float *inTan,
                        float *outTan) = 0;                                                      // slot 45
    virtual void UnidentifiedSlot46() = 0;
    virtual float KeyValue(uint32_t keyIndex, uint32_t component) = 0;                           // slot 47
    virtual float KeyInTangent(uint32_t keyIndex, uint32_t component) = 0;                       // slot 48
    virtual float KeyOutTangent(uint32_t keyIndex, uint32_t component) = 0;                      // slot 49
    virtual int32_t FindKey(float time, uint32_t hint, uint32_t component) = 0;                  // slot 50
    virtual void UnidentifiedSlot51() = 0;
    virtual uint32_t KeyCount(uint32_t component) = 0;                                           // slot 52
};

class cIChannelTypeHandlerSourceView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual void *Handler() = 0;                                                                 // slot 4
};

// The channel type's handler (cIChannelStrategy), its slot 5 with the caller's words and the image element passed on.
class cIChannelHandlerView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual uint32_t ApplyKeysCached(float time, uint32_t a, uint32_t b, uint32_t c, void *element) = 0;  // slot 5
};

// Each caller is one of the four unreplaced ConstProxy classes whose vtable begins at offset 0 of ElementV3.
inline cIProxySelfView *Self(cSharedChannelCubicKeysProxyFamily *e)
{
    return reinterpret_cast<cIProxySelfView *>(e);
}

} // namespace

// 0xa2a080, slot 0. Hands out this element (and adds a reference through slot 1) for the five interface ids the key
// channels answer to; false when `ppv` is null or the id is another.
bool cSharedChannelCubicKeysProxyFamily::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    switch (riid) {
    case 1:
    case 0x5b0aaa74:
    case 0x7d35d70a:
    case 0xbb11a53e:
    case 0xfb01a840:
        break;
    default:
        return false;
    }
    *ppv = this;
    Self(this)->AddRef();
    return true;
}

// 0xa299c0, slot 17. Asks slot 4 of the slot 15 object for a handler and returns what its slot 5 makes of `time`, the
// three words and this element.
uint32_t cSharedChannelCubicKeysProxyFamily::ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c)
{
    auto *const type = static_cast<cIChannelTypeHandlerSourceView *>(Self(this)->ChannelType());
    auto *const handler = static_cast<cIChannelHandlerView *>(type->Handler());
    return handler->ApplyKeysCached(time, a, b, c, this);
}

// 0xa2a040, slot 20. Hands the second name and its length to slot 3 of `sink` and returns its result.
uint32_t cSharedChannelCubicKeysProxyFamily::CopySwappedNameTo(cINameSinkView *sink)
{
    return sink->CopyName(name2, name2Length);
}

// 0xa29e30, slot 24. The position, counted over every item of every record of the owner's list (face +0x2c: slot 51
// the record count, slot 21 a record; a record's slot 36 its item count, slot 20 an item), of the first item whose
// slot 26 name equals the third name (case folded); -1 when there is none or the third name is empty.
int32_t cSharedChannelCubicKeysProxyFamily::FindRecordIndex()
{
    if (name3Length == 0) return -1;
    int32_t position = -1;
    cIAnimResourceConst *const list = static_cast<cAnimResourceConst *>(owner);
    const uint32_t records = list->TargetCount();
    for (uint32_t r = 0; r < records; ++r) {
        ifaces::cIAnimTarget *const record = list->GetTargetConst(r);
        const uint32_t items = record->ChainsCount();
        for (uint32_t i = 0; i < items; ++i) {
            cIIKChain *const item = static_cast<cIIKChain *>(record->ChainsAt(i));
            ++position;
            if (_stricmp(name3, item->GetName()) == 0) return position;
        }
    }
    return -1;
}

// 0xa29d80, slot 25. The same search as slot 24, returning the item found (null when none).
cIIKChain *cSharedChannelCubicKeysProxyFamily::FindRecord()
{
    if (name3Length == 0) return nullptr;
    cIAnimResourceConst *const list = static_cast<cAnimResourceConst *>(owner);
    const uint32_t records = list->TargetCount();
    for (uint32_t r = 0; r < records; ++r) {
        ifaces::cIAnimTarget *const record = list->GetTargetConst(r);
        const uint32_t items = record->ChainsCount();
        for (uint32_t i = 0; i < items; ++i) {
            cIIKChain *const item = static_cast<cIIKChain *>(record->ChainsAt(i));
            if (_stricmp(name3, item->GetName()) == 0) return item;
        }
    }
    return nullptr;
}

// 0xa29a00, slot 26. The duration word as a float.
float cSharedChannelCubicKeysProxyFamily::Duration() { return static_cast<float>(duration); }

// 0xa29f70, slot 27. Flag bit 0.
bool cSharedChannelCubicKeysProxyFamily::Flag() { return (flags & 1) != 0; }

// 0xa29960, slot 57. This element's record: the owner's record array (+0x48) at the record index (0x1c-byte records).
image::ChannelRecord *cSharedChannelCubicKeysProxyFamily::Record()
{
    return &static_cast<cAnimResourceConst *>(owner)->mRecords[recordIndex];
}

// 0xa29a30, slot 55. The cubic Hermite value and slope of `component` at `time`, between the key slot 50 finds (from the
// hint at *index) and the next. Before the first key: the first key's value and outgoing tangent, index 0, false. At
// or after the last key (slot 52's count less one): its value and incoming tangent, that index, false. Between: the
// keys' values and the first's outgoing / second's incoming tangents (slot 45: time, then value, tangent in and out),
// at the fraction of the way from the first key's time to the second's (0 unless the second is later), the key's index,
// true. Single precision, in the original's order of operations.
bool cSharedChannelCubicKeysProxyFamily::Hermite(float time, int32_t *index, uint32_t component, float *value,
                                                 float *slope)
{
    cIProxySelfView *const self = Self(this);
    const int32_t k = self->FindKey(time, static_cast<uint32_t>(*index), component);
    if (k == -1) {
        *value = self->KeyValue(0u, component);
        *slope = self->KeyOutTangent(0u, component);
        *index = 0;
        return false;
    }
    const int32_t last = static_cast<int32_t>(self->KeyCount(component)) - 1;
    if (k >= last) {
        *value = self->KeyValue(static_cast<uint32_t>(last), component);
        *slope = self->KeyInTangent(static_cast<uint32_t>(last), component);
        *index = last;
        return false;
    }
    float v0, unusedIn0, m0, v1, m1, unusedOut1;
    const float t0 = self->KeyAt(static_cast<uint32_t>(k), component, &v0, &unusedIn0, &m0);
    const float t1 = self->KeyAt(static_cast<uint32_t>(k + 1), component, &v1, &m1, &unusedOut1);
    const float t = t1 > t0 ? (time - t0) / (t1 - t0) : 0.0f;
    const float a = ((2.0f * v0 - 2.0f * v1) + m0) + m1;
    const float b = ((3.0f * v1 - 3.0f * v0) - 2.0f * m0) - m1;
    *value = ((a * t + b) * t + m0) * t + v0;
    const float c = ((6.0f * v0 - 6.0f * v1) + 3.0f * m0) + 3.0f * m1;
    const float d = ((6.0f * v1 - 6.0f * v0) - 4.0f * m0) - 2.0f * m1;
    *slope = (c * t + d) * t + m0;
    *index = k;
    return true;
}

} // namespace nGZSceneDBAnim
