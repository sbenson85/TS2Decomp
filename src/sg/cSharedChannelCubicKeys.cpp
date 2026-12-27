// nGZSceneDBAnim::cSharedChannelCubicKeys (lane 261117h, row AN-1h; real C++ inheritance since lane 261122l): the
// special members, the stream, the target and the key list slots (declarations in cSharedChannelCubicKeys.h).
#include "sg/cSharedChannelCubicKeys.h"

#include "game/vtable.h"
#include "ifaces/cIChannelType.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/cRZString.h"

#include <new>
#include <string>

// The constructor's hook target (AN_cSharedChannelCubicKeys_Constructor, cSharedChannelCubicKeys.h).
#pragma comment(linker, "/alternatename:_AN_cSharedChannelCubicKeys_Constructor=??0cSharedChannelCubicKeys@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {
namespace {

constexpr uint32_t kTypeId = 0x5d35d710;
constexpr uint32_t kKeysIid = 0x7d35d70a;

// A type record's name, released on unwind while it is held.
struct TypeInfoGuard {
    cPersistTypeInfo *record;
    ~TypeInfoGuard()
    {
        if (record && record->mName) record->mName->Release();
    }
};

} // namespace

// ---- the special members and the primary vtable -----------------------------------------------------------------

// 0x9e2fa0. The bytes after the two flags keep what cSharedChannel's constructor left there.
cSharedChannelCubicKeys::cSharedChannelCubicKeys() : mMaxTime(0.0f), mReplacesBase(1), mHasSteps(0), mLists() {}

// 0x9e3050. The lists' vector and cSharedChannel's members go after this body.
cSharedChannelCubicKeys::~cSharedChannelCubicKeys()
{
    cSharedChannelCubicKeys::ClearAllKeys();
    for (CubicKeyList *list : mLists) delete list;
}

// 0x9e3da0. The original's operator new throws on failure; its null check is kept.
cISharedChannelCubicKeys *cSharedChannelCubicKeys::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    cSharedChannelCubicKeys *const object = new (block) cSharedChannelCubicKeys();
    return object;
}

// 0x9e3590.
void cSharedChannelCubicKeys::RecomputeMaxTime()
{
    mMaxTime = 0.0f;
    for (CubicKeyList *list : mLists) {
        const size_t count = list->size();
        if (count == 0) continue;
        const float last = list->data()[count - 1].time;
        if (last > mMaxTime) mMaxTime = last;
    }
}

// 0x9e3e10.
uint32_t CubicKeysTypeId() { return kTypeId; }

// ---- cISharedChannel ----------------------------------------------------------------------------------------------

// 0x9e4ee0.
bool cSharedChannelCubicKeys::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != kKeysIid) return cSharedChannel::QueryInterface(riid, ppv);
    *ppv = static_cast<cISharedChannelCubicKeys *>(this);
    cSharedChannel::AddRef();
    return true;
}

uint32_t cSharedChannelCubicKeys::AddRef() { return cSharedChannel::AddRef(); }
uint32_t cSharedChannelCubicKeys::Release() { return cSharedChannel::Release(); }

// 0x9e4f60: ReadKeys's work.
void cSharedChannelCubicKeys::Read(ifaces::cIGZPersistReader *reader) { ReadKeys(reader); }

// The stream's type record, cSharedChannel's fields, the first flag byte, the second when the record's count is 3 or
// more; then with a target, for each of its components: the key count, slot 29 with it, and each key's four floats
// handed to slot 30 (replacing). Returns the record string's Release, or 0 without one. The original also builds an
// unused cRZString per component and reads its text before each float; neither is observable, so neither is here.
// ORIGINAL-BUG (0x9e4f60, not reproduced): the original never clears the stack record, so a stream leaving its name
// unset would release stack garbage; we value-initialize record{}.
uint32_t cSharedChannelCubicKeys::ReadKeys(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo record{};
    reader->ReadTypeInfo(&record);
    TypeInfoGuard guard{&record};
    cSharedChannel::ReadChannel(reader);
    mReplacesBase = reader->GetBool();
    if (record.mVersion >= 3) mHasSteps = reader->GetBool();
    if (GetTarget() != nullptr) {
        const uint32_t channels = static_cast<uint32_t>(GetTarget()->KeyChannelCount());
        for (uint32_t i = 0; i < channels; ++i) {
            uint32_t count = reader->GetUint32();
            ReserveKeys(count, i);
            for (; count != 0; --count) {
                const float time = reader->GetFloat32();
                const float value = reader->GetFloat32();
                const float inTangent = reader->GetFloat32();
                const float outTangent = reader->GetFloat32();
                AddKey(time, value, inTangent, outTangent, i, true);
            }
        }
    }
    guard.record = nullptr;
    if (record.mName) return record.mName->Release();
    return 0;
}

