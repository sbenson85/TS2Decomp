#include "rz/cRZMessage2Standard.h"

#include "gz/cIGZString.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMemory.h"

#include <bit>

// Our vtable under a C name (cRZMessage2Standard::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZMessage2Standard_vftable=??_7cRZMessage2Standard@@6B@")
// The constructor and destructor under C names, for their hook rows (the header).
#pragma comment(linker, "/alternatename:_cRZMessage2Standard_Constructor=??0cRZMessage2Standard@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZMessage2Standard_Destructor=??1cRZMessage2Standard@@UAE@XZ")

namespace {

// A held reference set: the flag set for a non-null object and cleared for null, then (when the object changes) the new
// one counted, stored, and the old one released, as RZUnknownSlot::Assign (0x142080) does on the field.
template <class T> void Hold(uint8_t &flags, uint8_t bit, T *&field, T *object)
{
    if (object)
        flags |= bit;
    else
        flags &= static_cast<uint8_t>(~bit);
    T *old = field;
    if (object == old) return;
    if (object) object->AddRef();
    field = object;
    if (old) old->Release();
}

// A data word read through the pointer face and a pointer stored through it: the same 32 bits (Win32).
void *DataAsPointer(uint32_t word) { return std::bit_cast<void *>(word); }
uint32_t PointerAsData(void *pointer) { return std::bit_cast<uint32_t>(pointer); }

} // namespace

// The bool results are returned in al only, as the originals do (they write nothing to the rest of eax); callers read
// al.

void *cRZMessage2Standard::operator new(size_t size) noexcept { return RZMemory::Malloc(static_cast<uint32_t>(size)); }
void cRZMessage2Standard::operator delete(void *block) { RZMemory::Free(block); }

cRZMessage2Standard::cRZMessage2Standard() = default;

cRZMessage2Standard *__cdecl cRZMessage2Standard::Create() { return new cRZMessage2Standard; }

cRZMessage2Standard *cRZMessage2Standard::Construct() { return ::new (static_cast<void *>(this)) cRZMessage2Standard; }

cRZMessage2Standard::~cRZMessage2Standard()
{
    if (mExtra) mExtra->Release();
    if (mObject) mObject->Release();
    if (mString) mString->Release();
}

bool cRZMessage2Standard::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cIGZMessage2Standard::kIid && riid != cIGZMessage2::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cRZMessage2Standard::AddRef() { return ++mRefCount; }

uint32_t cRZMessage2Standard::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cRZMessage2Standard::Create(uint32_t iid, void **out)
{
    cRZMessage2Standard *message = new cRZMessage2Standard;
    // Out of memory: the original goes on to call the null message (0x1c04ea); we refuse instead.
    if (!message) return false;
    if (!message->QueryInterface(iid, out)) {
        delete message;
        return false;
    }
    message->SetType(GetType());
    return true;
}

uint32_t cRZMessage2Standard::GetType() { return mType; }

uint32_t cRZMessage2Standard::SetType(uint32_t type)
{
    mType = type;
    if (type)
        mFlags |= kFlagType;
    else
        mFlags &= static_cast<uint8_t>(~kFlagType);
    return type;
}

bool cRZMessage2Standard::IsEqual(cIGZMessage2 *other) { return mType == other->GetType(); }
bool cRZMessage2Standard::IsLess(cIGZMessage2 *other) { return mType < other->GetType(); }

bool cRZMessage2Standard::HasData1() { return (mFlags & kFlagData1) != 0; }
bool cRZMessage2Standard::HasData2() { return (mFlags & kFlagData2) != 0; }
bool cRZMessage2Standard::HasData3() { return (mFlags & kFlagData3) != 0; }
bool cRZMessage2Standard::HasData4() { return (mFlags & kFlagData4) != 0; }

uint32_t cRZMessage2Standard::GetData1() { return mData[0]; }
uint32_t cRZMessage2Standard::GetData2() { return mData[1]; }
uint32_t cRZMessage2Standard::GetData3() { return mData[2]; }
uint32_t cRZMessage2Standard::GetData4() { return mData[3]; }
void *cRZMessage2Standard::GetVoid1() { return DataAsPointer(mData[0]); }
void *cRZMessage2Standard::GetVoid2() { return DataAsPointer(mData[1]); }
void *cRZMessage2Standard::GetVoid3() { return DataAsPointer(mData[2]); }
void *cRZMessage2Standard::GetVoid4() { return DataAsPointer(mData[3]); }

void cRZMessage2Standard::SetData1(uint32_t value)
{
    mFlags |= kFlagData1;
    mData[0] = value;
}

void cRZMessage2Standard::SetData2(uint32_t value)
{
    mFlags |= kFlagData2;
    mData[1] = value;
}

void cRZMessage2Standard::SetData3(uint32_t value)
{
    mFlags |= kFlagData3;
    mData[2] = value;
}

