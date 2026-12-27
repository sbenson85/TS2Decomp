#include "ts/cTSInventoryToken.h"

#include "game/vtable.h"
#include "gz/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/cRZVariant.h"

#include <new>

namespace {

constexpr uint32_t kUnknownInterface = 1;

// Stream versions (the reader's metadata) that added fields.
constexpr uint32_t kVersionObjectId = 0xb4; // the object id, alone
constexpr uint32_t kVersionValue = 0xc2;    // the value, then the object id
constexpr uint32_t kVersionCategory = 0xcb; // the category after them

} // namespace

cITSInventoryToken *cTSInventoryToken::Create()
{
    return new (std::nothrow) cTSInventoryToken;
}

// ---- cIGZUnknown ----

bool cTSInventoryToken::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kUnknownInterface:
    case kInterfaceId:
        *out = static_cast<cITSInventoryToken *>(this);
        break;
    case kSerializableInterfaceId:
        *out = static_cast<cIGZSerializable *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSInventoryToken::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZSerializable ----

bool cTSInventoryToken::Write(ifaces::cIGZOStream *out)
{
    out->SetSint32(static_cast<int32_t>(mGuid));
    out->SetSint16(static_cast<int16_t>(mFlags));
    out->SetSint16(mValue);
    out->SetSint32(static_cast<int32_t>(mObjectId));
    out->SetUint16(static_cast<uint16_t>(mCategory));
    out->SetSint32(static_cast<int32_t>(mProperties.size()));
    for (int16_t property : mProperties)
        out->SetSint16(property);
    return out->GetError() == 0; // a byte: the output streams answer only the low one
}

bool cTSInventoryToken::Read(ifaces::cIGZIStream *stream)
{
    cIGZIStream *in = As<cIGZIStream>(stream);
    const uint32_t version = *in->GetOwner()->AsUint32Ref();
    in->GetSint32(reinterpret_cast<int32_t *>(&mGuid));
    in->GetSint16(reinterpret_cast<int16_t *>(&mFlags));
    if (version >= kVersionValue) {
        in->GetSint16(&mValue);
        in->GetSint32(reinterpret_cast<int32_t *>(&mObjectId));
        if (version >= kVersionCategory)
            in->GetUint16(reinterpret_cast<uint16_t *>(&mCategory));
    } else if (version >= kVersionObjectId) {
        in->GetSint32(reinterpret_cast<int32_t *>(&mObjectId));
    }
    mProperties.clear();
    int32_t count = 0;
    in->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        int16_t property = 0;
        in->GetSint16(&property);
        mProperties.push_back(property);
    }
    return static_cast<uint8_t>(in->GetError()) == 0; // the low byte alone, as the streams answer it
}

// ---- properties ----

bool cTSInventoryToken::PopProperty(int16_t *out)
{
    if (mProperties.empty())
        return false;
    *out = mProperties.back();
    mProperties.pop_back();
    return true;
}

uint16_t cTSInventoryToken::GetProperty(int16_t index)
{
    if (!HasPropertyAt(index))
        return 0;
    return static_cast<uint16_t>(mProperties[index]);
}

bool cTSInventoryToken::SetProperty(int16_t index, int16_t value)
{
    // ORIGINAL-BUG: 0x4eb5a0 compares the index unsigned, so -1 "grows" the list to size 0 and drops every property
    // before the range test refuses it.
    if (static_cast<size_t>(index) >= mProperties.size())
        mProperties.resize(static_cast<size_t>(index) + 1);
    if (!HasPropertyAt(index))
        return false;
    mProperties[index] = value;
    return true;
}

// ORIGINAL-BUG: 0x4eb2c0 answers false even when it removed the property.
bool cTSInventoryToken::RemoveProperty(int16_t index)
{
    if (HasPropertyAt(index))
        mProperties.erase(mProperties.begin() + index);
    return false;
}

InventoryPropertyList::iterator cTSInventoryToken::PropertyAt(int16_t index)
{
    if (!HasPropertyAt(index))
        return mProperties.end();
    return mProperties.begin() + index;
}

// Copies everything but the value (and the reference count).
cITSInventoryToken *cTSInventoryToken::CopyFrom(cITSInventoryToken *other)
{
    SetGuid(other->GetGuid());
    SetFlags(other->GetFlags());
    SetCategory(other->GetCategory());
    mProperties.clear();
    mProperties.insert(mProperties.end(), other->PropertiesBegin(), other->PropertiesEnd());
    SetObjectId(other->GetObjectId());
    return this;
}

// ---- adapters (the RVA hooks) ----

using Adapters = cTSInventoryTokenAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

bool __fastcall Adapters::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream);
}

bool __fastcall Adapters::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream);
}

uint32_t __fastcall Adapters::GetGZCLSID(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGZCLSID();
}

bool __fastcall Adapters::TestFlags(Self *self, void *, uint16_t mask)
{
    [[msvc::forceinline_calls]] return self->Self::TestFlags(mask);
}

void __fastcall Adapters::AddFlags(Self *self, void *, uint16_t mask)
{
    [[msvc::forceinline_calls]] self->Self::AddFlags(mask);
}

void __fastcall Adapters::ClearFlags(Self *self, void *, uint16_t mask)
{
    [[msvc::forceinline_calls]] self->Self::ClearFlags(mask);
}

int32_t __fastcall Adapters::GetValue(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetValue();
}

void __fastcall Adapters::SetValue(Self *self, void *, int16_t value)
{
    [[msvc::forceinline_calls]] self->Self::SetValue(value);
}

int32_t __fastcall Adapters::GetPropertyCount(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetPropertyCount();
}

bool __fastcall Adapters::PopProperty(Self *self, void *, int16_t *out)
{
    [[msvc::forceinline_calls]] return self->Self::PopProperty(out);
}

void __fastcall Adapters::AddProperty(Self *self, void *, int16_t value)
{
    [[msvc::forceinline_calls]] self->Self::AddProperty(value);
}

uint16_t __fastcall Adapters::GetProperty(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetProperty(index);
}

bool __fastcall Adapters::SetProperty(Self *self, void *, int16_t index, int16_t value)
{
    [[msvc::forceinline_calls]] return self->Self::SetProperty(index, value);
}

bool __fastcall Adapters::RemoveProperty(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveProperty(index);
}

Adapters::Iterator *__fastcall Adapters::PropertyAt(Self *self, void *, Iterator *out, int16_t index)
{
    [[msvc::forceinline_calls]] *out = self->Self::PropertyAt(index);
    return out;
}

Adapters::Iterator *__fastcall Adapters::PropertiesBegin(Self *self, void *, Iterator *out)
{
    [[msvc::forceinline_calls]] *out = self->Self::PropertiesBegin();
    return out;
}

cITSInventoryToken *__fastcall Adapters::CopyFrom(Self *self, void *, cITSInventoryToken *other)
{
    [[msvc::forceinline_calls]] return self->Self::CopyFrom(other);
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