// 0x9e54d0. A new cRZString holding the class name (23 characters, so the std::string allocates); its block is freed
// when that allocation throws. A failed allocation leaves the name null.
cPersistTypeInfo cSharedChannelCubicKeys::GetTypeInfo()
{
    auto *string = static_cast<::cRZString *>(::operator new(sizeof(::cRZString)));
    if (string) {
        try {
            ::new (string) ::cRZString("cSharedChannelCubicKeys");
        } catch (...) {
            ::operator delete(string);
            throw;
        }
    }
    cPersistTypeInfo info;
    info.mName = reinterpret_cast<cIGZUnknown *>(string);
    if (info.mName) info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = 3;
    return info;
}

// 0x9e56f0: WriteKeys's work.
void cSharedChannelCubicKeys::Write(ifaces::cIGZPersistWriter *writer) { WriteKeys(writer); }

// The type record (this class's own, released after), cSharedChannel's fields, the two flag bytes (slots 27 and 53);
// then with a target, for each of its components the key count (slot 52) and each key's time, value and tangents
// (slots 46-49). Each is labelled in a local cRZString first (the label is never written). Returns 0 when nothing
// follows the flags; otherwise what the original leaves in eax is not a result (its callers ignore it).
uint32_t cSharedChannelCubicKeys::WriteKeys(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo type;
    {
        type = cSharedChannelCubicKeys::GetTypeInfo();
        TypeInfoGuard guard{&type};
        writer->WriteTypeInfo(&type);
        guard.record = nullptr;
    }
    if (type.mName) type.mName->Release();
    cSharedChannel::WriteChannel(writer);
    writer->SetUint8(ReplacesBase());
    writer->SetUint8(HasSteps());
    if (GetTarget() == nullptr) return 0;
    const uint32_t channels = static_cast<uint32_t>(GetTarget()->KeyChannelCount());
    struct Field {
        const char *label;
        float (*read)(cSharedChannelCubicKeys *self, uint32_t index, uint32_t channel);
    };
    static constexpr Field kFields[] = {
        {"KeyFrameTicks(%d, %d)", [](cSharedChannelCubicKeys *self, uint32_t j, uint32_t i) { return self->KeyTime(j, i); }},
        {"KeyFrameData(%d, %d)", [](cSharedChannelCubicKeys *self, uint32_t j, uint32_t i) { return self->KeyValue(j, i); }},
        {"KeyFrameInTangent(%d, %d)",
         [](cSharedChannelCubicKeys *self, uint32_t j, uint32_t i) { return self->KeyInTangent(j, i); }},
        {"KeyFrameOutTangent(%d, %d)",
         [](cSharedChannelCubicKeys *self, uint32_t j, uint32_t i) { return self->KeyOutTangent(j, i); }},
    };
    for (uint32_t i = 0; i < channels; ++i) {
        cRZString label;
        label.Sprintf("NumKeyFrames(%d)", i);
        const uint32_t count = static_cast<uint32_t>(KeyCount(i));
        writer->SetUint32(count);
        for (uint32_t j = 0; j < count; ++j) {
            for (const Field &field : kFields) {
                label.Sprintf(field.label, j, i);
                writer->SetFloat32(field.read(this, j, i));
            }
        }
    }
    return 0;
}

void *cSharedChannelCubicKeys::GetOwnerInfo() { return cSharedChannel::GetOwnerInfo(); }

// 0x9e46a0. The target's slot 3 is asked without a null check. A failed allocation appends a null list.
uint32_t cSharedChannelCubicKeys::SetTarget(void *target, uint32_t word)
{
    const uint32_t result = cSharedChannel::SetTarget(target, word);
    for (int32_t count = As<ifaces::cIChannelType>(target)->KeyChannelCount(); count > 0; --count) {
        void *const block = ::operator new(sizeof(CubicKeyList));
        CubicKeyList *const list = block ? new (block) CubicKeyList() : nullptr;
        mLists.push_back(list);
    }
    return result;
}

