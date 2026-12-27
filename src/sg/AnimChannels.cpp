#include "sg/AnimChannels.h"

#include "ifaces/cIActiveAnim.h"
#include "ifaces/cIChannelData.h"
#include "ifaces/cIChoreoRequest.h"
#include "ifaces/cIGZPersistSerializable2.h"
#include "rz/cRZString.h"
#include "sg/EventKeyText.h"
#include "sg/cChannelUberSampling.h"
#include "sg/cEventKey.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_AN_cEventKeyConst_Constructor=??0cEventKeyConst@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

// Owned static accessors (bound once to avoid bare ts2_rva_* names in logic).
inline cChannelUberPool &ChannelUberQPool() { return ts2_rva_1064be8; }
inline cChannelUberPool &ChannelUberXYZPool() { return ts2_rva_1064ed8; }
inline cChannelUberPool &ChannelUberAttributePool() { return ts2_rva_10651c8; }

// Unidentified weight provider returned by QueryInterface(0x6a6fd04d) when target_->Owner() is null.
class cIWeightHolderView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0; virtual void UnidentifiedSlot5() = 0; virtual void UnidentifiedSlot6() = 0; virtual void UnidentifiedSlot7() = 0;
    virtual void *Inner() = 0; // slot 8
};

class cIWeightReaderView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0; virtual void UnidentifiedSlot37() = 0; virtual void UnidentifiedSlot38() = 0; virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0; virtual void UnidentifiedSlot41() = 0; virtual void UnidentifiedSlot42() = 0; virtual void UnidentifiedSlot43() = 0;
    virtual float Weight() = 0; // slot 44
};

// Layouts of the unreplaced evaluator output records passed to slots 7 and 8 (private to the caller; only these
// output slices are written by cChannelUberQ / cChannelUberXYZ / cChannelUberAttribute).
struct RotationEvalRecord {
    uint8_t pad[0xc];
    float rotation[4];
};
static_assert(offsetof(RotationEvalRecord, rotation) == 0xc, "RotationEvalRecord layout");

struct PositionEvalRecord {
    uint8_t pad[0x1c];
    float position[3];
};
static_assert(offsetof(PositionEvalRecord, position) == 0x1c, "PositionEvalRecord layout");

struct AttributeEvalRecord {
    uint8_t pad[0x28];
    float values[4];
};
static_assert(offsetof(AttributeEvalRecord, values) == 0x28, "AttributeEvalRecord layout");

inline float Clamp01(float v)
{
    // minss/comiss semantics: below zero gives 0, above one gives 1, and NaN passes through.
    if (0.0f > v) return 0.0f;
    return (1.0f < v) ? 1.0f : v;
}

} // namespace

// ---- cChannelUber shared helpers --------------------------------------------------------------------------------

void *cChannelUber::VBase(void *object, int index)
{
    uint8_t *base = static_cast<uint8_t *>(object) + 4;
    const int32_t *vbtable = *reinterpret_cast<int32_t *const *>(base);
    return base + vbtable[index];
}

void cChannelUber::CallAddRef(cIGZUnknown *object)
{
    object->AddRef();
}

void cChannelUber::ReleaseV(void *object)
{
    void *unknown = VBase(object, 1);
    As<ifaces::cIGZPersistSerializable2>(unknown)->Release();
}

void cChannelUber::ReleaseD(void *object)
{
    As<ifaces::cIGZPersistSerializable2>(object)->Release();
}

void cChannelUber::ClearAndReleaseV(void *&field)
{
    void *object = field;
    if (object != nullptr) {
        field = nullptr;
        ReleaseV(object);
    }
}

void cChannelUber::ClearAndReleaseD(void *&field)
{
    void *object = field;
    if (object != nullptr) {
        field = nullptr;
        ReleaseD(object);
    }
}

void cChannelUber::ReleaseFieldV(void *const &field)
{
    void *object = field;
    if (object != nullptr) ReleaseV(object);
}

void cChannelUber::ReleaseFieldD(void *const &field)
{
    void *object = field;
    if (object != nullptr) ReleaseD(object);
}

