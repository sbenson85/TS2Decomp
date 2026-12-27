// cTSAnimTable (lane 261120c, row AN-5c). Layout and slots: src/ts/cTSAnimTable.h.
#include "ts/cTSAnimTable.h"

#include "game/vtable.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZPersistResource.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cITSStringSet.h"
#include "ifaces/cTSAnimTable.h"
#include "gz/cIGZUnknown.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h" // rzstring::LowerCase
#include "ts/cTSCustomContentSupport.h" // ContentString

#include <new>

namespace {

ifaces::cTSAnimTable *Self(cTSAnimTable *table) { return As<ifaces::cTSAnimTable>(table); }

// A table index as the string set's: its low half sign-extended, plus one.
uint32_t SetIndex(uint32_t index) { return static_cast<uint32_t>(static_cast<int16_t>(index) + 1); }

} // namespace

// Our vtables under C names (cTSAnimTable::OwnVTable / OwnFaceVTable, the header): the compiler's tables for the class.
#pragma comment(linker, "/alternatename:_ts2_cTSAnimTable_vftable=??_7cTSAnimTable@@6BcTSAnimTablePrimaryBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSAnimTable_face_vftable=??_7cTSAnimTable@@6BcTSAnimTablePersistBase@@@")

// 0x1ef6e0: compiler sets both vtables, count 0, not lowered, then the string set from the director's framework
// (whatever +0x10 holds by then released first). On a throw the set is released (not cleared).
cTSAnimTable::cTSAnimTable() : mRefCount(0), mLowered(0), mStrings()
{
    cIGZCOM *const com = GZCOM();
    void **const slot = mStrings.AsPPVoid();
    com->GetClassObject(kStringSetClass, kStringSetIid, slot);
}

cTSAnimTable::~cTSAnimTable() = default;

cTSAnimTable *cTSAnimTable::Construct()
{
    return ::new (this) cTSAnimTable();
}

// 0x1ef880: a new table (null when the allocation answers null); the block freed if the constructor throws.
cTSAnimTable *__cdecl cTSAnimTable::Create()
{
    void *const block = ::operator new(sizeof(cTSAnimTable));
    if (!block) return nullptr;
    try {
        return ::new (block) cTSAnimTable();
    } catch (...) {
        ::operator delete(block, sizeof(cTSAnimTable));
        throw;
    }
}

// Slot 15, 0x1ef770 (ret 4): the string set released, the block freed with flag bit 0.
void *cTSAnimTable::DeletingDestructor(uint32_t flags)
{
    this->cTSAnimTable::~cTSAnimTable();
    if (flags & 1) ::operator delete(this, sizeof(cTSAnimTable));
    return this;
}

uint32_t cTSAnimTable::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSAnimTable::Release()
{
    if (mRefCount < 2) {
        mRefCount = 0;
        DeletingDestructor(1);
        return 0;
    }
    return --mRefCount;
}

bool cTSAnimTable::IsLowered()
{
    return mLowered != 0;
}

cIGZPersistResource *cTSAnimTable::GetPersistResource()
{
    return static_cast<cIGZPersistResource *>(this);
}

// Slot 0, 0x1efc00 (ret 8): cIGZUnknown (1) and cITSAnimTable give this table, cIGZPersistResource its face (null for
// a null table); each counted through slot 1. Anything else: false, *out untouched.
bool cTSAnimTable::QueryInterface(uint32_t iid, void **out)
{
    if (iid == 1 || iid == kIid) {
        *out = this;
    } else if (iid == kFaceIid) {
        *out = static_cast<cIGZPersistResource *>(this);
    } else {
        return false;
    }
    Self(this)->AddRef();
    return true;
}

// Slot 3, 0x1ef7e0 (ret 4): a new table (not checked for null, as the original), counted, its strings copied from
// this table's; *out is the copy. The block is freed if the constructor throws.
bool cTSAnimTable::Clone(cTSAnimTable **out)
{
    void *const block = ::operator new(sizeof(cTSAnimTable));
    cTSAnimTable *copy;
    try {
        copy = block ? ::new (block) cTSAnimTable() : nullptr;
    } catch (...) {
        ::operator delete(block, sizeof(cTSAnimTable));
        throw;
    }
    // ORIGINAL-BUG: a null allocation leaves `copy` null and its slot 1 is called anyway (0x1ef822).
    Self(copy)->AddRef();
    copy->mStrings->CopyFrom(mStrings.Get());
    *out = copy;
    return true;
}

