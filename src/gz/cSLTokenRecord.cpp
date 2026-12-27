#include "gz/cSLTokenRecord.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZString.h"
#include "gz/cSLTokenField.h"
#include "gz/cSLTokenSerialRecordIO.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cSLTokenRecord_vftable=??_7cSLTokenRecord@@6B@")

namespace {

// The token behind the last one: a single 0. A token of the game's own must not use its id, which ends the reading.
constexpr cGZPersistTokenDef kEndDef = {1, cGZPersistTokenDef::kUint32, 1};
constexpr const char kEndName[] = "TK_TKR_End";

constexpr uint32_t kIdUnknown = 1; // cIGZUnknown

} // namespace

cSLTokenRecord::~cSLTokenRecord() { Close(); }

bool cSLTokenRecord::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIID && riid != kIdUnknown) return false;
    *out = static_cast<cIGZPersistTokenRecord *>(this);
    AddRef();
    return true;
}

uint32_t cSLTokenRecord::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- opening ----

void cSLTokenRecord::Attach(cIGZPersistDBSerialRecord *record, bool writing)
{
    mpRecord = record;
    mpRecord->AddRef();
    mWriting = writing;
}

bool cSLTokenRecord::Load()
{
    if (mTypeId == kTextTypeId) {
        mText = true;
        cSLTokenSerialRecordIO_Text io(mpRecord);
        mOpen = ReadAll(&io);
    } else if (mTypeId == kBinaryTypeId) {
        mText = false;
        cSLTokenSerialRecordIO io(mpRecord);
        mOpen = ReadAll(&io);
    }
    if (!mOpen) Close();
    return mOpen;
}

bool cSLTokenRecord::OpenForRead(cIGZPersistDBSerialRecord *record)
{
    if (mOpen) return false;
    Attach(record, false);
    uint32_t typeId = 0;
    mTypeId = record->GetFieldUint32(&typeId) ? typeId : 0;
    return Load();
}

bool cSLTokenRecord::OpenForReadAs(cIGZPersistDBSerialRecord *record, uint32_t typeId)
{
    if (mOpen) return false;
    Attach(record, false);
    mTypeId = typeId;
    return Load();
}

bool cSLTokenRecord::OpenForWrite(cIGZPersistDBSerialRecord *record, bool text)
{
    if (mOpen) return false;
    Attach(record, true);
    mText = text;
    mTypeId = text ? kTextTypeId : kBinaryTypeId;
    mOpen = true;
    return true;
}

bool cSLTokenRecord::OpenForTextWrite(cIGZPersistDBSerialRecord *record) { return OpenForWrite(record, true); }
bool cSLTokenRecord::OpenForBinaryWrite(cIGZPersistDBSerialRecord *record) { return OpenForWrite(record, false); }

void cSLTokenRecord::Close()
{
    if (mpRecord) {
        if (mWriting) {
            // ORIGINAL-BUG (0x9bc0a0): whether the tokens could be written is not reported to anyone.
            if (mpRecord->SetFieldUint32(mText ? kTextTypeId : kBinaryTypeId)) {
                if (mText) {
                    cSLTokenSerialRecordIO_Text io(mpRecord);
                    WriteAll(&io);
                } else {
                    cSLTokenSerialRecordIO io(mpRecord);
                    WriteAll(&io);
                }
            }
        }
        mpRecord->Release();
        mpRecord = nullptr;
    }
    for (const auto &[id, field] : mFields)
        delete field;
    mFields.clear();
    mOpen = false;
}

bool cSLTokenRecord::ReadAll(cSLTokenSerialRecordIO *io)
{
    for (;;) {
        cGZPersistTokenDef def = {};
        if (!io->ReadDef(&def)) return false;
        if (def.id == kEndDef.id) return true;
        cSLTokenFieldBase *field = nullptr;
        if (!CreateField(def, field) || !field->Read(io)) return false;
    }
}

bool cSLTokenRecord::WriteAll(cSLTokenSerialRecordIO *io)
{
    for (const auto &[id, field] : mFields)
        if (!io->WriteDef(field->mName, field->GetDef()) || !field->Write(io)) return false;

    cSLTokenField<uint32_t> end(kEndDef);
    return io->WriteDef(cRZString(kEndName), end.GetDef()) && end.Write(io);
}

// ---- tokens ----