// ---- cChannelUber -------------------------------------------------------------------------------------------

// Body (0xa266d0): riid compares against 1 and 0xec70498e.
bool cChannelUber::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != 1 && riid != 0xec70498eu) return false;
    *ppv = this;
    CallAddRef(this);
    return true;
}

// Slot 1 of the derived classes is 0x146a50, a tail jump to 0x148fb0 (the base's own slot 1).
uint32_t cChannelUber::AddRef()
{
    return ++refCount_;
}

// Slot 2 (0x2386b0; the derived classes' 0x9efd40 jumps to it). Decrements, and at zero deletes the object through
// slot 3 with the flag 1 and returns 0. A count that was already 0 wraps without deleting.
uint32_t cChannelUber::Release()
{
    const uint32_t count = refCount_ - 1;
    refCount_ = count;
    if (count == 0) {
        delete this;
        return 0;
    }
    return count;
}

// 0xa264a0. Clears and releases each owned reference in field order; only refC0_ is not cleared before its release.
cChannelUber::~cChannelUber()
{
    ClearAndReleaseV(outlet_);
    ClearAndReleaseV(ref14_);
    target_ = nullptr;
    raw1c_ = nullptr;
    ClearAndReleaseD(ref20_);
    ClearAndReleaseV(ref28_);
    ClearAndReleaseD(ref2c_);
    ClearAndReleaseD(ref48_);
    ClearAndReleaseD(ref4c_);
    ClearAndReleaseD(ref64_);
    ClearAndReleaseD(ref68_);
    rawA8_ = nullptr;
    raw88_ = nullptr;
    ReleaseFieldD(refC0_);
}

// 0xa267b0. Locals: x = [ebp-0x14] and y = [ebp-0x10], both 0 at first; y is the result.
float cChannelUber::Evaluate(float *blend)
{
    float x = 0.0f;
    float y = 0.0f;
    if (target_ == nullptr) return y;

    ifaces::cIChoreoRequest *context = As<ifaces::cIActiveAnim>(target_)->Owner();
    if (context != nullptr) {
        y = context->Weight();
        x = y;
    } else {
        // No context: ask the target's interface (vbase 1) for the 0x6a6fd04d interface and read the value from the
        // object its slot 8 returns (reached through that object's vbase 2).
        void *found = nullptr;
        auto *unknown = static_cast<cIGZUnknown *>(VBase(target_, 1));
        const bool ok = unknown->QueryInterface(0x6a6fd04du, &found);
        if (ok) {
            auto *holder = static_cast<cIWeightHolderView *>(found);
            if (holder->Inner() != nullptr) {
                void *inner = holder->Inner();
                auto *reader = static_cast<cIWeightReaderView *>(VBase(inner, 2));
                y = reader->Weight();
                x = y;
            }
        }
        if (found != nullptr) ReleaseV(found);
    }

    const int32_t mode = mode_;
    if ((mode != 4 && mode != 5 && mode != 6) || context == nullptr) return y;

    void *setter = ref2c_;
    if (setter != nullptr) {
        auto *keyed = static_cast<uber::cIKeyedSourceView *>(setter);
        const float key = context->AnimTime();
        keyed->Accepts(key, &key44_, ref28_);
        const float curve = As<ifaces::cIChannelData>(ref28_)->GetValue(0);
        const float c = Clamp01(curve);
        float result;
        if (flag30_ != 0) {
            const float weight = x;
            if (blend != nullptr) *blend = (1.0f - c) * weight;
            result = c * weight;
        } else {
            result = (1.0f - c) * x;
        }
        y = result;
        x = result;
    }

    if (mode_ == 6) {
        void *setter2 = ref4c_;
        if (setter2 != nullptr) {
            auto *keyed = static_cast<uber::cIKeyedSourceView *>(setter2);
            const float key = context->AnimTime();
            keyed->Accepts(key, &key60_, ref28_);
            const float curve = As<ifaces::cIChannelData>(ref28_)->GetValue(0);
            const float c = Clamp01(curve);
            y = c * x;
            if (blend != nullptr) *blend = c * *blend;
            return y;
        }
    }
    return y;
}