// Slot 4, 0x1efa00 (ret 8): a file reference from the director's framework (class 0x0b54e37d) opened on `group`
// (mode 4); when that answers 0, LoadFromFile(file, instance) through this table's slot 5. Either answer is returned;
// the reference is released (also on a throw).
uint32_t cTSAnimTable::Load(uint32_t group, uint32_t instance)
{
    cRZAutoRefCount<::cIGZUnknown> file;
    cIGZCOM *const com = GZCOM();
    com->GetClassObject(kFileRefClass, kFileRefIid, file.AsPPVoid());
    auto *const ref = reinterpret_cast<cITSObjectFileRef *>(file.Get());
    uint32_t result = ref->Open(group, 4);
    if (result == 0) result = Self(this)->LoadFromFile(ref, instance);
    return result;
}

// Slot 5, 0x1efab0 (ret 8): slot 16 asked (its answer unused), the lowered flag cleared, then the string set's own
// LoadFromFile's answer.
uint32_t cTSAnimTable::LoadFromFile(cITSObjectFileRef *file, uint32_t instance)
{
    Self(this)->UsesAnyLanguage();
    mLowered = 0;
    return mStrings->LoadFromFile(file, instance);
}

// Slot 6, 0x1ef990: the string set's resource's group.
uint32_t cTSAnimTable::GetGroup() { return mStrings->GetPersistResource()->GetGroup(); }

cTSAnimTable *cTSAnimTablePrimaryBase::Object()
{
    return static_cast<cTSAnimTable *>(this);
}

// Slot 7, 0x1ef9a0: the string set's instance (no sign-extension).
uint32_t cTSAnimTablePrimaryBase::GetInstance() { return Object()->mStrings->GetInstance(); }

// Slot 16, 0x1ef9f0: asks slot 7 and answers false whatever it says.
bool cTSAnimTable::UsesAnyLanguage()
{
    Self(this)->GetInstance();
    return false;
}

int32_t cTSAnimTable::Language() { return Self(this)->UsesAnyLanguage() ? -1 : 0; }

// Slot 8, 0x1ef8f0 (ret 4): the set's string for this index, in slot 16's language.
void *cTSAnimTable::GetString(uint32_t index)
{
    const int32_t language = Language();
    return mStrings->GetString(SetIndex(index), language);
}

// Slot 9, 0x1ef920 (ret 8): the set's string copied into `out`, in slot 16's language.
bool cTSAnimTable::GetStringInto(void *out, uint32_t index)
{
    const int32_t language = Language();
    return mStrings->GetStringInto(out, SetIndex(index), language);
}

// Slot 10, 0x1ef960 (ret 8): the set's comment for this index (language -1).
bool cTSAnimTable::GetComment(void *out, uint32_t index) { return mStrings->GetComment(out, SetIndex(index), -1); }

// Slot 11, 0x1ef860: slot 16 asked (unused), then the set's count for language 0.
uint32_t cTSAnimTable::GetCount()
{
    Self(this)->UsesAnyLanguage();
    return mStrings->GetStringCount(0);
}

// Slot 12, 0x1efad0: unless already done, every string 1..count (a signed bound: a count of 2^31 or more lowercases
// nothing) read into a temporary in slot 16's language, lowercased and written back in the language slot 16 gave for
// the read; then the flag set.
void cTSAnimTable::LowerCaseAll()
{
    if (mLowered) return;
    Self(this)->UsesAnyLanguage();
    const int32_t count = static_cast<int32_t>(mStrings->GetStringCount(0));
    for (int32_t i = 1; i <= count; ++i) {
        ContentString text;
        const int32_t language = Language();
        mStrings->GetStringInto(text.Interface(), static_cast<uint32_t>(i), language);
        rzstring::LowerCase(text.s);
        mStrings->SetString(text.Interface(), static_cast<uint32_t>(i), language);
    }
    mLowered = 1;
}

// ---- cTSAnimTablePersistBase overrides (+4, cIGZPersistResource face) ----

cTSAnimTable *cTSAnimTablePersistBase::Object()
{
    return static_cast<cTSAnimTable *>(this);
}