bool cSLTokenRecord::FindField(const cGZPersistTokenDef &def, cSLTokenFieldBase *&field)
{
    const auto it = mFields.find(def.id);
    if (it == mFields.end()) return false;
    if (it->second->GetDef() != def) {
        field = nullptr;
        return false;
    }
    field = it->second;
    return true;
}

// As in the original (0x9b9fd0), the old field goes before the new type is looked at: a definition of unknown type is
// refused, but the token that had its id is gone by then.
bool cSLTokenRecord::CreateField(const cGZPersistTokenDef &def, cSLTokenFieldBase *&field)
{
    if (def.count == 0) return false;
    if (const auto it = mFields.find(def.id); it != mFields.end()) {
        field = it->second;
        if (field->GetDef() == def) return false;
        // ORIGINAL-BUG (0x9b9fd0): the field that had this id is dropped without being deleted.
        mFields.erase(it);
    }

    switch (def.type) {
    case cGZPersistTokenDef::kUint8: field = new cSLTokenField<uint8_t>(def); break;
    case cGZPersistTokenDef::kUint16: field = new cSLTokenField<uint16_t>(def); break;
    case cGZPersistTokenDef::kUint32: field = new cSLTokenField<uint32_t>(def); break;
    case cGZPersistTokenDef::kSint32: field = new cSLTokenField<int32_t>(def); break;
    case cGZPersistTokenDef::kFloat32: field = new cSLTokenField<float>(def); break;
    case cGZPersistTokenDef::kSint64: field = new cSLTokenField<int64_t>(def); break;
    case cGZPersistTokenDef::kString: field = new cSLTokenField<cRZString>(def); break;
    case cGZPersistTokenDef::kResKey: field = new cSLTokenField<cGZPersistResourceKey>(def); break;
    case cGZPersistTokenDef::kSint8: field = new cSLTokenField<int8_t>(def); break;
    case cGZPersistTokenDef::kSint16: field = new cSLTokenField<int16_t>(def); break;
    case cGZPersistTokenDef::kUint64: field = new cSLTokenField<uint64_t>(def); break;
    case cGZPersistTokenDef::kFloat64: field = new cSLTokenField<double>(def); break;
    default: return false;
    }
    mFields[def.id] = field;
    return true;
}

// AsPersistDBRecord answers another face of the same object, so never null (0x9baa50 does not check it either).
bool cSLTokenRecord::GetKey(cGZPersistResourceKey &key)
{
    if (!mpRecord) return false;
    key = mpRecord->AsPersistDBRecord()->GetKey();
    return true;
}

bool cSLTokenRecord::HasToken(const cGZPersistTokenDef &def)
{
    const auto it = mFields.find(def.id);
    return it != mFields.end() && it->second->GetDef() == def;
}

// `name` must not be null.
bool cSLTokenRecord::SetTokenName(const cGZPersistTokenDef &def, const cIGZString *name)
{
    cSLTokenFieldBase *field = nullptr;
    if (!FindField(def, field)) return false;
    field->mName.FromChar(name->Data(), name->Strlen());
    return true;
}

template <class T> bool cSLTokenRecord::GetValue(const cGZPersistTokenDef &def, T *out, uint32_t index)
{
    cSLTokenFieldBase *field = nullptr;
    return FindField(def, field) && field->GetValue(out, index);
}

template <class T> bool cSLTokenRecord::SetValue(const cGZPersistTokenDef &def, const T *value, uint32_t index)
{
    cSLTokenFieldBase *field = nullptr;
    if (!FindField(def, field) && !CreateField(def, field)) return false;
    return field->SetValue(value, index);
}