// ---- Pooled classes: the free-list "operator delete" and the destructors ----------------------------------------

// Body (0x9efd10): riid compares against 1, 0xac704952 and 0xec70498e.
bool cChannelUberQ::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != 1 && riid != 0xac704952u && riid != 0xec70498eu) return false;
    *ppv = this;
    CallAddRef(this);
    return true;
}

cChannelUberQ *cChannelUberQ::AsQ() { return this; }
cChannelUberXYZ *cChannelUberQ::AsXYZ() { return nullptr; }
cChannelUberAttribute *cChannelUberQ::AsAttribute() { return nullptr; }

void __cdecl cChannelUberQ::PoolFree(void *object)
{
    PushFreeList(ChannelUberQPool(), object);
}

// 0x9eef80: channelData_ and ref150_ are cleared and released; the base destructor body runs automatically.
cChannelUberQ::~cChannelUberQ()
{
    ClearAndReleaseV(channelData_);
    ClearAndReleaseD(ref150_);
}

// Body (0x9f0840): riid compares against 1, 0xcc70496e and 0xec70498e.
bool cChannelUberXYZ::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != 1 && riid != 0xcc70496eu && riid != 0xec70498eu) return false;
    *ppv = this;
    CallAddRef(this);
    return true;
}

cChannelUberQ *cChannelUberXYZ::AsQ() { return nullptr; }
cChannelUberXYZ *cChannelUberXYZ::AsXYZ() { return this; }
cChannelUberAttribute *cChannelUberXYZ::AsAttribute() { return nullptr; }

void __cdecl cChannelUberXYZ::PoolFree(void *object)
{
    PushFreeList(ChannelUberXYZPool(), object);
}

// 0x9efe60.
cChannelUberXYZ::~cChannelUberXYZ()
{
    ClearAndReleaseV(channelData_);
}

// Body (0x9f0c70): riid compares against 1, 0x6ce2e072 and 0xec70498e.
bool cChannelUberAttribute::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != 1 && riid != 0x6ce2e072u && riid != 0xec70498eu) return false;
    *ppv = this;
    CallAddRef(this);
    return true;
}

cChannelUberQ *cChannelUberAttribute::AsQ() { return nullptr; }
cChannelUberXYZ *cChannelUberAttribute::AsXYZ() { return nullptr; }
cChannelUberAttribute *cChannelUberAttribute::AsAttribute() { return this; }

void __cdecl cChannelUberAttribute::PoolFree(void *object)
{
    PushFreeList(ChannelUberAttributePool(), object);
}

// 0x9f08f0: the reference is at +0xc8 (the first dword is a count).
cChannelUberAttribute::~cChannelUberAttribute()
{
    ClearAndReleaseV(ref_);
}

// 0x9f0a50. `time` is not used. The values come from one of three places depending on the mode; the context (slot 12
// of the target) is fetched first and used by mode 4 only.
bool cChannelUberAttribute::Fetch(float, float *dest)
{
    if (target_ == nullptr) return false;
    if (count_ == 0) return false;

    ifaces::cIChoreoRequest *context = As<ifaces::cIActiveAnim>(target_)->Owner();
    const uint32_t index = static_cast<uint32_t>(mode_ - 1);
    if (index > 8) return false;

    const void *source;
    switch (index) {
    case 8: // mode 9: needs ref14_
        if (ref14_ == nullptr) return false;
        source = values_;
        break;
    case 0: // mode 1
    case 4: // mode 5
        source = values_;
        break;
    case 3: { // mode 4: the context turns the data object into a key for the d reference, which accepts or rejects it
        auto *keyed = static_cast<uber::cIKeyedSourceView *>(ref20_);
        const float key = context->AnimTime();
        if (!keyed->Accepts(key, &sourceKey_, ref_)) return false;
        source = As<ifaces::cIChannelData>(ref_)->GetValues();
        break;
    }
    default:
        return false;
    }

    std::memcpy(dest, source, static_cast<size_t>(count_) << 2);
    if (flag8c_ != 0) {
        // Negates component index90_ (a sign-bit flip, which also applies to NaNs).
        uint32_t bits;
        std::memcpy(&bits, &dest[index90_], sizeof(bits));
        bits ^= 0x80000000u;
        std::memcpy(&dest[index90_], &bits, sizeof(bits));
    }
    return true;
}

