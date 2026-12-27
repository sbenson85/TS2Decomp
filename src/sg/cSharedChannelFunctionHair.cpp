// nGZSceneDBAnim::cSharedChannelFunctionHair (lane 261118a, row AN-2e; real C++ inheritance since lane 261122r): the
// special members, the stream slots and the settings (declarations in cSharedChannelFunctionHair.h).
#include "sg/cSharedChannelFunctionHair.h"

#include "game/vtable.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/cRZString.h"

#include <cfloat>
#include <cstring>
#include <new>
#include <string>

// The constructor's hook target (AN_cSharedChannelFunctionHair_Constructor, cSharedChannelFunctionHair.h).
#pragma comment(linker, "/alternatename:_AN_cSharedChannelFunctionHair_Constructor=??0cSharedChannelFunctionHair@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {
namespace {

constexpr uint32_t kTypeId = 0x8c1eb8dc;
constexpr uint32_t kHairIid = 0x8c1eb8e1;
constexpr uint32_t kFunctionIid = 0xac1eb603;
constexpr uint32_t kFunctionId = 0xcc1e854c;

// A type record's name, released on unwind while it is held.
struct TypeInfoGuard {
    cPersistTypeInfo *record;
    ~TypeInfoGuard()
    {
        if (record && record->mName) record->mName->Release();
    }
};

void Fill3(float (&values)[3], float value)
{
    for (float &each : values) each = value;
}

} // namespace

// ---- the special members ------------------------------------------------------------------------------------------

// 0x9e6a20.
cSharedChannelFunctionHair::cSharedChannelFunctionHair()
    : mMode(1), mScale(1.0f), mOffset{0.0f, 0.0f, 0.0f}, mRotation{0.0f, 0.0f, 0.0f, 1.0f}
{
    Fill3(mMin, -FLT_MAX);
    Fill3(mMax, FLT_MAX);
    Fill3(mAnchor, 0.0f);
    Fill3(mSpring, 35.0f);
    Fill3(mDamping, 10.0f);
    mUsesNoise = 0;
    mDisabled = 0;
}

// 0x9e6c10. cSharedChannel's members go after this body.
cSharedChannelFunctionHair::~cSharedChannelFunctionHair() {}

// 0x9e6d20. The original's operator new throws on failure; its null check is kept.
cISharedChannel *cSharedChannelFunctionHair::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    cSharedChannelFunctionHair *const object = new (block) cSharedChannelFunctionHair();
    return object;
}

// 0x9e6d90.
uint32_t FunctionHairTypeId() { return kTypeId; }

// ---- cISharedChannel ----------------------------------------------------------------------------------------------

// 0x9e6e50.
bool cSharedChannelFunctionHair::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kHairIid) *ppv = static_cast<cISharedChannelFunctionHair *>(this);
    else if (riid == kFunctionIid) *ppv = static_cast<cISharedChannelFunction *>(this);
    else return cSharedChannel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// 0x9e6ee0: ReadHair's work.
void cSharedChannelFunctionHair::Read(ifaces::cIGZPersistReader *reader) { ReadHair(reader); }

// The stream's type record (its name held to the end), cSharedChannel's fields, then the word +0x84 and 23 floats: the
// scale; the offset (stored once all three are read); the rotation (once all four are); then the 15 floats from +0xa8,
// each stored as it is read; the first flag byte, the second when the record's count is 2 or more. Returns the record
// name's Release, or the last flag byte without a name (not part of cISharedChannel::Read's void contract).
// ORIGINAL-BUG (0x9e6ee0, not reproduced): the original never clears the stack record, so a stream leaving its name
// unset would release stack garbage; we value-initialize record{}.
uint32_t cSharedChannelFunctionHair::ReadHair(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo record{};
    reader->ReadTypeInfo(&record);
    TypeInfoGuard guard{&record};
    cSharedChannel::ReadChannel(reader);
    mMode = uint32_t(reader->GetSint32()); // slot 9, the signed read
    mScale = reader->GetFloat32();
    float offset[3];
    for (float &value : offset) value = reader->GetFloat32();
    std::memcpy(mOffset, offset, sizeof(offset));
    float rotation[4];
    for (float &value : rotation) value = reader->GetFloat32();
    std::memcpy(mRotation, rotation, sizeof(rotation));
    for (float *const values : {mMin, mMax, mAnchor, mSpring, mDamping})
        for (int i = 0; i < 3; ++i) values[i] = reader->GetFloat32();
    // GetBool (slot 4); Read returns void on cISharedChannel, so only the bool byte is defined.
    bool last = reader->GetBool();
    mUsesNoise = uint8_t(last);
    if (record.mVersion >= 2) {
        last = reader->GetBool();
        mDisabled = uint8_t(last);
    }
    guard.record = nullptr;
    if (record.mName) return record.mName->Release();
    return uint32_t(last);
}