// ORIGINAL-BUG (0x9ba990, 0x9ba8d0, 0x9ba950, 0x9bbf20, 0x9bbe30, 0x9bbed0): fields have one accessor for both signs of
// 8, 16 and 64 bits, and only uint8_t, uint16_t and int64_t fields answer it. So the values of an int8_t, int16_t or
// uint64_t token (and of a double one, see cSLTokenField) can be loaded and stored but neither read nor set.
bool cSLTokenRecord::GetUint8(const cGZPersistTokenDef &def, uint8_t *out, uint32_t index) { return GetValue(def, out, index); }
bool cSLTokenRecord::GetSint8(const cGZPersistTokenDef &def, int8_t *out, uint32_t index)
{
    return GetValue(def, reinterpret_cast<uint8_t *>(out), index);
}
bool cSLTokenRecord::GetUint16(const cGZPersistTokenDef &def, uint16_t *out, uint32_t index) { return GetValue(def, out, index); }
bool cSLTokenRecord::GetSint16(const cGZPersistTokenDef &def, int16_t *out, uint32_t index)
{
    return GetValue(def, reinterpret_cast<uint16_t *>(out), index);
}
bool cSLTokenRecord::GetUint32(const cGZPersistTokenDef &def, uint32_t *out, uint32_t index) { return GetValue(def, out, index); }
bool cSLTokenRecord::GetSint32(const cGZPersistTokenDef &def, int32_t *out, uint32_t index) { return GetValue(def, out, index); }
bool cSLTokenRecord::GetUint64(const cGZPersistTokenDef &def, uint64_t *out, uint32_t index)
{
    return GetValue(def, reinterpret_cast<int64_t *>(out), index);
}
bool cSLTokenRecord::GetSint64(const cGZPersistTokenDef &def, int64_t *out, uint32_t index) { return GetValue(def, out, index); }
bool cSLTokenRecord::GetFloat32(const cGZPersistTokenDef &def, float *out, uint32_t index) { return GetValue(def, out, index); }
bool cSLTokenRecord::GetFloat64(const cGZPersistTokenDef &def, double *out, uint32_t index) { return GetValue(def, out, index); }
bool cSLTokenRecord::GetString(const cGZPersistTokenDef &def, cIGZString *out, uint32_t index) { return GetValue(def, out, index); }
bool cSLTokenRecord::GetResKey(const cGZPersistTokenDef &def, cGZPersistResourceKey *out, uint32_t index)
{
    return GetValue(def, out, index);
}

bool cSLTokenRecord::SetUint8(const cGZPersistTokenDef &def, const uint8_t *value, uint32_t index) { return SetValue(def, value, index); }
bool cSLTokenRecord::SetSint8(const cGZPersistTokenDef &def, const int8_t *value, uint32_t index)
{
    return SetValue(def, reinterpret_cast<const uint8_t *>(value), index);
}
bool cSLTokenRecord::SetUint16(const cGZPersistTokenDef &def, const uint16_t *value, uint32_t index) { return SetValue(def, value, index); }
bool cSLTokenRecord::SetSint16(const cGZPersistTokenDef &def, const int16_t *value, uint32_t index)
{
    return SetValue(def, reinterpret_cast<const uint16_t *>(value), index);
}
bool cSLTokenRecord::SetUint32(const cGZPersistTokenDef &def, const uint32_t *value, uint32_t index) { return SetValue(def, value, index); }
bool cSLTokenRecord::SetSint32(const cGZPersistTokenDef &def, const int32_t *value, uint32_t index) { return SetValue(def, value, index); }
bool cSLTokenRecord::SetUint64(const cGZPersistTokenDef &def, const uint64_t *value, uint32_t index)
{
    return SetValue(def, reinterpret_cast<const int64_t *>(value), index);
}
bool cSLTokenRecord::SetSint64(const cGZPersistTokenDef &def, const int64_t *value, uint32_t index) { return SetValue(def, value, index); }
bool cSLTokenRecord::SetFloat32(const cGZPersistTokenDef &def, const float *value, uint32_t index) { return SetValue(def, value, index); }
bool cSLTokenRecord::SetFloat64(const cGZPersistTokenDef &def, const double *value, uint32_t index) { return SetValue(def, value, index); }
bool cSLTokenRecord::SetString(const cGZPersistTokenDef &def, const cIGZString *value, uint32_t index) { return SetValue(def, value, index); }
bool cSLTokenRecord::SetResKey(const cGZPersistTokenDef &def, const cGZPersistResourceKey *value, uint32_t index)
{
    return SetValue(def, value, index);
}

// ---- RVA hook adapters ----

using Adapters = cSLTokenRecordAdapters;
using Self = cSLTokenRecord;

Self *__fastcall Adapters::Construct(Self *self) { return ::new (self) cSLTokenRecord(); }

Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cSLTokenRecord();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::Release(Self *self)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

bool __fastcall Adapters::OpenForRead(Self *self, void *, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::OpenForRead(record);
}

bool __fastcall Adapters::OpenForReadAs(Self *self, void *, cIGZPersistDBSerialRecord *record, uint32_t typeId)
{
    [[msvc::forceinline_calls]] return self->Self::OpenForReadAs(record, typeId);
}