// 0x9f0bb0 (ret 0xc). The record pointer holds the destination values at +0x28.
float cChannelUberAttribute::EvaluateBlended(uint32_t timeBits, uint8_t *record, float *blend)
{
    float time;
    std::memcpy(&time, &timeBits, sizeof(time));
    float value = Evaluate(blend);
    if (value > 0.0f) {
        if (!Fetch(time, reinterpret_cast<AttributeEvalRecord *>(record)->values)) value = 0.0f;
    }
    return value;
}

// 0x9f0b60 (ret 8).
float cChannelUberAttribute::EvaluateUnblended(uint32_t timeBits, uint8_t *record)
{
    float time;
    std::memcpy(&time, &timeBits, sizeof(time));
    float value = Evaluate(nullptr);
    if (value > 0.0f) {
        if (!Fetch(time, reinterpret_cast<AttributeEvalRecord *>(record)->values)) value = 0.0f;
    }
    return value;
}

// ---- cEventKeyConst --------------------------------------------------------------------------------------------

cEventKeyConst::cEventKeyConst() = default;
cEventKeyConst::~cEventKeyConst() = default;

// Body (0xa29200): accepted riids are 1, 0x5b0aaa74 and 0x5b42776d.
bool cEventKeyConst::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != 1 && riid != 0x5b0aaa74u && riid != 0x5b42776du) return false;
    *ppv = this;
    cChannelUber::CallAddRef(this);
    return true;
}

uint32_t cEventKeyConst::AddRef() { return 1; }
uint32_t cEventKeyConst::Release() { return 1; }
void cEventKeyConst::Read(ifaces::cIGZPersistReader *) {}
void cEventKeyConst::Write(ifaces::cIGZPersistWriter *) {}
void cEventKeyConst::SetTime(float) {}
void cEventKeyConst::SetValue(int32_t) {}
void cEventKeyConst::SetName(const char *) {}
void cEventKeyConst::SetProperty(const char *, const char *) {}

// 0xa29270. A new cRZString holding "cEventKeyConst" (AddRef'd), type id 0x3b427766, count 5.
::cPersistTypeInfo cEventKeyConst::GetTypeInfo()
{
    auto *const string = new ::cRZString("cEventKeyConst");
    ::cPersistTypeInfo info;
    info.mName = string;
    string->AddRef();
    info.mTypeId = 0x3b427766;
    info.mVersion = 5;
    return info;
}

float cEventKeyConst::GetTime()
{
    return static_cast<float>(time_);
}

int32_t cEventKeyConst::GetValue()
{
    return value_;
}

const char *cEventKeyConst::GetName()
{
    return static_cast<const cEventKeyConst *>(this)->GetName();
}

const char *cEventKeyConst::GetName() const
{
    const char *value;
    std::memcpy(&value, namePtrBytes_, sizeof(value));
    return value;
}

// 0xa29160 (lane 261118k): a pooled cEventKey built from this key (0x9e1220), as its face, AddRef'd.
// ORIGINAL-BUG: when the pool gives no block the face is null and the AddRef reads through it (a crash).
cIEventKey *cEventKeyConst::Clone()
{
    cEventKey *const object = new cEventKey(*this);
    cIEventKey *const face = object; // null stays null
    cChannelUber::CallAddRef(face);
    return face;
}

// 0xa291e0 (lane 261118k): the property `key` of the name's text (the pointer at +0xa), separator 10.
void cEventKeyConst::GetProperty(const char *key, cIGZString *out)
{
    const char *text;
    std::memcpy(&text, namePtrBytes_, sizeof(text));
    EventKeyText::GetProperty(text, key, out, 10);
}

// ---- the Q and XYZ evaluators (slots 7 and 8, lane IC) ----