// The slots the image routes to cSharedChannel's bodies.
void cSharedChannelCubicKeys::SetOwner(void *owner) { cSharedChannel::SetOwner(owner); }
uint32_t cSharedChannelCubicKeys::SetName(const char *name) { return cSharedChannel::SetName(name); }
std::string *cSharedChannelCubicKeys::SetText(const char *text) { return cSharedChannel::SetText(text); }
void cSharedChannelCubicKeys::Unidentified11(uint32_t value) { cSharedChannel::Unidentified11(value); }
ifaces::cIChannelType *cSharedChannelCubicKeys::GetTarget() { return cSharedChannel::GetTarget(); }
uint32_t cSharedChannelCubicKeys::ChannelTypeId() { return cSharedChannel::ChannelTypeId(); }
const char *cSharedChannelCubicKeys::GetName() { return cSharedChannel::GetName(); }
uint32_t cSharedChannelCubicKeys::CopySwappedNameTo(void *string) { return cSharedChannel::CopySwappedNameTo(string); }
uint32_t cSharedChannelCubicKeys::GetNameCrc() { return cSharedChannel::GetNameCrc(); }
uint32_t cSharedChannelCubicKeys::GetSwappedNameCrc() { return cSharedChannel::GetSwappedNameCrc(); }
const char *cSharedChannelCubicKeys::GetText() { return cSharedChannel::GetText(); }
int32_t cSharedChannelCubicKeys::FindTextIndex() { return cSharedChannel::FindTextIndex(); }
cIIKChain *cSharedChannelCubicKeys::FindTextItem() { return cSharedChannel::FindTextItem(); }
bool cSharedChannelCubicKeys::GetFlag() { return cSharedChannel::GetFlag(); }

// Slots 26 and 27.
float cSharedChannelCubicKeys::Duration() { return mMaxTime; }
uint32_t cSharedChannelCubicKeys::ReplacesBase() { return mReplacesBase; }

// ---- cISharedChannelCubicKeys -------------------------------------------------------------------------------------

// 0x9e5210.
void cSharedChannelCubicKeys::ReserveKeys(uint32_t count, uint32_t channel) { Keys(channel).reserve(count); }

// 0x9e31d0. Slot 46's time is compared after rounding to float; a NaN never matches, and never becomes the latest.
void cSharedChannelCubicKeys::AddKey(float time, float value, float inTangent, float outTangent, uint32_t channel,
                                     bool replace)
{
    const int32_t count = KeyCount(channel);
    if (count >= 2) {
        const float previous = KeyTime(static_cast<uint32_t>(count - 2), channel);
        if (time == previous && replace) {
            CubicKeyList &keys = Keys(channel);
            keys.erase(keys.begin() + (count - 1));
        }
    }
    Keys(channel).push_back(CubicKey{time, value, inTangent, outTangent});
    if (time > mMaxTime) mMaxTime = time;
}

// 0x9e51b0.
void cSharedChannelCubicKeys::EraseKey(uint32_t index, uint32_t channel)
{
    CubicKeyList &keys = Keys(channel);
    const bool wasLatest = keys.data()[index].time == mMaxTime;
    keys.erase(keys.begin() + index);
    if (wasLatest) RecomputeMaxTime();
}

// 0x9e3530.
void cSharedChannelCubicKeys::ClearKeys(uint32_t channel)
{
    Keys(channel).clear();
    RecomputeMaxTime();
}

// 0x9e3560.
void cSharedChannelCubicKeys::ClearAllKeys()
{
    for (CubicKeyList *list : mLists) list->clear();
    mMaxTime = 0.0f;
}

// 0x9e5370, 0x9e52e0, 0x9e5310, 0x9e5340.
void cSharedChannelCubicKeys::SetKeyTime(float time, uint32_t index, uint32_t channel)
{
    Keys(channel).data()[index].time = time;
}
void cSharedChannelCubicKeys::SetKeyValue(float value, uint32_t index, uint32_t channel)
{
    Keys(channel).data()[index].value = value;
}
void cSharedChannelCubicKeys::SetKeyInTangent(float value, uint32_t index, uint32_t channel)
{
    Keys(channel).data()[index].inTangent = value;
}
void cSharedChannelCubicKeys::SetKeyOutTangent(float value, uint32_t index, uint32_t channel)
{
    Keys(channel).data()[index].outTangent = value;
}