bool __fastcall Adapters::OpenForTextWrite(Self *self, void *, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::OpenForTextWrite(record);
}

bool __fastcall Adapters::OpenForBinaryWrite(Self *self, void *, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::OpenForBinaryWrite(record);
}

bool __fastcall Adapters::GetKey(Self *self, void *, cGZPersistResourceKey &key)
{
    [[msvc::forceinline_calls]] return self->Self::GetKey(key);
}

uint32_t __fastcall Adapters::GetTypeId(Self *self)
{
    [[msvc::forceinline_calls]] return self->Self::GetTypeId();
}

bool __fastcall Adapters::HasToken(Self *self, void *, const Def &def)
{
    [[msvc::forceinline_calls]] return self->Self::HasToken(def);
}

bool __fastcall Adapters::SetTokenName(Self *self, void *, const Def &def, const cIGZString *name)
{
    [[msvc::forceinline_calls]] return self->Self::SetTokenName(def, name);
}

bool __fastcall Adapters::GetUint8(Self *self, void *, const Def &def, uint8_t *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetUint8(def, out, index);
}

bool __fastcall Adapters::GetUint16(Self *self, void *, const Def &def, uint16_t *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetUint16(def, out, index);
}

bool __fastcall Adapters::GetUint32(Self *self, void *, const Def &def, uint32_t *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetUint32(def, out, index);
}

bool __fastcall Adapters::GetSint32(Self *self, void *, const Def &def, int32_t *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetSint32(def, out, index);
}

bool __fastcall Adapters::GetSint64(Self *self, void *, const Def &def, int64_t *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetSint64(def, out, index);
}

bool __fastcall Adapters::GetFloat32(Self *self, void *, const Def &def, float *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetFloat32(def, out, index);
}

bool __fastcall Adapters::GetFloat64(Self *self, void *, const Def &def, double *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetFloat64(def, out, index);
}

bool __fastcall Adapters::GetString(Self *self, void *, const Def &def, cIGZString *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetString(def, out, index);
}

bool __fastcall Adapters::GetResKey(Self *self, void *, const Def &def, cGZPersistResourceKey *out, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetResKey(def, out, index);
}

bool __fastcall Adapters::SetUint8(Self *self, void *, const Def &def, const uint8_t *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetUint8(def, value, index);
}

bool __fastcall Adapters::SetUint16(Self *self, void *, const Def &def, const uint16_t *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetUint16(def, value, index);
}

bool __fastcall Adapters::SetUint32(Self *self, void *, const Def &def, const uint32_t *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetUint32(def, value, index);
}

bool __fastcall Adapters::SetSint32(Self *self, void *, const Def &def, const int32_t *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetSint32(def, value, index);
}

bool __fastcall Adapters::SetSint64(Self *self, void *, const Def &def, const int64_t *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetSint64(def, value, index);
}

bool __fastcall Adapters::SetFloat32(Self *self, void *, const Def &def, const float *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetFloat32(def, value, index);
}

bool __fastcall Adapters::SetFloat64(Self *self, void *, const Def &def, const double *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetFloat64(def, value, index);
}

bool __fastcall Adapters::SetString(Self *self, void *, const Def &def, const cIGZString *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetString(def, value, index);
}

bool __fastcall Adapters::SetResKey(Self *self, void *, const Def &def, const cGZPersistResourceKey *value, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::SetResKey(def, value, index);
}

bool __fastcall Adapters::ReadAll(Self *self, void *, cSLTokenSerialRecordIO *io)
{
    [[msvc::forceinline_calls]] return self->Self::ReadAll(io);
}

bool __fastcall Adapters::WriteAll(Self *self, void *, cSLTokenSerialRecordIO *io)
{
    [[msvc::forceinline_calls]] return self->Self::WriteAll(io);
}

void __fastcall Adapters::Close(Self *self)
{
    [[msvc::forceinline_calls]] self->Self::Close();
}

bool __fastcall Adapters::FindField(Self *self, void *, const Def &def, cSLTokenFieldBase *&field)
{
    [[msvc::forceinline_calls]] return self->Self::FindField(def, field);
}

bool __fastcall Adapters::CreateField(Self *self, void *, const Def &def, cSLTokenFieldBase *&field)
{
    [[msvc::forceinline_calls]] return self->Self::CreateField(def, field);
}