// 0x9e7230. A new cRZString holding the class name (26 characters, so the std::string allocates); its block is freed
// when that allocation throws. A failed allocation leaves the name null.
cPersistTypeInfo cSharedChannelFunctionHair::GetTypeInfo()
{
    auto *string = static_cast<::cRZString *>(::operator new(sizeof(::cRZString)));
    if (string) {
        try {
            ::new (string) ::cRZString("cSharedChannelFunctionHair");
        } catch (...) {
            ::operator delete(string);
            throw;
        }
    }
    cPersistTypeInfo info;
    info.mName = reinterpret_cast<cIGZUnknown *>(string);
    if (info.mName) info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = 2;
    return info;
}

// 0x9e7310: WriteHair's work.
void cSharedChannelFunctionHair::Write(ifaces::cIGZPersistWriter *writer) { WriteHair(writer); }

// The type record (this class's own, released after), cSharedChannel's fields, the word +0x84, the 23 floats from
// +0x88 (as they are), the two flag bytes. Returns the last flag write's answer.
uint32_t cSharedChannelFunctionHair::WriteHair(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo type;
    {
        type = cSharedChannelFunctionHair::GetTypeInfo();
        TypeInfoGuard guard{&type};
        writer->WriteTypeInfo(&type);
        guard.record = nullptr;
    }
    if (type.mName) type.mName->Release();
    cSharedChannel::WriteChannel(writer);
    writer->SetSint32(int32_t(mMode)); // slot 9, the signed write
    writer->SetFloat32(mScale);
    for (const float value : mOffset) writer->SetFloat32(value);
    for (const float value : mRotation) writer->SetFloat32(value);
    for (const float *const values : {mMin, mMax, mAnchor, mSpring, mDamping})
        for (int i = 0; i < 3; ++i) writer->SetFloat32(values[i]);
    writer->SetUint8(mUsesNoise); // slot 4, as GetBool reads them
    return writer->SetUint8(mDisabled);
}

// 0x9e6d00.
bool cSharedChannelFunctionHair::IsConstant()
{
    SetFlag(false);
    return false;
}

void cSharedChannelFunctionHair::Collapse() {}

uint32_t cSharedChannelFunctionHair::ForEachBetween(float, float, float, uint32_t) { return 0; }

uint32_t cSharedChannelFunctionHair::ApplyCached(float, uint32_t, uint32_t, uint32_t) { return 0; }

uint32_t cSharedChannelFunctionHair::Apply(float, int32_t *, void *) { return 0; }

float cSharedChannelFunctionHair::Duration() { return 2147483392.0f; }

uint32_t cSharedChannelFunctionHair::ReplacesBase() { return 1; }

// ---- cISharedChannelFunction --------------------------------------------------------------------------------------

// 0x9e6ce0.
uint32_t cSharedChannelFunctionHair::FunctionId() { return kFunctionId; }

// ---- cISharedChannelFunctionHair ----------------------------------------------------------------------------------

void cSharedChannelFunctionHair::SetWord84(uint32_t value) { mMode = value; }
void cSharedChannelFunctionHair::SetScale(float value) { mScale = value; }
// 0x9e71e0: the offset and the rotation, 7 floats bit for bit.
void cSharedChannelFunctionHair::SetPlacement(const float *values)
{
    std::memcpy(mOffset, values, sizeof(mOffset));
    std::memcpy(mRotation, values + 3, sizeof(mRotation));
}
// 0x9e7190, 0x9e7170, 0x9e7110, 0x9e7210, 0x9e7130: 3 floats bit for bit.
void cSharedChannelFunctionHair::SetMin(const float *values) { std::memcpy(mMin, values, sizeof(mMin)); }
void cSharedChannelFunctionHair::SetMax(const float *values) { std::memcpy(mMax, values, sizeof(mMax)); }
void cSharedChannelFunctionHair::SetVecC0(const float *values) { std::memcpy(mAnchor, values, sizeof(mAnchor)); }
void cSharedChannelFunctionHair::SetVecCC(const float *values) { std::memcpy(mSpring, values, sizeof(mSpring)); }
void cSharedChannelFunctionHair::SetVecD8(const float *values) { std::memcpy(mDamping, values, sizeof(mDamping)); }
void cSharedChannelFunctionHair::SetFlagE4(uint8_t value) { mUsesNoise = value; }
// 0x9e71c0.
void cSharedChannelFunctionHair::SetFlagE5(uint8_t value) { mDisabled = value; }
uint32_t cSharedChannelFunctionHair::GetWord84() { return mMode; }
float cSharedChannelFunctionHair::GetScale() { return mScale; }
float *cSharedChannelFunctionHair::Placement() { return mOffset; }
float *cSharedChannelFunctionHair::Min() { return mMin; }
float *cSharedChannelFunctionHair::Max() { return mMax; }
float *cSharedChannelFunctionHair::VecC0() { return mAnchor; }
float *cSharedChannelFunctionHair::VecCC() { return mSpring; }
float *cSharedChannelFunctionHair::VecD8() { return mDamping; }
uint8_t cSharedChannelFunctionHair::GetFlagE4() { return mUsesNoise; }
uint8_t cSharedChannelFunctionHair::GetFlagE5() { return mDisabled; }