float cChannelUberQ::EvaluateBlended(uint32_t time, uint8_t *out, float *blend)
{
    float weight = 1.0f;
    if (mode_ != 2) weight = Evaluate(blend);
    if (weight > 0.0f || mode_ == 2) {
        if (!Sample(time, reinterpret_cast<RotationEvalRecord *>(out)->rotation)) weight = 0.0f;
    }
    return weight;
}

float cChannelUberQ::EvaluateUnblended(uint32_t time, uint8_t *out)
{
    float weight = 1.0f;
    if (mode_ != 2) weight = Evaluate(nullptr);
    if (weight > 0.0f || mode_ == 2) {
        if (!Sample(time, reinterpret_cast<RotationEvalRecord *>(out)->rotation)) weight = 0.0f;
    }
    return weight;
}

float cChannelUberXYZ::EvaluateBlended(uint32_t time, uint8_t *out, float *blend)
{
    float weight = 1.0f;
    if (mode_ != 2) weight = Evaluate(blend);
    if (weight > 0.0f || mode_ == 2) {
        if (!Sample(time, reinterpret_cast<PositionEvalRecord *>(out)->position)) weight = 0.0f;
    }
    return weight;
}

float cChannelUberXYZ::EvaluateUnblended(uint32_t time, uint8_t *out)
{
    float weight = 1.0f;
    if (mode_ != 2) weight = Evaluate(nullptr);
    if (weight > 0.0f || mode_ == 2) {
        if (!Sample(time, reinterpret_cast<PositionEvalRecord *>(out)->position)) weight = 0.0f;
    }
    return weight;
}

// ---- Hook table adapters ----

bool __fastcall cChannelUberAdapters::QueryInterface(cChannelUber *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cChannelUber::QueryInterface(riid, ppv);
}
void __fastcall cChannelUberAdapters::Destruct(cChannelUber *self, void *)
{
    [[msvc::forceinline_calls]] self->cChannelUber::~cChannelUber();
}
cChannelUber *__fastcall cChannelUberAdapters::DeletingDestructor(cChannelUber *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelUber::~cChannelUber();
    if (flags & 1) ::operator delete(self, cChannelUber::kSize);
    return self;
}
float __fastcall cChannelUberAdapters::Evaluate(cChannelUber *self, void *, float *blend)
{
    [[msvc::forceinline_calls]] return self->cChannelUber::Evaluate(blend);
}

bool __fastcall cChannelUberQAdapters::QueryInterface(cChannelUberQ *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cChannelUberQ::QueryInterface(riid, ppv);
}
void __fastcall cChannelUberQAdapters::Destruct(cChannelUberQ *self, void *)
{
    [[msvc::forceinline_calls]] self->cChannelUberQ::~cChannelUberQ();
}
cChannelUberQ *__fastcall cChannelUberQAdapters::DeletingDestructor(cChannelUberQ *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelUberQ::~cChannelUberQ();
    if ((flags & 1) && !(flags & 4)) cChannelUberQ::PoolFree(self);
    return self;
}
float __fastcall cChannelUberQAdapters::EvaluateBlended(cChannelUberQ *self, void *, uint32_t time, uint8_t *out,
                                                        float *blend)
{
    [[msvc::forceinline_calls]] return self->cChannelUberQ::EvaluateBlended(time, out, blend);
}
float __fastcall cChannelUberQAdapters::EvaluateUnblended(cChannelUberQ *self, void *, uint32_t time, uint8_t *out)
{
    [[msvc::forceinline_calls]] return self->cChannelUberQ::EvaluateUnblended(time, out);
}
bool __fastcall cChannelUberQAdapters::Sample(cChannelUberQ *self, void *, uint32_t time, float *out)
{
    [[msvc::forceinline_calls]] return self->cChannelUberQ::Sample(time, out);
}