// Slot 3, 0x1ef9c0 (ret 4): {0x5b561442, group, instance, 0}, the instance asked first (the face's slots 7 then 6).
cGZPersistResourceKey cTSAnimTablePersistBase::GetKey()
{
    cGZPersistResourceKey key{};
    const uint32_t instance = this->GetInstance();
    const uint32_t group = this->GetGroup();
    key.type = cTSAnimTable::kClassId;
    key.group = group;
    key.instance = instance;
    key.resource = 0;
    return key;
}

bool cTSAnimTablePersistBase::SetKey(const cGZPersistResourceKey &) { return false; }
// Slot 5, 0x1ef8e0.
uint32_t cTSAnimTablePersistBase::GetType() { return cTSAnimTable::kClassId; }
// Slot 6, 0x1ef980: the string set's resource's group.
uint32_t cTSAnimTablePersistBase::GetGroup() { return Object()->mStrings->GetPersistResource()->GetGroup(); }
// Slot 7, 0x1ef9b0: the string set's instance, sign-extended from 16 bits.
uint32_t cTSAnimTablePersistBase::GetInstance()
{
    return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(Object()->mStrings->GetInstance())));
}
bool cTSAnimTablePersistBase::SetType(uint32_t) { return false; }
bool cTSAnimTablePersistBase::SetGroup(uint32_t) { return false; }
bool cTSAnimTablePersistBase::SetInstance(uint32_t) { return false; }
uint32_t cTSAnimTablePersistBase::GetRefCount() { return Object()->mRefCount; }

// ---- hook-table adapters (direct non-virtual dispatch) ----

cTSAnimTable *__fastcall cTSAnimTableAdapters::Construct(Self *self, void *) { [[msvc::forceinline_calls]] return self->Construct(); }
bool __fastcall cTSAnimTableAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out) { [[msvc::forceinline_calls]] return self->Self::QueryInterface(iid, out); }
bool __fastcall cTSAnimTableAdapters::Clone(Self *self, void *, cTSAnimTable **out) { [[msvc::forceinline_calls]] return self->Self::Clone(out); }
uint32_t __fastcall cTSAnimTableAdapters::Load(Self *self, void *, uint32_t group, uint32_t instance) { [[msvc::forceinline_calls]] return self->Self::Load(group, instance); }
uint32_t __fastcall cTSAnimTableAdapters::LoadFromFile(Self *self, void *, cITSObjectFileRef *file, uint32_t instance) { [[msvc::forceinline_calls]] return self->Self::LoadFromFile(file, instance); }
uint32_t __fastcall cTSAnimTableAdapters::GetGroup(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::GetGroup(); }
uint32_t __fastcall cTSAnimTableAdapters::GetInstance(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSAnimTablePrimaryBase::GetInstance(); }
void *__fastcall cTSAnimTableAdapters::GetString(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->Self::GetString(index); }
bool __fastcall cTSAnimTableAdapters::GetStringInto(Self *self, void *, void *out, uint32_t index) { [[msvc::forceinline_calls]] return self->Self::GetStringInto(out, index); }
bool __fastcall cTSAnimTableAdapters::GetComment(Self *self, void *, void *out, uint32_t index) { [[msvc::forceinline_calls]] return self->Self::GetComment(out, index); }
uint32_t __fastcall cTSAnimTableAdapters::GetCount(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::GetCount(); }
void __fastcall cTSAnimTableAdapters::LowerCaseAll(Self *self, void *) { [[msvc::forceinline_calls]] self->Self::LowerCaseAll(); }
void *__fastcall cTSAnimTableAdapters::DeletingDestructor(Self *self, void *, uint32_t flags) { [[msvc::forceinline_calls]] return self->Self::DeletingDestructor(flags); }
bool __fastcall cTSAnimTableAdapters::UsesAnyLanguage(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::UsesAnyLanguage(); }

cGZPersistResourceKey *__fastcall cTSAnimTableFaceAdapters::GetKey(Self *self, void *, cGZPersistResourceKey *out)
{
    [[msvc::forceinline_calls]] *out = self->Self::GetKey();
    return out;
}
uint32_t __fastcall cTSAnimTableFaceAdapters::GetType(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::GetType(); }
uint32_t __fastcall cTSAnimTableFaceAdapters::GetGroup(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::GetGroup(); }
uint32_t __fastcall cTSAnimTableFaceAdapters::GetInstance(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::GetInstance(); }