// ---- the hooks' adapters ------------------------------------------------------------------------------------------

namespace {
using Adapters = cSharedChannelFunctionHairAdapters;
// The object from a face's static place (the image's `this` for that face's bodies).
cSharedChannelFunctionHair *FromPlace(void *face, int32_t offset)
{
    return reinterpret_cast<cSharedChannelFunctionHair *>(static_cast<uint8_t *>(face) - offset);
}
cSharedChannelFunctionHair *FromFace(void *face) { return FromPlace(face, cSharedChannelFunctionHair::kFaceOffset); }
cSharedChannelFunctionHair *FromHair(void *hair)
{
    return FromPlace(hair, cSharedChannelFunctionHair::kHairFaceOffset);
}
} // namespace

void __fastcall Adapters::Destruct(Object *self, void *)
{
    self->cSharedChannelFunctionHair::~cSharedChannelFunctionHair();
}
Adapters::Object *__fastcall Adapters::DeletingDestructor(Object *self, void *, uint32_t flags)
{
    self->cSharedChannelFunctionHair::~cSharedChannelFunctionHair();
    if (flags & 1) ::operator delete(self, cSharedChannelFunctionHair::kSize);
    return self;
}
bool __fastcall Adapters::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelFunctionHair::QueryInterface(riid, ppv);
}
uint32_t __fastcall Adapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelFunctionHair::ReadHair(reader);
}
SharedChannelTypeName *__fastcall Adapters::GetTypeName(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromFace(face)->cSharedChannelFunctionHair::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall Adapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelFunctionHair::WriteHair(writer);
}
bool __fastcall Adapters::IsConstant(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelFunctionHair::IsConstant();
}
uint32_t __fastcall Adapters::FunctionId(void *function, void *)
{
    [[msvc::forceinline_calls]] return FromPlace(function, cSharedChannelFunctionHair::kFunctionFaceOffset)
        ->cSharedChannelFunctionHair::FunctionId();
}
void __fastcall Adapters::SetPlacement(void *hair, void *, const float *values)
{
    [[msvc::forceinline_calls]] FromHair(hair)->cSharedChannelFunctionHair::SetPlacement(values);
}
void __fastcall Adapters::SetMin(void *hair, void *, const float *values)
{
    [[msvc::forceinline_calls]] FromHair(hair)->cSharedChannelFunctionHair::SetMin(values);
}
void __fastcall Adapters::SetMax(void *hair, void *, const float *values)
{
    [[msvc::forceinline_calls]] FromHair(hair)->cSharedChannelFunctionHair::SetMax(values);
}
void __fastcall Adapters::SetVecC0(void *hair, void *, const float *values)
{
    [[msvc::forceinline_calls]] FromHair(hair)->cSharedChannelFunctionHair::SetVecC0(values);
}
void __fastcall Adapters::SetVecCC(void *hair, void *, const float *values)
{
    [[msvc::forceinline_calls]] FromHair(hair)->cSharedChannelFunctionHair::SetVecCC(values);
}
void __fastcall Adapters::SetVecD8(void *hair, void *, const float *values)
{
    [[msvc::forceinline_calls]] FromHair(hair)->cSharedChannelFunctionHair::SetVecD8(values);
}
void __fastcall Adapters::SetFlagE5(void *hair, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] FromHair(hair)->cSharedChannelFunctionHair::SetFlagE5(value);
}

} // namespace nGZSceneDBAnim