bool __fastcall cChannelUberXYZAdapters::QueryInterface(cChannelUberXYZ *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cChannelUberXYZ::QueryInterface(riid, ppv);
}
void __fastcall cChannelUberXYZAdapters::Destruct(cChannelUberXYZ *self, void *)
{
    [[msvc::forceinline_calls]] self->cChannelUberXYZ::~cChannelUberXYZ();
}
cChannelUberXYZ *__fastcall cChannelUberXYZAdapters::DeletingDestructor(cChannelUberXYZ *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelUberXYZ::~cChannelUberXYZ();
    if ((flags & 1) && !(flags & 4)) cChannelUberXYZ::PoolFree(self);
    return self;
}
float __fastcall cChannelUberXYZAdapters::EvaluateBlended(cChannelUberXYZ *self, void *, uint32_t time, uint8_t *out,
                                                          float *blend)
{
    [[msvc::forceinline_calls]] return self->cChannelUberXYZ::EvaluateBlended(time, out, blend);
}
float __fastcall cChannelUberXYZAdapters::EvaluateUnblended(cChannelUberXYZ *self, void *, uint32_t time, uint8_t *out)
{
    [[msvc::forceinline_calls]] return self->cChannelUberXYZ::EvaluateUnblended(time, out);
}
bool __fastcall cChannelUberXYZAdapters::Sample(cChannelUberXYZ *self, void *, uint32_t unused, float *out)
{
    [[msvc::forceinline_calls]] return self->cChannelUberXYZ::Sample(unused, out);
}

bool __fastcall cChannelUberAttributeAdapters::QueryInterface(cChannelUberAttribute *self, void *, uint32_t riid,
                                                              void **ppv)
{
    [[msvc::forceinline_calls]] return self->cChannelUberAttribute::QueryInterface(riid, ppv);
}
void __fastcall cChannelUberAttributeAdapters::Destruct(cChannelUberAttribute *self, void *)
{
    [[msvc::forceinline_calls]] self->cChannelUberAttribute::~cChannelUberAttribute();
}
cChannelUberAttribute *__fastcall cChannelUberAttributeAdapters::DeletingDestructor(cChannelUberAttribute *self, void *,
                                                                                    uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChannelUberAttribute::~cChannelUberAttribute();
    if ((flags & 1) && !(flags & 4)) cChannelUberAttribute::PoolFree(self);
    return self;
}
float __fastcall cChannelUberAttributeAdapters::EvaluateBlended(cChannelUberAttribute *self, void *, uint32_t time,
                                                                uint8_t *out, float *blend)
{
    [[msvc::forceinline_calls]] return self->cChannelUberAttribute::EvaluateBlended(time, out, blend);
}
float __fastcall cChannelUberAttributeAdapters::EvaluateUnblended(cChannelUberAttribute *self, void *, uint32_t time,
                                                                  uint8_t *out)
{
    [[msvc::forceinline_calls]] return self->cChannelUberAttribute::EvaluateUnblended(time, out);
}
bool __fastcall cChannelUberAttributeAdapters::Fetch(cChannelUberAttribute *self, void *, float time, float *dest)
{
    [[msvc::forceinline_calls]] return self->cChannelUberAttribute::Fetch(time, dest);
}

void __fastcall cEventKeyConstAdapters::Destruct(cEventKeyConst *self, void *)
{
    [[msvc::forceinline_calls]] self->cEventKeyConst::~cEventKeyConst();
}
bool __fastcall cEventKeyConstAdapters::QueryInterface(cEventKeyConst *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cEventKeyConst::QueryInterface(riid, ppv);
}
SharedChannelTypeName *__fastcall cEventKeyConstAdapters::GetTypeInfo(cEventKeyConst *self, void *,
                                                                      SharedChannelTypeName *out)
{
    ::cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = self->cEventKeyConst::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
cIEventKey *__fastcall cEventKeyConstAdapters::Clone(cEventKeyConst *self, void *)
{
    [[msvc::forceinline_calls]] return self->cEventKeyConst::Clone();
}
float __fastcall cEventKeyConstAdapters::GetTime(cEventKeyConst *self, void *)
{
    [[msvc::forceinline_calls]] return self->cEventKeyConst::GetTime();
}
void __fastcall cEventKeyConstAdapters::GetProperty(cEventKeyConst *self, void *, const char *key, cIGZString *out)
{
    [[msvc::forceinline_calls]] self->cEventKeyConst::GetProperty(key, out);
}

} // namespace nGZSceneDBAnim