void cRZMessage2Standard::SetData4(uint32_t value)
{
    mFlags |= kFlagData4;
    mData[3] = value;
}

void cRZMessage2Standard::SetVoid1(void *value)
{
    mFlags |= kFlagData1;
    mData[0] = PointerAsData(value);
}
void cRZMessage2Standard::SetVoid2(void *value)
{
    mFlags |= kFlagData2;
    mData[1] = PointerAsData(value);
}
void cRZMessage2Standard::SetVoid3(void *value)
{
    mFlags |= kFlagData3;
    mData[2] = PointerAsData(value);
}
void cRZMessage2Standard::SetVoid4(void *value)
{
    mFlags |= kFlagData4;
    mData[3] = PointerAsData(value);
}

bool cRZMessage2Standard::HasString() { return (mFlags & kFlagString) != 0; }

bool cRZMessage2Standard::GetString(uint32_t iid, void **out)
{
    if (!HasString()) return false;
    return mString->QueryInterface(iid, out);
}

void cRZMessage2Standard::SetString(const cIGZString *text)
{
    // The interface takes the string const; the message holds (counts) it.
    Hold(mFlags, kFlagString, mString, const_cast<cIGZString *>(text));
}

bool cRZMessage2Standard::HasIGZUnknown() { return (mFlags & kFlagObject) != 0; }
cIGZUnknown *cRZMessage2Standard::GetIGZUnknown() { return mObject; }
void cRZMessage2Standard::SetIGZUnknown(cIGZUnknown *object) { Hold(mFlags, kFlagObject, mObject, object); }

bool cRZMessage2Standard::HasExtra() { return (mFlags & kFlagExtra) != 0; }

bool cRZMessage2Standard::GetExtra(uint32_t iid, void **out)
{
    if (!HasExtra()) return false;
    return mExtra->QueryInterface(iid, out);
}

void cRZMessage2Standard::SetExtra(cIGZUnknown *object) { Hold(mFlags, kFlagExtra, mExtra, object); }

// ---- The hook rows' adapters.

using Adapters = cRZMessage2StandardAdapters;
using Self = cRZMessage2Standard;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out) { return self->Self::QueryInterface(riid, out); }
uint32_t __fastcall Adapters::Release(Self *self) { return self->Self::Release(); }
bool __fastcall Adapters::Create(Self *self, void *, uint32_t iid, void **out) { return self->Self::Create(iid, out); }
uint32_t __fastcall Adapters::SetType(Self *self, void *, uint32_t type) { return self->Self::SetType(type); }
bool __fastcall Adapters::IsEqual(Self *self, void *, cIGZMessage2 *other) { return self->Self::IsEqual(other); }
bool __fastcall Adapters::IsLess(Self *self, void *, cIGZMessage2 *other) { return self->Self::IsLess(other); }
bool __fastcall Adapters::HasData1(Self *self) { return self->Self::HasData1(); }
void __fastcall Adapters::SetData1(Self *self, void *, uint32_t value) { self->Self::SetData1(value); }
bool __fastcall Adapters::HasData2(Self *self) { return self->Self::HasData2(); }
void __fastcall Adapters::SetData2(Self *self, void *, uint32_t value) { self->Self::SetData2(value); }
bool __fastcall Adapters::HasData3(Self *self) { return self->Self::HasData3(); }
void __fastcall Adapters::SetData3(Self *self, void *, uint32_t value) { self->Self::SetData3(value); }
bool __fastcall Adapters::HasData4(Self *self) { return self->Self::HasData4(); }
void __fastcall Adapters::SetData4(Self *self, void *, uint32_t value) { self->Self::SetData4(value); }
bool __fastcall Adapters::HasString(Self *self) { return self->Self::HasString(); }
bool __fastcall Adapters::GetString(Self *self, void *, uint32_t iid, void **out) { return self->Self::GetString(iid, out); }
void __fastcall Adapters::SetString(Self *self, void *, const cIGZString *text) { self->Self::SetString(text); }
bool __fastcall Adapters::HasIGZUnknown(Self *self) { return self->Self::HasIGZUnknown(); }
void __fastcall Adapters::SetIGZUnknown(Self *self, void *, cIGZUnknown *object) { self->Self::SetIGZUnknown(object); }
bool __fastcall Adapters::HasExtra(Self *self) { return self->Self::HasExtra(); }
bool __fastcall Adapters::GetExtra(Self *self, void *, uint32_t iid, void **out) { return self->Self::GetExtra(iid, out); }
void __fastcall Adapters::SetExtra(Self *self, void *, cIGZUnknown *object) { self->Self::SetExtra(object); }

Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cRZMessage2Standard::~cRZMessage2Standard();
    // With flag 4 the original hands the block and its size to an empty function: nothing is freed.
    if ((flags & 1) && !(flags & 4)) RZMemory::Free(self);
    return self;
}