// Slot 39; 0x9e53c0; slot 53.
void cSharedChannelCubicKeys::SetReplacesBase(bool value) { mReplacesBase = value; }
void cSharedChannelCubicKeys::MarkSteps() { mHasSteps = 1; }
uint8_t cSharedChannelCubicKeys::HasSteps() { return mHasSteps; }

// 0x9e3310.
int32_t cSharedChannelCubicKeys::KeyCapacity(uint32_t channel)
{
    if (GetTarget() == nullptr) return 0;
    return static_cast<int32_t>(Keys(channel).capacity());
}

// 0x9e4d30.
float cSharedChannelCubicKeys::GetKey(uint32_t index, uint32_t channel, float *value, float *inTangent,
                                      float *outTangent)
{
    const CubicKey &key = Keys(channel).data()[index];
    *value = key.value;
    *inTangent = key.inTangent;
    *outTangent = key.outTangent;
    return key.time;
}

// 0x9e4d10, 0x9e4c80, 0x9e4cb0, 0x9e4ce0.
float cSharedChannelCubicKeys::KeyTime(uint32_t index, uint32_t channel) { return Keys(channel).data()[index].time; }
float cSharedChannelCubicKeys::KeyValue(uint32_t index, uint32_t channel) { return Keys(channel).data()[index].value; }
float cSharedChannelCubicKeys::KeyInTangent(uint32_t index, uint32_t channel)
{
    return Keys(channel).data()[index].inTangent;
}
float cSharedChannelCubicKeys::KeyOutTangent(uint32_t index, uint32_t channel)
{
    return Keys(channel).data()[index].outTangent;
}

// 0x9e4dd0.
int32_t cSharedChannelCubicKeys::KeyCount(uint32_t channel)
{
    if (GetTarget() == nullptr) return 0;
    return static_cast<int32_t>(Keys(channel).size());
}

// ---- the hooks' adapters ------------------------------------------------------------------------------------------

namespace {
using Adapters = cSharedChannelCubicKeysAdapters;
// The object from the keys face's static place (the image's `this` for every face body).
cSharedChannelCubicKeys *FromFace(void *face)
{
    return reinterpret_cast<cSharedChannelCubicKeys *>(static_cast<uint8_t *>(face) -
                                                         cSharedChannelCubicKeys::kKeysFaceOffset);
}
} // namespace

void __fastcall Adapters::Destruct(Object *self, void *) { self->cSharedChannelCubicKeys::~cSharedChannelCubicKeys(); }
Adapters::Object *__fastcall Adapters::DeletingDestructor(Object *self, void *, uint32_t flags)
{
    self->cSharedChannelCubicKeys::~cSharedChannelCubicKeys();
    if (flags & 1) ::operator delete(self, cSharedChannelCubicKeys::kSize);
    return self;
}
void __fastcall Adapters::RecomputeMaxTime(Object *self, void *) { self->RecomputeMaxTime(); }
bool __fastcall Adapters::IsComponentConstant(Object *self, void *, uint32_t component)
{
    return self->IsComponentConstant(component);
}
void __fastcall Adapters::MergeSteps(Object *self, void *, cISharedChannelCubicKeys *source, uint32_t component)
{
    [[msvc::forceinline_calls]] self->cSharedChannelCubicKeys::MergeSteps(source, component);
}
bool __fastcall Adapters::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::QueryInterface(riid, ppv);
}
uint32_t __fastcall Adapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::ReadKeys(reader);
}
SharedChannelTypeName *__fastcall Adapters::GetTypeName(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromFace(face)->cSharedChannelCubicKeys::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall Adapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::WriteKeys(writer);
}
uint32_t __fastcall Adapters::SetTarget(void *face, void *, void *target, uint32_t word)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::SetTarget(target, word);
}
bool __fastcall Adapters::AllComponentsConstant(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::IsConstant();
}
void __fastcall Adapters::TrimConstantComponents(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::Collapse();
}
uint32_t __fastcall Adapters::ForEachBetween(void *face, void *, float a, float b, float c, uint32_t word)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::ForEachBetween(a, b, c, word);
}
uint32_t __fastcall Adapters::ApplyCached(void *face, void *, float time, uint32_t a, uint32_t b, uint32_t c)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::ApplyCached(time, a, b, c);
}
uint32_t __fastcall Adapters::Apply(void *face, void *, float time, int32_t *ids, void *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::Apply(time, ids, out);
}
void __fastcall Adapters::ReserveKeys(void *face, void *, uint32_t count, uint32_t channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::ReserveKeys(count, channel);
}
void __fastcall Adapters::AddKey(void *face, void *, float time, float value, float inTangent, float outTangent,
                                 uint32_t channel, bool replace)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::AddKey(time, value, inTangent, outTangent,
                                                                                 channel, replace);
}
void __fastcall Adapters::InsertKey(void *face, void *, float time, float value, float inTangent, float outTangent,
                                    uint32_t channel, bool replace)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::InsertKey(time, value, inTangent, outTangent,
                                                                                    channel, replace);
}
void __fastcall Adapters::EraseKey(void *face, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::EraseKey(index, channel);
}
void __fastcall Adapters::ClearKeys(void *face, void *, uint32_t channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::ClearKeys(channel);
}
void __fastcall Adapters::ClearAllKeys(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::ClearAllKeys();
}
void __fastcall Adapters::SetKeyTime(void *face, void *, float time, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::SetKeyTime(time, index, channel);
}
void __fastcall Adapters::SetKeyValue(void *face, void *, float value, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::SetKeyValue(value, index, channel);
}
void __fastcall Adapters::SetKeyInTangent(void *face, void *, float value, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::SetKeyInTangent(value, index, channel);
}
void __fastcall Adapters::SetKeyOutTangent(void *face, void *, float value, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::SetKeyOutTangent(value, index, channel);
}
void __fastcall Adapters::MarkSteps(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::MarkSteps();
}
void __fastcall Adapters::Optimize(void *face, void *, bool dropFlat, bool resample, cISharedChannelCubicKeys *source)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::Optimize(dropFlat, resample, source);
}
void __fastcall Adapters::ShiftKeyTimes(void *face, void *, uint32_t mode)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::ShiftKeyTimes(mode);
}
void __fastcall Adapters::FitTangents(void *face, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelCubicKeys::FitTangents(index, channel);
}
int32_t __fastcall Adapters::KeyCapacity(void *face, void *, uint32_t channel)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::KeyCapacity(channel);
}
float __fastcall Adapters::GetKey(void *face, void *, uint32_t index, uint32_t channel, float *value,
                                  float *inTangent, float *outTangent)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::GetKey(index, channel, value, inTangent,
                                                                                        outTangent);
}
float __fastcall Adapters::KeyTime(void *face, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::KeyTime(index, channel);
}
float __fastcall Adapters::KeyValue(void *face, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::KeyValue(index, channel);
}
float __fastcall Adapters::KeyInTangent(void *face, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::KeyInTangent(index, channel);
}
float __fastcall Adapters::KeyOutTangent(void *face, void *, uint32_t index, uint32_t channel)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::KeyOutTangent(index, channel);
}
int32_t __fastcall Adapters::FindKey(void *face, void *, float time, uint32_t start, uint32_t channel)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::FindKey(time, start, channel);
}
bool __fastcall Adapters::FindKeyRange(void *face, void *, float t1, float t2, uint32_t start, uint32_t channel,
                                       int32_t *first, int32_t *last)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::FindKeyRange(t1, t2, start, channel,
                                                                                              first, last);
}
int32_t __fastcall Adapters::KeyCount(void *face, void *, uint32_t channel)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::KeyCount(channel);
}
float *__fastcall Adapters::EvaluateRange(void *face, void *, float t1, float t2, float hold, uint32_t *start,
                                          uint32_t channel, float *v1, float *v2)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::EvaluateRange(t1, t2, hold, start,
                                                                                               channel, v1, v2);
}
bool __fastcall Adapters::Hermite(void *face, void *, float time, int32_t *index, uint32_t channel, float *value,
                                  float *slope)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::Hermite(time, index, channel, value,
                                                                                         slope);
}
bool __fastcall Adapters::Evaluate(void *face, void *, float time, int32_t *index, uint32_t channel, float *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelCubicKeys::Evaluate(time, index, channel, out);
}

} // namespace nGZSceneDBAnim
